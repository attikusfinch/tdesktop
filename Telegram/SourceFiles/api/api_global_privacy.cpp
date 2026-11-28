/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_global_privacy.h"

#include "api/api_global_privacy_bridge.h"

#include "apiwrap.h"
#include "data/components/promo_suggestions.h"
#include "data/data_user.h"
#include "main/main_app_config.h"
#include "main/main_session.h"

namespace Api {
namespace {

using namespace GlobalPrivacyBridge;
using Flag = MTPDglobalPrivacySettings::Flag;
using GiftFlag = MTPDdisallowedGiftsSettings::Flag;

static_assert(std::uint32_t(Flag::f_archive_and_mute_new_noncontact_peers)
	== (1U << 0));
static_assert(std::uint32_t(Flag::f_keep_archived_unmuted)
	== (1U << 1));
static_assert(std::uint32_t(Flag::f_keep_archived_folders)
	== (1U << 2));
static_assert(std::uint32_t(Flag::f_hide_read_marks)
	== (1U << 3));
static_assert(std::uint32_t(Flag::f_new_noncontact_peers_require_premium)
	== (1U << 4));
static_assert(std::uint32_t(Flag::f_noncontact_peers_paid_stars)
	== (1U << 5));
static_assert(std::uint32_t(Flag::f_disallowed_gifts)
	== (1U << 6));
static_assert(std::uint32_t(Flag::f_display_gifts_button)
	== (1U << 7));
static_assert(std::uint32_t(GiftFlag::f_disallow_unlimited_stargifts)
	== (1U << 0));
static_assert(std::uint32_t(GiftFlag::f_disallow_limited_stargifts)
	== (1U << 1));
static_assert(std::uint32_t(GiftFlag::f_disallow_unique_stargifts)
	== (1U << 2));
static_assert(std::uint32_t(GiftFlag::f_disallow_premium_gifts)
	== (1U << 3));
static_assert(std::uint32_t(GiftFlag::f_disallow_stargifts_from_channels)
	== (1U << 4));
static_assert(std::uint8_t(UnarchiveOnNewMessage::None) == 0);
static_assert(std::uint8_t(UnarchiveOnNewMessage::NotInFoldersUnmuted) == 1);
static_assert(std::uint8_t(UnarchiveOnNewMessage::AnyUnmuted) == 2);
static_assert(std::uint8_t(DisallowedGiftType::Limited) == 1);
static_assert(std::uint8_t(DisallowedGiftType::Unlimited) == 2);
static_assert(std::uint8_t(DisallowedGiftType::Unique) == 4);
static_assert(std::uint8_t(DisallowedGiftType::FromChannels) == 8);
static_assert(std::uint8_t(DisallowedGiftType::Premium) == 16);
static_assert(std::uint8_t(DisallowedGiftType::SendHide) == 32);
static_assert(UserId::kShift == 0);
static_assert(ChatId::kShift == 1);
static_assert(ChannelId::kShift == 2);

[[nodiscard]] PeerId PaidPeerId(PaidPeer kind, std::uint64_t id = 0) {
	return PeerId(PeerIdHelper(
		td_global_privacy_paid_peer(std::uint8_t(kind), id)));
}

} // namespace

PeerId ParsePaidReactionShownPeer(
		not_null<Main::Session*> session,
		const MTPPaidReactionPrivacy &value) {
	return value.match([&](const MTPDpaidReactionPrivacyDefault &) {
		return PaidPeerId(PaidPeer::Self, session->userPeerId().value);
	}, [](const MTPDpaidReactionPrivacyAnonymous &) {
		return PaidPeerId(PaidPeer::Anonymous);
	}, [&](const MTPDpaidReactionPrivacyPeer &data) {
		return data.vpeer().match([&](const MTPDinputPeerSelf &) {
			return PaidPeerId(PaidPeer::Self, session->userPeerId().value);
		}, [](const MTPDinputPeerUser &data) {
			return PaidPeerId(PaidPeer::User, data.vuser_id().v);
		}, [](const MTPDinputPeerChat &data) {
			return PaidPeerId(PaidPeer::Chat, data.vchat_id().v);
		}, [](const MTPDinputPeerChannel &data) {
			return PaidPeerId(PaidPeer::Channel, data.vchannel_id().v);
		}, [](const MTPDinputPeerUserFromMessage &data) -> PeerId {
			Unexpected("From message peer in ParsePaidReactionShownPeer.");
		}, [](const MTPDinputPeerChannelFromMessage &data) -> PeerId {
			Unexpected("From message peer in ParsePaidReactionShownPeer.");
		}, [](const MTPDinputPeerEmpty &) -> PeerId {
			Unexpected("Empty peer in ParsePaidReactionShownPeer.");
		});
	});
}

GlobalPrivacy::GlobalPrivacy(not_null<ApiWrap*> api)
: _session(&api->session())
, _api(&api->instance()) {
}

void GlobalPrivacy::reload(Fn<void()> callback) {
	if (callback) {
		_callbacks.push_back(std::move(callback));
	}
	if (_requestId) {
		return;
	}
	_requestId = _api.request(MTPaccount_GetGlobalPrivacySettings(
	)).done([=](const MTPGlobalPrivacySettings &result) {
		_requestId = 0;
		apply(result);
		for (const auto &callback : base::take(_callbacks)) {
			callback();
		}
	}).fail([=] {
		_requestId = 0;
		for (const auto &callback : base::take(_callbacks)) {
			callback();
		}
	}).send();

	_session->appConfig().value(
	) | rpl::on_next([=] {
		_showArchiveAndMute = _session->appConfig().get<bool>(
			u"autoarchive_setting_available"_q,
			false);
	}, _session->lifetime());
}

bool GlobalPrivacy::archiveAndMuteCurrent() const {
	return _archiveAndMute.current();
}

rpl::producer<bool> GlobalPrivacy::archiveAndMute() const {
	return _archiveAndMute.value();
}

UnarchiveOnNewMessage GlobalPrivacy::unarchiveOnNewMessageCurrent() const {
	return _unarchiveOnNewMessage.current();
}

auto GlobalPrivacy::unarchiveOnNewMessage() const
-> rpl::producer<UnarchiveOnNewMessage> {
	return _unarchiveOnNewMessage.value();
}

rpl::producer<bool> GlobalPrivacy::showArchiveAndMute() const {
	using namespace rpl::mappers;

	return rpl::combine(
		archiveAndMute(),
		_showArchiveAndMute.value(),
		_1 || _2);
}

rpl::producer<> GlobalPrivacy::suggestArchiveAndMute() const {
	return _session->promoSuggestions().requested(u"AUTOARCHIVE_POPULAR"_q);
}

void GlobalPrivacy::dismissArchiveAndMuteSuggestion() {
	_session->promoSuggestions().dismiss(u"AUTOARCHIVE_POPULAR"_q);
}

void GlobalPrivacy::updateHideReadTime(bool hide) {
	update(
		archiveAndMuteCurrent(),
		unarchiveOnNewMessageCurrent(),
		hide,
		newRequirePremiumCurrent(),
		newChargeStarsCurrent(),
		disallowedGiftTypesCurrent());
}

bool GlobalPrivacy::hideReadTimeCurrent() const {
	return _hideReadTime.current();
}

rpl::producer<bool> GlobalPrivacy::hideReadTime() const {
	return _hideReadTime.value();
}

bool GlobalPrivacy::newRequirePremiumCurrent() const {
	return _newRequirePremium.current();
}

rpl::producer<bool> GlobalPrivacy::newRequirePremium() const {
	return _newRequirePremium.value();
}

int GlobalPrivacy::newChargeStarsCurrent() const {
	return _newChargeStars.current();
}

rpl::producer<int> GlobalPrivacy::newChargeStars() const {
	return _newChargeStars.value();
}

void GlobalPrivacy::updateMessagesPrivacy(
		bool requirePremium,
		int chargeStars) {
	update(
		archiveAndMuteCurrent(),
		unarchiveOnNewMessageCurrent(),
		hideReadTimeCurrent(),
		requirePremium,
		chargeStars,
		disallowedGiftTypesCurrent());
}

DisallowedGiftTypes GlobalPrivacy::disallowedGiftTypesCurrent() const {
	return _disallowedGiftTypes.current();
}

auto GlobalPrivacy::disallowedGiftTypes() const
		-> rpl::producer<DisallowedGiftTypes> {
	return _disallowedGiftTypes.value();
}

void GlobalPrivacy::updateDisallowedGiftTypes(DisallowedGiftTypes types) {
	update(
		archiveAndMuteCurrent(),
		unarchiveOnNewMessageCurrent(),
		hideReadTimeCurrent(),
		newRequirePremiumCurrent(),
		newChargeStarsCurrent(),
		types);
}

void GlobalPrivacy::loadPaidReactionShownPeer() {
	if (_paidReactionShownPeerLoaded) {
		return;
	}
	_paidReactionShownPeerLoaded = true;
	_api.request(MTPmessages_GetPaidReactionPrivacy(
	)).done([=](const MTPUpdates &result) {
		_session->api().applyUpdates(result);
	}).send();
}

void GlobalPrivacy::updatePaidReactionShownPeer(PeerId shownPeer) {
	_paidReactionShownPeer = shownPeer;
}

PeerId GlobalPrivacy::paidReactionShownPeerCurrent() const {
	return _paidReactionShownPeer.current();
}

void GlobalPrivacy::updateArchiveAndMute(bool value) {
	update(
		value,
		unarchiveOnNewMessageCurrent(),
		hideReadTimeCurrent(),
		newRequirePremiumCurrent(),
		newChargeStarsCurrent(),
		disallowedGiftTypesCurrent());
}

void GlobalPrivacy::updateUnarchiveOnNewMessage(
		UnarchiveOnNewMessage value) {
	update(
		archiveAndMuteCurrent(),
		value,
		hideReadTimeCurrent(),
		newRequirePremiumCurrent(),
		newChargeStarsCurrent(),
		disallowedGiftTypesCurrent());
}

void GlobalPrivacy::update(
		bool archiveAndMute,
		UnarchiveOnNewMessage unarchiveOnNewMessage,
		bool hideReadTime,
		bool newRequirePremium,
		int newChargeStars,
		DisallowedGiftTypes disallowedGiftTypes) {
	_api.request(_requestId).cancel();
	const auto newRequirePremiumAllowed = _session->premium()
		|| _session->appConfig().newRequirePremiumFree();
	const auto requested = GlobalPrivacyBridge::Settings{
		newChargeStars,
		std::uint8_t(unarchiveOnNewMessage),
		disallowedGiftTypes.value(),
		archiveAndMute,
		hideReadTime,
		newRequirePremium,
	};
	const auto wire = td_global_privacy_encode(
		requested,
		newRequirePremiumAllowed);
	const auto typesWas = _disallowedGiftTypes.current();
	const auto typesChanged = (typesWas != disallowedGiftTypes);
	_requestId = _api.request(MTPaccount_SetGlobalPrivacySettings(
		MTP_globalPrivacySettings(
			MTP_flags(base::flags<Flag>::from_raw(wire.settings)),
			MTP_long(newChargeStars),
			MTP_disallowedGiftsSettings(
				MTP_flags(base::flags<GiftFlag>::from_raw(wire.gifts))))
	)).done([=](const MTPGlobalPrivacySettings &result) {
		_requestId = 0;
		apply(result);
		if (typesChanged) {
			_session->user()->updateFullForced();
		}
	}).fail([=](const MTP::Error &error) {
		_requestId = 0;
		if (error.type() == u"PREMIUM_ACCOUNT_REQUIRED"_q) {
			const auto retry = td_global_privacy_premium_retry(requested);
			update(
				retry.archive,
				UnarchiveOnNewMessage(retry.unarchive),
				retry.hideReadTime,
				retry.requirePremium,
				retry.chargeStars,
				DisallowedGiftTypes::from_raw(retry.gifts));
		}
	}).send();
	_archiveAndMute = archiveAndMute;
	_unarchiveOnNewMessage = unarchiveOnNewMessage;
	_hideReadTime = hideReadTime;
	_newRequirePremium = newRequirePremium;
	_newChargeStars = newChargeStars;
	_disallowedGiftTypes = disallowedGiftTypes;
}

void GlobalPrivacy::apply(const MTPGlobalPrivacySettings &settings) {
	const auto &data = settings.data();
	const auto flags = std::uint32_t(data.vflags().v.value());
	const auto decoded = td_global_privacy_decode(flags);
	_archiveAndMute = decoded.archive;
	_unarchiveOnNewMessage = UnarchiveOnNewMessage(decoded.unarchive);
	_hideReadTime = decoded.hideReadTime;
	_newRequirePremium = decoded.requirePremium;
	_newChargeStars = data.vnoncontact_peers_paid_stars().value_or_empty();
	const auto gifts = data.vdisallowed_gifts();
	_disallowedGiftTypes = DisallowedGiftTypes::from_raw(
		td_global_privacy_decode_gifts(
			flags,
			gifts ? std::uint32_t(gifts->data().vflags().v.value()) : 0));
}

} // namespace Api
