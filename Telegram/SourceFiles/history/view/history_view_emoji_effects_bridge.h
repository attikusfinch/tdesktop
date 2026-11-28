/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace HistoryView::EmojiEffectsBridge {

struct Point {
	int x;
	int y;
};

enum class FrameDelay : std::uint8_t {
	TooEarly,
	Ready,
	PastHalf,
};

enum class PremiumAction : std::uint8_t {
	Start,
	Skip,
	Erase,
	Rebind,
};

enum class PendingAction : std::uint8_t {
	Remove,
	Play,
	WaitForList,
	WaitForDownload,
};

extern "C" {
bool tdesktop_history_emoji_scan_delayed(bool hasDelayed, std::size_t plays);
FrameDelay tdesktop_history_emoji_frame_delay(int frame, int count, int rate);
bool tdesktop_history_emoji_start_delayed(std::size_t plays, bool halfPlayed);
bool tdesktop_history_emoji_delayed_live(std::int64_t at, std::int64_t now);
bool tdesktop_history_emoji_visible(
	int top, int bottom, int visibleTop, int visibleBottom);
bool tdesktop_history_emoji_loop_finished(bool started, int frame);
PremiumAction tdesktop_history_emoji_premium_action(
	bool already, bool replacing, bool found);
PendingAction tdesktop_history_emoji_pending_action(
	bool resolved, bool hasEffect, bool hasDocument);
Point tdesktop_history_emoji_rect_origin(
	int viewTop,
	Point anchor,
	int anchorWidth,
	int anchorHeight,
	int width,
	int height,
	bool right,
	bool premium,
	bool message,
	int stickerWidth,
	int stickerHeight);
} // extern "C"

} // namespace HistoryView::EmojiEffectsBridge
