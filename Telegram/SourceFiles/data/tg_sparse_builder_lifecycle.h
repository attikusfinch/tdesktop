/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * Root-owned lifecycle/classification extension to packet017; e8b22f48.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
 */
#pragma once
#include "tg_sparse_builder.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Same caller pointer/exclusive-access/panic/status contract as the base header.
 * Distinct live owners. Transfer IDs and copy configuration/counts to dst;
 * source retains scalar configuration/counts with empty IDs. Clear both snapshot
 * captures. Frame stacks remain with their original stable owners. No callbacks
 * inside Rust. Native self-move bypasses this function; self/outer overlap is
 * INVALID. The original defined active-callback move domain is a separate gate.
 */
uint8_t tg_sparse_builder_move_into(TgSparseBuilder *dst, TgSparseBuilder *src);
/* Classify the original lazy input access BEFORE materializing a native message
 * view. Any nonzero has_messages is true; output is normalized 0/1. No mutation
 * or foreign callback may intervene between classification and begin(Update).
 * A false result must not dereference the native message pointer. Output shape
 * and known outer overlap checked first; nonzero status leaves output unchanged.
 */
uint8_t tg_sparse_builder_update_needs_messages(const TgSparseBuilder *owner,
                                                int64_t from, int64_t till,
                                                uint8_t has_messages, uint8_t *out);
#ifdef __cplusplus
}
#endif
