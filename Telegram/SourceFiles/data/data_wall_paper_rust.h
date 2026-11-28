/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct WallpaperText {
	const std::uint16_t *data;
	std::size_t size;
};

struct WallpaperRgb {
	std::int32_t red;
	std::int32_t green;
	std::int32_t blue;
};

struct WallpaperColors {
	std::uint32_t rgb[4];
	std::uint32_t count;
};

struct WallpaperUrlSettings {
	WallpaperColors colors;
	std::int32_t intensity;
	std::int32_t rotation;
	std::uint8_t blurred;
};

struct WallpaperPresentation {
	std::int32_t gradientRotation;
	std::uint8_t shareColors;
	std::uint8_t shareIntensity;
	std::uint8_t shareRotation;
};

extern "C" {

// The mode and candidates borrow UTF-16 buffers for this call only. Candidates
// are ordered by precedence. Qt supplies the results of its decimal parsing.
WallpaperUrlSettings tdesktop_wallpaper_url_settings(
	WallpaperText mode,
	const WallpaperText *candidates,
	std::size_t count,
	std::int32_t intensity,
	std::int32_t rotation,
	std::int32_t defaultIntensity);

WallpaperColors tdesktop_wallpaper_parse_colors(WallpaperText text);

// Output has room for seven bytes per RGB value. Returns the bytes written.
std::size_t tdesktop_wallpaper_encode_colors(
	const WallpaperRgb *rgb,
	std::size_t count,
	char *output);

// rgb points to four values. Only the contiguous present prefix is used.
WallpaperColors tdesktop_wallpaper_mtp_colors(
	const std::uint32_t *rgb,
	std::uint8_t present);

WallpaperPresentation tdesktop_wallpaper_presentation(
	std::size_t count,
	std::int32_t intensity,
	std::int32_t rotation,
	std::uint8_t pattern);

} // extern "C"
