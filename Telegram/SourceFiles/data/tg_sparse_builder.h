/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * data/data_sparse_ids.{h,cpp}, SparseIdsSliceBuilder, e8b22f48.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
 * Packet017 library ABI; independent comparison/application acceptance separate.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgSparseBuilder TgSparseBuilder;
typedef struct TgSparseBuilderFrame TgSparseBuilderFrame;
enum {
	TG_BUILDER_OK = 0,
	TG_BUILDER_NOT_FOUND = 1,
	TG_BUILDER_DOMAIN = 2,
	TG_BUILDER_CAPACITY = 3,
	TG_BUILDER_ORDER = 4,
	TG_BUILDER_INVALID = 255
};
enum {
	TG_BUILDER_INITIAL = 0,
	TG_BUILDER_UPDATE = 1,
	TG_BUILDER_REMOVE_ONE = 2,
	TG_BUILDER_REMOVE_ALL = 3,
	TG_BUILDER_INVALIDATE = 4,
	TG_BUILDER_CHECK = 5
};
enum {
	TG_BUILDER_COUNT = 1,
	TG_BUILDER_BEFORE = 2,
	TG_BUILDER_AFTER = 4,
	TG_BUILDER_MESSAGES = 8
};
enum { TG_BUILDER_REQUEST = 0, TG_BUILDER_DONE = 1 };
enum {
	TG_BUILDER_AROUND = 0,
	TG_BUILDER_DIRECTION_BEFORE = 1,
	TG_BUILDER_DIRECTION_AFTER = 2
};
enum { TG_BUILDER_VOID = 0, TG_BUILDER_FALSE = 1, TG_BUILDER_TRUE = 2 };
typedef struct {
	uint32_t kind, flags;
	int64_t from, till;
	const int64_t *ids;
	size_t len;
	int32_t count, before, after;
	uint32_t reserved;
} TgBuilderOperation; /* 56 bytes, MSVC x64 */
typedef struct {
	int64_t around;
	uint32_t kind;
	uint8_t direction, result, reserved[2];
} TgBuilderStep; /* 16 bytes */
typedef struct {
	uint64_t len;
	int32_t count, before, after;
	uint32_t flags;
} TgBuilderSnapshot; /* 24 bytes; flags COUNT/BEFORE/AFTER only */
/* All handles/frames must be exact live allocations returned here. Serialize
 * ALL calls on an owner, including const reads. Owner stays alive until every
 * frame is freed; free frames in LIFO order. No callbacks occur inside Rust.
 * Frames bind to their original owner. Only its top frame may advance/free;
 * different-owner or non-top frame returns ORDER, leaving state unchanged.
 * begin commits pre-callback work and creates a new top frame. Call advance
 * immediately; on REQUEST copy its output, synchronously fire the native
 * callback, let nested frames finish/free, then resume the suspended frame.
 * DONE is repeatable until frame_free; free may also cancel the top frame,
 * retaining the already committed prefix. No borrow spans a callback.
 * All pointers/buffers are aligned, live for declared extent in one allocation,
 * disjoint from each other and all owners/frames INCLUDING owned heaps.
 * Null buffer only for zero extent; nonnull zero extents remain aligned.
 * Shape, checked range sizes and known outer overlaps are validated before
 * references. Allocation extent, provenance, heap aliases and liveness remain
 * caller obligations. Outputs are copied; Rust retains no input pointer.
 * Nonzero status leaves owner/frame/captures/outputs unchanged for THAT stage;
 * earlier callback prefixes remain committed. Output shapes precede order,
 * domain, missing capture and capacity decisions. Extra capacity untouched.
 * Domain rejects evaluated overflow/narrowing or invalid original erase only;
 * unused negative limits and present negative counts are not blanket-rejected.
 * Panic/allocation exhaustion abort; no unwind crosses the C ABI.
 * INITIAL permits COUNT/BEFORE/AFTER; ids are a set input even when empty.
 * UPDATE permits COUNT/MESSAGES; from/till used, ids only with MESSAGES.
 * REMOVE_ONE uses from as ID. Remaining kinds have no payload. Unknown kind,
 * flags, nonzero reserved, or nonnull/nonempty unused ids are INVALID. Unused
 * scalar values are ignored. Shape-valid used input lengths above INT32_MAX
 * return DOMAIN before any array read; ordinary lengths are bounded likewise.
 */
TgSparseBuilder *tg_sparse_builder_new(int64_t key, int32_t before, int32_t after);
/* Null no-op; freeing a nonnull owner with outstanding frames aborts. */
void tg_sparse_builder_free(TgSparseBuilder *owner);
uint8_t tg_sparse_builder_begin(TgSparseBuilder *owner,
                                const TgBuilderOperation *operation,
                                TgSparseBuilderFrame **out);
uint8_t tg_sparse_builder_advance(TgSparseBuilder *owner, TgSparseBuilderFrame *frame,
                                  TgBuilderStep *out);
/* Null frame no-op (also when owner null); otherwise live owner required. */
uint8_t tg_sparse_builder_frame_free(TgSparseBuilder *owner, TgSparseBuilderFrame *frame);
/* Captures a copied snapshot and metadata together. Successful state mutations
 * preserve this capture until another successful prepare. New owners have no
 * capture; copy_ids then returns NOT_FOUND. Absent/reserved outputs are zero. */
uint8_t tg_sparse_builder_snapshot_prepare(TgSparseBuilder *owner,
                                           TgBuilderSnapshot *out);
uint8_t tg_sparse_builder_snapshot_copy_ids(const TgSparseBuilder *owner, int64_t *out,
                                            size_t capacity);
#ifdef __cplusplus
}
#endif
