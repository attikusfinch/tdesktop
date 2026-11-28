/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::View::PlaybackProgressRust {

struct AnimationTarget {
	double value;
	bool animated;
};

enum class AvailableUpdate : std::int32_t {
	Retarget,
	StartFromProgress,
	Clear,
};

extern "C" {
bool tdesktop_media_playback_progress_changed(
	std::int64_t length,
	std::int64_t previousLength,
	std::int64_t position,
	std::int64_t previousPosition,
	bool wasLoading);
AnimationTarget tdesktop_media_playback_progress_target(
	std::int64_t length,
	std::int64_t previousLength,
	std::int64_t position,
	std::int64_t previousPosition,
	std::int32_t frequency,
	std::int64_t durationMs,
	double current,
	double progress);
AvailableUpdate tdesktop_media_playback_progress_available_update(
	double value,
	double currentAvailable,
	double currentProgress);
double tdesktop_media_playback_progress_fraction(
	double now,
	std::int64_t started,
	std::int64_t durationMs,
	bool disabled);
} // extern "C"

} // namespace Media::View::PlaybackProgressRust
