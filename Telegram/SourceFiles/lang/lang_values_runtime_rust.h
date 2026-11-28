/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

extern "C" {

struct TdLangValueEdit {
	std::size_t begin;
	std::size_t end;
	std::uint16_t tag;
};

struct TdLangValueError {
	std::size_t nameOffset;
	std::size_t nameSize;
};

enum TdLangValueStatus : std::int32_t {
	TdLangValueOk = 0,
	TdLangValueExpectedName = -1,
	TdLangValueExpectedClose = -2,
	TdLangValueUnknownTag = -3,
	TdLangValueUnexpectedTag = -4,
	TdLangValueRepeatedTag = -5,
};

// Resolve returns a tag index or the unknown/unexpected status. The parser
// emits the complete edit list once on success. Spans are borrowed per call.
using TdLangValueResolve = std::int32_t (*)(void *, const char *, std::size_t);
using TdLangValueEmit = void (*)(void *, const TdLangValueEdit *, std::size_t);

TdLangValueStatus td_lang_value_parse(
	const char *data,
	std::size_t size,
	void *context,
	TdLangValueResolve resolve,
	TdLangValueEmit emit,
	TdLangValueError *error);

int td_lang_value_find_tag(
	const std::uint16_t *data,
	std::size_t size,
	std::uint16_t tag,
	std::uint16_t command,
	std::uint16_t langTagCommand);

} // extern "C"
