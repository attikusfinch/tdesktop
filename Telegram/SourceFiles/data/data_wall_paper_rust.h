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

enum class WallpaperIdentity : std::uint8_t {
	Uninitialized,
	TestingTheme,
	TestingDefault,
	TestingEditor,
	Theme,
	Custom,
	Legacy1Default,
	Legacy2Default,
	Legacy3Default,
	Legacy4Default,
	Default,
	Other = 255,
};

struct WallpaperPersistence {
	std::uint64_t id;
	std::uint64_t accessHash;
	std::uint64_t ownerId;
	std::uint32_t flags;
	std::int32_t intensity;
	std::int32_t rotation;
	std::uint32_t blurred;
};

struct WallpaperDecoded {
	WallpaperPersistence fields;
	WallpaperColors colors;
	std::size_t slugOffset; // Zero for a null string.
	std::size_t slugSize; // Bytes in the original UTF-16BE buffer.
};

extern "C" {

std::uint64_t tdesktop_wallpaper_builtin_id(WallpaperIdentity kind);
WallpaperIdentity tdesktop_wallpaper_classify_id(std::uint64_t id);
std::uint8_t tdesktop_wallpaper_is_cloud_id(std::uint64_t id);
std::uint64_t tdesktop_wallpaper_legacy_id(std::int32_t id);
std::uint32_t tdesktop_wallpaper_legacy_id_flags(std::uint64_t id);
std::uint32_t tdesktop_wallpaper_legacy_flags(std::uint32_t flags);

std::uint8_t tdesktop_wallpaper_decode(
	const std::uint8_t *data,
	std::size_t size,
	WallpaperDecoded *output);

// A null slug pointer encodes a null QString. Pass a null output to query the
// encoded length, then supply a writable buffer of that size.
std::size_t tdesktop_wallpaper_encode(
	const WallpaperPersistence *fields,
	WallpaperText slug,
	const std::uint32_t *rgb,
	std::size_t count,
	std::uint8_t *output,
	std::size_t capacity);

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
