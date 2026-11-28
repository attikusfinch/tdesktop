/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * storage/storage_user_photos.cpp at e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_STORAGE_USER_PHOTOS_H
#define TG_STORAGE_USER_PHOTOS_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgUserPhotos TgUserPhotos;
typedef struct TgUserPhotosFrame TgUserPhotosFrame;
typedef struct TgUserPhotosResult TgUserPhotosResult;
enum { TG_PHOTOS_OK=0,TG_PHOTOS_MISSING=1,TG_PHOTOS_DOMAIN=2,TG_PHOTOS_CAPACITY=3,TG_PHOTOS_INVALID=255 };
enum { TG_PHOTOS_SET_BACK=0,TG_PHOTOS_ADD_NEW=1,TG_PHOTOS_ADD_SLICE=2,
 TG_PHOTOS_REMOVE_ONE=3,TG_PHOTOS_REMOVE_AFTER=4,TG_PHOTOS_REPLACE=5 };
enum { TG_PHOTOS_EMITS=1, TG_PHOTOS_HAS_COUNT=2, TG_PHOTOS_HAS_BEFORE=4 };
typedef struct TgUserPhotosOp {
 const uint64_t *ids;
 size_t length;
 uint64_t first,second;
 int32_t count;
 uint8_t kind,reserved[3];
} TgUserPhotosOp;
typedef struct TgUserPhotosInfo {
 uint64_t back;
 size_t length;
 int32_t count;
 uint8_t known,reserved[3];
} TgUserPhotosInfo;
typedef struct TgUserPhotosEvent {
 uint64_t user;
 int32_t count;
 uint8_t kind,known,reserved[2]; /* kind0 complete, kind1 emit; count captured */
} TgUserPhotosEvent;
typedef struct TgUserPhotosQuery {
 uint64_t photo;
 int32_t before,after;
 uint8_t back,reserved[7];
} TgUserPhotosQuery;
typedef struct TgUserPhotosResultInfo {
 size_t length;
 int32_t count,skipped_before,skipped_after;
 uint8_t flags,reserved[3]; /* emit1, known count2, known before4 */
} TgUserPhotosResultInfo;
/* x64: Op40/8, Info24/8, Event16/8, Query24/8, ResultInfo24/8.
 * Rust owns all list/index/count data. Native RPL retains stable per-user views
 * and captured event counts. next mutates one frame stage and returns one event;
 * native dispatches it synchronously AFTER Rust returns, then calls next again.
 * Nested frames may mutate the owner between stages; the same frame must not
 * be driven concurrently/reentrantly. IDs in an event are NOT captured: read
 * current contents through info/copy_ids when the subscriber observes its view.
 * A completed frame stays complete. Counts/IDs cannot be independently edited.
 * Host must retain owner until all frames are freed. Free owner with active
 * frames aborts. Native moves preserve the opaque allocation and stable per-list deque objects.
 * frame_free abandons remaining stages, executing no callbacks. Previously
 * emitted events/effects cannot be rolled back. Source active-owner destruction
 * and allocator-driven reentry are excluded. Pure Rust calls execute no callbacks.
 * All handles live from their constructor and are freed once by matching free;
 * NULL free is no-op. Query-result handles own immutable copies, independent
 * of owner. Every call on an owner is synchronized, mutation requires exclusive
 * access; shared query/read calls may coexist only without mutation/free.
 * Borrowed records/selected arrays/outputs are initialized aligned live single
 * allocations. All ranges and handles used by one call are pairwise disjoint,
 * outputs exclusively writable. Shape checks cannot prove caller provenance,
 * allocation, lifetime, synchronization. Selected arrays/copy buffers can be
 * NULL only when length/capacity0. Full capacity spans must be disjoint from
 * written, handles and records. IDs and user IDs are all raw unsigned64 values,
 * including0. Op IDs are selected only for ADD_SLICE; unused fields ignored
 * except reserved bytes (zero). Query back normalizes any nonzero to true.
 * Invalid/domain/capacity/missing preserve output bytes. A domain error preserves
 * the owner at that stage, not earlier successfully emitted stages; free frame
 * or abort rather than treating it as a native supported recovery case.
 * Domain: evaluated signed arithmetic overflow, nonrepresentable original int
 * sizes, or undefined original query iterator range. Negative values are not
 * otherwise normalized. Query_new returns NULL for invalid/domain, otherwise
 * a result even when emit=false. Panic/OOM abort; no unwind crosses C ABI.
 */
TgUserPhotos *tg_user_photos_new(void);
void tg_user_photos_free(TgUserPhotos*);
/* Contains returns0/1; invalid255. enforce writes inserted0/1. */
uint8_t tg_user_photos_contains(const TgUserPhotos*,uint64_t user);
uint8_t tg_user_photos_enforce(TgUserPhotos*,uint64_t user,uint8_t *inserted);
uint8_t tg_user_photos_info(const TgUserPhotos*,uint64_t user,TgUserPhotosInfo*);
uint8_t tg_user_photos_copy_ids(const TgUserPhotos*,uint64_t user,uint64_t*,size_t capacity,size_t *written);
TgUserPhotosFrame *tg_user_photos_frame_new(TgUserPhotos*,uint64_t user,const TgUserPhotosOp*);
uint8_t tg_user_photos_frame_next(TgUserPhotos*,TgUserPhotosFrame*,TgUserPhotosEvent*);
void tg_user_photos_frame_free(TgUserPhotosFrame*);
TgUserPhotosResult *tg_user_photos_query_new(const TgUserPhotos*,uint64_t user,const TgUserPhotosQuery*);
uint8_t tg_user_photos_result_info(const TgUserPhotosResult*,TgUserPhotosResultInfo*);
uint8_t tg_user_photos_result_copy(const TgUserPhotosResult*,uint64_t*,size_t capacity,size_t *written);
void tg_user_photos_result_free(TgUserPhotosResult*);
#ifdef __cplusplus
}
#endif
#endif
