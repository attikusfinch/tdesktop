/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::AudioTrimRust {

enum class Action : std::int32_t {
	Keep,
	Skip,
	Stop,
};

struct State {
	std::int64_t firstPts;
	std::int64_t firstDts;
	std::int64_t lastPts;
	std::int64_t lastDts;
	std::int64_t durationPts;
};

struct Packet {
	std::int64_t pts;
	std::int64_t dts;
	Action action;
};

extern "C" {
bool tdesktop_audio_trim_valid_range(std::int64_t from, std::int64_t till);
Packet tdesktop_audio_trim_packet(
	State *state,
	std::int64_t from,
	std::int64_t till,
	std::int64_t pts,
	std::int64_t dts,
	std::int64_t duration);
} // extern "C"

} // namespace Media::AudioTrimRust
