/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::ItemReactionRust {

struct TailPart {
	double offset;
	double size;
	double rotation;
};

struct Background {
	double radius;
	TailPart big;
	TailPart small;
	std::int32_t side;
	bool blurShadow;
};

struct PaintGeometry {
	double extent;
	double iconSide;
	bool visible;
	bool rebuildBackground;
};

extern "C" {

[[nodiscard]] double tdesktop_editor_reaction_extent(double bubble);
[[nodiscard]] Background tdesktop_editor_reaction_background(
	bool flipped,
	bool dark);
[[nodiscard]] PaintGeometry tdesktop_editor_reaction_paint_geometry(
	double bubble,
	bool backgroundReady);
[[nodiscard]] bool tdesktop_editor_reaction_release_picks(
	bool pressedSelected,
	bool leftButton,
	double moved);

} // extern "C"

} // namespace Editor::ItemReactionRust
