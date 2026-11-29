/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Editor::AudioTimelineRust {

struct WaveformView {
	std::int64_t duration;
	std::int64_t from;
	double span;
	double barWidth;
	double minHeight;
	double ratio;
	std::int32_t x;
	std::int32_t bottom;
	std::int32_t width;
	std::int32_t height;
	std::int32_t slots;
	std::int32_t peak;
};

struct Bar {
	double x;
	double y;
	double height;
};

struct Label {
	std::int32_t x;
	std::int32_t width;
	bool fade;
};

enum class TrackAction : std::int32_t {
	Stop,
	Reuse,
	Replace,
};

enum class PlayAction : std::int32_t {
	Keep,
	Start,
	Stop,
};

extern "C" {

[[nodiscard]] std::int32_t tdesktop_editor_audio_timeline_bar_count(
	std::int64_t duration);
[[nodiscard]] std::uint16_t tdesktop_editor_audio_timeline_peak(
	const std::uint16_t *bars,
	std::size_t count);
[[nodiscard]] std::int32_t tdesktop_editor_audio_timeline_slots(
	std::int32_t width,
	std::int32_t skip);
void tdesktop_editor_audio_timeline_bars(
	const std::uint16_t *bars,
	std::size_t count,
	WaveformView view,
	std::int32_t firstSlot,
	Bar *output,
	std::size_t outputCount);
[[nodiscard]] std::int32_t tdesktop_editor_audio_timeline_available(
	std::int32_t left,
	std::int32_t right,
	std::int32_t stripLeft,
	std::int32_t stripRight,
	std::int32_t skip);
[[nodiscard]] Label tdesktop_editor_audio_timeline_label(
	std::int32_t left,
	std::int32_t right,
	std::int32_t stripLeft,
	std::int32_t stripRight,
	std::int32_t available,
	std::int32_t icon,
	std::int32_t iconSkip,
	std::int32_t author,
	std::int32_t dotSkip,
	std::int32_t title);
[[nodiscard]] double tdesktop_editor_audio_timeline_baseline(
	std::int32_t center,
	std::int32_t height,
	std::int32_t ascent);
[[nodiscard]] TrackAction tdesktop_editor_audio_timeline_track_action(
	bool hasTrack,
	bool sameTrack);
[[nodiscard]] PlayAction tdesktop_editor_audio_timeline_play_action(
	bool playing,
	bool hasPlayer);
[[nodiscard]] std::int32_t tdesktop_editor_audio_timeline_child_width(
	std::int32_t width);
[[nodiscard]] std::int32_t tdesktop_editor_audio_timeline_child_y(
	std::int32_t height,
	std::int32_t childHeight);

} // extern "C"
} // namespace Editor::AudioTimelineRust
