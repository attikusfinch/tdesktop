/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::ChatThemePickerBridge {

enum class Apply : std::uint8_t { Close, Set, Confirm };
enum class Source : std::uint8_t { Reset, Initial, Gift, Standard };

enum class InitialChoice : std::uint8_t { Keep, Reset, PeerToken };
enum class Mode : std::uint8_t { Light, Dark };

extern "C" {
Apply td_chat_theme_apply(bool found, bool changed, bool taken);
bool td_chat_theme_select(bool found, bool pressed, bool current);
bool td_chat_theme_matches(bool hasKey, bool reset, bool sameToken);

using VisitSource = void(void *, Source);
void td_chat_theme_build(void *context, VisitSource *visit);
Mode td_chat_theme_mode(bool dark);
bool td_chat_theme_include(
	bool initialSource,
	bool sameAsInitial,
	bool empty,
	bool hasSettings);
int td_chat_theme_next_x(int left, int width, int gap);
int td_chat_theme_full_width(int nextX, int gap, int right);
int td_chat_theme_initial_left(int content, int center);
int td_chat_theme_inner_left(int content, int inner, int requested);
bool td_chat_theme_load_more(int content, int left, int giftsEnd);
int td_chat_theme_gift_boundary(int current, int nextX, bool initial);
int td_chat_theme_wheel_delta(int ax, int ay, int px, int py);
int td_chat_theme_entry_top(bool reset, int top, int gap);
InitialChoice td_chat_theme_initial_choice(
	bool beforeSubscription,
	bool peerEmpty,
	bool choiceEmpty);
} // extern "C"

} // namespace Ui::ChatThemePickerBridge
