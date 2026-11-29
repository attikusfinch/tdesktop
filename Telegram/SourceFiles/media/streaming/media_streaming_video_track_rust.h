/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Streaming::VideoTrackRust {

struct FrameTiming {
	std::int64_t position;
	std::int64_t displayed;
};

enum class PrepareAction : std::int32_t {
	ReadFirst,
	ReadSecond,
	SwapAndReadSecond,
	SkipSecond,
	Present,
	Wait,
	SwapAndWait,
	InvalidDelay,
};

enum class MainAction : std::int32_t { Check, Display, Show };

extern "C" {
PrepareAction tg_streaming_video_prepare(
	FrameTiming first,
	FrameTiming second,
	bool awaitingShown,
	bool dropStale,
	std::int64_t trackTime,
	double speed,
	double (*round)(double),
	std::int64_t &delay);
std::int64_t tg_streaming_video_pending_check(
	FrameTiming first,
	FrameTiming second,
	bool dropStale,
	std::int64_t trackTime,
	double speed,
	double (*round)(double));
std::int64_t tg_streaming_video_display_deadline(
	std::int64_t position,
	std::int64_t trackTime,
	std::int64_t worldTime,
	std::int64_t addedDelay,
	double speed,
	double (*round)(double));
std::int64_t tg_streaming_video_main_transition(
	MainAction action,
	std::int64_t displayed,
	std::int64_t time,
	std::int32_t shownPhase);
}

} // namespace Media::Streaming::VideoTrackRust
