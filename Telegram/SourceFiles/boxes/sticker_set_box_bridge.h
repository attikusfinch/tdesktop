/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace StickerSetBoxBridge {

enum class Primary : std::uint8_t { Unlock, Add, Edit, Done, Remove };
enum class Press : std::uint8_t { DismissPreview, Ignore, Interact };
enum class Release : std::uint8_t { DismissPreview, AddCell, Choose, Ignore };

extern "C" {
Primary tdesktop_sticker_set_box_primary(
	bool notInstalled, bool locked, bool creator, bool official);
Press tdesktop_sticker_set_box_press(bool previewLocked, bool leftButton);
Release tdesktop_sticker_set_box_release(
	bool previewShown, bool addCellPressed, bool timerActive);
bool tdesktop_sticker_set_box_preview(bool hasDocument, int index, int shown);
int tdesktop_sticker_set_box_selection(int selected, bool masks);
int tdesktop_sticker_set_box_shift(int index, int dragged, int target, int shift);
int tdesktop_sticker_set_box_hit(int row, int column, int perRow);
bool tdesktop_sticker_set_box_has_room(int count, int limit);
}

} // namespace StickerSetBoxBridge
