/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::PlayerFloatRust {

struct Point {
	std::int32_t x;
	std::int32_t y;
};

struct Rect {
	Point origin;
	Point size;
};

struct NearestCorner {
	std::int32_t distance;
	std::int32_t index;
};

enum class Side : std::int32_t {
	Left,
	Top,
	Right,
	Bottom,
};

extern "C" {
double tdesktop_player_float_out_ratio(Rect widget, Rect parent);
Point tdesktop_player_float_position(
	Rect section,
	Point size,
	bool right,
	bool bottom);
NearestCorner tdesktop_player_float_nearest_corner(
	Rect section,
	Point size,
	Point center,
	std::int32_t bestDistance);
Side tdesktop_player_float_side(Point center, Point parentSize);
Point tdesktop_player_float_hidden_position(
	Point position,
	Point size,
	Side side,
	std::int32_t parentExtent);
Point tdesktop_player_float_interpolate(Point from, Point to, double ratio);
} // extern "C"

} // namespace Media::PlayerFloatRust
