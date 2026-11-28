/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_groups.h"

#include "data/data_groups_bridge.h"
#include "data/data_media_types.h"
#include "data/data_session.h"
#include "history/history_item.h"

#include <algorithm>

namespace Data {
namespace {

extern "C" {

std::int64_t GroupIdAt(const void *items, std::size_t index) {
	return (*static_cast<const HistoryItemsList*>(items))[index]->id.bare;
}

const void *GroupItemAt(const void *items, std::size_t index) {
	return (*static_cast<const HistoryItemsList*>(items))[index].get();
}

void GroupCopyItem(void *items, std::size_t to, std::size_t from) {
	auto &list = *static_cast<HistoryItemsList*>(items);
	list[to] = list[from];
}

bool GroupHasText(const void *items, std::size_t index) {
	return !(*static_cast<const HistoryItemsList*>(items))[index]->emptyText();
}

} // extern "C"

} // namespace

Groups::Groups(not_null<Session*> data) : _data(data) {
}

bool Groups::isGrouped(not_null<const HistoryItem*> item) const {
	if (!item->groupId()) {
		return false;
	}
	const auto media = item->media();
	return media && media->canBeGrouped();
}

bool Groups::isGroupOfOne(not_null<const HistoryItem*> item) const {
	if (const auto groupId = item->groupId()) {
		const auto i = _groups.find(groupId);
		return (i != _groups.end()) && (i->second.items.size() == 1);
	}
	return false;
}

void Groups::registerMessage(not_null<HistoryItem*> item) {
	if (!isGrouped(item)) {
		return;
	}
	const auto i = _groups.emplace(item->groupId(), Group()).first;
	auto &items = i->second.items;
	auto position = std::size_t();
	if (tdesktop_message_groups_register(
			&items, items.size(), item->id.bare, GroupIdAt, &position)) {
		items.insert(begin(items) + position, item);
		if (items.size() > 1) {
			refreshViews(items);
		}
	}
}

void Groups::unregisterMessage(not_null<const HistoryItem*> item) {
	const auto groupId = item->groupId();
	if (!groupId) {
		return;
	}
	const auto i = _groups.find(groupId);
	if (i != end(_groups)) {
		auto &items = i->second.items;
		const auto kept = tdesktop_message_groups_remove(
			&items, items.size(), item.get(), GroupItemAt, GroupCopyItem);
		if (kept != items.size()) {
			items.erase(begin(items) + kept, end(items));
			if (!items.empty()) {
				refreshViews(items);
			} else {
				_groups.erase(i);
			}
		}
	}
}

void Groups::refreshMessage(
		not_null<HistoryItem*> item,
		bool justRefreshViews) {
	if (!isGrouped(item)) {
		unregisterMessage(item);
		_data->requestItemViewRefresh(item);
		return;
	}
	if (!item->isRegular() && !item->isScheduled() && !item->isUploading()) {
		return;
	}
	const auto groupId = item->groupId();
	const auto i = _groups.find(groupId);
	if (i == end(_groups)) {
		registerMessage(item);
		return;
	}
	auto &items = i->second.items;

	if (justRefreshViews) {
		refreshViews(items);
		return;
	}

	auto current = std::size_t();
	auto position = std::size_t();
	tdesktop_message_groups_reposition(
		&items,
		items.size(),
		item.get(),
		item->id.bare,
		GroupIdAt,
		GroupItemAt,
		&current,
		&position);
	if (current == items.size()) {
		items.insert(begin(items) + position, item);
	} else if (position == items.size()) {
		Unexpected("Position of item in Groups::refreshMessage().");
	} else if (position == current) {
		return;
	} else if (position > current) {
		std::rotate(
			begin(items) + current,
			begin(items) + current + 1,
			begin(items) + position + 1);
	} else {
		std::rotate(
			begin(items) + position,
			begin(items) + current,
			begin(items) + current + 1);
	}
	refreshViews(items);
}

const Group *Groups::find(not_null<const HistoryItem*> item) const {
	const auto groupId = item->groupId();
	if (!groupId) {
		return nullptr;
	}
	const auto i = _groups.find(groupId);
	if (i != _groups.end()) {
		const auto &result = i->second;
		if (result.items.size() > 1) {
			return &result;
		}
	}
	return nullptr;
}

void Groups::refreshViews(const HistoryItemsList &items) {
	if (items.empty()) {
		return;
	}
	for (const auto &item : items) {
		_data->requestItemViewRefresh(item);
		item->invalidateChatListEntry();
	}
}

not_null<HistoryItem*> Groups::findItemToEdit(
		not_null<HistoryItem*> item) const {
	const auto group = find(item);
	if (!group) {
		return item;
	}
	const auto &list = group->items;
	return list[tdesktop_message_groups_edit(
		&list, list.size(), GroupHasText)];
}

} // namespace Data
