/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/components/scheduled_messages.h"

#include "data/components/scheduled_messages_rust.h"

#include "api/api_hash.h"
#include "api/api_text_entities.h"
#include "apiwrap.h"
#include "base/unixtime.h"
#include "data/data_forum_topic.h"
#include "data/data_messages.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item_components.h"
#include "history/history_item_helpers.h"
#include "main/main_session.h"

namespace Data {
namespace {

constexpr auto kRequestTimeLimit = 60 * crl::time(1000);

[[nodiscard]] MsgId RemoteToLocalMsgId(MsgId id) {
	Expects(IsServerMsgId(id));

	return ScheduledRust::td_scheduled_convert_id(id.bare, ServerMaxMsgId.bare, 1);
}

[[nodiscard]] MsgId LocalToRemoteMsgId(MsgId id) {
	Expects(IsScheduledMsgId(id));

	return ScheduledRust::td_scheduled_convert_id(id.bare, ServerMaxMsgId.bare, 0);
}

[[nodiscard]] bool HasScheduledDate(not_null<HistoryItem*> item) {
	return (item->date() != Api::kScheduledUntilOnlineTimestamp)
		&& (item->date() > base::unixtime::now());
}

[[nodiscard]] MTPMessage PrepareMessage(const MTPMessage &message) {
	return message.match([&](const MTPDmessageEmpty &data) {
		return MTP_messageEmpty(
			data.vflags(),
			data.vid(),
			data.vpeer_id() ? *data.vpeer_id() : MTPPeer());
	}, [&](const MTPDmessageService &data) {
		return MTP_messageService(
			MTP_flags(data.vflags().v
				| MTPDmessageService::Flag(
					MTPDmessage::Flag::f_from_scheduled)),
			data.vid(),
			data.vfrom_id() ? *data.vfrom_id() : MTPPeer(),
			data.vpeer_id(),
			data.vsaved_peer_id() ? *data.vsaved_peer_id() : MTPPeer(),
			data.vreply_to() ? *data.vreply_to() : MTPMessageReplyHeader(),
			data.vdate(),
			data.vaction(),
			data.vreactions() ? *data.vreactions() : MTPMessageReactions(),
			MTP_int(data.vttl_period().value_or_empty()));
	}, [&](const MTPDmessage &data) {
		return MTP_message(
			MTP_flags(data.vflags().v | MTPDmessage::Flag::f_from_scheduled),
			data.vid(),
			data.vfrom_id() ? *data.vfrom_id() : MTPPeer(),
			MTPint(), // from_boosts_applied
			MTPstring(), // from_rank
			data.vpeer_id(),
			data.vsaved_peer_id() ? *data.vsaved_peer_id() : MTPPeer(),
			data.vfwd_from() ? *data.vfwd_from() : MTPMessageFwdHeader(),
			MTP_long(data.vvia_bot_id().value_or_empty()),
			MTP_long(data.vvia_business_bot_id().value_or_empty()),
			data.vguestchat_via_from() ? *data.vguestchat_via_from() : MTPPeer(),
			data.vreply_to() ? *data.vreply_to() : MTPMessageReplyHeader(),
			data.vdate(),
			data.vmessage(),
			data.vmedia() ? *data.vmedia() : MTPMessageMedia(),
			data.vreply_markup() ? *data.vreply_markup() : MTPReplyMarkup(),
			(data.ventities()
				? *data.ventities()
				: MTPVector<MTPMessageEntity>()),
			MTP_int(data.vviews().value_or_empty()),
			MTP_int(data.vforwards().value_or_empty()),
			data.vreplies() ? *data.vreplies() : MTPMessageReplies(),
			MTP_int(data.vedit_date().value_or_empty()),
			MTP_bytes(data.vpost_author().value_or_empty()),
			MTP_long(data.vgrouped_id().value_or_empty()),
			MTPMessageReactions(),
			MTPVector<MTPRestrictionReason>(),
			MTP_int(data.vttl_period().value_or_empty()),
			MTPint(), // quick_reply_shortcut_id
			MTP_long(data.veffect().value_or_empty()), // effect
			data.vfactcheck() ? *data.vfactcheck() : MTPFactCheck(),
			MTP_int(data.vreport_delivery_until_date().value_or_empty()),
			MTP_long(data.vpaid_message_stars().value_or_empty()),
			(data.vsuggested_post()
				? *data.vsuggested_post()
				: MTPSuggestedPost()),
			MTP_int(data.vschedule_repeat_period().value_or_empty()),
			MTP_string(qs(data.vsummary_from_language().value_or_empty())),
			(data.vrich_message()
				? *data.vrich_message()
				: MTPRichMessage()));
	});
}

} // namespace

bool IsScheduledMsgId(MsgId id) {
	return (id > ServerMaxMsgId) && (id < ScheduledMaxMsgId);
}

ScheduledMessages::ScheduledMessages(not_null<Main::Session*> session)
: _session(session)
, _clearTimer([=] { clearOldRequests(); }) {
	_session->data().itemRemoved(
	) | rpl::filter([](not_null<const HistoryItem*> item) {
		return item->isScheduled();
	}) | rpl::on_next([=](not_null<const HistoryItem*> item) {
		remove(item);
	}, _lifetime);
}

ScheduledMessages::~ScheduledMessages() {
	Expects(_data.empty());
	Expects(_requests.empty());
}

void ScheduledMessages::clear() {
	_lifetime.destroy();
	for (const auto &request : base::take(_requests)) {
		_session->api().request(request.second.requestId).cancel();
	}
	base::take(_data);
}

void ScheduledMessages::clearOldRequests() {
	const auto now = crl::now();
	while (true) {
		const auto i = ranges::find_if(_requests, [&](const auto &value) {
			const auto &request = value.second;
			return ScheduledRust::td_scheduled_request_due(
				request.requestId != 0,
				request.lastReceived,
				now,
				kRequestTimeLimit,
				1) != 0;
		});
		if (i == end(_requests)) {
			break;
		}
		_requests.erase(i);
	}
}

MsgId ScheduledMessages::localMessageId(MsgId remoteId) const {
	return RemoteToLocalMsgId(remoteId);
}

MsgId ScheduledMessages::lookupId(not_null<const HistoryItem*> item) const {
	Expects(item->isScheduled());
	Expects(!item->isSending());
	Expects(!item->hasFailed());

	return LocalToRemoteMsgId(item->id);
}

HistoryItem *ScheduledMessages::lookupItem(PeerId peer, MsgId msg) const {
	const auto history = _session->data().historyLoaded(peer);
	if (!history) {
		return nullptr;
	}

	const auto i = _data.find(history);
	if (i == end(_data)) {
		return nullptr;
	}

	const auto &items = i->second.items;
	const auto j = ranges::find_if(items, [&](auto &item) {
		return item->id == msg;
	});
	if (j == end(items)) {
		return nullptr;
	}
	return (*j).get();
}

HistoryItem *ScheduledMessages::lookupItem(FullMsgId itemId) const {
	return lookupItem(itemId.peer, itemId.msg);
}

int ScheduledMessages::count(not_null<History*> history) const {
	const auto i = _data.find(history);
	return (i != end(_data)) ? i->second.items.size() : 0;
}

bool ScheduledMessages::hasFor(not_null<Data::ForumTopic*> topic) const {
	const auto i = _data.find(topic->owningHistory());
	if (i == end(_data)) {
		return false;
	}
	return ranges::any_of(i->second.items, [&](const OwnedItem &item) {
		return item->topic() == topic;
	});
}

void ScheduledMessages::sendNowSimpleMessage(
		const MTPDupdateShortSentMessage &update,
		not_null<HistoryItem*> local) {
	Expects(local->isSending());
	Expects(local->isScheduled());

	if (HasScheduledDate(local)) {
		LOG(("Error: trying to put to history a new local message, "
			"that has scheduled date."));
		return;
	}

	// When the user sends a text message scheduled until online
	// while the recipient is already online, the server sends
	// updateShortSentMessage to the client and the client calls this method.
	// Since such messages can only be sent to recipients,
	// we know for sure that a message can't have fields such as the author,
	// views count, etc.

	const auto history = local->history();
	auto action = Api::SendAction(history);
	action.replyTo = local->replyTo();
	const auto replyHeader = NewMessageReplyHeader(action);
	const auto localFlags = NewMessageFlags(history->peer)
		& ~MessageFlag::BeingSent;
	const auto flags = MTPDmessage::Flag::f_entities
		| MTPDmessage::Flag::f_from_id
		| (action.replyTo
			? MTPDmessage::Flag::f_reply_to
			: MTPDmessage::Flag(0))
		| (update.vttl_period()
			? MTPDmessage::Flag::f_ttl_period
			: MTPDmessage::Flag(0))
		| ((localFlags & MessageFlag::Outgoing)
			? MTPDmessage::Flag::f_out
			: MTPDmessage::Flag(0))
		| (local->effectId()
			? MTPDmessage::Flag::f_effect
			: MTPDmessage::Flag(0));
	const auto views = 1;
	const auto forwards = 0;
	const auto sent = history->addNewMessage(
		update.vid().v,
		MTP_message(
			MTP_flags(flags),
			update.vid(),
			peerToMTP(local->from()->id),
			MTPint(), // from_boosts_applied
			MTPstring(), // from_rank
			peerToMTP(history->peer->id),
			MTPPeer(), // saved_peer_id
			MTPMessageFwdHeader(),
			MTPlong(), // via_bot_id
			MTPlong(), // via_business_bot_id
			MTPPeer(), // guestchat_via_from
			replyHeader,
			update.vdate(),
			MTP_string(local->originalText().text),
			MTP_messageMediaEmpty(),
			MTPReplyMarkup(),
			Api::EntitiesToMTP(
				&history->session(),
				local->originalText().entities),
			MTP_int(views),
			MTP_int(forwards),
			MTPMessageReplies(),
			MTPint(), // edit_date
			MTP_string(),
			MTPlong(),
			MTPMessageReactions(),
			MTPVector<MTPRestrictionReason>(),
			MTP_int(update.vttl_period().value_or_empty()),
			MTPint(), // quick_reply_shortcut_id
			MTP_long(local->effectId()), // effect
			MTPFactCheck(),
			MTPint(), // report_delivery_until_date
			MTPlong(), // paid_message_stars
			MTPSuggestedPost(),
			MTPint(), // schedule_repeat_period
			MTPstring(), // summary_from_language
			MTPRichMessage()),
		localFlags,
		NewMessageType::Unread);

	if (const auto page = local->richPage()) {
		sent->setRichPage(page);
		if (const auto full = local->fullRichPage()) {
			sent->setFullRichPage(full);
		}
		_session->data().requestItemTextRefresh(sent);
	}

	_session->data().destroyMessageWithCacheCleanup(local);
}

void ScheduledMessages::apply(const MTPDupdateNewScheduledMessage &update) {
	const auto &message = update.vmessage();
	const auto peer = PeerFromMessage(message);
	if (!peer) {
		return;
	}
	const auto history = _session->data().historyLoaded(peer);
	if (!history) {
		return;
	}
	_data.try_emplace(history);
	append(history, message);
	const auto i = _data.find(history);
	if (i != end(_data)) {
		sort(i->second);
	}
	_updates.fire_copy(history);
}

void ScheduledMessages::checkEntitiesAndUpdate(const MTPDmessage &data) {
	// When the user sends a message with a media scheduled until online
	// while the recipient is already online, or scheduled message
	// is already due and is sent immediately, the server sends
	// updateNewMessage or updateNewChannelMessage to the client
	// and the client calls this method.

	const auto peer = peerFromMTP(data.vpeer_id());
	const auto history = _session->data().historyLoaded(peer);
	if (!history) {
		return;
	}

	const auto id = MsgId(data.vid().v);
	const auto existing = lookupServerItem(history, id);
	if (existing && !HasScheduledDate(existing)
		&& refreshSentContent(history, id, existing, data)) {
		// Destroy a local message that should be in history.
		_session->data().requestItemTextRefresh(existing);
		if (lookupServerItem(history, id) == existing) {
			_session->data().destroyMessageWithCacheCleanup(existing);
		}
	}
}

void ScheduledMessages::apply(
		const MTPDupdateDeleteScheduledMessages &update) {
	const auto peer = peerFromMTP(update.vpeer());
	if (!peer) {
		return;
	}
	const auto history = _session->data().historyLoaded(peer);
	if (!history) {
		return;
	}
	if (!_data.contains(history)) {
		return;
	}
	const auto sent = update.vsent_messages();
	const auto &ids = update.vmessages().v;
	auto candidates = std::vector<std::pair<MsgId, HistoryItem*>>();
	candidates.reserve(ids.size());
	for (auto k = 0, count = int(ids.size()); k != count; ++k) {
		const auto id = MsgId(ids[k].v);
		if (const auto item = lookupServerItem(history, id)) {
			candidates.emplace_back(id, item);
			if (sent && k < sent->v.size()) {
				_session->data().sentFromScheduled({
					.item = item,
					.sentId = sent->v[k].v,
				});
			}
		}
	}
	auto items = std::vector<not_null<HistoryItem*>>();
	items.reserve(candidates.size());
	for (const auto &[id, identity] : candidates) {
		if (const auto item = lookupServerItem(history, id); item == identity) {
			items.push_back(item);
		}
	}
	_session->data().destroyMessagesWithCacheCleanup(items);
	_updates.fire_copy(history);
}

void ScheduledMessages::apply(
		const MTPDupdateMessageID &update,
		not_null<HistoryItem*> local) {
	const auto id = MsgId(update.vid().v);
	const auto history = local->history();
	const auto i = _data.find(history);
	if (i == end(_data) || !local->isSending()) {
		return;
	}
	auto &list = i->second;
	if (list.itemById.contains(id) || !IsServerMsgId(id)) {
		_session->data().destroyMessageWithCacheCleanup(local);
	} else {
		Assert(!list.itemById.contains(local->id));
		// setRealId publishes the ID change synchronously. A listener may
		// remove the item, so install the association before publishing it.
		list.itemById.emplace(id, local);
		local->setRealId(localMessageId(id));
	}
}

void ScheduledMessages::appendSending(not_null<HistoryItem*> item) {
	Expects(item->isSending());
	Expects(item->isScheduled());

	const auto history = item->history();
	auto &list = _data[history];
	list.items.emplace_back(item);
	sort(list);
	_updates.fire_copy(history);
}

void ScheduledMessages::removeSending(not_null<HistoryItem*> item) {
	Expects(item->isSending() || item->hasFailed());
	Expects(item->isScheduled());

	_session->data().destroyMessageWithCacheCleanup(item);
}

rpl::producer<> ScheduledMessages::updates(not_null<History*> history) {
	request(history);

	return _updates.events(
	) | rpl::filter([=](not_null<History*> value) {
		return (value == history);
	}) | rpl::to_empty;
}

Data::MessagesSlice ScheduledMessages::list(
		not_null<History*> history) const {
	auto result = Data::MessagesSlice();
	const auto i = _data.find(history);
	if (i == end(_data)) {
		const auto i = _requests.find(history);
		if (i == end(_requests)) {
			return result;
		}
		result.fullCount = result.skippedAfter = result.skippedBefore = 0;
		return result;
	}
	const auto &list = i->second.items;
	result.skippedAfter = result.skippedBefore = 0;
	result.fullCount = int(list.size());
	result.ids = ranges::views::all(
		list
	) | ranges::views::transform(
		&HistoryItem::fullId
	) | ranges::to_vector;
	return result;
}

Data::MessagesSlice ScheduledMessages::list(
		not_null<const Data::ForumTopic*> topic) const {
	auto result = Data::MessagesSlice();
	const auto i = _data.find(topic->Data::Thread::owningHistory());
	if (i == end(_data)) {
		const auto i = _requests.find(topic->Data::Thread::owningHistory());
		if (i == end(_requests)) {
			return result;
		}
		result.fullCount = result.skippedAfter = result.skippedBefore = 0;
		return result;
	}
	const auto &list = i->second.items;
	result.skippedAfter = result.skippedBefore = 0;
	result.fullCount = int(list.size());
	result.ids = ranges::views::all(
		list
	) | ranges::views::filter([&](const OwnedItem &item) {
		return item->topic() == topic;
	}) | ranges::views::transform(
		&HistoryItem::fullId
	) | ranges::to_vector;
	return result;
}

void ScheduledMessages::request(not_null<History*> history) {
	const auto peer = history->peer;
	if (peer->isBroadcast() && !Data::CanSendAnything(peer)) {
		return;
	}
	auto &request = _requests[history];
	if (!ScheduledRust::td_scheduled_request_due(
			request.requestId != 0,
			request.lastReceived,
			crl::now(),
			kRequestTimeLimit,
			0)) {
		return;
	}
	const auto i = _data.find(history);
	const auto hash = (i != end(_data))
		? countListHash(i->second)
		: uint64(0);
	request.requestId = _session->api().request(
		MTPmessages_GetScheduledHistory(peer->input(), MTP_long(hash))
	).done([=](const MTPmessages_Messages &result) {
		parse(history, result);
	}).fail([=] {
		_requests.remove(history);
	}).send();
}

void ScheduledMessages::parse(
		not_null<History*> history,
		const MTPmessages_Messages &list) {
	auto &request = _requests[history];
	request.lastReceived = crl::now();
	request.requestId = 0;
	if (!_clearTimer.isActive()) {
		_clearTimer.callOnce(kRequestTimeLimit * 2);
	}

	list.match([&](const MTPDmessages_messagesNotModified &data) {
	}, [&](const auto &data) {
		_session->data().processUsers(data.vusers());
		_session->data().processChats(data.vchats());

		const auto &messages = data.vmessages().v;
		if (!messages.isEmpty()) {
			_data.try_emplace(history);
		}
		auto received = std::vector<std::uintptr_t>();
		received.reserve(messages.size());
		for (const auto &message : messages) {
			if (const auto item = append(history, message)) {
				received.push_back(reinterpret_cast<std::uintptr_t>(item));
			}
		}
		const auto i = _data.find(history);
		if (i == end(_data)) {
			return;
		}
		const auto &items = i->second.items;
		auto records = std::vector<ScheduledRust::SnapshotItem>();
		records.reserve(items.size());
		for (const auto &item : items) {
			records.push_back({
				reinterpret_cast<std::uintptr_t>(item.get()),
				std::uint8_t(item->isSending()),
				std::uint8_t(item->hasFailed()),
			});
		}
		auto remove = std::vector<std::uint8_t>(records.size());
		ScheduledRust::td_scheduled_snapshot_removals(
			records.data(),
			records.size(),
			received.data(),
			received.size(),
			messages.isEmpty(),
			remove.data());
		auto clear = base::flat_set<not_null<HistoryItem*>>();
		for (auto k = size_t(0); k != remove.size(); ++k) {
			if (remove[k]) {
				clear.emplace(items[k].get());
			}
		}
		updated(history, !received.empty(), clear);
	});
}

HistoryItem *ScheduledMessages::append(
		not_null<History*> history,
		const MTPMessage &message) {
	if (message.type() != mtpc_message) {
		LOG(("API Error: Bad type in scheduled messages."));
		return nullptr;
	}
	const auto &data = message.c_message();
	if (peerFromMTP(data.vpeer_id()) != history->peer->id) {
		LOG(("API Error: Bad peer in scheduled messages."));
		return nullptr;
	}
	const auto id = data.vid().v;
	if (const auto existing = lookupServerItem(history, id)) {
		// Scheduled messages never have an edit date. edit_hide signals
		// that the server likely sent an edition.
		if (data.is_edit_hide()) {
			existing->applyEdition(HistoryMessageEdition(_session, data));
		} else if (!refreshSentContent(history, id, existing, data)) {
			return nullptr;
		}
		if (lookupServerItem(history, id) != existing) {
			return nullptr;
		}
		existing->updateDate(data.vdate().v);
		if (lookupServerItem(history, id) != existing) {
			return nullptr;
		}
		history->owner().requestItemTextRefresh(existing);
		return lookupServerItem(history, id) == existing ? existing : nullptr;
	}

	if (!IsServerMsgId(id)) {
		LOG(("API Error: Bad id in scheduled messages: %1.").arg(id));
		return nullptr;
	}
	const auto localId = localMessageId(id);
	const auto fullId = FullMsgId(history->peer->id, localId);
	const auto item = _session->data().addNewMessage(
		localId,
		PrepareMessage(message),
		MessageFlags(), // localFlags
		NewMessageType::Existing);
	if (!item
		|| _session->data().message(fullId) != item
		|| item->history() != history
		|| !item->isScheduled()) {
		LOG(("API Error: Bad data received in scheduled messages."));
		return nullptr;
	}
	auto &list = _data[history];
	const auto [entry, inserted] = list.itemById.emplace(id, item);
	if (inserted) {
		list.items.emplace_back(item);
	}
	return entry->second;
}

bool ScheduledMessages::refreshSentContent(
		not_null<History*> history,
		MsgId id,
		not_null<HistoryItem*> item,
		const MTPDmessage &data) {
	item->updateSentContent(data);
	if (lookupServerItem(history, id) != item.get()) {
		return false;
	}
	item->updateReplyMarkup(HistoryMessageMarkupData(data.vreply_markup()));
	if (lookupServerItem(history, id) != item.get()) {
		return false;
	}
	item->updateForwardedInfo(data.vfwd_from());
	return lookupServerItem(history, id) == item.get();
}

HistoryItem *ScheduledMessages::lookupServerItem(
		not_null<History*> history,
		MsgId id) const {
	const auto i = _data.find(history);
	if (i == end(_data)) {
		return nullptr;
	}
	const auto &map = i->second.itemById;
	const auto j = map.find(id);
	return (j == end(map)) ? nullptr : j->second.get();
}

void ScheduledMessages::updated(
		not_null<History*> history,
		bool added,
		const base::flat_set<not_null<HistoryItem*>> &clear) {
	_session->data().destroyMessagesWithCacheCleanup(
		std::vector<not_null<HistoryItem*>>(
			begin(clear),
			end(clear)));
	const auto i = _data.find(history);
	if (i != end(_data)) {
		sort(i->second);
	}
	if (added || !clear.empty()) {
		_updates.fire_copy(history);
	}
}

void ScheduledMessages::sort(List &list) {
	if (list.items.size() < 2) {
		return;
	}
	auto positions = std::vector<ScheduledRust::Position>();
	positions.reserve(list.items.size());
	for (const auto &item : list.items) {
		positions.push_back({ item->id.bare, item->date(), positions.size() });
	}
	ScheduledRust::td_scheduled_sort(positions.data(), positions.size());
	auto sorted = std::vector<OwnedItem>();
	sorted.reserve(positions.size());
	for (const auto &position : positions) {
		sorted.push_back(std::move(list.items[position.index]));
	}
	list.items.swap(sorted);
}

void ScheduledMessages::remove(not_null<const HistoryItem*> item) {
	const auto history = item->history();
	const auto i = _data.find(history);
	if (i == end(_data)) {
		return;
	}
	auto &list = i->second;
	const auto k = ranges::find(list.items, item, &OwnedItem::get);
	if (k == list.items.end()) {
		return;
	}
	if (!item->isSending() && !item->hasFailed()) {
		const auto j = list.itemById.find(lookupId(item));
		if (j != end(list.itemById) && j->second == item) {
			list.itemById.erase(j);
		}
	}
	k->release();
	list.items.erase(k);

	if (list.items.empty()) {
		_data.erase(i);
	}
	_updates.fire_copy(history);
}

uint64 ScheduledMessages::countListHash(const List &list) const {
	using namespace Api;

	auto hash = HashInit();
	auto &&serverside = ranges::views::all(
		list.items
	) | ranges::views::filter([](const OwnedItem &item) {
		return !item->isSending() && !item->hasFailed();
	}) | ranges::views::reverse;
	for (const auto &item : serverside) {
		HashUpdate(hash, lookupId(item.get()).bare);
		if (const auto edited = item->Get<HistoryMessageEdited>()) {
			HashUpdate(hash, edited->date);
		} else {
			HashUpdate(hash, TimeId(0));
		}
		HashUpdate(hash, item->date());
	}
	return HashFinalize(hash);
}

} // namespace Data
