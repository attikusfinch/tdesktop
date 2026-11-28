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
	InlineBotLayoutSize bounds);

struct InlineBotTextRow {
	std::int32_t height;
	std::int32_t descriptionTop;
	std::int32_t descriptionLines;
	std::int32_t urlTop;
};

extern "C" InlineBotTextRow tdesktop_inline_text_row_height(
	std::int32_t titleHeight,
	std::int32_t descriptionHeight,
	std::int32_t titleLineHeight,
	std::int32_t bodyLineHeight,
	std::int32_t hasUrl,
	std::int32_t thumb,
	std::int32_t padding);

enum class InlineBotFileFormat : std::int32_t {
	Unchanged,
	Size,
	DurationAndSize,
	GifAndSize,
	Duration,
	Gif,
	Failed,
	Progress,
	Played,
};

struct InlineBotFileStatusInput {
	std::int64_t previousSize;
	std::int64_t offset;
	std::int64_t position;
	std::int64_t length;
	std::int64_t durationMs;
	std::int32_t frequency;
	std::uint8_t failed;
	std::uint8_t uploading;
	std::uint8_t loading;
	std::uint8_t loaded;
	std::uint8_t playing;
	std::uint8_t showPause;
	std::uint8_t seeking;
};

struct InlineBotFileStatus {
	std::int64_t size;
	std::int64_t elapsed;
	std::int32_t duration;
	InlineBotFileFormat format;
	std::uint8_t showPause;
};

extern "C" InlineBotFileStatus tdesktop_inline_file_status(
	const InlineBotFileStatusInput *input);
