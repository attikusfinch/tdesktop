/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::SingleFilePreviewRust {

struct Geometry {
	std::int32_t left;
	std::int32_t nameLeft;
	std::int32_t checkOffset;
	std::int32_t captionTop;
};

struct Controls {
	bool showEdit;
	bool showDelete;
	bool moveDelete;
	std::int32_t count;
};

struct Widths {
	std::int32_t name;
	std::int32_t caption;
};

struct Buttons {
	std::int32_t editRight;
	std::int32_t deleteRight;
};

struct Interaction {
	bool renameEnabled;
	bool selectable;
	bool selectionMode;
	bool namePressed;
	bool selectPressed;
};

enum class Release : std::int32_t {
	None,
	Select,
	Rename,
};

extern "C" {
Controls tdesktop_attach_single_file_controls(
	bool full,
	bool editOnly);
bool tdesktop_attach_single_file_thumbed(
	bool hasThumb,
	bool audio);
std::int32_t tdesktop_attach_single_file_thumb_width(
	std::int32_t width,
	std::int32_t height,
	std::int32_t size);
Geometry tdesktop_attach_single_file_geometry(
	std::int32_t widgetWidth,
	std::int32_t paddingLeft,
	std::int32_t paddingRight,
	std::int32_t thumbSize,
	std::int32_t thumbSkip,
	std::int32_t checkSize,
	std::int32_t captionOffset);
std::int32_t tdesktop_attach_single_file_height(
	std::int32_t thumbSize,
	std::int32_t captionTop,
	std::int32_t captionHeight,
	bool hasCaption);
Buttons tdesktop_attach_single_file_buttons(
	std::int32_t widgetWidth,
	std::int32_t paddingLeft,
	std::int32_t paddingRight,
	std::int32_t rightSkip,
	std::int32_t internalSkip,
	std::int32_t deleteWidth,
	bool moveDelete);
Widths tdesktop_attach_single_file_widths(
	std::int32_t preview,
	std::int32_t thumbSize,
	std::int32_t thumbSkip,
	std::int32_t buttonWidth,
	std::int32_t buttonSkip,
	std::int32_t rightSkip,
	std::int32_t count);
bool tdesktop_attach_single_file_set_rename(
	Interaction *state,
	bool enabled);
void tdesktop_attach_single_file_set_selectable(
	Interaction *state,
	bool selectable,
	bool full);
bool tdesktop_attach_single_file_over_name(
	const Interaction *state,
	bool inside);
void tdesktop_attach_single_file_press(
	Interaction *state,
	bool left,
	bool control,
	bool overName);
Release tdesktop_attach_single_file_release(
	Interaction *state,
	bool left,
	bool inside,
	bool overName);
} // extern "C"

} // namespace Ui::SingleFilePreviewRust
