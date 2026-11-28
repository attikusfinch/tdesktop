/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

struct MosaicRowEnd {
	int width;
	bool finalize;
};

struct MosaicReuse {
	int row;
	int columns;
	int resume;
};

extern "C" {
MosaicRowEnd td_mosaic_finalize_row(
	int count, int sumWidth, int bigWidth, bool force);
MosaicReuse td_mosaic_reuse_rows(
	int matched, int count, int row, int column, int previousCount);
void td_mosaic_layout_row(
	const int *order,
	int count,
	int desiredWidth,
	int availableWidth,
	int skip,
	int minWidth,
	void *context,
	int (*maxWidth)(void*, int),
	void (*resize)(void*, int, int));
int td_mosaic_hit_axis(
	int *point,
	int count,
	int skip,
	const void *context,
	int (*extent)(const void*, int));
}
