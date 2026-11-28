/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::SnappingRust {

struct Geometry {
	double boundsStart;
	double boundsLength;
	double canvasStart;
	double canvasLength;
};

struct Sticky {
	std::int32_t line;
	std::int32_t anchor;
};

enum class Transition : std::int32_t {
	Unchanged = 0,
	Restart = 1,
	Continue = 2,
};

extern "C" {

[[nodiscard]] Sticky tdesktop_editor_snapping_select(
	Geometry geometry,
	double trigger);
[[nodiscard]] Transition tdesktop_editor_snapping_transition(
	Sticky current,
	Sticky last,
	Sticky next);
[[nodiscard]] double tdesktop_editor_snapping_offset(
	Geometry geometry,
	Sticky sticky,
	double progress);

} // extern "C"

} // namespace Editor::SnappingRust
