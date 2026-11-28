/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_user_privacy.h"

#include "api/api_user_privacy_bridge.h"

#include "apiwrap.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_peer.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "settings/sections/settings_premium.h" // Settings::ShowPremium.

namespace Api {
namespace {

using TLInputRules = MTPVector<MTPInputPrivacyRule>;
using TLRules = MTPVector<MTPPrivacyRule>;
using Kind = UserPrivacyBridge::Kind;
using Option = UserPrivacy::Option;

Kind OptionToKind(Option option) {
	switch (option) {
	case Option::Everyone: return Kind::AllowAll;
	case Option::Contacts: return Kind::AllowContacts;
	case Option::CloseFriends: return Kind::AllowCloseFriends;
	case Option::Nobody: return Kind::DisallowAll;
	}
	Unexpected("Option value in Api::UserPrivacy::RulesToTL.");
}

Option OptionFromKind(Kind kind) {
	switch (kind) {
	case Kind::AllowAll: return Option::Everyone;
	case Kind::AllowContacts: return Option::Contacts;
	case Kind::AllowCloseFriends: return Option::CloseFriends;
	case Kind::DisallowAll: return Option::Nobody;
	default: Unexpected("Base rule in Api::PrivacyRulesFromTL.");
	}
}

TLInputRules RulesToTL(const UserPrivacy::Rule &rule) {
	struct Context {
		const UserPrivacy::Rule &rule;
		QVector<MTPInputPrivacyRule> result;
		QVector<MTPInputUser> users;
		QVector<MTPlong> chats;
	};
	auto context = Context{ rule, {}, {}, {} };
	context.result.reserve(3);
	UserPrivacyBridge::tdesktop_user_privacy_build(
		{
			OptionToKind(rule.option),
			rule.always.premiums,
			rule.always.miniapps,
			rule.never.miniapps,
		},
		rule.ignoreAlways,
		rule.ignoreNever,
		rule.always.peers.size(),
		rule.never.peers.size(),
		&context,
		[](void *opaque, Kind kind, std::size_t index) {
			auto &state = *static_cast<Context*>(opaque);
			const auto allow = (kind == Kind::AllowUsers)
				|| (kind == Kind::AllowChats);
			const auto &peers = allow
				? state.rule.always.peers
				: state.rule.never.peers;
			const auto &peer = peers[index];
			if (kind == Kind::AllowUsers || kind == Kind::DisallowUsers) {
				if (const auto user = peer->asUser()) {
					state.users.push_back(user->inputUser());
					return true;
				}
			} else if (!peer->isUser()) {
				state.chats.push_back(peerToBareMTPInt(peer->id));
				return true;
			}
			return false;
		},
		[](void *opaque, Kind kind) {
			auto &state = *static_cast<Context*>(opaque);
			auto &result = state.result;
			switch (kind) {
			case Kind::AllowUsers:
				result.push_back(MTP_inputPrivacyValueAllowUsers(
					MTP_vector<MTPInputUser>(state.users)));
				state.users.clear();
				break;
			case Kind::DisallowUsers:
				result.push_back(MTP_inputPrivacyValueDisallowUsers(
					MTP_vector<MTPInputUser>(state.users)));
				state.users.clear();
				break;
			case Kind::AllowChats:
				result.push_back(MTP_inputPrivacyValueAllowChatParticipants(
					MTP_vector<MTPlong>(state.chats)));
				state.chats.clear();
				break;
			case Kind::DisallowChats:
				result.push_back(MTP_inputPrivacyValueDisallowChatParticipants(
					MTP_vector<MTPlong>(state.chats)));
				state.chats.clear();
				break;
			case Kind::AllowPremium:
				result.push_back(MTP_inputPrivacyValueAllowPremium());
				break;
			case Kind::AllowBots:
				result.push_back(MTP_inputPrivacyValueAllowBots());
				break;
			case Kind::DisallowBots:
				result.push_back(MTP_inputPrivacyValueDisallowBots());
				break;
			case Kind::AllowAll:
				result.push_back(MTP_inputPrivacyValueAllowAll());
				break;
			case Kind::AllowContacts:
				result.push_back(MTP_inputPrivacyValueAllowContacts());
				break;
			case Kind::AllowCloseFriends:
				result.push_back(MTP_inputPrivacyValueAllowCloseFriends());
				break;
			case Kind::DisallowAll:
				result.push_back(MTP_inputPrivacyValueDisallowAll());
				break;
			default: Unexpected("Rule in Api::UserPrivacy::RulesToTL.");
			}
		});
	return MTP_vector<MTPInputPrivacyRule>(std::move(context.result));
}

MTPInputPrivacyKey KeyToTL(UserPrivacy::Key key) {
	using Key = UserPrivacy::Key;
	switch (key) {
	case Key::Calls: return MTP_inputPrivacyKeyPhoneCall();
	case Key::Invites: return MTP_inputPrivacyKeyChatInvite();
	case Key::PhoneNumber: return MTP_inputPrivacyKeyPhoneNumber();
	case Key::AddedByPhone: return MTP_inputPrivacyKeyAddedByPhone();
	case Key::LastSeen: return MTP_inputPrivacyKeyStatusTimestamp();
	case Key::CallsPeer2Peer: return MTP_inputPrivacyKeyPhoneP2P();
	case Key::Forwards: return MTP_inputPrivacyKeyForwards();
	case Key::ProfilePhoto: return MTP_inputPrivacyKeyProfilePhoto();
	case Key::Voices: return MTP_inputPrivacyKeyVoiceMessages();
	case Key::About: return MTP_inputPrivacyKeyAbout();
	case Key::Birthday: return MTP_inputPrivacyKeyBirthday();
	case Key::GiftsAutoSave: return MTP_inputPrivacyKeyStarGiftsAutoSave();
	case Key::NoPaidMessages: return MTP_inputPrivacyKeyNoPaidMessages();
	case Key::SavedMusic: return MTP_inputPrivacyKeySavedMusic();
	}
	Unexpected("Key in Api::UserPrivacy::KetToTL.");
}

std::optional<UserPrivacy::Key> TLToKey(mtpTypeId type) {
	using Key = UserPrivacy::Key;
	switch (type) {
	case mtpc_privacyKeyPhoneNumber:
	case mtpc_inputPrivacyKeyPhoneNumber: return Key::PhoneNumber;
	case mtpc_privacyKeyAddedByPhone:
	case mtpc_inputPrivacyKeyAddedByPhone: return Key::AddedByPhone;
	case mtpc_privacyKeyStatusTimestamp:
	case mtpc_inputPrivacyKeyStatusTimestamp: return Key::LastSeen;
	case mtpc_privacyKeyChatInvite:
	case mtpc_inputPrivacyKeyChatInvite: return Key::Invites;
	case mtpc_privacyKeyPhoneCall:
	case mtpc_inputPrivacyKeyPhoneCall: return Key::Calls;
	case mtpc_privacyKeyPhoneP2P:
	case mtpc_inputPrivacyKeyPhoneP2P: return Key::CallsPeer2Peer;
	case mtpc_privacyKeyForwards:
	case mtpc_inputPrivacyKeyForwards: return Key::Forwards;
	case mtpc_privacyKeyProfilePhoto:
	case mtpc_inputPrivacyKeyProfilePhoto: return Key::ProfilePhoto;
	case mtpc_privacyKeyVoiceMessages:
	case mtpc_inputPrivacyKeyVoiceMessages: return Key::Voices;
	case mtpc_privacyKeyAbout:
	case mtpc_inputPrivacyKeyAbout: return Key::About;
	case mtpc_privacyKeyBirthday:
	case mtpc_inputPrivacyKeyBirthday: return Key::Birthday;
	case mtpc_privacyKeyStarGiftsAutoSave:
	case mtpc_inputPrivacyKeyStarGiftsAutoSave: return Key::GiftsAutoSave;
	case mtpc_privacyKeyNoPaidMessages:
	case mtpc_inputPrivacyKeyNoPaidMessages: return Key::NoPaidMessages;
	case mtpc_privacyKeySavedMusic:
	case mtpc_inputPrivacyKeySavedMusic: return Key::SavedMusic;
	}
	return std::nullopt;
}

} // namespace

UserPrivacy::UserPrivacy(not_null<ApiWrap*> api)
: _session(&api->session())
, _api(&api->instance()) {
}

void UserPrivacy::save(
		Key key,
		const UserPrivacy::Rule &rule) {
	const auto tlKey = KeyToTL(key);
	const auto keyTypeId = tlKey.type();
	const auto it = _privacySaveRequests.find(keyTypeId);
	if (it != _privacySaveRequests.cend()) {
		_api.request(it->second).cancel();
		_privacySaveRequests.erase(it);
	}

	const auto requestId = _api.request(MTPaccount_SetPrivacy(
		tlKey,
		RulesToTL(rule)
	)).done([=](const MTPaccount_PrivacyRules &result) {
		result.match([&](const MTPDaccount_privacyRules &data) {
			_session->data().processUsers(data.vusers());
			_session->data().processChats(data.vchats());
			_privacySaveRequests.remove(keyTypeId);
			apply(keyTypeId, data.vrules(), true);
		});
	}).fail([=](const MTP::Error &error) {
		const auto message = error.type();
		if (message == u"PREMIUM_ACCOUNT_REQUIRED"_q) {
			Settings::ShowPremium(_session, QString());
		}
		_privacySaveRequests.remove(keyTypeId);
	}).send();

	_privacySaveRequests.emplace(keyTypeId, requestId);
}

void UserPrivacy::apply(
		mtpTypeId type,
		const TLRules &rules,
		bool allLoaded) {
	if (const auto key = TLToKey(type)) {
		if (!allLoaded) {
			reload(*key);
			return;
		}
		pushPrivacy(*key, rules);
		if ((*key) == Key::LastSeen) {
			_session->api().updatePrivacyLastSeens();
		}
	}
}

void UserPrivacy::reload(Key key) {
	if (_privacyRequestIds.contains(key)) {
		return;
	}
	const auto requestId = _api.request(MTPaccount_GetPrivacy(
		KeyToTL(key)
	)).done([=](const MTPaccount_PrivacyRules &result) {
		_privacyRequestIds.erase(key);
		result.match([&](const MTPDaccount_privacyRules &data) {
			_session->data().processUsers(data.vusers());
			_session->data().processChats(data.vchats());
			pushPrivacy(key, data.vrules());
		});
	}).fail([=] {
		_privacyRequestIds.erase(key);
	}).send();
	_privacyRequestIds.emplace(key, requestId);
}

void UserPrivacy::pushPrivacy(Key key, const TLRules &rules) {
	const auto &saved
		= (_privacyValues[key] = PrivacyRulesFromTL(rules, _session->data()));
	const auto i = _privacyChanges.find(key);
	if (i != end(_privacyChanges)) {
		i->second.fire_copy(saved);
	}
}

auto UserPrivacy::value(Key key) -> rpl::producer<UserPrivacy::Rule> {
	if (const auto i = _privacyValues.find(key); i != end(_privacyValues)) {
		return _privacyChanges[key].events_starting_with_copy(i->second);
	} else {
		return _privacyChanges[key].events();
	}
}

UserPrivacy::Rule PrivacyRulesFromTL(
		const MTPVector<MTPPrivacyRule> &rules,
		Data::Session &owner) {
	auto result = UserPrivacy::Rule();
	struct Context {
		const TLRules &rules;
		Data::Session &owner;
		UserPrivacy::Rule &result;
		const QVector<MTPlong> *ids = nullptr;
	};
	auto context = Context{ rules, owner, result };
	const auto summary = UserPrivacyBridge::tdesktop_user_privacy_read(
		rules.v.size(),
		&context,
		[](void *opaque, std::size_t index, std::size_t *length) {
			auto &state = *static_cast<Context*>(opaque);
			const auto list = [&](Kind kind, const QVector<MTPlong> &ids) {
				state.ids = &ids;
				*length = ids.size();
				return kind;
			};
			return state.rules.v[index].match(
				[](const MTPDprivacyValueAllowAll &) {
					return Kind::AllowAll;
				}, [](const MTPDprivacyValueAllowContacts &) {
					return Kind::AllowContacts;
				}, [](const MTPDprivacyValueAllowCloseFriends &) {
					return Kind::AllowCloseFriends;
				}, [](const MTPDprivacyValueDisallowAll &) {
					return Kind::DisallowAll;
				}, [](const MTPDprivacyValueDisallowContacts &) {
					return Kind::DisallowContacts;
				}, [](const MTPDprivacyValueAllowPremium &) {
					return Kind::AllowPremium;
				}, [](const MTPDprivacyValueAllowBots &) {
					return Kind::AllowBots;
				}, [](const MTPDprivacyValueDisallowBots &) {
					return Kind::DisallowBots;
				}, [&](const MTPDprivacyValueAllowUsers &data) {
					return list(Kind::AllowUsers, data.vusers().v);
				}, [&](const MTPDprivacyValueAllowChatParticipants &data) {
					return list(Kind::AllowChats, data.vchats().v);
				}, [&](const MTPDprivacyValueDisallowUsers &data) {
					return list(Kind::DisallowUsers, data.vusers().v);
				}, [&](const MTPDprivacyValueDisallowChatParticipants &data) {
					return list(Kind::DisallowChats, data.vchats().v);
				});
		},
		[](void *opaque, Kind kind, std::size_t index) -> std::uintptr_t {
			auto &state = *static_cast<Context*>(opaque);
			const auto &id = (*state.ids)[index];
			if (kind == Kind::AllowUsers || kind == Kind::DisallowUsers) {
				const auto user = state.owner.user(UserId(id.v));
				return reinterpret_cast<std::uintptr_t>(
					static_cast<PeerData*>(user.get()));
			}
			const auto chat = state.owner.chatLoaded(id);
			const auto peer = chat
				? static_cast<PeerData*>(chat)
				: state.owner.channelLoaded(id);
			return peer ? reinterpret_cast<std::uintptr_t>(peer) : 0;
		},
		[](void *opaque, Kind kind, std::uintptr_t identity) {
			auto &state = *static_cast<Context*>(opaque);
			auto &exceptions = (kind == Kind::AllowUsers
				|| kind == Kind::AllowChats)
				? state.result.always
				: state.result.never;
			exceptions.peers.emplace_back(
				reinterpret_cast<PeerData*>(identity));
		});
	result.option = OptionFromKind(summary.option);
	result.always.premiums = summary.allowPremium;
	result.always.miniapps = summary.allowBots;
	result.never.miniapps = summary.disallowBots;
	return result;
}

} // namespace Api
