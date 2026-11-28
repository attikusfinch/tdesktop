/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * Pinned data/data_sparse_ids.{h,cpp} e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_MERGED_SLICE_LIFECYCLE_H
#define TG_MERGED_SLICE_LIFECYCLE_H
#include "tg_merged_slice.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Transfer source IDs/key/mode/counts into an existing destination, replacing
 * its former value. Source retains its key, mode, optional engagement and
 * count tags/values, with empty ID arrays, matching the pinned MSVC move
 * observations. Exact self-move is a no-op. No native callback runs.
 * 0 success,255 invalid NULL/alignment/address shape or partially overlapping
 * outer owners. Non-NULL owners must be exact live allocations; this call
 * requires exclusive access to BOTH owners, with no concurrent reads, clones,
 * destruction or moves. No general same-owner read/write concurrency exists.
 * Validation failures leave both values unchanged. Panic aborts.
 * Native move construction first allocates an empty owner; this allocation
 * differs from the original inline storage and its failure aborts. Native
 * wrappers retain the measured original noexcept traits. */
uint8_t tg_merged_slice_move_into(TgMergedSlice *destination, TgMergedSlice *source);
#ifdef __cplusplus
}
#endif
#endif
