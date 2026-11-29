/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Clip::ReaderRust {

enum class RingAction : std::int32_t {
	ShowSlot,
	WriteSlot,
	NextWriteSlot,
	IdleNextWriteSlot,
	AdvanceShow,
	AdvanceWrite,
};

enum class GifPauseAction : std::int32_t { KeepPlaying, Pause, CheckPrevious };

struct VideoPauseUpdate {
	std::int64_t pausedAt;
	std::int64_t delay;
};

extern "C" {
std::int32_t tg_clip_reader_ring(std::int32_t step, RingAction action);
bool tg_clip_reader_reprepare(
	std::int32_t preparedWidth,
	std::int32_t preparedHeight,
	std::int32_t requestedWidth,
	std::int32_t requestedHeight,
	bool sameColor);
bool tg_clip_reader_repaint(
	bool autoPausedGif,
	std::int64_t videoPausedAt,
	std::int64_t now,
	std::int64_t nextFrameWhen);
GifPauseAction tg_clip_reader_gif_pause(
	std::int64_t shownAt,
	std::int32_t displayed,
	std::int64_t now);
VideoPauseUpdate tg_clip_reader_video_pause(
	bool requested,
	std::int64_t now,
	std::int64_t pausedAt);
std::int64_t tg_clip_reader_wake_at(
	std::int64_t videoPausedAt,
	bool started,
	std::int64_t nextFrameWhen,
	std::int64_t now);
}

} // namespace Media::Clip::ReaderRust
