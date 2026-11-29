/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Editor::PhotoContentRust {

struct Point {
	double x;
	double y;
};

struct Rect {
	double x;
	double y;
	double width;
	double height;
};

extern "C" {

[[nodiscard]] Rect tdesktop_editor_photo_content_target(
	Point full,
	Rect canvas,
	Point photo,
	bool room);
[[nodiscard]] double tdesktop_editor_photo_content_restore_zoom(
	double savedWidth,
	double baseWidth);
[[nodiscard]] Point tdesktop_editor_photo_content_restore_shift(
	Point savedCenter,
	Point baseCenter);
[[nodiscard]] Rect tdesktop_editor_photo_content_media_rect(
	Point baseSize,
	Point baseCenter,
	Point shift,
	double zoom);
[[nodiscard]] Rect tdesktop_editor_photo_content_display_rect(
	Point canvasOrigin,
	Rect media,
	double scale);
[[nodiscard]] Point tdesktop_editor_photo_content_clamp_shift(
	Point baseCenter,
	Point shift,
	Point photo);
[[nodiscard]] double tdesktop_editor_photo_content_zoom(
	double current,
	double factor);
[[nodiscard]] Point tdesktop_editor_photo_content_anchor_shift(
	Point point,
	Point baseCenter,
	Point shift,
	double ratio);
[[nodiscard]] bool tdesktop_editor_photo_content_zoom_changed(
	double current,
	double baseline);

} // extern "C"

} // namespace Editor::PhotoContentRust
