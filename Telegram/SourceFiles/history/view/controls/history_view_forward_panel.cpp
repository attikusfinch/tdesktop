/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/controls/history_view_forward_panel.h"

#include "history/view/controls/forward_panel_bridge.h"

#include "apiwrap.h"
#include "boxes/peer_list_controllers.h"
#include "core/ui_integration.h"
#include "data/data_changes.h"
#include "data/data_forum_topic.h"
#include "data/data_media_types.h"
#include "data/data_saved_sublist.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/view/history_view_item_preview.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/history_item_helpers.h"
#include "iv/editor/iv_editor_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/chat/forward_options_box.h"
#include "ui/effects/spoiler_mess.h"
#include "ui/text/text_options.h"
#include "ui/text/text_utilities.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "window/window_peer_menu.h"
#include "window/window_session_controller.h"

#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"

namespace HistoryView::Controls {
namespace {

constexpr auto kUnknownVersion = -1;
using namespace ForwardPanelBridge;
using Options = Data::ForwardOptions;

static_assert(int(Options::PreserveInfo) == 0);
static_assert(int(Options::NoSenderNames) == 1);
static_assert(int(Options::NoNamesAndCaptions) == 2);

struct PreviewAuthors {
	const HistoryItemsList &items;
	std::vector<QString> names;
	QString fullname;
	PeerData *peer = nullptr;
	const HiddenSenderInfo *hidden = nullptr;
};

int ReadNameVersion(const void *context, std::size_t index) {
	const auto item = (*static_cast<const HistoryItemsList*>(context))[index];
	if (const auto from = item->originalSender()) {
		return from->nameVersion();
	} else if (item->originalHiddenSenderInfo()) {
		return 1;
	}
	Unexpected("Corrupt forwarded information in message.");
}

void ReadPreviewAuthor(void *context, std::size_t index, AuthorKey *key) {
	const auto authors = static_cast<PreviewAuthors*>(context);
	const auto item = authors->items[index];
	authors->peer = item->originalSender();
	if (authors->peer) {
		key->peer = authors->peer;
	} else if ((authors->hidden = item->originalHiddenSenderInfo())) {
		const auto &name = authors->hidden->name;
		key->hidden = name.utf16();
		key->hiddenSize = name.size();
	} else {
		Unexpected("Corrupt forwarded information in message.");
	}
}

void AppendPreviewAuthor(void *context) {
	const auto authors = static_cast<PreviewAuthors*>(context);
	if (const auto peer = authors->peer) {
		authors->names.push_back(peer->shortName());
		authors->fullname = peer->name();
	} else {
		authors->names.push_back(authors->hidden->firstName);
		authors->fullname = authors->hidden->name;
	}
}

bool ReadAllDropped(const void *context) {
	return HasOnlyDroppedForwardedInfo(
		*static_cast<const HistoryItemsList*>(context));
}

bool CheckItemRule(const HistoryItemsList &items, ItemRule rule) {
	return td_forward_panel_item_rule(
		items.size(),
		&items,
		rule,
		[](const void *context, std::size_t index, ItemRule rule) {
			const auto item = (*static_cast<const HistoryItemsList*>(context))[index];
			switch (rule) {
			case ItemRule::Forced:
				if (const auto media = item->media()) {
					return media->forceForwardedInfo();
				}
				return false;
			case ItemRule::Dropped:
				return !item->isSavedMusicItem() && item->computeDropForwardedInfo();
			case ItemRule::DropSetting:
				return !item->computeDropForwardedInfo();
			case ItemRule::RichPage:
				return bool(item->richPage());
			}
			Unexpected("Unknown forward item rule.");
		});
}

struct AuthorContext {
	not_null<Main::Session*> session;
	const HistoryItemsList &items;
};

bool ReadAuthorPolicy(const void *opaque, AuthorRule rule) {
	const auto &context = *static_cast<const AuthorContext*>(opaque);
	switch (rule) {
	case AuthorRule::EditorAllowed:
		return Iv::Editor::CanAuthorRichMessages(context.session);
	case AuthorRule::Premium:
		return context.session->premium();
	case AuthorRule::Forced:
		return HasOnlyForcedForwardedInfo(context.items);
	case AuthorRule::RichPage:
		return HasRichPage(context.items);
	case AuthorRule::DropSetting:
		return HasDropForwardedInfoSetting(context.items);
	}
	Unexpected("Unknown forward author rule.");
}

} // namespace

ForwardPanel::ForwardPanel(Fn<void()> repaint)
: _repaint(std::move(repaint)) {
}

void ForwardPanel::update(
		Data::Thread *to,
		Data::ResolvedForwardDraft draft) {
	if (_to == to
		&& _data.items == draft.items
		&& _data.options == draft.options) {
		return;
	}
	_dataLifetime.destroy();
	_data = std::move(draft);
	_to = to;
	if (!empty()) {
		Assert(to != nullptr);

		_data.items.front()->history()->owner().itemRemoved(
		) | rpl::on_next([=](not_null<const HistoryItem*> item) {
			itemRemoved(item);
		}, _dataLifetime);

		if (const auto topic = _to->asTopic()) {
			topic->destroyed(
			) | rpl::on_next([=] {
				update(nullptr, {});
			}, _dataLifetime);
		} else if (const auto sublist = _to->asSublist()) {
			sublist->destroyed(
			) | rpl::on_next([=] {
				update(nullptr, {});
			}, _dataLifetime);
		}

		updateTexts();
	}
	_itemsUpdated.fire({});
}

rpl::producer<> ForwardPanel::itemsUpdated() const {
	return _itemsUpdated.events();
}

void ForwardPanel::checkTexts() {
	if (empty()) {
		return;
	}
	const auto version = td_forward_panel_name_version(
		int(_data.options),
		_data.items.size(),
		&_data.items,
		ReadNameVersion);
	if (_nameVersion != version) {
		_nameVersion = version;
		updateTexts();
	}
}

void ForwardPanel::updateTexts() {
	const auto repainter = gsl::finally([&] {
		_repaint();
	});
	if (empty()) {
		_from.clear();
		_text.clear();
		return;
	}
	QString from;
	TextWithEntities text;
	const auto options = int(_data.options);
	const auto keepCaptions = td_forward_panel_keep_captions(options);
	if (const auto count = int(_data.items.size())) {
		auto authors = PreviewAuthors{ _data.items, {}, {} };
		authors.names.reserve(_data.items.size());
		td_forward_panel_collect_authors(
			_data.items.size(),
			&authors,
			ReadPreviewAuthor,
			AppendPreviewAuthor);
		const auto &names = authors.names;
		switch (td_forward_panel_sender_label(
				options, names.size(), &_data.items, ReadAllDropped)) {
		case SenderLabel::Removed:
			from = tr::lng_forward_sender_names_removed(tr::now);
			break;
		case SenderLabel::Many:
			from = tr::lng_forwarding_from(
				tr::now,
				lt_count,
				names.size() - 1,
				lt_user,
				names[0]);
			break;
		case SenderLabel::Full:
			from = authors.fullname;
			break;
		case SenderLabel::Two:
			from = tr::lng_forwarding_from_two(
				tr::now,
				lt_user,
				names[0],
				lt_second_user,
				names[1]);
			break;
		}

		if (td_forward_panel_single_preview(count)) {
			const auto item = _data.items.front();
			text = item->toPreview({
				.hideSender = true,
				.hideCaption = !keepCaptions,
				.generateImages = false,
				.ignoreGroup = true,
			}).text;
			if (td_forward_panel_filter_emoji(
					options,
					item->computeDropForwardedInfo())) {
				text = DropDisallowedCustomEmoji(_to->peer(), std::move(text));
			}
		} else {
			text = Ui::Text::Colorized(
				tr::lng_forward_messages(tr::now, lt_count, count));
		}
	}
	_from.setText(st::msgNameStyle, from, Ui::NameTextOptions());
	const auto context = Core::TextContext({
		.session = &_to->session(),
		.repaint = _repaint,
	});
	_text.setMarkedText(
		st::defaultTextStyle,
		text,
		Ui::DialogTextOptions(),
		context);
}

void ForwardPanel::refreshTexts() {
	_nameVersion = kUnknownVersion;
	checkTexts();
}

void ForwardPanel::itemRemoved(not_null<const HistoryItem*> item) {
	const auto i = ranges::find(_data.items, item);
	if (i != end(_data.items)) {
		_data.items.erase(i);
		refreshTexts();
		_itemsUpdated.fire({});
	}
}

const Data::ResolvedForwardDraft &ForwardPanel::draft() const {
	return _data;
}

const HistoryItemsList &ForwardPanel::items() const {
	return _data.items;
}

bool ForwardPanel::empty() const {
	return _data.items.empty();
}

void ForwardPanel::applyOptions(Data::ForwardOptions options) {
	if (_data.items.empty()) {
		return;
	}
	options = NormalizeForwardOptions(&_to->session(), _data.items, options);
	if (_data.options != options) {
		const auto topicRootId = _to->topicRootId();
		const auto monoforumPeerId = _to->monoforumPeerId();
		_data.options = options;
		_to->owningHistory()->setForwardDraft(topicRootId, monoforumPeerId, {
			.ids = _to->owner().itemsToIds(_data.items),
			.options = options,
		});
		_repaint();
	}
}

void ForwardPanel::editToNextOption() {
	if (_data.items.empty()) {
		return;
	}
	const auto captionsCount = ItemsForwardCaptionsCount(_data.items);
	const auto now = NormalizeForwardOptions(
		&_to->session(),
		_data.items,
		_data.options);
	applyOptions(Options(td_forward_panel_next_option(int(now), captionsCount)));
}

void ForwardPanel::paint(
		Painter &p,
		int x,
		int y,
		int available,
		int outerWidth) const {
	if (empty()) {
		return;
	}
	const_cast<ForwardPanel*>(this)->checkTexts();
	const auto now = crl::now();
	const auto paused = p.inactive();
	const auto pausedSpoiler = paused || On(PowerSaving::kChatSpoiler);
	const auto firstItem = _data.items.front();
	const auto firstMedia = firstItem->media();
	const auto hasPreview = (_data.items.size() < 2)
		&& firstMedia
		&& firstMedia->hasReplyPreview();
	const auto preview = hasPreview ? firstMedia->replyPreview() : nullptr;
	const auto spoiler = preview && firstMedia->hasSpoiler();
	if (!spoiler) {
		_spoiler = nullptr;
	} else if (!_spoiler) {
		_spoiler = std::make_unique<Ui::SpoilerAnimation>(_repaint);
	}
	if (preview) {
		auto to = QRect(
			x,
			y + (st::historyReplyHeight - st::historyReplyPreview) / 2,
			st::historyReplyPreview,
			st::historyReplyPreview);
		p.drawPixmap(to.x(), to.y(), preview->pixSingle(
			preview->size() / style::DevicePixelRatio(),
			{
				.options = Images::Option::RoundSmall,
				.outer = to.size(),
			}));
		if (_spoiler) {
			Ui::FillSpoilerRect(p, to, Ui::DefaultImageSpoiler().frame(
				_spoiler->index(now, pausedSpoiler)));
		}
		const auto skip = st::historyReplyPreview + st::msgReplyBarSkip;
		x += skip;
		available -= skip;
	}
	p.setPen(st::historyReplyNameFg);
	_from.drawElided(
		p,
		x,
		y + st::msgReplyPadding.top(),
		available);
	p.setPen(st::historyComposeAreaFg);
	_text.draw(p, {
		.position = QPoint(
			x,
			y + st::msgReplyPadding.top() + st::msgServiceNameFont->height),
		.availableWidth = available,
		.palette = &st::historyComposeAreaPalette,
		.spoiler = Ui::Text::DefaultSpoilerCache(),
		.now = now,
		.pausedEmoji = paused || On(PowerSaving::kEmojiChat),
		.pausedSpoiler = pausedSpoiler,
		.elisionLines = 1,
	});
}

void ClearDraftReplyTo(
		not_null<History*> history,
		MsgId topicRootId,
		PeerId monoforumPeerId,
		FullMsgId equalTo) {
	const auto local = history->localDraft(topicRootId, monoforumPeerId);
	if (!local || (equalTo && local->reply.messageId != equalTo)) {
		return;
	}
	auto draft = *local;
	draft.reply = {
		.topicRootId = topicRootId,
		.monoforumPeerId = monoforumPeerId,
	};
	draft.suggest = SuggestOptions();
	if (Data::DraftIsNull(&draft)) {
		history->clearLocalDraft(topicRootId, monoforumPeerId);
	} else {
		history->setLocalDraft(
			std::make_unique<Data::Draft>(std::move(draft)));
	}
	const auto thread = history->threadFor(topicRootId, monoforumPeerId);
	if (thread) {
		history->session().api().saveDraftToCloudDelayed(thread);
	}
}

bool HasOnlyForcedForwardedInfo(const HistoryItemsList &list) {
	return CheckItemRule(list, ItemRule::Forced);
}

bool HasOnlyDroppedForwardedInfo(const HistoryItemsList &list) {
	return CheckItemRule(list, ItemRule::Dropped);
}

bool HasDropForwardedInfoSetting(const HistoryItemsList &list) {
	return CheckItemRule(list, ItemRule::DropSetting);
}

bool HasRichPage(const HistoryItemsList &list) {
	return CheckItemRule(list, ItemRule::RichPage);
}

bool CanHideForwardAuthor(
		not_null<Main::Session*> session,
		const HistoryItemsList &list) {
	const auto context = AuthorContext{ session, list };
	return td_forward_panel_can_hide(list.size(), &context, ReadAuthorPolicy);
}

bool HideForwardAuthorPremiumRequired(
		not_null<Main::Session*> session,
		const HistoryItemsList &list) {
	const auto context = AuthorContext{ session, list };
	return td_forward_panel_premium_required(
		list.size(), &context, ReadAuthorPolicy);
}

Data::ForwardOptions NormalizeForwardOptions(
		not_null<Main::Session*> session,
		const HistoryItemsList &list,
		Data::ForwardOptions options) {
	return Options(td_forward_panel_normalize_option(
		int(options),
		CanHideForwardAuthor(session, list)));
}

} // namespace HistoryView::Controls
