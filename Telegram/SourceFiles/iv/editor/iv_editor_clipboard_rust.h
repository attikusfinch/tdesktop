/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

// Outputs are borrowed for the synchronous callback only. The integer
// streams use fixed-width lengths, discriminants and UTF-16 code units.
extern "C" {

using IvClipboardRecords = void (*)(
	void *, const std::uint32_t *, std::size_t);
using IvClipboardBytes = void (*)(
	void *, const std::uint8_t *, std::size_t);

void tdesktop_iv_clipboard_tsv(
	const std::uint16_t *source,
	std::size_t length,
	std::int32_t maxRows,
	std::int32_t maxColumns,
	std::int32_t maxCells,
	std::int32_t maxLength,
	void *context,
	IvClipboardRecords output);

void tdesktop_iv_clipboard_markdown(
	const std::uint16_t *source,
	const std::uint8_t *properties,
	std::size_t length,
	std::int32_t lengthLimit,
	std::int32_t budget,
	std::uint8_t structureOnly,
	void *context,
	IvClipboardRecords output);

void tdesktop_iv_clipboard_marker(
	std::uint64_t session,
	std::uint64_t serial,
	void *context,
	IvClipboardBytes output);

} // extern "C"
