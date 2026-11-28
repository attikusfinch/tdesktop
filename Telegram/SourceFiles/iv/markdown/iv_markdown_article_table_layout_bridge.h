/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Iv::Markdown::ArticleTableLayoutBridge {

struct Minimum {
	std::int32_t column;
	std::int32_t colspan;
	std::int32_t width;
};

struct Cell {
	std::int32_t row;
	std::int32_t column;
	std::int32_t rowspan;
	std::int32_t colspan;
	std::int32_t preferredWidth;
	std::int32_t height;
};

struct CellWidth {
	std::int32_t left;
	std::int32_t width;
	std::int32_t textWidth;
};

extern "C" {

void iv_article_table_minimum_columns(
	const Minimum *constraints,
	std::size_t constraintCount,
	std::int32_t emptyMinimum,
	std::int32_t border,
	std::int32_t *columns,
	std::size_t columnCount);

std::int32_t iv_article_table_columns(
	const Cell *cells,
	std::size_t cellCount,
	std::int32_t available,
	std::int32_t padding,
	std::int32_t border,
	std::int32_t *columns,
	std::size_t columnCount,
	CellWidth *cellWidths);

void iv_article_table_rows(
	const Cell *cells,
	std::size_t cellCount,
	std::int32_t border,
	std::int32_t *rows,
	std::size_t rowCount,
	std::int32_t *cellHeights);

} // extern "C"

} // namespace Iv::Markdown::ArticleTableLayoutBridge
