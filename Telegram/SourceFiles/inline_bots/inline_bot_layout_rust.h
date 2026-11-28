/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct InlineBotLayoutSize {
	std::int32_t width;
	std::int32_t height;
};

// Both buffers have count entries and may be null when count is zero.
extern "C" std::size_t tdesktop_inline_group_ends(
	const std::uint8_t *fullLines,
	std::size_t count,
	std::size_t *ends);

extern "C" InlineBotLayoutSize tdesktop_inline_scale_down(
	InlineBotLayoutSize size,
	InlineBotLayoutSize box);

extern "C" std::int32_t tdesktop_inline_media_width(
	InlineBotLayoutSize size,
	std::int32_t cellHeight,
	std::int32_t minWidth);

extern "C" InlineBotLayoutSize tdesktop_inline_media_frame(
	InlineBotLayoutSize size,
	InlineBotLayoutSize cell,
	std::int32_t maxStickerSize);

extern "C" InlineBotLayoutSize tdesktop_inline_game_frame(
	InlineBotLayoutSize size,
	InlineBotLayoutSize previous,
	std::int32_t thumb);

extern "C" std::int32_t tdesktop_inline_text_row_height(
	std::int32_t titleHeight,
	std::int32_t descriptionHeight,
	std::int32_t titleLineHeight,
	std::int32_t bodyLineHeight,
	std::int32_t hasUrl,
	std::int32_t thumb,
	std::int32_t padding);
