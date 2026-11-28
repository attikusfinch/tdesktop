/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace HistoryView::KeyboardSelectionBridge {

enum class Move : std::uint8_t {
	Left,
	Right,
	Home,
	End,
	WordLeft,
	WordRight,
};

struct State {
	const void *item = nullptr;
	std::uint16_t producedFrom = 0;
	std::uint16_t producedTo = 0;
	std::uint16_t anchor = 0;
	std::uint16_t focus = 0;
};

struct Input {
	const void *item;
	std::uint16_t maxOffset;
	std::uint16_t from;
	std::uint16_t to;
	std::uint16_t rawAnchor;
	std::uint16_t rawFocus;
	Move move;
};

extern "C" {
using ReadSymbol = std::uint16_t (*)(const void *, std::uint16_t);

bool desktop_keyboard_selection_extend(
	State *state,
	const Input *input,
	const void *context,
	ReadSymbol readSymbol);
} // extern "C"

} // namespace HistoryView::KeyboardSelectionBridge
