/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Iv::Editor::ListAbi {

enum : uint8_t {
	HasRaw = 1,
	HasValue = 2,
	HasType = 4,
	HasTask = 8,
	IsList = 1,
	IsOrdered = 2,
	IsReversed = 4,
	HasStart = 8,
	HasListType = 16,
	Decimal = 0,
	LowerAlpha = 1,
	UpperAlpha = 2,
	LowerRoman = 3,
	UpperRoman = 4,
	OrderedStyle = 0,
	BulletStyle = 1,
	TaskStyle = 2,
	ClearRaw = 0,
	ClearTypes = 1,
	ClearTasks = 2,
	ResetMetadata = 3,
	NormalizeInserted = 4,
	RowsChanged = 1,
	ListChanged = 2,
};

struct Row {
	int32_t value;
	uint8_t fields;
};

struct MarkerText {
	uint8_t bytes[11];
	uint8_t size;
};

struct List {
	const Row *rows;
	size_t size;
	int32_t start;
	uint8_t fields;
	MarkerText marker;
};

extern "C" {

uint8_t tdesktop_iv_lists_marker(MarkerText text);
uint8_t tdesktop_iv_lists_stored_marker(uint8_t marker, bool explicitDecimal);
uint8_t tdesktop_iv_lists_style(List list);
bool tdesktop_iv_lists_is_task(List list, bool explicitTask);
bool tdesktop_iv_lists_value(List list, int32_t index, int32_t *result);
bool tdesktop_iv_lists_supports_roman(List list, int32_t from, int32_t till);
bool tdesktop_iv_lists_join(
	List first,
	List second,
	bool seamless,
	bool secondStartExplicit);
bool tdesktop_iv_lists_clipboard_match(
	List list,
	List clipboard,
	bool explicitTask,
	bool sameMetadata);
uint8_t tdesktop_iv_lists_adopt_task(List list, uint8_t state);
uint8_t tdesktop_iv_lists_split_task(uint8_t state);
uint8_t tdesktop_iv_lists_normalize(
	Row *rows,
	size_t size,
	uint8_t listFields,
	uint8_t operation,
	int32_t from,
	int32_t till);

} // extern "C"

} // namespace Iv::Editor::ListAbi
