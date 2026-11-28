/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_statistics_chart.h"

#include "statistics/statistics_chart_data_rust.h"
#include "statistics/statistics_format_values.h"

#include "styles/style_basic.h"
#include "styles/style_statistics.h"

#include <QtCore/QDateTime>
#include <QtCore/QLocale>

namespace Data {

void StatisticalChart::measure() {
	if (x.empty()) {
		return;
	}
	const auto n = x.size();
	const auto start = x.front();
	const auto end = x.back();

	xPercentage.resize(n);
	oneDayPercentage
		= Statistic::ChartDataRust::tdesktop_statistics_chart_normalize_axis(
			x.data(),
			n,
			timeStep,
			xPercentage.data());

	auto ranges = std::vector<Statistic::ChartDataRust::Range>();
	ranges.reserve(lines.size());
	for (auto &line : lines) {
		ranges.push_back({ line.minValue, line.maxValue });
		line.segmentTree = Statistic::SegmentTree(line.y);
	}
	const auto range
		= Statistic::ChartDataRust::tdesktop_statistics_chart_merge_ranges(
			ranges.data(),
			ranges.size(),
			{ minValue, maxValue });
	minValue = range.min;
	maxValue = range.max;

	daysLookup.clear();
	const auto dateCount = int((end - start) / timeStep) + 10;
	daysLookup.reserve(dateCount);
	constexpr auto kOneDay = 3600 * 24 * 1000;

	// View data.
	auto maxWidth = 0;
	const auto &defaultFont = st::statisticsDetailsBottomCaptionStyle.font;

	for (auto i = 0; i < dateCount; i++) {
		const auto r = (start + (i * timeStep)) / 1000;
		if (timeStep == 1) {
			daysLookup.push_back(
				QString(((i < 10) ? u"0%1:00"_q : u"%1:00"_q).arg(i)));
		} else if (timeStep < kOneDay) {
			const auto dateTime = QDateTime::fromSecsSinceEpoch(r);
			daysLookup.push_back(u"%1:%2"_q
				.arg(dateTime.time().hour(), 2, 10, QChar('0'))
				.arg(dateTime.time().minute(), 2, 10, QChar('0')));
		} else {
			daysLookup.push_back(Statistic::LangDayMonth(r));
		}
		maxWidth = std::max(maxWidth, defaultFont->width(daysLookup.back()));
	}
	dayStringMaxWidth = maxWidth;
}

QString StatisticalChart::getDayString(int i) const {
	return daysLookup[int((x[i] - x[0]) / timeStep)];
}

int StatisticalChart::findStartIndex(float64 v) const {
	return Statistic::ChartDataRust::tdesktop_statistics_chart_start_index(
		xPercentage.data(), xPercentage.size(), v);
}

int StatisticalChart::findEndIndex(int left, float64 v) const {
	return Statistic::ChartDataRust::tdesktop_statistics_chart_end_index(
		xPercentage.data(), xPercentage.size(), left, v);
}

} // namespace Data
