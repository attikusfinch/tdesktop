/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Data::NotifySettingsRust {

inline constexpr auto kMute = std::uint32_t(1);
inline constexpr auto kSilent = std::uint32_t(2);
inline constexpr auto kSound = std::uint32_t(4);
inline constexpr auto kUnknown = std::uint32_t(8);
inline constexpr auto kSilentValue = std::uint32_t(16);

struct Layer {
	std::int32_t until;
	std::uint32_t flags;
};

struct Resolution {
	std::int32_t delay;
	std::uint32_t unknown;
	std::uint32_t soundLayer;
	std::uint32_t flags;
};

static_assert(sizeof(Layer) == 8 && alignof(Layer) == 4);
static_assert(sizeof(Resolution) == 16 && alignof(Resolution) == 4);

extern "C" Resolution tdesktop_notify_resolve(
	const Layer *layers,
	std::int32_t now,
	bool self);
extern "C" std::int32_t tdesktop_notify_mute_until(
	std::int32_t now,
	std::int32_t period,
	bool forever,
	bool unmute);
extern "C" std::uint32_t tdesktop_notify_default_type(
	bool user,
	bool group);
extern "C" bool tdesktop_notify_default_affects(
	std::uint32_t peerFlags,
	std::uint32_t defaultFlags);
inline constexpr auto kApplyMute = std::uint32_t(1);
inline constexpr auto kApplySound = std::uint32_t(2);
inline constexpr auto kApplyPreviews = std::uint32_t(4);
inline constexpr auto kApplySilent = std::uint32_t(8);
inline constexpr auto kApplyStories = std::uint32_t(16);

extern "C" std::uint32_t tdesktop_notify_update_fields(
	std::int32_t oldMute,
	std::int32_t newMute,
	std::uint32_t oldFlags,
	std::uint32_t newFlags,
	bool sameSound,
	bool hasSound,
	bool replace);

} // namespace Data::NotifySettingsRust
