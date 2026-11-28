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

enum class WallpaperPreviewAction : std::uint8_t {
	CheckBoost,
	ApplyForMe,
	KeepOverlay,
	ShowOverlay,
};

enum class WallpaperPreviewSource : std::uint8_t {
	Emoji,
	Upload,
	Existing,
};

enum class WallpaperPreviewVariant : std::uint8_t {
	Original,
	Light,
	Dark,
};

enum class WallpaperPreviewBoostKind : std::uint8_t {
	Custom,
	Theme,
};

enum class WallpaperPreviewBoth : std::uint8_t {
	Apply,
	ShowPremium,
};

struct WallpaperPreviewSize {
	std::int32_t width;
	std::int32_t height;
};

bool tdesktop_wallpaper_preview_cloud_slug(const std::uint16_t *data, std::size_t size);
WallpaperPreviewVariant tdesktop_wallpaper_preview_variant(bool hasEmoji, bool dark);
WallpaperPreviewSize tdesktop_wallpaper_preview_size(
	std::int32_t width,
	std::int32_t height,
	std::int32_t size);
std::int32_t tdesktop_wallpaper_preview_intensity(std::int32_t intensity);
std::int32_t tdesktop_wallpaper_preview_slider_intensity(double value);
bool tdesktop_wallpaper_preview_can_dim(bool hasPeer, bool hasImage, bool pattern);
std::int32_t tdesktop_wallpaper_preview_dim_alpha(bool dimmed, bool dark, std::int32_t intensity);
WallpaperPreviewAction tdesktop_wallpaper_preview_action(
	bool channel,
	bool fromMessage,
	bool premiumPossible,
	bool overlay);
WallpaperPreviewBoth tdesktop_wallpaper_preview_both(bool premium);
WallpaperPreviewSource tdesktop_wallpaper_preview_source(bool channel, bool hasEmoji, bool custom);
WallpaperPreviewBoostKind tdesktop_wallpaper_preview_boost_kind(bool hasEmoji);
bool tdesktop_wallpaper_preview_install(std::uint64_t id, std::uint64_t currentId);
bool tdesktop_wallpaper_preview_level_met(std::int32_t level, std::int32_t required);

} // extern "C"
