/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "dialogs/dialogs_main_list.h"

#include "data/data_changes.h"
#include "data/data_session.h"
#include "data/data_chat_filters.h"
#include "main/main_session.h"
#include "history/history_unread_things.h"
#include "history/history.h"

namespace Dialogs {

MainList::MainList(
	not_null<Main::Session*> session,
	FilterId filterId,
	rpl::producer<int> pinnedLimit)
: _filterId(filterId)
, _all(SortMode::Date, filterId)
, _pinned(filterId, 1) {
	std::move(
		pinnedLimit
	) | rpl::on_next([=](int limit) {
		_pinned.setLimit(std::max(limit, 1));
	}, _lifetime);

	session->changes().realtimeNameUpdates(
	) | rpl::on_next([=](const Data::NameUpdate &update) {
		_all.peerNameChanged(_filterId, update.peer, update.oldFirstLetters);
	}, _lifetime);
}

MainList::MainList(MainList &&other)
: _filterId(std::move(other._filterId))
, _all(std::move(other._all))
, _pinned(std::move(other._pinned))
, _unread(std::move(other._unread))
, _unreadStateChanges(std::move(other._unreadStateChanges))
, _fullListSize(std::move(other._fullListSize))
, _lifetime(std::move(other._lifetime)) {
}

MainList &MainList::operator=(MainList &&other) {
	_filterId = std::move(other._filterId);
	_all = std::move(other._all);
	_pinned = std::move(other._pinned);
	_unread.copyPart(other._unread, 0);
	_unreadStateChanges = std::move(other._unreadStateChanges);
	_fullListSize = std::move(other._fullListSize);
	_unread.copyPart(other._unread, 1);
	_lifetime = std::move(other._lifetime);
	return *this;
}

bool MainList::empty() const {
	return _all.empty();
}

bool MainList::loaded() const {
	return _unread.snapshot().loaded != 0;
}

void MainList::setLoaded(bool loaded) {
	if (this->loaded() == loaded) {
		return;
	}
	const auto recomputer = gsl::finally([&] {
		recomputeFullListSize();
	});
	const auto notifier = unreadStateChangeNotifier(true);
	auto command = TgMainListCommand();
	command.operation = TG_MAIN_LIST_LOADED;
	command.flag = loaded;
	_unread.apply(command);
}

void MainList::setAllAreMuted(bool allAreMuted) {
	if ((_unread.snapshot().all_are_muted != 0) == allAreMuted) {
		return;
	}
	const auto notifier = unreadStateChangeNotifier(true);
	auto command = TgMainListCommand();
	command.operation = TG_MAIN_LIST_MUTED;
	command.flag = allAreMuted;
	_unread.apply(command);
}

void MainList::setCloudListSize(int size) {
	if (_unread.snapshot().cloud_list_size == size) {
		return;
	}
	auto command = TgMainListCommand();
	command.operation = TG_MAIN_LIST_SIZE;
	command.values[0] = size;
	_unread.apply(command);
	recomputeFullListSize();
}

const rpl::variable<int> &MainList::fullSize() const {
	return _fullListSize;
}

void MainList::clear() {
	const auto recomputer = gsl::finally([&] {
		recomputeFullListSize();
	});
	const auto notifier = unreadStateChangeNotifier(true);
	_pinned.clear();
	_all.clear();
	auto command = TgMainListCommand();
	command.operation = TG_MAIN_LIST_CLEAR;
	_unread.apply(command);
}

RowsByLetter MainList::addEntry(Key key) {
	const auto result = _all.addToEnd(key);

	const auto unread = key.entry()->chatListUnreadState();
	unreadEntryChanged(unread, true);
	recomputeFullListSize();

	return result;
}

void MainList::removeEntry(Key key) {
	_all.remove(key);

	const auto unread = key.entry()->chatListUnreadState();
	unreadEntryChanged(unread, false);
	recomputeFullListSize();
}

void MainList::recomputeFullListSize() {
	_fullListSize = _unread.fullSize(_all.size());
}

void MainList::unreadStateChanged(
		const UnreadState &wasState,
		const UnreadState &nowState) {
	auto command = TgMainListCommand();
	command.operation = TG_MAIN_LIST_STATE;
	command.a = details::MainListUnread::encode(wasState);
	command.b = details::MainListUnread::encode(nowState);
	const auto policy = _unread.policy(command);
	const auto notifier = unreadStateChangeNotifier(policy.notify != 0);
	_unread.apply(command);
}

void MainList::unreadEntryChanged(
		const Dialogs::UnreadState &state,
		bool added) {
	auto command = TgMainListCommand();
	command.operation = TG_MAIN_LIST_ENTRY;
	command.flag = added;
	command.a = details::MainListUnread::encode(state);
	const auto policy = _unread.policy(command);
	if (!policy.apply) {
		return;
	}
	const auto notifier = unreadStateChangeNotifier(policy.notify != 0);
	_unread.apply(command);
}

void MainList::updateCloudUnread(const MTPDdialogFolder &data) {
	const auto notifier = unreadStateChangeNotifier(!loaded());
	auto command = TgMainListCommand();
	command.operation = TG_MAIN_LIST_CLOUD;
	command.values[0] = data.vunread_muted_messages_count().v;
	command.values[1] = data.vunread_unmuted_messages_count().v;
	command.values[2] = data.vunread_muted_peers_count().v;
	command.values[3] = data.vunread_unmuted_peers_count().v;
	_unread.apply(command);
}

bool MainList::cloudUnreadKnown() const {
	return _unread.snapshot().cloud.known != 0;
}

UnreadState MainList::unreadState() const {
	const auto s = _unread.snapshot();
#ifdef Q_OS_WIN
	// Preserve the original volatile evaluation, in the original order.
	const auto &v = s.local.counters;
	[[maybe_unused]] volatile auto touch = 0
		+ v[4] + v[5] + v[0] + v[1] + v[2] + v[3] + v[6] + v[7] + v[8];
#endif
	return details::MainListUnread::decode(s.view);
}

rpl::producer<UnreadState> MainList::unreadStateChanges() const {
	return _unreadStateChanges.events();
}

not_null<IndexedList*> MainList::indexed() {
	return &_all;
}

not_null<const IndexedList*> MainList::indexed() const {
	return &_all;
}

not_null<PinnedList*> MainList::pinned() {
	return &_pinned;
}

not_null<const PinnedList*> MainList::pinned() const {
	return &_pinned;
}

} // namespace Dialogs
