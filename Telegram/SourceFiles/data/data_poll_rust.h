/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Data::PollRust {

struct Option {
	const char *data;
	std::size_t size;
};

struct Vote {
	std::int32_t count;
	std::uint8_t chosen;
	std::uint8_t correct;
};

struct Result {
	Option option;
	Vote vote;
	std::uint8_t hasCount;
};

extern "C" {

// Options borrow bytes for the duration of each call. The vote arrays have
// one entry per corresponding option. All mutable buffers are disjoint.
void td_poll_preserve_votes(
	const Option *oldOptions,
	const Vote *oldVotes,
	std::size_t oldSize,
	const Option *options,
	Vote *votes,
	std::size_t size);

// A missing match is reported as size. Keep matches in wire order for native
// recent-voter updates. hasResults distinguishes an absent and an empty list.
std::uint8_t td_poll_apply_results(
	const Option *options,
	Vote *votes,
	std::size_t size,
	const Result *results,
	std::size_t resultSize,
	std::size_t *matches,
	std::uint8_t hasResults,
	std::uint8_t minimal,
	std::int32_t *total,
	std::int32_t incomingTotal,
	std::uint8_t *canViewStats,
	std::uint8_t incomingCanViewStats);

std::int64_t td_poll_auto_close_reload_delay(std::uint8_t closed);
std::uint8_t td_poll_reload_eligible(
	std::uint8_t closed,
	std::int64_t lastUpdate,
	std::int64_t now);

} // extern "C"
} // namespace Data::PollRust
