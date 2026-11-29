/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::View::PipControlsRust {

enum class OverState : std::int32_t {
	None,
	Close,
	Enlarge,
	Playback,
	VolumeToggle,
	VolumeController,
	Other,
	Unpressed,
};

enum class ReleaseAction : std::int32_t {
	Seek,
	Volume,
	Cancel,
	Close,
	Enlarge,
	ToggleVolume,
	TogglePlayback,
	Remember,
};

enum class PlaybackAction : std::int32_t {
	Close,
	Restart,
	Resume,
	Pause,
};

struct HoverUpdate {
	OverState previousShown;
	bool changed;
	bool visibilityChanged;
	bool visible;
};

struct PlaybackTimes {
	std::int64_t durationMs;
	std::int64_t position;
};

struct PlaybackSeconds {
	std::int64_t elapsed;
	std::int64_t remaining;
};

extern "C" {
OverState tg_pip_hit_state(
	bool inside,
	bool close,
	bool enlarge,
	bool playback,
	bool volumeToggle,
	bool volumeController);
HoverUpdate tg_pip_hover_update(
	OverState previous,
	OverState next);
OverState tg_pip_shown_active(OverState over, OverState pressed);
bool tg_pip_drags_control(OverState pressed);
ReleaseAction tg_pip_release_action(
	OverState pressed,
	OverState over,
	bool dragging);
bool tg_pip_double_click(OverState over, OverState lastHandled);
double tg_pip_slider_value(std::int32_t offset, std::int32_t width);
bool tg_pip_seek_should_pause(bool paused, bool finished);
bool tg_pip_seek_start_paused(bool pausedBySeek, bool finished);
double tg_pip_toggled_volume(double volume, double lastPositive);
PlaybackAction tg_pip_playback_action(
	bool failed,
	bool finished,
	bool active,
	bool paused);
bool tg_pip_update_progress(
	std::int64_t position,
	std::int64_t length,
	std::int64_t unknown,
	bool pausedBySeek);
PlaybackTimes tg_pip_playback_times(
	std::int64_t position,
	std::int64_t length,
	std::int32_t frequency,
	bool stoppedAtEnd,
	bool stoppedOrStopping);
PlaybackSeconds tg_pip_playback_seconds(
	std::int64_t position,
	std::int64_t length,
	std::int64_t frequency);
} // extern "C"

} // namespace Media::View::PipControlsRust
