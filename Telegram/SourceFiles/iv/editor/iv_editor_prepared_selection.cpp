/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/editor/iv_editor_prepared_selection.h"

#include "iv/editor/iv_editor_selection_ffi.h"

#include <utility>

namespace Iv::Editor {
namespace {

using PreparedBlockContainerPath = Markdown::PreparedEditBlockContainerPath;
using PreparedBlockPath = Markdown::PreparedEditBlockPath;
using PreparedBlockRange = Markdown::PreparedEditBlockRange;
using PreparedListItemRange = Markdown::PreparedEditListItemRange;
using PreparedSelection = Markdown::PreparedEditSelection;
using PreparedSelectionKind = Markdown::PreparedEditSelectionKind;
using PreparedEditBlockContainerPath
	= Markdown::PreparedEditBlockContainerPath;
using PreparedEditBlockPath = Markdown::PreparedEditBlockPath;
using PreparedEditBlockSource = Markdown::PreparedEditBlockSource;
using PreparedEditHit = Markdown::PreparedEditHit;
using PreparedEditHitKind = Markdown::PreparedEditHitKind;
using PreparedEditLeafKind = Markdown::PreparedEditLeafKind;
using PreparedEditLeafSource = Markdown::PreparedEditLeafSource;
using PreparedEditListItemSource = Markdown::PreparedEditListItemSource;
using PreparedEditSelection = Markdown::PreparedEditSelection;
using PreparedEditSelectionKind = Markdown::PreparedEditSelectionKind;
using PreparedEditTableCellRange = Markdown::PreparedEditTableCellRange;
using PreparedEditTableCellSource = Markdown::PreparedEditTableCellSource;
using PreparedEditTableRowSource = Markdown::PreparedEditTableRowSource;

// Numeric values are part of the private Rust ABI.
static_assert(static_cast<int>(Markdown::PreparedEditBlockContainerKind::ListItemChildren) == 2);
static_assert(static_cast<int>(StructuralOwnerKind::Block) == 1);
static_assert(static_cast<int>(StructuralOwnerKind::ListItem) == 2);
static_assert(static_cast<int>(StructuralOwnerKind::TableRow) == 3);
static_assert(static_cast<int>(StructuralOwnerKind::TableCell) == 4);

// Own the POD representation for the lifetime of a synchronous Rust call.
class RustPath {
public:
	RustPath() = default;

	explicit RustPath(const PreparedEditBlockContainerPath &container) {
		_steps.reserve(container.steps.size());
		for (const auto &step : container.steps) {
			_steps.push_back({
				static_cast<int32_t>(step.kind),
				step.blockIndex,
				step.listItemIndex,
			});
		}
	}

	[[nodiscard]] IvSelectionPath view(int index = -1) const {
		return { _steps.data(), _steps.size(), index };
	}

private:
	std::vector<IvSelectionStep> _steps;
};

[[nodiscard]] IvSelectionRect ToRustRect(
		const PreparedEditTableCellRange &range) {
	return {
		{ range.rowFrom, range.rowTill },
		{ range.columnFrom, range.columnTill },
	};
}

[[nodiscard]] PreparedEditTableCellRange FromRustRect(
		const PreparedEditBlockPath &block,
		IvSelectionRect rect) {
	if (rect.rows.from < 0) {
		return {};
	}
	return {
		.block = block,
		.rowFrom = rect.rows.from,
		.rowTill = rect.rows.till,
		.columnFrom = rect.columns.from,
		.columnTill = rect.columns.till,
	};
}

[[nodiscard]] PreparedEditBlockSource PreparedEditBlockSourceFromPath(
		PreparedEditBlockPath path) {
	return { .path = std::move(path) };
}

[[nodiscard]] StructuralOwner StructuralOwnerFromBlock(
		const PreparedEditBlockSource &source) {
	if (!iv_selection_owner(
			static_cast<int>(StructuralOwnerKind::Block), source.path.index, -1, -1, -1, -1, 0, 0)) {
		return {};
	}
	return {
		.kind = StructuralOwnerKind::Block,
		.block = source,
	};
}

[[nodiscard]] StructuralOwner StructuralOwnerFromListItem(
		const PreparedEditListItemSource &source) {
	if (!iv_selection_owner(
			static_cast<int>(StructuralOwnerKind::ListItem), source.block.index, source.listItemIndex,
			-1, -1, -1, 0, 0)) {
		return {};
	}
	return {
		.kind = StructuralOwnerKind::ListItem,
		.block = PreparedEditBlockSourceFromPath(source.block),
		.listItem = source,
	};
}

[[nodiscard]] StructuralOwner StructuralOwnerFromTableRow(
		const PreparedEditTableRowSource &source) {
	if (!iv_selection_owner(
			static_cast<int>(StructuralOwnerKind::TableRow), source.block.index, -1, source.tableRowIndex,
			-1, -1, 0, 0)) {
		return {};
	}
	return {
		.kind = StructuralOwnerKind::TableRow,
		.block = PreparedEditBlockSourceFromPath(source.block),
		.tableRow = source,
	};
}

[[nodiscard]] PreparedEditTableRowSource PreparedEditTableRowFromCell(
		const PreparedEditTableCellSource &source) {
	return {
		.block = source.block,
		.tableRowIndex = source.tableRowIndex,
	};
}

[[nodiscard]] StructuralOwner StructuralOwnerFromTableCell(
		const PreparedEditTableCellSource &source) {
	if (!iv_selection_owner(
			static_cast<int>(StructuralOwnerKind::TableCell), source.block.index, -1, source.tableRowIndex,
			source.tableCellIndex, source.column, source.rowspan, source.colspan)) {
		return {};
	}
	return {
		.kind = StructuralOwnerKind::TableCell,
		.block = PreparedEditBlockSourceFromPath(source.block),
		.tableRow = PreparedEditTableRowFromCell(source),
		.tableCell = source,
	};
}

[[nodiscard]] StructuralOwner StructuralOwnerFromLeaf(
		const PreparedEditLeafSource &source) {
	switch (source.kind) {
	case PreparedEditLeafKind::ListItemText:
		return StructuralOwnerFromListItem({
			.block = source.block,
			.listItemIndex = source.listItemIndex,
		});
	case PreparedEditLeafKind::TableCellText:
		return {};
	case PreparedEditLeafKind::BlockText:
	case PreparedEditLeafKind::BlockCaption:
	case PreparedEditLeafKind::MathFormula:
		return StructuralOwnerFromBlock(
			PreparedEditBlockSourceFromPath(source.block));
	}
	return {};
}

[[nodiscard]] PreparedEditBlockContainerPath PreparedEditBlockContainerPrefix(
		const PreparedEditBlockContainerPath &path,
		size_t count) {
	auto result = PreparedEditBlockContainerPath();
	result.steps.insert(
		result.steps.end(),
		path.steps.begin(),
		path.steps.begin() + count);
	return result;
}

} // namespace

[[nodiscard]] bool IndexInRange(int index, int from, int till) {
	return (index >= from) && (index < till);
}

[[nodiscard]] bool PreparedPathInBlockRange(
		const PreparedBlockPath &path,
		const PreparedBlockRange &range) {
	return iv_selection_in_range(
		RustPath(path.container).view(path.index),
		RustPath(range.container).view(),
		{ range.from, range.till },
		false,
		false);
}

[[nodiscard]] bool PreparedPathInListItemRange(
		const PreparedBlockPath &path,
		const PreparedListItemRange &range) {
	return iv_selection_in_range(
		RustPath(path.container).view(path.index),
		RustPath(range.block.container).view(range.block.index),
		{ range.from, range.till },
		true,
		false);
}

[[nodiscard]] bool PreparedContainerNestedInSelection(
		const PreparedBlockContainerPath &container,
		const PreparedSelection &selection) {
	switch (selection.kind) {
	case PreparedSelectionKind::Blocks:
		return iv_selection_in_range(
			RustPath(container).view(),
			RustPath(selection.blocks.container).view(),
			{ selection.blocks.from, selection.blocks.till },
			false,
			true);
	case PreparedSelectionKind::ListItems:
		return iv_selection_in_range(
			RustPath(container).view(),
			RustPath(selection.listItems.block.container).view(
				selection.listItems.block.index),
			{ selection.listItems.from, selection.listItems.till },
			true,
			true);
	default: return false;
	}
}

[[nodiscard]] bool PreparedBlockPathInSelection(
		const PreparedBlockPath &path,
		const PreparedSelection &selection) {
	switch (selection.kind) {
	case PreparedSelectionKind::Blocks:
		return PreparedPathInBlockRange(path, selection.blocks);
	case PreparedSelectionKind::ListItems:
		return PreparedPathInListItemRange(path, selection.listItems);
	case PreparedSelectionKind::TableRows:
	case PreparedSelectionKind::TableCells:
	case PreparedSelectionKind::None:
		return false;
	}
	return false;
}

[[nodiscard]] NormalizedIntegerRange NormalizeIntegerRange(int a, int b) {
	const auto range = iv_selection_normalize(a, b);
	return { range.from, range.till };
}

[[nodiscard]] PreparedEditSelection BlockSelectionFromIndexes(
		PreparedEditBlockContainerPath container,
		int first,
		int second) {
	const auto range = NormalizeIntegerRange(first, second);
	if (range.empty()) {
		return {};
	}
	return {
		.kind = PreparedEditSelectionKind::Blocks,
		.blocks = {
			.container = std::move(container),
			.from = range.from,
			.till = range.till,
		},
	};
}

[[nodiscard]] int ComparePreparedEditBlockContainerPaths(
		const PreparedEditBlockContainerPath &a,
		const PreparedEditBlockContainerPath &b) {
	return iv_selection_compare(RustPath(a).view(), RustPath(b).view());
}

[[nodiscard]] bool SamePreparedEditBlockPath(
		const PreparedEditBlockPath &a,
		const PreparedEditBlockPath &b) {
	return iv_selection_compare(
		RustPath(a.container).view(a.index),
		RustPath(b.container).view(b.index)) == 0;
}

[[nodiscard]] StructuralOwner StructuralOwnerFromHit(
		const PreparedEditHit &hit) {
	if (!hit.valid()) {
		return {};
	}
	switch (hit.kind) {
	case PreparedEditHitKind::Block:
		if (hit.block) {
			return StructuralOwnerFromBlock(*hit.block);
		}
		break;
	case PreparedEditHitKind::ListItem:
		if (hit.listItem) {
			return StructuralOwnerFromListItem(*hit.listItem);
		}
		break;
	case PreparedEditHitKind::TableRow:
		if (hit.tableRow) {
			return StructuralOwnerFromTableRow(*hit.tableRow);
		}
		break;
	case PreparedEditHitKind::TableCell:
		if (hit.tableCell) {
			return StructuralOwnerFromTableCell(*hit.tableCell);
		}
		break;
	case PreparedEditHitKind::Leaf:
		if (hit.leaf) {
			return StructuralOwnerFromLeaf(*hit.leaf);
		}
		break;
	case PreparedEditHitKind::None:
		break;
	}
	return hit.leaf ? StructuralOwnerFromLeaf(*hit.leaf) : StructuralOwner();
}

[[nodiscard]] std::optional<PreparedEditTableCellSource> TableCellFromOwner(
		const StructuralOwner &owner) {
	return owner.tableCell;
}

[[nodiscard]] PreparedEditTableCellRange TableRangeFromCell(
		const PreparedEditTableCellSource &source) {
	return FromRustRect(source.block, iv_selection_cell_rect(
		source.tableRowIndex, source.column, source.rowspan, source.colspan));
}

[[nodiscard]] bool TableRangeContainsCell(
		const PreparedEditTableCellRange &range,
		const PreparedEditTableCellSource &source) {
	return iv_selection_rect_contains(
		RustPath(range.block.container).view(range.block.index),
		ToRustRect(range),
		RustPath(source.block.container).view(source.block.index),
		iv_selection_cell_rect(
			source.tableRowIndex, source.column, source.rowspan, source.colspan));
}

[[nodiscard]] PreparedEditTableCellRange TableRangesUnion(
		const PreparedEditTableCellRange &a,
		const PreparedEditTableCellRange &b) {
	return FromRustRect(a.block, iv_selection_rect_union(
		RustPath(a.block.container).view(a.block.index),
		ToRustRect(a),
		RustPath(b.block.container).view(b.block.index),
		ToRustRect(b)));
}

[[nodiscard]] std::optional<PreparedEditTableRowSource> TableRowFromOwner(
		const StructuralOwner &owner) {
	return owner.tableRow;
}

[[nodiscard]] std::optional<PreparedEditListItemSource> ListItemFromOwner(
		const StructuralOwner &owner) {
	return owner.listItem;
}

[[nodiscard]] std::optional<PreparedEditListItemSource> ListItemSourceFromLeaf(
		const PreparedEditLeafSource &source) {
	if (source.kind != PreparedEditLeafKind::ListItemText
		|| !iv_selection_owner(
			static_cast<int>(StructuralOwnerKind::ListItem), source.block.index, source.listItemIndex,
			-1, -1, -1, 0, 0)) {
		return std::nullopt;
	}
	return PreparedEditListItemSource{
		.block = source.block,
		.listItemIndex = source.listItemIndex,
	};
}

[[nodiscard]] PreparedListItemRange ListRangeFromItem(
		const PreparedEditListItemSource &source) {
	const auto range = NormalizeIntegerRange(
		source.listItemIndex, source.listItemIndex);
	return (source.block.index < 0 || range.empty())
		? PreparedListItemRange()
		: PreparedListItemRange{ source.block, range.from, range.till };
}

[[nodiscard]] bool IsBlockOwner(const StructuralOwner &owner) {
	return (owner.kind == StructuralOwnerKind::Block);
}

[[nodiscard]] std::optional<PreparedEditBlockPath> BlockPathFromOwner(
		const StructuralOwner &owner) {
	if (owner.kind == StructuralOwnerKind::Block && owner.block) {
		return owner.block->path;
	} else if (owner.kind == StructuralOwnerKind::ListItem
		&& owner.listItem) {
		return owner.listItem->block;
	} else if (owner.kind == StructuralOwnerKind::TableRow
		&& owner.tableRow) {
		return owner.tableRow->block;
	} else if (owner.kind == StructuralOwnerKind::TableCell
		&& owner.tableCell) {
		return owner.tableCell->block;
	}
	return std::nullopt;
}

[[nodiscard]] PreparedEditSelection LiftedBlockSelection(
		const PreparedEditBlockPath &anchor,
		const PreparedEditBlockPath &focus) {
	const auto lifted = iv_selection_lift(
		RustPath(anchor.container).view(anchor.index),
		RustPath(focus.container).view(focus.index));
	if (lifted.range.from < 0) {
		return {};
	}
	return {
		.kind = PreparedEditSelectionKind::Blocks,
		.blocks = {
			.container = PreparedEditBlockContainerPrefix(
				anchor.container, lifted.depth),
			.from = lifted.range.from,
			.till = lifted.range.till,
		},
	};
}

[[nodiscard]] auto ListItemSourcesFromOwner(
		const StructuralOwner &owner,
		const std::optional<PreparedEditBlockPath> &block)
-> std::vector<PreparedEditListItemSource> {
	return ListContextSources(owner.listItem, block);
}

[[nodiscard]] auto ListContextSources(
		const std::optional<PreparedEditListItemSource> &source,
		const std::optional<PreparedEditBlockPath> &block)
-> std::vector<PreparedEditListItemSource> {
	auto result = std::vector<PreparedEditListItemSource>();
	if (source) {
		result.push_back(*source);
	}
	if (!block) {
		return result;
	}
	const auto path = RustPath(block->container);
	const auto explicitPath = source
		? RustPath(source->block.container)
		: RustPath();
	const auto explicitSource = source
		? IvSelectionListSource{
			explicitPath.view(source->block.index),
			source->listItemIndex,
		}
		: IvSelectionListSource();
	auto depths = std::vector<size_t>(block->container.steps.size());
	depths.resize(iv_selection_list_context(
		path.view(block->index),
		source ? &explicitSource : nullptr,
		depths.data()));
	result.reserve(result.size() + depths.size());
	for (const auto depth : depths) {
		const auto &step = block->container.steps[depth];
		result.push_back({
			.block = {
				.container = PreparedEditBlockContainerPrefix(
					block->container, depth),
				.index = step.blockIndex,
			},
			.listItemIndex = step.listItemIndex,
		});
	}
	return result;
}

[[nodiscard]] PreparedEditSelection ListItemSelectionFromSources(
		const std::vector<PreparedEditListItemSource> &anchorSources,
		const std::vector<PreparedEditListItemSource> &focusSources) {
	auto paths = std::vector<RustPath>();
	paths.reserve(anchorSources.size() + focusSources.size());
	const auto pack = [&](const auto &sources) {
		auto packed = std::vector<IvSelectionListSource>();
		packed.reserve(sources.size());
		for (const auto &source : sources) {
			const auto &path = paths.emplace_back(source.block.container);
			packed.push_back({
				path.view(source.block.index),
				source.listItemIndex,
			});
		}
		return packed;
	};
	const auto anchor = pack(anchorSources);
	const auto focus = pack(focusSources);
	const auto match = iv_selection_list_match(
		anchor.data(), anchor.size(), focus.data(), focus.size());
	if (match.range.from < 0) {
		return {};
	}
	return {
		.kind = PreparedEditSelectionKind::ListItems,
		.listItems = {
			.block = anchorSources[match.anchor].block,
			.from = match.range.from,
			.till = match.range.till,
		},
	};
}

[[nodiscard]] PreparedEditHit PreparedEditHitFromBlockSelection(
		const PreparedBlockRange &range,
		bool forward) {
	const auto index = iv_selection_edge(
		{ range.from, range.till }, forward).from;
	if (index < 0) {
		return {};
	}
	return {
		.kind = PreparedEditHitKind::Block,
		.block = PreparedEditBlockSource{
			.path = {
				.container = range.container,
				.index = index,
			},
		},
	};
}

[[nodiscard]] PreparedEditHit PreparedEditHitFromListItemSelection(
		const PreparedListItemRange &range,
		bool forward) {
	const auto index = iv_selection_edge(
		{ range.from, range.till }, forward).from;
	if (index < 0) {
		return {};
	}
	return {
		.kind = PreparedEditHitKind::ListItem,
		.listItem = PreparedEditListItemSource{
			.block = range.block,
			.listItemIndex = index,
		},
	};
}

[[nodiscard]] PreparedEditSelection SelectionFromStructuralOwner(
		const StructuralOwner &owner) {
	switch (owner.kind) {
	case StructuralOwnerKind::Block:
		return owner.block
			? BlockSelectionFromIndexes(
				owner.block->path.container,
				owner.block->path.index,
				owner.block->path.index)
			: PreparedEditSelection();
	case StructuralOwnerKind::ListItem:
		return owner.listItem
			? PreparedEditSelection{
				.kind = PreparedEditSelectionKind::ListItems,
				.listItems = {
					.block = owner.listItem->block,
					.from = owner.listItem->listItemIndex,
					.till = owner.listItem->listItemIndex + 1,
				},
			}
			: PreparedEditSelection();
	case StructuralOwnerKind::TableRow:
		return owner.tableRow
			? PreparedEditSelection{
				.kind = PreparedEditSelectionKind::TableRows,
				.tableRows = {
					.block = owner.tableRow->block,
					.from = owner.tableRow->tableRowIndex,
					.till = owner.tableRow->tableRowIndex + 1,
				},
			}
			: PreparedEditSelection();
	case StructuralOwnerKind::TableCell:
		return owner.tableCell
			? PreparedEditSelection{
				.kind = PreparedEditSelectionKind::TableCells,
				.tableCells = TableRangeFromCell(*owner.tableCell),
			}
			: PreparedEditSelection();
	case StructuralOwnerKind::None:
		break;
	}
	return {};
}

[[nodiscard]] PreparedEditSelection EdgeSelection(
		const PreparedEditSelection &selection,
		bool forward) {
	auto result = PreparedEditSelection();
	result.kind = selection.kind;
	const auto edge = [forward](const auto &range, auto &out) {
		const auto bounds = iv_selection_edge({ range.from, range.till }, forward);
		if (bounds.from >= 0) {
			out = range;
			out.from = bounds.from;
			out.till = bounds.till;
		}
	};
	switch (selection.kind) {
	case PreparedEditSelectionKind::Blocks:
		edge(selection.blocks, result.blocks);
		break;
	case PreparedEditSelectionKind::ListItems:
		edge(selection.listItems, result.listItems);
		break;
	case PreparedEditSelectionKind::TableRows:
		edge(selection.tableRows, result.tableRows);
		break;
	case PreparedEditSelectionKind::TableCells: {
		const auto rect = ToRustRect(selection.tableCells);
		result.tableCells = FromRustRect(selection.tableCells.block, {
			iv_selection_edge(rect.rows, forward),
			iv_selection_edge(rect.columns, forward),
		});
	} break;
	case PreparedEditSelectionKind::None:
		break;
	}
	if (result.empty()) {
		return {};
	}
	return result;
}

[[nodiscard]] bool IsMultiListItemSelection(
		const PreparedEditSelection &selection) {
	return !selection.empty()
		&& (selection.kind == PreparedEditSelectionKind::ListItems)
		&& (selection.listItems.till > selection.listItems.from + 1);
}

} // namespace Iv::Editor
