/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/history_view_keyboard_text_selection.h"

#include "history/view/history_view_element.h"
#include "history/history_item.h"
#include "ui/text/text.h"

namespace HistoryView {

bool KeyboardTextSelection::IsExtendKey(int key) {
	return (key == Qt::Key_Left)
		|| (key == Qt::Key_Right)
		|| (key == Qt::Key_Home)
		|| (key == Qt::Key_End);
}

std::optional<MessageSelection> KeyboardTextSelection::extend(
		not_null<Element*> view,
		const MessageSelection &current,
		int key,
		Qt::KeyboardModifiers modifiers) {
	if (!IsExtendKey(key)) {
		return std::nullopt;
	}
	const auto maxOffset = view->adjustSelection(
		TextSelection(0, 0xFFFF),
		TextSelectType::Letters).to;
	if (maxOffset == 0xFFFF) {
		return std::nullopt;
	}
	const auto item = view->data().get();
#ifdef Q_OS_MACOS
	const auto byWord = (modifiers & Qt::AltModifier) != 0;
#else // Q_OS_MACOS
	const auto byWord = (modifiers & Qt::ControlModifier) != 0;
#endif // Q_OS_MACOS
	using namespace KeyboardSelectionBridge;
	const auto flat = current.flatSelection();
	const auto move = (key == Qt::Key_Home)
		? Move::Home
		: (key == Qt::Key_End)
		? Move::End
		: (key == Qt::Key_Right)
		? (byWord ? Move::WordRight : Move::Right)
		: (byWord ? Move::WordLeft : Move::Left);
	const auto input = Input{
		.item = item,
		.maxOffset = maxOffset,
		.from = flat.from,
		.to = flat.to,
		.rawAnchor = current.anchor.isFlat()
			? current.anchor.flat.offset()
			: flat.from,
		.rawFocus = current.focus.isFlat()
			? current.focus.flat.offset()
			: flat.to,
		.move = move,
	};
	const auto readSymbol = [](const void *context, std::uint16_t symbol)
			-> std::uint16_t {
		const auto one = static_cast<const Element*>(context)->selectedText(
			TextSelection(symbol, uint16(symbol + 1))).rich.text;

		// A part that gives no text of its own is an object in the flow.
		return one.isEmpty()
			? std::uint16_t(QChar::ObjectReplacementCharacter)
			: one[0].unicode();
	};
	if (!desktop_keyboard_selection_extend(
			&_state,
			&input,
			view.get(),
			readSymbol)) {
		return std::nullopt;
	}
	return MessageSelection::Flat(
		{ _state.anchor, false },
		{ _state.focus, false });
}

} // namespace HistoryView
