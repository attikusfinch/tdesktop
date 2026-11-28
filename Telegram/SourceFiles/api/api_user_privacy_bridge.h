/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::UserPrivacyBridge {

enum class Kind : std::uint8_t {
	AllowAll,
	AllowContacts,
	AllowCloseFriends,
	DisallowAll,
	DisallowContacts,
	AllowPremium,
	AllowBots,
	DisallowBots,
	AllowUsers,
	AllowChats,
	DisallowUsers,
	DisallowChats,
};

struct Summary {
	Kind option;
	bool allowPremium;
	bool allowBots;
	bool disallowBots;
};

extern "C" {

// Calls are synchronous. The context and peer identities are borrowed for the
// duration of the call. Callbacks must not throw across the ABI.
using Read = Kind (*)(void *, std::size_t, std::size_t *);
using Resolve = std::uintptr_t (*)(void *, Kind, std::size_t);
using Append = void (*)(void *, Kind, std::uintptr_t);
using Collect = bool (*)(void *, Kind, std::size_t);
using Emit = void (*)(void *, Kind);

Summary tdesktop_user_privacy_read(
	std::size_t count,
	void *context,
	Read read,
	Resolve resolve,
	Append append);

void tdesktop_user_privacy_build(
	Summary summary,
	bool ignoreAlways,
	bool ignoreNever,
	std::size_t alwaysCount,
	std::size_t neverCount,
	void *context,
	Collect collect,
	Emit emit);

} // extern "C"
} // namespace Api::UserPrivacyBridge
