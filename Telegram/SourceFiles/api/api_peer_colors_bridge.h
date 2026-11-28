/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::PeerColorsBridge {

inline constexpr auto kIndexCount = 64;
inline constexpr auto kPatternCount = 3;

struct Row {
	std::uint8_t index;
	bool hidden;
	bool hasLight;
	bool hasDark;
	bool hasGroup;
	bool hasChannel;
	std::int32_t group;
	std::int32_t channel;
	std::uint32_t light[kPatternCount];
	std::uint32_t dark[kPatternCount];
};

struct Index {
	bool hasGroup;
	bool hasChannel;
	std::int32_t group;
	std::int32_t channel;
	std::uint32_t light[kPatternCount];
	std::uint32_t dark[kPatternCount];
	std::size_t profileSource;
};

extern "C" {
bool tdesktop_peer_colors_valid_index(std::int32_t index);
std::uint32_t tdesktop_peer_colors_serialize(std::int32_t color);
std::size_t tdesktop_peer_colors_collect(
	const Row *rows,
	std::size_t count,
	bool profile,
	Index *indices,
	std::uint8_t *suggested);
std::int32_t tdesktop_peer_colors_level(
	bool isDefault,
	bool hasLevel,
	std::int32_t level);
std::uint8_t tdesktop_peer_colors_profile_variant(bool night);
} // extern "C"

} // namespace Api::PeerColorsBridge
