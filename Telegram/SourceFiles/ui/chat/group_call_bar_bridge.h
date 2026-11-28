/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::GroupCallBarBridge {

struct Countdown {
	std::int64_t days;
	std::int64_t hours, minutes, seconds;
	bool late;
};

enum class Schedule : std::uint8_t {
	Join,
	ClearSchedule,
	CreateSchedule,
	UpdateSchedule,
};

struct ButtonPosition {
	std::int32_t inset, top;
	bool centered;
};

struct TextGeometry {
	std::int32_t statusTop, available;
	bool elide;
};

extern "C" {
std::int64_t tdesktop_group_call_precise_date(
	std::int64_t now, std::int32_t date, std::int32_t unixNow);
Countdown tdesktop_group_call_countdown(std::int64_t duration);
// A negative delay requests a repeating timer if no timer is active.
std::int64_t tdesktop_group_call_next_tick(std::int64_t duration, bool days);
Schedule tdesktop_group_call_schedule(std::int32_t date, bool scheduled);
bool tdesktop_group_call_narrow(std::int32_t width, std::int32_t minWidth);
ButtonPosition tdesktop_group_call_button(
	std::int32_t width, std::int32_t buttonWidth, std::int32_t minWidth,
	std::int32_t height, std::int32_t line, std::int32_t buttonHeight);
TextGeometry tdesktop_group_call_text(
	std::int32_t left, std::int32_t titleTop, std::int32_t fontHeight,
	std::int32_t buttonX, std::int32_t titleWidth);
std::int32_t tdesktop_group_call_content_top(
	std::int32_t height, std::int32_t line, std::int32_t itemHeight);
}

} // namespace Ui::GroupCallBarBridge
