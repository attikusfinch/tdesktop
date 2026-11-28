/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_unread_things.h"

#include "data/data_peer.h"
#include "data/data_channel.h"
#include "data/data_forum_topic.h"
#include "data/data_saved_sublist.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_unread_things.h"
#include "apiwrap.h"

namespace Api {
UnreadThings::UnreadThings(not_null<ApiWrap *> api) : _api(api) {}

namespace {
uint8_t PeerBits(Data::Thread *thread) {
	const auto peer = thread ? thread->peer().get() : nullptr;
	if (!peer)
		return 0;
	return static_cast<uint8_t>(TG_API_UNREAD_PEER_EXISTS |
	                            (peer->isUser() ? TG_API_UNREAD_PEER_USER : 0) |
	                            (peer->isChat() ? TG_API_UNREAD_PEER_CHAT : 0) |
	                            (peer->isMegagroup() ? TG_API_UNREAD_PEER_MEGAGROUP : 0) |
	                            (peer->isMonoforum() ? TG_API_UNREAD_PEER_MONOFORUM : 0));
}
bool Tracks(uint8_t kind, Data::Thread *thread) {
	uint8_t result = 0;
	tgApiUnreadCheck(tg_api_unread_tracks(kind, PeerBits(thread), &result) ==
	                 TG_API_UNREAD_OK);
	return result != 0;
}
auto Proxy(Data::Thread *thread, uint8_t kind) {
	switch (kind) {
	case TG_API_UNREAD_MENTIONS:
		return thread->unreadMentions();
	case TG_API_UNREAD_REACTIONS:
		return thread->unreadReactions();
	case TG_API_UNREAD_POLLS:
		return thread->unreadPollVotes();
	default:
		std::abort();
	}
}
TgApiUnreadCommand Command(uint8_t command, Data::Thread *thread = nullptr,
                           uint8_t kind = 0, int loaded = 0, bool success = false) {
	TgApiUnreadCommand c{};
	c.command = command;
	c.thread = reinterpret_cast<uintptr_t>(thread);
	c.kind = kind;
	c.loaded = loaded;
	c.success = success;
	return c;
}
} // namespace

bool UnreadThings::trackMentions(Data::Thread *t) const {
	return Tracks(TG_API_UNREAD_MENTIONS, t);
}
bool UnreadThings::trackReactions(Data::Thread *t) const {
	return Tracks(TG_API_UNREAD_REACTIONS, t);
}
bool UnreadThings::trackPollVotes(Data::Thread *t) const {
	return Tracks(TG_API_UNREAD_POLLS, t);
}
void UnreadThings::preloadEnough(Data::Thread *t) {
	if (t)
		drive(Command(TG_API_UNREAD_PRELOAD_ALL, t), t);
}
void UnreadThings::cancelRequests(not_null<Data::Thread *> t) {
	drive(Command(TG_API_UNREAD_CANCEL, t.get()), t.get());
}
void UnreadThings::mediaAndMentionsRead(const base::flat_set<MsgId> &ids,
                                        ChannelData *channel) {
	drive(Command(TG_API_UNREAD_MEDIA_READ), nullptr, nullptr, &ids, channel);
}
void UnreadThings::preloadEnoughMentions(not_null<Data::Thread *> t) {
	drive(Command(TG_API_UNREAD_PRELOAD_KIND, t.get(), TG_API_UNREAD_MENTIONS), t.get());
}
void UnreadThings::requestMentions(not_null<Data::Thread *> t, int loaded) {
	drive(Command(TG_API_UNREAD_REQUEST, t.get(), TG_API_UNREAD_MENTIONS, loaded),
	      t.get());
}
void UnreadThings::preloadEnoughReactions(not_null<Data::Thread *> t) {
	drive(Command(TG_API_UNREAD_PRELOAD_KIND, t.get(), TG_API_UNREAD_REACTIONS), t.get());
}
void UnreadThings::requestReactions(not_null<Data::Thread *> t, int loaded) {
	drive(Command(TG_API_UNREAD_REQUEST, t.get(), TG_API_UNREAD_REACTIONS, loaded),
	      t.get());
}
void UnreadThings::preloadEnoughPollVotes(not_null<Data::Thread *> t) {
	drive(Command(TG_API_UNREAD_PRELOAD_KIND, t.get(), TG_API_UNREAD_POLLS), t.get());
}
void UnreadThings::requestPollVotes(not_null<Data::Thread *> t, int loaded) {
	drive(Command(TG_API_UNREAD_REQUEST, t.get(), TG_API_UNREAD_POLLS, loaded), t.get());
}

void UnreadThings::drive(TgApiUnreadCommand command, Data::Thread *thread,
                         const void *result, const base::flat_set<MsgId> *ids,
                         ChannelData *channel) {
	TgApiUnreadScope scope(_owner, command);
	auto it = ids ? ids->begin() : base::flat_set<MsgId>::const_iterator();
	bool first = true;
	HistoryItem *item = nullptr;
	for (;;) {
		const auto a = scope.next();
		if (a.action == TG_API_UNREAD_COMPLETE)
			return;
		TgApiUnreadResponse r{};
		r.response = TG_API_UNREAD_UNIT;
		switch (a.action) {
		case TG_API_UNREAD_READ_PEER:
			r.response = TG_API_UNREAD_PEER_REPLY;
			r.peer_bits = PeerBits(thread);
			break;
		case TG_API_UNREAD_READ_COUNTS: {
			auto proxy = Proxy(thread, a.kind);
			r.response = TG_API_UNREAD_COUNTS_REPLY;
			r.count = proxy.count();
			r.loaded = proxy.loadedCount();
			break;
		}
		case TG_API_UNREAD_READ_SUBLIST:
			r.response = TG_API_UNREAD_SUBLIST_REPLY;
			r.flag = (thread->asSublist() != nullptr);
			break;
		case TG_API_UNREAD_READ_MAX:
			r.response = TG_API_UNREAD_MAX_REPLY;
			r.value = Proxy(thread, a.kind).maxLoaded().bare;
			break;
		case TG_API_UNREAD_SEND: {
			const auto loaded = a.loaded;
			const auto offsetId = MsgId(a.offset);
			const auto limit = a.limit, addOffset = a.add_offset;
			const auto maxId = 0, minId = 0;
			const auto history = thread->owningHistory();
			const auto sublist =
			    (a.kind == TG_API_UNREAD_REACTIONS) ? thread->asSublist() : nullptr;
			const auto topic = thread->asTopic();
			const auto done = [=](const MTPmessages_Messages &value) {
				drive(Command(TG_API_UNREAD_COMPLETION, thread, a.kind, loaded, true),
				      thread, &value);
			};
			const auto fail = [=] {
				drive(Command(TG_API_UNREAD_COMPLETION, thread, a.kind, loaded, false),
				      thread);
			};
			mtpRequestId id = 0;
			if (a.kind == TG_API_UNREAD_MENTIONS) {
				using Flag = MTPmessages_GetUnreadMentions::Flag;
				id = _api
				         ->request(MTPmessages_GetUnreadMentions(
				             MTP_flags(topic ? Flag::f_top_msg_id : Flag()),
				             history->peer->input(), MTP_int(topic ? topic->rootId() : 0),
				             MTP_int(offsetId), MTP_int(addOffset), MTP_int(limit),
				             MTP_int(maxId), MTP_int(minId)))
				         .done(done)
				         .fail(fail)
				         .send();
			} else if (a.kind == TG_API_UNREAD_REACTIONS) {
				using Flag = MTPmessages_GetUnreadReactions::Flag;
				id = _api
				         ->request(MTPmessages_GetUnreadReactions(
				             MTP_flags((topic ? Flag::f_top_msg_id : Flag()) |
				                       (sublist ? Flag::f_saved_peer_id : Flag())),
				             history->peer->input(), MTP_int(topic ? topic->rootId() : 0),
				             (sublist ? sublist->sublistPeer()->input() : MTPInputPeer()),
				             MTP_int(offsetId), MTP_int(addOffset), MTP_int(limit),
				             MTP_int(maxId), MTP_int(minId)))
				         .done(done)
				         .fail(fail)
				         .send();
			} else {
				tgApiUnreadCheck(a.kind == TG_API_UNREAD_POLLS);
				using Flag = MTPmessages_GetUnreadPollVotes::Flag;
				id = _api
				         ->request(MTPmessages_GetUnreadPollVotes(
				             MTP_flags(topic ? Flag::f_top_msg_id : Flag()),
				             history->peer->input(), MTP_int(topic ? topic->rootId() : 0),
				             MTP_int(offsetId), MTP_int(addOffset), MTP_int(limit),
				             MTP_int(maxId), MTP_int(minId)))
				         .done(done)
				         .fail(fail)
				         .send();
			}
			r.response = TG_API_UNREAD_SENT_REPLY;
			r.value = id;
			break;
		}
		case TG_API_UNREAD_APPLY_SLICE:
			tgApiUnreadCheck(result != nullptr);
			Proxy(thread, a.kind)
			    .addSlice(*static_cast<const MTPmessages_Messages *>(result), a.loaded);
			break;
		case TG_API_UNREAD_CANCEL_REQUEST:
			_api->request(mtpRequestId(a.value)).cancel();
			break;
		case TG_API_UNREAD_NEXT_MEDIA_ID:
			tgApiUnreadCheck(ids != nullptr);
			if (!first)
				++it;
			first = false;
			r.response = TG_API_UNREAD_MEDIA_ID_REPLY;
			r.flag = (it != ids->end());
			if (r.flag)
				r.value = it->bare;
			break;
		case TG_API_UNREAD_REQUEST_DATA: {
			const auto msgId = MsgId(a.value);
			_api->requestMessageData(channel, msgId, [=] {
				auto c = Command(TG_API_UNREAD_MEDIA_COMPLETION);
				c.message_id = msgId.bare;
				drive(c, nullptr, nullptr, nullptr, channel);
			});
			break;
		}
		case TG_API_UNREAD_LOOKUP_MESSAGE: {
			const auto msgId = MsgId(a.value);
			item = channel ? _api->session().data().message(channel->id, msgId)
			               : _api->session().data().nonChannelMessage(msgId);
			r.response = TG_API_UNREAD_FOUND_REPLY;
			r.flag = (item != nullptr);
			break;
		}
		case TG_API_UNREAD_READ_MENTIONS_ME:
			tgApiUnreadCheck(item != nullptr);
			r.response = TG_API_UNREAD_MENTIONS_ME_REPLY;
			r.flag = item->mentionsMe();
			break;
		case TG_API_UNREAD_MARK_MEDIA:
			tgApiUnreadCheck(item != nullptr);
			item->markMediaAndMentionRead();
			break;
		default:
			std::abort();
		}
		scope.resume(r);
	}
}
} // namespace Api
