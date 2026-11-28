/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/editor/iv_editor_page_table_grid.h"

#include "iv_table_grid_ffi.h"

#include <algorithm>
#include <exception>
#include <limits>
#include <memory>

namespace Iv::Editor {

int NormalizeTableSpan(int span) {
	return std::max(span, 1);
}

int ClampTableRowspan(
		int rawRowspan,
		int row,
		int rowCount) {
	if ((row < 0) || (row >= rowCount) || (rowCount <= 0)) {
		return 0;
	}
	const auto remainingRows = int64(rowCount) - row;
	return int(std::min<int64>(NormalizeTableSpan(rawRowspan), remainingRows));
}

int ClampTableColspan(
		int rawColspan,
		int column,
		int maxColumns) {
	if ((column < 0) || (column >= maxColumns) || (maxColumns <= 0)) {
		return 0;
	}
	const auto remainingColumns = int64(maxColumns) - column;
	return int(std::min<int64>(
		NormalizeTableSpan(rawColspan),
		remainingColumns));
}

bool CanOccupyTableSlots(
		const TableGridOccupancy &occupancy,
		int row,
		int column,
		int rowspan,
		int colspan) {
	if ((row < 0)
		|| (column < 0)
		|| (rowspan <= 0)
		|| (colspan <= 0)
		|| (row >= int(occupancy.size()))) {
		return false;
	}
	const auto rowLimit = int(std::min<int64>(
		int64(row) + rowspan,
		occupancy.size()));
	const auto columnLimit64 = int64(column) + colspan;
	if (columnLimit64 <= column) {
		return false;
	}
	const auto columnLimit = int(std::min<int64>(
		columnLimit64,
		std::numeric_limits<int>::max()));
	for (auto currentRow = row; currentRow < rowLimit; ++currentRow) {
		const auto &occupied = occupancy[currentRow];
		const auto occupiedLimit = std::min(columnLimit, int(occupied.size()));
		for (auto currentColumn = column;
			currentColumn < occupiedLimit;
			++currentColumn) {
			if (occupied[currentColumn]) {
				return false;
			}
		}
	}
	return true;
}

int FirstAvailableTableColumn(
		const TableGridOccupancy &occupancy,
		int row,
		int rowspan,
		int colspan,
		int maxColumns) {
	if ((row < 0)
		|| (row >= int(occupancy.size()))
		|| (rowspan <= 0)
		|| (colspan <= 0)
		|| (maxColumns <= 0)) {
		return -1;
	}
	for (auto column = 0; column < maxColumns; ++column) {
		const auto effectiveColspan = ClampTableColspan(
			colspan,
			column,
			maxColumns);
		if (effectiveColspan <= 0) {
			continue;
		}
		if (CanOccupyTableSlots(
				occupancy,
				row,
				column,
				rowspan,
				effectiveColspan)) {
			return column;
		}
	}
	return -1;
}

void MarkTableSlots(
		TableGridOccupancy *occupancy,
		int row,
		int column,
		int rowspan,
		int colspan) {
	if ((row < 0)
		|| (column < 0)
		|| (rowspan <= 0)
		|| (colspan <= 0)
		|| (row >= int(occupancy->size()))) {
		return;
	}
	const auto rowLimit = int(std::min<int64>(
		int64(row) + rowspan,
		occupancy->size()));
	const auto columnLimit64 = int64(column) + colspan;
	if (columnLimit64 <= column) {
		return;
	}
	const auto columnLimit = int(std::min<int64>(
		columnLimit64,
		std::numeric_limits<int>::max()));
	for (auto currentRow = row; currentRow < rowLimit; ++currentRow) {
		auto &occupied = (*occupancy)[currentRow];
		if (columnLimit > int(occupied.size())) {
			occupied.resize(columnLimit, false);
		}
		for (auto currentColumn = column;
			currentColumn < columnLimit;
			++currentColumn) {
			occupied[currentColumn] = true;
		}
	}
}

int TableGridColumnCount(
		const TableGridOccupancy &occupancy) {
	auto result = 0;
	for (const auto &row : occupancy) {
		result = std::max(result, int(row.size()));
	}
	return result;
}

int TableMaxColumns(const RichPage::Block &table) {
	auto result = 0;
	for (const auto &row : table.tableRows) {
		auto columns = 0;
		for (const auto &cell : row.cells) {
			columns += NormalizeTableSpan(cell.colspan);
		}
		result = std::max(result, columns);
	}
	return result;
}

namespace {

TableGrid BuildRustTableGrid(
		const RichPage::Block &table,
		const IvTableGridLimits *limits) {
	const auto rowCount = limits
		? std::min(table.tableRows.size(), size_t(std::max(limits->max_rows, 0)))
		: table.tableRows.size();
	auto rowEnds = std::vector<size_t>();
	rowEnds.reserve(rowCount);
	auto spanCount = size_t(0);
	for (auto row = size_t(0); row != rowCount; ++row) {
		spanCount += table.tableRows[row].cells.size();
		rowEnds.push_back(spanCount);
	}
	auto spans = std::vector<IvTableGridSpan>();
	spans.reserve(spanCount);
	for (auto row = size_t(0); row != rowCount; ++row) {
		for (const auto &cell : table.tableRows[row].cells) {
			spans.push_back({ cell.rowspan, cell.colspan });
		}
	}

	auto view = IvTableGridView();
	const auto handle = std::unique_ptr<
		IvTableGridHandle,
		decltype(&iv_table_grid_free)>(
			iv_table_grid_build(
				spans.data(),
				spans.size(),
				rowEnds.data(),
				rowEnds.size(),
				limits,
				&view),
			&iv_table_grid_free);
	if (!handle) {
		std::terminate();
	}
	auto result = TableGrid();
	result.rowCount = view.row_count;
	result.columnCount = view.column_count;
	result.cells.reserve(view.cell_count);
	for (auto i = size_t(0); i != view.cell_count; ++i) {
		const auto &cell = view.cells[i];
		result.cells.push_back({
			.rowIndex = int(cell.row_index),
			.cellIndex = int(cell.cell_index),
			.rowFrom = cell.row_from,
			.rowTill = cell.row_till,
			.columnFrom = cell.column_from,
			.columnTill = cell.column_till,
		});
	}
	result.occupancy.resize(result.rowCount);
	for (auto i = size_t(0); i != result.occupancy.size(); ++i) {
		auto size = size_t(0);
		const auto bytes = iv_table_grid_row(handle.get(), i, &size);
		if (size) {
			const auto data = reinterpret_cast<const char*>(bytes);
			result.occupancy[i].assign(data, data + size);
		}
	}
	return result;
}

} // namespace

TableGrid BuildTableGrid(
		const RichPage::Block &table,
		const Markdown::MarkdownPrepareTableRenderLimits &limits) {
	const auto rustLimits = IvTableGridLimits{
		.max_rows = limits.maxRows,
		.max_columns = limits.maxColumns,
		.max_cells = limits.maxCells,
	};
	return BuildRustTableGrid(table, &rustLimits);
}

TableGrid BuildTableGrid(const RichPage::Block &table) {
	return BuildRustTableGrid(table, nullptr);
}

} // namespace Iv::Editor
