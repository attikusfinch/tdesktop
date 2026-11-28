/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/history_view_pinned_tracker.h"

#include "history/view/pinned_tracker_bridge.h"

#include "data/data_changes.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_shared_media.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "storage/storage_facade.h"
#include "storage/storage_shared_media.h"

namespace HistoryView {
namespace{

constexpr auto kLoadedLimit = 5;
struct Positions {
	const std::vector<FullMsgId> &ids;
	bool migrated;
};

extern "C" std::int64_t PinnedTrackerPositionAt(
		const void *context,
		std::int32_t offset) {
	const auto &positions = *static_cast<const Positions*>(context);
	const auto id = positions.ids[offset];
	return (positions.migrated && !peerIsChannel(id.peer))
		? (id.msg - ServerMaxMsgId).bare
		: id.msg.bare;
}

PinnedTrackerBridge::OptionalCount OptionalCount(std::optional<int> count) {
	return { count.value_or(0), count.has_value() };
}

} // namespace

PinnedTracker::PinnedTracker(not_null<Data::Thread*> thread)
: _thread(thread->migrateToOrMe())
, _migratedPeer(_thread->asHistory()
	? _thread->asHistory()->peer->migrateFrom()
	: nullptr) {
	using namespace rpl::mappers;
	const auto has = [&](Data::Thread *thread) -> rpl::producer<bool> {
		const auto &changes = _thread->session().changes();
		const auto flag = Data::EntryUpdate::Flag::HasPinnedMessages;
		if (!thread) {
			return rpl::single(false);
		}
		return changes.entryFlagsValue(thread, flag) | rpl::map([=] {
			return thread->hasPinnedMessages();
		});
	};
	rpl::combine(
		has(_thread),
		has(_migratedPeer
			? _thread->owner().history(_migratedPeer).get()
			: nullptr),
		_1 || _2
	) | rpl::distinct_until_changed(
	) | rpl::on_next([=](bool has) {
		if (has) {
			refreshViewer();
		} else {
			clear();
		}
	}, _lifetime);
}

PinnedTracker::~PinnedTracker() = default;

rpl::producer<PinnedId> PinnedTracker::shownMessageId() const {
	return _current.value();
}

void PinnedTracker::reset() {
	_current.reset(currentMessageId());
}

PinnedId PinnedTracker::currentMessageId() const {
	return _current.current();
}

FullMsgId PinnedTracker::nextPinnedId(UniversalMsgId messageId) const {
	const auto positions = Positions{ _slice.ids, _migratedPeer != nullptr };
	const auto size = int(_slice.ids.size());
	const auto offset = PinnedTrackerBridge::tdesktop_pinned_tracker_next(
		&positions,
		PinnedTrackerPositionAt,
		size,
		messageId.bare);
	return (offset != size) ? _slice.ids[offset] : FullMsgId();
}

void PinnedTracker::refreshViewer() {
	if (_viewerAroundId == _aroundId) {
		return;
	}
	_dataLifetime.destroy();
	_viewerAroundId = _aroundId;
	const auto peer = _thread->peer();
	SharedMediaMergedViewer(
		&peer->session(),
		SharedMediaMergedKey(
			SparseIdsMergedSlice::Key(
				peer->id,
				_thread->topicRootId(),
				_thread->monoforumPeerId(),
				_migratedPeer ? _migratedPeer->id : 0,
				_viewerAroundId),
			Storage::SharedMediaType::Pinned),
		kLoadedLimit,
		kLoadedLimit
	) | rpl::on_next([=](const SparseIdsMergedSlice &result) {
		_slice.fullCount = result.fullCount();
		_slice.skippedBefore = result.skippedBefore();
		_slice.skippedAfter = result.skippedAfter();
		_slice.ids.clear();
		const auto count = result.size();
		_slice.ids.reserve(count);
		for (auto i = 0; i != count; ++i) {
			_slice.ids.push_back(result[i]);
		}
		refreshCurrentFromSlice();
		if (_slice.fullCount == 0) {
			_thread->setHasPinnedMessages(false);
			if (_migratedPeer) {
				const auto to = _thread->owner().history(_migratedPeer);
				to->setHasPinnedMessages(false);
			}
		}
	}, _dataLifetime);
}

void PinnedTracker::refreshCurrentFromSlice() {
	const auto positions = Positions{ _slice.ids, _migratedPeer != nullptr };
	const auto selection = PinnedTrackerBridge::tdesktop_pinned_tracker_select(
		&positions,
		PinnedTrackerPositionAt,
		int(_slice.ids.size()),
		_aroundId.bare,
		OptionalCount(_slice.fullCount),
		OptionalCount(_slice.skippedBefore),
		OptionalCount(_slice.skippedAfter));
	if (selection.update) {
		_current = (selection.offset >= 0)
			? PinnedId{
				_slice.ids[selection.offset],
				selection.index,
				selection.count,
			}
			: PinnedId();
	}
	if (selection.refreshViewer) {
		refreshViewer();
	}
}

void PinnedTracker::clear() {
	_dataLifetime.destroy();
	_viewerAroundId = 0;
	_current = PinnedId();
}

void PinnedTracker::trackAround(UniversalMsgId messageId) {
	if (_aroundId == messageId) {
		return;
	}
	_aroundId = messageId;
	if (!_aroundId) {
		clear();
	} else {
		refreshCurrentFromSlice();
	}
}

} // namespace HistoryView
