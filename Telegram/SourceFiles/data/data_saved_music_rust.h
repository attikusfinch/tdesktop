/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

// Tokens identify native objects without transferring ownership.
struct SavedMusicWindow {
	std::size_t start;
	std::size_t length;
	std::int32_t skippedBefore;
	std::int32_t skippedAfter;
	std::uint8_t loadMore;
};

extern "C" {

std::uint8_t tdesktop_saved_music_has_id(
	const std::uint64_t *ids, std::size_t size, std::uint64_t id);
std::size_t tdesktop_saved_music_remove_id(
	std::uint64_t *ids, std::size_t size, std::uint64_t id);

std::size_t tdesktop_saved_music_find(
	const std::uintptr_t *items, std::size_t size, std::uintptr_t item);
std::size_t tdesktop_saved_music_edit(
	std::uintptr_t *items,
	std::size_t size,
	std::uintptr_t item,
	std::uint8_t prepend,
	std::int32_t *total);
std::uint8_t tdesktop_saved_music_reorder(
	std::uintptr_t *items,
	std::size_t size,
	std::int32_t from,
	std::int32_t to,
	std::uintptr_t *after);
std::int32_t tdesktop_saved_music_count(std::int32_t total);
std::uint8_t tdesktop_saved_music_count_known(std::int32_t total);
std::uint8_t tdesktop_saved_music_load_before_save(
	std::size_t size, std::uint8_t loaded);
std::uint8_t tdesktop_saved_music_cancel_page(
	std::uint8_t reload, std::uint8_t reloading);
std::int32_t tdesktop_saved_music_page_offset(
	std::uint8_t reload,
	std::uint8_t loaded,
	std::uint8_t pending,
	std::size_t size);
std::int32_t tdesktop_saved_music_page_total(
	std::int32_t reported, std::size_t received);
std::uint8_t tdesktop_saved_music_page_loaded(
	std::int32_t total, std::size_t received, std::size_t size);
void tdesktop_saved_music_window(
	const std::uintptr_t *items,
	std::size_t size,
	std::uintptr_t anchor,
	std::int32_t count,
	std::int32_t limit,
	SavedMusicWindow *out);

} // extern "C"
