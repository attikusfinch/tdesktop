/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

inline constexpr auto kTdLangPluralDefaultRule = std::uint8_t(0);

extern "C" {

std::uint8_t td_lang_plural_rule(std::uint64_t key, std::uint64_t parent);

std::uint16_t td_lang_plural_shift(
	std::uint8_t rule,
	std::uint8_t useLanguageRule,
	std::int32_t n,
	std::int32_t i,
	std::int32_t v,
	std::int32_t f);

} // extern "C"
