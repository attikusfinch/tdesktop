/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "history/history_unread_things_rust.h"

class History;

namespace Data {
class Thread;
} // namespace Data

namespace HistoryUnreadThings {

enum class AddType {
	New,
	Existing,
};

enum class Type {
	Mentions,
	Reactions,
	PollVotes,
};

class List final {
public:
	List() noexcept;
	List(const List &);
	List(List &&) noexcept;
	List &operator=(const List &);
	List &operator=(List &&) noexcept;
	[[nodiscard]] int loadedCount() const {
		return _state.query().loaded;
	}
	[[nodiscard]] MsgId minLoaded() const {
		return tgUnreadId<MsgId>(_state.query().min);
	}
	[[nodiscard]] MsgId maxLoaded() const {
		return tgUnreadId<MsgId>(_state.query().max);
	}
	[[nodiscard]] int count(int fallback = -1) const {
		return _state.query(fallback).count;
	}
	[[nodiscard]] bool has() const {
		return _state.query().has != 0;
	}
	[[nodiscard]] bool contains(MsgId id) const {
		return _state.contains(tgUnreadWord(id));
	}
	[[nodiscard]] const base::flat_set<MsgId> &ids() const {
		return _messages;
	}
	void setCount(int count) {
		_state.setCount(count);
	}
	void insert(MsgId id) {
		_state.insert(tgUnreadWord(id));
		_messages.insert(id);
	}
	void erase(MsgId id) {
		_state.erase(tgUnreadWord(id));
		_messages.remove(id);
	}
	void clear() {
		_state.clear();
		_messages.clear();
	}
private:
	friend class ConstProxy;
	TgUnreadListOwner _state;
	// Keep the native borrowed ID view synchronized before returning.
	base::flat_set<MsgId> _messages;
};

struct All {
	List mentions;
	List reactions;
	List pollVotes;
};

class ConstProxy {
public:
	ConstProxy(const List *list, bool known) : _list(list), _known(known) {
	}
	ConstProxy(const ConstProxy &) = delete;
	ConstProxy &operator=(const ConstProxy &) = delete;

	[[nodiscard]] int loadedCount() const {
		return view().loaded;
	}
	[[nodiscard]] MsgId minLoaded() const {
		return tgUnreadId<MsgId>(view().min);
	}
	[[nodiscard]] MsgId maxLoaded() const {
		return tgUnreadId<MsgId>(view().max);
	}
	[[nodiscard]] int count(int notKnownValue = -1) const {
		return view(notKnownValue).count;
	}
	[[nodiscard]] bool has() const {
		return view().has != 0;
	}

private:
	TgUnreadThingsView view(int fallback = -1) const {
		return TgUnreadListOwner::query(
			_list ? _list->_state.handle() : nullptr,
			_known,
			fallback);
	}
	const List *_list = nullptr;
	const bool _known = false;

};

class Proxy final : public ConstProxy {
public:
	Proxy(
		not_null<Data::Thread*> thread,
		std::unique_ptr<All> &data,
		Type type,
		bool known)
	: ConstProxy(
		(!data
			? nullptr
			: (type == Type::Mentions)
			? &data->mentions
			: (type == Type::Reactions)
			? &data->reactions
			: &data->pollVotes),
		known)
	, _thread(thread)
	, _data(data)
	, _type(type)
	, _known(known) {
	}

	void setCount(int count);
	bool add(MsgId msgId, AddType type);
	void erase(MsgId msgId);
	void clear();

	void addSlice(const MTPmessages_Messages &slice, int alreadyLoaded);

	void checkAdd(MsgId msgId, bool resolved = false);

private:
	bool driveUnread(
		TgUnreadFlowCommand command,
		std::function<TgUnreadFlowResponse(const TgUnreadFlowAction &)> external = {});
	void createData();
	void notifyUpdated();
	[[nodiscard]] List &resolveList();

	const not_null<Data::Thread*> _thread;
	std::unique_ptr<All> &_data;
	Type _type = Type::Mentions;
	bool _known = false;

};

} // namespace HistoryUnreadThings
