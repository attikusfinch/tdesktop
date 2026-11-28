/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * storage/storage_shared_media.{h,cpp}, pinned e8b22f48.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#pragma once
#include "storage/tg_shared_media.h"
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <type_traits>
#include <utility>

inline void tgSharedCheck(bool ok) {
	if (!ok)
		std::abort();
}
template <typename T> uint64_t tgSharedPeer(T id) {
	if constexpr (requires { id.value; })
		return uint64_t(id.value);
	else
		return uint64_t(id.bare);
}
template <typename T> T tgSharedPeerFrom(uint64_t value) {
	T result{};
	if constexpr (requires { result.value; })
		result.value = value;
	else
		result.bare = value;
	return result;
}
template <typename T> uint32_t tgSharedMask(T value) {
	static_assert(sizeof(T) == sizeof(uint32_t) && std::is_trivially_copyable_v<T>);
	return std::bit_cast<uint32_t>(value);
}
class TgSharedOwner final {
  public:
	TgSharedOwner() : _value(retain(tg_shared_media_new())) {}
	TgSharedOwner(const TgSharedOwner &) = delete;
	TgSharedOwner &operator=(const TgSharedOwner &) = delete;
	TgSharedOwner(TgSharedOwner &&other)
	    : _value(retain(tg_shared_media_take(other.get()))) {}
	TgSharedOwner &operator=(TgSharedOwner &&other) {
		tgSharedCheck(tg_shared_media_move_into(get(), other.get()) == TG_SHARED_OK);
		return *this;
	}
	TgSharedMedia *get() const {
		return _value.get();
	}
	std::shared_ptr<TgSharedMedia> share() const {
		return _value;
	}

  private:
	static std::shared_ptr<TgSharedMedia> retain(TgSharedMedia *value) {
		tgSharedCheck(value);
		return {value, tg_shared_media_free};
	}
	// Keep only the Rust index allocation alive through an active continuation.
	// Native bank lifetime and source-invalidated references are not extended.
	std::shared_ptr<TgSharedMedia> _value;
};
class TgSharedScope final {
  public:
	TgSharedScope(const TgSharedOwner &owner, uint8_t command)
	    : _keep(owner.share()), _frame(tg_shared_media_frame_new(_keep.get(), command)) {
		tgSharedCheck(_frame);
	}
	~TgSharedScope() {
		tg_shared_media_frame_free(_frame);
	}
	TgSharedScope(const TgSharedScope &) = delete;
	TgSharedMediaAction next() {
		TgSharedMediaAction a{};
		tgSharedCheck(tg_shared_media_next(_keep.get(), _frame, &a) == TG_SHARED_OK);
		return a;
	}
	void resume(const TgSharedMediaResponse &r) {
		tgSharedCheck(tg_shared_media_resume(_keep.get(), _frame, &r) == TG_SHARED_OK);
	}
	void finish() {
		tg_shared_media_frame_free(std::exchange(_frame, nullptr));
	}

  private:
	std::shared_ptr<TgSharedMedia> _keep;
	TgSharedMediaFrame *_frame;
};
