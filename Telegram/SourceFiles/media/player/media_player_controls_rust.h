/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::PlayerControlsRust {

enum class RateAction : std::uint8_t {
	Unchanged,
	Restore,
	Audio,
	Video,
};

struct RateRequest {
	double rate;
	RateAction action;
};

enum class VolumeAction : std::uint8_t {
	Unchanged,
	Audio,
	RememberAudio,
	Video,
};

struct VolumeRequest {
	double volume;
	VolumeAction action;
};

extern "C" {
std::int64_t tdesktop_player_controls_skip(
	std::int64_t position,
	std::int64_t duration,
	bool forward);
RateRequest tdesktop_player_controls_rate_request(
	double rate,
	double actual,
	double minimum,
	double maximum,
	bool video,
	bool videoControllable);
VolumeRequest tdesktop_player_controls_volume_request(
	double volume,
	double fallback,
	double current,
	bool video);
} // extern "C"

} // namespace Media::PlayerControlsRust
