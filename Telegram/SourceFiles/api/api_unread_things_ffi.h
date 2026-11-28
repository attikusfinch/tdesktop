/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * api/api_unread_things.{h,cpp}, pinned e8b22f48.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_API_UNREAD_H
#define TG_API_UNREAD_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct TgApiUnread TgApiUnread;
typedef struct TgApiUnreadFrame TgApiUnreadFrame;
enum {
	TG_API_UNREAD_OK = 0,
	TG_API_UNREAD_DOMAIN = 2,
	TG_API_UNREAD_CAPACITY = 3,
	TG_API_UNREAD_INVALID = 255
};
enum { TG_API_UNREAD_MENTIONS = 0, TG_API_UNREAD_REACTIONS = 1, TG_API_UNREAD_POLLS = 2 };
enum {
	TG_API_UNREAD_PEER_EXISTS = 1,
	TG_API_UNREAD_PEER_USER = 2,
	TG_API_UNREAD_PEER_CHAT = 4,
	TG_API_UNREAD_PEER_MEGAGROUP = 8,
	TG_API_UNREAD_PEER_MONOFORUM = 16
};
enum {
	TG_API_UNREAD_PRELOAD_ALL = 0,
	TG_API_UNREAD_PRELOAD_KIND = 1,
	TG_API_UNREAD_REQUEST = 2,
	TG_API_UNREAD_COMPLETION = 3,
	TG_API_UNREAD_CANCEL = 4,
	TG_API_UNREAD_MEDIA_READ = 5,
	TG_API_UNREAD_MEDIA_COMPLETION = 6
};
enum {
	TG_API_UNREAD_COMPLETE = 0,
	TG_API_UNREAD_READ_PEER = 1,
	TG_API_UNREAD_READ_COUNTS = 2,
	TG_API_UNREAD_READ_SUBLIST = 3,
	TG_API_UNREAD_READ_MAX = 4,
	TG_API_UNREAD_SEND = 5,
	TG_API_UNREAD_APPLY_SLICE = 6,
	TG_API_UNREAD_CANCEL_REQUEST = 7,
	TG_API_UNREAD_NEXT_MEDIA_ID = 8,
	TG_API_UNREAD_REQUEST_DATA = 9,
	TG_API_UNREAD_LOOKUP_MESSAGE = 10,
	TG_API_UNREAD_READ_MENTIONS_ME = 11,
	TG_API_UNREAD_MARK_MEDIA = 12
};
enum {
	TG_API_UNREAD_PEER_REPLY = 0,
	TG_API_UNREAD_COUNTS_REPLY = 1,
	TG_API_UNREAD_SUBLIST_REPLY = 2,
	TG_API_UNREAD_MAX_REPLY = 3,
	TG_API_UNREAD_SENT_REPLY = 4,
	TG_API_UNREAD_UNIT = 5,
	TG_API_UNREAD_MEDIA_ID_REPLY = 6,
	TG_API_UNREAD_FOUND_REPLY = 7,
	TG_API_UNREAD_MENTIONS_ME_REPLY = 8
};
typedef struct TgApiUnreadCommand {
	uint64_t thread;
	int64_t message_id;
	int32_t loaded;
	uint8_t command, kind, success, reserved[9];
} TgApiUnreadCommand;
typedef struct TgApiUnreadAction {
	int64_t value, offset;
	int32_t loaded, limit, add_offset;
	uint8_t action, kind, reserved[10];
} TgApiUnreadAction;
typedef struct TgApiUnreadResponse {
	int64_t value;
	int32_t count, loaded;
	uint8_t response, flag, peer_bits, reserved[13];
} TgApiUnreadResponse;
typedef struct TgApiUnreadRow {
	uint64_t thread;
	int32_t request_id;
	uint8_t kind, reserved[3];
} TgApiUnreadRow;
typedef struct TgApiUnreadInfo {
	uint64_t counts[3];
	uint8_t reserved[8];
} TgApiUnreadInfo;

/* Windows x64: Command32/8, Action40/8, Response32/8, Row16/8, Info32/8
 * (size/alignment). Thread is an opaque nonzero native identity, not ownership,
 * a logical peer ID or a generation. Rust never dereferences it. Request IDs
 * are all i32 values, including0 and negative values; presence is separate.
 * Native owns Thread/ApiWrap/TL/items/channel/iterators, request registrations
 * and callback lifetimes. Do not introduce generation guards or eager lookup.
 *
 * Command selected fields: PreloadAll/Cancel thread; PreloadKind thread+kind;
 * Request thread+kind+loaded; Completion thread+kind+loaded+success(bool0/1);
 * MediaRead none; MediaCompletion message_id. Only selected fields are validated;
 * all reserved bytes must be0. Unused fields may have arbitrary values.
 *
 * Action selected fields: ReadPeer/ReadCounts/ReadMax kind; Send kind,loaded,
 * offset,limit,add_offset; ApplySlice kind+loaded; CancelRequest value(i32);
 * RequestData/LookupMessage value(message ID). Other fields unused. All output
 * unused/reserved bytes are0. Complete corresponds to Core next returning None.
 * next while pending returns the same action; no repeated index mutation.
 *
 * Response selected fields: Peer peer_bits(known low5 bits); Counts count+loaded;
 * Sublist/Found/MentionsMe flag(bool0/1); Max value; Sent value(fits i32);
 * Unit none; MediaId flag(present bool0/1), value only if present. Reserved0;
 * unused fields ignored. Invalid shapes/records/response types and wrong owner
 * preserve all caller outputs and pending frame state; no partial writes.
 * Domain2 is used for invalid lookup/track kind or thread0 lookup. Invalid255
 * covers invalid pointer shape, overlaps, wire records and protocol response.
 * Check pointer spans/disjointness first, then selected wire/domain/protocol
 * values. If several errors coexist this validation order defines precedence.
 *
 * Owner clone copies indexes with a fresh lease; take transfers indexes into a
 * new allocation, leaving source empty. Active source frames remain associated
 * with the source allocation and later read its current state. No callbacks are
 * invoked by clone/take/drop. Owner free with live frames aborts. Frame free
 * decrements its original lease without dereferencing a native object. Native
 * Scope must keep the Rust allocation alive until frame release when a defined
 * tail effect destroys its C++ owner. Invalid native lifetimes are not repaired.
 * Frames do not retain Rust borrows across native effects; mutations are serial.
 * Abandonment does not roll back prior effects. No callback after native object
 * destruction is made valid by this protocol; sender/thread/session binding is
 * native. Synthetic nested-callback tests do not prove application reachability.
 *
 * Pointer spans must be aligned initialized live single allocations with valid
 * provenance/lifetime, exclusively writable outputs and appropriate access.
 * Owner/frame/command/response/output/rows-full-capacity/written and lookup
 * outputs are pairwise disjoint for each call. Null rows only for capacity0;
 * written is always nonnull. copy_rows sorts kind then thread, checks full
 * declared capacity span, preserves suffix and ALL outputs on capacity failure.
 * Info counts rows per kind. Lookup writes present0/1 and request_id0 if absent.
 *
 * new/clone/take/frame_new returnNULL for invalid arguments; OOM/panic abort.
 * Null frees are no-op; valid allocations are released exactly once, no unwind.
 */
TgApiUnread *tg_api_unread_new(void);
void tg_api_unread_free(TgApiUnread *owner);
TgApiUnread *tg_api_unread_clone(const TgApiUnread *owner);
TgApiUnread *tg_api_unread_take(TgApiUnread *owner);
uint8_t tg_api_unread_info(const TgApiUnread *owner, TgApiUnreadInfo *out);
uint8_t tg_api_unread_lookup(const TgApiUnread *owner, uint64_t thread, uint8_t kind,
                             int32_t *request_id, uint8_t *present);
uint8_t tg_api_unread_copy_rows(const TgApiUnread *owner, TgApiUnreadRow *rows,
                                size_t capacity, size_t *written);
TgApiUnreadFrame *tg_api_unread_frame_new(TgApiUnread *owner,
                                          const TgApiUnreadCommand *command);
void tg_api_unread_frame_free(TgApiUnreadFrame *frame);
uint8_t tg_api_unread_next(TgApiUnread *owner, TgApiUnreadFrame *frame,
                           TgApiUnreadAction *out);
uint8_t tg_api_unread_resume(TgApiUnread *owner, TgApiUnreadFrame *frame,
                             const TgApiUnreadResponse *response);
uint8_t tg_api_unread_tracks(uint8_t kind, uint8_t peer_bits, uint8_t *out);
#ifdef __cplusplus
}
#endif
#endif
