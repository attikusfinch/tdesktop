/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Export::Output::HtmlAnchorsRust {

inline constexpr auto kDirectBytes = 72;

struct Entry {
	const std::uint8_t *bytes;
	std::uint32_t size;
	std::uint32_t fragment;
	std::uint8_t digest[8]; // First eight SHA-256 bytes for long anchor names.
};

struct Id {
	std::uint32_t size;
	char bytes[140];
};

extern "C" void tg_export_html_resolve_anchors(
	const Entry *entries,
	std::uint32_t count,
	std::int32_t messageId,
	Id *ids);

} // namespace Export::Output::HtmlAnchorsRust
