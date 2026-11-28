/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_drafts.h"
#include "data/data_drafts_rust.h"

#include "api/api_text_entities.h"
#include "chat_helpers/message_field.h"
#include "data/data_changes.h"
#include "data/data_session.h"
#include "data/data_web_page.h"
#include "history/history.h"
#include "history/history_item_components.h"
#include "history/history_widget.h"
#include "iv/iv_rich_page.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "storage/localstorage.h"
#include "ui/widgets/fields/input_field.h"

namespace Data {
namespace {

using namespace DraftsRust;

void SetPreviewFlags(WebPageDraft &page, std::uint8_t flags) {
	page.forceLargeMedia = flags & std::uint8_t(Preview::Large);
	page.forceSmallMedia = flags & std::uint8_t(Preview::Small);
	page.invert = flags & std::uint8_t(Preview::Invert);
	page.manual = flags & std::uint8_t(Preview::Manual);
	page.removed = flags & std::uint8_t(Preview::Removed);
}

template <typename Update>
void UpdatePeerCloudDraft(
		not_null<History*> history,
		MsgId topicRootId,
		PeerId monoforumPeerId,
		TimeId date,
		Update update) {
	if (!history->skipCloudDraftUpdate(topicRootId, monoforumPeerId, date)) {
		update();
		history->applyCloudDraft(topicRootId, monoforumPeerId);
	}
}

} // namespace

int64 DraftKey::RuntimeKey(
		KeyOperation operation,
		int64 value,
		uint64 peer,
		bool user) {
	static_assert(ServerMaxMsgId.bare == (int64(1) << 56));
	return DraftsRust::td_draft_key(std::uint8_t(operation), value, peer, user);
}

WebPageDraft WebPageDraft::FromItem(not_null<HistoryItem*> item) {
	const auto previewMedia = item->media();
	const auto previewPage = previewMedia
		? previewMedia->webpage()
		: nullptr;
	using PageFlag = MediaWebPageFlag;
	const auto previewFlags = previewMedia
		? previewMedia->webpageFlags()
		: PageFlag();
	auto result = WebPageDraft{
		.id = previewPage ? previewPage->id : 0,
		.url = previewPage ? previewPage->url : QString(),
	};
	SetPreviewFlags(result, td_draft_preview(
		!!(previewFlags & PageFlag::ForceLargeMedia),
		!!(previewFlags & PageFlag::ForceSmallMedia),
		item->invertMedia(),
		!!(previewFlags & PageFlag::Manual),
		!previewPage));
	return result;
}

Draft::Draft(
	const TextWithTags &textWithTags,
	FullReplyTo reply,
	SuggestOptions suggest,
	const MessageCursor &cursor,
	WebPageDraft webpage,
	mtpRequestId saveRequestId)
: textWithTags(textWithTags)
, reply(std::move(reply))
, suggest(suggest)
, cursor(cursor)
, webpage(webpage)
, saveRequestId(saveRequestId) {
}

Draft::Draft(
	not_null<const Ui::InputField*> field,
	FullReplyTo reply,
	SuggestOptions suggest,
	WebPageDraft webpage,
	mtpRequestId saveRequestId)
: textWithTags(field->getTextWithTags())
, reply(std::move(reply))
, suggest(suggest)
, cursor(field)
, webpage(webpage) {
}

bool DraftIsNull(const Draft *draft) {
	return td_draft_is_null(
		draft,
		draft && draft->hasRichMessage(),
		draft && bool(draft->reply.messageId),
		draft && draft->suggest.exists,
		[](const void *opaque) -> std::uint8_t {
			return DraftStringIsEmpty(
				static_cast<const Draft*>(opaque)->textWithTags.text);
		});
}

bool DraftsAreEqual(const Draft *a, const Draft *b) {
	return td_draft_equal(
		a,
		b,
		DraftIsNull(a),
		DraftIsNull(b),
		a && a->hasRichMessage(),
		b && b->hasRichMessage(),
		[](const void *left,
				const void *right,
				std::uint8_t field) -> std::uint8_t {
			const auto &a = *static_cast<const Draft*>(left);
			const auto &b = *static_cast<const Draft*>(right);
			switch (Compare(field)) {
			case Compare::RichPage:
				return Iv::RichPagesEqual(*a.richMessage, *b.richMessage);
			case Compare::TextWithTags:
				return a.textWithTags == b.textWithTags;
			case Compare::Reply:
				return a.reply == b.reply;
			case Compare::Suggest:
				return a.suggest == b.suggest;
			case Compare::WebPage:
				return a.webpage == b.webpage;
			}
			Unexpected("Draft comparison field.");
		});
}

void ApplyPeerCloudDraft(
		not_null<Main::Session*> session,
		PeerId peerId,
		MsgId topicRootId,
		PeerId monoforumPeerId,
		const MTPDdraftMessage &draft) {
	const auto history = session->data().history(peerId);
	const auto date = draft.vdate().v;
	UpdatePeerCloudDraft(history, topicRootId, monoforumPeerId, date, [&] {
		const auto richMessage = draft.vrich_message()
			? Iv::ParseRichPage(session, *draft.vrich_message())
			: std::shared_ptr<const Iv::RichPage>();
		const auto textWithTags = richMessage
			? TextWithTags()
			: TextWithTags{
				qs(draft.vmessage()),
				TextUtilities::ConvertEntitiesToTextTags(
					Api::EntitiesFromMTP(
						session,
						draft.ventities().value_or_empty()))
			};
		auto replyTo = draft.vreply_to()
			? ReplyToFromMTP(history, *draft.vreply_to())
			: FullReplyTo();
		replyTo.topicRootId = topicRootId;
		replyTo.monoforumPeerId = monoforumPeerId;
		auto webpage = WebPageDraft{
			.invert = draft.is_invert_media(),
			.removed = draft.is_no_webpage(),
		};
		const auto media = draft.vmedia();
		if (td_draft_parse_preview(bool(richMessage), bool(media))) {
			media->match([&](const MTPDmessageMediaWebPage &data) {
				const auto parsed = session->data().processWebpage(
					data.vwebpage());
				if (!parsed->failed) {
					SetPreviewFlags(webpage, td_draft_preview(
						data.is_force_large_media(),
						data.is_force_small_media(),
						webpage.invert,
						data.is_manual(),
						webpage.removed));
					webpage.url = parsed->url;
					webpage.id = parsed->id;
				}
			}, [](const auto &) {});
		}
		auto suggest = SuggestOptions();
		if (!history->suggestDraftAllowed()) {
			// Don't apply suggest options in unsupported chats.
		} else if (const auto suggested = draft.vsuggested_post()) {
			const auto &data = suggested->data();
			suggest.exists = 1;
			suggest.date = data.vschedule_date().value_or_empty();
			const auto price = CreditsAmountFromTL(data.vprice());
			suggest.priceWhole = price.whole();
			suggest.priceNano = price.nano();
			suggest.ton = price.ton() ? 1 : 0;
		}
		auto cloudDraft = std::make_unique<Draft>(
			textWithTags,
			replyTo,
			suggest,
			MessageCursor(Ui::kQFixedMax, Ui::kQFixedMax, Ui::kQFixedMax),
			std::move(webpage));
		cloudDraft->date = date;
		cloudDraft->richMessage = richMessage;
		cloudDraft->richMessageSummary = Iv::FlattenRichPageSummary(richMessage);

		history->setCloudDraft(std::move(cloudDraft));
	});
}

void ClearPeerCloudDraft(
		not_null<Main::Session*> session,
		PeerId peerId,
		MsgId topicRootId,
		PeerId monoforumPeerId,
		TimeId date) {
	const auto history = session->data().history(peerId);
	UpdatePeerCloudDraft(history, topicRootId, monoforumPeerId, date, [&] {
		history->clearCloudDraft(topicRootId, monoforumPeerId);
	});
}

void SetChatLinkDraft(not_null<PeerData*> peer, TextWithEntities draft) {
	draft = PreventInlineBotQuery(std::move(draft));

	const auto textWithTags = TextWithTags{
		draft.text,
		TextUtilities::ConvertEntitiesToTextTags(draft.entities)
	};
	const auto cursor = MessageCursor{
		int(textWithTags.text.size()),
		int(textWithTags.text.size()),
		Ui::kQFixedMax
	};
	const auto history = peer->owner().history(peer->id);
	const auto topicRootId = MsgId();
	const auto monoforumPeerId = PeerId();
	history->setLocalDraft(std::make_unique<Draft>(
		textWithTags,
		FullReplyTo{
			.topicRootId = topicRootId,
			.monoforumPeerId = monoforumPeerId,
		},
		SuggestOptions(),
		cursor,
		WebPageDraft()));
	history->clearLocalEditDraft(topicRootId, monoforumPeerId);
	history->session().changes().entryUpdated(
		history,
		EntryUpdate::Flag::LocalDraftSet);
}

} // namespace Data
