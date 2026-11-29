/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::Streaming::FileRust {

enum class SeekBase : std::int32_t { Start, Current, End, Invalid };
enum class DurationSource : std::int32_t { Override, Stream, Unknown, Format };
enum class SeekTrack : std::int32_t { None, Video, Audio };
enum class PacketAction : std::int32_t { Drop, Queue, Flush };

struct Duration {
	std::int64_t value;
	bool keepCodec;
};

struct StartPlan {
	std::int64_t position;
	std::size_t videoCapacity;
	std::size_t audioCapacity;
	SeekTrack seekTrack;
};

struct PacketRoute {
	std::size_t limit;
	PacketAction action;
};

extern "C" {
std::int64_t tg_streaming_file_byte_seek(
	SeekBase base,
	std::int64_t current,
	std::int64_t size,
	std::int64_t offset,
	bool failed);
bool tg_streaming_file_accept_video(bool attachedPicture);
DurationSource tg_streaming_file_duration_source(
	std::int64_t overrideValue,
	bool hasStreamDuration,
	bool checkWebm,
	bool vp9,
	const char *formatName);
Duration tg_streaming_file_duration(std::int64_t duration);
StartPlan tg_streaming_file_start(
	bool seekable,
	std::int64_t position,
	bool hasVideo,
	std::int64_t videoDuration,
	bool hasAudio,
	std::int64_t audioDuration);
PacketRoute tg_streaming_file_route(bool found, std::size_t queued);
bool tg_streaming_file_wait(bool more, bool allowed);
bool tg_streaming_file_stop_at_end(bool more);
}

} // namespace Media::Streaming::FileRust
