/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * history/history_unread_things.h, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_UNREAD_THINGS_LIST_H
#define TG_UNREAD_THINGS_LIST_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgUnreadThingsList TgUnreadThingsList;
enum { TG_U_LIST_OK = 0, TG_U_LIST_CAPACITY = 3, TG_U_LIST_INVALID = 255 };
typedef struct TgUnreadThingsView {
	size_t length;
	int64_t min, max;
	int32_t count, loaded;
	uint8_t has, count_known, reserved[6];
} TgUnreadThingsView;
/* MSVC x64 View40/8. Rust owns optional count and sorted unique signed MsgIds.
 * Native actual flat_set is a derived ids() view, synchronized callback-free
 * after each mutation before any observation. No Qt/native pointers retained.
 * List count and IDs are INDEPENDENT: set_count does not clamp/clear, insert/
 * erase/clear do not update count. That policy belongs to Proxy continuations.
 * new is unknown count/empty IDs. clone copies state. take moves IDs into a new
 * owner while retaining the source count tag/value; source becomes empty IDs.
 * Native List payload/view copy/move and traits remain host obligations.
 * query reads the List CAPTURED when ConstProxy was constructed, NOT a later
 * created current List. NULL is valid ONLY for query (captured absent List).
 * NULL query: loaded/length/min/max0, has0; count=known?0:fallback, count_known
 * normalizes known. Non-NULL query ignores known: actual count or fallback,
 * count_known tag; has is actual optional count>0, irrespective of fallback.
 * loaded preserves the pinned MSVC size_t->int truncation, length is exact.
 * All selected output fields/reserved bytes initialized. contains returns0/1,
 * or Invalid for invalid shapes. Other status exports return OK/Capacity/Invalid.
 * clone/take return NULL for invalid/null handles. free(NULL) is no-op.
 * No operation keeps a Rust borrow across callbacks. Proxy frames do NOT bind
 * to these List allocations: original All reset can destroy Lists while an
 * independent control frame continues. Native host must never dereference an
 * original-invalidated captured List pointer, nor pass a freed Rust handle.
 * All non-NULL handles must be live matching Rust allocations, freed once.
 * Records and whole array capacity spans are aligned initialized live single
 * allocations, pairwise disjoint from other arguments/handles; outputs are
 * exclusively writable. NULL array allowed only at capacity0. Shape checks
 * cannot prove allocation/provenance/lifetime/synchronization. Shared queries
 * require synchronization against mutation/free; mutations and take require
 * exclusive external synchronization. No allocation/allocator reentry allowed.
 * Copy returns ordered signed IDs, sets written only on success, leaves unused
 * buffer suffix unchanged. Errors preserve ALL outputs and state. No caller
 * buffers retained. Panic/OOM abort; no unwind crosses the boundary.
 */
TgUnreadThingsList *tg_unread_list_new(void);
TgUnreadThingsList *tg_unread_list_clone(const TgUnreadThingsList *);
TgUnreadThingsList *tg_unread_list_take(TgUnreadThingsList *);
void tg_unread_list_free(TgUnreadThingsList *);
uint8_t tg_unread_list_query(const TgUnreadThingsList *, uint8_t known, int32_t fallback,
                             TgUnreadThingsView *);
uint8_t tg_unread_list_set_count(TgUnreadThingsList *, int32_t);
uint8_t tg_unread_list_insert(TgUnreadThingsList *, int64_t);
uint8_t tg_unread_list_erase(TgUnreadThingsList *, int64_t);
uint8_t tg_unread_list_clear(TgUnreadThingsList *);
uint8_t tg_unread_list_contains(const TgUnreadThingsList *, int64_t);
uint8_t tg_unread_list_copy_ids(const TgUnreadThingsList *, int64_t *, size_t capacity,
                                size_t *written);
#ifdef __cplusplus
}
#endif
#endif
