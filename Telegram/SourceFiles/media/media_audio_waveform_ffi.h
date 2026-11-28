/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::Audio::WaveformFfi {

struct LoadedWaveform;
struct CaptureWaveform;

// Buffers have count elements, are aligned for their element type, and are
// borrowed for the call. Finish requires a positive output count.
extern "C" {
LoadedWaveform *tg_waveform_load_new();
void tg_waveform_load_free(LoadedWaveform *state);
void tg_waveform_load_push(
	LoadedWaveform *state,
	const std::int16_t *samples,
	std::size_t count,
	std::int32_t rate);
// Prepare once after decoding. Finish only if it returns true.
bool tg_waveform_load_prepare(LoadedWaveform *state, bool read);
std::uint16_t tg_waveform_load_finish(
	LoadedWaveform *state,
	std::uint16_t *bars,
	std::size_t count);

CaptureWaveform *tg_waveform_capture_new();
void tg_waveform_capture_free(CaptureWaveform *state);
void tg_waveform_capture_reset(CaptureWaveform *state);
void tg_waveform_capture_push(
	CaptureWaveform *state,
	std::int16_t *samples,
	std::size_t count,
	std::int32_t position,
	std::int32_t skip,
	std::int32_t fade,
	std::int32_t spanSize);
// Snapshots completed spans without consuming them.
bool tg_waveform_capture_finish(
	const CaptureWaveform *state,
	std::int8_t *bars,
	std::size_t count);
std::uint16_t tg_waveform_capture_level(
	const std::int16_t *samples,
	std::size_t count,
	std::int32_t position,
	std::int32_t skip,
	std::int32_t fade,
	std::uint16_t peak);
void tg_waveform_capture_fade_out(
	std::int16_t *samples,
	std::size_t count);
} // extern "C"

} // namespace Media::Audio::WaveformFfi
