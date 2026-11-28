/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "menu/menu_send_details.h"
#include "ui/chat/attach/attach_prepare.h"

#include <cstdint>

namespace EditCaptionBridge {

enum class Replacement : std::uint8_t {
	Accept,
	Ignore,
	Sticker,
	AlbumError,
};

enum class EditorAction : std::uint8_t {
	None,
	Draw,
	EditVideo,
};

enum class DropTarget : std::uint8_t {
	Keep,
	Files,
	Image,
	None,
};

enum class SaveFailure : std::uint8_t {
	Generic,
	NotModified,
	Empty,
};

static_assert(int(Ui::AlbumType::None) == 0);
static_assert(int(Ui::AlbumType::PhotoVideo) == 1);
static_assert(int(Ui::AlbumType::Music) == 2);
static_assert(int(Ui::AlbumType::File) == 3);
static_assert(int(SendMenu::PhotoQualityState::None) == 0);
static_assert(int(SendMenu::PhotoQualityState::Standard) == 1);
static_assert(int(SendMenu::PhotoQualityState::High) == 2);

extern "C" {
int tdesktop_edit_caption_album(bool photoOrVideo, bool document, bool song);
bool tdesktop_edit_caption_can_toggle(int album);
bool tdesktop_edit_caption_compressed(int album, bool asFile);
Replacement tdesktop_edit_caption_replacement(
	bool singleFile, bool sticker, bool invalidForAlbum);
EditorAction tdesktop_edit_caption_editor_action(bool canDraw, bool canEditVideo);
SendMenu::PhotoQualityState tdesktop_edit_caption_quality(
	bool available, bool largePhotos);
DropTarget tdesktop_edit_caption_drop_target(
	bool visual, bool blocked, bool asFile);
int tdesktop_edit_caption_excess(int length, int limit);
SaveFailure tdesktop_edit_caption_save_failure(
	bool defaultError, bool notModified, bool empty);
}

} // namespace EditCaptionBridge
