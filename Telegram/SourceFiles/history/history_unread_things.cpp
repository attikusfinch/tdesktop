/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/history_unread_things.h"

#include "data/data_saved_sublist.h"
#include "data/data_session.h"
#include "data/data_changes.h"
#include "data/data_channel.h"
#include "data/data_forum_topic.h"
#include "data/data_chat_filters.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "apiwrap.h"

namespace HistoryUnreadThings {
namespace {

static_assert(int(Type::Mentions) == TG_U_FLOW_MENTIONS);
static_assert(int(Type::Reactions) == TG_U_FLOW_REACTIONS);
static_assert(int(Type::PollVotes) == TG_U_FLOW_POLL_VOTES);

template <typename Update> [[nodiscard]] typename Update::Flag UpdateFlag(Type type) {
	using Flag = typename Update::Flag;
	switch (type) {
	case Type::Mentions:
		return Flag::UnreadMentions;
	case Type::Reactions:
		return Flag::UnreadReactions;
	case Type::PollVotes:
		return Flag::UnreadPollVotes;
	}
	Unexpected("Type in HistoryUnreadThings::UpdateFlag.");
}

[[nodiscard]] Data::HistoryUpdate::Flag HistoryUpdateFlag(Type type) {
	return UpdateFlag<Data::HistoryUpdate>(type);
}

[[nodiscard]] Data::TopicUpdate::Flag TopicUpdateFlag(Type type) {
	return UpdateFlag<Data::TopicUpdate>(type);
}

[[nodiscard]] Data::SublistUpdate::Flag SublistUpdateFlag(Type type) {
	Expects(type == Type::Reactions || type == Type::PollVotes);

	if (type == Type::PollVotes) {
		return Data::SublistUpdate::Flag::UnreadPollVotes;
	}
	return Data::SublistUpdate::Flag::UnreadReactions;
}

} // namespace

List::List() noexcept = default;
List::List(const List &other) = default;
List::List(List &&other) noexcept = default;
List &List::operator=(const List &other) {
	if (this != &other) {
		_state = other._state;
		_messages = other._messages;
	}
	return *this;
}

List &List::operator=(List &&other) noexcept {
	if (this != &other) {
		_state = std::move(other._state);
		_messages = std::move(other._messages);
	}
	return *this;
}

bool Proxy::driveUnread(
    TgUnreadFlowCommand command,
    std::function<TgUnreadFlowResponse(const TgUnreadFlowAction &)> external) {
	command.thing = uint8_t(_type);
	command.known = _known;
	auto scope = TgUnreadFlowScope(command);
	for (;;) {
		const auto a = scope.next();
		if (a.kind == TG_U_FLOW_COMPLETE)
			return a.has_result && a.result;
		auto r = TgUnreadFlowResponse();
		r.kind = TG_U_FLOW_UNIT;
		if (a.kind == TG_U_FLOW_QUERY) {
			switch (a.query) {
			case TG_U_FLOW_DATA:
				r.kind = TG_U_FLOW_BOOL;
				r.boolean = bool(_data);
				break;
			case TG_U_FLOW_LIST: {
				const auto &l = resolveList();
				r.kind = TG_U_FLOW_LIST_INFO;
				r.count = l.count();
				r.loaded = l.loadedCount();
				r.max = tgUnreadWord(l.maxLoaded());
			} break;
			case TG_U_FLOW_COUNTS:
				r.kind = TG_U_FLOW_COUNT_TRIPLE;
				r.counts[0] = _data->mentions.count();
				r.counts[1] = _data->reactions.count();
				r.counts[2] = _data->pollVotes.count();
				break;
			case TG_U_FLOW_CAPTURED_COUNT:
				r.kind = TG_U_FLOW_COUNT;
				r.count = ConstProxy::count();
				break;
			case TG_U_FLOW_IN_CHAT_LIST:
				r.kind = TG_U_FLOW_BOOL;
				r.boolean = _thread->inChatList();
				break;
			case TG_U_FLOW_BROADCAST: {
				r.kind = TG_U_FLOW_BOOL;
				if (const auto history = _thread->asHistory())
					r.boolean = history->peer->isBroadcast();
			} break;
			case TG_U_FLOW_CONTAINS:
				r.kind = TG_U_FLOW_BOOL;
				r.boolean = resolveList().contains(tgUnreadId<MsgId>(a.id));
				break;
			default:
				Assert(bool(external));
				r = external(a);
				break;
			}
		} else {
			switch (a.kind) {
			case TG_U_FLOW_SET_KNOWN:
				_thread->setUnreadThingsKnown();
				break;
			case TG_U_FLOW_CREATE_ALL:
				Assert(bool(a.known) == _known);
				createData();
				break;
			case TG_U_FLOW_DROP_ALL:
				_data = nullptr;
				break;
			case TG_U_FLOW_CLEAR_LIST:
				resolveList().clear();
				break;
			case TG_U_FLOW_SET_LIST_COUNT:
				resolveList().setCount(a.count);
				break;
			case TG_U_FLOW_INSERT:
				resolveList().insert(tgUnreadId<MsgId>(a.id));
				break;
			case TG_U_FLOW_ERASE_ID:
				resolveList().erase(tgUnreadId<MsgId>(a.id));
				break;
			case TG_U_FLOW_LOG_CLAMP:
				LOG(("API Warning: "
				     "real count is greater than received unread count"));
				break;
			case TG_U_FLOW_HAS_CHANGED:
				if (_type == Type::Mentions)
					_thread->hasUnreadMentionChanged(bool(a.result));
				else if (_type == Type::Reactions)
					_thread->hasUnreadReactionChanged(bool(a.result));
				else
					_thread->hasUnreadPollVoteChanged(bool(a.result));
				break;
			case TG_U_FLOW_NOTIFY:
				notifyUpdated();
				break;
			default:
				Assert(bool(external));
				r = external(a);
				break;
			}
		}
		scope.resume(r);
	}
}
void Proxy::setCount(int count) {
	auto c = TgUnreadFlowCommand();
	c.kind = TG_U_FLOW_SET_COUNT;
	c.value = count;
	driveUnread(c);
}

bool Proxy::add(MsgId msgId, AddType type) {
	auto c = TgUnreadFlowCommand();
	c.kind = TG_U_FLOW_ADD;
	c.id = tgUnreadWord(msgId);
	c.flag = type == AddType::New;
	return driveUnread(c);
}

void Proxy::erase(MsgId msgId) {
	auto c = TgUnreadFlowCommand();
	c.kind = TG_U_FLOW_ERASE;
	c.id = tgUnreadWord(msgId);
	driveUnread(c);
}

void Proxy::clear() {
	auto c = TgUnreadFlowCommand();
	c.kind = TG_U_FLOW_CLEAR;
	driveUnread(c);
}

void Proxy::addSlice(const MTPmessages_Messages &slice, int alreadyLoaded) {
	History *history = nullptr;
	decltype(&std::declval<History &>().owner()) owner = nullptr;
	std::optional<decltype(base::make_weak(_thread))> weak;
	QVector<MTPMessage> messages;
	HistoryItem *item = nullptr;
	auto c = TgUnreadFlowCommand();
	c.kind = TG_U_FLOW_ADD_SLICE;
	c.value = alreadyLoaded;
	driveUnread(c, [&](const TgUnreadFlowAction &a) {
		auto r = TgUnreadFlowResponse();
		r.kind = TG_U_FLOW_UNIT;
		if (a.kind == TG_U_FLOW_BIND_SLICE) {
			history = _thread->owningHistory();
			owner = &history->owner();
			weak.emplace(base::make_weak(_thread));
		} else if (a.kind == TG_U_FLOW_QUERY && a.query == TG_U_FLOW_SLICE_COUNT) {
			r.kind = TG_U_FLOW_COUNT;
			r.count = slice.match(
			    [&](const MTPDmessages_messagesNotModified &) {
				    LOG(("API Error: received messages.messagesNotModified! "
				         "(Proxy::addSlice)"));
				    return 0;
			    },
			    [&](const MTPDmessages_messages &data) {
				    history->peer->processTopics(data.vtopics());
				    return int(data.vmessages().v.size());
			    },
			    [&](const MTPDmessages_messagesSlice &data) {
				    history->peer->processTopics(data.vtopics());
				    return data.vcount().v;
			    },
			    [&](const MTPDmessages_channelMessages &data) {
				    if (const auto channel = history->peer->asChannel()) {
					    channel->ptsReceived(data.vpts().v);
				    } else {
					    LOG(("API Error: received messages.channelMessages when "
					         "no channel was passed! (Proxy::addSlice)"));
				    }
				    history->peer->processTopics(data.vtopics());
				    return data.vcount().v;
			    });

		} else if (a.kind == TG_U_FLOW_QUERY && a.query == TG_U_FLOW_SLICE_MESSAGES) {
			messages = slice.match(
			    [&](const MTPDmessages_messagesNotModified &) {
				    LOG(("API Error: received messages.messagesNotModified! "
				         "(Proxy::addSlice)"));
				    return QVector<MTPMessage>();
			    },
			    [&](const auto &data) {
				    owner->processUsers(data.vusers());
				    owner->processChats(data.vchats());
				    return data.vmessages().v;
			    });
			r.kind = TG_U_FLOW_LENGTH;
			r.length = messages.size();
		} else if (a.kind == TG_U_FLOW_QUERY && a.query == TG_U_FLOW_ALIVE) {
			r.kind = TG_U_FLOW_BOOL;
			r.boolean = bool(*weak);
		} else if (a.kind == TG_U_FLOW_ADD_MESSAGE) {
			Assert(a.index < size_t(messages.size()));
			const auto &message =
			    std::as_const(messages)[decltype(messages.size())(a.index)];
			item = history->addNewMessage(IdFromMessage(message), message, MessageFlags(),
			                              NewMessageType::Existing);
		} else if (a.kind == TG_U_FLOW_SET_POLL_VOTE) {
			item->setHasUnreadPollVote();
		} else if (a.kind == TG_U_FLOW_QUERY && a.query == TG_U_FLOW_ITEM_MATCHES) {
			r.kind = TG_U_FLOW_BOOL;
			switch (_type) {
			case Type::Mentions:
				r.boolean = item->isUnreadMention();
				break;
			case Type::Reactions:
				r.boolean = item->hasUnreadReaction();
				break;
			case Type::PollVotes:
				r.boolean = item->hasUnreadPollVote();
				break;
			}
		} else if (a.kind == TG_U_FLOW_INSERT_CURRENT) {
			resolveList().insert(item->id);
		} else {
			Unexpected("Unread slice action");
		}
		return r;
	});
}

void Proxy::checkAdd(MsgId msgId, bool resolved) {
	Expects(_type == Type::Reactions || _type == Type::PollVotes);
	History *history = nullptr;
	std::optional<decltype(std::declval<History &>().peer)> peer;
	HistoryItem *item = nullptr;
	auto c = TgUnreadFlowCommand();
	c.kind = TG_U_FLOW_CHECK_ADD;
	c.id = tgUnreadWord(msgId);
	c.flag = resolved;
	driveUnread(c, [&](const TgUnreadFlowAction &a) {
		auto r = TgUnreadFlowResponse();
		r.kind = TG_U_FLOW_UNIT;
		if (a.kind == TG_U_FLOW_QUERY && a.query == TG_U_FLOW_LOOKUP) {
			history = _thread->owningHistory();
			peer.emplace(history->peer);
			item = (*peer)->owner().message(*peer, tgUnreadId<MsgId>(a.id));
			r.kind = TG_U_FLOW_BOOL;
			r.boolean = item != nullptr;
		} else if (a.kind == TG_U_FLOW_QUERY && a.query == TG_U_FLOW_ITEM_MATCHES) {
			r.kind = TG_U_FLOW_BOOL;
			r.boolean = (_type == Type::Reactions) ? item->hasUnreadReaction()
			                                       : item->hasUnreadPollVote();
		} else if (a.kind == TG_U_FLOW_ADD_TO_UNREAD) {
			item->addToUnreadThings(AddType::Existing);
		} else if (a.kind == TG_U_FLOW_REQUEST_MESSAGE) {
			const auto id = tgUnreadId<MsgId>(a.id);
			const auto type = _type;
			(*peer)->session().api().requestMessageData(*peer, id, [=] {
				if (type == Type::Reactions)
					history->unreadReactions().checkAdd(id, true);
				else
					history->unreadPollVotes().checkAdd(id, true);
			});
		} else {
			Unexpected("Unread check action");
		}
		return r;
	});
}

void Proxy::notifyUpdated() {
	if (const auto history = _thread->asHistory()) {
		history->session().changes().historyUpdated(history, HistoryUpdateFlag(_type));
	} else if (const auto topic = _thread->asTopic()) {
		topic->session().changes().topicUpdated(topic, TopicUpdateFlag(_type));
	} else if (const auto sublist = _thread->asSublist()) {
		sublist->session().changes().sublistUpdated(sublist, SublistUpdateFlag(_type));
	}
}

void Proxy::createData() {
	_data = std::make_unique<All>();
	if (_known) {
		_data->mentions.setCount(0);
		_data->reactions.setCount(0);
		_data->pollVotes.setCount(0);
	}
}

List &Proxy::resolveList() {
	Expects(_data != nullptr);

	switch (_type) {
	case Type::Mentions:
		return _data->mentions;
	case Type::Reactions:
		return _data->reactions;
	case Type::PollVotes:
		return _data->pollVotes;
	}
	Unexpected("Unread things type in Proxy::resolveList.");
}

} // namespace HistoryUnreadThings
