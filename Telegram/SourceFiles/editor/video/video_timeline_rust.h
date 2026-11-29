/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Editor::VideoTimelineRust {

struct FrameStrip {
	std::int32_t count;
	std::int32_t width;
};

struct FrameSet {
	std::int64_t from;
	std::int64_t span;
	std::int32_t count;
	std::int32_t width;
	std::int32_t height;
};

struct FrameTile {
	std::int32_t width;
	std::int32_t sourceLeft;
};

extern "C" {

[[nodiscard]] FrameStrip tdesktop_video_timeline_strip(
	std::int32_t width,
	std::int32_t height,
	std::int32_t mediaWidth,
	std::int32_t mediaHeight);
[[nodiscard]] std::int32_t tdesktop_video_timeline_preview_width(
	std::int32_t width,
	std::int32_t scaledWidth);
[[nodiscard]] bool tdesktop_video_timeline_cache_over_limit(std::size_t size);
[[nodiscard]] bool tdesktop_video_timeline_matches(
	FrameSet wanted,
	FrameSet candidate);
[[nodiscard]] std::int64_t tdesktop_video_timeline_sample(
	FrameSet set,
	std::int32_t index);
[[nodiscard]] std::int64_t tdesktop_video_timeline_boundary(
	FrameSet set,
	std::int32_t index);
[[nodiscard]] std::int32_t tdesktop_video_timeline_slot(
	std::int32_t left,
	std::int32_t right,
	std::int32_t stripLeft,
	std::int32_t stripRight);
[[nodiscard]] FrameTile tdesktop_video_timeline_tile(
	std::int32_t slot,
	std::int32_t natural);
[[nodiscard]] std::int32_t tdesktop_video_timeline_cover_y(
	std::int32_t stripY,
	std::int32_t overflow,
	std::int32_t outline,
	std::int32_t skip,
	std::int32_t activeSize);
[[nodiscard]] bool tdesktop_video_timeline_cover_visible(
	std::int32_t x,
	std::int32_t stripLeft,
	std::int32_t stripRight);
[[nodiscard]] std::int64_t tdesktop_video_timeline_seek_delay(bool timerActive);
[[nodiscard]] std::int64_t tdesktop_video_timeline_resume(
	std::int64_t latest,
	std::int64_t from,
	std::int64_t till);

} // extern "C"
} // namespace Editor::VideoTimelineRust
