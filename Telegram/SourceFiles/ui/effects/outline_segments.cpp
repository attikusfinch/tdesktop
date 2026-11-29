/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/effects/outline_segments.h"

#include "ui/effects/outline_segments_rust.h"

#include <array>
#include <optional>

namespace Ui {
namespace {

void PaintOutline(
		QPainter &p,
		QRectF rect,
		const std::vector<OutlineSegment> &segments,
		std::optional<float64> radius,
		float64 fromFullProgress) {
	Expects(!segments.empty());

	p.setBrush(Qt::NoBrush);
	const auto count = std::min(
		segments.size(),
		std::size_t(kOutlineSegmentsMax));
	std::array<std::uint8_t, kOutlineSegmentsMax> visible;
	if (!radius && count > 1) {
		for (auto i = count; i != 0;) {
			--i;
			visible[i] = (segments[i].width != 0.);
		}
	}
	std::array<OutlineSegmentsRust::Arc, kOutlineSegmentsMax> arcs;
	const auto plan = OutlineSegmentsRust::tdesktop_outline_segments_plan(
		count,
		radius.has_value(),
		fromFullProgress,
		arc::kFullLength,
		arc::kQuarterLength,
		visible.data(),
		arcs.data());

	const auto &last = segments.back();
	using Kind = OutlineSegmentsRust::Kind;
	switch (plan.kind) {
	case Kind::Ellipse:
		p.setPen(QPen(segments.front().brush, segments.front().width));
		p.drawEllipse(rect);
		return;
	case Kind::RoundedRect:
		p.setPen(QPen(last.brush, last.width));
		p.drawRoundedRect(rect, *radius, *radius);
		return;
	case Kind::Arcs:
		break;
	}

	auto pen = QPen(last.brush, last.width, Qt::SolidLine, Qt::RoundCap);
	p.setPen(pen);
	for (auto i = std::size_t(0); i != plan.arcCount; ++i) {
		const auto &arc = arcs[i];
		const auto &segment = segments[arc.segment];
		if (pen.brush() != segment.brush || pen.widthF() != segment.width) {
			pen = QPen(
				segment.brush,
				segment.width,
				Qt::SolidLine,
				Qt::RoundCap);
			p.setPen(pen);
		}
		const auto from = int(base::SafeRound(arc.from));
		p.drawArc(rect, from, int(base::SafeRound(arc.till)) - from);
	}
}

} // namespace

void PaintOutlineSegments(
		QPainter &p,
		QRectF ellipse,
		const std::vector<OutlineSegment> &segments,
		float64 fromFullProgress) {
	PaintOutline(p, ellipse, segments, std::nullopt, fromFullProgress);
}

void PaintOutlineSegments(
		QPainter &p,
		QRectF rect,
		float64 radius,
		const std::vector<OutlineSegment> &segments) {
	PaintOutline(p, rect, segments, radius, 1.);
}

QLinearGradient UnreadStoryOutlineGradient(
		QRectF rect,
		const QColor &c1,
		const QColor &c2) {
	auto result = QLinearGradient(rect.topRight(), rect.bottomLeft());
	result.setStops({ { 0., c1 }, { 1., c2 } });
	return result;
}

QLinearGradient UnreadStoryOutlineGradient(QRectF rect) {
	return UnreadStoryOutlineGradient(
		std::move(rect),
		st::groupCallLive1->c,
		st::groupCallMuted1->c);
}

} // namespace Ui
