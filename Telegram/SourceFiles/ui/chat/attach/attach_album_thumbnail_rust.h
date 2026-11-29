/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::AlbumThumbnailRust {

struct Rect {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};

struct Size {
	std::int32_t width;
	std::int32_t height;
};

struct Frame {
	Rect source;
	std::int32_t left;
	std::int32_t top;
	std::int32_t right;
	std::int32_t bottom;
};

enum class Action : std::int32_t { None, Edit, Delete, Modify };
enum class Orientation : std::int32_t { Hidden, Horizontal, Vertical };

extern "C" {
bool tdesktop_attach_album_selectable(bool sticker, bool archive, bool hasPath);
bool tdesktop_attach_album_can_modify(bool sticker, bool photo, bool allowed);
std::int32_t tdesktop_attach_album_shrink_size(std::int32_t radius);
Size tdesktop_attach_album_file_thumb(
	std::int32_t width,
	std::int32_t height,
	std::int32_t ideal);
std::int32_t tdesktop_attach_album_center_x(
	std::int32_t x,
	std::int32_t outer,
	std::int32_t inner);
Rect tdesktop_attach_album_center_square(Rect rect, std::int32_t size);
bool tdesktop_attach_album_action_hit(
	bool canModify,
	bool modifyHit,
	bool buttonsHit);
Action tdesktop_attach_album_action(
	bool canModify,
	bool modifyHit,
	bool buttonsHit,
	bool vertical,
	std::int32_t x,
	std::int32_t y,
	std::int32_t centerX,
	std::int32_t centerY);
std::int32_t tdesktop_attach_album_distance(
	std::int32_t centerX,
	std::int32_t centerY,
	std::int32_t x,
	std::int32_t y);
bool tdesktop_attach_album_is_after(std::int32_t x, std::int32_t centerX);
bool tdesktop_attach_album_move_changed(double previous, double next);
Rect tdesktop_attach_album_real_geometry(
	Rect rect,
	std::int32_t x,
	std::int32_t y,
	double move,
	std::int32_t shrink);
std::int32_t tdesktop_attach_album_interpolate(
	std::int32_t from,
	std::int32_t to,
	double progress);
Rect tdesktop_attach_album_current_geometry(
	Rect now,
	Rect from,
	bool hasFrom,
	double progress);
Orientation tdesktop_attach_album_orientation(Size outer, Size minimum);
Rect tdesktop_attach_album_button_position(
	Rect rect,
	Size group,
	std::int32_t right,
	std::int32_t top);
bool tdesktop_attach_album_needs_frame(std::int32_t shrink, double moveProgress);
Size tdesktop_attach_album_cache_size(Size current, Size from);
Frame tdesktop_attach_album_frame(
	Size full,
	Size preview,
	Size canvas,
	Size target);
} // extern "C"

} // namespace Ui::AlbumThumbnailRust
