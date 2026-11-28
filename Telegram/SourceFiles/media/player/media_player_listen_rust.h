/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Player {

struct ListenAccounting {
	std::int64_t listenedMs = 0;
	std::int64_t playStartedAt = 0;
	std::int64_t playing = 0;
};

enum class ListenEvent : std::uint8_t {
	Replace,
	Play,
	Pause,
	Stop,
	Finalize,
};

enum class ListenAction : std::uint8_t {
	None,
	CancelTimer,
	ArmTimer,
	Report,
	CancelTimerAndReport,
};

extern "C" {
using ListenClock = std::int64_t (*)();

ListenAction tdesktop_player_listen_update(
	ListenAccounting *accounting,
	ListenEvent event,
	ListenClock now);
std::int32_t tdesktop_player_listen_take_duration(
	ListenAccounting *accounting,
	std::uint8_t hasDocument);
}

} // namespace Media::Player
