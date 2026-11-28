#pragma once

#include "iv/editor/iv_table_grid_ffi.h"

struct IvSelectionStep {
	int32_t kind;
	int32_t block;
	int32_t item;
};

struct IvSelectionPath {
	const IvSelectionStep *steps;
	size_t count;
	int32_t index;
};

struct IvSelectionRange {
	int32_t from;
	int32_t till;
};

struct IvSelectionRect {
	IvSelectionRange rows;
	IvSelectionRange columns;
};

struct IvSelectionListSource {
	IvSelectionPath block;
	int32_t item;
};

struct IvSelectionListMatch {
	size_t anchor;
	IvSelectionRange range;
};

struct IvSelectionLift {
	size_t depth;
	IvSelectionRange range;
};

struct IvTableRemoveUpdate {
	size_t row;
	size_t cell;
	int32_t rowspan;
};

struct IvTableRemoveEntry {
	size_t row;
	size_t cell;
	int32_t rowspan;
};

extern "C" {

// Views borrow caller-owned arrays for one synchronous call.
int32_t iv_selection_compare(IvSelectionPath a, IvSelectionPath b);
bool iv_selection_in_range(
	IvSelectionPath path, IvSelectionPath range, IvSelectionRange bounds,
	bool list, bool nested);
IvSelectionRange iv_selection_normalize(int32_t a, int32_t b);
IvSelectionLift iv_selection_lift(IvSelectionPath a, IvSelectionPath b);
// depths has room for path.count entries. A null explicit source is allowed.
size_t iv_selection_list_context(
	IvSelectionPath path, const IvSelectionListSource *explicit_source,
	size_t *depths);
IvSelectionListMatch iv_selection_list_match(
	const IvSelectionListSource *anchor, size_t anchor_count,
	const IvSelectionListSource *focus, size_t focus_count);
IvSelectionRect iv_selection_cell_rect(
	int32_t row, int32_t column, int32_t rowspan, int32_t colspan);
IvSelectionRect iv_selection_rect_union(
	IvSelectionPath a, IvSelectionRect first,
	IvSelectionPath b, IvSelectionRect second);
bool iv_selection_rect_contains(
	IvSelectionPath a, IvSelectionRect outer,
	IvSelectionPath b, IvSelectionRect inner);
IvSelectionRange iv_selection_edge(IvSelectionRange range, bool forward);
bool iv_selection_owner(
	int32_t kind, int32_t index, int32_t item, int32_t row,
	int32_t cell, int32_t column, int32_t rowspan, int32_t colspan);

using IvTableRemoveApply = void (*)(
	void *, const IvTableRemoveUpdate *, size_t,
	const IvTableRemoveEntry *, size_t);

// The callback receives a complete plan. An entry with rowspan zero is filler.
void iv_table_remove_rows(
	const IvTableGridSpan *spans, const size_t *ends, size_t row_count,
	IvTableGridLimits limits, int32_t from, int32_t till,
	void *context, IvTableRemoveApply apply);

} // extern "C"
