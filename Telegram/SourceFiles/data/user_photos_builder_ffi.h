/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * UserPhotosSliceBuilder in data/data_user_photos.cpp, pinned e8b22f48.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_PHOTO_BUILDER_H
#define TG_PHOTO_BUILDER_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgPhotoBuilder TgPhotoBuilder;
enum { TG_PHOTO_BUILDER_OK=0,TG_PHOTO_BUILDER_DOMAIN=2,TG_PHOTO_BUILDER_CAPACITY=3,TG_PHOTO_BUILDER_INVALID=255 };
enum { TG_PHOTO_BUILDER_HAS_FULL=1,TG_PHOTO_BUILDER_HAS_BEFORE=2 };
typedef struct TgPhotoBuilderKey {
 uint64_t user,photo; uint8_t back,reserved[7];
} TgPhotoBuilderKey;
typedef struct TgPhotoBuilderInfo {
 uint64_t user,photo,length;
 int32_t full,before,after,limit_before,limit_after;
 uint8_t flags,back,reserved[2];
} TgPhotoBuilderInfo;
typedef struct TgPhotoBuilderResult {
 int32_t count,before,after; uint8_t flags,reserved[3];
} TgPhotoBuilderResult;
typedef struct TgPhotoBuilderSlice {
 uint64_t user; int32_t count; uint8_t has_count,has_ids,reserved[2];
} TgPhotoBuilderSlice;
typedef struct TgPhotoBuilderTransition {
 uint64_t request; uint8_t applied,has_request,reserved[6];
} TgPhotoBuilderTransition;

/* Windows x64 size/alignment: Key24/8, Info48/8, Result16/4,
 * Slice16/8, Transition16/8. All reserved input bytes0, known flags only,
 * selected booleans0/1. Unselected count/before values ignored. Result.before
 * is source-unused even when its flag is set. Info.after always engaged;
 * flags tag full/before only. Output unused/reserved fields0.
 *
 * Rust owns and frees handles and numeric ID storage. No Rust allocation or
 * pointer into it crosses this ABI. Native owns RPL/Viewer/subscriptions and
 * payload lifetimes. Mutations finish before native request emission; no borrow
 * crosses callbacks. The caller must obtain a fresh snapshot AFTER callbacks.
 * has_request distinguishes None from request PhotoId0. Check sets applied1.
 *
 * Supported numeric domain: native trim ranges valid, selected IDs length<=INT32_MAX,
 * evaluated i32 count arithmetic representable. Source-defined i64-to-i32 trim
 * narrowing is preserved modulo2^32. Domain2 errors preserve numeric owner and
 * caller outputs. No sorting/dedup/count improvement or negative-count clamp.
 * Slice user mismatch returns OK applied0/no request before inspecting IDs or
 * their length, including when has_ids1. has_ids0 ignores IDs/length entirely.
 * Fixed pointer shapes and wire fields are still validated before that gate.
 * matches_user is the same safe gate, allowing native deque codecs to skip the
 * copy of source-ignored IDs. On a match, Slice evaluates count-length even
 * though the resulting source argument is unused. Result length always selected.
 *
 * Pointer arguments must have valid provenance, lifetime and access. Fixed
 * records/owner/output/written must be aligned live single allocations and
 * pairwise disjoint for each call; selected IDs/full-capacity output arrays also
 * disjoint. Empty selected arrays may be NULL; nonnull selected arrays aligned.
 * Ignored Slice IDs are never dereferenced or shape-validated. Check known span
 * arithmetic/alignment/disjointness before references, then selected wire/domain
 * fields. copy_ids checks the full capacity range, leaves suffix untouched and
 * preserves buffer/written on capacity failure. Caller serializes mutations;
 * shared reads require no concurrent mutation/free. No registry/generation is
 * invented to make dangling handles or native targets valid.
 *
 * take allocates a new owner and empties source IDs, retaining all source key/
 * count/skips/limits metadata. move_into replaces destination in place with that
 * value. Exact self move is OK/no-op before creating disjoint mutable borrows.
 * Source copy is unavailable. No lifecycle operation invokes callbacks. Native
 * move/RPL operation order and noexcept traits remain adapter obligations.
 * new/take returnNULL for invalid inputs; OOM/panic and invalid trim ranges abort. Free(NULL)
 * no-op; shape-invalid nonnull free aborts. Other invalid provenance/ownership
 * remains a caller violation, not a promise of detectable rejection. All status
 * failures preserve outputs; malformed flags/booleans/pointer shapes Invalid255.
 * No full Viewer, arbitrary lifetime, application or network claim. */
TgPhotoBuilder *tg_photo_builder_new(const TgPhotoBuilderKey *key,int32_t limit_before,int32_t limit_after);
void tg_photo_builder_free(TgPhotoBuilder *owner);
TgPhotoBuilder *tg_photo_builder_take(TgPhotoBuilder *source);
uint8_t tg_photo_builder_move_into(TgPhotoBuilder *destination,TgPhotoBuilder *source);
uint8_t tg_photo_builder_info(const TgPhotoBuilder *owner,TgPhotoBuilderInfo *out);
uint8_t tg_photo_builder_copy_ids(const TgPhotoBuilder *owner,uint64_t *out,size_t capacity,size_t *written);
uint8_t tg_photo_builder_matches_user(const TgPhotoBuilder *owner,uint64_t user,uint8_t *out);
uint8_t tg_photo_builder_result(TgPhotoBuilder *owner,const TgPhotoBuilderResult *input,const uint64_t *ids,size_t length,TgPhotoBuilderTransition *out);
uint8_t tg_photo_builder_slice(TgPhotoBuilder *owner,const TgPhotoBuilderSlice *input,const uint64_t *ids,size_t length,TgPhotoBuilderTransition *out);
uint8_t tg_photo_builder_check(TgPhotoBuilder *owner,TgPhotoBuilderTransition *out);
#ifdef __cplusplus
}
#endif
#endif
