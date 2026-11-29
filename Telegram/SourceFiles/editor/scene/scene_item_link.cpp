/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/scene/scene_item_link.h"

#include "editor/scene/scene_link_location_rust.h"
#include "lang/lang_keys.h"
#include "ui/widgets/popup_menu.h"

#include "styles/style_media_player.h"
#include "styles/style_menu_icons.h"

#include <QtWidgets/QGraphicsSceneMouseEvent>

namespace Editor {
namespace {

using namespace SceneLinkLocationRust;

static_assert(std::uint8_t(LinkStyle::Framed) == 0);
static_assert(std::uint8_t(LinkStyle::SemiTransparent) == 1);
static_assert(std::uint8_t(LinkStyle::Opaque) == 2);

[[nodiscard]] LinkStyle CycleStyle(LinkStyle style, bool reverse) {
	const auto result = tdesktop_editor_link_cycle_style(
		std::uint8_t(style),
		reverse);
	if (result <= std::uint8_t(LinkStyle::Opaque)) {
		return LinkStyle(result);
	} else if (reverse) {
		Unexpected("Link style in PreviousStyle.");
	}
	Unexpected("Link style in NextStyle.");
}

} // namespace

ItemLink::ItemLink(LinkPreview link, ItemBase::Data data)
: ItemBase(data)
, _link(std::move(link))
, _imageSize(data.imageSize)
, _pill(MakePill(_link, _imageSize)) {
	setAspectRatio(_pill.size().height() / _pill.size().width());
}

LinkPill ItemLink::MakePill(const LinkPreview &link, QSize imageSize) {
	const auto width = imageSize.width();
	const auto density = LinkPill::DensityFor(width);
	return LinkPill(
		link,
		density,
		tdesktop_editor_pill_max_width(width, density, false));
}

int ItemLink::type() const {
	return Type;
}

const LinkPreview &ItemLink::link() const {
	return _link;
}

void ItemLink::setLink(LinkPreview link) {
	_link = std::move(link);
	const auto style = _pill.style();
	const auto scale = size() / _pill.size().width();
	_pill = MakePill(_link, _imageSize);
	_pill.setStyle(style);
	const auto dimensions = tdesktop_editor_pill_scaled_size(
		_pill.size().width(),
		_pill.size().height(),
		scale);
	applyStretch(dimensions.width, dimensions.height, false);
	update();
}

LinkStyle ItemLink::style() const {
	return _pill.style();
}

void ItemLink::setStyle(LinkStyle style) {
	_pill.setStyle(style);
	update();
}

void ItemLink::nextStyle() {
	setStyle(CycleStyle(_pill.style(), false));
}

void ItemLink::setEditCallback(EditCallback callback) {
	_edit = std::move(callback);
}

QRectF ItemLink::visibleRect() const {
	return fittedRect(_pill.size());
}

bool ItemLink::flippable() const {
	return false;
}

void ItemLink::paint(
		QPainter *p,
		const QStyleOptionGraphicsItem *option,
		QWidget *w) {
	const auto rect = visibleRect();
	_pill.paint(*p, rect.topLeft(), rect.width() / _pill.size().width());
	ItemBase::paint(p, option, w);
}

void ItemLink::mousePressEvent(QGraphicsSceneMouseEvent *event) {
	_wasSelected = isSelected() && (event->button() == Qt::LeftButton);
	_styleCycled = false;
	ItemBase::mousePressEvent(event);
}

void ItemLink::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
	const auto clicked = tdesktop_editor_pill_can_cycle(
		_wasSelected,
		event->button() == Qt::LeftButton,
		isHandling()) && !dragThresholdPassed(event);
	ItemBase::mouseReleaseEvent(event);
	if (clicked) {
		_styleCycled = true;
		nextStyle();
	}
}

void ItemLink::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) {
	if (base::take(_styleCycled)) {
		setStyle(CycleStyle(_pill.style(), true));
	}
	_wasSelected = false;
	if (_edit) {
		_edit(this);
	} else {
		ItemBase::mouseDoubleClickEvent(event);
	}
}

void ItemLink::fillContextMenu(not_null<Ui::PopupMenu*> menu) {
	const auto current = _pill.style();
	const auto addStyle = [&](
			const QString &text,
			LinkStyle style,
			const style::icon *icon) {
		const auto checked = (current == style);
		menu->addAction(
			text,
			[=] { setStyle(style); },
			checked ? &st::mediaPlayerMenuCheck : icon);
	};
	addStyle(
		tr::lng_photo_editor_text_style_framed(tr::now),
		LinkStyle::Framed,
		&st::mediaMenuIconTextStyleFramed);
	addStyle(
		tr::lng_photo_editor_text_style_semi_transparent(tr::now),
		LinkStyle::SemiTransparent,
		&st::mediaMenuIconTextStyleSemiTransparent);
	addStyle(
		tr::lng_photo_editor_text_style_opaque(tr::now),
		LinkStyle::Opaque,
		&st::mediaMenuIconTextStyleOpaque);
	if (_edit) {
		menu->addAction(
			tr::lng_menu_formatting_link_edit(tr::now),
			[=] { _edit(this); },
			&st::mediaMenuIconEdit);
	}
}

std::shared_ptr<ItemBase> ItemLink::duplicate(ItemBase::Data data) const {
	auto result = std::make_shared<ItemLink>(_link, std::move(data));
	result->_pill.setStyle(_pill.style());
	result->_edit = _edit;
	return result;
}

} // namespace Editor
