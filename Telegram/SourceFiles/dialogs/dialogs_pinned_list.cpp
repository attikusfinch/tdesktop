/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "dialogs/dialogs_pinned_list.h"
#include <optional>

#include "data/data_saved_messages.h"
#include "dialogs/dialogs_key.h"
#include "dialogs/dialogs_entry.h"
#include "history/history.h"
#include "data/data_channel.h"
#include "data/data_session.h"
#include "data/data_forum.h"

namespace Dialogs {

PinnedList::PinnedList(FilterId filterId, int limit) : _state(filterId, limit) {
	Expects(limit > 0);
}
PinnedList::PinnedList(const PinnedList &other)
    : _state(other._state), _data(other._data) {
	_state.collect(_data);
}
PinnedList &PinnedList::operator=(const PinnedList &other) {
	if (this == &other)
		return *this;
	_state.assignView(other._state.info(), other._data);
	_data = other._data;
	_state.collect(_data);
	return *this;
}
PinnedList::PinnedList(PinnedList &&other) noexcept
    : _state(other._state.info().filter, other._state.info().limit),
      _data(std::move(other._data)) {
	_state.assignView(other._state.info(), _data);
	other._state.clearAfterMove();
	_state.collect(_data);
	other._state.collect(other._data);
}
PinnedList &PinnedList::operator=(PinnedList &&other) noexcept {
	if (this == &other)
		return *this;
	_state.assignView(other._state.info(), other._data);
	_data = std::move(other._data);
	other._state.clearAfterMove();
	_state.collect(_data);
	other._state.collect(other._data);
	return *this;
}

int PinnedList::drivePinned(
    const TgPinnedCommand &command,
    std::function<TgPinnedResponse(const TgPinnedAction &)> external) {
	auto scope = details::PinnedOwner::Scope(_state, _data, command);
	for (;;) {
		const auto action = scope.next();
		auto reply = TgPinnedResponse();
		if (action.kind == TG_PIN_COMPLETE)
			return action.has_position ? int(action.first) : 0;
		if (action.kind == TG_PIN_EDIT)
			scope.edit(action);
		else if (action.kind == TG_PIN_CACHE)
			_state.key(action.key.id)
			    .entry()
			    ->cachePinnedIndex(action.filter, action.index);
		else if (action.kind == TG_PIN_LOOKUP && action.subkind == TG_PIN_FOLDER_KNOWN) {
			reply.kind = TG_PIN_BOOL;
			reply.boolean = _state.key(action.identity).history()->folderKnown();
		} else if (action.kind == TG_PIN_LOOKUP && action.subkind == TG_PIN_CLEAR_FOLDER)
			_state.key(action.identity).history()->clearFolder();
		else if (action.kind == TG_PIN_LOOKUP &&
		         action.subkind == TG_PIN_REQUIRE_FOLDER) {
			Expects(_state.key(action.identity).entry()->folderKnown());
		} else if (action.kind == TG_PIN_LOOKUP &&
		           action.subkind == TG_PIN_REQUIRE_UNPIN) {
			Expects(_state.key(action.identity).entry()->folderKnown() ||
			        _state.info().filter != 0);
		} else {
			Assert(bool(external));
			reply = external(action);
		}
		scope.resume(reply);
	}
}

void PinnedList::setLimit(int limit) {
	Expects(limit > 0);
	auto c = TgPinnedCommand();
	c.kind = TG_PIN_LIMIT;
	c.limit = limit;
	drivePinned(c);
}

void PinnedList::addPinned(Key key) {
	Expects(key.entry()->folderKnown());
	addPinnedGetPosition(key);
}

int PinnedList::addPinnedGetPosition(Key key) {
	auto c = TgPinnedCommand();
	c.kind = TG_PIN_ADD;
	c.first = _state.bind(key);
	return drivePinned(c);
}

void PinnedList::setPinned(Key key, bool pinned) {
	Expects(key.entry()->folderKnown() || _state.info().filter != 0);
	auto c = TgPinnedCommand();
	c.kind = TG_PIN_SET;
	c.first = _state.bind(key);
	c.pinned = pinned;
	drivePinned(c);
}

void PinnedList::clear() {
	auto c = TgPinnedCommand();
	c.kind = TG_PIN_CLEAR;
	drivePinned(c);
}

void PinnedList::applyList(not_null<Data::Session *> owner,
                           const QVector<MTPDialogPeer> &list) {
	Expects(this != owner->savedMessages().chatsList()->pinned());
	using Peer = decltype(peerFromMTP(std::declval<MTPDdialogPeer>().vpeer()));
	auto selectedChannel = decltype(owner->channelLoaded(ChannelId(0)))();
	auto command = TgPinnedCommand();
	command.kind = TG_PIN_APPLY;
	command.family = TG_PIN_SESSION;
	drivePinned(command, [&](const TgPinnedAction &a) {
		auto reply = TgPinnedResponse();
		if (a.kind == TG_PIN_INPUT_COUNT) {
			reply.kind = TG_PIN_COUNT;
			reply.identity = uint64_t(list.size());
		} else if (a.kind == TG_PIN_INPUT) {
			reply.kind = TG_PIN_ITEM;
			const auto &item = list[decltype(list.size())(a.first)];
			item.match(
			    [&](const MTPDdialogPeer &d) {
				    reply.subkind = TG_PIN_PEER;
				    reply.identity = details::pinnedPeerBits(peerFromMTP(d.vpeer()));
			    },
			    [&](const MTPDdialogPeerFolder &d) {
				    reply.subkind = TG_PIN_FOLDER_ITEM;
				    reply.value = d.vfolder_id().v;
			    },
			    [&](const MTPDdialogPeerCommunity &d) {
				    reply.subkind = TG_PIN_COMMUNITY;
				    reply.identity = uint64_t(d.vcommunity_id().v);
			    });

		} else {
			Assert(a.kind == TG_PIN_LOOKUP);
			if (a.subkind == TG_PIN_CHANNEL_LOADED) {
				selectedChannel = owner->channelLoaded(ChannelId(a.identity));
				reply.kind = TG_PIN_TOKEN;
				reply.identity = selectedChannel ? 1 : 0;
			} else {
				reply.kind = TG_PIN_KEY;
				if (a.subkind == TG_PIN_SESSION_HISTORY)
					reply.key = _state.bind(
					    owner->history(details::pinnedPeerFromBits<Peer>(a.identity)));
				else if (a.subkind == TG_PIN_FOLDER)
					reply.key =
					    _state.bind(owner->folder(details::pinnedSigned(a.identity)));
				else {
					Assert(a.subkind == TG_PIN_CHANNEL_HISTORY && a.identity == 1 &&
					       selectedChannel);
					reply.key = _state.bind(owner->history(selectedChannel));
				}
			}
		}
		return reply;
	});
}

void PinnedList::applyList(not_null<Data::SavedMessages *> sublistsOwner,
                           const QVector<MTPDialogPeer> &list) {
	Expects(this == sublistsOwner->chatsList()->pinned());
	using Peer = decltype(peerFromMTP(std::declval<MTPDdialogPeer>().vpeer()));
	auto selectedPeer = std::optional<decltype(sublistsOwner->owner().peer(Peer()))>();
	auto command = TgPinnedCommand();
	command.kind = TG_PIN_APPLY;
	command.family = TG_PIN_SAVED;
	drivePinned(command, [&](const TgPinnedAction &a) {
		auto reply = TgPinnedResponse();
		if (a.kind == TG_PIN_INPUT_COUNT) {
			reply.kind = TG_PIN_COUNT;
			reply.identity = uint64_t(list.size());
		} else if (a.kind == TG_PIN_INPUT) {
			reply.kind = TG_PIN_ITEM;
			const auto &item = list[decltype(list.size())(a.first)];
			item.match(
			    [&](const MTPDdialogPeer &d) {
				    reply.subkind = TG_PIN_PEER;
				    reply.identity = details::pinnedPeerBits(peerFromMTP(d.vpeer()));
			    },
			    [&](const MTPDdialogPeerFolder &d) {
				    reply.subkind = TG_PIN_FOLDER_ITEM;
				    reply.value = d.vfolder_id().v;
			    },
			    [&](const MTPDdialogPeerCommunity &d) {
				    reply.subkind = TG_PIN_COMMUNITY;
				    reply.identity = uint64_t(d.vcommunity_id().v);
			    });

		} else {
			Assert(a.kind == TG_PIN_LOOKUP);
			if (a.subkind == TG_PIN_SAVED_PEER) {
				selectedPeer.emplace(sublistsOwner->owner().peer(
				    details::pinnedPeerFromBits<Peer>(a.identity)));
				reply.kind = TG_PIN_TOKEN;
				reply.identity = 1;
			} else {
				Assert(a.subkind == TG_PIN_SAVED_SUBLIST && a.identity == 1 &&
				       selectedPeer);
				reply.kind = TG_PIN_KEY;
				reply.key = _state.bind(sublistsOwner->sublist(*selectedPeer));
			}
		}
		return reply;
	});
}

void PinnedList::applyList(not_null<Data::Forum *> forum, const QVector<MTPint> &list) {
	Expects(this == forum->topicsList()->pinned());
	auto command = TgPinnedCommand();
	command.kind = TG_PIN_APPLY;
	command.family = TG_PIN_FORUM;
	drivePinned(command, [&](const TgPinnedAction &a) {
		auto reply = TgPinnedResponse();
		if (a.kind == TG_PIN_INPUT_COUNT) {
			reply.kind = TG_PIN_COUNT;
			reply.identity = uint64_t(list.size());
		} else if (a.kind == TG_PIN_INPUT) {
			reply.kind = TG_PIN_ITEM;
			reply.subkind = TG_PIN_TOPIC;
			reply.value = list[decltype(list.size())(a.first)].v;
		} else {
			Assert(a.kind == TG_PIN_LOOKUP && a.subkind == TG_PIN_FORUM_TOPIC);
			reply.kind = TG_PIN_KEY;
			reply.key = _state.bind(forum->topicFor(details::pinnedSigned(a.identity)));
		}
		return reply;
	});
}

void PinnedList::applyList(const std::vector<not_null<History *>> &list) {
	Expects(_state.info().filter != 0);
	auto command = TgPinnedCommand();
	command.kind = TG_PIN_APPLY;
	command.family = TG_PIN_HISTORIES;
	command.count = list.size();
	drivePinned(command, [&](const TgPinnedAction &a) {
		Assert(a.kind == TG_PIN_INPUT);
		auto reply = TgPinnedResponse();
		reply.kind = TG_PIN_ITEM;
		reply.subkind = TG_PIN_HISTORY;
		reply.key = _state.bind(list[a.first]);
		return reply;
	});
}

void PinnedList::reorder(Key key1, Key key2) {
	auto c = TgPinnedCommand();
	c.kind = TG_PIN_REORDER;
	c.first = _state.bind(key1);
	c.second = _state.bind(key2);
	drivePinned(c);
}

} // namespace Dialogs
