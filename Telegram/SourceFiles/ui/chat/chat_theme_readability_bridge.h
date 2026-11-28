/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::ChatThemeReadabilityBridge {

constexpr auto kRoles = 6;
constexpr auto kNames = 8;
struct Rgba {
	std::int32_t channels[4];
};

struct Color {
	Rgba rgba;
	double red;
	double green;
	double blue;
};

struct SideColors {
	Color bubble;
	Color selectedBubble;
	Color text;
	Color selectedText;
	Color selected[kRoles];
	Color unselected[kRoles];
	Color selectedNames[kNames];
	Color names[kNames];
};

// An alpha of -1 means keep the original QColor.
struct SideChanges {
	Rgba bubble;
	Rgba selectedBubble;
	Rgba selected[kRoles];
	Rgba unselected[kRoles];
	Rgba selectedNames[kNames];
	Rgba names[kNames];
};

extern "C" {
void td_chat_readability_side(
	const SideColors *colors,
	const SideColors *reference,
	const Color *gradient,
	std::size_t count,
	const double *qtChannels,
	bool dark,
	bool derive,
	bool incoming,
	SideChanges *changes);
bool td_chat_readability_is_dark(const Color *background);
void td_chat_readability_name(
	const Color *color,
	const Color *background,
	const double *qtChannels,
	bool dark,
	Rgba *output);
void td_chat_readability_darken(
	const Color *colors,
	std::size_t count,
	const double *qtChannels,
	Rgba *changes);
} // extern "C"

} // namespace Ui::ChatThemeReadabilityBridge
