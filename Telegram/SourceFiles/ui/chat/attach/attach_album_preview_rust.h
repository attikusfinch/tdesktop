/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>

namespace Ui::AlbumPreviewRust {

enum class PressAction : int {
	CancelTimer,
	StartDrag,
	StartTimer,
	KeepTimer,
};

struct Row {
	int bottom;
	int next;
	bool hit;
};

struct PaintRange {
	int from;
	int till;
	int top;
};

extern "C" {
void tg_album_preview_default_order(int *order, std::size_t count);
int tg_album_preview_order_index(const int *order, std::size_t count, int index);
void tg_album_preview_move(int *order, std::size_t count, int from, int to);
bool tg_album_preview_select(bool selectionMode, bool control);
PressAction tg_album_preview_press(bool album, bool left, bool body, bool modify);
bool tg_album_preview_release(bool left, bool same);
std::size_t tg_album_preview_nearest(
	std::size_t count,
	std::size_t dragged,
	const void *context,
	int (*distance)(const void *, std::size_t));
int tg_album_preview_drop(int closest, int dragged, bool pointAfter);
int tg_album_preview_neighbor(int suggested, int dragged, int last);
int tg_album_preview_direction(int suggested, int dragged);
Row tg_album_preview_row(int top, int height, int skip, int y);
int tg_album_preview_list_height(int next, int skip);
PaintRange tg_album_preview_paint_range(int y, int height, int stride, int count);
} // extern "C"

} // namespace Ui::AlbumPreviewRust
