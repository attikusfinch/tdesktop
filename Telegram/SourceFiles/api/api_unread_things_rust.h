/* Telegram Desktop Rust migration, GPL-3.0-or-later. */
#pragma once
#include "api/api_unread_things_ffi.h"
#include <cstdlib>
#include <memory>
#include <utility>

inline void tgApiUnreadCheck(bool ok) {
	if (!ok)
		std::abort();
}
struct TgApiUnreadDeleter {
	void operator()(TgApiUnread *p) const {
		tg_api_unread_free(p);
	}
};
class TgApiUnreadOwner {
  public:
	TgApiUnreadOwner() : _p(tg_api_unread_new(), TgApiUnreadDeleter()) {
		tgApiUnreadCheck(bool(_p));
	}
	TgApiUnreadOwner(const TgApiUnreadOwner &o)
	    : _p(tg_api_unread_clone(o.get()), TgApiUnreadDeleter()) {
		tgApiUnreadCheck(bool(_p));
	}
	TgApiUnreadOwner(TgApiUnreadOwner &&o) noexcept
	    : _p(tg_api_unread_take(o.get()), TgApiUnreadDeleter()) {
		tgApiUnreadCheck(bool(_p));
	}
	TgApiUnreadOwner &operator=(const TgApiUnreadOwner &) = delete;
	TgApiUnreadOwner &operator=(TgApiUnreadOwner &&) = delete;
	TgApiUnread *get() const {
		return _p.get();
	}
	std::shared_ptr<TgApiUnread> keep() const {
		return _p;
	}

  private:
	std::shared_ptr<TgApiUnread> _p;
};
class TgApiUnreadScope {
  public:
	TgApiUnreadScope(const TgApiUnreadOwner &o, const TgApiUnreadCommand &c)
	    : _owner(o.keep()), _frame(tg_api_unread_frame_new(_owner.get(), &c)) {
		tgApiUnreadCheck(_frame != nullptr);
	}
	~TgApiUnreadScope() {
		tg_api_unread_frame_free(_frame);
	}
	TgApiUnreadScope(const TgApiUnreadScope &) = delete;
	TgApiUnreadAction next() {
		TgApiUnreadAction a{};
		tgApiUnreadCheck(tg_api_unread_next(_owner.get(), _frame, &a) ==
		                 TG_API_UNREAD_OK);
		return a;
	}
	void resume(const TgApiUnreadResponse &r) {
		tgApiUnreadCheck(tg_api_unread_resume(_owner.get(), _frame, &r) ==
		                 TG_API_UNREAD_OK);
	}

  private:
	std::shared_ptr<TgApiUnread> _owner;
	TgApiUnreadFrame *_frame;
};
