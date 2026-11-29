/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/attach/attach_album_thumbnail.h"

#include "ui/chat/attach/attach_album_thumbnail_rust.h"

#include "core/mime_type.h" // Core::IsMimeSticker.
#include "lang/lang_keys.h"
#include "ui/chat/attach/attach_prepare.h"
#include "ui/effects/spoiler_mess.h"
#include "ui/image/image_prepare.h"
#include "ui/text/format_values.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/buttons.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/ui_utility.h"

#include "styles/style_boxes.h"
#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_chat_style.h"

#include <QtCore/QFileInfo>

namespace Ui {
namespace {

using namespace AlbumThumbnailRust;

[[nodiscard]] Rect ToRust(QRect rect) {
	return { rect.x(), rect.y(), rect.width(), rect.height() };
}

[[nodiscard]] QRect FromRust(Rect rect) {
	return { rect.x, rect.y, rect.width, rect.height };
}

} // namespace

AlbumThumbnail::AlbumThumbnail(
	const style::ComposeControls &st,
	const PreparedFile &file,
	const Text::MarkedContext &captionContext,
	const GroupMediaLayout &layout,
	QWidget *parent,
	Fn<void()> repaint,
	Fn<void(QRect)> repaintRect,
	Fn<void()> editCallback,
	Fn<void()> deleteCallback)
: _st(st)
, _layout(layout)
, _fullPreview(file.videoCover ? file.videoCover->preview : file.preview)
, _shrinkSize(tdesktop_attach_album_shrink_size(st::roundRadiusLarge))
, _isPhoto(file.type == PreparedFile::Type::Photo)
, _isVideo((file.type == PreparedFile::Type::Video)
	|| file.hasAudioEditScene())
, _canEditVideo(file.canEditVideo())
, _canShowHighQualityBadge(file.canUseHighQualityPhoto())
, _canShowAnimatedBadge(file.hasAnimatedEditScene()
	&& !file.hasAudioEditScene())
, _videoQuality(file.videoQuality())
, _ttlSeconds(file.ttlSeconds)
, _isCompressedSticker(Core::IsMimeSticker(file.information->filemime))
, _repaint(std::move(repaint))
, _repaintRect(std::move(repaintRect))
, _selectCheck(_st.files.selectCheck, _repaint)
, _selectable(tdesktop_attach_album_selectable(
	_isCompressedSticker,
	bool(file.archive),
	!file.path.isEmpty())) {
	Expects(!_fullPreview.isNull());

	moveToLayout(layout);

	using Option = Images::Option;
	const auto previewWidth = _fullPreview.width();
	const auto previewHeight = _fullPreview.height();
	const auto imageWidth = std::max(
		previewWidth / style::DevicePixelRatio(),
		st::minPhotoSize);
	const auto imageHeight = std::max(
		previewHeight / style::DevicePixelRatio(),
		st::minPhotoSize);
	_photo = PixmapFromImage(Images::Prepare(
		_fullPreview,
		QSize(previewWidth, previewHeight),
		{
			.options = Option::RoundLarge,
			.outer = { imageWidth, imageHeight },
		}));

	const auto &layoutSt = st::attachPreviewThumbLayout;
	const auto idealSize = layoutSt.thumbSize * style::DevicePixelRatio();
	const auto thumb = tdesktop_attach_album_file_thumb(
		previewWidth, previewHeight, idealSize);
	const auto fileThumbSize = QSize(thumb.width, thumb.height);
	_fileThumb = PixmapFromImage(Images::Prepare(
		_fullPreview,
		fileThumbSize,
		{
			.options = Option::RoundSmall,
			.outer = { layoutSt.thumbSize, layoutSt.thumbSize },
		}));

	const auto availableFileWidth = st::sendMediaPreviewSize
		- layoutSt.thumbSize
		- layoutSt.thumbSkip
		// Right buttons.
		- st::sendBoxAlbumGroupButtonFile.width * 2
		- st::sendBoxAlbumGroupEditInternalSkip * 2
		- st::sendBoxAlbumGroupSkipRight;
	const auto availableCaptionWidth = st::sendMediaPreviewSize
		- st::sendBoxAlbumGroupButtonFile.width * 2
		- st::sendBoxAlbumGroupEditInternalSkip * 2
		- st::sendBoxAlbumGroupSkipRight;
	_captionAvailableWidth = availableCaptionWidth;
	const auto filepath = file.path;
	if (file.archive) {
		_name = file.displayName;
		_status = tr::lng_folder_archive_status(tr::now);
	} else if (filepath.isEmpty()) {
		_name = file.displayName.isEmpty()
			? "image.png"
			: file.displayName;
		_status = FormatImageSizeText(file.originalDimensions);
	} else {
		auto fileinfo = QFileInfo(filepath);
		_name = file.displayName.isEmpty()
			? fileinfo.fileName()
			: file.displayName;
		_status = FormatSizeText(fileinfo.size());
	}
	_nameWidth = st::semiboldFont->width(_name);
	if (_nameWidth > availableFileWidth) {
		_name = st::semiboldFont->elided(
			_name,
			availableFileWidth,
			Qt::ElideMiddle);
		_nameWidth = st::semiboldFont->width(_name);
	}
	_statusWidth = st::normalFont->width(_status);
	auto caption = TextWithEntities{
		file.caption.text,
		TextUtilities::ConvertTextTagsToEntities(file.caption.tags),
	};
	caption = TextUtilities::SingleLine(caption);
	auto context = captionContext;
	const auto repaintCaption = context.repaint;
	context.repaint = [=] {
		if (repaintCaption) {
			repaintCaption();
		}
		if (!_lastRectOfCaption.isEmpty() && _repaintRect) {
			_repaintRect(_lastRectOfCaption);
		} else {
			_repaint();
		}
	};
	_captionContext = context;
	_caption.setMarkedText(
		st::defaultTextStyle,
		caption,
		kMarkupTextOptions,
		_captionContext);

	_editMedia.create(parent, _st.files.buttonFile);
	_deleteMedia.create(parent, _st.files.buttonFile);

	_editMedia->setClickedCallback(editCallback);
	_deleteMedia->setClickedCallback(deleteCallback);

	_editMedia->setIconOverride(&_st.files.buttonFileEdit);
	_deleteMedia->setIconOverride(&_st.files.buttonFileDelete);

	setSpoiler(file.spoiler);
	setSelected(file.selected, anim::type::instant);
	setButtonVisible(false);
}

void AlbumThumbnail::setSpoiler(bool spoiler) {
	Expects(_repaint != nullptr);

	_spoiler = spoiler
		? std::make_unique<SpoilerAnimation>(_repaint)
		: nullptr;
	_repaint();
}

void AlbumThumbnail::setCaption(const TextWithTags &caption) {
	auto marked = TextWithEntities{
		caption.text,
		TextUtilities::ConvertTextTagsToEntities(caption.tags),
	};
	marked = TextUtilities::SingleLine(marked);
	_caption.setMarkedText(
		st::defaultTextStyle,
		marked,
		kMarkupTextOptions,
		_captionContext);
	_repaint();
}

void AlbumThumbnail::setSelected(bool selected, anim::type animated) {
	_selectCheck.setChecked(selected, animated);
}

bool AlbumThumbnail::selected() const {
	return _selectCheck.checked();
}

bool AlbumThumbnail::selectable() const {
	return _selectable;
}

bool AlbumThumbnail::hasSpoiler() const {
	return _spoiler != nullptr;
}

void AlbumThumbnail::setButtonVisible(bool value) {
	_editMedia->setVisible(value);
	_deleteMedia->setVisible(value);
}

void AlbumThumbnail::moveButtons(int thumbTop) {
	const auto top = thumbTop + st::sendBoxFileGroupSkipTop;

	auto right = st::sendBoxFileGroupSkipRight + st::boxPhotoPadding.right();
	_deleteMedia->moveToRight(right, top);
	right += st::sendBoxFileGroupEditInternalSkip + _deleteMedia->width();
	_editMedia->moveToRight(right, top);
}

void AlbumThumbnail::resetLayoutAnimation() {
	_animateFromGeometry = std::nullopt;
}

void AlbumThumbnail::animateLayoutToInitial() {
	_animateFromGeometry = countRealGeometry();
	_suggestedMove = 0.;
	_albumPosition = QPoint(0, 0);
}

void AlbumThumbnail::moveToLayout(const GroupMediaLayout &layout) {
	using namespace Images;

	animateLayoutToInitial();
	_layout = layout;

	const auto width = _layout.geometry.width();
	const auto height = _layout.geometry.height();
	_albumCorners = GetCornersFromSides(_layout.sides);
	const auto pixSize = GetImageScaleSizeForGeometry(
		{ _fullPreview.width(), _fullPreview.height() },
		{ width, height });
	const auto pixWidth = pixSize.width() * style::DevicePixelRatio();
	const auto pixHeight = pixSize.height() * style::DevicePixelRatio();

	_albumImage = PixmapFromImage(Prepare(
		_fullPreview,
		QSize(pixWidth, pixHeight),
		{
			.options = RoundOptions(ImageRoundRadius::Large, _albumCorners),
			.outer = { width, height },
		}));
	_albumImageBlurred = QPixmap();
}

int AlbumThumbnail::photoHeight() const {
	return _photo.height() / style::DevicePixelRatio();
}

int AlbumThumbnail::fileHeight() const {
	return _isCompressedSticker
		? photoHeight()
		: st::attachPreviewThumbLayout.thumbSize + (_caption.isEmpty()
			? 0
			: (st::attachPreviewCaptionTopOffset + _caption.lineHeight()));
}

bool AlbumThumbnail::isCompressedSticker() const {
	return _isCompressedSticker;
}

bool AlbumThumbnail::canEditVideo() const {
	return _canEditVideo;
}

void AlbumThumbnail::setModifyAllowed(bool value) {
	_modifyAllowed = value;
}

bool AlbumThumbnail::canModify() const {
	return tdesktop_attach_album_can_modify(
		_isCompressedSticker, _isPhoto, _modifyAllowed);
}

void AlbumThumbnail::paintInAlbum(
		QPainter &p,
		int left,
		int top,
		float64 shrinkProgress,
		float64 moveProgress,
		bool showHighQualityBadge) {
	Expects(!std::isnan(shrinkProgress));
	const auto shrink = tdesktop_attach_album_interpolate(
		0, _shrinkSize, shrinkProgress);
	_lastShrinkValue = shrink;
	const auto geometry = countCurrentGeometry(
		moveProgress
	).translated(left, top);
	auto paintedTo = geometry;
	const auto revealed = _spoiler ? shrinkProgress : 1.;
	if (revealed > 0.) {
		if (tdesktop_attach_album_needs_frame(shrink, moveProgress)) {
			const auto size = geometry.size();
			paintedTo = geometry.marginsRemoved(
				{ shrink, shrink, shrink, shrink }
			);
			if (shrinkProgress < 1 && _albumCorners != RectPart::None) {
				prepareCache(size, shrink);
				p.drawImage(geometry.topLeft(), _albumCache);
			} else {
				drawSimpleFrame(p, paintedTo, size);
			}
		} else {
			p.drawPixmap(geometry.topLeft(), _albumImage);
		}
		if (_isVideo) {
			paintPlayVideo(p, geometry);
		}
	}
	if (revealed < 1.) {
		auto corners = Images::CornersMaskRef(
			Images::CornersMask(ImageRoundRadius::Large));
		if (!(_albumCorners & RectPart::TopLeft)) {
			corners.p[0] = nullptr;
		}
		if (!(_albumCorners & RectPart::TopRight)) {
			corners.p[1] = nullptr;
		}
		if (!(_albumCorners & RectPart::BottomLeft)) {
			corners.p[2] = nullptr;
		}
		if (!(_albumCorners & RectPart::BottomRight)) {
			corners.p[3] = nullptr;
		}
		p.setOpacity(1. - revealed);
		if (_albumImageBlurred.isNull()) {
			_albumImageBlurred = BlurredPreviewFromPixmap(
				_albumImage,
				_albumCorners);
		}
		p.drawPixmap(paintedTo, _albumImageBlurred);
		const auto paused = On(PowerSaving::kChatSpoiler);
		FillSpoilerRect(
			p,
			paintedTo,
			corners,
			DefaultImageSpoiler().frame(_spoiler->index(crl::now(), paused)),
			_cornerCache);
		p.setOpacity(1.);
	}

	_lastRectOfButtons = paintButtons(
		p,
		geometry,
		shrinkProgress);
	_lastRectOfModify = geometry;
	if (showHighQualityBadge && _canShowHighQualityBadge) {
		PaintHighQualityBadge(p, _st, paintedTo);
	}
	if (_canShowAnimatedBadge) {
		PaintAnimatedBadge(p, _st, paintedTo);
	}
	if (_videoQuality && !shrinkProgress) {
		PaintVideoQualityBadge(p, paintedTo, _videoQuality);
	}
	if (_ttlSeconds && !shrinkProgress) {
		PaintMediaTtlBadge(p, paintedTo, _ttlSeconds);
	}
}

void AlbumThumbnail::paintPlayVideo(QPainter &p, QRect geometry) {
	const auto innerSize = st::msgFileLayout.thumbSize;
	const auto inner = FromRust(tdesktop_attach_album_center_square(
		ToRust(geometry), innerSize));
	{
		PainterHighQualityEnabler hq(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::msgDateImgBg);
		p.drawEllipse(inner);
	}
	st::historyFileThumbPlay.paintInCenter(p, inner);
}

void AlbumThumbnail::prepareCache(QSize size, int shrink) {
	const auto sizeFrom = _animateFromGeometry
		? _animateFromGeometry->size()
		: QSize(0, 0);
	const auto cache = tdesktop_attach_album_cache_size(
		{ _layout.geometry.width(), _layout.geometry.height() },
		{ sizeFrom.width(), sizeFrom.height() });
	const auto cacheSize = QSize(cache.width, cache.height)
		* style::DevicePixelRatio();

	if (_albumCache.width() < cacheSize.width()
		|| _albumCache.height() < cacheSize.height()) {
		_albumCache = QImage(cacheSize, QImage::Format_ARGB32_Premultiplied);
		_albumCache.setDevicePixelRatio(style::DevicePixelRatio());
	}
	_albumCache.fill(Qt::transparent);
	{
		Painter p(&_albumCache);
		const auto to = QRect(QPoint(), size).marginsRemoved(
			{ shrink, shrink, shrink, shrink }
		);
		drawSimpleFrame(p, to, size);
	}
	_albumCache = Images::Round(
		std::move(_albumCache),
		ImageRoundRadius::Large,
		_albumCorners,
		QRect(QPoint(), size * style::DevicePixelRatio()));
}

void AlbumThumbnail::drawSimpleFrame(QPainter &p, QRect to, QSize size) const {
	const auto fullWidth = _fullPreview.width();
	const auto fullHeight = _fullPreview.height();
	const auto previewSize = GetImageScaleSizeForGeometry(
		{ fullWidth, fullHeight },
		{ size.width(), size.height() });
	const auto previewWidth = previewSize.width() * style::DevicePixelRatio();
	const auto previewHeight = previewSize.height() * style::DevicePixelRatio();
	const auto width = size.width() * style::DevicePixelRatio();
	const auto height = size.height() * style::DevicePixelRatio();
	const auto frame = tdesktop_attach_album_frame(
		{ fullWidth, fullHeight },
		{ previewWidth, previewHeight },
		{ width, height },
		{ to.width(), to.height() });
	const auto from = FromRust(frame.source);
	const auto fillBlack = QMargins(
		frame.left, frame.top, frame.right, frame.bottom);

	p.drawImage(to.marginsRemoved(fillBlack), _fullPreview, from);
	if (fillBlack.top() > 0) {
		p.fillRect(to.x(), to.y(), to.width(), fillBlack.top(), st::imageBg);
	}
	if (fillBlack.bottom() > 0) {
		p.fillRect(
			to.x(),
			to.y() + to.height() - fillBlack.bottom(),
			to.width(),
			fillBlack.bottom(),
			st::imageBg);
	}
	if (fillBlack.left() > 0) {
		p.fillRect(
			to.x(),
			to.y() + fillBlack.top(),
			fillBlack.left(),
			to.height() - fillBlack.top() - fillBlack.bottom(),
			st::imageBg);
	}
	if (fillBlack.right() > 0) {
		p.fillRect(
			to.x() + to.width() - fillBlack.right(),
			to.y() + fillBlack.top(),
			fillBlack.right(),
			to.height() - fillBlack.top() - fillBlack.bottom(),
			st::imageBg);
	}
}

void AlbumThumbnail::paintPhoto(
		Painter &p,
		int left,
		int top,
		int outerWidth,
		bool showHighQualityBadge) {
	const auto size = _photo.size() / style::DevicePixelRatio();
	if (_spoiler && _photoBlurred.isNull()) {
		_photoBlurred = BlurredPreviewFromPixmap(
			_photo,
			RectPart::AllCorners);
	}
	const auto &pixmap = _spoiler ? _photoBlurred : _photo;
	const auto imageLeft = tdesktop_attach_album_center_x(
		left, st::sendMediaPreviewSize, size.width());
	const auto rect = QRect(
		imageLeft,
		top,
		pixmap.width() / pixmap.devicePixelRatio(),
		pixmap.height() / pixmap.devicePixelRatio());
	p.drawPixmapLeft(
		imageLeft,
		top,
		outerWidth,
		pixmap);
	if (_spoiler) {
		const auto paused = On(PowerSaving::kChatSpoiler);
		FillSpoilerRect(
			p,
			rect,
			Images::CornersMaskRef(
				Images::CornersMask(ImageRoundRadius::Large)),
			DefaultImageSpoiler().frame(_spoiler->index(crl::now(), paused)),
			_cornerCache);
	} else if (_isVideo) {
		paintPlayVideo(p, rect);
	}

	const auto topLeft = QPoint{ left, top };

	_lastRectOfButtons = paintButtons(
		p,
		QRect(left, top, st::sendMediaPreviewSize, size.height()),
		0);

	_lastRectOfModify = QRect(topLeft, size);
	if (showHighQualityBadge && _canShowHighQualityBadge) {
		PaintHighQualityBadge(p, _st, rect);
	}
	if (_canShowAnimatedBadge) {
		PaintAnimatedBadge(p, _st, rect);
	}
	if (_videoQuality) {
		PaintVideoQualityBadge(p, rect, _videoQuality);
	}
}

void AlbumThumbnail::paintFile(
		Painter &p,
		int left,
		int top,
		int outerWidth) {

	if (isCompressedSticker()) {
		auto spoiler = base::take(_spoiler);
		paintPhoto(p, left, top, outerWidth, false);
		_spoiler = base::take(spoiler);
		return;
	}
	const auto &st = st::attachPreviewThumbLayout;
	const auto textLeft = left + st.thumbSize + st.thumbSkip;

	p.drawPixmap(left, top, _fileThumb);
	const auto checkSize = _st.files.selectCheck.size;
	_selectCheck.paint(
		p,
		left + st.thumbSize - checkSize,
		top + st.thumbSize - checkSize,
		outerWidth);
	p.setFont(st::semiboldFont);
	p.setPen(_st.files.nameFg);
	p.drawTextLeft(
		textLeft,
		top + st.nameTop,
		outerWidth,
		_name,
		_nameWidth);
	p.setFont(st::normalFont);
	p.setPen(_st.files.statusFg);
	p.drawTextLeft(
		textLeft,
		top + st.statusTop,
		outerWidth,
		_status,
		_statusWidth);
	if (!_caption.isEmpty()) {
		p.setPen(_st.files.nameFg);
		const auto captionLineHeight = _caption.lineHeight();
		const auto captionTop = top
			+ st.thumbSize
			+ st::attachPreviewCaptionTopOffset;
		_lastRectOfCaption = QRect(
			left,
			captionTop,
			_captionAvailableWidth,
			captionLineHeight) + st::attachPreviewCaptionRepaintMargin;
		_caption.draw(p, {
			.position = { left, captionTop },
			.outerWidth = outerWidth,
			.availableWidth = _captionAvailableWidth,
			.align = style::al_left,
			.elisionLines = 1,
			.elisionBreakEverywhere = true,
		});
	} else {
		_lastRectOfCaption = {};
	}

	_lastRectOfModify = QRect(
		QPoint(left, top),
		_fileThumb.size() / style::DevicePixelRatio());
}

QRect AlbumThumbnail::geometry() const {
	return _layout.geometry;
}

bool AlbumThumbnail::containsPoint(QPoint position) const {
	return _layout.geometry.contains(position);
}

bool AlbumThumbnail::buttonsContainPoint(QPoint position) const {
	return tdesktop_attach_album_action_hit(
		canModify(),
		_lastRectOfModify.contains(position),
		_lastRectOfButtons.contains(position));
}

AttachButtonType AlbumThumbnail::buttonTypeFromPoint(QPoint position) const {
	const auto center = _lastRectOfButtons.center();
	switch (tdesktop_attach_album_action(
		canModify(),
		_lastRectOfModify.contains(position),
		_lastRectOfButtons.contains(position),
		_buttons.vertical(),
		position.x(), position.y(), center.x(), center.y())) {
	case Action::Edit: return AttachButtonType::Edit;
	case Action::Delete: return AttachButtonType::Delete;
	case Action::Modify: return AttachButtonType::Modify;
	case Action::None: return AttachButtonType::None;
	}
	Unexpected("Album thumbnail action.");
}

int AlbumThumbnail::distanceTo(QPoint position) const {
	const auto center = _layout.geometry.center();
	return tdesktop_attach_album_distance(
		center.x(), center.y(), position.x(), position.y());
}

bool AlbumThumbnail::isPointAfter(QPoint position) const {
	return tdesktop_attach_album_is_after(
		position.x(), _layout.geometry.center().x());
}

void AlbumThumbnail::moveInAlbum(QPoint to) {
	_albumPosition = to;
}

QPoint AlbumThumbnail::center() const {
	return FromRust(tdesktop_attach_album_real_geometry(
		ToRust(_layout.geometry),
		_albumPosition.x(), _albumPosition.y(), 0., 0)).center();
}

void AlbumThumbnail::suggestMove(float64 delta, Fn<void()> callback) {
	if (tdesktop_attach_album_move_changed(_suggestedMove, delta)) {
		_suggestedMoveAnimation.start(
			std::move(callback),
			_suggestedMove,
			delta,
			kShrinkDuration);
		_suggestedMove = delta;
	}
}

QRect AlbumThumbnail::countRealGeometry() const {
	const auto move = _suggestedMoveAnimation.value(_suggestedMove);
	Expects(!std::isnan(move * _lastShrinkValue));
	return FromRust(tdesktop_attach_album_real_geometry(
		ToRust(_layout.geometry),
		_albumPosition.x(), _albumPosition.y(), move, _lastShrinkValue));
}

QRect AlbumThumbnail::countCurrentGeometry(float64 progress) const {
	const auto now = countRealGeometry();
	return FromRust(tdesktop_attach_album_current_geometry(
		ToRust(now),
		_animateFromGeometry ? ToRust(*_animateFromGeometry) : Rect{},
		_animateFromGeometry.has_value(),
		progress));
}

void AlbumThumbnail::finishAnimations() {
	_suggestedMoveAnimation.stop();
}

QRect AlbumThumbnail::paintButtons(
		QPainter &p,
		QRect geometry,
		float64 shrinkProgress) {
	const auto &skipRight = st::sendBoxAlbumGroupSkipRight;
	const auto &skipTop = st::sendBoxAlbumGroupSkipTop;
	const auto outerWidth = geometry.width();
	const auto outerHeight = geometry.height();
	const auto orientation = tdesktop_attach_album_orientation(
		{ outerWidth, outerHeight },
		{ st::sendBoxAlbumGroupSize.width(), st::sendBoxAlbumGroupSize.height() });
	if (orientation == Orientation::Hidden) {
		return QRect();
	}
	_buttons.setVertical(orientation == Orientation::Vertical);
	const auto groupWidth = _buttons.width();
	const auto group = tdesktop_attach_album_button_position(
		ToRust(geometry), { groupWidth, _buttons.height() }, skipRight, skipTop);

	const auto opacity = p.opacity();
	p.setOpacity(1.0 - shrinkProgress);
	_buttons.paint(p, group.x, group.y);
	p.setOpacity(opacity);

	return QRect(group.x, group.y, groupWidth, _buttons.height());
}

} // namespace Ui
