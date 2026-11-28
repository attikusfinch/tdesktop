/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::BlockedPeersBridge {

enum class RequestAction : std::uint8_t {
	Send,
	Join,
	Displace,
};

// Reads one row from a borrowed list, synchronously. The date output is optional.
using ReadRow = std::uint64_t (*)(
	const void *list,
	std::size_t index,
	std::int32_t *date);

extern "C" {
bool tdesktop_blocked_peers_notify(bool blocking, bool blocked);
RequestAction tdesktop_blocked_peers_request_action(
	bool blocking,
	bool pending,
	bool pendingBlocking);
std::int32_t tdesktop_blocked_peers_page_limit(bool pending, std::int32_t offset);
std::int32_t tdesktop_blocked_peers_slice_total(
	std::int32_t count,
	std::int32_t length);
std::int32_t tdesktop_blocked_peers_updated_total(
	bool blocking,
	std::int32_t total,
	std::size_t length);
std::size_t tdesktop_blocked_peers_find(
	const void *list,
	std::size_t length,
	std::uint64_t id,
	ReadRow read);
bool tdesktop_blocked_peers_slices_equal(
	std::int32_t total,
	const void *list,
	std::size_t length,
	std::int32_t otherTotal,
	const void *otherList,
	std::size_t otherLength,
	ReadRow read);
}

} // namespace Api::BlockedPeersBridge
