/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::SharedChatFoldersBridge {

struct Candidate {
	std::uint64_t id;
	bool inaccessible;
	bool publicChannel;
};

struct Row {
	std::size_t index;
	bool inaccessible;
	bool previewable;
	bool checkable;
	bool selected;
	bool alreadyJoined;
};

enum class Click : std::uint8_t { Ignore, Check, Uncheck };
enum class InviteView : std::uint8_t {
	Invalid,
	AddingFilter,
	AddingChats,
	AllAdded,
};
enum class InviteLookup : std::uint8_t { New, Loaded, Reload };
enum class ImportClick : std::uint8_t { Close, Send, Ignore };
enum class RemoveRequest : std::uint8_t { Confirm, Wait, Replace, Send };
enum class ImportError : std::uint8_t {
	Other,
	ChannelsLimit,
	IncludeLimit,
	ShareableLimit,
	Expired,
	Flood,
};

extern "C" {
std::size_t td_shared_folder_rows(
	const Candidate *candidates,
	std::size_t primary,
	std::size_t total,
	bool removing,
	Row *output);
std::size_t td_shared_folder_count(
	const std::uint64_t *ids,
	std::size_t primary,
	std::size_t total,
	bool removing);
bool td_shared_folder_select_all(
	std::uint64_t id,
	const std::uint64_t *additional,
	std::size_t count,
	bool removing);
Click td_shared_folder_click(bool checkable, bool checked);
InviteView td_shared_folder_invite_view(bool hasFilter, bool hasMissing);
InviteLookup td_shared_folder_invite_lookup(bool hasFilter, bool loaded);
ImportClick td_shared_folder_import_click(bool hasSelection, bool importing);
bool td_shared_folder_join_updates(bool hasSlug);
bool td_shared_folder_hide_update(bool hasMissing);
bool td_shared_folder_skip_removal_picker(bool hasAll, bool hasSuggestions);
RemoveRequest td_shared_folder_remove_request(
	bool hasCandidates,
	bool pending,
	bool sameFilter);
bool td_shared_folder_leave_chats(bool hasSelection);
bool td_shared_folder_bad_link(std::int32_t code);
ImportError td_shared_folder_import_error(
	const std::uint16_t *text,
	std::size_t count);
} // extern "C"

} // namespace Api::SharedChatFoldersBridge
