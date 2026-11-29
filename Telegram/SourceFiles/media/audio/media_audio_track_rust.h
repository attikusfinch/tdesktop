/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::Audio::TrackRust {

enum class SourceAction : std::int32_t {
	None,
	Update,
	Reattach,
};

struct PeakState {
	std::int32_t samples;
	std::uint16_t value;
};

extern "C" {
using EmitPeak = void (*)(void *, std::uint16_t);

void tdesktop_audio_track_push_peaks(
	PeakState *state,
	const void *data,
	std::size_t size,
	bool sixteenBit,
	std::int32_t samplesPerPeak,
	void *context,
	EmitPeak emit);
double tdesktop_audio_track_peak_at(
	bool active,
	const std::uint16_t *peaks,
	std::size_t count,
	std::uint16_t minimum,
	std::uint16_t maximum,
	std::int64_t samplesCount,
	std::int32_t framesPerPeak,
	std::int64_t position,
	std::int64_t when,
	std::int64_t updatedAt,
	std::int32_t rate);
bool tdesktop_audio_track_can_play(bool failed, bool empty);
bool tdesktop_audio_track_use_volume_override(double volume);
SourceAction tdesktop_audio_track_source_action(bool active, bool hasSource);
} // extern "C"

} // namespace Media::Audio::TrackRust
