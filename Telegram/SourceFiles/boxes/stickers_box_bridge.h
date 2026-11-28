/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"

#include <cstddef>
#include <cstdint>

namespace StickersBoxBridge {

enum class Selection : std::uint8_t { Ignore, Choose, Preview, PreviewGroup };

enum class ArchiveEdit : std::uint8_t { Keep, Append, MoveToEnd };

extern "C" {
int tdesktop_stickers_box_tabs(
	bool installed, bool masks, bool featured, bool archived,
	bool hasFeatured, bool hasArchived, int section);
bool tdesktop_stickers_box_hidden(int section, std::ptrdiff_t index);
int tdesktop_stickers_box_archive_limit(
	bool first, bool available, bool finished, bool pending);
ArchiveEdit tdesktop_stickers_box_archive_edit(
	std::ptrdiff_t index, std::ptrdiff_t size);
bool tdesktop_stickers_box_archive_finished(
	bool emptyPage, bool changedSets, bool hasOffset);
bool tdesktop_stickers_box_installed(bool installed, bool archived, bool removed);
Selection tdesktop_stickers_box_selection(
	bool hasRow, bool recent, bool group, bool selectedGroup);
bool tdesktop_stickers_box_restore_order(bool installed, bool masks, bool featured);
bool tdesktop_stickers_box_save_row(bool archived, bool removed, bool recent);
void tdesktop_stickers_box_order(
	const uint64 *ids,
	std::size_t *indices,
	std::size_t size,
	const uint64 *order,
	std::size_t orderSize);
bool tdesktop_stickers_box_near_end(
	int scrollTop, int scrollHeight, int scrollTopMax, int preloadHeights);
}

} // namespace StickersBoxBridge
