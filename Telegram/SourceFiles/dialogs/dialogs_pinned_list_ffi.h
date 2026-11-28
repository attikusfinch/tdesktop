/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * dialogs/dialogs_pinned_list.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#ifndef TG_PINNED_LIST_H
#define TG_PINNED_LIST_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct TgPinnedList TgPinnedList;
typedef struct TgPinnedFrame TgPinnedFrame;
enum { TG_PIN_OK = 0, TG_PIN_DOMAIN = 2, TG_PIN_CAPACITY = 3, TG_PIN_INVALID = 255 };
enum {
	TG_PIN_LIMIT = 0,
	TG_PIN_ADD = 1,
	TG_PIN_SET = 2,
	TG_PIN_CLEAR = 3,
	TG_PIN_REORDER = 4,
	TG_PIN_APPLY = 5
};
enum { TG_PIN_SESSION = 0, TG_PIN_SAVED = 1, TG_PIN_FORUM = 2, TG_PIN_HISTORIES = 3 };
enum {
	TG_PIN_COMPLETE = 0,
	TG_PIN_EDIT = 1,
	TG_PIN_CACHE = 2,
	TG_PIN_INPUT = 3,
	TG_PIN_LOOKUP = 4,
	TG_PIN_INPUT_COUNT = 5
};
enum {
	TG_PIN_PUSH = 0,
	TG_PIN_ERASE = 1,
	TG_PIN_ROTATE = 2,
	TG_PIN_SWAP = 3,
	TG_PIN_TAKE = 4,
	TG_PIN_RESERVE = 5
};
enum {
	TG_PIN_SESSION_HISTORY = 0,
	TG_PIN_FOLDER = 1,
	TG_PIN_CHANNEL_LOADED = 2,
	TG_PIN_CHANNEL_HISTORY = 3,
	TG_PIN_SAVED_PEER = 4,
	TG_PIN_SAVED_SUBLIST = 5,
	TG_PIN_FORUM_TOPIC = 6,
	TG_PIN_FOLDER_KNOWN = 7,
	TG_PIN_CLEAR_FOLDER = 8,
	TG_PIN_REQUIRE_FOLDER = 9,
	TG_PIN_REQUIRE_UNPIN = 10
};
enum {
	TG_PIN_UNIT = 0,
	TG_PIN_ITEM = 1,
	TG_PIN_KEY = 2,
	TG_PIN_TOKEN = 3,
	TG_PIN_BOOL = 4,
	TG_PIN_COUNT = 5
};
enum {
	TG_PIN_PEER = 0,
	TG_PIN_FOLDER_ITEM = 1,
	TG_PIN_COMMUNITY = 2,
	TG_PIN_TOPIC = 3,
	TG_PIN_HISTORY = 4
};
typedef struct TgPinnedKey {
	uint64_t id, history;
} TgPinnedKey;
typedef struct TgPinnedInfo {
	size_t length;
	int32_t filter, limit;
} TgPinnedInfo;
typedef struct TgPinnedCommand {
	TgPinnedKey first, second;
	size_t count;
	int32_t limit;
	uint8_t kind, family, pinned, reserved;
} TgPinnedCommand;
typedef struct TgPinnedAction {
	TgPinnedKey key;
	uint64_t identity;
	size_t first, second;
	int32_t filter, index;
	uint8_t kind, subkind, has_position, reserved[5];
} TgPinnedAction;
typedef struct TgPinnedResponse {
	TgPinnedKey key;
	uint64_t identity;
	int32_t value;
	uint8_t kind, subkind, boolean, reserved;
} TgPinnedResponse;
/* MSVC x64 sizes/alignments: Key16/8,Info16/8,Command48/8,Action56/8,Response32/8.
 * Rust owns configuration/order/control; native code owns stable Key/history
 * bindings, the source-compatible derived std::vector<Key> view, and effects.
 * Key.id is a nonzero canonical logical token within the owner binding domain;
 * equality is id equality. history is a stable canonical history token or0 for
 * non-history entries. Host ensures a token always has consistent metadata.
 * IDs are not native key pointers. Rust never dereferences identity tokens.
 * Owner may have multiple frames, each used serially, not concurrently or with
 * reentrant next/resume on the SAME frame. next repeats a pending action until
 * resume acknowledges it. Rust mutates authoritative state before returning an
 * Edit. Native must apply that exact vector edit before Unit resume; it cannot
 * expose a callback or observation between Rust mutation and the native edit.
 * Edit acknowledgments execute without application callbacks; only original
 * cache/lookup callback points may reenter the owner.
 * Cache/lookup effects execute only after Rust returns, so nested owner calls
 * occur without a live Rust borrow. Input requests read CURRENT native list[i].
 * InputCount takes Count response.identity (size_t-representable count). It is
 * requested for Session/Saved/Forum AFTER clear callbacks, at original range-for
 * entry. Histories alone selects Command.count on entry (original int count).
 * Native method-entry owner/folder-known preconditions and original defined
 * iterator/lifetime domain are caller obligations. The selected count remains
 * fixed during that traversal; source-invalidating native mutations are excluded.
 * Every edit/cache/clear-folder/require-folder/require-unpin takes Unit. The
 * latter preserves applyLimit's PUBLIC setPinned(false) precondition before
 * removal: folderKnown() || current filter!=0. Input takes Item with
 * subkind and selected identity/value/key. History items require history!=0.
 * Lookup replies: SessionHistory/Folder/ChannelHistory/SavedSublist/ForumTopic
 * take Key, ChannelLoaded/SavedPeer take Token (ChannelLoaded0 means absent),
 * FolderKnown takes Bool, ClearFolder/RequireFolder take Unit. SavedPeer token
 * must be nonzero. Bool/pinned normalize any nonzero byte to true.
 * Complete.has_position marks the original addPinnedGetPosition return value;
 * first then holds that value. Nonselected Action fields are zero. Edit Push
 * carries key; Erase/Rotate/Reserve use first; Swap uses first and second.
 * Cache uses key.id/filter/index, Input uses subkind family/first index, Lookup
 * uses subkind kind/identity. InputCount uses subkind family. Incoming reserved bytes
 * must be zero; other unused fields are ignored. Invalid tags/types return Invalid or
 * Domain as described. assign replaces state in PLACE, even with suspended frames. Native
 * memberwise copy/move bindings translate source keys/history IDs to the destination's
 * canonical token domain and preserve all bindings needed by active frames.
 * It is not permissible to replace/free an owner allocation during its active
 * method. clear_after_move empties only order and retains source filter/limit;
 * called after destination assignment for a non-self native move. Self-move
 * must follow the measured native vector semantics, not blindly clear source.
 * Binding GC may drop unused IDs only when no frame can still refer to them.
 * clone copies scalar/order state only, not suspended frames. Native mirror
 * vector copies/moves retain source/reference/capacity behavior independently
 * of unobservable Rust Vec capacity. No allocation/allocator reentry is allowed.
 * Owner must outlive ALL frames. free with active frames aborts. Frame free
 * abandons later effects, does not undo earlier mutations. Null free is no-op.
 * All handles come from matching constructors, remain live, are freed once,
 * and are pairwise disjoint. Records/selected arrays/outputs are aligned live
 * initialized single allocations for their entire full spans, pairwise disjoint
 * from other call arguments and handles. Outputs exclusively writable. Array
 * pointers may be NULL only for length/capacity0. Assign copies inputs; no
 * caller pointers retained. Shape checks cannot prove allocation/provenance or
 * lifetime. Shared reads require synchronization against mutation/free; all
 * other owner/frame operations require exclusive external synchronization.
 * Invalid pointer shapes/tags and rejected assign preserve state/output bytes.
 * wrong resume response preserves pending effect. next Domain excludes original
 * UB/precondition domains: discard frame, do not continue as a recovery path;
 * prior actions/mutations are not rolled back. Evaluated original int lengths
 * and indices must fit i32. limit positive, applyLimit internal nonnegative.
 * Error status preserves output record/copy buffers. Panic/OOM abort, no unwind.
 */
TgPinnedList *tg_pinned_new(int32_t filter, int32_t limit);
TgPinnedList *tg_pinned_clone(const TgPinnedList *);
void tg_pinned_free(TgPinnedList *);
uint8_t tg_pinned_info(const TgPinnedList *, TgPinnedInfo *);
uint8_t tg_pinned_copy(const TgPinnedList *, TgPinnedKey *, size_t capacity,
                       size_t *written);
uint8_t tg_pinned_assign(TgPinnedList *, int32_t filter, int32_t limit,
                         const TgPinnedKey *, size_t length);
uint8_t tg_pinned_clear_after_move(TgPinnedList *);
TgPinnedFrame *tg_pinned_frame_new(TgPinnedList *, const TgPinnedCommand *);
void tg_pinned_frame_free(TgPinnedFrame *);
uint8_t tg_pinned_next(TgPinnedList *, TgPinnedFrame *, TgPinnedAction *);
uint8_t tg_pinned_resume(TgPinnedList *, TgPinnedFrame *, const TgPinnedResponse *);
#ifdef __cplusplus
}
#endif
#endif
