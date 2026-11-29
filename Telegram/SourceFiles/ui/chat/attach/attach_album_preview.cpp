/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/attach/attach_album_preview.h"

#include "ui/chat/attach/attach_album_preview_rust.h"
#include "ui/chat/attach/attach_album_thumbnail.h"
#include "ui/chat/attach/attach_prepare.h"
#include "ui/effects/spoiler_mess.h"
#include "ui/painter.h"

#include "styles/style_boxes.h"
#include "styles/style_chat.h"
#include "styles/style_layers.h"

#include <QtWidgets/QApplication>

namespace Media::Streaming {

[[nodiscard]] QImage PrepareBlurredBackground(QSize outer, QImage frame);

} // namespace Media::Streaming

namespace Ui {
namespace {

using namespace AlbumPreviewRust;

template <typename Thumbs, typename Height>
int ListHeight(const Thumbs &thumbs, Height height) {
	const auto skip = st::sendMediaRowSkip;
	auto top = 0;
	for (const auto &thumb : thumbs) {
		top = tg_album_preview_row(top, (thumb.get()->*height)(), skip, 0).next;
	}
	return tg_album_preview_list_height(top, skip);
}

constexpr auto kDragDuration = crl::time(200);

} // namespace

AlbumPreview::AlbumPreview(
	QWidget *parent,
	const style::ComposeControls &st,
	gsl::span<Ui::PreparedFile> items,
	const Text::MarkedContext &captionContext,
	SendFilesWay way)
: RpWidget(parent)
, _st(st)
, _captionContext(captionContext)
, _sendWay(way)
, _dragTimer([=] { switchToDrag(); }) {
	setMouseTracking(true);
	prepareThumbs(items);
	updateSize();
	updateFileRows();
}

AlbumPreview::~AlbumPreview() = default;

void AlbumPreview::setSendWay(SendFilesWay way) {
	if (_sendWay != way) {
		cancelDrag();
		_sendWay = way;
	}
	updateSize();
	updateFileRows();
	update();
}

void AlbumPreview::setCaption(int index, const TextWithTags &caption) {
	if (index < 0 || index >= _thumbs.size()) {
		return;
	}
	const auto realIndex = _order[index];
	const auto oldHeight = _thumbs[realIndex]->fileHeight();
	_thumbs[realIndex]->setCaption(caption);
	const auto newHeight = _thumbs[realIndex]->fileHeight();
	if (oldHeight == newHeight) {
		return;
	}
	const auto firstFileHeight = _thumbs.front()->fileHeight();
	_hasMixedFileHeights = ranges::any_of(
		_thumbs,
		[=](const auto &thumb) {
			return thumb->fileHeight() != firstFileHeight;
		});
	_filesHeight = ListHeight(_thumbs, &AlbumThumbnail::fileHeight);
	updateSize();
	updateFileRows();
}

int AlbumPreview::indexFromPoint(QPoint position) const {
	const auto thumb = findThumb(position);
	return thumb ? orderIndex(thumb) : -1;
}

void AlbumPreview::updateFileRows() {
	Expects(_order.size() == _thumbs.size());

	const auto isFile = !_sendWay.sendImagesAsPhotos();
	auto top = 0;
	for (auto i = 0; i < _order.size(); i++) {
		const auto &thumb = _thumbs[_order[i]];
		thumb->setButtonVisible(isFile && !thumb->isCompressedSticker());
		// Video edits only apply when the file is sent as a video.
		thumb->setModifyAllowed(!isFile && thumb->canEditVideo());
		thumb->moveButtons(top);
		top = tg_album_preview_row(
			top,
			thumb->fileHeight(),
			st::sendMediaRowSkip,
			0).next;
	}
}

base::flat_set<int> AlbumPreview::collectSpoileredIndices() {
	auto result = base::flat_set<int>();
	result.reserve(_thumbs.size());
	auto i = 0;
	for (const auto &thumb : _thumbs) {
		if (thumb->hasSpoiler()) {
			result.emplace(i);
		}
		++i;
	}
	return result;
}

bool AlbumPreview::canHaveSpoiler(int index) const {
	return _sendWay.sendImagesAsPhotos();
}

void AlbumPreview::toggleSpoilers(bool enabled) {
	for (auto &thumb : _thumbs) {
		thumb->setSpoiler(enabled);
	}
}

void AlbumPreview::setSelectionMode(bool enabled) {
	_selectionMode = enabled;
}

void AlbumPreview::setSelected(int index, bool selected) {
	if (index >= 0 && index < _order.size()) {
		_thumbs[_order[index]]->setSelected(selected);
	}
}

std::vector<int> AlbumPreview::takeOrder() {
	//Expects(_thumbs.size() == _order.size());
	//Expects(_itemsShownDimensions.size() == _order.size());

	auto reordered = std::vector<std::unique_ptr<AlbumThumbnail>>();
	auto reorderedShownDimensions = std::vector<QSize>();
	reordered.reserve(_thumbs.size());
	reorderedShownDimensions.reserve(_itemsShownDimensions.size());
	for (auto index : _order) {
		reordered.push_back(std::move(_thumbs[index]));
		reorderedShownDimensions.push_back(_itemsShownDimensions[index]);
	}
	_thumbs = std::move(reordered);
	_itemsShownDimensions = std::move(reorderedShownDimensions);
	return std::exchange(_order, defaultOrder());
}

auto AlbumPreview::generateOrderedLayout() const
-> std::vector<GroupMediaLayout> {
	auto layout = LayoutMediaGroup(
		_itemsShownDimensions,
		st::sendMediaPreviewSize,
		st::historyGroupWidthMin / 2,
		st::historyGroupSkip / 2);
	Assert(layout.size() == _order.size());
	return layout;
}

std::vector<int> AlbumPreview::defaultOrder(int count) const {
	if (count < 0) {
		count = _order.size();
	}
	auto result = std::vector<int>(count);
	tg_album_preview_default_order(result.data(), result.size());
	return result;
}

void AlbumPreview::prepareThumbs(gsl::span<Ui::PreparedFile> items) {
	_order = defaultOrder(items.size());
	_itemsShownDimensions = ranges::views::all(
		_order
	) | ranges::views::transform([&](int index) {
		return items[index].shownDimensions;
	}) | ranges::to_vector;

	const auto count = int(_order.size());
	const auto layout = generateOrderedLayout();
	_thumbs.reserve(count);
	for (auto i = 0; i != count; ++i) {
		const auto self = std::make_shared<AlbumThumbnail*>(nullptr);
		_thumbs.push_back(std::make_unique<AlbumThumbnail>(
			_st,
			items[i],
			_captionContext,
			layout[i],
			this,
			[=] { update(); },
			[=](QRect rect) { update(rect); },
			[=] { changeThumbByIndex(orderIndex(*self)); },
			[=] { deleteThumbByIndex(orderIndex(*self)); }));
		*self = _thumbs.back().get();
		if (_thumbs.back()->isCompressedSticker()) {
			_hasMixedFileHeights = true;
		}
	}
	_thumbsHeight = countLayoutHeight(layout);
	_photosHeight = ListHeight(_thumbs, &AlbumThumbnail::photoHeight);

	const auto firstFileHeight = _thumbs.front()->fileHeight();
	_hasMixedFileHeights = _hasMixedFileHeights || ranges::any_of(
		_thumbs,
		[=](const auto &thumb) {
			return thumb->fileHeight() != firstFileHeight;
		});
	_filesHeight = ListHeight(_thumbs, &AlbumThumbnail::fileHeight);
}

int AlbumPreview::contentLeft() const {
	return (st::boxWideWidth - st::sendMediaPreviewSize) / 2;
}

int AlbumPreview::contentTop() const {
	return 0;
}

AlbumThumbnail *AlbumPreview::findThumb(QPoint position) const {
	position -= QPoint(contentLeft(), contentTop());

	auto top = 0;
	const auto isPhotosWay = _sendWay.sendImagesAsPhotos();
	const auto skip = st::sendMediaRowSkip;
	auto find = [&](const auto &thumb) {
		if (_sendWay.groupFiles() && _sendWay.sendImagesAsPhotos()) {
			return thumb->containsPoint(position);
		}
		const auto row = tg_album_preview_row(
			top,
			isPhotosWay ? thumb->photoHeight() : thumb->fileHeight(),
			skip,
			position.y());
		top = row.next;
		return row.hit;
	};

	const auto i = ranges::find_if(_thumbs, std::move(find));
	return (i == _thumbs.end()) ? nullptr : i->get();
}

not_null<AlbumThumbnail*> AlbumPreview::findClosestThumb(
	QPoint position) const {
	Expects(_draggedThumb != nullptr);

	if (const auto exact = findThumb(position)) {
		return exact;
	}
	const auto dragged = ranges::find_if(_thumbs, [&](const auto &thumb) {
		return thumb.get() == _draggedThumb;
	});
	Assert(dragged != _thumbs.end());
	const auto distance = [&](std::size_t index) {
		return _thumbs[index]->distanceTo(position);
	};
	const auto index = tg_album_preview_nearest(
		_thumbs.size(),
		dragged - _thumbs.begin(),
		&distance,
		[](const void *context, std::size_t index) {
			return (*static_cast<const decltype(distance)*>(context))(index);
		});
	return _thumbs[index].get();
}

int AlbumPreview::orderIndex(not_null<AlbumThumbnail*> thumb) const {
	const auto i = ranges::find_if(_thumbs, [&](const auto &entry) {
		return entry.get() == thumb;
	});
	Assert(i != _thumbs.end());
	const auto index = tg_album_preview_order_index(
		_order.data(),
		_order.size(),
		int(i - _thumbs.begin()));
	Assert(index >= 0);
	return index;
}

void AlbumPreview::cancelDrag() {
	_thumbsHeightAnimation.stop();
	_finishDragAnimation.stop();
	_shrinkAnimation.stop();
	if (_draggedThumb) {
		_draggedThumb->moveInAlbum({ 0, 0 });
		_draggedThumb = nullptr;
	}
	if (_suggestedThumb) {
		const auto suggestedIndex = orderIndex(_suggestedThumb);
		if (suggestedIndex > 0) {
			_thumbs[_order[suggestedIndex - 1]]->suggestMove(0., [] {});
		}
		if (suggestedIndex < int(_order.size() - 1)) {
			_thumbs[_order[suggestedIndex + 1]]->suggestMove(0., [] {});
		}
		_suggestedThumb->suggestMove(0., [] {});
		_suggestedThumb->finishAnimations();
		_suggestedThumb = nullptr;
	}
	_paintedAbove = nullptr;
	update();
}

void AlbumPreview::finishDrag() {
	Expects(_draggedThumb != nullptr);
	Expects(_suggestedThumb != nullptr);

	if (_suggestedThumb != _draggedThumb) {
		const auto currentIndex = orderIndex(_draggedThumb);
		const auto newIndex = orderIndex(_suggestedThumb);
		tg_album_preview_move(
			_order.data(),
			_order.size(),
			currentIndex,
			newIndex);
		const auto layout = generateOrderedLayout();
		for (auto i = 0, count = int(_order.size()); i != count; ++i) {
			_thumbs[_order[i]]->moveToLayout(layout[i]);
		}
		_finishDragAnimation.start([=] { update(); }, 0., 1., kDragDuration);

		updateSizeAnimated(layout);
		_orderUpdated.fire({});
	} else {
		for (const auto &thumb : _thumbs) {
			thumb->resetLayoutAnimation();
		}
		_draggedThumb->animateLayoutToInitial();
		_finishDragAnimation.start([=] { update(); }, 0., 1., kDragDuration);
	}
}

int AlbumPreview::countLayoutHeight(
	const std::vector<GroupMediaLayout> &layout) const {
	const auto accumulator = [](int current, const auto &item) {
		return std::max(current, item.geometry.y() + item.geometry.height());
	};
	return ranges::accumulate(layout, 0, accumulator);
}

void AlbumPreview::updateSizeAnimated(
		const std::vector<GroupMediaLayout> &layout) {
	const auto newHeight = countLayoutHeight(layout);
	if (newHeight != _thumbsHeight) {
		_thumbsHeightAnimation.start(
			[=] { updateSize(); },
			_thumbsHeight,
			newHeight,
			kDragDuration);
		_thumbsHeight = newHeight;
	}
}

void AlbumPreview::updateSize() {
	const auto newHeight = [&] {
		if (!_sendWay.sendImagesAsPhotos()) {
			return _filesHeight;
		} else if (!_sendWay.groupFiles()) {
			return _photosHeight;
		} else {
			return int(base::SafeRound(_thumbsHeightAnimation.value(
				_thumbsHeight)));
		}
	}();
	if (height() != newHeight) {
		resize(st::boxWideWidth, newHeight);
	}
}

void AlbumPreview::paintEvent(QPaintEvent *e) {
	Painter p(this);

	if (!_sendWay.sendImagesAsPhotos()) {
		paintFiles(p, e->rect());
	} else if (!_sendWay.groupFiles()) {
		paintPhotos(p, e->rect());
	} else {
		paintAlbum(p);
	}
}

void AlbumPreview::paintAlbum(Painter &p) const {
	const auto shrink = _shrinkAnimation.value(_draggedThumb ? 1. : 0.);
	const auto moveProgress = _finishDragAnimation.value(1.);
	const auto left = contentLeft();
	const auto top = contentTop();
	for (const auto &thumb : _thumbs) {
		if (thumb.get() != _paintedAbove) {
			thumb->paintInAlbum(
				p,
				left,
				top,
				shrink,
				moveProgress,
				_sendWay.sendLargePhotos());
		}
	}
	if (_paintedAbove) {
		_paintedAbove->paintInAlbum(
			p,
			left,
			top,
			shrink,
			moveProgress,
			_sendWay.sendLargePhotos());
	}
}

void AlbumPreview::paintPhotos(Painter &p, QRect clip) const {
	const auto left = (st::boxWideWidth - st::sendMediaPreviewSize) / 2;
	auto top = 0;
	const auto outerWidth = width();
	for (const auto &thumb : _thumbs) {
		const auto row = tg_album_preview_row(
			top,
			thumb->photoHeight(),
			st::sendMediaRowSkip,
			clip.y());
		const auto guard = gsl::finally([&] {
			top = row.next;
		});
		if (top >= clip.y() + clip.height()) {
			break;
		} else if (row.bottom <= clip.y()) {
			continue;
		}
		thumb->paintPhoto(
			p,
			left,
			top,
			outerWidth,
			_sendWay.sendLargePhotos());
	}
}

void AlbumPreview::paintFiles(Painter &p, QRect clip) const {
	const auto left = (st::boxWideWidth - st::sendMediaPreviewSize) / 2;
	const auto outerWidth = width();
	if (!_hasMixedFileHeights) {
		const auto fileHeight = _thumbs.front()->fileHeight()
			+ st::sendMediaRowSkip;
		const auto range = tg_album_preview_paint_range(
			clip.y(),
			clip.height(),
			fileHeight,
			int(_thumbs.size()));
		auto top = range.top;
		for (auto i = range.from; i != range.till; ++i) {
			_thumbs[i]->paintFile(p, left, top, outerWidth);
			top += fileHeight;
		}
	} else {
		auto top = 0;
		for (const auto &thumb : _thumbs) {
			const auto row = tg_album_preview_row(
				top,
				thumb->fileHeight(),
				st::sendMediaRowSkip,
				clip.y());
			const auto guard = gsl::finally([&] {
				top = row.next;
			});
			if (top >= clip.y() + clip.height()) {
				break;
			} else if (row.bottom <= clip.y()) {
				continue;
			}
			thumb->paintFile(p, left, top, outerWidth);
		}
	}
}

void AlbumPreview::deleteThumbByIndex(int index) {
	if (index < 0) {
		return;
	}
	_thumbDeleted.fire(std::move(index));
}

void AlbumPreview::changeThumbByIndex(int index) {
	if (index < 0) {
		return;
	}
	_thumbChanged.fire(std::move(index));
}

void AlbumPreview::modifyThumbByIndex(int index) {
	if (index < 0) {
		return;
	}
	_thumbModified.fire(std::move(index));
}

void AlbumPreview::thumbButtonsCallback(
		not_null<AlbumThumbnail*> thumb,
		AttachButtonType type) {
	const auto index = orderIndex(thumb);

	switch (type) {
	case AttachButtonType::None: return;
	case AttachButtonType::Edit: changeThumbByIndex(index); break;
	case AttachButtonType::Delete: deleteThumbByIndex(index); break;
	case AttachButtonType::Modify:
		cancelDrag();
		modifyThumbByIndex(index);
		break;
	}
}

void AlbumPreview::mousePressEvent(QMouseEvent *e) {
	if (_finishDragAnimation.animating()) {
		return;
	}
	const auto position = e->pos();
	cancelDrag();
	if (const auto thumb = findThumb(position)) {
		if (selectingByClick(e, thumb)) {
			_selectPressedThumb = thumb;
			return;
		}
		_draggedStartPosition = position;
		_pressedThumb = thumb;
		_pressedButtonType = thumb->buttonTypeFromPoint(position);

		const auto isAlbum = _sendWay.sendImagesAsPhotos()
			&& _sendWay.groupFiles();
		switch (tg_album_preview_press(
				isAlbum,
				e->button() == Qt::LeftButton,
				_pressedButtonType == AttachButtonType::None,
				_pressedButtonType == AttachButtonType::Modify)) {
		case PressAction::CancelTimer: _dragTimer.cancel(); break;
		case PressAction::StartDrag: switchToDrag(); break;
		case PressAction::StartTimer:
			_dragTimer.callOnce(QApplication::startDragTime());
			break;
		case PressAction::KeepTimer: break;
		}
	}
}

void AlbumPreview::mouseMoveEvent(QMouseEvent *e) {
	if (!_sendWay.sendImagesAsPhotos() && !_hasMixedFileHeights) {
		applyCursor(style::cur_default);
		return;
	}
	if (_dragTimer.isActive()) {
		_dragTimer.cancel();
		switchToDrag();
	}
	const auto isAlbum = _sendWay.sendImagesAsPhotos()
		&& _sendWay.groupFiles();
	if (isAlbum && _draggedThumb) {
		const auto position = e->pos();
		_draggedThumb->moveInAlbum(position - _draggedStartPosition);
		updateSuggestedDrag(_draggedThumb->center());
		update();
	} else {
		const auto thumb = findThumb(e->pos());
		const auto regularCursor = isAlbum
			? style::cur_pointer
			: style::cur_default;
		const auto cursor = thumb
			? (thumb->buttonsContainPoint(e->pos())
				? style::cur_pointer
				: regularCursor)
			: style::cur_default;
		applyCursor(cursor);
	}
}

void AlbumPreview::applyCursor(style::cursor cursor) {
	if (_cursor != cursor) {
		_cursor = cursor;
		setCursor(_cursor);
	}
}

void AlbumPreview::updateSuggestedDrag(QPoint position) {
	const auto nearest = findClosestThumb(position);
	const auto nearestIndex = orderIndex(nearest);
	const auto draggedIndex = orderIndex(_draggedThumb);
	const auto closestIndex = tg_album_preview_drop(
		nearestIndex,
		draggedIndex,
		nearest->isPointAfter(position));
	const auto closest = _thumbs[_order[closestIndex]].get();

	if (_suggestedThumb == closest) {
		return;
	}

	const auto last = int(_order.size()) - 1;
	if (_suggestedThumb) {
		const auto suggestedIndex = orderIndex(_suggestedThumb);
		const auto neighbor = tg_album_preview_neighbor(
			suggestedIndex,
			draggedIndex,
			last);
		if (neighbor >= 0) {
			_thumbs[_order[neighbor]]->suggestMove(0., [=] { update(); });
		}
		_suggestedThumb->suggestMove(0., [=] { update(); });
	}
	_suggestedThumb = closest;
	const auto suggestedIndex = closestIndex;
	if (_suggestedThumb != _draggedThumb) {
		const auto delta = double(tg_album_preview_direction(
			suggestedIndex,
			draggedIndex));
		const auto neighbor = tg_album_preview_neighbor(
			suggestedIndex,
			draggedIndex,
			last);
		if (neighbor >= 0) {
			_thumbs[_order[neighbor]]->suggestMove(-delta, [=] { update(); });
		}
		_suggestedThumb->suggestMove(delta, [=] { update(); });
	}
}

void AlbumPreview::mouseReleaseEvent(QMouseEvent *e) {
	if (const auto thumb = base::take(_selectPressedThumb)) {
		if (e->button() == Qt::LeftButton && findThumb(e->pos()) == thumb) {
			_thumbSelected.fire(orderIndex(thumb));
		}
		return;
	}
	if (_draggedThumb) {
		finishDrag();
		_shrinkAnimation.start(
			[=] { update(); },
			1.,
			0.,
			AlbumThumbnail::kShrinkDuration);
		_draggedThumb = nullptr;
		_suggestedThumb = nullptr;
		update();
	} else if (const auto thumb = base::take(_pressedThumb)) {
		const auto was = _pressedButtonType;
		const auto now = thumb->buttonTypeFromPoint(e->pos());
		if (tg_album_preview_release(
				e->button() == Qt::LeftButton,
				was == now)) {
			thumbButtonsCallback(thumb, now);
		}
	}
	_pressedButtonType = AttachButtonType::None;
}

bool AlbumPreview::selectingByClick(
		QMouseEvent *e,
		not_null<AlbumThumbnail*> thumb) const {
	return !_sendWay.sendImagesAsPhotos()
		&& thumb->selectable()
		&& (e->button() == Qt::LeftButton)
		&& tg_album_preview_select(
			_selectionMode,
			!_selectionMode && e->modifiers().testFlag(Qt::ControlModifier));
}

void AlbumPreview::switchToDrag() {
	_paintedAbove
		= _suggestedThumb
		= _draggedThumb
		= base::take(_pressedThumb);
	_shrinkAnimation.start(
		[=] { update(); },
		0.,
		1.,
		AlbumThumbnail::kShrinkDuration);
	applyCursor(style::cur_sizeall);
	update();
}

QImage AlbumPreview::generatePriceTagBackground() const {
	auto wmax = 0;
	auto hmax = 0;
	for (auto &thumb : _thumbs) {
		const auto geometry = thumb->geometry();
		accumulate_max(wmax, geometry.x() + geometry.width());
		accumulate_max(hmax, geometry.y() + geometry.height());
	}
	const auto size = QSize(wmax, hmax);
	if (size.isEmpty()) {
		return {};
	}
	const auto ratio = style::DevicePixelRatio();
	const auto full = size * ratio;
	const auto skip = st::historyGroupSkip;
	auto result = QImage(full, QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(ratio);
	result.fill(Qt::black);
	auto p = QPainter(&result);
	auto hq = PainterHighQualityEnabler(p);
	for (auto &thumb : _thumbs) {
		const auto geometry = thumb->geometry();
		if (geometry.isEmpty()) {
			continue;
		}
		const auto w = geometry.width();
		const auto h = geometry.height();
		const auto wscale = (w + skip) / float64(w);
		const auto hscale = (h + skip) / float64(h);
		p.save();
		p.translate(geometry.center());
		p.scale(wscale, hscale);
		p.translate(-geometry.center());
		thumb->paintInAlbum(p, 0, 0, 1., 1., _sendWay.sendLargePhotos());
		p.restore();
	}
	p.end();

	return ::Media::Streaming::PrepareBlurredBackground(
		full,
		std::move(result));
}

} // namespace Ui
