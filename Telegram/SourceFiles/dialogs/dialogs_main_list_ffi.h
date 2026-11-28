/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * dialogs/dialogs_main_list.{h,cpp} at e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_MAIN_LIST_H
#define TG_MAIN_LIST_H
#include <stdint.h>

typedef struct TgMainListUnreadState {
	int32_t counters[11];
	uint8_t known;
	uint8_t reserved[3];
} TgMainListUnreadState;
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgMainList TgMainList;
enum { TG_MAIN_LIST_OK = 0, TG_MAIN_LIST_OVERFLOW = 2, TG_MAIN_LIST_INVALID = 255 };
enum {
	TG_MAIN_LIST_LOADED = 0,
	TG_MAIN_LIST_MUTED = 1,
	TG_MAIN_LIST_SIZE = 2,
	TG_MAIN_LIST_CLEAR = 3,
	TG_MAIN_LIST_STATE = 4,
	TG_MAIN_LIST_ENTRY = 5,
	TG_MAIN_LIST_CLOUD = 6
};
typedef struct TgMainListCommand {
	TgMainListUnreadState a, b; /* STATE: was/now; ENTRY: a */
	int32_t
	    values[4]; /* CLOUD: muted/unmuted messages, muted/unmuted peers; SIZE: first */
	uint8_t operation;
	uint8_t flag; /* nonzero: true for LOADED/MUTED/ENTRY(added) */
	uint8_t reserved[2];
} TgMainListCommand;
typedef struct TgMainListPolicy {
	uint8_t apply, notify, update_cloud, reserved;
} TgMainListPolicy;
typedef struct TgMainListSnapshot {
	TgMainListUnreadState local, cloud, view;
	int32_t cloud_list_size;
	uint8_t loaded, all_are_muted;
	uint8_t reserved[2];
} TgMainListSnapshot;
/* x64: Command116/4, Policy4/1, Snapshot152/4. Opaque Rust allocation;
 * new/clone allocate, free releases exactly once (NULL free is a no-op).
 * Clone is independent and preserves the source. All live handles come from
 * these constructors. Callers guarantee provenance, validity and synchronization:
 * only shared queries may overlap, mutation/free requires exclusive ownership.
 * Borrowed records are initialized/aligned/live single allocations, outputs
 * exclusively writable. All records, owner allocation and outputs are disjoint;
 * command a/b are embedded copies, no native pointers retained. Shape/range/
 * overlap checks cannot prove these caller obligations. Reserved bytes must be
 * zero, even in unused command fields. Any nonzero known/flag is true.
 * Invalid255 and evaluated arithmetic overflow2 preserve owner and outputs.
 * Original signed-overflow domains are excluded; panic aborts. No callbacks.
 * Apply returns changed0/1 (STATE/CLEAR/CLOUD always1, ENTRY=guard applied).
 * Policy accepts only STATE/ENTRY and does not mutate. Notify is advisory:
 * C++ captures WAS before mutation and fires synchronously after the Rust call.
 */
TgMainList *tg_main_list_new(void);
TgMainList *tg_main_list_clone(const TgMainList *);
void tg_main_list_free(TgMainList *);
/* Native memberwise move interoperability: part0 copies counts, part1 copies
 * flags/cloud size, preserving source. Same handle is allowed as a no-op;
 * otherwise allocations are disjoint, target exclusive and source shared.
 * No callbacks occur during a phase. Native effects may occur between phases. */
uint8_t tg_main_list_copy_part(TgMainList *, const TgMainList *, uint8_t part);
uint8_t tg_main_list_snapshot(const TgMainList *, TgMainListSnapshot *);
uint8_t tg_main_list_full_size(const TgMainList *, int32_t indexed_size, int32_t *);
uint8_t tg_main_list_policy(const TgMainList *, const TgMainListCommand *,
                            TgMainListPolicy *);
uint8_t tg_main_list_apply(TgMainList *, const TgMainListCommand *, uint8_t *changed);
#ifdef __cplusplus
}
#endif
#endif
