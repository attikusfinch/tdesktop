/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Countries {

struct PhoneData;

namespace details {

struct PhoneText {
	const char16_t *data;
	std::size_t size;
};

struct PhonePattern {
	PhoneText text;
	const std::uint8_t *classes;
};

struct PhoneCode {
	PhoneText code;
	const PhoneText *prefixes;
	std::size_t prefixCount;
	const PhonePattern *patterns;
	std::size_t patternCount;
	std::size_t countryIndex;
	std::size_t codeIndex;
};

inline constexpr std::uint8_t kOnlyGroups = 1;
inline constexpr std::uint8_t kSkipCode = 2;
inline constexpr std::uint8_t kIncomplete = 4;
inline constexpr std::uint8_t kOnlyCode = 8;

inline constexpr std::uint8_t kPatternDigit = 1;
inline constexpr std::uint8_t kPatternSpace = 2;

using PhoneResult = void (*)(
	void *context,
	std::size_t countryIndex,
	std::size_t codeIndex,
	const char16_t *formatted,
	std::size_t formattedSize,
	const std::int32_t *groups,
	std::size_t groupCount);

extern "C" {

const PhoneData *td_country_phones_create(const PhoneCode *codes, std::size_t count);
void td_country_phones_destroy(const PhoneData *data);

std::size_t td_country_phones_lookup(
	const PhoneData *data,
	PhoneText phone,
	std::uint8_t allowEmpty,
	std::size_t *codeSize);

void td_country_phones_format(
	const PhoneData *data,
	PhoneText phone,
	std::uint8_t flags,
	void *context,
	PhoneResult result);

} // extern "C"
} // namespace details
} // namespace Countries
