/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::SceneLinkLocationRust {

struct Size {
	double width;
	double height;
};

struct Coordinate {
	std::int32_t degrees;
	std::int32_t minutes;
	std::int32_t seconds;
	bool negative;
};

extern "C" {

[[nodiscard]] std::uint8_t tdesktop_editor_link_cycle_style(
	std::uint8_t style,
	bool reverse);
[[nodiscard]] std::int32_t tdesktop_editor_pill_max_width(
	std::int32_t canvasWidth,
	double density,
	bool location);
[[nodiscard]] Size tdesktop_editor_pill_scaled_size(
	double width,
	double height,
	double scale);
[[nodiscard]] bool tdesktop_editor_pill_can_cycle(
	bool selected,
	bool leftButton,
	bool handling);
[[nodiscard]] Coordinate tdesktop_editor_location_coordinate(double value);

} // extern "C"

} // namespace Editor::SceneLinkLocationRust
