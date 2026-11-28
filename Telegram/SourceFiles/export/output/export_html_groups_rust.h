/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Export::Output::HtmlGroupsRust {

struct Message {
	std::uint64_t fromId;
	std::uint64_t viaBotId;
	std::uint64_t forwardedFromId;
	std::int64_t localDay;
	std::int32_t date;
	std::int32_t forwardedDate;
	std::uint8_t forwarded;
	std::uint8_t showForwardedAsOriginal;
	std::uint8_t forwardedFromUser;
	std::uint8_t hasForwardedName;
	std::uint8_t sameForwardedName = 0;
	std::uint8_t startsNextPage = 0;
};

struct Grouping {
	std::uint8_t messageWrap;
	std::uint8_t forwardedWrap;
	std::uint8_t dateMarker;
};

extern "C" void tg_export_html_group_slice(
	const Message *seed,
	const Message *messages,
	std::uint32_t count,
	Grouping *groupings);

} // namespace Export::Output::HtmlGroupsRust
