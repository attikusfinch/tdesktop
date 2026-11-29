/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Encode::VideoAudioMixRust {

struct Span {
	std::int64_t offset;
	std::int64_t count;
};

extern "C" {

using FifoSize = std::int64_t (*)(void*);
using SkipFifo = bool (*)(void*, std::int64_t);
using MixerStep = bool (*)(void*);

std::int64_t tdesktop_video_audio_mix_seed(
	std::int64_t skip,
	std::int64_t timestamp,
	bool hasTimestamp);

Span tdesktop_video_audio_mix_decoded(
	std::int64_t *skipRemaining,
	std::int64_t samples,
	std::int64_t segment,
	std::int64_t pushed,
	bool loop);

bool tdesktop_video_audio_mix_rewind(
	std::int64_t segment,
	std::int64_t pushed,
	bool loop);

bool tdesktop_video_audio_mix_pad_at_eof(
	std::int64_t *padding,
	std::int64_t segment,
	std::int64_t pushed,
	bool loop);

std::int64_t tdesktop_video_audio_mix_silence(
	std::int64_t padding,
	std::int32_t rate);

bool tdesktop_video_audio_mix_silence_written(
	std::int64_t *padding,
	std::int64_t *pushed,
	std::int64_t count);

void tdesktop_video_audio_mix_reset(
	std::int64_t skip,
	std::int64_t *skipRemaining,
	std::int64_t *pushed,
	std::int64_t *padding,
	bool *seeded,
	bool *eof);

// A negative count represents a failed skip or decode.
Span tdesktop_video_audio_mix_prepare(
	std::int64_t pts,
	std::int32_t samples,
	std::int64_t start,
	std::int64_t limit,
	std::int64_t *consumed,
	void *context,
	FifoSize size,
	SkipFifo skip,
	MixerStep flushed,
	MixerStep decode);

void tdesktop_video_audio_mix_plane(
	float *destination,
	const float *source,
	std::int32_t offset,
	std::int32_t count,
	float gain);

} // extern "C"

} // namespace Media::Encode::VideoAudioMixRust
