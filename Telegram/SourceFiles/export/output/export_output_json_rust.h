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

struct JsonTextPart {
	JsonBytes text;
	JsonBytes additional;
	std::uint8_t kind;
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
