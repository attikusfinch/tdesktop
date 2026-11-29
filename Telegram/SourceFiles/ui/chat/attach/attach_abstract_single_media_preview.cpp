/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/attach/attach_abstract_single_media_preview.h"

#include "ui/chat/attach/attach_abstract_single_media_preview_rust.h"

#include "editor/photo_editor_common.h"
#include "ui/chat/attach/attach_controls.h"
#include "ui/chat/attach/attach_prepare.h"
#include "ui/effects/spoiler_mess.h"
#include "ui/image/image_prepare.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/ui_utility.h"

#include "styles/style_boxes.h"
#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_chat_style.h"
#include "styles/style_layers.h"

namespace Ui {
using namespace SingleMediaPreviewRust;

AbstractSingleMediaPreview::AbstractSingleMediaPreview(
	QWidget *parent,
	const style::ComposeControls &st,
	AttachControls::Type type)
: AbstractSinglePreview(parent)
, _st(st)
, _minThumbH(st::sendBoxAlbumGroupSize.height()
	+ st::sendBoxAlbumGroupSkipTop * 2)
, _controls(base::make_unique_q<AttachControlsWidget>(this, type)) {
}

AbstractSingleMediaPreview::~AbstractSingleMediaPreview() = default;

rpl::producer<> AbstractSingleMediaPreview::deleteRequests() const {
	return _controls->deleteRequests();
}

rpl::producer<> AbstractSingleMediaPreview::editRequests() const {
	return _controls->editRequests();
}

rpl::producer<> AbstractSingleMediaPreview::modifyRequests() const {
	return _photoEditorRequests.events();
}

void AbstractSingleMediaPreview::setSendWay(SendFilesWay way) {
	_sendWay = way;
	update();
}

SendFilesWay AbstractSingleMediaPreview::sendWay() const {
	return _sendWay;
}

void AbstractSingleMediaPreview::setSpoiler(bool spoiler) {
	_spoiler = spoiler
		? std::make_unique<SpoilerAnimation>([=] { update(); })
		: nullptr;
	update();
}

void AbstractSingleMediaPreview::setModifyAllowed(bool value) {
	_modifyAllowed = value;
}

void AbstractSingleMediaPreview::setCanShowHighQualityBadge(bool value) {
	_canShowHighQualityBadge = value;
	update();
}

void AbstractSingleMediaPreview::setCanShowAnimatedBadge(bool value) {
	_canShowAnimatedBadge = value;
	update();
}

void AbstractSingleMediaPreview::setVideoQuality(int quality) {
	_videoQuality = quality;
	update();
}

void AbstractSingleMediaPreview::setTtlSeconds(crl::time ttlSeconds) {
	_ttlSeconds = ttlSeconds;
	update();
}

bool AbstractSingleMediaPreview::hasSpoiler() const {
	return _spoiler != nullptr;
}

bool AbstractSingleMediaPreview::canHaveSpoiler() const {
	return supportsSpoilers();
}

QImage AbstractSingleMediaPreview::generatePriceTagBackground() const {
	return (_previewBlurred.isNull() ? _preview : _previewBlurred).toImage();
}

void AbstractSingleMediaPreview::preparePreview(QImage preview) {
	if (_animated && drawBackground()) {
		const auto size = tdesktop_attach_single_media_prepare_size(
			preview.width(),
			preview.height(),
			st::sendMediaPreviewSize,
			st::confirmMaxHeight);
		const auto ratio = style::DevicePixelRatio();
		preview = Images::Prepare(
			std::move(preview),
			QSize(size.width, size.height) * ratio,
			{ .outer = { size.width, size.height } });
	}
	const auto layout = tdesktop_attach_single_media_layout(
		preview.width(),
		preview.height(),
		st::sendMediaPreviewSize,
		st::confirmMaxHeight,
		st::boxWideWidth,
		_minThumbH,
		_previewTop);
	_previewWidth = layout.preview.width;
	_previewHeight = layout.preview.height;
	_previewLeft = layout.preview.left;
	_previewTop = layout.preview.top;

	preview = std::move(preview).scaled(
		_previewWidth * style::DevicePixelRatio(),
		_previewHeight * style::DevicePixelRatio(),
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	preview = Images::Opaque(std::move(preview));
	_preview = PixmapFromImage(std::move(preview));
	_preview.setDevicePixelRatio(style::DevicePixelRatio());
	_previewBlurred = QPixmap();

	resize(width(), layout.widgetHeight);
}

bool AbstractSingleMediaPreview::isOverPreview(QPoint position) const {
	return tdesktop_attach_single_media_contains(
		{ _previewLeft, _previewTop, _previewWidth, _previewHeight },
		position.x(),
		position.y());
}

void AbstractSingleMediaPreview::resizeEvent(QResizeEvent *e) {
	_controls->moveToRight(
		st::boxPhotoPadding.right() + st::sendBoxAlbumGroupSkipRight,
		st::sendBoxAlbumGroupSkipTop,
		width());
}

void AbstractSingleMediaPreview::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);

	auto takenSpoiler = supportsSpoilers()
		? nullptr
		: base::take(_spoiler);
	const auto guard = gsl::finally([&] {
		if (takenSpoiler) {
			_spoiler = base::take(takenSpoiler);
		}
	});

	const auto previewRect = SingleMediaPreviewRust::Rect{
		_previewLeft, _previewTop, _previewWidth, _previewHeight,
	};
	auto hq = std::optional<PainterHighQualityEnabler>();
	if (drawBackground()) {
		const auto &padding = st::boxPhotoPadding;
		const auto background = tdesktop_attach_single_media_background(
			previewRect,
			width(),
			padding.left(),
			padding.right());
		const auto bgRect = QRect(
			padding.left(),
			0,
			background.width,
			height());
		const auto radius = st::bubbleRadiusSmall;
		auto clipPath = QPainterPath();
		clipPath.addRoundedRect(bgRect, radius, radius);
		hq.emplace(p);
		p.setClipPath(clipPath);
		if (background.leftGap > 0) {
			p.fillRect(
				padding.left(),
				_previewTop,
				background.leftGap,
				_previewHeight,
				_st.files.confirmBg);
		}
		if (background.rightGap > 0) {
			p.fillRect(
				_previewLeft + _previewWidth,
				_previewTop,
				background.rightGap,
				_previewHeight,
				_st.files.confirmBg);
		}
		if (background.fillAll) {
			p.fillRect(
				padding.left(),
				0,
				background.width,
				height(),
				_st.files.confirmBg);
		}
	}

	if (_spoiler && _previewBlurred.isNull()) {
		_previewBlurred = BlurredPreviewFromPixmap(_preview, RectPart::None);
	}
	if (_spoiler || !tryPaintAnimation(p)) {
		const auto &pixmap = _spoiler ? _previewBlurred : _preview;
		const auto position = QPoint(_previewLeft, _previewTop);
		p.drawPixmap(position, pixmap);
		if (_spoiler) {
			const auto paused = On(PowerSaving::kChatSpoiler);
			FillSpoilerRect(
				p,
				QRect(position, pixmap.size() / pixmap.devicePixelRatio()),
				DefaultImageSpoiler().frame(
					_spoiler->index(crl::now(), paused)));
		}
	}
	const auto animationReady = _animated && isAnimatedPreviewReady();
	if (tdesktop_attach_single_media_show_play(
			_animated,
			animationReady,
			_spoiler != nullptr)) {
		const auto play = tdesktop_attach_single_media_play_rect(
			previewRect,
			st::msgFileLayout.thumbSize);
		const auto inner = QRect(play.left, play.top, play.width, play.height);
		p.setPen(Qt::NoPen);
		p.setBrush(st::msgDateImgBg);

		{
			PainterHighQualityEnabler hq(p);
			p.drawEllipse(inner);
		}

		auto icon = &st::historyFileInPlay;
		icon->paintInCenter(p, inner);
	}
	const auto badges = tdesktop_attach_single_media_badges(
		_canShowHighQualityBadge,
		_canShowAnimatedBadge,
		_videoQuality != 0,
		_ttlSeconds != 0,
		_sendWay.sendLargePhotos(),
		_sendWay.sendImagesAsPhotos());
	if (badges.highQuality) {
		PaintHighQualityBadge(
			p,
			_st,
			QRect(_previewLeft, _previewTop, _previewWidth, _previewHeight));
	}
	if (badges.animated) {
		PaintAnimatedBadge(
			p,
			_st,
			QRect(_previewLeft, _previewTop, _previewWidth, _previewHeight));
	}
	if (badges.videoQuality) {
		PaintVideoQualityBadge(
			p,
			QRect(_previewLeft, _previewTop, _previewWidth, _previewHeight),
			_videoQuality);
	}
	if (badges.ttl) {
		PaintMediaTtlBadge(
			p,
			QRect(_previewLeft, _previewTop, _previewWidth, _previewHeight),
			_ttlSeconds);
	}
}

void AbstractSingleMediaPreview::mousePressEvent(QMouseEvent *e) {
	if (isOverPreview(e->pos())) {
		_pressed = true;
	}
}

void AbstractSingleMediaPreview::mouseMoveEvent(QMouseEvent *e) {
	applyCursor((canModify() && isOverPreview(e->pos()))
		? style::cur_pointer
		: style::cur_default);
}

void AbstractSingleMediaPreview::mouseReleaseEvent(QMouseEvent *e) {
	if (base::take(_pressed) && isOverPreview(e->pos())) {
		if (e->button() == Qt::LeftButton && canModify()) {
			_photoEditorRequests.fire({});
		}
	}
}

bool AbstractSingleMediaPreview::canModify() const {
	// Video edits only apply when the file is sent as a video.
	return tdesktop_attach_single_media_can_modify(
		isPhoto(),
		_modifyAllowed,
		_sendWay.sendImagesAsPhotos());
}

void AbstractSingleMediaPreview::applyCursor(style::cursor cursor) {
	if (_cursor != cursor) {
		_cursor = cursor;
		setCursor(_cursor);
	}
}

int AbstractSingleMediaPreview::previewLeft() const {
	return _previewLeft;
}

int AbstractSingleMediaPreview::previewTop() const {
	return _previewTop;
}

int AbstractSingleMediaPreview::previewWidth() const {
	return _previewWidth;
}

int AbstractSingleMediaPreview::previewHeight() const {
	return _previewHeight;
}

void AbstractSingleMediaPreview::setAnimated(bool animated) {
	_animated = animated;
}

bool AbstractSingleMediaPreview::isPhoto() const {
	return drawBackground()
		&& !isAnimatedPreviewReady()
		&& !_animated;
}

} // namespace Ui
