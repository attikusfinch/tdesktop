/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::Streaming::AudioTrackRust {

enum class BatchAction : std::int32_t { Ignore, End, Decode };
enum class FrameAction : std::int32_t { Fail, Wait, UseSkipped, Start, Skip };
enum class MixerAction : std::int32_t { Ignore, Finish, Fail, Publish };

extern "C" {
BatchAction tg_streaming_audio_batch(std::size_t count, bool firstEmpty);
FrameAction tg_streaming_audio_frame(
	std::int32_t error,
	std::int32_t eof,
	std::int32_t again,
	bool readTillEnd,
	bool hasSkipped,
	std::int64_t position,
	std::int64_t unknown,
	std::int64_t requested);
std::int64_t tg_streaming_audio_received(
	bool readTillEnd,
	std::int64_t duration,
	std::int64_t started);
MixerAction tg_streaming_audio_mixer_update(std::int32_t state);
std::int64_t tg_streaming_audio_position(
	std::int64_t samples,
	std::int32_t frequency,
	std::int64_t duration);
}

} // namespace Media::Streaming::AudioTrackRust
