/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Stories::StoryViewerRust {

struct PhotoClock {
	std::int64_t started;
	std::int64_t paused;
	bool changed;
};

struct PhotoSample {
	std::int64_t elapsed;
	std::int64_t duration;
	bool finished;
};

enum class JumpTarget : std::int32_t {
	PreviousPeer,
	Story,
	NextPeer,
};

struct WaitingDelta {
	std::int32_t delta;
	bool changed;
};

struct PreloadOrder {
	std::int32_t indices[3];
	std::int32_t count;
};

extern "C" {

PhotoClock tdesktop_story_viewer_photo_clock(
	std::int64_t started,
	std::int64_t paused,
	std::int64_t now,
	bool pause);
PhotoSample tdesktop_story_viewer_photo_sample(
	std::int64_t started,
	std::int64_t now);
bool tdesktop_story_viewer_read_threshold(
	std::int64_t position,
	std::int64_t length,
	std::int32_t frequency,
	bool ended,
	bool stoppedOrStopping);
JumpTarget tdesktop_story_viewer_jump_target(
	std::int32_t index,
	std::int32_t count);
bool tdesktop_story_viewer_peer_read(std::int32_t index, std::int32_t count);
WaitingDelta tdesktop_story_viewer_waiting_delta(
	std::int32_t index,
	std::int32_t target,
	std::int32_t waiting);
bool tdesktop_story_viewer_album_load_more(std::int32_t remaining);
bool tdesktop_story_viewer_peers_load_more(std::int32_t remaining);
PreloadOrder tdesktop_story_viewer_preload_order(
	std::int32_t index,
	std::int32_t count);

} // extern "C"

} // namespace Media::Stories::StoryViewerRust
