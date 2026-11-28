/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

enum class WebPageCollageBlock : std::uint8_t {
	Skip,
	Stop,
	Slideshow,
	Collage,
};

extern "C" {

using WebPagePredicate = bool (*)(const void *);

std::uint8_t tdesktop_webpage_parse_type(
	const std::uint16_t *type,
	std::size_t size,
	bool hasEmbed,
	bool hasIv);
bool tdesktop_webpage_ignore_iv(std::uint8_t type);
bool tdesktop_webpage_reject_pending(
	std::int32_t pending,
	std::int32_t next,
	const void *page,
	WebPagePredicate hasUrlOrFailed);
bool tdesktop_webpage_fallback_site(
	const void *context,
	WebPagePredicate hasDescription,
	WebPagePredicate hasViewTitle,
	WebPagePredicate hasUrl);
void tdesktop_webpage_media_flags(
	const void *document,
	WebPagePredicate isVideoFile,
	bool hasPhoto,
	const void *collage,
	WebPagePredicate hasCollage,
	std::uint8_t textFields,
	bool *large,
	bool *cover);
bool tdesktop_webpage_clear_request(std::int32_t pending, std::int32_t next);
bool tdesktop_webpage_small_photo(
	std::uint8_t type,
	const void *site,
	WebPagePredicate prefersLargeMedia);

WebPageCollageBlock tdesktop_webpage_collage_block(std::uint32_t type);
bool tdesktop_webpage_extract_collage(
	void *context,
	std::size_t count,
	std::uint32_t (*kindAt)(const void *, std::size_t),
	void (*prepare)(void *),
	bool (*append)(void *, std::size_t));
bool tdesktop_webpage_collage_video(
	const void *document,
	WebPagePredicate isVideoMessage,
	WebPagePredicate isVideoFile,
	WebPagePredicate isAnimation);

} // extern "C"
