/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Data::ChatFiltersRust {

enum class Property : std::uint32_t {
	Never = 0,
	Community = 1,
	Badges = 2,
	Muted = 3,
	FolderKnown = 4,
	Archived = 5,
	FakeUnread = 6,
	Always = 7,
};

enum class ReconcileAction : std::uint32_t {
	Insert = 0,
	Update = 1,
	SwapAndUpdate = 2,
};

struct ReconcileStep {
	std::size_t source;
	ReconcileAction action;
};

inline constexpr auto PinnedNewException = std::uint8_t(2);

extern "C" {

using Query = std::uint8_t(void *, std::uint32_t);

std::uint16_t td_chat_filter_static_title(std::uint16_t, std::uint8_t);
std::uint16_t td_chat_filter_chatlist(
	std::uint16_t, std::uint8_t, std::uint8_t);
std::uint16_t td_chat_filter_user_type(std::uint8_t, std::uint8_t);
std::uint16_t td_chat_filter_chat_type(std::uint8_t);
std::uint8_t td_chat_filter_contains(
	std::uint16_t, std::uint16_t, std::uint8_t, void *, Query *);
std::uint8_t td_chat_filter_can_remove(std::uint16_t, std::size_t);
std::uint8_t td_chat_filter_rule_flags_changed(std::uint16_t, std::uint16_t);
std::uint8_t td_chat_filter_chatlist_flags_changed(
	std::uint16_t, std::uint16_t);
std::uint8_t td_chat_filter_notify_received(
	std::uint8_t, std::uint8_t, std::uint8_t);
std::uint8_t td_chat_filter_needs_archive(std::uint16_t);
std::size_t td_chat_filter_find(
	const std::int32_t *, std::size_t, std::int32_t);
ReconcileStep td_chat_filter_reconcile(
	const std::int32_t *, std::size_t, std::size_t, std::int32_t);
std::uint8_t td_chat_filter_needs_default(const std::int32_t *, std::size_t);
std::uint8_t td_chat_filter_order(
	const std::int32_t *, std::size_t,
	const std::int32_t *, std::size_t, std::size_t *);
std::int32_t td_chat_filter_lookup_id(
	const std::int32_t *, std::size_t, std::size_t, std::uint8_t);
void td_chat_filter_pinned(
	const std::uintptr_t *, std::size_t,
	const std::uintptr_t *, std::size_t, std::size_t, std::uint8_t *);

} // extern "C"

} // namespace Data::ChatFiltersRust
