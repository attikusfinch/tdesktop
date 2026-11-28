/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

extern "C" {

std::int32_t tdesktop_birthday_create(
	std::int32_t day,
	std::int32_t month,
	std::int32_t year);
std::int32_t tdesktop_birthday_from_serialized(std::int32_t value);
std::int32_t tdesktop_birthday_day(std::int32_t value);
std::int32_t tdesktop_birthday_month(std::int32_t value);
std::int32_t tdesktop_birthday_year(std::int32_t value);
std::int32_t tdesktop_birthday_age(
	std::int32_t value,
	std::int32_t year,
	std::int32_t month,
	std::int32_t day);
bool tdesktop_birthday_is_today(
	std::int32_t value,
	std::int32_t month,
	std::int32_t day);
std::int32_t tdesktop_birthday_month_days(
	std::int32_t year,
	std::int32_t month);

} // extern "C"
