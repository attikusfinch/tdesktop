/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Api::GlobalPrivacyBridge {

struct Settings {
	std::int32_t chargeStars;
	std::uint8_t unarchive;
	std::uint8_t gifts;
	bool archive;
	bool hideReadTime;
	bool requirePremium;
};

struct WireFlags {
	std::uint32_t settings;
	std::uint32_t gifts;
};

enum class PaidPeer : std::uint8_t {
	Self,
	Anonymous,
	User,
	Chat,
	Channel,
};

extern "C" {

WireFlags td_global_privacy_encode(Settings settings, bool premiumAllowed);
Settings td_global_privacy_decode(std::uint32_t flags);
std::uint8_t td_global_privacy_decode_gifts(
	std::uint32_t flags,
	std::uint32_t giftFlags);
Settings td_global_privacy_premium_retry(Settings settings);
std::uint64_t td_global_privacy_paid_peer(std::uint8_t kind, std::uint64_t id);

} // extern "C"
} // namespace Api::GlobalPrivacyBridge
