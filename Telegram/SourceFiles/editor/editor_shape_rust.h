/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"

namespace Editor::ShapeGeometry {

struct Point {
	float64 x;
	float64 y;
};

struct Arrow {
	Point start;
	Point control;
	Point end;
	float64 headSide;
};

struct Triangle {
	Point points[3];
	bool valid;
};

struct Star {
	Point points[10];
};

struct Bubble {
	float64 bodyHeight;
	float64 rounding;
	Triangle tail;
};

extern "C" float64 tdesktop_editor_shape_star_aspect();
extern "C" Point tdesktop_editor_shape_size(
	float64 width,
	float64 height,
	float64 stroke);
extern "C" float64 tdesktop_editor_shape_rounding(float64 width, float64 height);
extern "C" Star tdesktop_editor_shape_star(
	Point center,
	float64 width,
	float64 height);
extern "C" Bubble tdesktop_editor_shape_bubble(
	Point origin,
	float64 width,
	float64 height,
	float64 direction);
enum class DragAction : uint8 {
	Wait,
	Bend,
	Stretch,
	Delegate,
};

extern "C" float64 tdesktop_editor_shape_direction(bool flipped);
extern "C" float64 tdesktop_editor_shape_clamp_bend(float64 bend);
extern "C" float64 tdesktop_editor_shape_frame_height(
	bool arrow,
	float64 height,
	float64 currentHeight);
extern "C" bool tdesktop_editor_shape_below_minimum(bool draft, bool fits);
extern "C" bool tdesktop_editor_shape_frame_aspect(
	float64 width,
	float64 height,
	float64 *aspect);
extern "C" bool tdesktop_editor_shape_arrow_aspect(
	bool arrow,
	float64 width,
	float64 stroke,
	float64 bend,
	float64 *aspect);
extern "C" bool tdesktop_editor_shape_arrow_bend(
	float64 width,
	float64 centerY,
	float64 y,
	float64 *bend);
extern "C" bool tdesktop_editor_shape_bend_handle_enabled(
	bool arrow,
	bool selected);
extern "C" DragAction tdesktop_editor_shape_drag_action(
	bool thresholdPassed,
	bool bendDragging,
	bool handling,
	bool shift,
	bool control);
extern "C" Point tdesktop_editor_shape_drag_size(
	bool arrow,
	Point position,
	float64 currentHeight);
extern "C" Arrow tdesktop_editor_shape_arrow(
	Point center,
	float64 width,
	float64 stroke,
	float64 bend,
	float64 direction);
extern "C" Point tdesktop_editor_shape_arrow_handle(Arrow arrow);
extern "C" Triangle tdesktop_editor_shape_arrow_head(Arrow arrow);
extern "C" bool tdesktop_editor_line_eraser_overlap(
	Point maskPosition,
	Point itemPosition,
	Point maskSize,
	Point itemSize,
	Point *localPosition);

} // namespace Editor::ShapeGeometry
