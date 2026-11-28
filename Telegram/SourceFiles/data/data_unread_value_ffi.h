/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * data/data_unread_value.cpp at
 * e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_UNREAD_H
#define TG_UNREAD_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
struct MsgId;
extern "C" {
#endif
enum { TG_UNREAD_OK = 0, TG_UNREAD_DOMAIN = 2, TG_UNREAD_INVALID = 255 };
typedef struct TgUnreadOptional {
	int32_t value;
	uint8_t present;
	uint8_t reserved[3];
} TgUnreadOptional;
typedef struct TgUnreadComputeInput {
	int64_t after_id;
	int64_t min_read_till_id;
	const struct MsgId *ids;
	size_t length;
	int64_t was_read_till_id;
	int32_t skipped_before;
	int32_t skipped_after;
	int32_t full_count;
	int32_t current_unread_count_after;
	uint32_t flags; /* before1, after2, full4, current8; other bits invalid */
	uint32_t reserved;
} TgUnreadComputeInput;
typedef struct TgUnreadReconcileInput {
	int32_t skipped_before;
	int32_t skipped_after;
	int32_t was_size;
	int32_t now_size;
	int32_t full_count;
	uint32_t flags;   /* before1, after2; other bits invalid */
	uint8_t to_front; /* any nonzero is true */
	uint8_t aliased;  /* nonzero: both native references denote one object */
	uint8_t reserved[6];
} TgUnreadReconcileInput;
typedef struct TgUnreadReconciled {
	int32_t skipped_before;
	int32_t skipped_after;
	int32_t full_count;
	uint32_t flags;
} TgUnreadReconciled;
/* Windows x64: Input64/8, ReconcileInput32/4, Reconciled16/4,
 * Optional8/4. No Rust allocation or borrowed address is retained.
 * All borrowed records/arrays must be initialized, aligned, live single
 * allocations for the call. Outputs are exclusively writable and disjoint
 * from inputs. Input arrays must also be disjoint from the input record.
 * Outer shapes, span/address overflow and known overlap are checked before
 * references/writes, then flags/reserved bytes, then compute length ceiling,
 * then array geometry. Checks cannot prove allocation/lifetime/provenance or
 * synchronization; caller guarantees them. Empty arrays may be NULL.
 * Compute IDs are descending (duplicates allowed), matching the original
 * lower_bound precondition; order is not revalidated or normalized.
 * DOMAIN: after<previous, length>INT32_MAX or evaluated signed arithmetic
 * overflow. Original C++ overflow/invalid lower_bound domains are excluded.
 * Failures preserve outputs; all success bytes including absent values and
 * reserved bytes are initialized. Panic aborts; no callbacks or unwinding.
 */
uint8_t tg_unread_compute(const TgUnreadComputeInput *, TgUnreadOptional *);
/* Aliased mode uses only the before tag/value and ignores the after input;
 * both output tags/values then denote the final shared optional. */
uint8_t tg_unread_reconcile(const TgUnreadReconcileInput *, TgUnreadReconciled *);
#ifdef __cplusplus
}
#endif
#endif
