/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Calls::VolumeItemBridge {

struct Thresholds {
	float quiet, medium, loud;
};

struct Progress {
	bool muted, changeVolume;
};

enum class Finish : std::uint8_t {
	Mute,
	Restore,
	Unmute,
	ChangeVolume,
};

enum class ParticipantUpdate : std::uint8_t {
	MuteOnly,
	Reconcile,
	ApplyCloud,
};

struct Color {
	std::uint32_t from, to;
	double progress;
};

extern "C" {
Thresholds tdesktop_call_volume_thresholds();
float tdesktop_call_volume_initial_arc(std::int32_t volume, std::int32_t max);
Progress tdesktop_call_volume_progress(double value);
Finish tdesktop_call_volume_finish(bool cloudMuted, bool muted);
ParticipantUpdate tdesktop_call_volume_participant(
	std::int32_t volume,
	const bool *waiting);
bool tdesktop_call_volume_reconcile(
	double local,
	std::int32_t incoming,
	const std::int32_t *cloud);
bool tdesktop_call_volume_cloud_changed(std::int32_t previous, std::int32_t next);
std::int32_t tdesktop_call_volume_displayed(std::int32_t volume, bool muted);
double tdesktop_call_volume_adjust(double value, const bool *canMute);
double tdesktop_call_volume_percent(double value);
double tdesktop_call_volume_scaled(double value, std::int32_t max);
double tdesktop_call_volume_ratio(std::int32_t volume, std::int32_t max);
Color tdesktop_call_volume_color(double value);
}

} // namespace Calls::VolumeItemBridge
