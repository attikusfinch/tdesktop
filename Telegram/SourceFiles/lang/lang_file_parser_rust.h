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

struct TdLangFileParserError {
	std::size_t position;
	std::size_t keyOffset;
	std::size_t keySize;
};

enum TdLangFileParserStatus : std::uint8_t {
	TdLangFileParserOk = 0,
	TdLangFileParserEmpty = 1,
	TdLangFileParserBeforeKey = 2,
	TdLangFileParserAfterKey = 3,
	TdLangFileParserEndOfFile = 4,
	TdLangFileParserEquals = 5,
	TdLangFileParserBeforeValue = 6,
	TdLangFileParserEndOfString = 7,
	TdLangFileParserSemicolon = 8,
};

// Borrowed spans are valid for the duration of their call.
// A negative selection skips decoding while still validating the entry.
using TdLangFileParserSelect = std::int32_t (*)(
	void *, const char *, std::size_t);
using TdLangFileParserEmit = void (*)(
	void *, const char *, std::size_t, std::int32_t, const char *, std::size_t);

TdLangFileParserStatus td_lang_file_parser_parse(
	const char *data,
	std::size_t size,
	void *context,
	TdLangFileParserSelect select,
	TdLangFileParserEmit emit,
	TdLangFileParserError *error);

} // extern "C"
