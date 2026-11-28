#pragma once

#include <cstddef>
#include <cstdint>

namespace Iv::Markdown::ArticleSelectionBridge {

struct Position {
	std::int32_t segment;
	std::int32_t offset;
};
struct Selection {
	Position from;
	Position to;
};
struct Interval {
	std::int32_t from;
	std::int32_t till;
};
struct Segment {
	std::int32_t index;
	std::int32_t length;
};
struct Rect {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};
struct Cell {
	std::int32_t row;
	std::int32_t column;
	std::int32_t rowspan;
	std::int32_t colspan;
};

extern "C" {
std::int32_t iv_article_selection_compare(Position a, Position b);
Selection iv_article_selection_normalize(Selection selection);
void iv_article_selection_intervals(
	Selection selection,
	const Segment *segments,
	std::size_t count,
	Interval *output);
Rect iv_article_selection_clip(Rect rect, Rect clip);
Interval iv_article_selection_trim(
	Interval range,
	std::int32_t length);
Interval iv_article_selection_code_range(
	const std::uint16_t *text,
	std::size_t count,
	Interval range);
Rect iv_article_selection_table_copy(
	std::int32_t rows,
	std::int32_t columns,
	const Cell *cells,
	std::size_t count,
	Interval rowBounds,
	Interval columnBounds,
	std::uint8_t whole,
	std::size_t *output);
}

} // namespace Iv::Markdown::ArticleSelectionBridge
