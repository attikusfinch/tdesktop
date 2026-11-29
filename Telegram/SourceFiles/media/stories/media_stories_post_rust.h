/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Stories::StoryMediaPostRust {

struct VideoRect {
	double x;
	double y;
	double width;
	double height;
};

struct AnimatedExport {
	std::int64_t maxDuration;
	std::int32_t maxSide;
	bool enabled;
	bool silentLoop;
};

enum class Background : std::int32_t {
	Keep,
	Photo,
	Thumbnail,
};

extern "C" {

Background tdesktop_story_background(bool valid, bool video);
bool tdesktop_story_transform(std::int32_t angle, bool flipped);
VideoRect tdesktop_story_video_rect(
	double x,
	double y,
	double width,
	double aspectRatio);
std::int32_t tdesktop_story_output_side(
	std::int32_t photoWidth,
	std::int32_t photoHeight,
	std::int32_t thumbnailWidth,
	std::int32_t thumbnailHeight,
	bool videoBased,
	std::int32_t fullSide,
	std::int32_t reducedSide);
bool tdesktop_story_passthrough_size(
	std::int32_t width,
	std::int32_t height,
	std::int32_t photoWidth,
	std::int32_t photoHeight,
	std::int32_t videoWidth,
	std::int32_t videoHeight);
bool tdesktop_story_placement_fits(
	double widthDelta,
	double heightDelta,
	double xDelta,
	double yDelta);
bool tdesktop_story_video_edits_allow_copy(
	bool flipped,
	double volume,
	std::int64_t from,
	std::int64_t till,
	std::int64_t duration,
	double rotation,
	double scale);
bool tdesktop_story_video_probe_allows_copy(
	bool empty,
	bool h264,
	bool yuv420,
	std::int32_t rotation,
	bool hasAudio,
	bool audioRemuxable,
	std::int64_t duration,
	std::int64_t maxDuration,
	std::int64_t fileSize,
	std::int64_t maxFileSize);
bool tdesktop_story_canvas_touched(
	std::int32_t angle,
	bool flipped,
	bool cropped,
	bool positioned);
AnimatedExport tdesktop_story_animated_export(
	bool hasVideo,
	bool hasAnimatedOrSound,
	std::int32_t maxSide,
	std::int64_t maxDuration);
std::int64_t tdesktop_story_initial_trim(
	std::int64_t duration,
	std::int64_t maxDuration);

} // extern "C"

} // namespace Media::Stories::StoryMediaPostRust
