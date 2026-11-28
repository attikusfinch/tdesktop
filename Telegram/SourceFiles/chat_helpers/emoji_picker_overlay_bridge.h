/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ui/emoji_config.h"

#include <cstddef>

namespace ChatHelpers {

struct EmojiOverlayCells {
	int columns;
	int item;
	int pitch;
	int top;
};

struct EmojiOverlayPoint {
	int x;
	int y;
};

struct EmojiOverlayHeights {
	int collapsed;
	int expanded;
	int totalCollapsed;
	int totalExpanded;
};

struct EmojiOverlayRect {
	int x;
	int y;
	int width;
	int height;
};

struct EmojiOverlayLayout {
	int stripWidth;
	int buttonX;
	int buttonY;
	int searchTop;
	bool searchFits;
	int scrollTop;
	int scrollHeight;
	int scrollWidth;
};

enum class EmojiOverlayEscape : int {
	Forward,
	ClearSearch,
	Collapse,
};

inline constexpr auto kEmojiOverlayReject = -2;
inline constexpr auto kEmojiOverlayAppend = -1;

extern "C" {
EmojiOverlayCells td_emoji_overlay_cells(
	int width, int height, int item, int skip, bool strip);
EmojiOverlayPoint td_emoji_overlay_cell_origin(
	const EmojiOverlayCells &cells, int index);
int td_emoji_overlay_grid_height(const EmojiOverlayCells &cells, int count);
int td_emoji_overlay_hit(const EmojiOverlayCells &cells, int count, int x, int y);
bool td_emoji_overlay_activate(int pressed, int released, int count);
std::size_t td_emoji_overlay_strip_order(
	const EmojiPtr *selected, std::size_t selectedCount,
	const EmojiPtr *recent, std::size_t recentCount,
	EmojiPtr *output, std::size_t capacity);
int td_emoji_overlay_selection(
	const EmojiPtr *selected, std::size_t count, EmojiPtr emoji, int limit);
EmojiOverlayHeights td_emoji_overlay_heights(
	int about, int strip, int paddingTop, int paddingBottom, int expansion,
	int shadowTop, int shadowBottom, int tail);
EmojiOverlayRect td_emoji_overlay_bubble(
	int width, int height, int left, int top, int right, int bottom, int tail);
EmojiOverlayLayout td_emoji_overlay_layout(
	int contentLeft, int contentWidth, int stripTop, int stripHeight,
	int buttonSize, int buttonGap, int searchHeight, int searchSkip,
	int shownBottom, int padRight, int padBottom);
int td_emoji_overlay_empty_label_top(int top, int height, int label);
EmojiOverlayEscape td_emoji_overlay_escape(
	bool escape, bool expanded, bool searching);
bool td_emoji_overlay_collapse_after_pick(bool fromGrid, bool searching);
bool td_emoji_overlay_change_expansion(bool allowed, bool current, bool target);
} // extern "C"

} // namespace ChatHelpers
