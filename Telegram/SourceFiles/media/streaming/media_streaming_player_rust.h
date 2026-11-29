/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Streaming::PlayerRust {

enum class Stage : std::int32_t { Uninitialized, Initializing, Ready, Started };
enum class Status : std::int32_t {
	Stopped, Initializing, Playing, Paused, Finished, Failed,
};
enum class PauseAction : std::int32_t { None, Start, Apply };
enum class ReadyAction : std::int32_t { Wait, Fail, Publish };
enum class ReadAction : std::int32_t { Stop, Continue, Loop, Invalid };

struct Lifecycle {
	Stage stage = Stage::Uninitialized;
	bool userPaused = false;
	bool buffering = false;
	bool paused = false;
	bool audioFinished = false;
	bool videoFinished = false;
};

struct Track {
	std::int64_t position;
	std::int64_t received;
	std::int64_t duration;
};

struct Buffer {
	Track audio;
	Track video;
	bool hasAudio;
	bool hasVideo;
	bool loop;
	bool remote;
};

struct Receive {
	std::int64_t received;
	bool publish;
};

struct Seek {
	std::int64_t previous;
	std::int64_t position;
};

extern "C" {
Status tg_streaming_player_status(
	Lifecycle state,
	bool audio,
	bool video,
	bool failed);
PauseAction tg_streaming_player_pause(Lifecycle &state);
ReadyAction tg_streaming_player_ready(
	Buffer buffer,
	bool requireAudio,
	bool requireVideo);
bool tg_streaming_player_complete(
	Lifecycle &state,
	bool audioEvent,
	bool otherPresent);
bool tg_streaming_player_buffer(Buffer buffer);
bool tg_streaming_player_hold_reading(Buffer buffer);
Receive tg_streaming_player_receive(Track track, std::int64_t position);
std::int64_t tg_streaming_player_merge(Track current, Track incoming);
std::int64_t tg_streaming_player_received(
	Track audio,
	Track video,
	std::int64_t duration,
	std::int64_t previous,
	bool loop);
std::int64_t tg_streaming_player_position(
	std::int64_t position,
	std::int64_t duration,
	bool loop);
std::int64_t tg_streaming_player_preloaded(
	std::int64_t received,
	std::int64_t previous,
	std::int64_t duration,
	bool loop);
Seek tg_streaming_player_seek(
	std::int64_t position,
	std::int64_t oldPosition,
	std::int64_t received,
	bool sameMode,
	bool seekable);
ReadAction tg_streaming_player_read(
	bool loop,
	bool eof,
	bool paused,
	std::int64_t duration);
}

} // namespace Media::Streaming::PlayerRust
