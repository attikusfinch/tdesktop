/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::InviteLinksBridge {

enum class PermanentOp : std::uint8_t { Prepend, Set, Clear };
enum class PermanentAction : std::uint8_t { Ignore, Usage, Insert, Remove };

struct PermanentPlan {
	std::int32_t count;
	PermanentAction action;
	bool retire;
	bool afterFirst;
};

enum class JoinAction : std::uint8_t { Ignore, Prepend, Invalidate };

// These callbacks run synchronously. They may access the current C++ list
// but must not call session code or emit events.
using Read = std::uint8_t (*)(const void *, std::size_t);
using Apply = void (*)(void *, std::size_t, bool);

extern "C" {

bool tdesktop_invite_links_active(bool permanent, bool revoked);
PermanentPlan tdesktop_invite_links_permanent(
	PermanentOp operation,
	bool hadPermanent,
	bool incomingPermanent,
	bool sameLink,
	bool usageChanged,
	std::int32_t count);
// Writes at most size indices. Read returns 1 for an active permanent link.
std::size_t tdesktop_invite_links_page(
	std::size_t size,
	bool keepPermanent,
	const void *context,
	Read active,
	std::size_t *order);
std::int32_t tdesktop_invite_links_page_count(
	std::int32_t serverCount,
	std::int32_t actualCount,
	bool keptPermanent);
// Read returns match in bit 0 and revoked in bit 1. Apply receives erase.
std::int32_t tdesktop_invite_links_update(
	std::size_t size,
	std::int32_t count,
	bool external,
	bool revoked,
	void *context,
	Read read,
	Apply apply);
JoinAction tdesktop_invite_links_join_action(bool approved, bool emptyLink);
// Returns -1 for an already usable snapshot, otherwise the length to retain.
std::int32_t tdesktop_invite_links_join_preview(
	std::int32_t cachedCount,
	std::int32_t loaded,
	std::int32_t fullCount);

} // extern "C"
} // namespace Api::InviteLinksBridge
