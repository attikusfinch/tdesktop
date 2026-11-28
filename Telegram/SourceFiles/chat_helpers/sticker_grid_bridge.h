/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

struct StickerGridSection {
	int rowsTop;
	int rowsBottom;
	int rowsCount;
};

struct StickerGridHit {
	int index;
	bool overDelete;
};

extern "C" {
StickerGridSection td_sticker_grid_section(
	int top, int header, int count, int columns, int rowHeight,
	bool featured, int featuredSkip, int emptyGroupHeight);
int td_sticker_grid_relative_x(int x, int width, bool rtl, int left);
StickerGridHit td_sticker_grid_hit(
	int x, int y, int rowsTop, int rowsBottom, int columns, int cellWidth,
	int cellHeight, int count, int deleteWidth, int deleteHeight);
}
