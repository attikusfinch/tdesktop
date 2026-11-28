/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Player::SpeedRust {

extern "C" {
double tdesktop_player_speed_snap(
	double value,
	double speed,
	double min,
	double max);
double tdesktop_player_speed_boost_drag(
	double speed,
	std::int32_t delta,
	double perUnit,
	double min,
	double max);
std::int64_t tdesktop_player_speed_boost_settle(
	double speed,
	double appliedSpeed,
	std::int64_t elapsedMs);
} // extern "C"

} // namespace Media::Player::SpeedRust
