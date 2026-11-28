/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_chat_participants.h"

#include "api/api_chat_participants_bridge.h"

#include "apiwrap.h"
#include "boxes/peers/add_participants_box.h" // ChatInviteForbidden
#include "boxes/add_contact_box.h" // ShowAddParticipantsError
#include "data/data_changes.h"
#include "data/data_channel.h"
#include "data/data_channel_admins.h"
#include "data/data_chat.h"
#include "data/data_histories.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "main/main_session.h"
#include "mtproto/mtproto_config.h"

namespace Api {
namespace {

using Members = ChatParticipants::Members;
using Type = ChatParticipant::Type;
namespace Bridge = ChatParticipantsBridge;

constexpr std::uint8_t Role(Type type) {
	return static_cast<std::uint8_t>(type);
}

static_assert(Role(Type::Creator) == 0);
static_assert(Role(Type::Admin) == 1);
static_assert(Role(Type::Member) == 2);
static_assert(Role(Type::Restricted) == 3);
static_assert(Role(Type::Left) == 4);
static_assert(Role(Type::Banned) == 5);

std::vector<Bridge::Row> ParticipantRows(const Members &list) {
	auto rows = std::vector<Bridge::Row>();
	rows.reserve(list.size());
	for (const auto &p : list) {
		const auto isUser = p.isUser();
		rows.push_back({
			p.id().value,
			isUser ? p.userId().bare : std::uint64_t(0),
			Role(p.type()),
			isUser,
			!p.rank().isEmpty(),
			bool(p.rights().flags),
			bool(p.restrictions().flags),
		});
	}
	return rows;
}

constexpr auto kSmallDelayMs = crl::time(5);

// 1 second wait before reload members in channel after adding.
constexpr auto kReloadChannelMembersTimeout = 1000;

// Max users in one super group invite request.
constexpr auto kMaxUsersPerInvite = 100;

// How many messages from chat history server should forward to user,
// that was added to this chat.
constexpr auto kForwardMessagesOnAdd = 100;

std::vector<ChatParticipant> ParseList(
		const ChatParticipants::TLMembers &data,
		not_null<PeerData*> peer) {
	return ranges::views::all(
		data.vparticipants().v
	) | ranges::views::transform([&](const MTPChannelParticipant &p) {
		return ChatParticipant(p, peer);
	}) | ranges::to_vector;
}

void ApplyMegagroupAdmins(not_null<ChannelData*> channel, Members list) {
	Expects(channel->isMegagroup());

	const auto rows = ParticipantRows(list);
	const auto &admins = channel->mgInfo->admins;
	auto old = std::vector<std::uint64_t>();
	old.reserve(admins.size());
	for (const auto id : admins) {
		old.push_back(id.bare);
	}
	auto adding = std::vector<Bridge::Admin>(std::max(rows.size(), std::size_t(1)));
	auto removing = std::vector<std::uint8_t>(old.size());
	const auto plan = Bridge::tdesktop_chat_participants_admins(
		rows.data(),
		rows.size(),
		old.data(),
		old.size(),
		adding.data(),
		removing.data());
	if (plan.empty) {
		LOG(("API Error: Got empty admins list from server."));
	}

	Data::ChannelAdminChanges changes(channel);
	if (plan.creatorSource) {
		list[plan.creatorSource - 1].tryApplyCreatorTo(channel);
	} else {
		channel->mgInfo->creator = nullptr;
	}
	for (auto i = std::size_t(0); i != plan.count; ++i) {
		const auto &step = adding[i];
		changes.add(
			UserId(step.userId),
			step.rankSource ? list[step.rankSource - 1].rank() : QString());
	}
	for (auto i = std::size_t(0); i != old.size(); ++i) {
		if (removing[i]) {
			changes.remove(UserId(old[i]));
		}
	}
}

void RefreshChannelAdmins(
		not_null<ChannelData*> channel,
		Members participants) {
	Data::ChannelAdminChanges changes(channel);
	for (const auto &p : participants) {
		const auto action = Bridge::tdesktop_chat_participants_refresh(
			Role(p.type()),
			p.isUser());
		if (action == Bridge::Add) {
			p.tryApplyCreatorTo(channel);
			changes.add(p.userId(), p.rank());
		} else if (action == Bridge::Remove) {
			changes.remove(p.userId());
		}
	}
}

void ApplyLastList(
		not_null<ChannelData*> channel,
		int availableCount,
		Members list) {
	channel->mgInfo->lastAdmins.clear();
	channel->mgInfo->lastRestricted.clear();
	channel->mgInfo->lastParticipants.clear();
	channel->mgInfo->memberRanks.clear();
	channel->mgInfo->lastParticipantsStatus
		= MegagroupInfo::LastParticipantsUpToDate
			| MegagroupInfo::LastParticipantsOnceReceived;

	const auto botStatus = channel->mgInfo->botStatus;
	const auto rows = ParticipantRows(list);
	auto plan = std::vector<Bridge::Recent>(rows.size());
	Bridge::tdesktop_chat_participants_recent(
		rows.data(),
		rows.size(),
		plan.data());
	for (auto i = std::size_t(0); i != list.size(); ++i) {
		const auto &p = list[i];
		const auto &step = plan[i];
		const auto participant = channel->owner().peer(p.id());
		const auto user = participant->asUser();
		if (step.creator) {
			Assert(user != nullptr);
			p.tryApplyCreatorTo(channel);
			if (!channel->mgInfo->admins.empty()) {
				Data::ChannelAdminChanges(channel).add(p.userId(), p.rank());
			}
		}
		if (step.append) {
			Assert(user != nullptr);
			channel->mgInfo->lastParticipants.push_back(user);
			if (step.cacheAdmin) {
				channel->mgInfo->lastAdmins.emplace(
					user,
					MegagroupInfo::Admin{ p.rights(), p.canBeEdited() });
			} else if (step.cacheRestricted) {
				channel->mgInfo->lastRestricted.emplace(
					user,
					MegagroupInfo::Restricted{ p.restrictions() });
			}
			const auto bot = Bridge::tdesktop_chat_participants_recent_bot(
				user->isBot(),
				channel->mgInfo->botStatus == Data::BotStatus::NoBots);
			if (bot & Bridge::InsertBot) {
				channel->mgInfo->bots.insert(user);
			}
			if (bot & Bridge::MarkHasBots) {
				channel->mgInfo->botStatus = Data::BotStatus::HasBots;
			}
			if (step.storeRank) {
				channel->mgInfo->memberRanks[p.userId()] = p.rank();
			}
		}
	}
	//
	// getParticipants(Recent) sometimes can't return all members,
	// only some last subset, size of this subset is availableCount.
	//
	// So both list size and availableCount have nothing to do with
	// the full supergroup members count.
	//
	//if (list.isEmpty()) {
	//	channel->setMembersCount(channel->mgInfo->lastParticipants.size());
	//} else {
	//	channel->setMembersCount(availableCount);
	//}
	channel->session().changes().peerUpdated(
		channel,
		(Data::PeerUpdate::Flag::Members | Data::PeerUpdate::Flag::Admins));

	channel->mgInfo->botStatus = botStatus;
	channel->session().changes().peerUpdated(
		channel,
		Data::PeerUpdate::Flag::FullInfo);
}

void ApplyBotsList(
		not_null<ChannelData*> channel,
		int availableCount,
		Members list) {
	const auto history = channel->owner().historyLoaded(channel);
	channel->mgInfo->bots.clear();
	channel->mgInfo->botStatus = Data::BotStatus::NoBots;

	auto state = std::uint8_t(
		(!history || !history->lastKeyboardFrom) ? Bridge::KeyboardFound : 0);
	for (const auto &p : list) {
		const auto participant = channel->owner().peer(p.id());
		const auto user = participant->asUser();
		const auto isBot = user && user->isBot();
		state = Bridge::tdesktop_chat_participants_bot(
			state,
			isBot,
			isBot && !user->botInfo->inited,
			!(state & Bridge::KeyboardFound)
				&& participant->id == history->lastKeyboardFrom);
		if (state & Bridge::InsertCurrentBot) {
			channel->mgInfo->bots.insert(user);
		}
	}
	if (state & Bridge::NeedBotInfo) {
		channel->session().api().requestFullPeer(channel);
	}
	if (!(state & Bridge::KeyboardFound)) {
		history->clearLastKeyboard();
	}

	channel->mgInfo->botStatus = (state & Bridge::BotFound)
		? Data::BotStatus::HasBots
		: Data::BotStatus::NoBots;
	channel->session().changes().peerUpdated(
		channel,
		Data::PeerUpdate::Flag::FullInfo);
}

[[nodiscard]] ChatParticipants::Peers ParseSimilarChannels(
		not_null<Main::Session*> session,
		const MTPmessages_Chats &chats) {
	auto result = ChatParticipants::Peers();
	chats.match([&](const auto &data) {
		const auto &list = data.vchats().v;
		result.list.reserve(list.size());
		for (const auto &chat : list) {
			const auto peer = session->data().processChat(chat);
			if (const auto channel = peer->asChannel()) {
				result.list.push_back(channel);
			}
		}
		if constexpr (MTPDmessages_chatsSlice::Is<decltype(data)>()) {
			if (session->premiumPossible()) {
				result.more = data.vcount().v - data.vchats().v.size();
			}
		}
	});
	return result;
}

[[nodiscard]] ChatParticipants::Peers ParseSimilarChannels(
		not_null<ChannelData*> channel,
		const MTPmessages_Chats &chats) {
	return ParseSimilarChannels(&channel->session(), chats);
}

[[nodiscard]] ChatParticipants::Peers ParseSimilarBots(
		not_null<Main::Session*> session,
		const MTPusers_Users &users) {
	auto result = ChatParticipants::Peers();
	users.match([&](const auto &data) {
		const auto &list = data.vusers().v;
		result.list.reserve(list.size());
		for (const auto &user : list) {
			result.list.push_back(session->data().processUser(user));
		}
		if constexpr (MTPDusers_usersSlice::Is<decltype(data)>()) {
			if (session->premiumPossible()) {
				result.more = data.vcount().v - data.vusers().v.size();
			}
		}
	});
	return result;
}

} // namespace

ChatParticipant::ChatParticipant(
		const MTPChannelParticipant &p,
		not_null<PeerData*> peer) {
	_peer = p.match([](const MTPDchannelParticipantBanned &data) {
		return peerFromMTP(data.vpeer());
	}, [](const MTPDchannelParticipantLeft &data) {
		return peerFromMTP(data.vpeer());
	}, [](const auto &data) {
		return peerFromUser(data.vuser_id());
	});

	auto editable = false;
	const auto kind = p.match([&](const MTPDchannelParticipantCreator &data) {
		editable = (peer->session().userPeerId() == _peer);
		_rights = ChatAdminRightsInfo(data.vadmin_rights());
		_rank = qs(data.vrank().value_or_empty());
		return Type::Creator;
	}, [&](const MTPDchannelParticipantAdmin &data) {
		editable = data.is_can_edit();
		_rank = qs(data.vrank().value_or_empty());
		_rights = ChatAdminRightsInfo(data.vadmin_rights());
		_by = peerToUser(peerFromUser(data.vpromoted_by()));
		_date = data.vdate().v;
		return Type::Admin;
	}, [&](const MTPDchannelParticipantSelf &data) {
		_date = data.vdate().v;
		_by = peerToUser(peerFromUser(data.vinviter_id()));
		_rank = qs(data.vrank().value_or_empty());
		if (data.vsubscription_until_date()) {
			_subscriptionDate = data.vsubscription_until_date()->v;
		}
		return Type::Member;
	}, [&](const MTPDchannelParticipant &data) {
		_date = data.vdate().v;
		_rank = qs(data.vrank().value_or_empty());
		if (data.vsubscription_until_date()) {
			_subscriptionDate = data.vsubscription_until_date()->v;
		}
		return Type::Member;
	}, [&](const MTPDchannelParticipantBanned &data) {
		_restrictions = ChatRestrictionsInfo(data.vbanned_rights());
		_by = peerToUser(peerFromUser(data.vkicked_by()));
		_date = data.vdate().v;
		_rank = qs(data.vrank().value_or_empty());
		return Type::Banned;
	}, [&](const MTPDchannelParticipantLeft &) {
		return Type::Left;
	});
	const auto role = Bridge::tdesktop_chat_participants_role(
		Role(kind),
		editable,
		bool(_restrictions.flags & ChatRestriction::ViewMessages));
	_type = static_cast<Type>(role.kind);
	_canBeEdited = (role.editable != 0);
}

ChatParticipant::ChatParticipant(
	Type type,
	PeerId peerId,
	UserId by,
	ChatRestrictionsInfo restrictions,
	ChatAdminRightsInfo rights,
	bool canBeEdited,
	QString rank)
: _type(type)
, _peer(peerId)
, _by(by)
, _canBeEdited(canBeEdited)
, _rank(rank)
, _restrictions(std::move(restrictions))
, _rights(std::move(rights)) {
}

void ChatParticipant::tryApplyCreatorTo(
		not_null<ChannelData*> channel) const {
	const auto action = Bridge::tdesktop_chat_participants_creator(
		Role(_type),
		isUser(),
		!_rank.isEmpty());
	if (action != Bridge::Skip) {
		if (const auto info = channel->mgInfo.get()) {
			info->creator = channel->owner().userLoaded(userId());
			if (action == Bridge::Add) {
				info->memberRanks[userId()] = rank();
			} else {
				info->memberRanks.remove(userId());
			}
		}
	}
}

bool ChatParticipant::isUser() const {
	return peerIsUser(_peer);
}

bool ChatParticipant::isCreator() const {
	return _type == Type::Creator;
}

bool ChatParticipant::isCreatorOrAdmin() const {
	return _type == Type::Creator || _type == Type::Admin;
}

bool ChatParticipant::isKicked() const {
	return _type == Type::Banned;
}

bool ChatParticipant::canBeEdited() const {
	return _canBeEdited;
}

UserId ChatParticipant::by() const {
	return _by;
}

PeerId ChatParticipant::id() const {
	return _peer;
}

UserId ChatParticipant::userId() const {
	return peerToUser(_peer);
}

ChatRestrictionsInfo ChatParticipant::restrictions() const {
	return _restrictions;
}

ChatAdminRightsInfo ChatParticipant::rights() const {
	return _rights;
}

TimeId ChatParticipant::subscriptionDate() const {
	return _subscriptionDate;
}

TimeId ChatParticipant::promotedSince() const {
	return Bridge::tdesktop_chat_participants_date(
		Role(_type), Role(Type::Admin), _date);
}

TimeId ChatParticipant::restrictedSince() const {
	return Bridge::tdesktop_chat_participants_date(
		Role(_type), Role(Type::Restricted), _date);
}

TimeId ChatParticipant::memberSince() const {
	return Bridge::tdesktop_chat_participants_date(
		Role(_type), Role(Type::Member), _date);
}

ChatParticipant::Type ChatParticipant::type() const {
	return _type;
}

QString ChatParticipant::rank() const {
	return _rank;
}

ChatParticipants::ChatParticipants(not_null<ApiWrap*> api)
: _session(&api->session())
, _api(&api->instance()) {
}

void ChatParticipants::requestForAdd(
		not_null<ChannelData*> channel,
		Fn<void(const TLMembers&)> callback) {
	Expects(callback != nullptr);
	_forAdd.callback = std::move(callback);
	if (_forAdd.channel == channel) {
		return;
	}
	_api.request(base::take(_forAdd.requestId)).cancel();

	const auto offset = 0;
	const auto participantsHash = uint64(0);

	_forAdd.channel = channel;
	_forAdd.requestId = _api.request(MTPchannels_GetParticipants(
		channel->inputChannel(),
		MTP_channelParticipantsRecent(),
		MTP_int(offset),
		MTP_int(channel->session().serverConfig().chatSizeMax),
		MTP_long(participantsHash)
	)).done([=](const MTPchannels_ChannelParticipants &result) {
		result.match([&](const MTPDchannels_channelParticipants &data) {
			base::take(_forAdd).callback(data);
		}, [&](const MTPDchannels_channelParticipantsNotModified &) {
			base::take(_forAdd);
			LOG(("API Error: "
				"channels.channelParticipantsNotModified received!"));
		});
	}).fail([=] {
		base::take(_forAdd);
	}).send();
}

void ChatParticipants::requestLast(not_null<ChannelData*> channel) {
	if (!channel->isMegagroup()
		|| !channel->canViewMembers()
		|| _participantsRequests.contains(channel)) {
		return;
	}

	const auto offset = 0;
	const auto participantsHash = uint64(0);
	const auto requestId = _api.request(MTPchannels_GetParticipants(
		channel->inputChannel(),
		MTP_channelParticipantsRecent(),
		MTP_int(offset),
		MTP_int(channel->session().serverConfig().chatSizeMax),
		MTP_long(participantsHash)
	)).done([=](const MTPchannels_ChannelParticipants &result) {
		_participantsRequests.remove(channel);

		result.match([&](const MTPDchannels_channelParticipants &data) {
			const auto &[availableCount, list] = Parse(channel, data);
			ApplyLastList(channel, availableCount, list);
		}, [](const MTPDchannels_channelParticipantsNotModified &) {
			LOG(("API Error: "
				"channels.channelParticipantsNotModified received!"));
		});
	}).fail([this, channel] {
		_participantsRequests.remove(channel);
	}).send();

	_participantsRequests[channel] = requestId;
}

void ChatParticipants::requestBots(not_null<ChannelData*> channel) {
	if (!channel->isMegagroup() || _botsRequests.contains(channel)) {
		return;
	}

	const auto offset = 0;
	const auto participantsHash = uint64(0);
	const auto requestId = _api.request(MTPchannels_GetParticipants(
		channel->inputChannel(),
		MTP_channelParticipantsBots(),
		MTP_int(offset),
		MTP_int(channel->session().serverConfig().chatSizeMax),
		MTP_long(participantsHash)
	)).done([=](const MTPchannels_ChannelParticipants &result) {
		_botsRequests.remove(channel);
		result.match([&](const MTPDchannels_channelParticipants &data) {
			const auto &[availableCount, list] = Parse(channel, data);
			ApplyBotsList(channel, availableCount, list);
		}, [](const MTPDchannels_channelParticipantsNotModified &) {
			LOG(("API Error: "
				"channels.channelParticipantsNotModified received!"));
		});
	}).fail([=](const MTP::Error &error) {
		_botsRequests.remove(channel);
		if (error.type() == u"CHANNEL_MONOFORUM_UNSUPPORTED"_q) {
			channel->mgInfo->bots.clear();
			channel->mgInfo->botStatus = Data::BotStatus::NoBots;
			channel->session().changes().peerUpdated(
				channel,
				Data::PeerUpdate::Flag::FullInfo);
		}
	}).send();

	_botsRequests[channel] = requestId;
}

void ChatParticipants::requestAdmins(not_null<ChannelData*> channel) {
	if (!channel->isMegagroup() || _adminsRequests.contains(channel)) {
		return;
	}

	const auto offset = 0;
	const auto participantsHash = uint64(0);
	const auto requestId = _api.request(MTPchannels_GetParticipants(
		channel->inputChannel(),
		MTP_channelParticipantsAdmins(),
		MTP_int(offset),
		MTP_int(channel->session().serverConfig().chatSizeMax),
		MTP_long(participantsHash)
	)).done([=](const MTPchannels_ChannelParticipants &result) {
		channel->mgInfo->adminsLoaded = true;
		_adminsRequests.remove(channel);
		result.match([&](const MTPDchannels_channelParticipants &data) {
			channel->owner().processUsers(data.vusers());
			ApplyMegagroupAdmins(channel, ParseList(data, channel));
		}, [](const MTPDchannels_channelParticipantsNotModified &) {
			LOG(("API Error: "
				"channels.channelParticipantsNotModified received!"));
		});
	}).fail([=] {
		channel->mgInfo->adminsLoaded = true;
		_adminsRequests.remove(channel);
	}).send();

	_adminsRequests[channel] = requestId;
}

void ChatParticipants::requestCountDelayed(
		not_null<ChannelData*> channel) {
	_participantsCountRequestTimer.call(
		kReloadChannelMembersTimeout,
		[=] { channel->updateFullForced(); });
}

void ChatParticipants::add(
		std::shared_ptr<Ui::Show> show,
		not_null<PeerData*> peer,
		const std::vector<not_null<UserData*>> &users,
		bool passGroupHistory,
		Fn<void(bool)> done) {
	if (const auto chat = peer->asChat()) {
		for (const auto &user : users) {
			_api.request(MTPmessages_AddChatUser(
				chat->inputChat(),
				user->inputUser(),
				MTP_int(passGroupHistory ? kForwardMessagesOnAdd : 0)
			)).done([=](const MTPmessages_InvitedUsers &result) {
				const auto &data = result.data();
				chat->session().api().applyUpdates(data.vupdates());
				if (done) done(true);
				ChatInviteForbidden(
					show,
					chat,
					CollectForbiddenUsers(&chat->session(), result));
			}).fail([=](const MTP::Error &error) {
				const auto type = error.type();
				ShowAddParticipantsError(show, type, peer, user);
				if (done) done(false);
			}).afterDelay(kSmallDelayMs).send();
		}
	} else if (const auto channel = peer->asChannel()) {
		const auto hasBot = ranges::any_of(users, &UserData::isBot);
		if (!peer->isMegagroup() && hasBot) {
			ShowAddParticipantsError(
				show,
				u"USER_BOT"_q,
				peer,
				{ .users = users });
			return;
		}
		auto list = QVector<MTPInputUser>();
		list.reserve(std::min(int(users.size()), int(kMaxUsersPerInvite)));
		const auto send = [&] {
			const auto callback = base::take(done);
			_api.request(MTPchannels_InviteToChannel(
				channel->inputChannel(),
				MTP_vector<MTPInputUser>(list)
			)).done([=](const MTPmessages_InvitedUsers &result) {
				const auto &data = result.data();
				channel->session().api().applyUpdates(data.vupdates());
				requestCountDelayed(channel);
				if (callback) callback(true);
				ChatInviteForbidden(
					show,
					channel,
					CollectForbiddenUsers(&channel->session(), result));
			}).fail([=](const MTP::Error &error) {
				ShowAddParticipantsError(show, error.type(), peer, {
					.users = users,
				});
				if (callback) callback(false);
			}).afterDelay(kSmallDelayMs).send();
		};
		for (const auto &user : users) {
			list.push_back(user->inputUser());
			if (list.size() == kMaxUsersPerInvite) {
				send();
				list.clear();
			}
		}
		if (!list.empty()) {
			send();
		}
	} else {
		Unexpected("User in ChatParticipants::add.");
	}
}

ChatParticipants::Parsed ChatParticipants::Parse(
		not_null<ChannelData*> channel,
		const TLMembers &data) {
	channel->owner().processUsers(data.vusers());
	channel->owner().processChats(data.vchats());
	auto list = ParseList(data, channel);
	if (channel->mgInfo) {
		RefreshChannelAdmins(channel, list);
	}
	return { data.vcount().v, std::move(list) };
}

ChatParticipants::Parsed ChatParticipants::ParseRecent(
		not_null<ChannelData*> channel,
		const TLMembers &data) {
	const auto result = Parse(channel, data);
	const auto applyLast = channel->isMegagroup()
		&& channel->canViewMembers()
		&& Bridge::tdesktop_chat_participants_apply_recent(
			channel->mgInfo->lastParticipants.size(),
			result.list.size());
	if (applyLast) {
		ApplyLastList(channel, result.availableCount, result.list);
	}
	return result;
}

void ChatParticipants::Restrict(
		not_null<ChannelData*> channel,
		not_null<PeerData*> participant,
		ChatRestrictionsInfo oldRights,
		ChatRestrictionsInfo newRights,
		Fn<void()> onDone,
		Fn<void(const QString&)> onFail) {
	channel->session().api().request(MTPchannels_EditBanned(
		channel->inputChannel(),
		participant->input(),
		RestrictionsToMTP(newRights)
	)).done([=](const MTPUpdates &result) {
		channel->session().api().applyUpdates(result);
		channel->applyEditBanned(participant, oldRights, newRights);
		if (onDone) {
			onDone();
		}
	}).fail([=](const MTP::Error &error) {
		if (onFail) {
			onFail(error.type());
		}
	}).send();
}

void ChatParticipants::requestSelf(not_null<ChannelData*> channel) {
	if (_selfParticipantRequests.contains(channel)) {
		return;
	}

	const auto finalize = [=](
			UserId inviter = -1,
			TimeId inviteDate = 0,
			bool inviteViaRequest = false) {
		channel->inviter = inviter;
		channel->inviteDate = inviteDate;
		channel->inviteViaRequest = inviteViaRequest;
		if (const auto history = channel->owner().historyLoaded(channel)) {
			if (history->lastMessageKnown()) {
				history->checkLocalMessages();
				history->owner().sendHistoryChangeNotifications();
			} else {
				history->owner().histories().requestDialogEntry(history);
			}
		}
	};
	_selfParticipantRequests.emplace(channel);
	_api.request(MTPchannels_GetParticipant(
		channel->inputChannel(),
		MTP_inputPeerSelf()
	)).done([=](const MTPchannels_ChannelParticipant &result) {
		_selfParticipantRequests.erase(channel);
		result.match([&](const MTPDchannels_channelParticipant &data) {
			channel->owner().processUsers(data.vusers());

			const auto &participant = data.vparticipant();
			participant.match([&](const MTPDchannelParticipantSelf &data) {
				finalize(
					data.vinviter_id().v,
					data.vdate().v,
					data.is_via_request());
			}, [&](const MTPDchannelParticipantCreator &) {
				if (channel->mgInfo) {
					channel->mgInfo->creator = channel->session().user();
				}
				finalize(channel->session().userId(), channel->date);
			}, [&](const MTPDchannelParticipantAdmin &data) {
				const auto inviter = data.is_self()
					? data.vinviter_id().value_or(-1)
					: -1;
				finalize(inviter, data.vdate().v);
			}, [&](const MTPDchannelParticipantBanned &data) {
				LOG(("API Error: Got self banned participant."));
				finalize();
			}, [&](const MTPDchannelParticipant &data) {
				LOG(("API Error: Got self regular participant."));
				finalize();
			}, [&](const MTPDchannelParticipantLeft &data) {
				LOG(("API Error: Got self left participant."));
				finalize();
			});
		});
	}).fail([=](const MTP::Error &error) {
		_selfParticipantRequests.erase(channel);
		if (error.type() == u"CHANNEL_PRIVATE"_q
			|| error.type() == u"USER_BANNED_IN_CHANNEL"_q) {
			channel->privateErrorReceived();
		}
		finalize();
	}).afterDelay(kSmallDelayMs).send();
}

void ChatParticipants::kick(
		not_null<ChatData*> chat,
		not_null<PeerData*> participant) {
	Expects(participant->isUser());

	_api.request(MTPmessages_DeleteChatUser(
		MTP_flags(0),
		chat->inputChat(),
		participant->asUser()->inputUser()
	)).done([=](const MTPUpdates &result) {
		chat->session().api().applyUpdates(result);
	}).send();
}

void ChatParticipants::kick(
		not_null<ChannelData*> channel,
		not_null<PeerData*> participant,
		ChatRestrictionsInfo currentRights) {
	const auto kick = KickRequest(channel, participant);
	if (_kickRequests.contains(kick)) return;

	const auto rights = ChannelData::KickedRestrictedRights(participant);
	const auto requestId = _api.request(MTPchannels_EditBanned(
		channel->inputChannel(),
		participant->input(),
		RestrictionsToMTP(rights)
	)).done([=](const MTPUpdates &result) {
		channel->session().api().applyUpdates(result);

		_kickRequests.remove(KickRequest(channel, participant));
		channel->applyEditBanned(participant, currentRights, rights);
		applyKicked(channel, participant, true);
	}).fail([this, kick] {
		_kickRequests.remove(kick);
	}).send();

	_kickRequests.emplace(kick, requestId);
}

void ChatParticipants::unblock(
		not_null<ChannelData*> channel,
		not_null<PeerData*> participant) {
	const auto kick = KickRequest(channel, participant);
	if (_kickRequests.contains(kick)) {
		return;
	}

	const auto requestId = _api.request(MTPchannels_EditBanned(
		channel->inputChannel(),
		participant->input(),
		MTP_chatBannedRights(MTP_flags(0), MTP_int(0))
	)).done([=](const MTPUpdates &result) {
		channel->session().api().applyUpdates(result);

		_kickRequests.remove(KickRequest(channel, participant));
		if (channel->kickedCount() > 0) {
			channel->setKickedCount(channel->kickedCount() - 1);
		} else {
			channel->updateFullForced();
		}
		applyKicked(channel, participant, false);
	}).fail([=] {
		_kickRequests.remove(kick);
	}).send();

	_kickRequests.emplace(kick, requestId);
}

rpl::producer<bool> ChatParticipants::kickedValue(
		not_null<ChannelData*> channel,
		not_null<PeerData*> participant) {
	const auto key = KickRequest(channel, participant);
	auto i = _kicked.find(key);
	if (i == end(_kicked)) {
		i = _kicked.emplace(key, std::make_unique<Kicked>()).first;
		const auto raw = i->second.get();
		raw->requestId = _api.request(MTPchannels_GetParticipant(
			channel->inputChannel(),
			participant->input()
		)).done([=](const MTPchannels_ChannelParticipant &result) {
			raw->requestId = 0;
			raw->value = ChatParticipant(
				result.data().vparticipant(),
				channel).isKicked();
		}).fail([=] {
			raw->requestId = 0;
		}).send();
	}
	return i->second->value.value();
}

void ChatParticipants::applyKicked(
		not_null<ChannelData*> channel,
		not_null<PeerData*> participant,
		bool kicked) {
	const auto key = KickRequest(channel, participant);
	auto i = _kicked.find(key);
	if (i == end(_kicked)) {
		i = _kicked.emplace(key, std::make_unique<Kicked>()).first;
	} else if (const auto requestId = base::take(i->second->requestId)) {
		_api.request(requestId).cancel();
	}
	i->second->value = kicked;
}

void ChatParticipants::loadSimilarPeers(not_null<PeerData*> peer) {
	if (const auto i = _similar.find(peer); i != end(_similar)) {
		if (i->second.requestId
			|| !i->second.peers.more
			|| !peer->session().premium()) {
			return;
		}
	}
	if (const auto channel = peer->asBroadcast()) {
		using Flag = MTPchannels_GetChannelRecommendations::Flag;
		_similar[peer].requestId = _api.request(
			MTPchannels_GetChannelRecommendations(
				MTP_flags(Flag::f_channel),
				channel->inputChannel())
		).done([=](const MTPmessages_Chats &result) {
			auto &similar = _similar[channel];
			similar.requestId = 0;
			auto parsed = ParseSimilarChannels(channel, result);
			if (similar.peers == parsed) {
				return;
			}
			similar.peers = std::move(parsed);
			if (const auto history = channel->owner().historyLoaded(channel)) {
				if (const auto item = history->joinedMessageInstance()) {
					history->owner().requestItemResize(item);
				}
			}
			_similarLoaded.fire_copy(channel);
		}).send();
	} else if (const auto bot = peer->asBot()) {
		_similar[peer].requestId = _api.request(
			MTPbots_GetBotRecommendations(bot->inputUser())
		).done([=](const MTPusers_Users &result) {
			auto &similar = _similar[peer];
			similar.requestId = 0;
			auto parsed = ParseSimilarBots(&peer->session(), result);
			if (similar.peers == parsed) {
				return;
			}
			similar.peers = std::move(parsed);
			_similarLoaded.fire_copy(peer);
		}).send();
	}
}

auto ChatParticipants::similar(not_null<PeerData*> peer)
-> const Peers & {
	const auto i = (peer->isBroadcast() || peer->isBot())
		? _similar.find(peer)
		: end(_similar);
	if (i != end(_similar)) {
		return i->second.peers;
	}
	static const auto empty = Peers();
	return empty;
}

auto ChatParticipants::similarLoaded() const
-> rpl::producer<not_null<PeerData*>> {
	return _similarLoaded.events();
}

void ChatParticipants::loadRecommendations() {
	if (_recommendationsLoaded.current() || _recommendations.requestId) {
		return;
	}
	_recommendations.requestId = _api.request(
		MTPchannels_GetChannelRecommendations(
			MTP_flags(0),
			MTP_inputChannelEmpty())
	).done([=](const MTPmessages_Chats &result) {
		_recommendations.requestId = 0;
		auto parsed = ParseSimilarChannels(_session, result);
		_recommendations.peers = std::move(parsed);
		_recommendations.peers.more = 0;
		_recommendationsLoaded = true;
	}).send();
}

const ChatParticipants::Peers &ChatParticipants::recommendations() const {
	return _recommendations.peers;
}

rpl::producer<> ChatParticipants::recommendationsLoaded() const {
	return _recommendationsLoaded.changes() | rpl::to_empty;
}

} // namespace Api
