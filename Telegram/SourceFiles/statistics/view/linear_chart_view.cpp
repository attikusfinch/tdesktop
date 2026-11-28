/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "statistics/view/linear_chart_view.h"

#include "data/data_statistics_chart.h"
#include "statistics/chart_lines_filter_controller.h"
#include "statistics/statistics_common.h"
#include "statistics/view/statistics_projection_rust.h"
#include "ui/painter.h"

#include "styles/style_basic.h"
#include "styles/style_statistics.h"

#include <array>

namespace Statistic {
namespace {

ProjectionGeometry MakeProjectionGeometry(const PaintContext &c) {
	return {
		c.xPercentageLimits.min,
		c.xPercentageLimits.max,
		c.heightLimits.min,
		c.heightLimits.max,
		float64(c.rect.width()),
		float64(c.rect.height()),
	};
}

void PaintChartLine(
		QPainter &p,
		int lineIndex,
		const PaintContext &c,
		const DoubleLineRatios &ratios) {
	const auto &line = c.chartData.lines[lineIndex];

	auto chartPoints = QPolygonF();

	const auto &percentages = c.chartData.xPercentage;
	const auto [start, end] = tdesktop_statistics_projection_range(
		std::min(percentages.size(), line.y.size()),
		c.xIndices.min,
		c.xIndices.max);
	const auto geometry = MakeProjectionGeometry(c);
	const auto ratio = ratios.ratio(line.id);
	auto points = std::array<ProjectedPoint, 256>();
	for (auto offset = start; offset < end;) {
		const auto count = std::min(end - offset, points.size());
		const auto written = tdesktop_statistics_project_polyline(
			percentages.data() + offset,
			line.y.data() + offset,
			count,
			geometry,
			ratio,
			points.data());
		for (auto i = std::size_t(0); i < written; ++i) {
			chartPoints << QPointF(points[i].x, points[i].y);
		}
		offset += count;
	}
	p.setPen(QPen(
		line.color,
		c.footer ? st::lineWidth : st::statisticsChartLineWidth));
	p.setBrush(Qt::NoBrush);
	p.drawPolyline(chartPoints);
}

} // namespace

LinearChartView::LinearChartView(bool isDouble)
: _cachedLineRatios(isDouble) {
}

LinearChartView::~LinearChartView() = default;

void LinearChartView::paint(QPainter &p, const PaintContext &c) {
	const auto cacheToken = LinearChartView::CacheToken(
		c.xIndices,
		c.xPercentageLimits,
		c.heightLimits,
		c.rect.size());

	const auto opacity = p.opacity();
	const auto linesFilter = linesFilterController();
	const auto imageSize = c.rect.size() * style::DevicePixelRatio();
	const auto cacheScale = 1. / style::DevicePixelRatio();
	auto &caches = (c.footer ? _footerCaches : _mainCaches);

	for (auto i = 0; i < c.chartData.lines.size(); i++) {
		const auto &line = c.chartData.lines[i];
		p.setOpacity(linesFilter->alpha(line.id));
		if (!p.opacity()) {
			continue;
		}

		auto &cache = caches[line.id];

		const auto isSameToken = (cache.lastToken == cacheToken);
		if ((isSameToken && cache.hq)
			|| (p.opacity() < 1. && !linesFilter->isEnabled(line.id))) {
			p.drawImage(c.rect.topLeft(), cache.image);
			continue;
		}
		cache.hq = isSameToken;
		auto image = QImage();
		image = QImage(
			imageSize * (isSameToken ? 1. : cacheScale),
			QImage::Format_ARGB32_Premultiplied);
		image.setDevicePixelRatio(style::DevicePixelRatio());
		image.fill(Qt::transparent);
		{
			auto imagePainter = QPainter(&image);
			auto hq = PainterHighQualityEnabler(imagePainter);
			if (!isSameToken) {
				imagePainter.scale(cacheScale, cacheScale);
			}

			PaintChartLine(imagePainter, i, c, _cachedLineRatios);
		}

		if (!isSameToken) {
			image = image.scaled(
				imageSize,
				Qt::IgnoreAspectRatio,
				Qt::FastTransformation);
		}
		p.drawImage(c.rect.topLeft(), image);
		cache.lastToken = cacheToken;
		cache.image = std::move(image);
	}
	p.setOpacity(opacity);
}

void LinearChartView::paintSelectedXIndex(
		QPainter &p,
		const PaintContext &c,
		int selectedXIndex,
		float64 progress) {
	if (selectedXIndex < 0
		|| std::size_t(selectedXIndex) >= c.chartData.xPercentage.size()) {
		return;
	}
	const auto linesFilter = linesFilterController();
	auto hq = PainterHighQualityEnabler(p);
	auto o = ScopedPainterOpacity(p, progress);
	p.setBrush(st::boxBg);
	const auto r = st::statisticsDetailsDotRadius;
	const auto i = std::size_t(selectedXIndex);
	const auto isSameToken = _selectedPoints.isSame(selectedXIndex, c);
	const auto useCache = [&](int id, float64 alpha) {
		return isSameToken || (alpha < 1. && !linesFilter->isEnabled(id));
	};
	auto samples = std::vector<SelectedProjectionSample>();
	if (!isSameToken) {
		for (const auto &line : c.chartData.lines) {
			if (i < line.y.size()
				&& !useCache(line.id, linesFilter->alpha(line.id))) {
				samples.push_back({
					line.y[i],
					_cachedLineRatios.ratio(line.id),
					0.,
				});
			}
		}
	}
	const auto xPoint = samples.empty()
		? 0.
		: tdesktop_statistics_project_selected(
			c.chartData.xPercentage[i],
			MakeProjectionGeometry(c),
			samples.data(),
			samples.size());
	auto sample = samples.begin();
	auto linePainted = false;
	for (const auto &line : c.chartData.lines) {
		if (i >= line.y.size()) {
			continue;
		}
		const auto lineAlpha = linesFilter->alpha(line.id);
		if (!useCache(line.id, lineAlpha)) {
			_selectedPoints.points[line.id] = QPointF(xPoint, sample->y)
				+ c.rect.topLeft();
			++sample;
		}

		if (!linePainted && lineAlpha && !_selectedPoints.points.empty()) {
			[[maybe_unused]] const auto o = ScopedPainterOpacity(
				p,
				p.opacity() * progress * kRulerLineAlpha);
			const auto lineRect = QRectF(
				begin(_selectedPoints.points)->second.x()
					- (st::lineWidth / 2.),
				c.rect.y(),
				st::lineWidth,
				c.rect.height());
			p.fillRect(lineRect, st::boxTextFg);
			linePainted = true;
		}

		// Paint.
		auto o = ScopedPainterOpacity(p, lineAlpha * p.opacity());
		p.setPen(QPen(line.color, st::statisticsChartLineWidth));
		p.drawEllipse(_selectedPoints.points[line.id], r, r);
	}
	_selectedPoints.lastXIndex = selectedXIndex;
	_selectedPoints.lastHeightLimits = c.heightLimits;
	_selectedPoints.lastXLimits = c.xPercentageLimits;
}

int LinearChartView::findXIndexByPosition(
		const Data::StatisticalChart &chartData,
		const Limits &xPercentageLimits,
		const QRect &rect,
		float64 x) {
	const auto &percentages = chartData.xPercentage;
	return tdesktop_statistics_nearest_index(
		percentages.data(),
		percentages.size(),
		xPercentageLimits.min,
		xPercentageLimits.max,
		x - rect.x(),
		rect.width());
}

AbstractChartView::HeightLimits LinearChartView::heightLimits(
		Data::StatisticalChart &chartData,
		Limits xIndices) {
	if (!_cachedLineRatios) {
		_cachedLineRatios.init(chartData);
	}

	return DefaultHeightLimits(
		_cachedLineRatios,
		linesFilterController(),
		chartData,
		xIndices);
}

} // namespace Statistic
