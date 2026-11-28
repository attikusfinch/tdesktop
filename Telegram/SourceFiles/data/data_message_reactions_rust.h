/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace Data::MessageReactionsRust {

// Reaction IDs are indices into a native table owned by the synchronous caller.
struct Count {
	std::size_t id;
	std::int32_t count;
	std::int32_t order;
	std::uint8_t my;
	std::uint8_t present;
};

struct LocalCount {
	std::int32_t count;
	std::uint8_t chosen;
	std::uint8_t target;
	std::uint8_t evict;
};

struct Recent {
	std::uint64_t peer;
	std::uint8_t my;
	std::uint8_t big;
};

static_assert(std::is_standard_layout_v<Count>);
static_assert(offsetof(Count, count) == sizeof(std::size_t));
static_assert(offsetof(Count, my) == sizeof(std::size_t) + 8);
static_assert(offsetof(Count, present) == sizeof(std::size_t) + 9);
static_assert(std::is_standard_layout_v<LocalCount>);
static_assert(offsetof(LocalCount, chosen) == 4);
static_assert(offsetof(LocalCount, target) == 5);
static_assert(offsetof(LocalCount, evict) == 6);
static_assert(sizeof(LocalCount) == 8);
static_assert(std::is_standard_layout_v<Recent>);
static_assert(offsetof(Recent, my) == 8);
static_assert(offsetof(Recent, big) == 9);

extern "C" {

// Each nonempty buffer is valid for its stated length. Output buffers are
// disjoint from inputs. Merge has room for size + incomingSize rows.
std::uint8_t td_message_reactions_plan_add(
	LocalCount *rows,
	std::size_t size,
	std::int32_t limit,
	std::int32_t *addedCount);
std::int32_t td_message_reactions_decrement(
	std::int32_t count,
	std::int32_t amount,
	std::uint8_t participant);
std::size_t td_message_reactions_filter_recent(
	const Recent *recent,
	std::size_t size,
	std::uint64_t peer,
	std::uint8_t mine,
	std::uint8_t *remove);
std::uint8_t td_message_reactions_same_recent(
	const Recent *a,
	const Recent *b,
	std::size_t size);
std::uint8_t td_message_reactions_counts_changed(
	const Count *current,
	std::size_t size,
	const Count *incoming,
	std::size_t incomingSize);
std::uint8_t td_message_reactions_merge_counts(
	Count *current,
	std::size_t size,
	const Count *incoming,
	std::size_t incomingSize,
	std::uint8_t min,
	std::size_t *resultSize,
	std::size_t *presentSize);

} // extern "C"
} // namespace Data::MessageReactionsRust
