/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::View::PlaybackControlsRust {

enum class Chapter : std::int32_t {
	Next,
	Previous,
	Current,
};

struct TimeText {
	std::int64_t already;
	std::int64_t left;
};

struct PlaybackTime {
	TimeText text;
	std::int64_t durationMs;
};

extern "C" {
bool tdesktop_playback_controls_has_divider(double position);
std::int32_t tdesktop_playback_controls_chapter(
	const double *positions,
	std::size_t count,
	double progress,
	Chapter chapter);
std::int64_t tdesktop_playback_controls_seek(
	double progress,
	std::int64_t durationMs,
	std::int64_t previousMs,
	bool finished);
double tdesktop_playback_controls_buffered(
	std::int64_t ready,
	std::int64_t total,
	std::int64_t header);
bool tdesktop_playback_controls_show_download(
	std::int64_t ready,
	std::int64_t total);
std::int32_t tdesktop_playback_controls_download_percent(
	std::int64_t ready,
	std::int64_t total);
PlaybackTime tdesktop_playback_controls_time(
	std::int64_t position,
	std::int64_t length,
	std::int32_t frequency,
	bool stoppedAtEnd,
	bool stoppedOrStopping);
TimeText tdesktop_playback_controls_seek_time(
	std::int64_t position,
	std::int64_t duration);
} // extern "C"

} // namespace Media::View::PlaybackControlsRust
