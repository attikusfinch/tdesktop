/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::ZoomRust {

struct CanvasChange {
	double target;
	bool apply;
	bool haptic;
};

struct ItemChange {
	double scale;
	double ratio;
	bool apply;
};

struct Point {
	double x;
	double y;
};

struct Step {
	double zoom;
	bool animating;
};

struct Fit {
	double zoom;
	double ratioW;
	double ratioH;
};

extern "C" {

[[nodiscard]] double tdesktop_editor_zoom_wheel(double steps, bool fine);
[[nodiscard]] CanvasChange tdesktop_editor_zoom_canvas(
	double current,
	double factor,
	bool atLimit);
[[nodiscard]] ItemChange tdesktop_editor_zoom_item(
	double oldScale,
	double factor);
[[nodiscard]] Point tdesktop_editor_zoom_item_position(
	Point center,
	Point pos,
	double ratio);
[[nodiscard]] bool tdesktop_editor_zoom_item_haptic(
	double factor,
	bool applied,
	bool atLimit);
[[nodiscard]] Step tdesktop_editor_zoom_step(
	double shown,
	double target,
	std::int64_t elapsed);
[[nodiscard]] Fit tdesktop_editor_zoom_fit(
	std::int32_t width,
	std::int32_t height,
	std::int32_t rotatedWidth,
	std::int32_t rotatedHeight,
	bool flipped);

} // extern "C"

} // namespace Editor::ZoomRust
