/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/attach/attach_abstract_single_file_preview.h"

#include "ui/image/image_prepare.h"
#include "ui/text/text_options.h"
#include "ui/widgets/buttons.h"
#include "ui/painter.h"
#include "ui/ui_utility.h"

#include "styles/style_boxes.h"
#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_chat_style.h"

namespace Ui {

using namespace SingleFilePreviewRust;

namespace {

Controls FileControls(AttachControls::Type type) {
	return tdesktop_attach_single_file_controls(
		type == AttachControls::Type::Full,
		type == AttachControls::Type::EditOnly);
}

template <typename Layout>
Geometry FileGeometry(int width, const Layout &layout, int checkSize = 0) {
	return tdesktop_attach_single_file_geometry(
		width,
		st::boxPhotoPadding.left(),
		st::boxPhotoPadding.right(),
		layout.thumbSize,
		layout.thumbSkip,
		checkSize,
		st::attachPreviewCaptionTopOffset);
}

} // namespace

AbstractSingleFilePreview::AbstractSingleFilePreview(
	QWidget *parent,
	const style::ComposeControls &st,
	AttachControls::Type type,
	const Text::MarkedContext &captionContext)
: AbstractSinglePreview(parent)
, _st(st)
, _type(type)
, _captionContext(captionContext)
, _editMedia(this, _st.files.buttonFile)
, _deleteMedia(this, _st.files.buttonFile)
, _selectCheck(_st.files.selectCheck, [=] { update(); }) {
	const auto repaint = _captionContext.repaint;
	_captionContext.repaint = [=] {
		if (repaint) {
			repaint();
		}
		const auto rect = captionRect();
		if (rect.isEmpty()) {
			update();
		} else {
			update(rect);
		}
	};

	_editMedia->setIconOverride(&_st.files.buttonFileEdit);
	_deleteMedia->setIconOverride(&_st.files.buttonFileDelete);

	const auto controls = FileControls(type);
	_deleteMedia->setVisible(controls.showDelete);
	_editMedia->setVisible(controls.showEdit);
	setMouseTracking(true);
}

AbstractSingleFilePreview::~AbstractSingleFilePreview() = default;

rpl::producer<> AbstractSingleFilePreview::editRequests() const {
	return _editMedia->clicks() | rpl::to_empty;
}

rpl::producer<> AbstractSingleFilePreview::renameRequests() const {
	return _renameRequests.events();
}

rpl::producer<> AbstractSingleFilePreview::selectRequests() const {
	return _selectRequests.events();
}

rpl::producer<> AbstractSingleFilePreview::deleteRequests() const {
	return _deleteMedia->clicks() | rpl::to_empty;
}

rpl::producer<> AbstractSingleFilePreview::modifyRequests() const {
	return rpl::never<>();
}

void AbstractSingleFilePreview::setRenameEnabled(bool enabled) {
	if (tdesktop_attach_single_file_set_rename(&_interaction, enabled)) {
		applyCursor(style::cur_default);
	}
}

void AbstractSingleFilePreview::setSelectable(bool selectable) {
	tdesktop_attach_single_file_set_selectable(
		&_interaction,
		selectable,
		_type == AttachControls::Type::Full);
}

void AbstractSingleFilePreview::setSelectionMode(bool enabled) {
	_interaction.selectionMode = enabled;
}

void AbstractSingleFilePreview::setSelected(
		bool selected,
		anim::type animated) {
	_selectCheck.setChecked(selected, animated);
}

bool AbstractSingleFilePreview::selected() const {
	return _selectCheck.checked();
}

void AbstractSingleFilePreview::setDisplayName(const QString &displayName) {
	_data.name = displayName;
	updateTextWidthFor(_data);
	updateDataGeometry();
	update();
}

void AbstractSingleFilePreview::setCaption(const TextWithTags &caption) {
	auto marked = TextWithEntities{
		caption.text,
		TextUtilities::ConvertTextTagsToEntities(caption.tags),
	};
	marked = TextUtilities::SingleLine(marked);
	_data.caption.setMarkedText(
		st::defaultTextStyle,
		marked,
		kMarkupTextOptions,
		_captionContext);
	updateTextWidthFor(_data);
	updateDataGeometry();
	update();
}

void AbstractSingleFilePreview::prepareThumbFor(
		Data &data,
		const QImage &preview) {
	if (preview.isNull()) {
		return;
	}

	const auto &st = st::attachPreviewThumbLayout;
	const auto thumbWidth = tdesktop_attach_single_file_thumb_width(
		preview.width(),
		preview.height(),
		st.thumbSize);
	const auto options = Images::Option::RoundSmall;
	data.fileThumb = PixmapFromImage(Images::Prepare(
		preview,
		thumbWidth * style::DevicePixelRatio(),
		{ .options = options, .outer = { st.thumbSize, st.thumbSize } }));
}

void AbstractSingleFilePreview::paintEvent(QPaintEvent *e) {
	Painter p(this);

	const auto thumbed = isThumbedLayout(_data);
	const auto &st = thumbed
		? st::attachPreviewThumbLayout
		: st::attachPreviewLayout;
	const auto checkSize = _st.files.selectCheck.size;
	const auto geometry = FileGeometry(width(), st, checkSize);
	const auto x = geometry.left;

	if (!thumbed) {
		QRect inner(
			style::rtlrect(x, 0, st.thumbSize, st.thumbSize, width()));
		p.setPen(Qt::NoPen);

		if (_data.fileIsAudio && !_data.fileThumb.isNull()) {
			p.drawPixmap(inner.topLeft(), _data.fileThumb);
		} else {
			p.setBrush(_st.files.iconBg);
			PainterHighQualityEnabler hq(p);
			p.drawEllipse(inner);
		}
		const auto &icon = _data.fileIsAudio
			? (_data.fileThumb.isNull()
				? _st.files.iconPlay
				: st::historyFileThumbPlay)
			: _data.fileIsImage
			? _st.files.iconImage
			: _st.files.iconDocument;
		icon.paintInCenter(p, inner);
	} else {
		QRect rthumb(
			style::rtlrect(x, 0, st.thumbSize, st.thumbSize, width()));
		p.drawPixmap(rthumb.topLeft(), _data.fileThumb);
	}
	const auto check = style::rtlrect(
		x + geometry.checkOffset,
		geometry.checkOffset,
		checkSize,
		checkSize,
		width());
	_selectCheck.paint(p, check.x(), check.y(), width());
	p.setFont(st::semiboldFont);
	p.setPen(_st.files.nameFg);
	p.drawTextLeft(
		geometry.nameLeft,
		st.nameTop,
		width(),
		_data.name,
		_data.nameWidth);

	p.setFont(st::normalFont);
	p.setPen(_st.files.statusFg);
	p.drawTextLeft(
		geometry.nameLeft,
		st.statusTop,
		width(),
		_data.statusText,
		_data.statusWidth);
	if (!_data.caption.isEmpty()) {
		p.setPen(_st.files.nameFg);
		_data.caption.draw(p, {
			.position = {
				x,
				geometry.captionTop,
			},
			.outerWidth = width(),
			.availableWidth = _data.captionAvailableWidth,
			.align = style::al_left,
			.elisionLines = 1,
			.elisionBreakEverywhere = true,
		});
	}
}

void AbstractSingleFilePreview::resizeEvent(QResizeEvent *e) {
	const auto controls = FileControls(_type);
	const auto top = st::sendBoxFileGroupSkipTop;
	const auto buttons = tdesktop_attach_single_file_buttons(
		width(),
		st::boxPhotoPadding.left(),
		st::boxPhotoPadding.right(),
		st::sendBoxFileGroupSkipRight,
		st::sendBoxFileGroupEditInternalSkip,
		_deleteMedia->width(),
		controls.moveDelete);
	if (controls.moveDelete) {
		_deleteMedia->moveToRight(buttons.deleteRight, top);
	}
	_editMedia->moveToRight(buttons.editRight, top);
}

bool AbstractSingleFilePreview::isThumbedLayout(const Data &data) const {
	return tdesktop_attach_single_file_thumbed(
		!data.fileThumb.isNull(),
		data.fileIsAudio);
}

void AbstractSingleFilePreview::updateTextWidthFor(Data &data) {
	const auto &st = !isThumbedLayout(data)
		? st::attachPreviewLayout
		: st::attachPreviewThumbLayout;
	const auto available = tdesktop_attach_single_file_widths(
		st::sendMediaPreviewSize,
		st.thumbSize,
		st.thumbSkip,
		_st.files.buttonFile.width,
		st::sendBoxAlbumGroupEditInternalSkip,
		st::sendBoxAlbumGroupSkipRight,
		FileControls(_type).count);
	data.nameWidth = st::semiboldFont->width(data.name);
	if (data.nameWidth > available.name) {
		data.name = st::semiboldFont->elided(
			data.name,
			available.name,
			Qt::ElideMiddle);
		data.nameWidth = st::semiboldFont->width(data.name);
	}
	data.statusWidth = st::normalFont->width(data.statusText);
	data.captionAvailableWidth = available.caption;
}

void AbstractSingleFilePreview::updateDataGeometry() {
	const auto &st = !isThumbedLayout(_data)
		? st::attachPreviewLayout
		: st::attachPreviewThumbLayout;
	const auto hasCaption = !_data.caption.isEmpty();
	const auto height = tdesktop_attach_single_file_height(
		st.thumbSize,
		FileGeometry(width(), st).captionTop,
		hasCaption ? _data.caption.lineHeight() : 0,
		hasCaption);
	resize(width(), height);
}

QRect AbstractSingleFilePreview::captionRect() const {
	if (_data.caption.isEmpty()) {
		return {};
	}
	const auto &st = !isThumbedLayout(_data)
		? st::attachPreviewLayout
		: st::attachPreviewThumbLayout;
	const auto geometry = FileGeometry(width(), st);
	return QRect(
		geometry.left,
		geometry.captionTop,
		_data.captionAvailableWidth,
		_data.caption.lineHeight()) + st::attachPreviewCaptionRepaintMargin;
}

void AbstractSingleFilePreview::setData(Data data) {
	_data = std::move(data);
	updateTextWidthFor(_data);
	updateDataGeometry();
}

void AbstractSingleFilePreview::mousePressEvent(QMouseEvent *e) {
	tdesktop_attach_single_file_press(
		&_interaction,
		e->button() == Qt::LeftButton,
		e->modifiers().testFlag(Qt::ControlModifier),
		isOverName(e->pos()));
}

void AbstractSingleFilePreview::mouseMoveEvent(QMouseEvent *e) {
	applyCursor(isOverName(e->pos())
		? style::cur_pointer
		: style::cur_default);
}

void AbstractSingleFilePreview::mouseReleaseEvent(QMouseEvent *e) {
	const auto action = tdesktop_attach_single_file_release(
		&_interaction,
		e->button() == Qt::LeftButton,
		rect().contains(e->pos()),
		isOverName(e->pos()));
	switch (action) {
	case Release::Select: _selectRequests.fire({}); break;
	case Release::Rename: _renameRequests.fire({}); break;
	case Release::None: break;
	}
}

QRect AbstractSingleFilePreview::nameRect() const {
	const auto &st = !isThumbedLayout(_data)
		? st::attachPreviewLayout
		: st::attachPreviewThumbLayout;
	return style::rtlrect(
		FileGeometry(width(), st).nameLeft,
		st.nameTop,
		_data.nameWidth,
		st::semiboldFont->height,
		width());
}

bool AbstractSingleFilePreview::isOverName(QPoint point) const {
	return tdesktop_attach_single_file_over_name(
		&_interaction,
		nameRect().contains(point));
}

void AbstractSingleFilePreview::applyCursor(style::cursor cursor) {
	if (_cursor != cursor) {
		_cursor = cursor;
		setCursor(_cursor);
	}
}

} // namespace Ui
