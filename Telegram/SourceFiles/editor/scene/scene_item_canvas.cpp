/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/scene/scene_item_canvas.h"

#include "styles/style_editor.h"

#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QtWidgets/QApplication>
#include <QtMath>

namespace Editor {
namespace {

constexpr auto kSegmentOverlap = 3;
constexpr auto kOriginStartJumpRatio = 0.25;

[[nodiscard]] float64 PointDistance(const QPointF &a, const QPointF &b) {
	const auto dx = a.x() - b.x();
	const auto dy = a.y() - b.y();
	return std::sqrt(dx * dx + dy * dy);
}

[[nodiscard]] bool IsValidPoint(const QPointF &point) {
	return std::isfinite(point.x()) && std::isfinite(point.y());
}

[[nodiscard]] QPointF ToPoint(const Strokes::Point &point) {
	return QPointF(point.x, point.y);
}

} // namespace

ItemCanvas::ItemCanvas() {
	setAcceptedMouseButtons({});
}

void ItemCanvas::setCanvasRect(const QRectF &rect) {
	prepareGeometryChange();
	_canvasRect = rect;
	releasePixmap();
	update();
}

QRectF ItemCanvas::canvasRect() const {
	return _canvasRect.isNull() ? scene()->sceneRect() : _canvasRect;
}

QRectF ItemCanvas::drawableRect() const {
	return (_brushData.tool == Brush::Tool::Blur)
		? scene()->sceneRect()
		: canvasRect();
}

void ItemCanvas::releasePixmap() {
	_hq = nullptr;
	_p = nullptr;
	_pixmap = QPixmap();
}

void ItemCanvas::preparePixmap() {
	releasePixmap();

	const auto canvas = canvasRect();
	_pixmap = QPixmap(
		(canvas.size() * style::DevicePixelRatio()).toSize());
	_pixmap.setDevicePixelRatio(style::DevicePixelRatio());
	_pixmap.fill(Qt::transparent);

	_p = std::make_unique<Painter>(&_pixmap);
	_hq = std::make_unique<PainterHighQualityEnabler>(*_p);
	_p->translate(-canvas.topLeft());
	_p->setClipRect(drawableRect());
	_p->setPen(Qt::NoPen);
	_p->setBrush(_brushData.color);
}

void ItemCanvas::applyBrush(const QColor &color, float size, Brush::Tool tool) {
	_brushData.color = color;
	_brushData.size = size;
	_brushData.tool = tool;
	const auto width = strokeWidth(1.0);
	const auto extra = (tool == Brush::Tool::Arrow)
		? arrowHeadLength()
		: 0.;
	const auto margin = width + extra;
	_brushMargins = QMarginsF(margin, margin, margin, margin);
}

QRectF ItemCanvas::boundingRect() const {
	return canvasRect();
}

void ItemCanvas::computeContentRect(const QPointF &p) {
	if (!scene() || !IsValidPoint(p)) {
		return;
	}
	const auto canvas = drawableRect();
	auto result = Strokes::Bounds();
	Strokes::tg_editor_stroke_expand_bounds(
		{ canvas.left(), canvas.top(), canvas.right(), canvas.bottom() },
		{ _contentRect.x(), _contentRect.y(),
			_contentRect.width(), _contentRect.height() },
		{ _brushMargins.left(), _brushMargins.top(),
			_brushMargins.right(), _brushMargins.bottom() },
		{ p.x(), p.y() },
		&result);
	_contentRect = QRectF(
		QPointF(result.left, result.top),
		QPointF(result.right, result.bottom));
}

float64 ItemCanvas::strokeWidth(float64 pressure) const {
	auto width = _brushData.size * pressure;
	if (_brushData.tool == Brush::Tool::Marker) {
		width *= st::photoEditorMarkerSizeMultiplier;
	} else if (_brushData.tool == Brush::Tool::Blur) {
		width *= st::photoEditorBlurSizeMultiplier;
	}
	return width;
}

QColor ItemCanvas::strokeColor() const {
	if (_brushData.tool == Brush::Tool::Eraser
		|| _brushData.tool == Brush::Tool::Blur) {
		return QColor(0, 0, 0, 255);
	}
	auto color = _brushData.color;
	if (_brushData.tool == Brush::Tool::Marker) {
		color.setAlphaF(color.alphaF() * st::photoEditorMarkerOpacity);
	}
	return color;
}

float64 ItemCanvas::arrowHeadLength() const {
	return _brushData.size * st::photoEditorArrowHeadLengthFactor;
}

void ItemCanvas::renderSegment(
		const std::vector<Strokes::Sample> &points,
		int startIdx,
		float64 avgPressure) {
	if (points.size() < 2 || startIdx >= int(points.size()) - 1) {
		return;
	}
	if (!IsValidPoint(ToPoint(points.back().position))) {
		return;
	}
	auto path = QPainterPath();
	const auto effectiveStart = std::max(0, startIdx);
	if (!IsValidPoint(ToPoint(points[effectiveStart].position))) {
		return;
	}
	path.moveTo(ToPoint(points[effectiveStart].position));
	for (auto i = effectiveStart; i < int(points.size()) - 1; ++i) {
		const auto p0 = ToPoint(points[i].position);
		const auto p1 = ToPoint(points[i + 1].position);
		if (!IsValidPoint(p0) || !IsValidPoint(p1)) {
			return;
		}
		const auto ctrl = (p0 + p1) / 2.0;
		if (!IsValidPoint(ctrl)) {
			return;
		}
		if (i == effectiveStart) {
			path.lineTo(ctrl);
		} else {
			path.quadTo(p0, ctrl);
		}
	}
	path.lineTo(ToPoint(points.back().position));
	const auto width = strokeWidth(avgPressure);
	auto stroker = QPainterPathStroker();
	stroker.setWidth(width);
	stroker.setCapStyle(Qt::RoundCap);
	stroker.setJoinStyle(Qt::RoundJoin);
	const auto outline = stroker.createStroke(path);
	const auto color = strokeColor();
	if (_brushData.tool == Brush::Tool::Marker) {
		_p->save();
		_p->setCompositionMode(QPainter::CompositionMode_Source);
		_p->fillPath(outline, color);
		_p->restore();
	} else {
		_p->fillPath(outline, color);
	}
	_rectToUpdate |= outline.boundingRect() + _brushMargins;
}

void ItemCanvas::drawIncrementalStroke() {
	if (_currentStroke.size() < 2) {
		return;
	}
	const auto startIdx = std::max(
		0,
		_lastRenderedIndex - kSegmentOverlap);
	auto segment = std::vector<Strokes::Sample>(
		_currentStroke.begin() + startIdx,
		_currentStroke.end());
	if (segment.size() < 2) {
		return;
	}
	const auto renderStart = std::min(
		kSegmentOverlap,
		int(segment.size()) - 1);
	const auto avgPressure = Strokes::tg_editor_stroke_smooth(
		segment.data(),
		segment.size(),
		renderStart);
	renderSegment(segment, renderStart, avgPressure);
	_lastRenderedIndex = std::max(
		0,
		int(_currentStroke.size()) - kSegmentOverlap);
}

void ItemCanvas::drawArrowHead() {
	if (_brushData.tool != Brush::Tool::Arrow) {
		return;
	}
	if (_currentStroke.size() < 2) {
		return;
	}
	const auto tip = ToPoint(_currentStroke.back().position);
	const auto minDistance = _brushData.size
		* st::photoEditorArrowHeadMinDistanceFactor;
	auto base = ToPoint(_currentStroke.front().position);
	for (auto i = int(_currentStroke.size()) - 2; i >= 0; --i) {
		const auto p = ToPoint(_currentStroke[i].position);
		if (PointDistance(tip, p) >= minDistance) {
			base = p;
			break;
		}
	}
	auto direction = tip - base;
	const auto length = std::sqrt(
		direction.x() * direction.x()
			+ direction.y() * direction.y());
	if (length <= 0.) {
		return;
	}
	direction /= length;
	const auto angle = qDegreesToRadians(
		float64(st::photoEditorArrowHeadAngleDegrees));
	const auto sinA = std::sin(angle);
	const auto cosA = std::cos(angle);
	const auto rotate = [&](const QPointF &v, float64 s, float64 c) {
		return QPointF(v.x() * c - v.y() * s, v.x() * s + v.y() * c);
	};
	const auto headLength = arrowHeadLength();
	const auto left = tip - rotate(direction, sinA, cosA) * headLength;
	const auto right = tip - rotate(direction, -sinA, cosA) * headLength;

	auto arrow = QPainterPath();
	arrow.moveTo(tip);
	arrow.lineTo(left);
	arrow.moveTo(tip);
	arrow.lineTo(right);
	auto stroker = QPainterPathStroker();
	stroker.setWidth(strokeWidth(_currentStroke.back().pressure));
	stroker.setCapStyle(Qt::RoundCap);
	stroker.setJoinStyle(Qt::RoundJoin);
	const auto outline = stroker.createStroke(arrow);
	_p->fillPath(outline, strokeColor());
	_rectToUpdate |= outline.boundingRect() + _brushMargins;
	computeContentRect(left);
	computeContentRect(right);
}

void ItemCanvas::addStrokePoint(const QPointF &point, int64 time) {
	if (!IsValidPoint(point)) {
		return;
	}
	const auto sample = Strokes::Sample{
		.position = { point.x(), point.y() },
		.pressure = 1.0,
		.time = time,
	};
	if ((_currentStroke.size() == 1)
		&& (ToPoint(_currentStroke.front().position) == QPointF())
		&& (point != QPointF())) {
		if (const auto currentScene = scene()) {
			const auto size = currentScene->sceneRect().size();
			const auto maxStartJump = std::max(size.width(), size.height())
				* kOriginStartJumpRatio;
			if (PointDistance(ToPoint(_currentStroke.front().position), point)
				> maxStartJump) {
				_currentStroke.front() = sample;
				_contentRect = QRectF(point, point) + _brushMargins;
				return;
			}
		}
	}
	if (!_currentStroke.empty()) {
		const auto last = _currentStroke.back();
		const auto steps = Strokes::tg_editor_stroke_steps(
			last.position,
			sample.position,
			_zoom);
		if (!steps) {
			return;
		}
		if (steps > 1) {
			const auto offset = _currentStroke.size();
			_currentStroke.resize(offset + steps);
			Strokes::tg_editor_stroke_resample(
				last,
				sample,
				_currentStroke.data() + offset,
				steps);
			computeContentRect(point);
			return;
		}
	}
	_currentStroke.push_back(sample);
	computeContentRect(point);
}

void ItemCanvas::handleMousePressEvent(
		not_null<QGraphicsSceneMouseEvent*> e) {
	_lastPoint = e->scenePos();
	if (!IsValidPoint(_lastPoint)) {
		_drawing = false;
		return;
	}
	preparePixmap();
	_rectToUpdate = QRectF();
	_contentRect = QRectF();
	_currentStroke.clear();
	_lastRenderedIndex = 0;
	const auto now = crl::now();
	addStrokePoint(_lastPoint, now);
	_contentRect = QRectF(_lastPoint, _lastPoint) + _brushMargins;
	_drawing = true;
	_dragging = false;
}

void ItemCanvas::handleMouseMoveEvent(
		not_null<QGraphicsSceneMouseEvent*> e) {
	if (!_drawing) {
		return;
	}
	if (!_dragging) {
		const auto delta = e->screenPos()
			- e->buttonDownScreenPos(Qt::LeftButton);
		if (delta.manhattanLength() < QApplication::startDragDistance()) {
			return;
		}
		_dragging = true;
	}
	const auto scenePos = e->scenePos();
	if (!IsValidPoint(scenePos)) {
		return;
	}
	const auto now = crl::now();
	addStrokePoint(scenePos, now);
	_lastPoint = scenePos;
	if (_currentStroke.size() - _lastRenderedIndex >= 3) {
		drawIncrementalStroke();
		update(_rectToUpdate);
	}
}

void ItemCanvas::handleMouseReleaseEvent(
		not_null<QGraphicsSceneMouseEvent*> e) {
	if (!_drawing) {
		return;
	}
	_drawing = false;
	drawIncrementalStroke();
	drawArrowHead();
	update(_rectToUpdate);
	if ((_currentStroke.size() >= 2) && _contentRect.isValid()) {
		const auto local = _contentRect.translated(-canvasRect().topLeft());
		const auto scaledContentRect = QRectF(
			local.x() * style::DevicePixelRatio(),
			local.y() * style::DevicePixelRatio(),
			local.width() * style::DevicePixelRatio(),
			local.height() * style::DevicePixelRatio());
		_grabContentRequests.fire({
			.pixmap = _pixmap.copy(scaledContentRect.toRect()),
			.position = _contentRect.topLeft(),
			.clear = (_brushData.tool == Brush::Tool::Eraser),
			.blur = (_brushData.tool == Brush::Tool::Blur),
		});
	}
	_currentStroke.clear();
	_lastRenderedIndex = 0;
	_currentPath = QPainterPath();
	releasePixmap();
	update();
}

void ItemCanvas::paint(
		QPainter *p,
		const QStyleOptionGraphicsItem *,
		QWidget *) {
	p->fillRect(_rectToUpdate, Qt::transparent);
	const auto origin = canvasRect().topLeft();
	if (_brushData.tool == Brush::Tool::Eraser) {
		p->save();
		p->setOpacity(st::photoEditorEraserPreviewOpacity);
		p->drawPixmap(origin, _pixmap);
		p->restore();
	} else if (_brushData.tool == Brush::Tool::Blur) {
		p->save();
		p->setOpacity(st::photoEditorBlurPreviewOpacity);
		p->drawPixmap(origin, _pixmap);
		p->restore();
	} else {
		p->drawPixmap(origin, _pixmap);
	}
	_rectToUpdate = QRectF();
}

rpl::producer<ItemCanvas::Content> ItemCanvas::grabContentRequests() const {
	return _grabContentRequests.events();
}

bool ItemCanvas::collidesWithItem(
		const QGraphicsItem *,
		Qt::ItemSelectionMode) const {
	return false;
}

bool ItemCanvas::collidesWithPath(
		const QPainterPath &,
		Qt::ItemSelectionMode) const {
	return false;
}

void ItemCanvas::cancelDrawing() {
	_drawing = false;
	_dragging = false;
	_currentStroke.clear();
	_lastRenderedIndex = 0;
	_currentPath = QPainterPath();
	_contentRect = QRectF();
	releasePixmap();
	update();
}

void ItemCanvas::updateZoom(float64 zoom) {
	_zoom = zoom;
}

ItemCanvas::~ItemCanvas() {
	_hq = nullptr;
	_p = nullptr;
}

} // namespace Editor
