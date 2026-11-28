/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace HistoryView::Reactions::SelectorBridge {

struct Width {
	int columns;
	int rows;
	int recentInStrip;
	int width;
	bool small;
	bool expand;
};

struct InitialGeometry {
	int collapsedTopSkip;
	int topAddOnExpand;
	int width;
	int height;
	int left;
	int top;
	int outerTop;
	int bubbleBottom;
};

struct Expansion {
	int top;
	int y;
	int height;
	bool allowed;
	bool resize;
};

struct Point {
	int x;
	int y;
};

struct Animation {
	double progress;
	double radius;
};

enum class Paint : int { Appearing, Collapsed, Expansion };
enum class Release : int { Ignore, Reset, Activate };
enum class About : int { Keep, Restore, Hide };
enum class Visibility : int { Keep, ShowAndRaise, Hide };

extern "C" {
int td_reaction_selector_skip_left(int count, bool custom, int size,
	int minWidth, int minSkip);
Width td_reaction_selector_width(int desired, int limit, int skip, int size,
	int count, bool custom, bool strip);
int td_reaction_selector_minimal_height(int rows, int size, int stickers,
	int availableWidth, int stickerMinWidth, int header, int search,
	int skip, int minHeight, int radius, int padding);
int td_reaction_selector_initial_width(int parentWidth, int skip, int columns,
	int size, int horizontalMargins, bool transparent);
InitialGeometry td_reaction_selector_initial_geometry(int parentWidth,
	int width, int innerTop, int stripHeight, int marginTop, int marginBottom,
	int about, int categoriesAndAbout, int bubbleHeight, bool transparent,
	bool expandDown, bool rtl);
Expansion td_reaction_selector_expansion(int parentHeight, int y, int height,
	int opaqueAdded, int topOnExpand, int shift, int parentGrown,
	int heightLimit, int specialTop);
int td_reaction_selector_hit(int x, int y, int size, int height, int count);
bool td_reaction_selector_visible(bool strip, bool scheduled,
	int x, int y, int width, int height);
Point td_reaction_selector_chosen_origin(int x, int y, int skipX, int skipY,
	int index, int size, int imageSize);
bool td_reaction_selector_select(int index, bool scheduled);
Release td_reaction_selector_release(bool earlyRight, int pressed,
	int hit, bool rightOver);
About td_reaction_selector_about(bool transparent, bool wasAppearing,
	bool appearing, bool buffered, bool hasAbout);
Visibility td_reaction_selector_visibility(bool appearing, bool toggling,
	bool hidden);
bool td_reaction_selector_lower(bool appearing, bool low, bool lowers);
Paint td_reaction_selector_paint(bool strip, bool appearing,
	bool transparent, bool expanded);
Animation td_reaction_selector_animation(double elapsed, double duration,
	int stripHeight, double radiusEnd, bool custom);
double td_reaction_selector_shadow_skip(bool transparent, int categories,
	double radius);
int td_reaction_selector_menu_bottom(int fullTop, int height,
	int menuShadowTop, int minimalHeight);
}

} // namespace HistoryView::Reactions::SelectorBridge
