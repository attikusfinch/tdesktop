/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * history/history_unread_things.cpp, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_UNREAD_THINGS_FLOW_H
#define TG_UNREAD_THINGS_FLOW_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgUnreadFlow TgUnreadFlow;
enum { TG_U_FLOW_OK = 0, TG_U_FLOW_DOMAIN = 2, TG_U_FLOW_INVALID = 255 };
enum { TG_U_FLOW_MENTIONS = 0, TG_U_FLOW_REACTIONS = 1, TG_U_FLOW_POLL_VOTES = 2 };
enum {
	TG_U_FLOW_SET_COUNT = 0,
	TG_U_FLOW_ADD = 1,
	TG_U_FLOW_ERASE = 2,
	TG_U_FLOW_CLEAR = 3,
	TG_U_FLOW_ADD_SLICE = 4,
	TG_U_FLOW_CHECK_ADD = 5
};
enum {
	TG_U_FLOW_COMPLETE = 0,
	TG_U_FLOW_QUERY = 1,
	TG_U_FLOW_SET_KNOWN = 2,
	TG_U_FLOW_CREATE_ALL = 3,
	TG_U_FLOW_DROP_ALL = 4,
	TG_U_FLOW_CLEAR_LIST = 5,
	TG_U_FLOW_SET_LIST_COUNT = 6,
	TG_U_FLOW_INSERT = 7,
	TG_U_FLOW_ERASE_ID = 8,
	TG_U_FLOW_LOG_CLAMP = 9,
	TG_U_FLOW_HAS_CHANGED = 10,
	TG_U_FLOW_NOTIFY = 11,
	TG_U_FLOW_BIND_SLICE = 12,
	TG_U_FLOW_ADD_MESSAGE = 13,
	TG_U_FLOW_SET_POLL_VOTE = 14,
	TG_U_FLOW_INSERT_CURRENT = 15,
	TG_U_FLOW_ADD_TO_UNREAD = 16,
	TG_U_FLOW_REQUEST_MESSAGE = 17
};
enum {
	TG_U_FLOW_DATA = 0,
	TG_U_FLOW_LIST = 1,
	TG_U_FLOW_COUNTS = 2,
	TG_U_FLOW_CAPTURED_COUNT = 3,
	TG_U_FLOW_IN_CHAT_LIST = 4,
	TG_U_FLOW_BROADCAST = 5,
	TG_U_FLOW_CONTAINS = 6,
	TG_U_FLOW_SLICE_COUNT = 7,
	TG_U_FLOW_SLICE_MESSAGES = 8,
	TG_U_FLOW_ALIVE = 9,
	TG_U_FLOW_ITEM_MATCHES = 10,
	TG_U_FLOW_LOOKUP = 11
};
enum {
	TG_U_FLOW_UNIT = 0,
	TG_U_FLOW_BOOL = 1,
	TG_U_FLOW_LIST_INFO = 2,
	TG_U_FLOW_COUNT_TRIPLE = 3,
	TG_U_FLOW_COUNT = 4,
	TG_U_FLOW_LENGTH = 5
};
typedef struct TgUnreadFlowCommand {
	int64_t id;
	int32_t value;
	uint8_t kind, thing, known, flag, reserved[8];
} TgUnreadFlowCommand;
typedef struct TgUnreadFlowAction {
	int64_t id;
	size_t index;
	int32_t count;
	uint8_t kind, query, thing, has_result, result, known, reserved[6];
} TgUnreadFlowAction;
typedef struct TgUnreadFlowResponse {
	int64_t max;
	size_t length;
	int32_t count, loaded, counts[3];
	uint8_t kind, boolean, reserved[2];
} TgUnreadFlowResponse;
/* MSVC x64 sizes/alignments: Command24/8,Action32/8,Response40/8.
 * Rust owns control flow; native context retains the original thread/data
 * reference, captured ConstProxy pointer/known, TL/vector/item/history/peer/weak
 * objects and effects. Frames retain NO List/All/thread/native pointer or owner
 * allocation: All/List reset or source-defined weak teardown may occur while
 * the frame continues. Native must follow original lifetime/iterator domain.
 * Commands select: SetCount value; Add id/flag=New; Erase id; Clear no payload;
 * AddSlice value=alreadyLoaded; CheckAdd id/flag=resolved (Mentions forbidden).
 * thing valid0..2; known captures mutable Proxy::_known at method entry and is
 * never updated after SetKnown. Bool inputs normalize any nonzero byte. Input
 * reserved bytes must all0; unselected fields ignored. Invalid ctor returnsNULL.
 * next_action repeats a pending action until resume; Complete never takes a
 * resume. Only Add returns a boolean, marked has_result. thing is always set to
 * frame thing; other nonselected output fields/reserved bytes0. HasChanged uses
 * result; CreateAll uses known; SetListCount count; Insert/Erase/Request id;
 * AddMessage index; Query contains/lookup id. All effects take Unit response.
 * Query responses: Data/InChatList/Broadcast/Contains/Alive/ItemMatches/Lookup
 * take Bool. List takes ListInfo count(default -1),loaded,max. Counts takes the
 * CURRENT three list.count(-1) values in Mentions/Reactions/PollVotes order.
 * CapturedCount and SliceCount take Count. SliceMessages takes Length.
 * CapturedCount MUST query the constructor-captured native ConstProxy, NOT a
 * later-created current List. Data/List/Counts/Contains are current native
 * storage observations at that exact action. These queries/structural List
 * edits have no application callbacks. The mirror flat_set is synchronized
 * before returning any List mutation. No Rust borrow spans native effects.
 * CreateAll creates native All with three Rust List owners, initialized with
 * count0 if known, otherwise unknown. DropAll destroys native data/List owners
 * in original order; no frame binding to them exists. List selection uses thing.
 * SetKnown, inChatList, HasChanged, Notify, logging and native parsing/apply calls
 * execute only after Rust returns; any source-defined reentry uses ANOTHER
 * frame. Do not reenter the SAME frame. Never observe a partially synchronized
 * native/Rust List; allocation/allocator reentry and original-invalidating
 * pointer/iterator operations are excluded. In real Thread SetKnown is just a
 * flag write; extra adversarial host callbacks are not live reachability proof.
 * BindSlice captures original history/owner refs and weak Thread after initial
 * clear. SliceCount executes original TL full-count match (topics/channel PTS),
 * SliceMessages original users/chats/message-vector extraction, retaining the
 * local const vector until completion. Length must match that fixed source
 * range and fit native qsizetype. Do NOT pre-copy payload at frame creation.
 * AddMessage uses vector[index] and original addNewMessage; retain its item in
 * native context. SetPollVote precedes ItemMatches only for PollVotes and only
 * after the emitted Alive check. InsertCurrent reads current item->id then
 * inserts in selected List. Alive checks occur only at original checkpoints,
 * including after final SetCount; no blanket rechecks or extra effects.
 * Lookup captures original history/peer/item and returns presence. ItemMatches
 * queries the native per-thing flag of retained item. AddToUnread invokes its
 * original addToUnreadThings(Existing). RequestMessage passes the original peer
 * to the API and keeps ONLY original native history/id/thing captures in its future
 * callback; that callback dispatches a FRESH native Proxy.checkAdd(id,true), never
 * retains this frame. Preserve original native notification Flag mapping and parsing
 * diagnostics. Error Domain excludes evaluated signed overflow/source preconditions.
 * Prior effects are not rolled back; discard frame. Failed frames remain failed. Wrong
 * response type/tag/reserved or no pending action returns Invalid and preserves pending
 * effect; next/resume Domain preserve output bytes. Frame free abandons later effects
 * without rollback. Null free no-op; invalid free can abort. Every handle must be a
 * matching live Rust allocation freed once. All record/opaque-handle spans must be
 * aligned live initialized single allocations, pairwise disjoint for each call; output
 * exclusively writable. Caller guarantees provenance/allocation/lifetime/exclusive
 * synchronization, which shape checks cannot establish. All arguments copied, no pointers
 * retained. Panic/OOM abort, never unwind through C ABI. No rollback support.
 */
TgUnreadFlow *tg_unread_flow_new(const TgUnreadFlowCommand *);
void tg_unread_flow_free(TgUnreadFlow *);
uint8_t tg_unread_flow_next(TgUnreadFlow *, TgUnreadFlowAction *);
uint8_t tg_unread_flow_resume(TgUnreadFlow *, const TgUnreadFlowResponse *);
#ifdef __cplusplus
}
#endif
#endif
