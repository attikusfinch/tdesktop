/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "editor/editor_zoom_rust.h"

namespace Editor::PaintCanvasRust {

struct Point {
	double x;
	double y;
};

enum class Pan : std::int32_t {
	Disabled,
	Items,
	Canvas,
};

extern "C" {

[[nodiscard]] bool tdesktop_editor_paint_canvas_outer_geometry(double zoom);
[[nodiscard]] bool tdesktop_editor_paint_canvas_recenter(
	double fitZoom,
	bool viewportEmpty,
	double zoom);
[[nodiscard]] Pan tdesktop_editor_paint_canvas_pan(bool fixedCrop, double zoom);
[[nodiscard]] ZoomRust::CanvasChange tdesktop_editor_paint_canvas_target(
	double shown,
	double target,
	bool animating,
	double factor,
	bool atLimit);
[[nodiscard]] Point tdesktop_editor_paint_canvas_scale(
	double ratioW,
	double ratioH,
	double zoom);
[[nodiscard]] Point tdesktop_editor_paint_canvas_anchor_center(
	Point center,
	Point sceneAtFocus,
	Point anchor);
[[nodiscard]] Point tdesktop_editor_paint_canvas_anchor_residual(
	Point focus,
	Point landed);
[[nodiscard]] double tdesktop_editor_paint_canvas_message_width(
	Point scene,
	Point bubble,
	double referenceWidth);
[[nodiscard]] double tdesktop_editor_paint_canvas_media_width(
	Point scene,
	Point media);

} // extern "C"

} // namespace Editor::PaintCanvasRust
