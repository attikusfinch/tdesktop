/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

extern "C" {

struct GalleryPaper {
	std::uint64_t id;
	bool dark;
	bool defaultPaper;
	bool defaultFlag;
	bool legacy1;
	bool legacy2;
	bool legacy3;
};

struct GalleryRange {
	std::size_t first;
	std::size_t end;
};

struct GalleryCell {
	std::int32_t x;
	std::int32_t y;
};

bool tdesktop_wallpaper_gallery_visible(
	bool pattern, bool colors, bool peer, bool defaultPaper, bool cloud, bool custom);
void tdesktop_wallpaper_gallery_order(
	const GalleryPaper *papers,
	std::size_t count,
	std::size_t *output,
	std::uint64_t reset,
	std::uint64_t current,
	bool dark);
std::uint64_t tdesktop_wallpaper_gallery_current(
	bool custom, std::uint64_t customId, std::uint64_t reset, std::uint64_t background);
// Returns the index to update, count to prepend, or count + 1 to keep the existing entry.
std::size_t tdesktop_wallpaper_gallery_insertion(
	const std::uint64_t *ids, std::size_t count, std::uint64_t id, bool keepExisting);
bool tdesktop_wallpaper_gallery_reset_uses_theme(bool channel, bool hasToken);
bool tdesktop_wallpaper_gallery_channel_uses_background(bool hasCurrent, bool hasEmoji);
std::int32_t tdesktop_wallpaper_gallery_height(std::size_t count, std::int32_t height, std::int32_t padding);
std::size_t tdesktop_wallpaper_gallery_preload(std::size_t count);
bool tdesktop_wallpaper_gallery_needs_media(bool local, bool media);
GalleryCell tdesktop_wallpaper_gallery_cell(
	std::size_t index, std::int32_t width, std::int32_t height, std::int32_t padding);
GalleryRange tdesktop_wallpaper_gallery_paint_range(
	std::size_t count, std::int32_t top, std::int32_t height, std::int32_t stride);
bool tdesktop_wallpaper_gallery_release_media(
	std::int32_t top, std::int32_t height, std::int32_t visibleTop, std::int32_t visibleBottom);
std::int32_t tdesktop_wallpaper_gallery_hit(
	std::size_t count,
	std::int32_t x,
	std::int32_t y,
	std::int32_t width,
	std::int32_t height,
	std::int32_t padding);
bool tdesktop_wallpaper_gallery_can_delete(
	bool channel, bool cloud, bool defaultPaper, bool legacy2, bool legacy3, bool current);
bool tdesktop_wallpaper_gallery_same_id(std::uint64_t paper, std::uint64_t reset);

bool tdesktop_wallpaper_gallery_delete_area(
	std::int32_t x,
	std::int32_t y,
	std::int32_t width,
	std::int32_t height,
	std::int32_t padding,
	std::int32_t iconWidth,
	std::int32_t iconHeight);

struct GalleryCrop {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};

GalleryCrop tdesktop_wallpaper_gallery_crop(
	std::int32_t fromWidth,
	std::int32_t fromHeight,
	std::int32_t targetWidth,
	std::int32_t targetHeight);

} // extern "C"
