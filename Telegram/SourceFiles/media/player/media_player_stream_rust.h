/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

extern "C" {
std::int64_t tdesktop_player_stream_saved_position(
	std::int64_t position,
	std::int64_t length,
	std::int32_t frequency,
	bool isVideo,
	bool pausedAtEndOrStopped,
	std::int64_t timeUnknown);
double tdesktop_player_stream_seek_target(
	double progress,
	std::int64_t firstDuration,
	std::int64_t secondDuration,
	std::int64_t durationUnavailable);
} // extern "C"
