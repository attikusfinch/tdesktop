/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Export::Dialogs {

struct Plan {
	std::int32_t *splits;
	std::size_t splitsCount;
	std::uint32_t fullChatsMask;
	std::int32_t folderNumber = 0;
	std::uint8_t onlyMyMessages = 0;
};

extern "C" std::int32_t desktop_export_finalize_dialogs(
	Plan *plans,
	std::size_t chatsCount,
	std::size_t leftCount,
	std::uint32_t fullChats,
	std::uint8_t singlePeer);

} // namespace Export::Dialogs
