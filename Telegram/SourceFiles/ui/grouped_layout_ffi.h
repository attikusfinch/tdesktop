/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct AlbumLayoutSize {
	std::int32_t width;
	std::int32_t height;
};

struct AlbumLayoutPlacement {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
	std::int32_t sides;
};

// Each buffer contains count elements. Both may be null if count is zero.
extern "C" void tdesktop_album_layout(
	const AlbumLayoutSize *sizes,
	std::size_t count,
	std::int32_t maxWidth,
	std::int32_t minWidth,
	std::int32_t spacing,
	AlbumLayoutPlacement *output);
