/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::Audio::VoiceCodecFfi {

struct DurationWaveform;

extern "C" {
// Buffers are nonempty and borrowed for the call. Decode writes floor(8*n/5)
// values. Encode writes ceil(5*n/8) bytes.
void tg_voice_waveform_decode(
	const std::uint8_t *input,
	std::size_t inputLen,
	std::int8_t *output,
	std::size_t outputLen);
void tg_voice_waveform_encode(
	const std::int8_t *input,
	std::size_t inputLen,
	std::uint8_t *output,
	std::size_t outputLen);

// The duration byte budget and target bar count are positive.
DurationWaveform *tg_voice_counter_new(
	std::uint64_t expectedBytes,
	std::size_t targetBars);
void tg_voice_counter_free(DurationWaveform *state);
// Borrows a nonempty read. Width 0 consumes bytes without producing samples.
// Returns whether the duration byte budget calls for another read.
bool tg_voice_counter_push(
	DurationWaveform *state,
	const std::uint8_t *data,
	std::size_t len,
	std::uint8_t sampleBytes);
// Finish once, then write only if the returned output size is positive.
std::size_t tg_voice_counter_finish(DurationWaveform *state);
void tg_voice_counter_write(const DurationWaveform *state, std::int8_t *output);
} // extern "C"

} // namespace Media::Audio::VoiceCodecFfi
