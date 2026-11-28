/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/editor/iv_editor_page_table_remove.h"

#include "iv/editor/iv_editor_selection_ffi.h"

#include <utility>

namespace Iv::Editor {

void EraseTableRowsKeepingSpans(
		RichPage::Block *table,
		const Markdown::MarkdownPrepareTableRenderLimits &limits,
		int from,
		int till) {
	auto spans = std::vector<IvTableGridSpan>();
	auto ends = std::vector<size_t>();
	auto &rows = table->tableRows;
	ends.reserve(rows.size());
	for (const auto &row : rows) {
		for (const auto &cell : row.cells) {
			spans.push_back({ cell.rowspan, cell.colspan });
		}
		ends.push_back(spans.size());
	}
	struct Context {
		RichPage::Block *table;
		int from;
		int till;
	};
	auto context = Context{ table, from, till };
	iv_table_remove_rows(
		spans.data(),
		ends.data(),
		ends.size(),
		{ limits.maxRows, limits.maxColumns, limits.maxCells },
		from,
		till,
		&context,
		+[](void *opaque,
				const IvTableRemoveUpdate *updates,
				size_t updateCount,
				const IvTableRemoveEntry *entries,
				size_t entryCount) {
			const auto &context = *static_cast<Context*>(opaque);
			auto &rows = context.table->tableRows;
			auto destination = std::vector<RichPage::TableCell>();
			destination.reserve(entryCount);
			for (auto i = size_t(); i != updateCount; ++i) {
				const auto &update = updates[i];
				rows[update.row].cells[update.cell].rowspan = update.rowspan;
			}
			for (auto i = size_t(); i != entryCount; ++i) {
				const auto &entry = entries[i];
				if (entry.rowspan == 0) {
					destination.emplace_back();
				} else {
					destination.push_back(
						std::move(rows[entry.row].cells[entry.cell]));
				}
			}
			if (entryCount) {
				rows[context.till].cells = std::move(destination);
			}
			rows.erase(rows.begin() + context.from, rows.begin() + context.till);
		});
}

} // namespace Iv::Editor
