/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/editor/iv_editor_page_list.h"

#include "iv/editor/iv_editor_page_list_ffi.h"

namespace Iv::Editor {
namespace {

using Block = RichPage::Block;
using BlockKind = RichPage::BlockKind;
using ListItem = RichPage::ListItem;
using ListKind = RichPage::ListKind;
using TaskState = RichPage::TaskState;
using PreparedOrderedListType = Markdown::PreparedOrderedListType;

using namespace ListAbi;

static_assert(uint8_t(TaskState::None) == 0);
static_assert(uint8_t(TaskState::Unchecked) == 1);
static_assert(uint8_t(TaskState::Checked) == 2);
static_assert(uint8_t(ListStyle::Ordered) == OrderedStyle);
static_assert(uint8_t(ListStyle::Bullet) == BulletStyle);
static_assert(uint8_t(ListStyle::Task) == TaskStyle);

[[nodiscard]] MarkerText Marker(const std::optional<QString> &type) {
	// Preserve the case of the short HTML markers. Long aliases use Qt's
	// case folding before the Rust lookup.
	auto text = MarkerText();
	if (!type || type->size() > int(sizeof(text.bytes))) {
		return text;
	}
	text.size = uint8_t(type->size());
	for (auto i = 0; i < text.size; ++i) {
		const auto ch = type->at(i);
		text.bytes[i] = uint8_t(
			(text.size == 1 ? ch : ch.toCaseFolded()).toLatin1());
	}
	return text;
}

[[nodiscard]] std::vector<Row> Rows(const std::vector<ListItem> &items) {
	auto rows = std::vector<Row>();
	rows.reserve(items.size());
	for (const auto &item : items) {
		rows.push_back({
			.value = item.number.value.value_or(0),
			.fields = uint8_t(
				(item.number.num ? HasRaw : 0)
				| (item.number.value ? HasValue : 0)
				| (item.number.type ? HasType : 0)
				| (item.taskState != TaskState::None ? HasTask : 0)),
		});
	}
	return rows;
}

[[nodiscard]] List View(
		const std::vector<Row> &rows,
		bool isList = true,
		bool ordered = false) {
	return {
		.rows = rows.data(),
		.size = rows.size(),
		.fields = uint8_t((isList ? IsList : 0) | (ordered ? IsOrdered : 0)),
	};
}

[[nodiscard]] List View(
		const std::vector<Row> &rows,
		const Block &block) {
	auto result = View(
		rows,
		block.kind == BlockKind::List,
		block.listKind == ListKind::Ordered);
	result.start = block.orderedList.start.value_or(0);
	result.fields |= (block.orderedList.reversed ? IsReversed : 0)
		| (block.orderedList.start ? HasStart : 0)
		| (block.orderedList.type ? HasListType : 0);
	return result;
}

bool Normalize(
		Block *block,
		uint8_t operation,
		int from = 0,
		int till = 0) {
	if (!block) {
		return false;
	}
	auto rows = Rows(block->listItems);
	const auto changed = tdesktop_iv_lists_normalize(
		rows.data(),
		rows.size(),
		View(rows, *block).fields,
		operation,
		from,
		till);
	if (changed & ListChanged) {
		block->orderedList = {};
	}
	if (changed & RowsChanged) {
		for (auto i = size_t(0); i != rows.size(); ++i) {
			auto &item = block->listItems[i];
			const auto fields = rows[i].fields;
			if (!(fields & HasRaw)) {
				item.number.num.reset();
			}
			if (!(fields & HasValue)) {
				item.number.value.reset();
			}
			if (!(fields & HasType)) {
				item.number.type.reset();
			}
			if (!(fields & HasTask)) {
				item.taskState = TaskState::None;
			}
		}
	}
	return changed != 0;
}

} // namespace

bool IsTaskList(const std::vector<ListItem> &items) {
	const auto rows = Rows(items);
	return tdesktop_iv_lists_is_task(View(rows), false);
}

bool IsTaskList(const ClipboardListItemsData &data) {
	const auto rows = Rows(data.items);
	return tdesktop_iv_lists_is_task(View(rows), data.taskList);
}

PreparedOrderedListType ResolvePreparedOrderedListType(
		const std::optional<QString> &type) {
	switch (tdesktop_iv_lists_marker(Marker(type))) {
	case LowerAlpha: return PreparedOrderedListType::LowerAlpha;
	case UpperAlpha: return PreparedOrderedListType::UpperAlpha;
	case LowerRoman: return PreparedOrderedListType::LowerRoman;
	case UpperRoman: return PreparedOrderedListType::UpperRoman;
	default: return PreparedOrderedListType::Decimal;
	}
}

std::optional<QString> StoredOrderedListType(
		PreparedOrderedListType type,
		bool explicitDecimal) {
	auto marker = uint8_t(Decimal);
	switch (type) {
	case PreparedOrderedListType::LowerAlpha: marker = LowerAlpha; break;
	case PreparedOrderedListType::UpperAlpha: marker = UpperAlpha; break;
	case PreparedOrderedListType::LowerRoman: marker = LowerRoman; break;
	case PreparedOrderedListType::UpperRoman: marker = UpperRoman; break;
	case PreparedOrderedListType::Decimal: break;
	}
	const auto stored = tdesktop_iv_lists_stored_marker(marker, explicitDecimal);
	return stored ? std::make_optional(QString(QLatin1Char(char(stored))))
		: std::nullopt;
}

std::optional<int> EffectiveOrderedItemValue(
		const Block &block,
		int itemIndex) {
	const auto rows = Rows(block.listItems);
	auto value = int32_t(0);
	return tdesktop_iv_lists_value(View(rows, block), itemIndex, &value)
		? std::make_optional(int(value))
		: std::nullopt;
}

bool OrderedItemsSupportRoman(const Block &block, int from, int till) {
	const auto rows = Rows(block.listItems);
	return tdesktop_iv_lists_supports_roman(View(rows, block), from, till);
}

void DropOrderedItemNumber(ListItem *item) {
	if (item) {
		item->number = {};
	}
}

void DropOrderedItemNumbers(std::vector<ListItem> &items) {
	for (auto &item : items) {
		DropOrderedItemNumber(&item);
	}
}

void AdoptListItemMarkers(const Block &list, ListItem *item) {
	if (!item || list.kind != BlockKind::List) {
		return;
	}
	DropOrderedItemNumber(item);
	const auto rows = Rows(list.listItems);
	item->taskState = TaskState(tdesktop_iv_lists_adopt_task(
		View(rows, list),
		uint8_t(item->taskState)));
}

bool ListsJoinable(const Block &first, const Block &second) {
	const auto left = Rows(first.listItems);
	const auto right = Rows(second.listItems);
	return tdesktop_iv_lists_join(
		View(left, first),
		View(right, second),
		false,
		false);
}

bool ListsJoinSeamlessly(
		const Block &first,
		const Block &second,
		bool secondStartExplicit) {
	const auto left = Rows(first.listItems);
	const auto right = Rows(second.listItems);
	auto firstView = View(left, first);
	auto secondView = View(right, second);
	if (first.listKind == ListKind::Ordered
		&& second.listKind == ListKind::Ordered) {
		firstView.marker = Marker(first.orderedList.type);
		secondView.marker = Marker(second.orderedList.type);
	}
	return tdesktop_iv_lists_join(
		firstView,
		secondView,
		true,
		secondStartExplicit);
}

TaskState SplitTaskState(TaskState state) {
	return TaskState(tdesktop_iv_lists_split_task(uint8_t(state)));
}

bool ClearOrderedListRawMarkers(Block *block, int from, int till) {
	return Normalize(block, ClearRaw, from, till);
}

bool ClearOrderedListRawMarkers(Block *block) {
	return block
		? ClearOrderedListRawMarkers(block, 0, int(block->listItems.size()))
		: false;
}

bool ClearOrderedListItemTypes(Block *block) {
	return Normalize(block, ClearTypes);
}

bool ClearOrderedTaskStates(Block *block) {
	return Normalize(block, ClearTasks);
}

bool ResetNonOrderedListMetadata(Block *block) {
	return Normalize(block, ResetMetadata);
}

void NormalizeInsertedOrderedListMetadata(Block *block) {
	if (!block) {
		return;
	}
	NormalizeInsertedOrderedListMetadata(&block->blocks);
	for (auto &item : block->listItems) {
		NormalizeInsertedOrderedListMetadata(&item.blocks);
	}
	Normalize(block, NormalizeInserted);
}

void NormalizeInsertedOrderedListMetadata(std::vector<Block> *blocks) {
	if (!blocks) {
		return;
	}
	for (auto &block : *blocks) {
		NormalizeInsertedOrderedListMetadata(&block);
	}
}

ListStyle CurrentListStyle(const Block &block) {
	const auto rows = Rows(block.listItems);
	return ListStyle(tdesktop_iv_lists_style(View(rows, block)));
}

PreparedOrderedListType EffectiveOrderedListType(
		const Block &block,
		const ListItem &item) {
	return ResolvePreparedOrderedListType(
		item.number.type ? item.number.type : block.orderedList.type);
}

bool ListBlockMatchesClipboardData(
		const Block &block,
		const ClipboardListItemsData &data) {
	const auto left = Rows(block.listItems);
	const auto right = Rows(data.items);
	return tdesktop_iv_lists_clipboard_match(
		View(left, block),
		View(right, true, data.listKind == ListKind::Ordered),
		data.taskList,
		block.orderedList == data.orderedList);
}

} // namespace Iv::Editor
