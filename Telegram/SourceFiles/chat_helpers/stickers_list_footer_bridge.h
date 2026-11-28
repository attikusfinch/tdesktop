/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace ChatHelpers::StickersListFooterBridge {

struct Selection {
	int icon;
	int subicon;
};

struct Strip {
	int count;
	int shift;
	int right;
	int singleWidth;
};

struct Icon {
	int index;
	int left;
	int adjustedLeft;
	int width;
	bool visible;
};

struct Hover {
	int x;
	int y;
	int top;
	int height;
	int left;
	int right;
	bool settings;
};

extern "C" {
using ReadId = std::uint64_t (*)(const void *, int);
using ReadWidth = double (*)(const void *, int);
using Visit = bool (*)(const void *, Icon);

Selection td_stickers_footer_select(
	int count, std::uint64_t target, std::uint64_t favorite,
	std::uint64_t recent, std::uint64_t search, std::uint64_t allEmoji,
	int emojiSubindex, const void *context, ReadId read);
void td_stickers_footer_enumerate(
	Strip strip, const void *widths, ReadWidth readWidth,
	const void *context, Visit visit, bool visibleOnly);
Icon td_stickers_footer_icon(
	Strip strip, const void *widths, ReadWidth readWidth, int index);
Selection td_stickers_footer_hover(
	Hover hover, Strip icons, Strip subicons, const void *context,
	ReadWidth readWidth, bool (*isEmoji)(const void *, int));
int td_stickers_footer_center(
	int left, int width, int marginDelta, int viewport, int maximum);
int td_stickers_footer_drag(
	int start, int down, int current, int maximum, bool rtl);
int td_stickers_footer_wheel(
	int angleX, int angleY, int pixelX, int pixelY, bool rtl,
	int current, int maximum);
int td_stickers_footer_subicons_width(
	int viewport, int single, int icons, int subicons);
} // extern "C"

} // namespace ChatHelpers::StickersListFooterBridge
