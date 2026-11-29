/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::VideoClipRust {

struct Trim {
	std::int64_t from;
	std::int64_t till;
};

extern "C" {

[[nodiscard]] Trim tdesktop_editor_video_clip_trim(
	Trim trim,
	std::int64_t duration);
[[nodiscard]] std::int64_t tdesktop_editor_video_clip_loop_duration(
	Trim trim,
	std::int64_t duration);
[[nodiscard]] double tdesktop_editor_video_clip_volume(double volume);
[[nodiscard]] bool tdesktop_editor_video_clip_sounding(
	bool hasAudio,
	double volume);
[[nodiscard]] bool tdesktop_editor_video_clip_sound_enabled(
	bool enabled,
	bool hasAudio);
[[nodiscard]] bool tdesktop_editor_video_clip_at_initial_state(
	Trim initialTrim,
	double initialVolume,
	Trim currentTrim,
	double currentVolume,
	std::int64_t duration);
[[nodiscard]] bool tdesktop_editor_video_clip_background_locked(
	bool background,
	bool locked);

} // extern "C"
} // namespace Editor::VideoClipRust
