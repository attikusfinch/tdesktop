/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Export::Output::details {

struct JsonBytes {
	const char *data;
	std::size_t size;
};

struct JsonField {
	JsonBytes key;
	JsonBytes value;
};

struct JsonRichField {
	JsonBytes key;
	JsonBytes value;
	std::uint8_t isString;
};

struct JsonTextPart {
	JsonBytes text;
	JsonBytes additional;
	std::uint8_t kind;
};

enum class JsonRichKind : std::uint8_t {
	Empty = 0,
	Plain = 1,
	Concat = 2,
	Bold = 3,
	Italic = 4,
	Underline = 5,
	Strike = 6,
	Fixed = 7,
	Url = 8,
	Email = 9,
	Phone = 10,
	Subscript = 11,
	Superscript = 12,
	Marked = 13,
	Anchor = 14,
	Math = 15,
	CustomEmoji = 16,
	Spoiler = 17,
	Mention = 18,
	Hashtag = 19,
	BotCommand = 20,
	Cashtag = 21,
	AutoUrl = 22,
	AutoEmail = 23,
	AutoPhone = 24,
	BankCard = 25,
	TonAddress = 26,
	MentionName = 27,
	FormattedDate = 28,
	InlineImage = 29,
	Diff = 30,
	Button = 31,
};

struct JsonRichNode {
	JsonBytes text;
	JsonBytes additional;
	std::uint64_t id;
	std::uint64_t subtreeSize;
	std::uint64_t firstExtra;
	std::uint64_t extraCount;
	std::int32_t width;
	std::int32_t height;
	JsonRichKind kind;
	std::uint8_t dateFlags;
};

extern "C" {

// Each call borrows its input and invokes the sink once with temporary bytes.
using JsonWrite = void (*)(void *, const char *, std::size_t) noexcept;

void desktop_export_json_string(
	JsonBytes value,
	JsonWrite write,
	void *context);
void desktop_export_json_object(
	const JsonField *fields,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_array(
	const JsonBytes *items,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_text(
	const JsonTextPart *parts,
	std::size_t count,
	std::size_t depth,
	std::uint8_t serializeToObjects,
	JsonWrite write,
	void *context);
void desktop_export_json_rich_object(
	const JsonRichField *fields,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_rich_text(
	const JsonRichNode *nodes,
	std::uint64_t count,
	const JsonRichField *extras,
	std::uint64_t extraCount,
	std::uint64_t depth,
	std::uint8_t omitType,
	JsonWrite write,
	void *context);
void desktop_export_json_item_start(
	const JsonBytes *key,
	std::size_t depth,
	std::uint8_t hadItem,
	JsonWrite write,
	void *context);
void desktop_export_json_close(
	std::size_t depth,
	std::uint8_t delimiter,
	JsonWrite write,
	void *context);

} // extern "C"
} // namespace Export::Output::details
