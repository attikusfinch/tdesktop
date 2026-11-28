/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "storage/storage_sparse_ids_list.h"

#include "storage/storage_sparse_ids_rust.h"

namespace Storage {
namespace {

[[nodiscard]] std::int64_t EncodeCount(std::optional<int> count) {
	return count ? std::int64_t(*count) : SparseIdsRust::kAbsent;
}

[[nodiscard]] std::optional<int> DecodeCount(std::int64_t count) {
	if (count == SparseIdsRust::kAbsent) {
		return std::nullopt;
	}
	Expects(count >= std::numeric_limits<int>::min());
	Expects(count <= std::numeric_limits<int>::max());
	return int(count);
}

} // namespace

SparseIdsList::Slice::Slice(
	base::flat_set<MsgId> &&messages,
	MsgRange range)
: messages(std::move(messages))
, range(range) {
}

template <typename Range>
void SparseIdsList::Slice::merge(
		const Range &moreMessages,
		MsgRange moreNoSkipRange) {
	Expects(moreNoSkipRange.from <= range.till);
	Expects(range.from <= moreNoSkipRange.till);

	const auto begin = std::begin(moreMessages);
	const auto end = std::end(moreMessages);
	if (begin != end) {
		if (std::next(begin) == end) {
			messages.insert(*begin);
		} else {
			messages.merge(begin, end);
		}
	}
	range = {
		std::min(range.from, moreNoSkipRange.from),
		std::max(range.till, moreNoSkipRange.till)
	};
}

template <typename Range>
SparseIdsList::AddResult SparseIdsList::uniteAndAdd(
		SparseIdsSliceUpdate &update,
		base::flat_set<Slice>::iterator uniteFrom,
		base::flat_set<Slice>::iterator uniteTill,
		const Range &messages,
		MsgRange noSkipRange) {
	const auto uniteFromIndex = uniteFrom - _slices.begin();
	const auto was = int(uniteFrom->messages.size());
	_slices.modify(uniteFrom, [&](Slice &slice) {
		slice.merge(messages, noSkipRange);
	});
	const auto firstToErase = uniteFrom + 1;
	if (firstToErase != uniteTill) {
		for (auto it = firstToErase; it != uniteTill; ++it) {
			_slices.modify(uniteFrom, [&](Slice &slice) {
				slice.merge(it->messages, it->range);
			});
		}
		_slices.erase(firstToErase, uniteTill);
		uniteFrom = _slices.begin() + uniteFromIndex;
	}
	update.messages = &uniteFrom->messages;
	update.range = uniteFrom->range;
	return { int(uniteFrom->messages.size()) - was };
}

template <typename Range>
SparseIdsList::AddResult SparseIdsList::addRangeItemsAndCountNew(
		SparseIdsSliceUpdate &update,
		const Range &messages,
		MsgRange noSkipRange) {
	Expects(noSkipRange.from <= noSkipRange.till);

	if (noSkipRange.from == noSkipRange.till
		&& std::begin(messages) == std::end(messages)) {
		return { 0 };
	}
	auto uniteFrom = ranges::lower_bound(
		_slices,
		noSkipRange.from,
		std::less<>(),
		[](const Slice &slice) { return slice.range.till; });
	auto uniteTill = ranges::upper_bound(
		_slices,
		noSkipRange.till,
		std::less<>(),
		[](const Slice &slice) { return slice.range.from; });
	if (uniteFrom < uniteTill) {
		return uniteAndAdd(update, uniteFrom, uniteTill, messages, noSkipRange);
	}

	auto sliceMessages = base::flat_set<MsgId> {
		std::begin(messages),
		std::end(messages) };
	auto slice = _slices.emplace(
		std::move(sliceMessages),
		noSkipRange
	).first;
	update.messages = &slice->messages;
	update.range = slice->range;
	return { int(slice->messages.size()) };
}

template <typename Range>
void SparseIdsList::addRange(
		const Range &messages,
		MsgRange noSkipRange,
		std::optional<int> count,
		bool incrementCount) {
	Expects(!count || !incrementCount);

	auto update = SparseIdsSliceUpdate();
	const auto result = addRangeItemsAndCountNew(
		update,
		messages,
		noSkipRange);
	const auto single = (_slices.size() == 1);
	const auto total = SparseIdsRust::tdesktop_sparse_ids_add_count(
		EncodeCount(_count),
		EncodeCount(count),
		incrementCount ? result.added : 0,
		single ? std::int64_t(_slices.front().messages.size()) : -1,
		single && (_slices.front().range == MsgRange{ 0, ServerMaxMsgId }),
		update.messages ? int(update.messages->size()) : -1);
	if (total.complete) {
		_slices.modify(_slices.begin(), [](Slice &slice) {
			slice.range = { 0, ServerMaxMsgId };
		});
	}
	_count = DecodeCount(total.count);
	update.count = _count;
	_sliceUpdated.fire(std::move(update));
}

void SparseIdsList::addNew(MsgId messageId) {
	auto range = { messageId };
	addRange(range, { messageId, ServerMaxMsgId }, std::nullopt, true);
}

void SparseIdsList::addExisting(
		MsgId messageId,
		MsgRange noSkipRange,
		bool incrementCount) {
	auto range = { messageId };
	addRange(range, noSkipRange, std::nullopt, incrementCount);
}

void SparseIdsList::addSlice(
		std::vector<MsgId> &&messageIds,
		MsgRange noSkipRange,
		std::optional<int> count) {
	addRange(messageIds, noSkipRange, count);
}

void SparseIdsList::removeOne(MsgId messageId, bool onlyMatched) {
	auto removed = false;
	auto slice = ranges::lower_bound(
		_slices,
		messageId,
		std::less<>(),
		[](const Slice &slice) { return slice.range.till; });
	if (slice != _slices.end() && slice->range.from <= messageId) {
		_slices.modify(slice, [&removed, messageId](Slice &slice) {
			removed = slice.messages.remove(messageId);
		});
	}
	// _count is a server total while _slices hold only the ranges this
	// client fetched, so an id that no slice covers can still be inside
	// _count and a real deletion of it must lower that total. Only a
	// caller undoing an index entry it wrote itself, not one reporting
	// the id really leaving the list, may ask for onlyMatched.
	_count = DecodeCount(SparseIdsRust::tdesktop_sparse_ids_remove_count(
		EncodeCount(_count),
		!onlyMatched || removed));
}

void SparseIdsList::removeAll() {
	_slices.clear();
	_slices.emplace(base::flat_set<MsgId>{}, MsgRange { 0, ServerMaxMsgId });
	_count = 0;
}

std::optional<int> SparseIdsList::countAfter(
		MsgId tillId,
		int limit,
		Fn<bool(MsgId)> counts) const {
	if (_slices.empty()) {
		return std::nullopt;
	}
	const auto &bottom = *(_slices.end() - 1);
	const auto from = bottom.messages.upper_bound(tillId);
	const auto till = bottom.messages.end();
	if (!SparseIdsRust::tdesktop_sparse_ids_count_after(
			bottom.range.from.bare,
			tillId.bare,
			std::distance(from, till),
			limit,
			bottom.range.till == ServerMaxMsgId)) {
		return std::nullopt;
	}
	auto result = 0;
	for (auto i = from; i != till; ++i) {
		if (counts(*i)) {
			++result;
		}
	}
	return result;
}

void SparseIdsList::invalidateBottom() {
	if (!_slices.empty()) {
		const auto &last = _slices.back();
		if (last.range.till == ServerMaxMsgId) {
			_slices.modify(_slices.end() - 1, [](Slice &slice) {
				slice.range.till = slice.messages.empty()
					? slice.range.from
					: slice.messages.back();
			});
		}
	}
	_count = std::nullopt;
}

rpl::producer<SparseIdsListResult> SparseIdsList::query(
		SparseIdsListQuery &&query) const {
	return [this, query = std::move(query)](auto consumer) {
		auto now = snapshot(query);
		if (!now.messageIds.empty() || now.count) {
			consumer.put_next(std::move(now));
		}
		consumer.put_done();
		return rpl::lifetime();
	};
}

SparseIdsListResult SparseIdsList::snapshot(
		const SparseIdsListQuery &query) const {
	auto slice = query.aroundId
		? ranges::lower_bound(
			_slices,
			query.aroundId,
			std::less<>(),
			[](const Slice &slice) { return slice.range.till; })
		: _slices.end();
	if (slice != _slices.end()
		&& slice->range.from <= query.aroundId) {
		return queryFromSlice(query, *slice);
	} else if (_count) {
		auto result = SparseIdsListResult{};
		result.count = _count;
		return result;
	}
	return {};
}

bool SparseIdsList::empty() const {
	for (const auto &slice : _slices) {
		if (!slice.messages.empty()) {
			return false;
		}
	}
	return true;
}

rpl::producer<SparseIdsSliceUpdate> SparseIdsList::sliceUpdated() const {
	return _sliceUpdated.events();
}

SparseIdsListResult SparseIdsList::queryFromSlice(
		const SparseIdsListQuery &query,
		const Slice &slice) const {
	const auto position = ranges::lower_bound(slice.messages, query.aroundId);
	const auto window = SparseIdsRust::tdesktop_sparse_ids_window(
		int(position - slice.messages.begin()),
		int(slice.messages.end() - position),
		query.limitBefore,
		query.limitAfter,
		slice.range.from == 0,
		slice.range.till == ServerMaxMsgId,
		EncodeCount(_count));
	Expects(window.first >= 0);
	const auto begin = slice.messages.begin();
	auto result = SparseIdsListResult{
		.count = _count,
		.skippedBefore = DecodeCount(window.skippedBefore),
		.skippedAfter = DecodeCount(window.skippedAfter),
		.messageIds = base::flat_set<MsgId>(
			begin + window.first,
			begin + window.end),
	};
	return result;
}

} // namespace Storage
