/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

struct EmojiGridSection {
	int rowsCount;
	int rowsTop;
	int rowsBottom;
	bool collapsed;
};

enum class EmojiGridPaintSection : int {
	Skip,
	Stop,
	Header,
	Rows,
};

struct PickerGridRange {
	int from;
	int till;
};

extern "C" {
PickerGridRange td_picker_grid_range(
	int top, int bottom, int size, int count, bool reverse);
EmojiGridSection td_emoji_grid_section(
	int count, int top, int header, int columns, int rowHeight,
	int collapsedRows, bool expanded, bool canRemove, bool premiumRequired);
bool td_emoji_grid_section_at_offset(int y, int rowsBottom, bool last);
EmojiGridPaintSection td_emoji_grid_paint_section(
	int clipTop, int clipBottom, int top, int rowsTop, int rowsBottom);
bool td_emoji_grid_rows_outside(
	int visibleTop, int visibleBottom, int rowsTop, int rowsBottom);
bool td_emoji_grid_contains_y(int y, int top, int bottom);
bool td_emoji_grid_set_hit(
	int section, int staticCount, bool openSets, bool search, bool full);
int td_emoji_grid_emoji_hit(
	int x, int y, int width, bool rtl, int left, int rowsTop, int rowsBottom,
	int columns, int cellWidth, int cellHeight, int count);
}
