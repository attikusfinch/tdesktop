#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct IvTableGridHandle IvTableGridHandle;

typedef struct IvTableGridSpan {
	int32_t rowspan;
	int32_t colspan;
} IvTableGridSpan;

typedef struct IvTableGridLimits {
	int32_t max_rows;
	int32_t max_columns;
	int64_t max_cells;
} IvTableGridLimits;

typedef struct IvTableGridCell {
	size_t row_index;
	size_t cell_index;
	int32_t row_from;
	int32_t row_till;
	int32_t column_from;
	int32_t column_till;
} IvTableGridCell;

typedef struct IvTableGridView {
	const IvTableGridCell *cells;
	size_t cell_count;
	int32_t row_count;
	int32_t column_count;
} IvTableGridView;

// Arrays must be valid for the call. Zero-length arrays may be null.
// Row ends are cumulative span counts and must end at span_count.
// Null limits select the widest-row builder. A null result signals failure.
// The cell and row views borrow storage until the handle is freed.
IvTableGridHandle *iv_table_grid_build(
	const IvTableGridSpan *spans,
	size_t span_count,
	const size_t *row_ends,
	size_t row_count,
	const IvTableGridLimits *limits,
	IvTableGridView *view);

const uint8_t *iv_table_grid_row(
	const IvTableGridHandle *handle,
	size_t index,
	size_t *len);

void iv_table_grid_free(IvTableGridHandle *handle);

#ifdef __cplusplus
}
#endif
