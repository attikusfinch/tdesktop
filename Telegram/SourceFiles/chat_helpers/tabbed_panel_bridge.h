/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace ChatHelpers::TabbedPanelBridge {

struct Geometry {
	int contentHeight;
	int top;
	bool resize;
};

enum class Show : int { Skip, Open, Reverse };
enum class Hover : int { Ignore, Enter, Leave };
enum class Opacity : int { Pending, Hidden, Shown };

constexpr auto kSkipLeave = -2;
constexpr auto kHideNow = -1;

extern "C" {

Geometry tdesktop_tabbed_panel_geometry(
	bool dropDown, int parentHeight, int anchor, int padding, int margins,
	double ratio, int minHeight, int maxHeight, int currentHeight);
int tdesktop_tabbed_panel_right(
	int parentWidth, int right, int innerWidth, int leftPad, int rightPad);
bool tdesktop_tabbed_panel_reposition(
	int oldAnchor, int oldRight, int anchor, int right);
bool tdesktop_tabbed_panel_can_hide(bool hidden, bool blocked);
bool tdesktop_tabbed_panel_toggle_show(bool hidden, bool hiding, bool deferred);
Show tdesktop_tabbed_panel_show(bool finishHide, bool hidden, bool hiding);
Hover tdesktop_tabbed_panel_hover(bool clickOnly, bool enter, bool leave);
Opacity tdesktop_tabbed_panel_opacity(bool opacityAnimating, bool hiding, bool showAnimating);
int tdesktop_tabbed_panel_leave_delay(bool blocked, bool animating, bool external, bool disabled);
int tdesktop_tabbed_panel_cursor_delay(bool inside);
bool tdesktop_tabbed_panel_overlap(
	int radius, const void *context,
	bool (*contains)(const void *, int, int));

} // extern "C"
} // namespace ChatHelpers::TabbedPanelBridge
