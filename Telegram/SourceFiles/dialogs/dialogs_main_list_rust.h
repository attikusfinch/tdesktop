/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * dialogs/dialogs_main_list.{h,cpp} at e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#pragma once
#include "dialogs/dialogs_main_list_ffi.h"
namespace Dialogs::details {
// Numeric ownership only. No Rust borrow survives any native callback.
class MainListUnread final {
  public:
	MainListUnread() : _state(tg_main_list_new()) {
		Assert(_state != nullptr);
	}
	~MainListUnread() {
		tg_main_list_free(_state);
	}
	MainListUnread(const MainListUnread &) = delete;
	MainListUnread &operator=(const MainListUnread &) = delete;
	// Original scalar fields are copied by implicit MainList moves: source
	// numeric state remains intact. Clone here instead of transferring the handle.
	MainListUnread(MainListUnread &&other) noexcept
	    : _state(tg_main_list_clone(other._state)) {
		Assert(_state != nullptr);
	}
	MainListUnread &operator=(MainListUnread &&other) noexcept {
		if (this != &other) {
			const auto next = tg_main_list_clone(other._state);
			Assert(next != nullptr);
			tg_main_list_free(_state);
			_state = next;
		}
		return *this;
	}
	static TgMainListUnreadState encode(const UnreadState &s) {
		return {{s.messages, s.messagesMuted, s.chats, s.chatsMuted, s.marks,
		         s.marksMuted, s.reactions, s.reactionsMuted, s.mentions, s.polls,
		         s.pollsMuted},
		        uint8_t(s.known),
		        {0, 0, 0}};
	}
	static UnreadState decode(const TgMainListUnreadState &s) {
		auto r = UnreadState();
		r.messages = s.counters[0];
		r.messagesMuted = s.counters[1];
		r.chats = s.counters[2];
		r.chatsMuted = s.counters[3];
		r.marks = s.counters[4];
		r.marksMuted = s.counters[5];
		r.reactions = s.counters[6];
		r.reactionsMuted = s.counters[7];
		r.mentions = s.counters[8];
		r.polls = s.counters[9];
		r.pollsMuted = s.counters[10];
		r.known = (s.known != 0);
		return r;
	}
	TgMainListSnapshot snapshot() const {
		auto r = TgMainListSnapshot();
		const auto status = tg_main_list_snapshot(_state, &r);
		Assert(status == 0);
		return r;
	}
	int fullSize(int indexed) const {
		auto r = int32_t();
		const auto status = tg_main_list_full_size(_state, indexed, &r);
		Assert(status == 0);
		return r;
	}
	TgMainListPolicy policy(const TgMainListCommand &c) const {
		auto r = TgMainListPolicy();
		const auto status = tg_main_list_policy(_state, &c, &r);
		Assert(status == 0);
		return r;
	}
	bool apply(const TgMainListCommand &c) {
		auto changed = uint8_t();
		const auto status = tg_main_list_apply(_state, &c, &changed);
		Assert(status == 0);
		return changed != 0;
	}
	void copyPart(const MainListUnread &source, uint8_t part) {
		const auto status = tg_main_list_copy_part(_state, source._state, part);
		Assert(status == 0);
	}

  private:
	TgMainList *_state;
};
} // namespace Dialogs::details
