/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_sparse_ids.h"

#include <rpl/combine.h>
#include "storage/storage_sparse_ids_list.h"

TgMergedKey SparseIdsMergedSlice::Raw(const Key &key) {
	return {
	    key.peerId.value,         key.topicRootId.bare, key.monoforumPeerId.value,
	    key.migratedPeerId.value, key.universalId.bare,
	};
}

TgMergedMapping SparseIdsMergedSlice::Map(const Key &key) {
	const auto raw = Raw(key);
	TgMergedMapping result{};
	MergedRequire(tg_merged_key_map(&raw, &result));
	return result;
}

SparseIdsSlice::Key SparseIdsMergedSlice::PartKey(const Key &key) {
	return MsgId(Map(key).part_key);
}

SparseIdsSlice::Key SparseIdsMergedSlice::MigratedKey(const Key &key) {
	return MsgId(Map(key).migrated_key);
}

MergedOwner SparseIdsMergedSlice::Make(Key key) {
	TgMergedInput input{};
	input.key = Raw(key);
	input.kind = TG_MERGED_KEY_ONLY;
	return MergedOwner(input);
}
MergedOwner SparseIdsMergedSlice::Make(Key key, const SparseIdsSlice &part,
                                       const std::optional<SparseIdsSlice> &migrated) {
	std::vector<int64_t> ids, old;
	TgMergedInput input{};
	input.key = Raw(key);
	input.kind = TG_MERGED_SORTED;
	input.part = MergedInputSlice(part, ids);
	if (migrated) {
		input.flags = TG_MERGED_HAS_MIGRATED;
		input.migrated = MergedInputSlice(*migrated, old);
	}
	return MergedOwner(input);
}
MergedOwner SparseIdsMergedSlice::Make(Key key, const SparseUnsortedIdsSlice &part) {
	std::vector<int64_t> ids;
	TgMergedInput input{};
	input.key = Raw(key);
	input.kind = TG_MERGED_UNSORTED;
	input.part = MergedInputSlice(part, ids);
	return MergedOwner(input);
}
SparseIdsMergedSlice::SparseIdsMergedSlice(Key key) : _owner(Make(key)) {}
SparseIdsMergedSlice::SparseIdsMergedSlice(Key key, SparseIdsSlice part,
                                           std::optional<SparseIdsSlice> migrated)
    : _owner(Make(key, part, migrated)) {}
SparseIdsMergedSlice::SparseIdsMergedSlice(Key key, SparseUnsortedIdsSlice part)
    : _owner(Make(key, part)) {}
std::optional<int> SparseIdsMergedSlice::count(uint32_t kind) const {
	TgMergedOptionalInt out{};
	MergedRequire(tg_merged_slice_count(_owner.handle, kind, &out));
	return MergedOptional(out);
}
std::optional<int> SparseIdsMergedSlice::fullCount() const {
	return count(TG_MERGED_FULL);
}
std::optional<int> SparseIdsMergedSlice::skippedBefore() const {
	return count(TG_MERGED_BEFORE);
}
std::optional<int> SparseIdsMergedSlice::skippedAfter() const {
	return count(TG_MERGED_AFTER);
}
std::optional<int> SparseIdsMergedSlice::indexOf(FullMsgId id) const {
	TgMergedOptionalInt out{};
	MergedRequire(
	    tg_merged_slice_index_of(_owner.handle, {id.peer.value, id.msg.bare}, &out));
	return MergedOptional(out);
}
int SparseIdsMergedSlice::size() const {
	int32_t out = 0;
	MergedRequire(tg_merged_slice_size(_owner.handle, &out));
	return out;
}
FullMsgId SparseIdsMergedSlice::operator[](int index) const {
	TgMergedFullId out{};
	MergedRequire(tg_merged_slice_get(_owner.handle, index, &out));
	return FullMsgId(PeerId(out.peer), MsgId(out.message));
}
std::optional<int> SparseIdsMergedSlice::distance(const Key &a, const Key &b) const {
	auto ra = Raw(a), rb = Raw(b);
	TgMergedOptionalInt out{};
	MergedRequire(tg_merged_slice_distance(_owner.handle, &ra, &rb, &out));
	return MergedOptional(out);
}
std::optional<FullMsgId> SparseIdsMergedSlice::nearest(UniversalMsgId id) const {
	TgMergedOptionalId out{};
	MergedRequire(tg_merged_slice_nearest(_owner.handle, id.bare, &out));
	if (!out.present)
		return std::nullopt;
	return FullMsgId(PeerId(out.id.peer), MsgId(out.id.message));
}

SparseIdsSliceBuilder::SparseIdsSliceBuilder(Key key, int before, int after)
    : _owner(key.bare, before, after) {}
SparseIdsSliceBuilder::SparseIdsSliceBuilder(SparseIdsSliceBuilder &&other)
    : _owner(0, 0, 0) {
	SparseBuilderRequire(tg_sparse_builder_move_into(_owner.handle, other._owner.handle));
	_insufficientAround = std::move(other._insufficientAround);
}
SparseIdsSliceBuilder &SparseIdsSliceBuilder::operator=(SparseIdsSliceBuilder &&other) {
	if (this != &other)
		SparseBuilderRequire(
		    tg_sparse_builder_move_into(_owner.handle, other._owner.handle));
	_insufficientAround = std::move(other._insufficientAround);
	return *this;
}
bool SparseIdsSliceBuilder::run(const TgBuilderOperation &operation) {
	SparseBuilderFrame frame(_owner.handle, operation);
	for (;;) {
		TgBuilderStep step{};
		SparseBuilderRequire(
		    tg_sparse_builder_advance(_owner.handle, frame.frame, &step));
		if (step.kind == TG_BUILDER_DONE) {
			if (operation.kind == TG_BUILDER_CHECK) {
				if (step.result != TG_BUILDER_VOID)
					std::abort();
				return false;
			}
			if (step.result == TG_BUILDER_FALSE)
				return false;
			if (step.result == TG_BUILDER_TRUE)
				return true;
			std::abort();
		}
		if (step.kind != TG_BUILDER_REQUEST)
			std::abort();
		auto direction = Data::LoadDirection::Around;
		if (step.direction == TG_BUILDER_DIRECTION_BEFORE)
			direction = Data::LoadDirection::Before;
		else if (step.direction == TG_BUILDER_DIRECTION_AFTER)
			direction = Data::LoadDirection::After;
		else if (step.direction != TG_BUILDER_AROUND)
			std::abort();
		_insufficientAround.fire({MsgId(step.around), direction});
	}
}
bool SparseIdsSliceBuilder::applyInitial(const Storage::SparseIdsListResult &result) {
	std::vector<int64_t> ids;
	ids.reserve(result.messageIds.size());
	for (const auto id : result.messageIds)
		ids.push_back(id.bare);
	TgBuilderOperation op{};
	op.kind = TG_BUILDER_INITIAL;
	op.ids = ids.data();
	op.len = ids.size();
	if (result.count) {
		op.flags |= TG_BUILDER_COUNT;
		op.count = *result.count;
	}
	if (result.skippedBefore) {
		op.flags |= TG_BUILDER_BEFORE;
		op.before = *result.skippedBefore;
	}
	if (result.skippedAfter) {
		op.flags |= TG_BUILDER_AFTER;
		op.after = *result.skippedAfter;
	}
	return run(op);
}
bool SparseIdsSliceBuilder::applyUpdate(const Storage::SparseIdsSliceUpdate &update) {
	uint8_t needed = 0;
	SparseBuilderRequire(tg_sparse_builder_update_needs_messages(
	    _owner.handle, update.range.from.bare, update.range.till.bare,
	    update.messages != nullptr, &needed));
	std::vector<int64_t> ids;
	if (needed) {
		const auto &messages = *update.messages;
		ids.reserve(messages.size());
		for (const auto id : messages)
			ids.push_back(id.bare);
	}
	TgBuilderOperation op{};
	op.kind = TG_BUILDER_UPDATE;
	op.from = update.range.from.bare;
	op.till = update.range.till.bare;
	if (needed) {
		op.flags |= TG_BUILDER_MESSAGES;
		op.ids = ids.data();
		op.len = ids.size();
	}
	if (update.count) {
		op.flags |= TG_BUILDER_COUNT;
		op.count = *update.count;
	}
	return run(op);
}
bool SparseIdsSliceBuilder::removeOne(MsgId id) {
	TgBuilderOperation op{};
	op.kind = TG_BUILDER_REMOVE_ONE;
	op.from = id.bare;
	return run(op);
}
bool SparseIdsSliceBuilder::removeAll() {
	TgBuilderOperation op{};
	op.kind = TG_BUILDER_REMOVE_ALL;
	return run(op);
}
bool SparseIdsSliceBuilder::invalidateBottom() {
	TgBuilderOperation op{};
	op.kind = TG_BUILDER_INVALIDATE;
	return run(op);
}
void SparseIdsSliceBuilder::checkInsufficient() {
	TgBuilderOperation op{};
	op.kind = TG_BUILDER_CHECK;
	(void)run(op);
}
SparseIdsSlice SparseIdsSliceBuilder::snapshot() const {
	TgBuilderSnapshot snapshot{};
	std::vector<int64_t> ids;
	{
		const std::lock_guard lock(_owner.reads);
		SparseBuilderRequire(
		    tg_sparse_builder_snapshot_prepare(_owner.handle, &snapshot));
		ids.resize(size_t(snapshot.len));
		SparseBuilderRequire(
		    tg_sparse_builder_snapshot_copy_ids(_owner.handle, ids.data(), ids.size()));
	}
	base::flat_set<MsgId> messages;
	for (const auto id : ids)
		messages.emplace(MsgId(id));
	std::optional<int> count, before, after;
	if (snapshot.flags & TG_BUILDER_COUNT)
		count = snapshot.count;
	if (snapshot.flags & TG_BUILDER_BEFORE)
		before = snapshot.before;
	if (snapshot.flags & TG_BUILDER_AFTER)
		after = snapshot.after;
	return SparseIdsSlice(messages, count, before, after);
}

rpl::producer<SparseIdsMergedSlice>
SparseIdsMergedSlice::CreateViewer(SparseIdsMergedSlice::Key key, int limitBefore,
                                   int limitAfter,
                                   Fn<SimpleViewerFunction> simpleViewer) {
	Expects(!key.topicRootId || (!key.monoforumPeerId && !key.migratedPeerId));
	Expects(!key.monoforumPeerId || (!key.topicRootId && !key.migratedPeerId));
	Expects(IsServerMsgId(key.universalId) || (key.universalId == 0) ||
	        (IsServerMsgId(ServerMaxMsgId + key.universalId) && key.migratedPeerId != 0));
	Expects((key.universalId != 0) || (limitBefore == 0 && limitAfter == 0));

	return [=](auto consumer) {
		auto partViewer =
		    simpleViewer(key.peerId, key.topicRootId, key.monoforumPeerId,
		                 SparseIdsMergedSlice::PartKey(key), limitBefore, limitAfter);
		if (!key.migratedPeerId) {
			return std::move(partViewer) | rpl::on_next([=](SparseIdsSlice &&part) {
				       consumer.put_next(
				           SparseIdsMergedSlice(key, std::move(part), std::nullopt));
			       });
		}
		auto migratedViewer =
		    simpleViewer(key.migratedPeerId,
		                 MsgId(0),  // topicRootId
		                 PeerId(0), // monoforumPeerId
		                 SparseIdsMergedSlice::MigratedKey(key), limitBefore, limitAfter);
		return rpl::combine(std::move(partViewer), std::move(migratedViewer)) |
		       rpl::on_next([=](SparseIdsSlice &&part, SparseIdsSlice &&migrated) {
			       consumer.put_next(
			           SparseIdsMergedSlice(key, std::move(part), std::move(migrated)));
		       });
	};
}
