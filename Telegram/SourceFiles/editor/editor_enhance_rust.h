/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "editor/editor_enhance.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace Editor::EnhanceRust {

inline constexpr auto kTilesPerSide = 4;
inline constexpr auto kTileCount = kTilesPerSide * kTilesPerSide;
inline constexpr auto kLevels = 256;

using Tile = EnhanceLut::Tile;
static_assert(std::tuple_size_v<decltype(EnhanceLut::tiles)> == kTileCount);
static_assert(std::is_standard_layout_v<Tile>);
static_assert(offsetof(Tile, cdf) == 0 && offsetof(Tile, cdfMin) == kLevels);
static_assert(offsetof(Tile, cdfMax) == kLevels + 1);
static_assert(sizeof(Tile) == kLevels + 2 && alignof(Tile) == 1);

// Stride is measured in pixels. Apply borrows detached image storage in place.
extern "C" {
void tg_editor_enhance_prepare(
	const std::uint32_t *pixels,
	std::int32_t width,
	std::int32_t height,
	std::size_t stride,
	Tile *tiles);
void tg_editor_enhance_apply(
	std::uint32_t *pixels,
	std::int32_t width,
	std::int32_t height,
	std::size_t stride,
	const Tile *tiles,
	std::int32_t amount);
}

} // namespace Editor::EnhanceRust
