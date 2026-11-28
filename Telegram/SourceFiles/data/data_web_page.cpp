/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_web_page.h"

#include "data/data_web_page_bridge.h"

#include "apiwrap.h"
#include "core/local_url_handlers.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "data/data_star_gift.h"
#include "iv/iv_data.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "ui/image/image.h"
#include "ui/text/text_entity.h"

namespace {

static_assert(static_cast<std::uint8_t>(WebPageType::None) == 0);
static_assert(static_cast<std::uint8_t>(WebPageType::Message) == 1);
static_assert(static_cast<std::uint8_t>(WebPageType::Album) == 2);
static_assert(static_cast<std::uint8_t>(WebPageType::Group) == 3);
static_assert(static_cast<std::uint8_t>(WebPageType::GroupWithRequest) == 4);
static_assert(static_cast<std::uint8_t>(WebPageType::GroupBoost) == 5);
static_assert(static_cast<std::uint8_t>(WebPageType::Channel) == 6);
static_assert(static_cast<std::uint8_t>(WebPageType::ChannelWithRequest) == 7);
static_assert(static_cast<std::uint8_t>(WebPageType::ChannelBoost) == 8);
static_assert(static_cast<std::uint8_t>(WebPageType::Giftcode) == 9);
static_assert(static_cast<std::uint8_t>(WebPageType::Photo) == 10);
static_assert(static_cast<std::uint8_t>(WebPageType::Video) == 11);
static_assert(static_cast<std::uint8_t>(WebPageType::Document) == 12);
static_assert(static_cast<std::uint8_t>(WebPageType::User) == 13);
static_assert(static_cast<std::uint8_t>(WebPageType::Bot) == 14);
static_assert(static_cast<std::uint8_t>(WebPageType::Profile) == 15);
static_assert(static_cast<std::uint8_t>(WebPageType::BotApp) == 16);
static_assert(static_cast<std::uint8_t>(WebPageType::WallPaper) == 17);
static_assert(static_cast<std::uint8_t>(WebPageType::Theme) == 18);
static_assert(static_cast<std::uint8_t>(WebPageType::Story) == 19);
static_assert(static_cast<std::uint8_t>(WebPageType::StickerSet) == 20);
static_assert(static_cast<std::uint8_t>(WebPageType::StoryAlbum) == 21);
static_assert(static_cast<std::uint8_t>(WebPageType::GiftCollection) == 22);
static_assert(static_cast<std::uint8_t>(WebPageType::Auction) == 23);
static_assert(static_cast<std::uint8_t>(WebPageType::NewBot) == 24);
static_assert(static_cast<std::uint8_t>(WebPageType::BotInvite) == 25);
static_assert(static_cast<std::uint8_t>(WebPageType::ComposeAiTone) == 26);
static_assert(static_cast<std::uint8_t>(WebPageType::Article) == 27);
static_assert(static_cast<std::uint8_t>(WebPageType::ArticleWithIV) == 28);
static_assert(static_cast<std::uint8_t>(WebPageType::VoiceChat) == 29);
static_assert(static_cast<std::uint8_t>(WebPageType::Livestream) == 30);
static_assert(static_cast<std::uint8_t>(WebPageType::ConferenceCall) == 31);
static_assert(static_cast<std::uint8_t>(WebPageType::Factcheck) == 32);

bool IsVideoFile(const void *document) {
	return static_cast<const DocumentData*>(document)->isVideoFile();
}

[[nodiscard]] WebPageCollage ExtractCollage(
		not_null<Data::Session*> owner,
		const QVector<MTPPageBlock> &items,
		const QVector<MTPPhoto> &photos,
		const QVector<MTPDocument> &documents) {
	struct Context {
		not_null<Data::Session*> owner;
		const QVector<MTPPageBlock> &items;
		const QVector<MTPPhoto> &photos;
		const QVector<MTPDocument> &documents;
		WebPageCollage result;
		qsizetype count;
	};
	const auto count = items.size();
	auto context = Context{ owner, items, photos, documents, {}, count };
	const auto good = tdesktop_webpage_extract_collage(
		&context,
		count,
		[](const void *opaque, std::size_t index) {
			return static_cast<const Context*>(opaque)->items[index].type();
		},
		[](void *opaque) {
			auto &context = *static_cast<Context*>(opaque);
			for (const auto &photo : context.photos) {
				context.owner->processPhoto(photo);
			}
			for (const auto &document : context.documents) {
				context.owner->processDocument(document);
			}
			context.result.items.reserve(context.count);
		},
		[](void *opaque, std::size_t index) {
			auto &context = *static_cast<Context*>(opaque);
			return context.items[index].match([&](const MTPDpageBlockPhoto &data) {
				const auto photo = context.owner->photo(data.vphoto_id().v);
				if (photo->isNull()) {
					return false;
				}
				context.result.items.emplace_back(photo);
				return true;
			}, [&](const MTPDpageBlockVideo &data) {
				const auto document = context.owner->document(data.vvideo_id().v);
				if (!tdesktop_webpage_collage_video(
						document.get(),
						[](const void *document) {
							return static_cast<const DocumentData*>(document)->isVideoMessage();
						},
						IsVideoFile,
						[](const void *document) {
							return static_cast<const DocumentData*>(document)->isAnimation();
						})) {
					return false;
				}
				context.result.items.emplace_back(document);
				return true;
			}, [](const auto &) -> bool {
				Unexpected("Type of block in Collage.");
			});
		});
	return good ? std::move(context.result) : WebPageCollage();
}

WebPageCollage ExtractCollage(
		not_null<Data::Session*> owner,
		const MTPDwebPage &data) {
	const auto page = data.vcached_page();
	if (!page) {
		return {};
	}
	const auto processMedia = [&] {
		if (const auto photo = data.vphoto()) {
			owner->processPhoto(*photo);
		}
		if (const auto document = data.vdocument()) {
			owner->processDocument(*document);
		}
	};
	return page->match([&](const auto &page) {
		for (const auto &block : page.vblocks().v) {
			switch (tdesktop_webpage_collage_block(block.type())) {
			case WebPageCollageBlock::Stop:
				return WebPageCollage();
			case WebPageCollageBlock::Slideshow:
				processMedia();
				return ExtractCollage(
					owner,
					block.c_pageBlockSlideshow().vitems().v,
					page.vphotos().v,
					page.vdocuments().v);
			case WebPageCollageBlock::Collage:
				processMedia();
				return ExtractCollage(
					owner,
					block.c_pageBlockCollage().vitems().v,
					page.vphotos().v,
					page.vdocuments().v);
			case WebPageCollageBlock::Skip: break;
			}
		}
		return WebPageCollage();
	});
}

} // namespace

WebPageType ParseWebPageType(
		const QString &type,
		const QString &embedUrl,
		bool hasIV) {
	return static_cast<WebPageType>(tdesktop_webpage_parse_type(
		reinterpret_cast<const std::uint16_t*>(type.constData()),
		type.size(),
		!embedUrl.isEmpty(),
		hasIV));
}

bool IgnoreIv(WebPageType type) {
	return tdesktop_webpage_ignore_iv(static_cast<std::uint8_t>(type));
}

WebPageType ParseWebPageType(const MTPDwebPage &page) {
	return ParseWebPageType(
		qs(page.vtype().value_or_empty()),
		page.vembed_url().value_or_empty(),
		!!page.vcached_page());
}

namespace {

[[nodiscard]] QString SimplifyUrl(const QString &url) {
	auto result = url.split('#')[0].toLower();
	if (result.endsWith('/')) {
		result.chop(1);
	}
	const auto prefixes = { u"http://"_q, u"https://"_q };
	for (const auto &prefix : prefixes) {
		if (result.startsWith(prefix)) {
			result = result.mid(prefix.size());
			break;
		}
	}
	return result;
}

} // namespace

QString ExtractHash(
		not_null<WebPageData*> webpage,
		const TextWithEntities &text) {
	const auto simplified = SimplifyUrl(webpage->url);
	for (const auto &entity : text.entities) {
		const auto link = (entity.type() == EntityType::Url)
			? text.text.mid(entity.offset(), entity.length())
			: (entity.type() == EntityType::CustomUrl)
			? entity.data()
			: QString();
		if (SimplifyUrl(link) == simplified) {
			const auto i = link.indexOf('#');
			return (i > 0) ? link.mid(i + 1) : QString();
		}
	}
	return QString();
}

bool UrlMatchesWebPage(
		not_null<WebPageData*> webpage,
		const QString &url) {
	return SimplifyUrl(url) == SimplifyUrl(webpage->url);
}

WebPageCollage::WebPageCollage(
	not_null<Data::Session*> owner,
	const MTPDwebPage &data)
: WebPageCollage(ExtractCollage(owner, data)) {
}

WebPageData::WebPageData(not_null<Data::Session*> owner, const WebPageId &id)
: id(id)
, _owner(owner) {
}

WebPageData::~WebPageData() = default;

Data::Session &WebPageData::owner() const {
	return *_owner;
}

Main::Session &WebPageData::session() const {
	return _owner->session();
}

bool WebPageData::applyChanges(
		WebPageType newType,
		const QString &newUrl,
		const QString &newDisplayUrl,
		const QString &newSiteName,
		const QString &newTitle,
		const TextWithEntities &newDescription,
		FullStoryId newStoryId,
		PhotoData *newPhoto,
		DocumentData *newDocument,
		WebPageCollage &&newCollage,
		std::unique_ptr<Iv::Data> newIv,
		std::unique_ptr<WebPageStickerSet> newStickerSet,
		std::shared_ptr<Data::UniqueGift> newUniqueGift,
		std::unique_ptr<WebPageAuction> newAuction,
		DocumentId newComposeToneEmojiId,
		int newDuration,
		const QString &newAuthor,
		bool newHasLargeMedia,
		bool newPhotoIsVideoCover,
		int newPendingTill) {
	if (tdesktop_webpage_reject_pending(
			pendingTill,
			newPendingTill,
			this,
			[](const void *opaque) {
				const auto page = static_cast<const WebPageData*>(opaque);
				return !page->url.isEmpty() || page->failed;
			})) {
		return false;
	}

	const auto resultUrl = newUrl;
	const auto resultDisplayUrl = newDisplayUrl;
	const auto possibleSiteName = newSiteName;
	const auto resultTitle = TextUtilities::SingleLine(newTitle);
	const auto resultAuthor = newAuthor;

	const auto viewTitleText = resultTitle.isEmpty()
		? TextUtilities::SingleLine(resultAuthor)
		: resultTitle;
	const auto resultSiteName = [&] {
		if (!possibleSiteName.isEmpty()) {
			return possibleSiteName;
		}
		struct SiteContext {
			const QString &description;
			const QString &viewTitle;
			const QString &url;
		};
		const auto context = SiteContext{
			newDescription.text, viewTitleText, resultUrl,
		};
		if (tdesktop_webpage_fallback_site(
				&context,
				[](const void *opaque) {
					return !static_cast<const SiteContext*>(opaque)->description.isEmpty();
				},
				[](const void *opaque) {
					return !static_cast<const SiteContext*>(opaque)->viewTitle.isEmpty();
				},
				[](const void *opaque) {
					return !static_cast<const SiteContext*>(opaque)->url.isEmpty();
				})) {
			return Iv::SiteNameFromUrl(resultUrl);
		}
		return QString();
	}();
	const auto hasSiteName = !resultSiteName.isEmpty() ? 1 : 0;
	const auto hasTitle = !resultTitle.isEmpty() ? 1 : 0;
	const auto hasDescription = !newDescription.text.isEmpty() ? 1 : 0;
	tdesktop_webpage_media_flags(
		newDocument,
		IsVideoFile,
		newPhoto != nullptr,
		&newCollage,
		[](const void *opaque) {
			return !static_cast<const WebPageCollage*>(opaque)->items.empty();
		},
		hasSiteName + hasTitle + hasDescription,
		&newHasLargeMedia,
		&newPhotoIsVideoCover);

	if (type == newType
		&& url == resultUrl
		&& displayUrl == resultDisplayUrl
		&& siteName == resultSiteName
		&& title == resultTitle
		&& description.text == newDescription.text
		&& storyId == newStoryId
		&& photo == newPhoto
		&& document == newDocument
		&& collage.items == newCollage.items
		&& (!iv == !newIv)
		&& (!iv || (iv->partial() == newIv->partial()
			&& iv->hash() == newIv->hash()))
		&& (!stickerSet == !newStickerSet)
		&& (!uniqueGift == !newUniqueGift)
		&& (!auction == !newAuction)
		&& composeToneEmojiId == newComposeToneEmojiId
		&& duration == newDuration
		&& author == resultAuthor
		&& hasLargeMedia == (newHasLargeMedia ? 1 : 0)
		&& photoIsVideoCover == (newPhotoIsVideoCover ? 1 : 0)
		&& pendingTill == newPendingTill) {
		return false;
	}
	if (tdesktop_webpage_clear_request(pendingTill, newPendingTill)) {
		_owner->session().api().clearWebPageRequest(this);
	}
	type = newType;
	hasLargeMedia = newHasLargeMedia ? 1 : 0;
	photoIsVideoCover = newPhotoIsVideoCover ? 1 : 0;
	url = resultUrl;
	displayUrl = resultDisplayUrl;
	siteName = resultSiteName;
	title = resultTitle;
	description = newDescription;
	storyId = newStoryId;
	photo = newPhoto;
	document = newDocument;
	collage = std::move(newCollage);
	iv = std::move(newIv);
	stickerSet = std::move(newStickerSet);
	uniqueGift = std::move(newUniqueGift);
	auction = std::move(newAuction);
	composeToneEmojiId = newComposeToneEmojiId;
	duration = newDuration;
	author = resultAuthor;
	pendingTill = newPendingTill;
	++version;

	if (type == WebPageType::WallPaper && document) {
		document->checkWallPaperProperties();
	}

	replaceDocumentGoodThumbnail();

	return true;
}

void WebPageData::replaceDocumentGoodThumbnail() {
	if (document && photo) {
		document->setGoodThumbnailPhoto(photo);
	}
}

void WebPageData::ApplyChanges(
		not_null<Main::Session*> session,
		ChannelData *channel,
		const MTPmessages_Messages &result) {
	const auto list = result.match([](
			const MTPDmessages_messagesNotModified &) {
		LOG(("API Error: received messages.messagesNotModified! "
			"(WebPageData::ApplyChanges)"));
		return static_cast<const QVector<MTPMessage>*>(nullptr);
	}, [&](const auto &data) {
		session->data().processUsers(data.vusers());
		session->data().processChats(data.vchats());
		return &data.vmessages().v;
	});
	result.match([&](
			const MTPDmessages_channelMessages &data) {
		if (channel) {
			channel->ptsReceived(data.vpts().v);
			channel->processTopics(data.vtopics());
		} else {
			LOG(("API Error: received messages.channelMessages "
				"when no channel was passed! (WebPageData::ApplyChanges)"));
		}
	}, [&](const auto &) {
	});
	result.match([](
			const MTPDmessages_messagesNotModified &) {
	}, [&](const auto &data) {
		if (channel) {
			channel->processTopics(data.vtopics());
		}
	});
	if (!list) {
		return;
	}

	for (const auto &message : *list) {
		message.match([&](const MTPDmessage &data) {
			if (const auto media = data.vmedia()) {
				media->match([&](const MTPDmessageMediaWebPage &data) {
					session->data().processWebpage(data.vwebpage());
				}, [&](const auto &) {
				});
			}
		}, [&](const auto &) {
		});
	}
	session->data().sendWebPageGamePollTodoListNotifications();
}

QString WebPageData::displayedSiteName() const {
	return (document && document->isWallPaper())
		? tr::lng_media_chat_background(tr::now)
		: (document && document->isTheme())
		? tr::lng_media_color_theme(tr::now)
		: siteName;
}

TimeId WebPageData::extractVideoTimestamp() const {
	const auto take = [&](const QStringList &list, int index) {
		return (index >= 0 && index < list.size()) ? list[index] : QString();
	};
	const auto hashed = take(url.split('#'), 0);
	const auto params = take(hashed.split('?'), 1);
	const auto parts = params.split('&');
	for (const auto &part : parts) {
		if (part.startsWith(u"t="_q)) {
			return Core::ParseVideoTimestamp(part.mid(2));
		}
	}
	return 0;
}

bool WebPageData::computeDefaultSmallMedia() const {
	if (!collage.items.empty()) {
		return false;
	} else if (siteName.isEmpty()
		&& title.isEmpty()
		&& description.empty()
		&& author.isEmpty()) {
		return false;
	}
	if (uniqueGift || document || !photo) {
		return false;
	}
	return tdesktop_webpage_small_photo(
		static_cast<std::uint8_t>(type),
		&siteName,
		[](const void *opaque) {
			const auto &site = *static_cast<const QString*>(opaque);
			return site == u"Twitter"_q || site == u"Facebook"_q;
		});
}

bool WebPageData::suggestEnlargePhoto() const {
	return !siteName.isEmpty() || !title.isEmpty() || !description.empty();
}
