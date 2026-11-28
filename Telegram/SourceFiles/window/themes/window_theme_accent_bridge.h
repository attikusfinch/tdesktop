/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Window::Theme::AccentBridge {

struct Bytes {
	const char *data;
	std::size_t size;
};

struct Row {
	Bytes name;
	Bytes value;
	Bytes fallback;
};

struct Slot {
	std::uint32_t raw;
	std::int32_t leaf;
	std::uint8_t writeKey;
};

struct Leaf {
	std::int32_t rule;
	std::uint32_t raw;
};

struct Pair {
	std::int32_t over;
	std::int32_t under;
};

struct Entry {
	std::int32_t type;
	std::uint32_t raw;
};

struct Bounds {
	std::int32_t min;
	std::int32_t max;
	std::int32_t threshold;
};

// Colors are packed as AABBGGRR. Views and callbacks are borrowed for the call.
extern "C" {
using Index = std::int32_t (*)(const char *, std::size_t);
using Hue = std::int32_t (*)(std::uint32_t);

std::size_t td_theme_accent_recipe(
	const Row *defaults,
	std::size_t count,
	const Row *overrides,
	std::size_t overrideCount,
	const Pair *contrast,
	std::size_t contrastCount,
	const std::uint8_t *rules,
	std::int32_t baseHue,
	std::int32_t threshold,
	Index index,
	Hue hue,
	Slot *slots,
	Leaf *leaves);

std::size_t td_theme_accent_encode(
	const Entry *entries,
	std::size_t count,
	char *output);
std::int32_t td_theme_accent_decode(
	const char *data,
	std::size_t size,
	Entry *output);

// Configure supplies views of static rule strings, which Qt may retain.
using Rule = void (*)(void *, Bytes, Bytes, Bytes);
void td_theme_accent_configure(
	std::int32_t type,
	Bounds *bounds,
	void *context,
	Rule rule);

using ReadAccent = bool (*)(void *, bool);
void td_theme_accent_select(bool enabled, void *context, ReadAccent read);
std::int32_t td_theme_accent_lightness(
	std::int32_t lightness,
	std::int32_t min,
	std::int32_t max);
} // extern "C"

} // namespace Window::Theme::AccentBridge
