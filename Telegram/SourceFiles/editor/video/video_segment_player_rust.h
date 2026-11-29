/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::VideoSegmentPlayerRust {

struct Segment {
	std::int64_t from;
	std::int64_t till;
};

enum class PlaybackMode : std::uint8_t {
	Audio,
	Both,
	Video,
};

enum class PositionAction : std::uint8_t {
	Hold,
	Repeat,
	Publish,
};

extern "C" {

[[nodiscard]] Segment tdesktop_video_segment_player_segment(
	std::int64_t from,
	std::int64_t till);
[[nodiscard]] bool tdesktop_video_segment_player_held(bool paused, bool seeking);
[[nodiscard]] bool tdesktop_video_segment_player_restart_outside(
	Segment segment,
	std::int64_t position,
	bool held);
[[nodiscard]] std::int64_t tdesktop_video_segment_player_clamp(
	Segment segment,
	std::int64_t position);
[[nodiscard]] bool tdesktop_video_segment_player_use_sound(
	bool audio,
	bool sound,
	bool soundFailed);
[[nodiscard]] PlaybackMode tdesktop_video_segment_player_mode(
	bool audio,
	bool sound,
	bool soundFailed);
[[nodiscard]] bool tdesktop_video_segment_player_change_sound(
	bool audio,
	bool current,
	bool requested);
[[nodiscard]] PositionAction tdesktop_video_segment_player_position(
	Segment segment,
	std::int64_t position,
	bool held);

} // extern "C"
} // namespace Editor::VideoSegmentPlayerRust
