/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "editor/scene/scene_item_message_rust.h"

namespace Editor::MessageRenderRust {

using ItemMessageRust::Rect;
using ItemMessageRust::Size;
using ItemMessageRust::tdesktop_editor_message_hole;

struct MaskCorner {
	double lineX;
	double lineY;
	double arcX;
	double arcY;
	double diameter;
	double angle;
};

struct MaskPath {
	double startX;
	double startY;
	MaskCorner corners[4];
};

enum class Render : std::uint8_t { Empty, TryBase, Full };

extern "C" {

[[nodiscard]] bool tdesktop_editor_message_render_layout(bool dirty, bool element);
[[nodiscard]] std::int32_t tdesktop_editor_message_render_width(
	std::int32_t left,
	std::int32_t maximum,
	std::int32_t right,
	std::int32_t photoSkip);
[[nodiscard]] Rect tdesktop_editor_message_render_bounds(Rect opaque, Size image);
[[nodiscard]] bool tdesktop_editor_message_render_has_bounds(Rect bounds);
[[nodiscard]] Rect tdesktop_editor_message_render_project(
	Rect media,
	std::int32_t originX,
	std::int32_t originY);
[[nodiscard]] Size tdesktop_editor_message_render_mask(bool video, Rect media);
[[nodiscard]] MaskPath tdesktop_editor_message_render_mask_path(
	Size size,
	double topLeft,
	double topRight,
	double bottomLeft,
	double bottomRight);
[[nodiscard]] Render tdesktop_editor_message_render_action(
	bool element,
	Rect bounds,
	std::int32_t ratio);
[[nodiscard]] std::int32_t tdesktop_editor_message_render_userpic_top(
	std::int32_t height,
	std::int32_t bottomMargin,
	std::int32_t size);

} // extern "C"

} // namespace Editor::MessageRenderRust
