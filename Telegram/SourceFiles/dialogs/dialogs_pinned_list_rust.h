/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * dialogs/dialogs_pinned_list.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
#pragma once
#include "dialogs/dialogs_pinned_list_ffi.h"
#include "dialogs/dialogs_key.h"
#include <algorithm>
#include <bit>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <type_traits>
#include <utility>
#include <vector>

namespace Dialogs::details {
static_assert(std::is_trivially_destructible_v<Key>);
template <typename Peer> uint64_t pinnedPeerBits(Peer value) {
	if constexpr (requires { value.value; })
		return uint64_t(value.value);
	else
		return uint64_t(value);
}
template <typename Peer> Peer pinnedPeerFromBits(uint64_t value) {
	if constexpr (std::is_integral_v<Peer>)
		return Peer(value);
	else {
		auto result = Peer();
		result.value = value;
		return result;
	}
}
inline int32_t pinnedSigned(uint64_t value) {
	return std::bit_cast<int32_t>(uint32_t(value));
}

class PinnedOwner final {
  public:
	PinnedOwner(FilterId filter, int limit) : _handle(tg_pinned_new(filter, limit)) {
		Assert(_handle != nullptr);
	}
	PinnedOwner(const PinnedOwner &other)
	    : _handle(tg_pinned_clone(other._handle)), _byEntry(other._byEntry),
	      _byToken(other._byToken), _next(other._next) {
		Assert(_handle != nullptr);
	}
	PinnedOwner &operator=(const PinnedOwner &) = delete;
	~PinnedOwner() {
		tg_pinned_free(_handle);
	}
	TgPinnedInfo info() const {
		auto out = TgPinnedInfo();
		const auto status = tg_pinned_info(_handle, &out);
		Assert(status == 0);
		return out;
	}
	TgPinnedKey bind(Key key) {
		const auto entry = static_cast<Entry *>(key.entry());
		auto found = _byEntry.find(entry);
		if (found == _byEntry.end()) {
			Assert(_next != std::numeric_limits<uint64_t>::max());
			const auto id = _next++;
			found = _byEntry.emplace(entry, id).first;
			_byToken.emplace(id, key);
		}
		// Key::history is an immutable native type projection, not storage policy.
		return {found->second, key.history() ? found->second : uint64_t(0)};
	}
	Key key(uint64_t token) const {
		const auto i = _byToken.find(token);
		Assert(i != _byToken.end());
		return i->second;
	}
	void assignView(TgPinnedInfo configuration, const std::vector<Key> &view) {
		auto translated = std::vector<TgPinnedKey>();
		translated.reserve(view.size());
		for (const auto value : view)
			translated.push_back(bind(value));
		const auto status =
		    tg_pinned_assign(_handle, configuration.filter, configuration.limit,
		                     translated.data(), translated.size());
		Assert(status == 0);
	}
	void clearAfterMove() {
		const auto status = tg_pinned_clear_after_move(_handle);
		Assert(status == 0);
	}
	void collect(const std::vector<Key> &view) {
		if (_depth)
			return;
		const auto snapshot = info();
		auto copied = std::vector<TgPinnedKey>(snapshot.length);
		size_t written = 0;
		const auto status =
		    tg_pinned_copy(_handle, copied.data(), copied.size(), &written);
		Assert(status == 0 && written == copied.size() && copied.size() == view.size());
		auto retained = std::set<uint64_t>();
		for (auto i = size_t(0); i != copied.size(); ++i) {
			Assert(key(copied[i].id) == view[i]);
			retained.insert(copied[i].id);
		}
		for (auto i = _byToken.begin(); i != _byToken.end();) {
			if (!retained.contains(i->first)) {
				_byEntry.erase(static_cast<Entry *>(i->second.entry()));
				i = _byToken.erase(i);
			} else
				++i;
		}
	}
	class Scope final {
	  public:
		Scope(PinnedOwner &owner, std::vector<Key> &view, const TgPinnedCommand &command)
		    : _owner(owner), _view(view),
		      _frame(tg_pinned_frame_new(owner._handle, &command)) {
			Assert(_frame != nullptr);
			++_owner._depth;
		}
		Scope(const Scope &) = delete;
		~Scope() {
			tg_pinned_frame_free(_frame);
			--_owner._depth;
			_owner.collect(_view);
		}
		TgPinnedAction next() {
			auto action = TgPinnedAction();
			const auto status = tg_pinned_next(_owner._handle, _frame, &action);
			Assert(status == 0);
			return action;
		}
		void resume(const TgPinnedResponse &response) {
			const auto status = tg_pinned_resume(_owner._handle, _frame, &response);
			Assert(status == 0);
		}
		void edit(const TgPinnedAction &action) {
			switch (action.subkind) {
			case TG_PIN_PUSH:
				_view.push_back(_owner.key(action.key.id));
				break;
			case TG_PIN_ERASE:
				Assert(action.first < _view.size());
				_view.erase(_view.begin() + ptrdiff_t(action.first));
				break;
			case TG_PIN_ROTATE:
				Assert(action.first < _view.size());
				std::rotate(_view.begin(), _view.begin() + ptrdiff_t(action.first),
				            _view.begin() + ptrdiff_t(action.first + 1));
				break;
			case TG_PIN_SWAP:
				Assert(action.first < _view.size() && action.second < _view.size());
				std::swap(_view[action.first], _view[action.second]);
				break;
			case TG_PIN_TAKE:
				_old = std::exchange(_view, std::vector<Key>());
				break;
			case TG_PIN_RESERVE:
				_view.reserve(action.first);
				break;
			default:
				Unexpected("Unknown pinned vector edit");
			}
		}

	  private:
		PinnedOwner &_owner;
		std::vector<Key> &_view;
		TgPinnedFrame *_frame;
		std::vector<Key> _old;
	};

  private:
	TgPinnedList *_handle;
	std::map<Entry *, uint64_t> _byEntry;
	std::map<uint64_t, Key> _byToken;
	uint64_t _next = 1;
	size_t _depth = 0;
};
} // namespace Dialogs::details
