/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::ImageOpaqueBoundsRust {

struct Rect {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};

extern "C" [[nodiscard]] Rect tdesktop_image_opaque_bounds(
	const unsigned char *pixels,
	std::size_t size,
	std::size_t stride,
	std::int32_t width,
	std::int32_t height);

} // namespace Ui::ImageOpaqueBoundsRust
