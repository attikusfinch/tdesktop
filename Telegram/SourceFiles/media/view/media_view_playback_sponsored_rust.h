/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::View::PlaybackSponsoredRust {

enum class Action : std::int32_t {
	Close,
	PromotePremium,
	Pause,
	Unpause,
};

enum class UpdateAction : std::int32_t {
	Start,
	FinishStart,
	Hide,
	Finish,
	Restore,
	Wait,
};

struct Update {
	std::int64_t delay;
	UpdateAction action;
};

struct Countdown {
	std::int64_t secondsTill;
	double allowCloseLeft;
	double allowedProgress;
	bool allowClose;
};

extern "C" {
bool tg_playback_sponsored_reset(
	bool initial,
	std::size_t index,
	std::size_t count,
	std::int64_t left);
std::int64_t tg_playback_sponsored_delay(std::int64_t delay);
std::int64_t tg_playback_sponsored_remaining(
	std::int64_t left,
	std::int64_t now,
	std::int64_t start);
Update tg_playback_sponsored_update(
	std::int64_t previous,
	std::int64_t left,
	bool hasMessage,
	std::int64_t durationMin,
	std::int64_t durationMax);
Countdown tg_playback_sponsored_countdown(
	std::int64_t now,
	std::int64_t pausedAt,
	std::int64_t startedAt,
	std::int64_t allowCloseAt,
	bool allowClose,
	bool animationsDisabled,
	std::int64_t fadeDuration);
Action tg_playback_sponsored_close_click(bool allowClose);
bool tg_playback_sponsored_link_click(bool pressed, bool over);
} // extern "C"

} // namespace Media::View::PlaybackSponsoredRust
