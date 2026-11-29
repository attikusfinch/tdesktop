/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "editor/scene/scene_item_text.h"

#include <cstddef>
#include <cstdint>

struct EditorTextSize {
	std::int32_t width;
	std::int32_t height;
};

struct EditorTextFrames {
	std::int32_t from;
	std::int32_t to;
};

enum class EditorTextPathOp : std::uint8_t {
	Move,
	Line,
	Quad,
	RoundedRect,
	Close,
	AddGroup,
};

extern "C" {

using EditorTextPathEmit = void (*)(
	void *context,
	std::uint8_t op,
	double x,
	double y,
	double a,
	double b,
	double radius);

std::int32_t tdesktop_editor_text_pixels(double size);
std::int32_t tdesktop_editor_text_padding(double size, std::uint8_t style);
std::int32_t tdesktop_editor_text_max_width(
	std::int32_t shortSide,
	std::int32_t padding);
EditorTextSize tdesktop_editor_text_measured(double width, double height);
double tdesktop_editor_text_offset(
	std::int32_t width,
	double line,
	std::uint8_t alignment);
std::uint8_t tdesktop_editor_text_next_alignment(std::uint8_t alignment);
std::int32_t tdesktop_editor_text_rest_frame(std::uint8_t alignment);
EditorTextFrames tdesktop_editor_text_frames(std::uint8_t from, std::uint8_t to);
std::int32_t tdesktop_editor_text_color(
	std::int32_t red,
	std::int32_t green,
	std::int32_t blue,
	std::uint8_t style,
	bool background);
double tdesktop_editor_text_min_font(double size);
double tdesktop_editor_text_edit_scale(
	std::int32_t naturalWidth,
	double size,
	double handleMargin);
bool tdesktop_editor_text_should_bake(bool empty, double factor);
void tdesktop_editor_text_background(
	const Editor::TextBackgroundLine *lines,
	std::size_t count,
	double size,
	void *context,
	EditorTextPathEmit emit);

} // extern "C"
