/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/scene/scene_item_shape.h"

#include "editor/editor_shape_rust.h"
#include "ui/painter.h"
#include "ui/rect.h"

#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QStyleOptionGraphicsItem>

namespace Editor {
namespace {

QPointF ToPoint(ShapeGeometry::Point point) {
	return { point.x, point.y };
}

QPainterPath TrianglePath(const ShapeGeometry::Triangle &triangle) {
	auto path = QPainterPath();
	if (triangle.valid) {
		path.moveTo(ToPoint(triangle.points[0]));
		path.lineTo(ToPoint(triangle.points[1]));
		path.lineTo(ToPoint(triangle.points[2]));
		path.closeSubpath();
	}
	return path;
}

} // namespace

ItemShape::ItemShape(
	ShapeType shape,
	const QColor &color,
	float64 strokeWidth,
	bool fill,
	Data data)
: ItemBase(std::move(data))
, _shape(shape)
, _color(color)
, _strokeWidth(strokeWidth)
, _fill(fill) {
	if (_shape == ShapeType::Star) {
		setAspectRatio(defaultAspectRatio());
	} else if (_shape == ShapeType::Arrow) {
		setVerticalMinimumEnabled(false);
		updateArrowFrame();
	}
}

void ItemShape::paint(
		QPainter *p,
		const QStyleOptionGraphicsItem *option,
		QWidget *w) {
	PainterHighQualityEnabler hq(*p);
	p->save();
	p->setPen(QPen(
		_color,
		_strokeWidth,
		Qt::SolidLine,
		Qt::RoundCap,
		Qt::RoundJoin));
	if (_shape == ShapeType::Arrow) {
		p->setBrush(Qt::NoBrush);
		p->drawPath(arrowShaftPath());
		p->setBrush(_color);
		p->drawPath(arrowHeadPath());
	} else {
		p->setBrush(_fill ? QBrush(_color) : QBrush());
		p->drawPath(shapePath());
	}
	p->restore();
	ItemBase::paint(p, option, w);
	if ((_shape == ShapeType::Arrow)
		&& (option->state & QStyle::State_Selected)) {
		paintHandle(
			p,
			bendHandleRect(),
			option->state & QStyle::State_HasFocus);
	}
}

QRectF ItemShape::boundingRect() const {
	const auto result = ItemBase::boundingRect();
	if (!_belowMinimum) {
		return result;
	}
	return result + Margins(_strokeWidth / 2. + 1.);
}

int ItemShape::type() const {
	return Type;
}

QColor ItemShape::color() const {
	return _color;
}

ShapeType ItemShape::shapeType() const {
	return _shape;
}

float64 ItemShape::strokeWidth() const {
	return _strokeWidth;
}

bool ItemShape::fill() const {
	return _fill;
}

float64 ItemShape::bend() const {
	return _bend;
}

void ItemShape::setColor(const QColor &color) {
	_color = color;
	update();
}

void ItemShape::setStrokeWidth(float64 width) {
	_strokeWidth = width;
	updateArrowFrame();
	update();
}

void ItemShape::setBend(float64 bend) {
	_bend = ShapeGeometry::tdesktop_editor_shape_clamp_bend(bend);
	updateArrowFrame();
	update();
}

float64 ItemShape::defaultAspectRatio() const {
	return (_shape == ShapeType::Star)
		? ShapeGeometry::tdesktop_editor_shape_star_aspect()
		: 1.;
}

void ItemShape::applyFrame(float64 width, float64 height) {
	applyFrameSize(width, height, false);
}

bool ItemShape::applyDraftFrame(float64 width, float64 height) {
	return applyFrameSize(width, height, true);
}

bool ItemShape::applyFrameSize(float64 width, float64 height, bool draft) {
	applyStretch(width, ShapeGeometry::tdesktop_editor_shape_frame_height(
		_shape == ShapeType::Arrow,
		height,
		verticalSize()), draft);
	updateArrowFrame();
	const auto fits = fitsMinimumSize();
	const auto belowMinimum = ShapeGeometry::tdesktop_editor_shape_below_minimum(
		draft,
		fits);
	if (_belowMinimum != belowMinimum) {
		prepareGeometryChange();
		_belowMinimum = belowMinimum;
	}
	update();
	return fits;
}

QRectF ItemShape::shapeRect() const {
	const auto content = contentRect();
	const auto size = ShapeGeometry::tdesktop_editor_shape_size(
		content.width(),
		content.height(),
		_strokeWidth);
	auto result = Rect(QSizeF(size.x, size.y));
	result.moveCenter(rect::center(content));
	return result;
}

QRectF ItemShape::visibleRect() const {
	const auto bounds = (_shape == ShapeType::Arrow)
		? (arrowShaftPath().boundingRect()
			| arrowHeadPath().boundingRect())
		: shapePath().boundingRect();
	return bounds + Margins(_strokeWidth / 2.);
}

float64 ItemShape::direction() const {
	return ShapeGeometry::tdesktop_editor_shape_direction(flipped());
}

QPainterPath ItemShape::shapePath() const {
	const auto rect = shapeRect();
	auto path = QPainterPath();
	switch (_shape) {
	case ShapeType::Circle:
		path.addEllipse(rect);
		break;
	case ShapeType::Rectangle: {
		const auto rounding = ShapeGeometry::tdesktop_editor_shape_rounding(
			rect.width(),
			rect.height());
		path.addRoundedRect(rect, rounding, rounding);
		break;
	}
	case ShapeType::Star: {
		const auto center = rect::center(rect);
		const auto star = ShapeGeometry::tdesktop_editor_shape_star(
			{ center.x(), center.y() },
			rect.width(),
			rect.height());
		path.moveTo(ToPoint(star.points[0]));
		for (auto i = 1; i != 10; ++i) {
			path.lineTo(ToPoint(star.points[i]));
		}
		path.closeSubpath();
		break;
	}
	case ShapeType::Bubble: {
		const auto bubble = ShapeGeometry::tdesktop_editor_shape_bubble(
			{ rect.x(), rect.y() },
			rect.width(),
			rect.height(),
			direction());
		const auto body = QRectF(
			rect.topLeft(),
			QSizeF(rect.width(), bubble.bodyHeight));
		path.addRoundedRect(body, bubble.rounding, bubble.rounding);
		if (bubble.tail.valid) {
			path = path.united(TrianglePath(bubble.tail));
		}
		break;
	}
	case ShapeType::Arrow:
		break;
	}
	return path;
}

ShapeGeometry::Arrow ItemShape::arrowPoints() const {
	const auto rect = shapeRect();
	const auto center = rect::center(rect);
	return ShapeGeometry::tdesktop_editor_shape_arrow(
		{ center.x(), center.y() },
		rect.width(),
		_strokeWidth,
		_bend,
		direction());
}

void ItemShape::updateArrowFrame() {
	auto aspect = float64();
	if (ShapeGeometry::tdesktop_editor_shape_arrow_aspect(
			_shape == ShapeType::Arrow,
			horizontalSize(),
			_strokeWidth,
			_bend,
			&aspect)) {
		setAspectRatio(aspect);
	}
}

QPainterPath ItemShape::arrowShaftPath() const {
	const auto points = arrowPoints();
	auto path = QPainterPath();
	path.moveTo(ToPoint(points.start));
	path.quadTo(ToPoint(points.control), ToPoint(points.end));
	return path;
}

QPainterPath ItemShape::arrowHeadPath() const {
	return TrianglePath(
		ShapeGeometry::tdesktop_editor_shape_arrow_head(arrowPoints()));
}

QRectF ItemShape::bendHandleRect() const {
	const auto center = ShapeGeometry::tdesktop_editor_shape_arrow_handle(
		arrowPoints());
	auto result = Rect(Size(scaledHandleSize()));
	result.moveCenter(ToPoint(center));
	return result;
}

bool ItemShape::overBendHandle(const QPointF &pos) const {
	return ShapeGeometry::tdesktop_editor_shape_bend_handle_enabled(
		_shape == ShapeType::Arrow,
		isSelected())
		&& bendHandleRect().contains(pos);
}

void ItemShape::updateBend(const QPointF &pos) {
	const auto rect = shapeRect();
	auto bend = float64();
	if (ShapeGeometry::tdesktop_editor_shape_arrow_bend(
			rect.width(),
			rect::center(rect).y(),
			pos.y(),
			&bend)) {
		setBend(bend);
	}
}

void ItemShape::performFlip() {
	update();
}

std::shared_ptr<ItemBase> ItemShape::duplicate(Data data) const {
	auto result = std::make_shared<ItemShape>(
		_shape,
		_color,
		_strokeWidth,
		_fill,
		std::move(data));
	auto aspect = float64();
	if (ShapeGeometry::tdesktop_editor_shape_frame_aspect(
			horizontalSize(),
			verticalSize(),
			&aspect)) {
		result->setAspectRatio(aspect);
	}
	result->setBend(_bend);
	return result;
}

void ItemShape::mousePressEvent(QGraphicsSceneMouseEvent *event) {
	if ((event->button() == Qt::LeftButton)
		&& overBendHandle(event->pos())) {
		raiseToTop();
		resetDragging();
		_bendDragging = true;
		setCursor(Qt::ClosedHandCursor);
		return;
	}
	ItemBase::mousePressEvent(event);
}

void ItemShape::mouseMoveEvent(QGraphicsSceneMouseEvent *event) {
	using ShapeGeometry::DragAction;
	switch (ShapeGeometry::tdesktop_editor_shape_drag_action(
			dragThresholdPassed(event),
			_bendDragging,
			isHandling(),
			event->modifiers().testFlag(Qt::ShiftModifier),
			event->modifiers().testFlag(Qt::ControlModifier))) {
	case DragAction::Wait:
		return;
	case DragAction::Bend:
		updateBend(event->pos());
		return;
	case DragAction::Stretch: {
		const auto size = ShapeGeometry::tdesktop_editor_shape_drag_size(
			_shape == ShapeType::Arrow,
			{ event->pos().x(), event->pos().y() },
			verticalSize());
		applyStretch(size.x, size.y);
		updateArrowFrame();
		update();
		return;
	}
	case DragAction::Delegate:
		ItemBase::mouseMoveEvent(event);
		return;
	}
}

void ItemShape::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
	if (_bendDragging && (event->button() == Qt::LeftButton)) {
		_bendDragging = false;
		setCursor(Qt::OpenHandCursor);
		return;
	}
	ItemBase::mouseReleaseEvent(event);
}

void ItemShape::hoverMoveEvent(QGraphicsSceneHoverEvent *event) {
	if (overBendHandle(event->pos())) {
		setCursor(_bendDragging
			? Qt::ClosedHandCursor
			: Qt::OpenHandCursor);
		return;
	}
	ItemBase::hoverMoveEvent(event);
}

ItemBase::Placement ItemShape::placement() const {
	auto result = ItemBase::placement();
	result.bend = _bend;
	return result;
}

void ItemShape::applyPlacement(const Placement &placement) {
	_bend = placement.bend;
	ItemBase::applyPlacement(placement);
	updateArrowFrame();
	update();
}

void ItemShape::save(SaveState state) {
	ItemBase::save(state);
	auto &saved = (state == SaveState::Keep) ? _keepedShape : _savedShape;
	auto aspect = 1.;
	ShapeGeometry::tdesktop_editor_shape_frame_aspect(
		horizontalSize(),
		verticalSize(),
		&aspect);
	saved = {
		.color = _color,
		.strokeWidth = _strokeWidth,
		.bend = _bend,
		.aspectRatio = aspect,
		.fill = _fill,
	};
}

void ItemShape::restore(SaveState state) {
	if (!hasState(state)) {
		return;
	}
	const auto &saved = (state == SaveState::Keep)
		? _keepedShape
		: _savedShape;
	_color = saved.color;
	_strokeWidth = saved.strokeWidth;
	_bend = saved.bend;
	_fill = saved.fill;
	ItemBase::restore(state);
	setAspectRatio(saved.aspectRatio);
	updateArrowFrame();
	update();
}

} // namespace Editor
