/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::AuthorizationSessionsBridge {

struct Utf16 {
	const unsigned short *data;
	std::size_t size;
};

struct Session {
	std::uint64_t hash;
	std::uint32_t flags;
	std::int32_t apiId;
	std::int32_t active;
	std::int32_t created;
	Utf16 version;
};

enum class Client : std::uint8_t { Other, Desktop, GitHub };

struct Version {
	std::int32_t value;
	bool formatDesktop;
	std::size_t offset;
};

struct Entry {
	std::uint64_t hash;
	std::int32_t active;
	Client client;
	bool incomplete;
	bool callsDisabled;
	Version version;
};

struct Review {
	std::uint64_t hash;
	std::uint64_t botId;
	std::uint64_t botAccessHash;
	std::int32_t date;
	bool unconfirmed;
	Utf16 device;
	Utf16 location;
	Utf16 botName;
};

struct UpdateKey {
	std::uint64_t hash;
	std::uint64_t botId;
	std::int32_t date;
	bool unconfirmed;
};

enum class Action : std::uint8_t { Ignore, Keep, Append, Erase, Replace };

struct Change {
	std::size_t index;
	Action action;
};

extern "C" {

void td_authorization_entries(const Session *, std::size_t, Entry *);
void td_authorization_reconcile(
	const Review *current,
	std::size_t currentSize,
	const Review *snapshot,
	std::size_t snapshotSize,
	const std::uint64_t *pending,
	std::size_t pendingSize,
	bool bots,
	std::uint8_t *remove);
Change td_authorization_apply(
	const UpdateKey *,
	std::size_t,
	UpdateKey,
	const std::int32_t *reviewed);
bool td_authorization_try_sort(
	const std::int32_t *times,
	std::size_t split,
	std::size_t size,
	std::size_t *order);
void td_authorization_update_ttl(
	void *,
	std::int32_t,
	void (*cancel)(void *),
	void (*send)(void *, std::int32_t),
	void (*publish)(void *, std::int32_t));

} // extern "C"
} // namespace Api::AuthorizationSessionsBridge
