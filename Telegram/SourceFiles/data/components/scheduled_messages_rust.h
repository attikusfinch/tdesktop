/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Data::ScheduledRust {

struct Position {
	std::int64_t id;
	std::int32_t date;
	std::size_t index;
};

struct SnapshotItem {
	std::uintptr_t identity;
	std::uint8_t sending;
	std::uint8_t failed;
};

extern "C" {

std::int64_t td_scheduled_convert_id(
	std::int64_t id,
	std::int64_t serverMax,
	std::uint8_t toLocal);

void td_scheduled_sort(Position *positions, std::size_t count);

// Output has one entry per item. Identities are opaque, history-local tokens.
void td_scheduled_snapshot_removals(
	const SnapshotItem *items,
	std::size_t count,
	const std::uintptr_t *received,
	std::size_t receivedCount,
	std::uint8_t emptySnapshot,
	std::uint8_t *remove);

std::uint8_t td_scheduled_request_due(
	std::uint8_t inFlight,
	std::int64_t received,
	std::int64_t now,
	std::int64_t limit,
	std::uint8_t cleanup);

} // extern "C"
} // namespace Data::ScheduledRust
