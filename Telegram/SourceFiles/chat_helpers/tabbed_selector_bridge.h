/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace ChatHelpers {

enum class SelectorTab;
enum class TabbedSelectorMode;

namespace TabbedSelectorBridge {

struct TabLayout {
	SelectorTab tabs[3];
	int count;
};

struct PanelOffsets {
	int marginTop;
	int marginBottom;
	int scrollTop;
	int scrollBottom;
	int footerTop;
};

struct ScrollGeometry {
	int width;
	int height;
	int innerWidth;
	bool scrollFirst;
};

struct ScrollRequest {
	int offset;
	bool live;
};

struct Transition {
	int resetOffset;
	bool changeTab;
	bool sectionIcons;
};

struct Slide {
	int top;
	int width;
	int height;
	bool leftToRight;
};

extern "C" {
TabLayout td_tabbed_selector_tabs(TabbedSelectorMode mode);
bool td_tabbed_selector_section_visible(SelectorTab tab, bool masksEmpty);
int td_tabbed_selector_slider_width(int width, bool halfWidth);
int td_tabbed_selector_swipe(int active, int count, bool toLeft);
PanelOffsets td_tabbed_selector_offsets(
	int height, int sliderHeight, int radius, int footer,
	bool hasSlider, bool tabbed, bool dropDown, bool noFooter);
ScrollGeometry td_tabbed_selector_scroll_geometry(
	int width, int height, int oldHeight, int radius, int barWidth,
	int top, int bottom);
int td_tabbed_selector_shadow_top(
	int top, int height, int lineWidth, bool dropDown);
int td_tabbed_selector_visible_bottom(int top, int height);
ScrollRequest td_tabbed_selector_scroll_request(
	SelectorTab requested, SelectorTab current, int offset);
Transition td_tabbed_selector_transition(
	SelectorTab current, SelectorTab next, bool sectionIcons, bool dropDown);
Slide td_tabbed_selector_slide(
	int previous, int current, bool dropDown, int footerTop, int scrollTop,
	int width, int height, int scale);
}

} // namespace TabbedSelectorBridge
} // namespace ChatHelpers
