/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

extern "C" {

using CloudThemePredicate = std::uint8_t (*)(const void *, std::size_t);

enum class CloudThemeUpdate : std::uint8_t {
	Ignore,
	Document,
	Settings,
};

std::size_t tdesktop_cloud_theme_find(
	std::size_t count,
	const void *context,
	CloudThemePredicate matches);
std::uint8_t tdesktop_cloud_theme_same_settings(
	std::uint8_t was,
	std::uint8_t now,
	const void *context,
	CloudThemePredicate equal);
std::uint8_t tdesktop_cloud_theme_gift_accent_fallback(
	bool dark,
	bool hasOutgoingAccent,
	bool hasMessageColors);
CloudThemeUpdate tdesktop_cloud_theme_update(
	std::uint64_t currentId,
	std::uint64_t currentDocument,
	std::uint64_t incomingId,
	std::uint64_t incomingDocument,
	bool hasSettings);
std::uint64_t tdesktop_cloud_theme_install_id(
	std::uint64_t id,
	bool hasDocument,
	bool hasEmoticon);
std::int32_t tdesktop_cloud_theme_emoji_update_limit(bool testing);
std::uint8_t tdesktop_cloud_theme_testing_variants(
	bool hasDarkAccent,
	bool hasAccent,
	bool dark);
std::int32_t tdesktop_cloud_theme_testing_color(
	const std::uint16_t *data,
	std::size_t size);

} // extern "C"
