/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::MessageBubbleBridge {

struct Rect {
	int x;
	int y;
	int width;
	int height;
};

struct Radii {
	int small;
	int large;
};

struct Shape {
	Rect rect;
	int shadowHeight;
	int tailShiftX;
	int tailShiftY;
	std::uint8_t corners[4];
	bool shadowed;
};

enum class Paint : int { Background, Shadow, Corner, Tail };
enum class Part : int { Bubble, TopStrip, BottomStrip };

struct Interval {
	int top;
	int height;
};

extern "C" {
using ReadRadii = Radii (*)();
using PaintShape = int (*)(void *, Paint, Rect, int, std::uint8_t);
using ReadInterval = Interval (*)(void *, std::size_t);
using PaintPart = void (*)(void *, Part, Rect, bool, bool, bool);

bool td_message_bubble_pattern(
	bool selected,
	bool outgoing,
	bool hasPattern,
	bool hasViewport,
	bool hasPixmap);
bool td_message_bubble_right_tail(std::uint8_t bottomRight);
void td_message_bubble_shape(
	Shape shape,
	void *context,
	ReadRadii radii,
	PaintShape paint);
void td_message_bubble_parts(
	Rect rect,
	std::size_t count,
	bool gaps,
	bool selected,
	int stripHeight,
	void *context,
	ReadInterval read,
	PaintPart paint);
} // extern "C"

} // namespace Ui::MessageBubbleBridge
