/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/reactions/history_view_reactions_list.h"

#include "api/api_who_reacted.h"
#include "boxes/peers/prepare_short_info_box.h"
#include "boxes/moderate_messages_box.h"
#include "boxes/peer_list_box.h"
#include "data/stickers/data_custom_emoji.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_message_reaction_id.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/view/reactions/history_view_reactions_tabs.h"
#include "history/view/reactions/reaction_participants_bridge.h"
#include "history/history.h"
#include "history/history_item.h"
#include "info/profile/info_profile_widget.h"
#include "info/info_memento.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/controls/who_reacted_context_action.h"
#include "ui/layers/generic_box.h"
#include "ui/text/text_custom_emoji.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/widgets/menu/menu_add_action_callback_factory.h"
#include "ui/widgets/popup_menu.h"
#include "ui/painter.h"
#include "window/window_session_controller.h"

#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

namespace HistoryView::Reactions {
namespace {

using namespace ParticipantsBridge;

using ::Data::ReactionId;

class Row final : public PeerListRow {
public:
	Row(
		uint64 id,
		not_null<PeerData*> peer,
		const Ui::Text::CustomEmojiFactory &factory,
		ReactionId reaction,
		QStringView reactionEntityData,
		Fn<void(Row*)> repaint,
		Fn<bool()> paused);

	[[nodiscard]] const ReactionId &reaction() const;
	[[nodiscard]] bool isReactionRow() const;

	QSize rightActionSize() const override;
	QMargins rightActionMargins() const override;
	bool rightActionDisabled() const override;
	void rightActionPaint(
		Painter &p,
		int x,
		int y,
		int outerWidth,
		bool selected,
		bool actionSelected) override;

private:
	ReactionId _reaction;
	std::unique_ptr<Ui::Text::CustomEmoji> _custom;
	Fn<bool()> _paused;

};

class Controller final : public PeerListController {
public:
	Controller(
		not_null<Window::SessionNavigation*> window,
		FullMsgId itemId,
		const ReactionId &selected,
		rpl::producer<ReactionId> switches,
		std::shared_ptr<Api::WhoReadList> whoReadIds);

	Main::Session &session() const override;
	void prepare() override;
	void rowClicked(not_null<PeerListRow*> row) override;
	base::unique_qptr<Ui::PopupMenu> rowContextMenu(
		QWidget *parent,
		not_null<PeerListRow*> row) override;
	void loadMoreRows() override;

	std::unique_ptr<PeerListRow> createRestoredRow(
		not_null<PeerData*> peer) override;

	std::unique_ptr<PeerListState> saveState() const override;
	void restoreState(std::unique_ptr<PeerListState> state) override;

private:
	struct SavedState : SavedStateBase {
		Pointer participants;
		std::vector<ReactionId> reactions;
		QString allOffset;
		QString filteredOffset;
		bool wasLoading = false;
	};

	[[nodiscard]] std::size_t reactionToken(const ReactionId &reaction) const;
	void fillWhoRead();
	void loadMore(bool more = false);
	bool appendRow(not_null<PeerData*> peer, ReactionId reaction);
	std::unique_ptr<PeerListRow> createRow(
		not_null<PeerData*> peer,
		ReactionId reaction) const;
	void showReaction(const ReactionId &reaction);
	void applyReactionsRemoved(const Data::ReactionsRemoved &update);

	[[nodiscard]] uint64 id(
		not_null<PeerData*> peer,
		const ReactionId &reaction) const;

	const not_null<Window::SessionNavigation*> _window;
	const not_null<PeerData*> _peer;
	const FullMsgId _itemId;
	const Ui::Text::CustomEmojiFactory _factory;
	const std::shared_ptr<Api::WhoReadList> _whoReadIds;
	const std::vector<not_null<PeerData*>> _whoRead;
	MTP::Sender _api;

	mutable std::vector<ReactionId> _reactions = {
		ReactionId(),
		ReactionId{ u"read"_q },
	};
	Pointer _participants;
	QString _allOffset;
	QString _filteredOffset;

	mtpRequestId _loadRequestId = 0;

};

[[nodiscard]] std::vector<not_null<PeerData*>> ResolveWhoRead(
		not_null<Window::SessionNavigation*> window,
		const std::shared_ptr<Api::WhoReadList> &whoReadIds) {
	if (!whoReadIds || whoReadIds->list.empty()) {
		return {};
	}
	auto result = std::vector<not_null<PeerData*>>();
	const auto &owner = window->session().data();
	for (const auto &peerWithDate : whoReadIds->list) {
		if (const auto peer = owner.peerLoaded(peerWithDate.peer)) {
			result.push_back(peer);
		}
	}
	return result;
}

Row::Row(
	uint64 id,
	not_null<PeerData*> peer,
	const Ui::Text::CustomEmojiFactory &factory,
	ReactionId reaction,
	QStringView reactionEntityData,
	Fn<void(Row*)> repaint,
	Fn<bool()> paused)
: PeerListRow(peer, id)
, _reaction(std::move(reaction))
, _custom(reactionEntityData.isEmpty()
	? nullptr
	: factory(reactionEntityData, { .repaint = [=] { repaint(this); } }))
, _paused(std::move(paused)) {
}

const ReactionId &Row::reaction() const {
	return _reaction;
}

bool Row::isReactionRow() const {
	return !_reaction.empty();
}

QSize Row::rightActionSize() const {
	const auto size = Ui::Emoji::GetSizeNormal() / style::DevicePixelRatio();
	return _custom ? QSize(size, size) : QSize();
}

QMargins Row::rightActionMargins() const {
	if (!_custom) {
		return QMargins();
	}
	const auto size = Ui::Emoji::GetSizeNormal() / style::DevicePixelRatio();
	return QMargins(
		size / 2,
		(st::defaultPeerList.item.height - size) / 2,
		(size * 3) / 2,
		0);
}

bool Row::rightActionDisabled() const {
	return true;
}

void Row::rightActionPaint(
		Painter &p,
		int x,
		int y,
		int outerWidth,
		bool selected,
		bool actionSelected) {
	if (!_custom) {
		return;
	}
	const auto size = Ui::Emoji::GetSizeNormal() / style::DevicePixelRatio();
	const auto skip = (size - Ui::Text::AdjustCustomEmojiSize(size)) / 2;
	_custom->paint(p, {
		.textColor = st::windowFg->c,
		.now = crl::now(),
		.position = { x + skip, y + skip },
		.paused = _paused(),
	});
}

Controller::Controller(
	not_null<Window::SessionNavigation*> window,
	FullMsgId itemId,
	const ReactionId &selected,
	rpl::producer<ReactionId> switches,
	std::shared_ptr<Api::WhoReadList> whoReadIds)
: _window(window)
, _peer(window->session().data().peer(itemId.peer))
, _itemId(itemId)
, _factory(Data::ReactedMenuFactory(&window->session()))
, _whoReadIds(whoReadIds)
, _whoRead(ResolveWhoRead(window, _whoReadIds))
, _api(&window->session().mtp())
, _participants(td_reaction_participants_new(reactionToken(selected))) {
	std::move(
		switches
	) | rpl::filter([=](const ReactionId &reaction) {
		const auto shown = td_reaction_participants_shown(_participants.get());
		return (_reactions[shown] != reaction);
	}) | rpl::on_next([=](const ReactionId &reaction) {
		showReaction(reaction);
	}, lifetime());
	session().data().reactionsRemoved(
	) | rpl::filter([=](const Data::ReactionsRemoved &update) {
		return ((update.peer == _peer) || (update.peer->id == _peer->id))
			&& (!update.msgId || update.msgId == _itemId.msg);
	}) | rpl::on_next([=](const Data::ReactionsRemoved &update) {
		applyReactionsRemoved(update);
	}, lifetime());
}

Main::Session &Controller::session() const {
	return _window->session();
}

void Controller::prepare() {
	if (td_reaction_participants_shown(_participants.get()) == kRead) {
		fillWhoRead();
		setDescriptionText(QString());
	} else {
		setDescriptionText(tr::lng_contacts_loading(tr::now));
	}
	delegate()->peerListRefreshRows();
	loadMore();
}

void Controller::showReaction(const ReactionId &reaction) {
	const auto state = _participants.get();
	if (_reactions[td_reaction_participants_shown(state)] == reaction) {
		return;
	}

	_api.request(base::take(_loadRequestId)).cancel();
	while (const auto count = delegate()->peerListFullRowsCount()) {
		delegate()->peerListRemoveRow(delegate()->peerListRowAt(count - 1));
	}

	const auto token = reactionToken(reaction);
	const auto resetOffset = td_reaction_participants_select(state, token);
	if (token == kRead) {
		fillWhoRead();
	} else {
		const auto count = td_reaction_participants_cached_count(state);
		for (auto i = std::size_t(0); i != count; ++i) {
			const auto entry = td_reaction_participants_cached_row(state, i);
			appendRow(
				session().data().peer(PeerIdHelper{ entry.peer }),
				_reactions[entry.reaction]);
		}
		if (resetOffset) {
			_filteredOffset = QString();
		}
	}
	loadMore();
	setDescriptionText(delegate()->peerListFullRowsCount()
		? QString()
		: tr::lng_contacts_loading(tr::now));
	delegate()->peerListRefreshRows();
}

void Controller::applyReactionsRemoved(
		const Data::ReactionsRemoved &update) {
	const auto participantId = update.participant->id;

	auto removed = td_reaction_participants_remove(
		_participants.get(),
		participantId.value);
	for (auto i = delegate()->peerListFullRowsCount(); i != 0;) {
		const auto row = delegate()->peerListRowAt(--i);
		if (row->peer()->id == participantId
			&& static_cast<Row*>(row.get())->isReactionRow()) {
			delegate()->peerListRemoveRow(row);
			removed = true;
		}
	}
	if (removed) {
		setDescriptionText(QString());
		delegate()->peerListRefreshRows();
	}
}

uint64 Controller::id(
		not_null<PeerData*> peer,
		const ReactionId &reaction) const {
	return td_reaction_participants_id(
		_participants.get(),
		peer->id.value,
		reactionToken(reaction));
}

std::size_t Controller::reactionToken(const ReactionId &reaction) const {
	const auto i = ranges::find(_reactions, reaction);
	if (i != end(_reactions)) {
		return i - begin(_reactions);
	}
	_reactions.push_back(reaction);
	return _reactions.size() - 1;
}

void Controller::fillWhoRead() {
	for (const auto &peer : _whoRead) {
		appendRow(peer, ReactionId());
	}
}

void Controller::loadMoreRows() {
	loadMore(true);
}

std::unique_ptr<PeerListRow> Controller::createRestoredRow(
		not_null<PeerData*> peer) {
	const auto token = td_reaction_participants_restore_reaction(
		_participants.get(),
		peer->id.value);
	return createRow(peer, _reactions[token]);
}

std::unique_ptr<PeerListState> Controller::saveState() const {
	auto result = PeerListController::saveState();

	auto my = std::make_unique<SavedState>();
	my->participants.reset(td_reaction_participants_clone(_participants.get()));
	my->reactions = _reactions;
	my->allOffset = _allOffset;
	my->filteredOffset = _filteredOffset;
	my->wasLoading = (_loadRequestId != 0);
	result->controllerState = std::move(my);
	return result;
}

void Controller::restoreState(std::unique_ptr<PeerListState> state) {
	auto typeErasedState = state
		? state->controllerState.get()
		: nullptr;
	if (const auto my = dynamic_cast<SavedState*>(typeErasedState)) {
		if (const auto requestId = base::take(_loadRequestId)) {
			_api.request(requestId).cancel();
		}
		_participants = std::move(my->participants);
		_reactions = std::move(my->reactions);
		_allOffset = std::move(my->allOffset);
		_filteredOffset = std::move(my->filteredOffset);
		if (my->wasLoading) {
			loadMoreRows();
		}
		PeerListController::restoreState(std::move(state));
		if (delegate()->peerListFullRowsCount()) {
			setDescriptionText(QString());
			delegate()->peerListRefreshRows();
		}
	}
}

void Controller::loadMore(bool more) {
	const auto page = td_reaction_participants_page(
		_participants.get(),
		more,
		_loadRequestId != 0,
		!_allOffset.isEmpty(),
		!_filteredOffset.isEmpty());
	if (!page.limit) {
		return;
	}
	_api.request(_loadRequestId).cancel();

	const auto filtered = (page.reaction != kAll);
	const auto &reaction = _reactions[page.reaction];
	const auto &offset = filtered ? _filteredOffset : _allOffset;

	using Flag = MTPmessages_GetMessageReactionsList::Flag;
	const auto flags = Flag(0)
		| (offset.isEmpty() ? Flag(0) : Flag::f_offset)
		| (filtered ? Flag::f_reaction : Flag(0));
	_loadRequestId = _api.request(MTPmessages_GetMessageReactionsList(
		MTP_flags(flags),
		_peer->input(),
		MTP_int(_itemId.msg),
		Data::ReactionToMTP(reaction),
		MTP_string(offset),
		MTP_int(page.limit)
	)).done([=](const MTPmessages_MessageReactionsList &result) {
		_loadRequestId = 0;
		const auto shown = (page.reaction
			== td_reaction_participants_shown(_participants.get()));
		result.match([&](const MTPDmessages_messageReactionsList &data) {
			const auto sessionData = &session().data();
			sessionData->processUsers(data.vusers());
			sessionData->processChats(data.vchats());
			(filtered ? _filteredOffset : _allOffset)
				= data.vnext_offset().value_or_empty();
			for (const auto &reaction : data.vreactions().v) {
				reaction.match([&](const MTPDmessagePeerReaction &data) {
					const auto peer = sessionData->peerLoaded(
						peerFromMTP(data.vpeer_id()));
					if (!peer) {
						return;
					}
					const auto reaction = Data::ReactionFromMTP(
						data.vreaction());
					const auto appended = shown && appendRow(peer, reaction);
					td_reaction_participants_apply(
						_participants.get(),
						page.reaction,
						{ peer->id.value, reactionToken(reaction) },
						shown,
						appended);
				});
			}
		});
		if (shown) {
			setDescriptionText(QString());
			delegate()->peerListRefreshRows();
		}
	}).send();
}

void Controller::rowClicked(not_null<PeerListRow*> row) {
	const auto window = _window;
	const auto peer = row->peer();
	const auto originPeer = _peer;
	const auto originMsgId = _itemId.msg;
	const auto reactionRow = static_cast<Row*>(row.get())->isReactionRow();
	crl::on_main(window, [=] {
		ShowReactionParticipantInfo(
			window,
			peer,
			originPeer,
			originMsgId,
			reactionRow);
	});
}

base::unique_qptr<Ui::PopupMenu> Controller::rowContextMenu(
		QWidget *parent,
		not_null<PeerListRow*> row) {
	const auto reactionRow = static_cast<Row*>(row.get());
	const auto participant = row->peer();
	if (!reactionRow->isReactionRow()
		|| participant->isSelf()
		|| !CanModerateReactionByDeleteMessages(_peer)) {
		return nullptr;
	}
	const auto reaction = reactionRow->reaction();

	auto result = base::make_unique_q<Ui::PopupMenu>(
		parent,
		st::popupMenuWithIcons);
	Ui::Menu::CreateAddActionCallback(result.get())({
		.text = tr::lng_context_delete_this_reaction(tr::now),
		.handler = [=] {
			ShowModerateReactionBox(
				_window->parentController(),
				_peer,
				_itemId.msg,
				participant,
				reaction);
		},
		.icon = &st::menuIconDeleteAttention,
		.isAttention = true,
	});
	return result;
}

bool Controller::appendRow(not_null<PeerData*> peer, ReactionId reaction) {
	if (delegate()->peerListFindRow(id(peer, reaction))) {
		return false;
	}
	delegate()->peerListAppendRow(createRow(peer, reaction));
	return true;
}

std::unique_ptr<PeerListRow> Controller::createRow(
		not_null<PeerData*> peer,
		ReactionId reaction) const {
	return std::make_unique<Row>(
		id(peer, reaction),
		peer,
		_factory,
		reaction,
		Data::ReactionEntityData(reaction),
		[=](Row *row) { delegate()->peerListUpdateRow(row); },
		[=] { return _window->parentController()->isGifPausedAtLeastFor(
			Window::GifPauseReason::Layer); });
}

} // namespace

bool CanModerateReactionByDeleteMessages(not_null<PeerData*> originPeer) {
	if (const auto chat = originPeer->asChat()) {
		return chat->canDeleteMessages();
	} else if (const auto channel = originPeer->asChannel()) {
		return channel->canDeleteMessages();
	}
	return false;
}

void ShowModerateReactionBox(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> originPeer,
		MsgId originMsgId,
		not_null<PeerData*> participant) {
	ShowModerateReactionBox(
		controller,
		originPeer,
		originMsgId,
		participant,
		Data::ReactionId());
}

void ShowModerateReactionBox(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> originPeer,
		MsgId originMsgId,
		not_null<PeerData*> participant,
		Data::ReactionId reaction) {
	controller->show(Box(
		CreateModerateMessagesBox,
		ModerateMessagesBoxEntry{
			.reaction = ModerateReactionEntry{
				.peer = originPeer,
				.msgId = originMsgId,
				.participant = participant,
				.reaction = std::move(reaction),
			},
		},
		nullptr,
		DefaultModerateMessagesBoxOptions()));
}

void ShowReactionParticipantInfo(
		not_null<Window::SessionNavigation*> window,
		not_null<PeerData*> participant,
		not_null<PeerData*> originPeer,
		MsgId originMsgId,
		bool reactionRow) {
	if (!reactionRow) {
		window->showPeerInfo(participant);
		return;
	}
	const auto migrated = participant->migrateFrom();
	auto memento = std::make_shared<Info::Memento>(
		std::vector<std::shared_ptr<Info::ContentMemento>>{
		std::make_shared<Info::Profile::Memento>(
			participant,
			migrated ? migrated->id : PeerId(),
			Info::Profile::Origin{
				Info::Profile::GroupReactionOrigin{ originPeer, originMsgId },
			}),
	});
	window->showSection(std::move(memento));
}

Data::ReactionId DefaultSelectedTab(
		not_null<HistoryItem*> item,
		std::shared_ptr<Api::WhoReadList> whoReadIds) {
	return DefaultSelectedTab(item, {}, std::move(whoReadIds));
}

Data::ReactionId DefaultSelectedTab(
		not_null<HistoryItem*> item,
		Data::ReactionId selected,
		std::shared_ptr<Api::WhoReadList> whoReadIds) {
	const auto proj = &Data::MessageReaction::id;
	const auto tab = td_reaction_participants_default(
		ranges::contains(item->reactions(), selected, proj),
		selected.empty(),
		whoReadIds && !whoReadIds->list.empty());
	if (tab == kRead) {
		return ReactionId{ u"read"_q };
	}
	return (tab == kAll) ? ReactionId() : selected;
}

not_null<Tabs*> CreateReactionsTabs(
		not_null<QWidget*> parent,
		not_null<Window::SessionNavigation*> window,
		FullMsgId itemId,
		Data::ReactionId selected,
		std::shared_ptr<Api::WhoReadList> whoReadIds) {
	const auto item = window->session().data().message(itemId);
	auto map = item
		? item->reactions()
		: std::vector<Data::MessageReaction>();
	if (whoReadIds && !whoReadIds->list.empty()) {
		map.push_back({
			.id = Data::ReactionId{ u"read"_q },
			.count = int(whoReadIds->list.size()),
		});
	}
	return CreateTabs(
		parent,
		Data::ReactedMenuFactory(&window->session()),
		[=] { return window->parentController()->isGifPausedAtLeastFor(
			Window::GifPauseReason::Layer); },
		map,
		selected,
		whoReadIds ? whoReadIds->type : Ui::WhoReadType::Reacted);
}

PreparedFullList FullListController(
		not_null<Window::SessionNavigation*> window,
		FullMsgId itemId,
		Data::ReactionId selected,
		std::shared_ptr<Api::WhoReadList> whoReadIds) {
	Expects(IsServerMsgId(itemId.msg));

	const auto tab = std::make_shared<
		rpl::event_stream<Data::ReactionId>>();
	return {
		.controller = std::make_unique<Controller>(
			window,
			itemId,
			selected,
			tab->events(),
			whoReadIds),
		.switchTab = [=](Data::ReactionId id) { tab->fire_copy(id); },
	};
}

} // namespace HistoryView::Reactions
