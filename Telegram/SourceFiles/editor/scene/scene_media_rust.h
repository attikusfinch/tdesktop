/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Editor::SceneMediaRust {

extern "C" {

[[nodiscard]] bool tdesktop_editor_scene_single_selection(std::size_t count);
[[nodiscard]] bool tdesktop_editor_scene_media_changed(
	const void *previous,
	const void *current);
[[nodiscard]] bool tdesktop_editor_scene_apply_sound(
	const void *clip,
	const void *selected,
	bool enabled);
[[nodiscard]] bool tdesktop_editor_scene_audio_sounding(
	bool hasAudio,
	double volume);
[[nodiscard]] bool tdesktop_editor_scene_eligible_clip(
	bool hasClip,
	bool normal);
[[nodiscard]] bool tdesktop_editor_scene_discard_audio(
	bool hasAudio,
	bool empty);
[[nodiscard]] bool tdesktop_editor_scene_change_audio_selection(
	bool requested,
	bool hasAudio,
	bool selected);
[[nodiscard]] bool tdesktop_editor_scene_change_duration_link(
	bool current,
	bool requested);
[[nodiscard]] bool tdesktop_editor_scene_unlink_durations(
	bool linked,
	bool canEqualize);
[[nodiscard]] bool tdesktop_editor_scene_positive_duration(std::int64_t duration);
[[nodiscard]] std::int64_t tdesktop_editor_scene_shortest_loop(
	std::int64_t shortest,
	std::int64_t duration);
[[nodiscard]] std::int64_t tdesktop_editor_scene_limit_duration(
	std::int64_t shortest,
	std::int64_t duration,
	std::int64_t from);
[[nodiscard]] std::int64_t tdesktop_editor_scene_trim_end(
	std::int64_t from,
	std::int64_t length);

} // extern "C"
} // namespace Editor::SceneMediaRust
