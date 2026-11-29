/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::OutlineSegmentsRust {

enum class Kind : std::uint8_t {
	Ellipse,
	RoundedRect,
	Arcs,
};

struct Arc {
	std::size_t segment;
	double from;
	double till;
};

struct Plan {
	Kind kind;
	std::size_t arcCount;
};

// For a segmented ellipse, visible and arcs each have count entries.
// Arc endpoints are unrounded so the painter can call SafeRound in draw order.
extern "C" Plan tdesktop_outline_segments_plan(
	std::size_t count,
	bool rounded,
	double fromFullProgress,
	double full,
	double quarter,
	const std::uint8_t *visible,
	Arc *arcs);

} // namespace Ui::OutlineSegmentsRust
