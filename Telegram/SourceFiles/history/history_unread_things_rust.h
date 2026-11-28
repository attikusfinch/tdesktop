/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * history/history_unread_things.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#pragma once
#include "history/history_unread_things_list_ffi.h"
#include "history/history_unread_things_flow_ffi.h"
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

template <typename Id> int64_t tgUnreadWord(Id value) {
	if constexpr (requires { value.bare; }) {
		static_assert(sizeof(Id) == sizeof(int64_t) && alignof(Id) == alignof(int64_t));
		static_assert(std::is_standard_layout_v<Id> && std::is_trivially_copyable_v<Id>);
		return value.bare;
	} else {
		return static_cast<int64_t>(value);
	}
}
template <typename Id> Id tgUnreadId(int64_t value) {
	return Id(value);
}

class TgUnreadListOwner final {
  public:
	TgUnreadListOwner() noexcept : _handle(tg_unread_list_new()) {
		Assert(_handle != nullptr);
	}
	TgUnreadListOwner(const TgUnreadListOwner &other)
	    : _handle(tg_unread_list_clone(other._handle)) {
		Assert(_handle != nullptr);
	}
	TgUnreadListOwner(TgUnreadListOwner &&other) noexcept
	    : _handle(tg_unread_list_take(other._handle)) {
		Assert(_handle != nullptr);
	}
	TgUnreadListOwner &operator=(const TgUnreadListOwner &other) {
		if (this != &other) {
			const auto next = tg_unread_list_clone(other._handle);
			Assert(next != nullptr);
			tg_unread_list_free(_handle);
			_handle = next;
		}
		return *this;
	}
	TgUnreadListOwner &operator=(TgUnreadListOwner &&other) noexcept {
		if (this != &other) {
			const auto next = tg_unread_list_take(other._handle);
			Assert(next != nullptr);
			tg_unread_list_free(_handle);
			_handle = next;
		}
		return *this;
	}
	~TgUnreadListOwner() {
		tg_unread_list_free(_handle);
	}
	TgUnreadThingsList *handle() const {
		return _handle;
	}
	static TgUnreadThingsView query(const TgUnreadThingsList *list, bool known,
	                                int fallback) {
		auto out = TgUnreadThingsView();
		const auto status = tg_unread_list_query(list, known, fallback, &out);
		Assert(status == TG_U_LIST_OK);
		return out;
	}
	TgUnreadThingsView query(int fallback = -1) const {
		return query(_handle, false, fallback);
	}
	void setCount(int value) {
		const auto s = tg_unread_list_set_count(_handle, value);
		Assert(s == TG_U_LIST_OK);
	}
	void insert(int64_t id) {
		const auto s = tg_unread_list_insert(_handle, id);
		Assert(s == TG_U_LIST_OK);
	}
	void erase(int64_t id) {
		const auto s = tg_unread_list_erase(_handle, id);
		Assert(s == TG_U_LIST_OK);
	}
	void clear() {
		const auto s = tg_unread_list_clear(_handle);
		Assert(s == TG_U_LIST_OK);
	}
	bool contains(int64_t id) const {
		const auto s = tg_unread_list_contains(_handle, id);
		Assert(s != TG_U_LIST_INVALID);
		return s != 0;
	}

  private:
	TgUnreadThingsList *_handle;
};

class TgUnreadFlowScope final {
  public:
	explicit TgUnreadFlowScope(const TgUnreadFlowCommand &command)
	    : _frame(tg_unread_flow_new(&command)) {
		Assert(_frame != nullptr);
	}
	TgUnreadFlowScope(const TgUnreadFlowScope &) = delete;
	~TgUnreadFlowScope() {
		tg_unread_flow_free(_frame);
	}
	TgUnreadFlowAction next() {
		auto a = TgUnreadFlowAction();
		const auto s = tg_unread_flow_next(_frame, &a);
		Assert(s == TG_U_FLOW_OK);
		return a;
	}
	void resume(const TgUnreadFlowResponse &r) {
		const auto s = tg_unread_flow_resume(_frame, &r);
		Assert(s == TG_U_FLOW_OK);
	}

  private:
	TgUnreadFlow *_frame;
};
