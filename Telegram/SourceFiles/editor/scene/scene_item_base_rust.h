/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::ItemBaseRust {

struct HandleRect {
	double x;
	double y;
	double size;
};

struct Limits {
	std::int32_t min;
	std::int32_t max;
};

struct Size {
	double horizontal;
	double vertical;
};

struct Stretch {
	double horizontal;
	double vertical;
	double aspectRatio;
};

extern "C" {

[[nodiscard]] HandleRect tdesktop_editor_item_handle_rect(
	double horizontal,
	double size,
	bool left);
[[nodiscard]] bool tdesktop_editor_item_drag_threshold(
	std::int32_t x,
	std::int32_t y,
	std::int32_t pressedX,
	std::int32_t pressedY,
	std::int32_t distance);
[[nodiscard]] Limits tdesktop_editor_item_size_limits(
	std::int32_t width,
	std::int32_t height,
	double maxRatio);
[[nodiscard]] double tdesktop_editor_item_limit_width(
	double horizontal,
	Limits limits);
[[nodiscard]] Size tdesktop_editor_item_aspect_size(
	double horizontal,
	double aspectRatio,
	std::int32_t minimum,
	bool verticalMinimumEnabled);
[[nodiscard]] Stretch tdesktop_editor_item_stretch(
	double horizontal,
	double vertical,
	Limits limits,
	bool verticalMinimumEnabled,
	bool allowBelowMinimum);
[[nodiscard]] bool tdesktop_editor_item_fits_minimum(
	double horizontal,
	double vertical,
	std::int32_t minimum,
	bool verticalMinimumEnabled);
[[nodiscard]] double tdesktop_editor_item_resize_width(
	double x,
	double y,
	bool left,
	Limits limits);
[[nodiscard]] double tdesktop_editor_item_rotation(
	double x,
	double y,
	bool left);

} // extern "C"

} // namespace Editor::ItemBaseRust
