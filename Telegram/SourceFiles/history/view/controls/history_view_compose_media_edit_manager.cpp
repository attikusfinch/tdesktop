/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/controls/history_view_compose_media_edit_manager.h"

#include "history/view/controls/media_edit_manager_bridge.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "menu/menu_send.h"
#include "ui/widgets/popup_menu.h"
#include "ui/painter.h"

#include "styles/style_basic.h"
#include "styles/style_chat_helpers.h"

namespace HistoryView {
namespace {

using namespace MediaEditBridge;

static_assert(int(SendMenu::Action::Type::SpoilerOn) == 2);
static_assert(int(SendMenu::Action::Type::SpoilerOff) == 3);
static_assert(int(SendMenu::Action::Type::CaptionUp) == 4);
static_assert(int(SendMenu::Action::Type::CaptionDown) == 5);
static_assert(int(SendMenu::Action::Type::EditCover) == 8);
static_assert(int(SendMenu::Action::Type::RemoveCover) == 9);

} // namespace

MediaEditManager::MediaEditManager()
: _coverUploader([=] { _updateRequests.fire({}); }) {
}

void MediaEditManager::start(
		not_null<HistoryItem*> item,
		std::optional<bool> spoilered,
		std::optional<bool> invertCaption) {
	const auto media = item->media();
	if (!media) {
		cancel();
		return;
	}
	resetCover();
	_item = item;
	_spoilered = tdesktop_media_edit_preference(
		spoilered.has_value(),
		spoilered.value_or(false),
		media->hasSpoiler());
	_invertCaption = tdesktop_media_edit_preference(
		invertCaption.has_value(),
		invertCaption.value_or(false),
		item->invertMedia());
	_lifetime = item->history()->owner().itemRemoved(
	) | rpl::on_next([=](not_null<const HistoryItem*> removed) {
		if (removed == _item) {
			cancel();
		}
	});
	if (CanEditVideoCover(item) && media->videoCover()) {
		// Prefetch the video's own thumbnail, it was never loaded
		// if the video was always displayed with a cover, and it
		// becomes visible as soon as the cover is removed.
		media->document()->loadThumbnail(item->fullId());
	}
}

void MediaEditManager::apply(
		SendMenu::Action action,
		std::shared_ptr<ChatHelpers::Show> show) {
	const auto transition = tdesktop_media_edit_apply(
		static_cast<std::uint8_t>(action.type),
		_spoilered,
		_invertCaption);
	switch (transition.effect) {
	case Effect::ChooseCover:
		editVideoCover(std::move(show));
		return;
	case Effect::RemoveCover:
		removeVideoCover();
		return;
	case Effect::Update:
		_spoilered = transition.spoilered;
		_invertCaption = transition.invertCaption;
		break;
	}
	_updateRequests.fire({});
}

void MediaEditManager::cancel() {
	resetCover();
	_menu = nullptr;
	_item = nullptr;
	_spoilered = false;
	_invertCaption = false;
	_lifetime.destroy();
}

void MediaEditManager::showMenu(
		not_null<Ui::RpWidget*> parent,
		Fn<void()> finished,
		bool hasCaptionText,
		std::shared_ptr<ChatHelpers::Show> show) {
	if (!_item) {
		return;
	}
	const auto media = _item->media();
	const auto hasPreview = media && media->hasReplyPreview();
	const auto preview = hasPreview ? media->replyPreview() : nullptr;
	if (!tdesktop_media_edit_show_menu(
			preview != nullptr,
			preview && media && media->webpage())) {
		return;
	}
	_menu = base::make_unique_q<Ui::PopupMenu>(
		parent,
		st::popupMenuWithIcons);
	const auto callback = [=](SendMenu::Action action, const auto &) {
		apply(action, show);
	};
	const auto position = QCursor::pos();
	SendMenu::FillSendMenu(
		_menu.get(),
		nullptr,
		sendMenuDetails(hasCaptionText),
		callback,
		&st::defaultComposeIcons,
		position);
	_menu->popup(position);
}

Image *MediaEditManager::mediaPreview() {
	if (const auto picked = _coverUploader.preview()) {
		return picked;
	}
	if (const auto media = _item ? _item->media() : nullptr) {
		if (const auto photo = media->photo()) {
			return photo->getReplyPreview(
				_item->fullId(),
				_item->history()->peer,
				_spoilered);
		} else if (const auto document = media->document()) {
			const auto cover = _coverCleared
				? nullptr
				: media->videoCover();
			if (cover) {
				return cover->getReplyPreview(
					_item->fullId(),
					_item->history()->peer,
					_spoilered);
			}
			const auto result = document->getReplyPreview(
				_item->fullId(),
				_item->history()->peer,
				_spoilered,
				_coverCleared);
			if (_coverCleared
				&& document->replyPreviewLoaded(_spoilered)) {
				_coverClearedLifetime.destroy();
			}
			return result;
		}
	}
	return nullptr;
}

void MediaEditManager::PaintPreviewHover(
		Painter &p,
		QRect rect,
		float64 opacity) {
	if (opacity <= 0.) {
		return;
	}
	const auto radius = st::roundRadiusSmall;
	auto shape = QPainterPath();
	shape.addRoundedRect(rect, radius, radius);
	auto hq = PainterHighQualityEnabler(p);
	p.setOpacity(opacity);
	p.fillPath(shape, st::historyEditMediaBg);
	st::historyEditMedia.paintInCenter(p, rect);
	p.setOpacity(1.);
}

void MediaEditManager::paintCoverUpload(Painter &p, QRect to) {
	_coverUploader.paintUploading(p, to);
}

bool MediaEditManager::spoilered() const {
	return _spoilered;
}

bool MediaEditManager::invertCaption() const {
	return _invertCaption;
}

Api::VideoCoverEdit MediaEditManager::videoCover() {
	const auto photo = _coverUploader.photo();
	const auto weak = base::make_weak(&_coverUploader);
	return {
		.photo = photo,
		.cleared = tdesktop_media_edit_save_clear(
			_coverCleared,
			photo != nullptr),
		.refresh = [weak](Fn<void(PhotoData*)> done) {
			if (const auto strong = weak.get()) {
				strong->reupload(std::move(done));
			} else {
				done(nullptr);
			}
		},
	};
}

bool MediaEditManager::videoCoverUploading() const {
	return _coverUploader.uploading();
}

SendMenu::Details MediaEditManager::sendMenuDetails(
		bool hasCaptionText) const {
	const auto media = _item ? _item->media() : nullptr;
	if (!media) {
		return {};
	}
	const auto editingMedia = media->allowsEditMedia();
	const auto editPhoto = editingMedia ? media->photo() : nullptr;
	const auto editDocument = editingMedia ? media->document() : nullptr;
	const auto canSaveSpoiler = CanBeSpoilered(_item);
	const auto captionAllowed = media->allowsEditCaption();
	const auto captionVideoOrGif = captionAllowed
		&& hasCaptionText
		&& !editPhoto
		&& editDocument
		&& (editDocument->isVideoFile() || editDocument->isGifv());
	const auto canMoveCaption = tdesktop_media_edit_caption_allowed(
		captionAllowed,
		hasCaptionText,
		editPhoto != nullptr,
		captionVideoOrGif);
	const auto canEditCover = CanEditVideoCover(_item);
	const auto uploaded = (_coverUploader.photo() != nullptr);
	const auto uploading = !uploaded && _coverUploader.uploading();
	const auto existingCover = !uploaded && !uploading && media->videoCover();
	const auto states = tdesktop_media_edit_menu(
		canSaveSpoiler,
		_spoilered,
		canMoveCaption,
		_invertCaption,
		canEditCover,
		uploaded,
		uploading,
		existingCover,
		_coverCleared);
	return {
		.spoiler = states.spoiler,
		.caption = states.caption,
		.cover = states.cover,
	};
}

rpl::producer<> MediaEditManager::updateRequests() const {
	return _updateRequests.events();
}

bool MediaEditManager::CanBeSpoilered(not_null<HistoryItem*> item) {
	const auto media = item ? item->media() : nullptr;
	const auto editingMedia = media && media->allowsEditMedia();
	const auto editPhoto = editingMedia ? media->photo() : nullptr;
	const auto editDocument = editingMedia ? media->document() : nullptr;
	const auto validPhoto = editPhoto && !editPhoto->isNull();
	return tdesktop_media_edit_spoiler_allowed(
		validPhoto,
		!validPhoto && editDocument
			&& (editDocument->isVideoFile() || editDocument->isGifv()));
}

bool MediaEditManager::CanEditVideoCover(not_null<HistoryItem*> item) {
	const auto media = item->media();
	const auto document = (media && media->allowsEditMedia())
		? media->document()
		: nullptr;
	const auto peer = item->history()->peer;
	const auto video = document && document->isVideoFile();
	const auto hasDimensions = video && !document->dimensions.isEmpty();
	const auto broadcast = hasDimensions && peer->isBroadcast();
	const auto self = hasDimensions && !broadcast && peer->isSelf();
	const auto bot = hasDimensions && !broadcast && !self && peer->isBot();
	return tdesktop_media_edit_cover_allowed(
		video,
		hasDimensions,
		broadcast,
		self,
		bot);
}

void MediaEditManager::editVideoCover(
		std::shared_ptr<ChatHelpers::Show> show) {
	if (!_item || !show || !CanEditVideoCover(_item)) {
		return;
	}
	_coverUploader.choose(_item, std::move(show));
}

void MediaEditManager::removeVideoCover() {
	_coverUploader.reset();
	const auto item = _item;
	const auto media = item ? item->media() : nullptr;
	const auto removal = tdesktop_media_edit_remove_cover(
		media && (media->videoCover() != nullptr));
	_coverCleared = (removal == Removal::RefreshPreview);
	if (removal == Removal::RefreshPreview) {
		media->document()->loadThumbnail(item->fullId());
		_coverClearedLifetime.destroy();
		item->history()->session().downloaderTaskFinished(
		) | rpl::on_next([=] {
			_updateRequests.fire({});
		}, _coverClearedLifetime);
	}
	_updateRequests.fire({});
}

void MediaEditManager::resetCover() {
	_coverUploader.reset();
	_coverCleared = false;
	_coverClearedLifetime.destroy();
}

} // namespace HistoryView
