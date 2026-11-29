/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::PhotoControlsRust {

enum class BarStep : std::uint8_t {
	ShowTarget,
	MoveCurrent,
	SwapBars,
};

struct TimelineLayout {
	std::int32_t width;
	std::int32_t left;
	std::int32_t shortestLeft;
};

struct ShortestFrames {
	std::int32_t from;
	std::int32_t to;
};

extern "C" {

[[nodiscard]] ShortestFrames tdesktop_editor_photo_controls_shortest_frames(
	bool active,
	std::int32_t frameCount);

[[nodiscard]] bool tdesktop_editor_photo_controls_mode_shows_bar(
	std::int32_t mode);
[[nodiscard]] bool tdesktop_editor_photo_controls_transform_bar(
	std::int32_t mode);
[[nodiscard]] bool tdesktop_editor_photo_controls_history_mode(
	std::int32_t mode);
[[nodiscard]] bool tdesktop_editor_photo_controls_animate_bar(
	bool paintVisible,
	bool transformVisible);
[[nodiscard]] BarStep tdesktop_editor_photo_controls_bar_step(
	bool sameBar,
	double progress);
[[nodiscard]] bool tdesktop_editor_photo_controls_legend_fits(
	std::int32_t barLeft,
	std::int32_t legendLeft,
	std::int32_t legendWidth);
[[nodiscard]] bool tdesktop_editor_photo_controls_timeline_shown(
	bool videoShown,
	bool audioShown);
[[nodiscard]] TimelineLayout tdesktop_editor_photo_controls_timeline_layout(
	std::int32_t barLeft,
	std::int32_t barWidth,
	std::int32_t skip,
	std::int32_t undoWidth,
	bool shortestShown,
	std::int32_t shortestWidth,
	std::int32_t redoWidth);
[[nodiscard]] bool tdesktop_editor_photo_controls_mask_rect(
	std::int32_t width,
	std::int32_t height);
[[nodiscard]] bool tdesktop_editor_photo_controls_accept_action_key(
	bool animating);
[[nodiscard]] bool tdesktop_editor_photo_controls_toggle_legend(
	bool autoRepeat);

} // extern "C"

} // namespace Editor::PhotoControlsRust
