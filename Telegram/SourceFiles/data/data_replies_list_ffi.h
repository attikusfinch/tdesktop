/*
This file is part of Telegram Desktop.
For license and copyright information see the LEGAL file.
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct MsgId;

// A borrowed MsgId array is valid only for the duration of each call.
struct RepliesListWindow {
	std::size_t begin;
	std::size_t end;
	std::int64_t nearest;
	std::int32_t skippedBefore;
	std::int32_t skippedAfter;
	// Bit 0 loads around the anchor. Bits 1 and 2 report window shortfalls.
	std::uint32_t requests;
};

struct RepliesListEdit {
	std::size_t index;
	std::int32_t fullCount;
	// 0 leaves the list alone, 1 inserts, 2 erases.
	std::uint8_t action;
	std::uint8_t publishCount;
};

struct RepliesListPlacement {
	std::int64_t id;
	std::int32_t date;
	std::uint8_t server;
};

extern "C" {

// Count pointers are null when the count is unknown.
void tg_replies_list_window(
	const MsgId *ids,
	std::size_t length,
	std::int64_t around,
	std::int64_t root,
	std::int32_t limitBefore,
	std::int32_t limitAfter,
	const std::int32_t *before,
	const std::int32_t *after,
	RepliesListWindow *out);

void tg_replies_list_edit(
	const MsgId *ids,
	std::size_t length,
	std::int64_t id,
	std::uint8_t destroyed,
	const std::int32_t *before,
	const std::int32_t *after,
	const std::int32_t *fullCount,
	RepliesListEdit *out);

// Rows contain the current nonempty slice followed by client-side messages.
// Order has room for length indices. Returns the number of visible rows.
std::size_t tg_replies_list_place_local(
	const RepliesListPlacement *rows,
	std::size_t length,
	std::size_t sliceLength,
	std::int32_t *skippedBefore,
	std::size_t *order);

} // extern "C"
