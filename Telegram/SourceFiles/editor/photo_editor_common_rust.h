/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::PhotoModificationsRust {

enum class Crop : std::int32_t {
	Keep,
	Copy,
	Expand,
};

enum class Mask : std::int32_t {
	None,
	Ellipse,
	RoundedRect,
};

struct AnimatedGeometry {
	std::int32_t width;
	std::int32_t height;
	double scaleX;
	double scaleY;
};

extern "C" {

[[nodiscard]] Crop tdesktop_editor_photo_crop(bool valid, bool contained);
[[nodiscard]] Mask tdesktop_editor_photo_mask(
	bool enabled,
	bool rectangular,
	bool ellipse);
[[nodiscard]] double tdesktop_editor_photo_mask_radius(
	double width,
	double height,
	double multiplier);
[[nodiscard]] AnimatedGeometry tdesktop_editor_photo_animated_geometry(
	double width,
	double height,
	std::int32_t maxSide);
[[nodiscard]] std::int64_t tdesktop_editor_photo_animated_duration(
	std::int64_t longest,
	std::int64_t maxDuration);

} // extern "C"
} // namespace Editor::PhotoModificationsRust
