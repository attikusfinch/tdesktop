/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::PlayerProgressRust {

struct Samples {
	std::int64_t position;
	std::int64_t availableTill;
	double progress;
	double availableTillProgress;
};

struct TimeText {
	std::int64_t durationMs;
	std::int64_t displaySeconds;
};

extern "C" {
Samples tdesktop_player_progress_samples(
	std::int64_t position,
	std::int64_t length,
	std::int64_t receivedTill,
	double loadedTillPercent,
	bool stoppedAtEnd,
	bool stoppedOrStopping);
double tdesktop_player_progress_animation_target(
	std::int64_t position,
	std::int64_t length,
	std::int32_t frequency,
	std::int64_t horizonMs);
TimeText tdesktop_player_progress_time_text(
	std::int64_t position,
	std::int64_t length,
	std::int32_t frequency,
	bool stoppedOrStopping,
	std::int64_t fallbackDurationMs);
std::int64_t tdesktop_player_progress_seek_position(
	double progress,
	std::int64_t durationMs);
} // extern "C"

} // namespace Media::PlayerProgressRust
