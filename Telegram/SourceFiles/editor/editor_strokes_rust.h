/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Editor::Strokes {

struct Point {
	double x;
	double y;
};

struct Sample {
	Point position;
	double pressure;
	std::int64_t time;
};

struct Rect {
	double x;
	double y;
	double width;
	double height;
};

struct Bounds {
	double left;
	double top;
	double right;
	double bottom;
};

extern "C" {

std::int32_t tg_editor_stroke_steps(Point from, Point to, double zoom);

void tg_editor_stroke_resample(
	Sample from,
	Sample to,
	Sample *output,
	std::int32_t steps);

double tg_editor_stroke_smooth(
	Sample *samples,
	std::size_t count,
	std::size_t renderStart);

void tg_editor_stroke_expand_bounds(
	Bounds canvas,
	Rect content,
	Bounds margins,
	Point point,
	Bounds *result);

} // extern "C"
} // namespace Editor::Strokes
