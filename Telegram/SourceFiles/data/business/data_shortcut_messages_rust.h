/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct ShortcutRow {
	const std::uint16_t *name;
	std::size_t length;
	std::int32_t id;
};

struct ShortcutMessageRow {
	std::uintptr_t token;
	std::uint8_t sending;
	std::uint8_t failed;
};

struct ShortcutPosition {
	std::uint64_t peer;
	std::int64_t id;
	std::int64_t date;
	std::size_t ordinal;
};

struct ShortcutHashRow {
	std::int64_t remoteId;
	std::int64_t editDate;
};

// Buffers are borrowed for each call. Output arrays have one entry per input
// row. Reconciliation inputs are in ascending ID order with unique IDs on
// each side. A zero target retains the existing server row or the old row.
extern "C" {

void tdesktop_shortcuts_reconcile(
	const ShortcutRow *oldRows,
	std::size_t oldSize,
	const ShortcutRow *server,
	std::size_t serverSize,
	std::int32_t *targets);

void tdesktop_shortcut_messages_keep(
	const ShortcutMessageRow *rows,
	std::size_t size,
	const std::uintptr_t *received,
	std::size_t receivedSize,
	std::uint8_t keepFailed,
	std::uint8_t *keep);

// Returns zero for equal positions, which require native tie ordering.
std::uint8_t tdesktop_shortcut_messages_order(
	ShortcutPosition *rows,
	std::size_t size);

std::uint64_t tdesktop_shortcut_messages_hash(
	const ShortcutHashRow *rows,
	std::size_t size);

std::uint8_t tdesktop_shortcut_messages_can_request(
	std::uint8_t active,
	std::int64_t received,
	std::int64_t now,
	std::int64_t interval);

} // extern "C"
