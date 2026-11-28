/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "data/business/data_business_common.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace Data {

static_assert(std::is_same_v<TimeId, std::int32_t>);
static_assert(std::is_standard_layout_v<WorkingInterval>);
static_assert(std::is_trivially_copyable_v<WorkingInterval>);
static_assert(sizeof(WorkingInterval) == 2 * sizeof(std::int32_t));
static_assert(alignof(WorkingInterval) == alignof(std::int32_t));
static_assert(offsetof(WorkingInterval, start) == 0);
static_assert(offsetof(WorkingInterval, end) == sizeof(std::int32_t));
static_assert(WorkingInterval::kDay == 86'400);
static_assert(WorkingInterval::kWeek == 604'800);
static_assert(WorkingInterval::kInNextDayMax == 21'600);

extern "C" {

// The output span is borrowed for the duration of this synchronous callback.
using BusinessHoursOutput = void (*)(
	void *context,
	const WorkingInterval *list,
	std::size_t count);

void tg_business_hours_normalize(
	const WorkingInterval *list,
	std::size_t count,
	void *context,
	BusinessHoursOutput output);

void tg_business_hours_extract_day(
	const WorkingInterval *list,
	std::size_t count,
	std::int32_t day,
	void *context,
	BusinessHoursOutput output);

void tg_business_hours_remove_day(
	const WorkingInterval *list,
	std::size_t count,
	std::int32_t day,
	void *context,
	BusinessHoursOutput output);

void tg_business_hours_replace_day(
	const WorkingInterval *list,
	std::size_t count,
	std::int32_t day,
	const WorkingInterval *replacement,
	std::size_t replacementCount,
	void *context,
	BusinessHoursOutput output);

bool tg_business_hours_is_full_open(
	const WorkingInterval *list,
	std::size_t count);

} // extern "C"
} // namespace Data
