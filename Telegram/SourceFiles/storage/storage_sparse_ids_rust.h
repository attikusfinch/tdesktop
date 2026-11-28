/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>
#include <limits>

namespace Storage::SparseIdsRust {

// Optional counts use a sentinel outside the entire signed 32-bit domain.
inline constexpr auto kAbsent = std::numeric_limits<std::int64_t>::min();

struct AddCount {
	std::int64_t count;
	std::uint32_t complete;
};

struct Window {
	std::int64_t skippedBefore;
	std::int64_t skippedAfter;
	std::int32_t first;
	std::int32_t end;
};

extern "C" {

AddCount tdesktop_sparse_ids_add_count(
	std::int64_t current,
	std::int64_t supplied,
	std::int32_t increment,
	std::int64_t sliceSize,
	std::uint32_t sliceFull,
	std::int64_t updatedSize) noexcept;
std::int64_t tdesktop_sparse_ids_remove_count(
	std::int64_t current,
	std::uint32_t decrement) noexcept;
std::uint32_t tdesktop_sparse_ids_count_after(
	std::int64_t rangeFrom,
	std::int64_t tillId,
	std::int64_t suffixSize,
	std::int32_t limit,
	std::uint32_t bottomKnown) noexcept;
Window tdesktop_sparse_ids_window(
	std::int32_t haveBefore,
	std::int32_t haveAfter,
	std::int32_t limitBefore,
	std::int32_t limitAfter,
	std::uint32_t topKnown,
	std::uint32_t bottomKnown,
	std::int64_t count) noexcept;

} // extern "C"
} // namespace Storage::SparseIdsRust
