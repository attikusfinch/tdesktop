/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Data::AutoDownload::Rust {

inline constexpr auto kDocument = 0U;
inline constexpr auto kPhoto = 1U;
inline constexpr auto kPlayDocument = 2U;
inline constexpr auto kPlayPhoto = 3U;

inline constexpr auto kSticker = 1U << 0;
inline constexpr auto kGifv = 1U << 1;
inline constexpr auto kVoice = 1U << 2;
inline constexpr auto kVideoMessage = 1U << 3;
inline constexpr auto kSong = 1U << 4;
inline constexpr auto kVideo = 1U << 5;
inline constexpr auto kHasVideo = 1U << 6;

} // namespace Data::AutoDownload::Rust

// Rows contain seven signed wire limits in Type order. Tables contain three
// consecutive rows in Source order. Pointers are aligned, borrowed for the
// call, and writable only for the mutable entry points.
extern "C" {

void tg_auto_download_defaults(std::int32_t *row, std::int32_t source);
std::int64_t tg_auto_download_limit(
	const std::int32_t *row, std::int32_t source, std::int32_t type);
std::uint8_t tg_auto_download_should(
	const std::int32_t *row,
	std::int32_t source,
	std::int32_t type,
	std::int64_t size);
std::uint8_t tg_auto_download_has_enabled(
	const std::int32_t *row, std::int32_t source);
std::uint8_t tg_auto_download_media(
	const std::int32_t *row,
	std::int32_t source,
	std::int32_t peerOverride,
	std::uint32_t media,
	std::uint32_t flags,
	std::int64_t size);
std::uint8_t tg_auto_download_document_without_peer(
	const std::int32_t *table, std::uint32_t flags, std::int64_t size);
void tg_auto_download_disable_autoplay(std::int32_t *table);
std::uint8_t tg_auto_download_supported_version(std::int32_t version);
std::uint8_t tg_auto_download_normalize(
	std::int32_t *table, std::int32_t version);
std::int32_t tg_auto_download_decode_override(std::int32_t value);

} // extern "C"
