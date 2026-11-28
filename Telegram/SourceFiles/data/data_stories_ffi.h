/*
This file is part of Telegram Desktop.
For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.
*/
#pragma once

#include <stddef.h>
#include <stdint.h>

struct TgStoriesWindow {
	size_t begin;
	size_t end;
	uint8_t load_more;
};

struct TgStoriesSourceOrder {
	uint64_t peer_id;
	int32_t last;
	uint32_t flags;
	size_t input_index;
};

enum : uint32_t {
	kTgStoriesPremium = 1,
	kTgStoriesUnread = 2,
};

// Nonempty slices must be valid and initialized for the synchronous call.
// Outputs are writable and disjoint from inputs. Empty slices may be null.
// The pinned output has room for list_size + pinned_size entries.
extern "C" {
size_t tg_stories_pinned_order(
	const int32_t *list, size_t list_size,
	const int32_t *pinned, size_t pinned_size, int32_t *output);
void tg_stories_window(
	const int32_t *ids, size_t size, int32_t around, size_t limit,
	TgStoriesWindow *output);
void tg_stories_sort_sources(
	TgStoriesSourceOrder *rows, size_t size, uint64_t self, uint64_t service);
int32_t tg_stories_read_till(int32_t previous, int32_t incoming);
uint8_t tg_stories_expired(int32_t expires, int32_t now);
}
