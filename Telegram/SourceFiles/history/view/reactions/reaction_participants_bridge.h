/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace HistoryView::Reactions::ParticipantsBridge {

inline constexpr std::size_t kAll = 0;
inline constexpr std::size_t kRead = 1;

struct State;
struct Entry {
	std::uint64_t peer;
	std::size_t reaction;
};
struct Page {
	std::size_t reaction;
	std::int32_t limit;
};

extern "C" {
State *td_reaction_participants_new(std::size_t shown);
State *td_reaction_participants_clone(const State *state);
void td_reaction_participants_drop(State *state);
std::size_t td_reaction_participants_shown(const State *state);
bool td_reaction_participants_select(State *state, std::size_t reaction);
std::size_t td_reaction_participants_cached_count(const State *state);
Entry td_reaction_participants_cached_row(const State *state, std::size_t index);
std::size_t td_reaction_participants_restore_reaction(
	const State *state,
	std::uint64_t peer);
std::uint64_t td_reaction_participants_id(
	State *state,
	std::uint64_t peer,
	std::size_t reaction);
Page td_reaction_participants_page(
	const State *state,
	bool more,
	bool pending,
	bool allOffset,
	bool filteredOffset);
void td_reaction_participants_apply(
	State *state,
	std::size_t requested,
	Entry entry,
	bool shown,
	bool appended);
bool td_reaction_participants_remove(State *state, std::uint64_t peer);
std::size_t td_reaction_participants_default(
	bool selectedExists,
	bool selectedEmpty,
	bool hasRead);
bool td_reaction_participants_tabs(
	const std::int32_t *counts,
	const std::uint8_t *read,
	std::size_t len,
	std::size_t *order,
	std::int32_t *total);
} // extern "C"

struct Deleter {
	void operator()(State *state) const {
		td_reaction_participants_drop(state);
	}
};
using Pointer = std::unique_ptr<State, Deleter>;

} // namespace HistoryView::Reactions::ParticipantsBridge
