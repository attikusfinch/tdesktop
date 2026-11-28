/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

class DocumentData;

namespace Data::StickerListsRust {

// Borrowed arrays of document pointers. Rust never dereferences a document.
extern "C" std::intptr_t tg_sticker_lists_find(
	DocumentData *const *items,
	std::intptr_t size,
	const DocumentData *document);
extern "C" std::intptr_t tg_sticker_lists_promote(
	DocumentData **items,
	std::intptr_t size,
	const DocumentData *document);

enum class RecentDates : std::int32_t {
	Keep = 0,
	Prepend = 1,
	Move = 2,
	Request = 3,
	Invalid = 4,
};

extern "C" std::intptr_t tg_sticker_lists_recent_plan(
	DocumentData *const *items,
	std::intptr_t size,
	const DocumentData *document,
	std::intptr_t dates,
	RecentDates *dateAction);

extern "C" std::intptr_t tg_sticker_lists_capped_size(
	std::intptr_t size,
	std::int32_t limit);

extern "C" std::intptr_t tg_sticker_lists_legacy_size(
	std::intptr_t cloudSize,
	std::intptr_t legacySize,
	std::intptr_t removedIndex,
	std::int32_t limit);

} // namespace Data::StickerListsRust
