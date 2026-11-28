/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "media/player/media_player_button.h"

namespace Media::Player::ButtonGeometry {

struct ShapeSpec {
	float64 radius;
	int32 x;
	int32 y;
	int32 width;
	int32 height;
	int32 barWidth;
	PlayButtonLayout::State state;
};

struct Point {
	float64 x;
	float64 y;
};

struct Polygon {
	Point points[4];
	uint32 count;
};

struct Frame {
	Polygon left;
	Polygon right;
	float64 radius;
};

enum class Action : uint32 {
	Stay = 0,
	Start = 1,
	Reverse = 2,
	Queue = 3,
};

struct Transition {
	Action action;
	float64 from;
	float64 to;
};

extern "C" Frame tdesktop_player_button_frame(
	ShapeSpec from,
	ShapeSpec to,
	bool animating,
	float64 progress,
	bool backward);

extern "C" Transition tdesktop_player_button_transition(
	bool animating,
	PlayButtonLayout::State state,
	PlayButtonLayout::State oldState,
	PlayButtonLayout::State nextState,
	bool backward);

} // namespace Media::Player::ButtonGeometry
