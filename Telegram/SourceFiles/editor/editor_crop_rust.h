/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::CropRust {

struct Rect {
	double x;
	double y;
	double width;
	double height;
};

struct Borders {
	std::int32_t left;
	std::int32_t right;
	std::int32_t top;
	std::int32_t bottom;
};

extern "C" {

[[nodiscard]] Rect tdesktop_editor_crop_original(
	std::int32_t outerWidth,
	std::int32_t outerHeight,
	std::int32_t innerWidth,
	std::int32_t innerHeight);

[[nodiscard]] Rect tdesktop_editor_crop_enlarge(
	Rect crop,
	Rect bounds,
	double minimum);
[[nodiscard]] Rect tdesktop_editor_crop_fit_aspect(
	Rect crop,
	Rect bounds,
	double ratio);
[[nodiscard]] Rect tdesktop_editor_crop_expansion_limit(
	Rect united,
	double innerWidth,
	double innerHeight);
[[nodiscard]] Borders tdesktop_editor_crop_drag_borders(
	Rect crop,
	Rect bounds,
	std::int32_t edges,
	bool keepAspect,
	double ratio);
[[nodiscard]] Rect tdesktop_editor_crop_resize(
	Rect crop,
	Rect inner,
	Rect bounds,
	Borders borders,
	std::int32_t edges,
	std::int32_t dx,
	std::int32_t dy,
	bool keepAspect,
	double ratio,
	double minimum);
[[nodiscard]] Rect tdesktop_editor_crop_move(
	Rect crop,
	Rect bounds,
	Borders borders,
	std::int32_t dx,
	std::int32_t dy);

} // extern "C"

} // namespace Editor::CropRust
