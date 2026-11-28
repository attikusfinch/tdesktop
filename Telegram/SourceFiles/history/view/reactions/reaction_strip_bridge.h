/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>

namespace HistoryView::Reactions::StripBridge {

enum class Frame : int { None, Appear, Select };

struct Selection {
	int deselect;
	int select;
	bool updateIndex;
};

struct Paint {
	bool draw;
	bool allowAppear;
	bool resetHidden;
	bool finishSelect;
};

struct Hover {
	double from;
	double to;
	int duration;
};

struct Target {
	int size;
	double scale;
};

struct Reset {
	bool resetSelect;
	bool clearSelection;
	bool resetAppear;
};

extern "C" {
int td_reaction_strip_index(int index, std::size_t count);
Selection td_reaction_strip_selection(
	int previous, int next, std::size_t count);
Paint td_reaction_strip_paint(bool visible, bool inside, bool hiding);
Hover td_reaction_strip_hover(bool selected);
double td_reaction_strip_hover_scale(bool selected);
bool td_reaction_strip_start_select(
	bool played, bool appeared, bool hasSelect, bool selecting, bool appearing);
bool td_reaction_strip_start_appear(bool hasAppear, bool played, bool allowed);
Frame td_reaction_strip_frame(bool appearing, bool selectAvailable);
bool td_reaction_strip_default(
	bool selected, bool scaling, bool hasSelect, bool selecting, bool appearing);
bool td_reaction_strip_only_main(bool selected, bool scaling, bool selecting);
bool td_reaction_strip_select_finished(bool played, bool selecting, bool selected);
Reset td_reaction_strip_reset(bool keepMain, bool selected, bool appeared);
Target td_reaction_strip_target(
	int size, int hoveredSize, double scale, double selectScale);
}

} // namespace HistoryView::Reactions::StripBridge
