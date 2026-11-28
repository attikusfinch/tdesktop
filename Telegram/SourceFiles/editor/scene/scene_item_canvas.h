/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "editor/editor_strokes_rust.h"
#include "editor/photo_editor_inner_common.h"
#include "ui/painter.h"

#include <QGraphicsItem>

class QGraphicsSceneMouseEvent;

namespace Editor {

class ItemCanvas : public QGraphicsItem {
public:
	struct Content {
		QPixmap pixmap;
		QPointF position;
		bool clear = false;
		bool blur = false;
	};

	ItemCanvas();
	~ItemCanvas();

	void applyBrush(const QColor &color, float size, Brush::Tool tool);
	void setCanvasRect(const QRectF &rect);
	[[nodiscard]] QRectF canvasRect() const;
	[[nodiscard]] QRectF drawableRect() const;
	void cancelDrawing();
	void updateZoom(float64 zoom);

	QRectF boundingRect() const override;
	void paint(
		QPainter *p,
		const QStyleOptionGraphicsItem *option,
		QWidget *widget) override;

	void handleMousePressEvent(not_null<QGraphicsSceneMouseEvent*> event);
	void handleMouseReleaseEvent(not_null<QGraphicsSceneMouseEvent*> event);
	void handleMouseMoveEvent(not_null<QGraphicsSceneMouseEvent*> event);

	[[nodiscard]] rpl::producer<Content> grabContentRequests() const;

protected:
	bool collidesWithItem(
		const QGraphicsItem *,
		Qt::ItemSelectionMode) const override;

	bool collidesWithPath(
		const QPainterPath &,
		Qt::ItemSelectionMode) const override;
private:
	void preparePixmap();
	void releasePixmap();
	void computeContentRect(const QPointF &p);
	void addStrokePoint(const QPointF &point, int64 time);
	void drawIncrementalStroke();
	void drawArrowHead();
	void renderSegment(
		const std::vector<Strokes::Sample> &points,
		int startIdx,
		float64 avgPressure);
	[[nodiscard]] float64 strokeWidth(float64 pressure) const;
	[[nodiscard]] QColor strokeColor() const;
	[[nodiscard]] float64 arrowHeadLength() const;

	bool _drawing = false;
	bool _dragging = false;
	std::vector<Strokes::Sample> _currentStroke;
	int _lastRenderedIndex = 0;
	float64 _zoom = 1.0;

	std::unique_ptr<PainterHighQualityEnabler> _hq;
	std::unique_ptr<Painter> _p;

	QRectF _rectToUpdate;
	QRectF _contentRect;
	QRectF _canvasRect;
	QMarginsF _brushMargins;

	QPointF _lastPoint;

	QPixmap _pixmap;
	QPainterPath _currentPath;

	struct {
		float size = 1.;
		QColor color;
		Brush::Tool tool = Brush::Tool::Pen;
	} _brushData;

	rpl::event_stream<Content> _grabContentRequests;

};

} // namespace Editor
