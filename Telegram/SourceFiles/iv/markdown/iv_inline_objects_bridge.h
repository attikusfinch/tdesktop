/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Iv::Markdown::InlineObjectsBridge {

struct OffsetMap;

struct Range {
	std::int32_t offset;
	std::int32_t length;
	bool drop;
};

struct Replacement {
	std::int32_t position;
	std::int32_t skipped;
	std::int32_t added;
};

struct Field {
	const char16_t *data;
	std::size_t size;
};

extern "C" {
OffsetMap *td_iv_inline_offsets_create(std::int64_t size);
void td_iv_inline_offsets_destroy(OffsetMap *map);
void td_iv_inline_offsets_replace(
	OffsetMap *map,
	std::int64_t size,
	std::int64_t position,
	std::int64_t length,
	std::int64_t added);
std::size_t td_iv_inline_offsets_count(const OffsetMap *map);
void td_iv_inline_offsets_write(const OffsetMap *map, std::int32_t *output);
bool td_iv_inline_offsets_trim(
	std::int32_t *offsets,
	std::size_t count,
	std::int64_t size,
	std::int64_t leading,
	std::int64_t length);
void td_iv_inline_rewrite_ranges(
	Range *ranges,
	std::size_t count,
	std::size_t selected,
	std::int32_t added,
	bool date);
std::size_t td_iv_inline_record_date(
	const Replacement *records,
	std::size_t count,
	std::int64_t size,
	std::int64_t position,
	std::int64_t length,
	std::int64_t added,
	Replacement *output);
// Fields and callback storage are borrowed only for this synchronous call.
void td_iv_inline_serialize_fields(
	const Field *fields,
	std::size_t count,
	char16_t separator,
	bool richLabel,
	void *context,
	void (*write)(void *, const char16_t *, std::size_t) noexcept);
} // extern "C"

} // namespace Iv::Markdown::InlineObjectsBridge
