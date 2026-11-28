/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct EmojiStatusesState;

extern "C" {

using EmojiStatusesClock = std::int32_t (*)(void *);
using EmojiStatusesClear = void (*)(void *, std::uintptr_t);
using EmojiStatusesTimer = void (*)(void *, std::int64_t);
using EmojiStatusesReadEntry = bool (*)(void *, std::size_t);
using EmojiStatusesVisitEntry = void (*)(void *);

EmojiStatusesState *tdesktop_emoji_statuses_create();
void tdesktop_emoji_statuses_destroy(EmojiStatusesState *state);
bool tdesktop_emoji_statuses_prepare(
	EmojiStatusesState *state, std::uint8_t slot, std::uint64_t *hash);
void tdesktop_emoji_statuses_sent(
	EmojiStatusesState *state, std::uint8_t slot, std::int32_t id);
void tdesktop_emoji_statuses_finished(
	EmojiStatusesState *state, std::uint8_t slot, bool failed);
void tdesktop_emoji_statuses_set_hash(
	EmojiStatusesState *state, std::uint8_t slot, std::uint64_t hash);
bool tdesktop_emoji_statuses_schedule_recent(EmojiStatusesState *state);
bool tdesktop_emoji_statuses_recent_scheduled(const EmojiStatusesState *state);
void tdesktop_emoji_statuses_read_list(
	std::size_t count,
	void *context,
	EmojiStatusesReadEntry read,
	EmojiStatusesVisitEntry append,
	EmojiStatusesVisitEntry empty);
std::int32_t tdesktop_emoji_statuses_clear_at(
	const EmojiStatusesState *state, std::uintptr_t peer);
void tdesktop_emoji_statuses_register_clear(
	EmojiStatusesState *state,
	std::uintptr_t peer,
	std::int32_t until,
	void *context,
	EmojiStatusesClock clock,
	EmojiStatusesClear clear,
	EmojiStatusesTimer timer);
void tdesktop_emoji_statuses_process_clear(
	EmojiStatusesState *state,
	void *context,
	EmojiStatusesClock clock,
	EmojiStatusesClear clear,
	EmojiStatusesTimer timer);

} // extern "C"
