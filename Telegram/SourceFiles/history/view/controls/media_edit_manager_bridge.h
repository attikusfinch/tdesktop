/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "menu/menu_send_details.h"

#include <cstdint>

namespace HistoryView::MediaEditBridge {

enum class Effect : std::uint8_t {
	Update,
	ChooseCover,
	RemoveCover,
};

enum class Removal : std::uint8_t {
	Update,
	RefreshPreview,
};

struct Transition {
	Effect effect;
	bool spoilered;
	bool invertCaption;
};

struct Menu {
	SendMenu::SpoilerState spoiler;
	SendMenu::CaptionState caption;
	SendMenu::CoverState cover;
};

static_assert(int(SendMenu::SpoilerState::None) == 0);
static_assert(int(SendMenu::SpoilerState::Enabled) == 1);
static_assert(int(SendMenu::SpoilerState::Possible) == 2);
static_assert(int(SendMenu::CaptionState::None) == 0);
static_assert(int(SendMenu::CaptionState::Below) == 1);
static_assert(int(SendMenu::CaptionState::Above) == 2);
static_assert(int(SendMenu::CoverState::None) == 0);
static_assert(int(SendMenu::CoverState::Add) == 1);
static_assert(int(SendMenu::CoverState::Has) == 2);

extern "C" {
bool tdesktop_media_edit_preference(bool overridden, bool value, bool original);
Transition tdesktop_media_edit_apply(
	std::uint8_t action, bool spoilered, bool invertCaption);
bool tdesktop_media_edit_show_menu(bool preview, bool webpage);
bool tdesktop_media_edit_spoiler_allowed(bool validPhoto, bool videoOrGif);
bool tdesktop_media_edit_caption_allowed(
	bool editable, bool hasText, bool photo, bool videoOrGif);
bool tdesktop_media_edit_cover_allowed(
	bool video, bool hasDimensions, bool broadcast, bool self, bool bot);
Menu tdesktop_media_edit_menu(
	bool spoilerAllowed, bool spoilered,
	bool captionAllowed, bool invertCaption,
	bool coverAllowed, bool uploaded, bool uploading,
	bool existingCover, bool coverCleared);
Removal tdesktop_media_edit_remove_cover(bool existingCover);
bool tdesktop_media_edit_save_clear(bool cleared, bool uploaded);
}

} // namespace HistoryView::MediaEditBridge
