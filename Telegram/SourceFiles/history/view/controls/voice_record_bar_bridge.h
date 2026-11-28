/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace HistoryView::VoiceRecordBarBridge {

enum class Hold : std::uint8_t { Ignore, Press, Release };
enum class Lock : std::uint8_t { Ignore, Animate, SetProgress };
enum class LockClick : std::uint8_t { Ignore, Resume, Pause };
enum class Stop : std::uint8_t { Ignore, Listen, Send, Cancel };

extern "C" {
Hold tdesktop_voice_bar_hold(
	bool recordButton, bool recording, bool animating, bool locked,
	bool press);
Lock tdesktop_voice_bar_lock(
	bool hidden, bool animating, double current, double requested);
LockClick tdesktop_voice_bar_lock_click(bool listening, bool stopState);
bool tdesktop_voice_bar_recording(bool recording, bool paused);
Stop tdesktop_voice_bar_stop(bool hidden, bool send, bool pauseInstead);
bool tdesktop_voice_bar_confirm_send(bool discardOpen, bool ready);
bool tdesktop_voice_bar_confirm_discard(bool active, bool animating);
}

} // namespace HistoryView::VoiceRecordBarBridge
