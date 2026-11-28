/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * data/data_sparse_ids.{h,cpp}, data/data_abstract_sparse_ids.h at
 * e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
 * Packet018 immutable message-specific value ABI; generic/reactive viewers
 * and application acceptance remain separate gates. */
#ifndef TG_MERGED_SLICE_H
#define TG_MERGED_SLICE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgMergedSlice TgMergedSlice;
enum {
	TG_MERGED_OK = 0,
	TG_MERGED_DOMAIN = 2,
	TG_MERGED_INVALID = 255,
	TG_MERGED_KEY_ONLY = 0,
	TG_MERGED_SORTED = 1,
	TG_MERGED_UNSORTED = 2,
	TG_MERGED_FULL = 0,
	TG_MERGED_BEFORE = 1,
	TG_MERGED_AFTER = 2,
	TG_MERGED_HAS_FULL = 1,
	TG_MERGED_HAS_BEFORE = 2,
	TG_MERGED_HAS_AFTER = 4,
	TG_MERGED_HAS_MIGRATED = 1
};
typedef struct TgMergedKey {
	uint64_t peer;
	int64_t topic;
	uint64_t monoforum;
	uint64_t migrated;
	int64_t universal;
} TgMergedKey;
typedef struct TgMergedFullId {
	uint64_t peer;
	int64_t message;
} TgMergedFullId;
typedef struct TgMergedSliceInput {
	const int64_t *ids;
	size_t length;
	int32_t full;
	int32_t before;
	int32_t after;
	uint32_t flags;
} TgMergedSliceInput;
typedef struct TgMergedInput {
	TgMergedKey key;
	TgMergedSliceInput part;
	TgMergedSliceInput migrated;
	uint32_t kind;
	uint32_t flags;
} TgMergedInput;
typedef struct TgMergedOptionalInt {
	int32_t value;
	uint8_t present;
	uint8_t reserved[3];
} TgMergedOptionalInt;
typedef struct TgMergedOptionalId {
	TgMergedFullId id;
	uint8_t present;
	uint8_t reserved[7];
} TgMergedOptionalId;
typedef struct TgMergedMapping {
	int64_t part_key;
	int64_t migrated_key;
	TgMergedFullId id;
} TgMergedMapping;
/* Common contract: 0 success, 2 evaluated operation outside the documented
 * original-defined arithmetic/optional/index domain, 255 invalid ABI shape.
 * Failure leaves every output byte unchanged. Reserved/absent output fields
 * are zero on success. Panic aborts; no native callback runs in Rust.
 *
 * Every non-NULL handle must be the exact live allocation returned here.
 * NULL/misaligned objects, address+length overflow, invalid discriminants or
 * flags, and known output/input/outer-handle overlaps return255 before access.
 * Zero-length arrays allow NULL. Used lengths >INT32_MAX return2 before reading
 * array elements. Objects/arrays must cover their entire claimed initialized,
 * aligned single-allocation range for the call. Outputs must be exclusively
 * writable and disjoint from every input AND all owner-owned memory; known
 * range checks do not prove liveness or hidden-allocation disjointness.
 * Input arrays may overlap each other. No input pointer is retained.
 * Immutable reads and clone may run concurrently; destruction requires that
 * all accesses have ended. Caller owns synchronization and handle lifetime.
 *
 * Windows x64 sizes/align: Key40/8, FullId16/8, SliceInput32/8, Input112/8,
 * OptionalInt8/4, OptionalId24/8, Mapping32/8. No Rust layout crosses the ABI.
 */
/* Constructor uses the supplied RAW key unchanged. Only key_normalize applies
 * native Key(...) normalization. Kind0 ignores both slice records and flags
 * (flags must zero); kind1 reads part, and migrated only with flag1; kind2
 * reads only part and requires flags0. Unused slice records, flags and pointers
 * are ignored, including their length fields. Used SliceInput.flags allow7;
 * absent count values are ignored. Sorted input is sorted/deduplicated;
 * unsorted input preserves order/duplicates. All used IDs are copied.
 * new/clone write an owned handle only on success; caller frees it exactly once.
 */
uint8_t tg_merged_slice_new(const TgMergedInput *input, TgMergedSlice **result);
uint8_t tg_merged_slice_clone(const TgMergedSlice *state, TgMergedSlice **result);
/* NULL no-op; a non-NULL handle must be live, aligned and uniquely destroyed. */
void tg_merged_slice_free(TgMergedSlice *state);
uint8_t tg_merged_slice_key(const TgMergedSlice *state, TgMergedKey *result);
uint8_t tg_merged_slice_count(const TgMergedSlice *state, uint32_t kind,
                              TgMergedOptionalInt *result);
uint8_t tg_merged_slice_size(const TgMergedSlice *state, int32_t *result);
uint8_t tg_merged_slice_get(const TgMergedSlice *state, int32_t index,
                            TgMergedFullId *result);
uint8_t tg_merged_slice_index_of(const TgMergedSlice *state, TgMergedFullId id,
                                 TgMergedOptionalInt *result);
uint8_t tg_merged_slice_distance(const TgMergedSlice *state, const TgMergedKey *a,
                                 const TgMergedKey *b, TgMergedOptionalInt *result);
uint8_t tg_merged_slice_nearest(const TgMergedSlice *state, int64_t id,
                                TgMergedOptionalId *result);
/* Standalone helpers do not allocate or own state. normalize preserves every
 * field except migrated=0 when topic!=0 or monoforum!=0. map uses the raw key,
 * returning original PartKey/MigratedKey/ComputeId results. */
uint8_t tg_merged_key_normalize(const TgMergedKey *key, TgMergedKey *result);
uint8_t tg_merged_key_map(const TgMergedKey *key, TgMergedMapping *result);
#ifdef __cplusplus
}
#endif
#endif
