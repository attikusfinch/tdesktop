/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_emoji_statuses.h"

#include "data/data_emoji_statuses_bridge.h"

#include "apiwrap.h"
#include "base/call_delayed.h"
#include "base/timer_rpl.h"
#include "base/unixtime.h"
#include "data/stickers/data_stickers.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_session.h"
#include "data/data_star_gift.h"
#include "data/data_user.h"
#include "data/data_wall_paper.h"
#include "main/main_session.h"
#include "ui/controls/tabbed_search.h"

#include <optional>

namespace Data {
namespace {

constexpr auto kRefreshDefaultListEach = 60 * 60 * crl::time(1000);
constexpr auto kRecentRequestTimeout = 10 * crl::time(1000);
constexpr auto kEmojiGroups = uint8(6);
constexpr auto kStatusGroups = uint8(7);
constexpr auto kStickerGroups = uint8(8);
constexpr auto kProfilePhotoGroups = uint8(9);

template <typename List, typename Value, typename Convert>
void ReadEntries(
		const List &list,
		std::vector<Value> &output,
		Convert convert,
		EmojiStatusesVisitEntry empty = nullptr) {
	struct Context {
		const List &list;
		std::vector<Value> &output;
		Convert &convert;
		std::optional<Value> value;
	};
	auto context = Context{ list, output, convert, {} };
	tdesktop_emoji_statuses_read_list(
		list.size(),
		&context,
		[](void *opaque, std::size_t index) {
			auto &context = *static_cast<Context*>(opaque);
			context.value = context.convert(*(context.list.begin() + index));
			return context.value.has_value();
		},
		[](void *opaque) {
			auto &context = *static_cast<Context*>(opaque);
			context.output.push_back(std::move(*context.value));
		},
		empty);
}

[[nodiscard]] EmojiStatusCollectible ParseEmojiStatusCollectible(
		const MTPDemojiStatusCollectible &data) {
	return EmojiStatusCollectible{
		.id = data.vcollectible_id().v,
		.documentId = data.vdocument_id().v,
		.title = qs(data.vtitle()),
		.slug = qs(data.vslug()),
		.patternDocumentId = data.vpattern_document_id().v,
		.centerColor = Ui::ColorFromSerialized(data.vcenter_color()),
		.edgeColor = Ui::ColorFromSerialized(data.vedge_color()),
		.patternColor = Ui::ColorFromSerialized(data.vpattern_color()),
		.textColor = Ui::ColorFromSerialized(data.vtext_color()),
	};
}

} // namespace

EmojiStatuses::EmojiStatuses(not_null<Session*> owner)
: _owner(owner)
, _state(tdesktop_emoji_statuses_create())
, _clearingTimer([=] { processClearing(); }) {
	refreshDefault();
	refreshColored();

	base::timer_each(
		kRefreshDefaultListEach
	) | rpl::on_next([=] {
		refreshDefault();
		refreshChannelDefault();
	}, _lifetime);
}

EmojiStatuses::~EmojiStatuses() = default;

void EmojiStatuses::StateDeleter::operator()(EmojiStatusesState *state) const {
	tdesktop_emoji_statuses_destroy(state);
}

Main::Session &EmojiStatuses::session() const {
	return _owner->session();
}

void EmojiStatuses::refreshRecent() {
	requestRecent();
}

void EmojiStatuses::refreshDefault() {
	requestDefault();
}

void EmojiStatuses::refreshColored() {
	requestColored();
}

void EmojiStatuses::refreshChannelDefault() {
	requestChannelDefault();
}

void EmojiStatuses::refreshChannelColored() {
	requestChannelColored();
}

void EmojiStatuses::refreshCollectibles() {
	requestCollectibles();
}

void EmojiStatuses::refreshRecentDelayed() {
	if (!tdesktop_emoji_statuses_schedule_recent(_state.get())) {
		return;
	}
	base::call_delayed(kRecentRequestTimeout, &_owner->session(), [=] {
		if (tdesktop_emoji_statuses_recent_scheduled(_state.get())) {
			requestRecent();
		}
	});
}

const std::vector<EmojiStatusId> &EmojiStatuses::list(Type type) const {
	switch (type) {
	case Type::Recent: return _recent;
	case Type::Default: return _default;
	case Type::Colored: return _colored;
	case Type::ChannelDefault: return _channelDefault;
	case Type::ChannelColored: return _channelColored;
	case Type::Collectibles: return _collectibles;
	}
	Unexpected("Type in EmojiStatuses::list.");
}

EmojiStatusData EmojiStatuses::parse(const MTPEmojiStatus &status) {
	return status.match([](const MTPDemojiStatus &data) {
		return EmojiStatusData{
			.id = { .documentId = data.vdocument_id().v },
			.until = data.vuntil().value_or_empty(),
		};
	}, [&](const MTPDemojiStatusCollectible &data) {
		const auto collectibleId = data.vcollectible_id().v;
		auto &collectible = _collectibleData[collectibleId];
		if (!collectible) {
			collectible = std::make_shared<EmojiStatusCollectible>(
				ParseEmojiStatusCollectible(data));
		}
		return EmojiStatusData{
			.id = { .collectible = collectible },
			.until = data.vuntil().value_or_empty(),
		};
	}, [](const MTPDinputEmojiStatusCollectible &) {
		return EmojiStatusData();
	}, [](const MTPDemojiStatusEmpty &) {
		return EmojiStatusData();
	});
}

rpl::producer<> EmojiStatuses::recentUpdates() const {
	return _recentUpdated.events();
}

rpl::producer<> EmojiStatuses::defaultUpdates() const {
	return _defaultUpdated.events();
}

rpl::producer<> EmojiStatuses::collectiblesUpdates() const {
	return _collectiblesUpdated.events();
}

void EmojiStatuses::registerAutomaticClear(
		not_null<PeerData*> peer,
		TimeId until) {
	tdesktop_emoji_statuses_register_clear(
		_state.get(),
		reinterpret_cast<std::uintptr_t>(peer.get()),
		until,
		this,
		&ReadClock,
		&ClearPeer,
		&SetClearingTimer);
}

TimeId EmojiStatuses::automaticClearAt(not_null<PeerData*> peer) const {
	return tdesktop_emoji_statuses_clear_at(
		_state.get(),
		reinterpret_cast<std::uintptr_t>(peer.get()));
}

auto EmojiStatuses::emojiGroupsValue() const -> rpl::producer<Groups> {
	const_cast<EmojiStatuses*>(this)->requestEmojiGroups();
	return _emojiGroups.data.value();
}

auto EmojiStatuses::statusGroupsValue() const -> rpl::producer<Groups> {
	const_cast<EmojiStatuses*>(this)->requestStatusGroups();
	return _statusGroups.data.value();
}

auto EmojiStatuses::stickerGroupsValue() const -> rpl::producer<Groups> {
	const_cast<EmojiStatuses*>(this)->requestStickerGroups();
	return _stickerGroups.data.value();
}

auto EmojiStatuses::profilePhotoGroupsValue() const
-> rpl::producer<Groups> {
	const_cast<EmojiStatuses*>(this)->requestProfilePhotoGroups();
	return _profilePhotoGroups.data.value();
}

void EmojiStatuses::requestEmojiGroups() {
	requestGroups(kEmojiGroups, &_emojiGroups, [](int32 hash) {
		return MTPmessages_GetEmojiGroups(MTP_int(hash));
	});
}

void EmojiStatuses::requestStatusGroups() {
	requestGroups(kStatusGroups, &_statusGroups, [](int32 hash) {
		return MTPmessages_GetEmojiStatusGroups(MTP_int(hash));
	});
}

void EmojiStatuses::requestStickerGroups() {
	requestGroups(kStickerGroups, &_stickerGroups, [](int32 hash) {
		return MTPmessages_GetEmojiStickerGroups(MTP_int(hash));
	});
}

void EmojiStatuses::requestProfilePhotoGroups() {
	requestGroups(kProfilePhotoGroups, &_profilePhotoGroups, [](int32 hash) {
		return MTPmessages_GetEmojiProfilePhotoGroups(MTP_int(hash));
	});
}

[[nodiscard]] std::vector<Ui::EmojiGroup> GroupsFromTL(
		const MTPDmessages_emojiGroups &data) {
	const auto &list = data.vgroups().v;
	auto result = std::vector<Ui::EmojiGroup>();
	result.reserve(list.size());
	ReadEntries(list, result, [](const auto &group) {
		return group.match([](const MTPDemojiGroupPremium &data) {
			return Ui::EmojiGroup{
				.iconId = QString::number(data.vicon_emoji_id().v),
				.type = Ui::EmojiGroupType::Premium,
			};
		}, [](const auto &data) {
			auto emoticons = ranges::views::all(
				data.vemoticons().v
			) | ranges::views::transform([](const MTPstring &emoticon) {
				return qs(emoticon);
			}) | ranges::to_vector;
			return Ui::EmojiGroup{
				.iconId = QString::number(data.vicon_emoji_id().v),
				.emoticons = std::move(emoticons),
				.type = (MTPDemojiGroupGreeting::Is<decltype(data)>()
					? Ui::EmojiGroupType::Greeting
					: Ui::EmojiGroupType::Normal),
			};
		});
	});
	return result;
}

template <typename MakeRequest>
void EmojiStatuses::requestGroups(
		uint8 slot,
		not_null<GroupsType*> type,
		MakeRequest makeRequest) {
	auto hash = std::uint64_t();
	if (!tdesktop_emoji_statuses_prepare(_state.get(), slot, &hash)) {
		return;
	}
	const auto id = _owner->session().api().request(
		makeRequest(int32(uint32(hash)))
	).done([=](const MTPmessages_EmojiGroups &result) {
		tdesktop_emoji_statuses_finished(_state.get(), slot, false);
		result.match([&](const MTPDmessages_emojiGroups &data) {
			tdesktop_emoji_statuses_set_hash(
				_state.get(), slot, uint32(data.vhash().v));
			type->data = GroupsFromTL(data);
		}, [](const MTPDmessages_emojiGroupsNotModified&) {
		});
	}).fail([=] {
		tdesktop_emoji_statuses_finished(_state.get(), slot, true);
	}).send();
	tdesktop_emoji_statuses_sent(_state.get(), slot, id);
}

TimeId EmojiStatuses::ReadClock(void *) {
	return base::unixtime::now();
}

void EmojiStatuses::ClearPeer(void *, std::uintptr_t peer) {
	reinterpret_cast<PeerData*>(peer)->setEmojiStatus(EmojiStatusId());
}

void EmojiStatuses::SetClearingTimer(void *context, std::int64_t timeout) {
	auto &timer = static_cast<EmojiStatuses*>(context)->_clearingTimer;
	if (timeout) {
		timer.callOnce(timeout);
	} else {
		timer.cancel();
	}
}

void EmojiStatuses::processClearing() {
	tdesktop_emoji_statuses_process_clear(
		_state.get(), this, &ReadClock, &ClearPeer, &SetClearingTimer);
}

std::vector<EmojiStatusId> EmojiStatuses::parse(
		const MTPDaccount_emojiStatuses &data) {
	const auto &list = data.vstatuses().v;
	auto result = std::vector<EmojiStatusId>();
	result.reserve(list.size());
	ReadEntries(list, result, [&](const auto &status)
	-> std::optional<EmojiStatusId> {
		auto parsed = parse(status);
		return parsed.id
			? std::optional(std::move(parsed.id))
			: std::nullopt;
	}, [](void *) {
		LOG(("API Error: empty status in account.emojiStatuses."));
	});
	return result;
}

template <typename MakeRequest>
void EmojiStatuses::requestAccountList(Type type, MakeRequest makeRequest) {
	const auto slot = uint8(type);
	auto hash = std::uint64_t();
	if (!tdesktop_emoji_statuses_prepare(_state.get(), slot, &hash)) {
		return;
	}
	const auto id = _owner->session().api().request(
		makeRequest(MTP_long(hash))
	).done([=](const MTPaccount_EmojiStatuses &result) {
		tdesktop_emoji_statuses_finished(_state.get(), slot, false);
		result.match([&](const MTPDaccount_emojiStatuses &data) {
			tdesktop_emoji_statuses_set_hash(_state.get(), slot, data.vhash().v);
			updateAccountList(type, data);
		}, [](const MTPDaccount_emojiStatusesNotModified &) {
		});
	}).fail([=] {
		tdesktop_emoji_statuses_finished(_state.get(), slot, true);
	}).send();
	tdesktop_emoji_statuses_sent(_state.get(), slot, id);
}

void EmojiStatuses::requestColoredList(Type type, const MTPInputStickerSet &set) {
	const auto slot = uint8(type);
	auto hash = std::uint64_t();
	if (!tdesktop_emoji_statuses_prepare(_state.get(), slot, &hash)) {
		return;
	}
	const auto id = _owner->session().api().request(MTPmessages_GetStickerSet(
		set,
		MTP_int(0)
	)).done([=](const MTPmessages_StickerSet &result) {
		tdesktop_emoji_statuses_finished(_state.get(), slot, false);
		result.match([&](const MTPDmessages_stickerSet &data) {
			updateColoredList(type, data);
			if (type == Type::Colored) {
				refreshCollectibles();
			}
		}, [](const MTPDmessages_stickerSetNotModified &) {
			LOG(("API Error: Unexpected messages.stickerSetNotModified."));
		});
	}).fail([=] {
		tdesktop_emoji_statuses_finished(_state.get(), slot, true);
	}).send();
	tdesktop_emoji_statuses_sent(_state.get(), slot, id);
}

void EmojiStatuses::requestRecent() {
	requestAccountList(Type::Recent, [](const auto &hash) {
		return MTPaccount_GetRecentEmojiStatuses(hash);
	});
}

void EmojiStatuses::requestDefault() {
	requestAccountList(Type::Default, [](const auto &hash) {
		return MTPaccount_GetDefaultEmojiStatuses(hash);
	});
}

void EmojiStatuses::requestColored() {
	requestColoredList(Type::Colored, MTP_inputStickerSetEmojiDefaultStatuses());
}

void EmojiStatuses::requestChannelDefault() {
	requestAccountList(Type::ChannelDefault, [](const auto &hash) {
		return MTPaccount_GetDefaultEmojiStatuses(hash);
	});
}

void EmojiStatuses::requestChannelColored() {
	requestColoredList(
		Type::ChannelColored,
		MTP_inputStickerSetEmojiChannelDefaultStatuses());
}

void EmojiStatuses::requestCollectibles() {
	requestAccountList(Type::Collectibles, [](const auto &hash) {
		return MTPaccount_GetCollectibleEmojiStatuses(hash);
	});
}

void EmojiStatuses::updateAccountList(
		Type type,
		const MTPDaccount_emojiStatuses &data) {
	switch (type) {
	case Type::Recent:
		_recent = parse(data);
		_recentUpdated.fire({});
		return;
	case Type::Default:
		_default = parse(data);
		_defaultUpdated.fire({});
		return;
	case Type::ChannelDefault:
		_channelDefault = parse(data);
		return;
	case Type::Collectibles:
		_collectibles = parse(data);
		_collectiblesUpdated.fire({});
		return;
	case Type::Colored:
	case Type::ChannelColored:
		Unexpected("Type in EmojiStatuses::updateAccountList.");
	}
}

void EmojiStatuses::updateColoredList(
		Type type,
		const MTPDmessages_stickerSet &data) {
	const auto colored = (type == Type::Colored);
	auto &output = colored ? _colored : _channelColored;
	const auto &list = data.vdocuments().v;
	output.clear();
	output.reserve(list.size());
	ReadEntries(list, output, [&](const auto &sticker) {
		return EmojiStatusId{
			.documentId = _owner->processDocument(sticker)->id,
		};
	});
	(colored ? _coloredUpdated : _channelColoredUpdated).fire({});
}

void EmojiStatuses::set(EmojiStatusId id, TimeId until) {
	set(_owner->session().user(), id, until);
}

void EmojiStatuses::set(
		not_null<PeerData*> peer,
		EmojiStatusId id,
		TimeId until) {
	auto &api = _owner->session().api();
	auto &requestId = _sentRequests[peer];
	if (requestId) {
		api.request(base::take(requestId)).cancel();
	}
	peer->setEmojiStatus(id, until);
	const auto send = [&](auto &&request) {
		requestId = api.request(
			std::move(request)
		).done([=] {
			_sentRequests.remove(peer);
		}).fail([=] {
			_sentRequests.remove(peer);
		}).send();
	};
	using EFlag = MTPDemojiStatus::Flag;
	using CFlag = MTPDinputEmojiStatusCollectible::Flag;
	const auto status = !id
		? MTP_emojiStatusEmpty()
		: id.collectible
		? MTP_inputEmojiStatusCollectible(
			MTP_flags(until ? CFlag::f_until : CFlag()),
			MTP_long(id.collectible->id),
			MTP_int(until))
		: MTP_emojiStatus(
			MTP_flags(until ? EFlag::f_until : EFlag()),
			MTP_long(id.documentId),
			MTP_int(until));
	if (peer->isSelf()) {
		send(MTPaccount_UpdateEmojiStatus(status));
	} else if (const auto channel = peer->asChannel()) {
		send(MTPchannels_UpdateEmojiStatus(channel->inputChannel(), status));
	}
}

EmojiStatusId EmojiStatuses::fromUniqueGift(
		const Data::UniqueGift &gift) {
	const auto collectibleId = gift.id;
	auto &collectible = _collectibleData[collectibleId];
	if (!collectible) {
		collectible = std::make_shared<EmojiStatusCollectible>(
			EmojiStatusCollectible{
				.id = gift.id,
				.documentId = gift.model.document->id,
				.title = Data::UniqueGiftName(gift),
				.slug = gift.slug,
				.patternDocumentId = gift.pattern.document->id,
				.centerColor = gift.backdrop.centerColor,
				.edgeColor = gift.backdrop.edgeColor,
				.patternColor = gift.backdrop.patternColor,
				.textColor = gift.backdrop.textColor,
			});
	}
	return { .collectible = collectible };
}

EmojiStatusCollectible *EmojiStatuses::collectibleInfo(CollectibleId id) {
	const auto i = _collectibleData.find(id);
	return (i != end(_collectibleData)) ? i->second.get() : nullptr;
}

} // namespace Data
