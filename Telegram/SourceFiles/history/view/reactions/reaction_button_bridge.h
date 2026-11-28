/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace HistoryView::Reactions::ButtonBridge {

// ButtonState values, in declaration order.
enum class State : int { Hidden, Shown, Active, Inside };
enum class Timer : int { Keep, Cancel, Start };
enum class HeightAction : int { Keep, Stop, Animate };

struct Hover {
	State state;
	Timer expand;
};

struct Expansion {
	int innerHeight;
	int height;
	int scroll;
	bool up;
};

struct Geometry {
	int topMargin;
	int bottomMargin;
	bool resetScroll;
};

struct PaintLayout {
	double ratio;
	int emojiOffset;
};

struct Height {
	double target;
	HeightAction action;
	int duration;
};

struct Appearance {
	double fromOpacity;
	double toOpacity;
	double scale;
	int duration;
};

extern "C" {
Hover td_reaction_button_hover(
	State state, bool inner, bool active, bool globalPositionChanged);
int td_reaction_button_hide_delay(bool outside, State state, bool wasInside);
Expansion td_reaction_button_expansion(
	int count, int y, int height, int step, int skip, int maxAdded,
	int visibleTop, int visibleBottom, int scroll, bool up);
Geometry td_reaction_button_geometry(
	State state, bool up, int roundedHeight, int collapsedHeight);
int td_reaction_button_wheel(
	int dx, int dy, bool up, int step, int scroll, int scrollMax);
bool td_reaction_button_accepts_wheel(State state, int scrollMax);
Height td_reaction_button_height(
	State state, int current, double animated, int expanded, int collapsed);
bool td_reaction_button_fade(int scroll, int threshold);
Appearance td_reaction_button_appearance(State previous, State next);
double td_reaction_button_scale(State state);
double td_reaction_button_opacity(double scale);
double td_reaction_button_expand_opacity(bool fade, double ratio);
int td_reaction_button_expand_scroll(bool fade, double ratio, int scroll);
int td_reaction_button_index(
	bool up, int y, int height, int pointerY, int scroll,
	int itemHeight, int skip, int count);
int td_reaction_button_chosen_top(
	bool up, bool expanded, int index, int itemHeight, int skip,
	int expandedSkip, int scroll, int height, int outerHeight);
PaintLayout td_reaction_button_paint_layout(
	bool up, int expanded, int maxExpanded, int expandedSkip);
bool td_reaction_button_schedule_show(
	bool timerActive, bool positionChanged, bool globalPositionChanged);
}

} // namespace HistoryView::Reactions::ButtonBridge
