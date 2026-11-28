/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * storage/storage_shared_media.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_SHARED_MEDIA_H
#define TG_SHARED_MEDIA_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgSharedMedia TgSharedMedia;
typedef struct TgSharedMediaFrame TgSharedMediaFrame;
enum {
	TG_SHARED_OK = 0,
	TG_SHARED_DOMAIN = 2,
	TG_SHARED_CAPACITY = 3,
	TG_SHARED_INVALID = 255
};
enum {
	TG_SHARED_ADD_NEW = 0,
	TG_SHARED_ADD_EXISTING = 1,
	TG_SHARED_ADD_SLICE = 2,
	TG_SHARED_REMOVE_ONE = 3,
	TG_SHARED_REMOVE_ALL = 4,
	TG_SHARED_INVALIDATE = 5,
	TG_SHARED_UNLOAD_THREAD = 6,
	TG_SHARED_UNLOAD_TOPICS = 7
};
enum {
	TG_SHARED_COMPLETE = 0,
	TG_SHARED_INPUTS = 1,
	TG_SHARED_CREATE = 2,
	TG_SHARED_LIST = 3,
	TG_SHARED_DROP = 4,
	TG_SHARED_NOTIFY = 5
};
enum {
	TG_SHARED_LIST_NEW = 0,
	TG_SHARED_LIST_EXISTING = 1,
	TG_SHARED_LIST_SLICE = 2,
	TG_SHARED_LIST_REMOVE_ONE = 3,
	TG_SHARED_LIST_REMOVE_ALL = 4,
	TG_SHARED_LIST_INVALIDATE = 5
};
enum {
	TG_SHARED_ONE_REMOVED = 0,
	TG_SHARED_ALL_REMOVED = 1,
	TG_SHARED_BOTTOM_INVALIDATED = 2
};
enum { TG_SHARED_UNIT = 0, TG_SHARED_INPUT_REPLY = 1 };
typedef struct TgSharedMediaKey {
	uint64_t peer;
	int64_t topic;
	uint64_t monoforum;
} TgSharedMediaKey;
typedef struct TgSharedMediaInputs {
	TgSharedMediaKey key;
	uint32_t mask;
	int32_t media_type;
} TgSharedMediaInputs;
typedef struct TgSharedMediaRow {
	TgSharedMediaKey key;
	uint64_t bank;
} TgSharedMediaRow;
typedef struct TgSharedMediaInfo {
	size_t banks;
	uint8_t reserved[8];
} TgSharedMediaInfo;
typedef struct TgSharedMediaAction {
	TgSharedMediaKey key;
	uint64_t bank;
	uint8_t kind, media_type, operation, event, reserved[12];
} TgSharedMediaAction;
typedef struct TgSharedMediaResponse {
	TgSharedMediaInputs inputs;
	uint8_t kind, reserved[7];
} TgSharedMediaResponse;
/* Frozen Windows x64 wire: Key24/8, Inputs32/8, Row32/8, Info16/8,
 * Action48/8, Response40/8. Key order: unsigned peer, signed topic, unsigned
 * monoforum. Native PeerId/MsgId conversions stay in C++. Bank0 means absent.
 * Rust owns exact ordered membership and routing. Tokens are nonzero, monotonic,
 * unique across a move lineage; independent owners have separate namespaces.
 * Native owns token-keyed stable arrays of13 existing SparseIdsList wrappers,
 * RPL streams/lifetime, original query, and external effects. No native pointer
 * or borrowed payload is retained by Rust. No Rust borrow spans a callback.
 *
 * Frames retain primitive continuation state and bind to the ORIGINAL owner
 * allocation identity. Nested frames on that owner are allowed. Next repeats
 * a pending action until a correctly typed resume; Complete takes no resume.
 * Inputs response supplies CURRENT initialized query routing/mask/type at that
 * source decision; never pre-copy an aliased mutable query across callbacks.
 * Native list effect reads its current ID/range/count/flags/moved-vector payload
 * at the original call point. Unknown mask bits are ignored; types must0..12.
 * Inputs.media_type is selected only by AddSlice; other commands ignore it.
 * Native create constructs a bank and source RPL subscriptions, drop destroys
 * it, list invokes selected list method, notify fires the original moved query.
 * Effects take Unit; Inputs takes InputReply. Response reserved must0; Unit
 * ignores inputs. Wrong tag/reserved/response/owner returns Invalid without
 * consuming the pending action. Domain errors poison the FFI frame permanently;
 * earlier effects/membership are not rolled back. Discard failed frame.
 * Notify is terminal: native may free its frame BEFORE firing the notification,
 * then return without touching the owner. This preserves source destruction
 * of SharedMedia inside its final notification callback. Frame-free abandons
 * only the pending protocol bookkeeping; no later application effect exists.
 *
 * Selected Action fields: Create/Drop key+bank; List bank+media_type+operation;
 * Notify event; all others unused. Outputs always zero unused/reserved fields.
 * Info counts rows; copy_rows writes ordered key/bank rows. Lookup validates
 * media_type before selecting exact key, returns bank0 if absent. Type/domain,
 * pointer-shape, overlap and capacity errors preserve ALL caller outputs.
 * copy_rows checks the complete declared capacity range; suffix untouched.
 *
 * take transfers membership to a NEW owner, source empty with its allocation
 * and active frames still live. Source/destination share a nonreusing allocator.
 * move_into replaces destination membership/allocator, source empty. Self move
 * is no-op. Destination frames MAY remain live: they retain their lease and
 * pending protocol state while later owner lookups observe replacement membership.
 * Native must preserve the original defined lifetime of every captured bank.
 * Source frames MAY remain live: captured bank effects still target the
 * original native bank, now physically in destination; later routing uses the
 * current source owner. Native Scope caches that bank pointer for the type loop
 * instead of re-looking up membership. Original stream-reference captures must
 * be preserved through move, not reconnected to destination. Last-effect bank
 * destruction is supported when the original does not access that bank afterward;
 * destruction followed by use of an invalidated pointer or iterator, past-end
 * move traversal, allocator/destructor reentry and starting a present producer
 * after unload remain outside the comparison domain. Native must never resolve
 * an erased token as a live bank.
 *
 * Owner free with live frames aborts. Frame free decrements its original owner's
 * lifetime lease without accessing a native object. Abandoning a frame does not
 * roll back prior effects. Matching live Rust allocations freed exactly once;
 * null free is no-op, null/invalid new returnsNULL; OOM/panic abort, no unwind.
 *
 * All pointer spans must be aligned, live initialized single allocations with
 * valid provenance and lifetime; outputs exclusively writable. Owner/frame/key/
 * response/output/full row capacity/written spans are pairwise disjoint per call.
 * Null row buffer is allowed only for zero capacity; written always nonnull.
 * Identical move_into owner arguments are the one accepted overlap exception.
 * Shape checks cannot establish allocation provenance/lifetime/synchronization.
 * Mutable owner/frame access is exclusive; concurrent read-only queries require
 * no mutation. Native RPL/thread/lifetime preconditions remain caller obligations.
 */
TgSharedMedia *tg_shared_media_new(void);
void tg_shared_media_free(TgSharedMedia *);
TgSharedMedia *tg_shared_media_take(TgSharedMedia *);
uint8_t tg_shared_media_move_into(TgSharedMedia *destination, TgSharedMedia *source);
uint8_t tg_shared_media_info(const TgSharedMedia *, TgSharedMediaInfo *);
uint8_t tg_shared_media_lookup(const TgSharedMedia *, const TgSharedMediaKey *,
                               int32_t media_type, uint64_t *bank);
uint8_t tg_shared_media_copy_rows(const TgSharedMedia *, TgSharedMediaRow *,
                                  size_t capacity, size_t *written);
TgSharedMediaFrame *tg_shared_media_frame_new(TgSharedMedia *, uint8_t command);
void tg_shared_media_frame_free(TgSharedMediaFrame *);
uint8_t tg_shared_media_next(TgSharedMedia *, TgSharedMediaFrame *,
                             TgSharedMediaAction *);
uint8_t tg_shared_media_resume(TgSharedMedia *, TgSharedMediaFrame *,
                               const TgSharedMediaResponse *);
uint8_t tg_shared_media_matches_document(int32_t media_type, uint8_t voice, uint8_t round,
                                         uint8_t audio, uint8_t gif, uint8_t video,
                                         uint8_t file);
#ifdef __cplusplus
}
#endif
#endif
