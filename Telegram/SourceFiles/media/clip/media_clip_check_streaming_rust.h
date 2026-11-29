/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Clip::StreamingSupportRust {

enum class HeaderAction : std::int32_t { Stop, Supported, Skip, ReadExtended };

struct AtomHeader {
	HeaderAction action;
	std::uint32_t length;
};

extern "C" {
AtomHeader tg_clip_streaming_header(
	const std::uint8_t *header,
	std::int32_t lastReadPosition);
std::int64_t tg_clip_streaming_next_position(
	std::int64_t position,
	std::int64_t size,
	std::uint32_t length,
	const std::uint8_t *extendedSize);
}

} // namespace Media::Clip::StreamingSupportRust
