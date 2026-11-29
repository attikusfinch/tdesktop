/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::ItemMessageRust {

struct Size {
	std::int32_t width;
	std::int32_t height;
};

struct Rect {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};

struct LoadingGeometry {
	double x;
	double y;
	double side;
	double line;
};

enum class VideoAction : std::uint8_t { Ignore, Clear, TryClip, Keep };
enum class RadialAction : std::uint8_t { Clear, Start, Update };
enum class Content : std::uint8_t { Image, Composite, Frame };

extern "C" {

[[nodiscard]] std::int32_t tdesktop_editor_message_ratio(
	double width,
	std::int32_t logicalWidth);
[[nodiscard]] double tdesktop_editor_message_aspect(Size size);
[[nodiscard]] bool tdesktop_editor_message_ratio_upgrade(
	std::int32_t requested,
	std::int32_t current);
[[nodiscard]] Rect tdesktop_editor_message_hole(Rect media, std::int32_t ratio);
[[nodiscard]] Rect tdesktop_editor_message_cover(Rect hole, Size video);
[[nodiscard]] Size tdesktop_editor_message_playback_size(Size frames, double dpr);
[[nodiscard]] LoadingGeometry tdesktop_editor_message_loading_geometry(
	double x,
	double y,
	double width,
	std::int32_t logicalWidth,
	Rect media,
	double thumbSide,
	double radialLine);
[[nodiscard]] VideoAction tdesktop_editor_message_video_action(
	bool video,
	bool normal,
	bool clip);
[[nodiscard]] RadialAction tdesktop_editor_message_radial(bool loading, bool radial);
[[nodiscard]] Content tdesktop_editor_message_content(
	bool cutout,
	bool widget,
	bool composite);
[[nodiscard]] bool tdesktop_editor_message_export_cutout(bool cutout, bool image);

} // extern "C"

} // namespace Editor::ItemMessageRust
