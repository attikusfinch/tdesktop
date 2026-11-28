/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "statistics/statistics_data_deserialize.h"

#include "base/debug_log.h"
#include "data/data_statistics_chart.h"
#include "statistics/statistics_chart_data_rust.h"
#include "ui/text/format_values.h" // kCreditsCurrency.

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>

namespace Statistic {

Data::StatisticalChart StatisticalChartFromJSON(const QByteArray &json) {
	auto error = QJsonParseError{ 0, QJsonParseError::NoError };
	const auto document = QJsonDocument::fromJson(json, &error);
	if (error.error != QJsonParseError::NoError || !document.isObject()) {
		LOG(("API Error: Bad stats graph json received."));
		return {};
	}
	const auto root = document.object();
	const auto columns = root.value(u"columns"_q).toArray();
	if (columns.empty()) {
		LOG(("API Error: Empty columns list from stats graph received."));
		return {};
	}

	const auto hiddenLinesRaw = root.value(u"hidden"_q).toArray();
#if defined __GNUC__ && !defined __clang__
// GCC 15 -O3 sees UB on a loop path of vector::assign that never runs.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Waggressive-loop-optimizations"
#endif // __GNUC__ && !__clang__
	const auto hiddenLines = ranges::views::all(
		hiddenLinesRaw
	) | ranges::views::transform([](const auto &q) {
		return q.toString();
	}) | ranges::to_vector;
#if defined __GNUC__ && !defined __clang__
#pragma GCC diagnostic pop
#endif // __GNUC__ && !__clang__

	auto result = Data::StatisticalChart();

	{
		const auto tickFormatIt = root.constFind(u"yTickFormatter"_q);
		if (tickFormatIt != root.constEnd()) {
			const auto tickFormat = tickFormatIt->toString();
			if (tickFormat.contains(u"TON"_q)) {
				result.currency = Data::StatisticalCurrency::Ton;
			} else if (tickFormat.contains(Ui::kCreditsCurrency)) {
				result.currency = Data::StatisticalCurrency::Credits;
			}
		}
	}
	auto columnIdCount = 0;
	for (const auto &column : columns) {
		const auto array = column.toArray();
		if (array.empty()) {
			LOG(("API Error: Empty column from stats graph received."));
			return {};
		}
		const auto columnId = array.first().toString();
		if (columnId == u"x"_q) {
			const auto length = array.size() - 1;
			result.x.reserve(length);
			for (auto i = 0; i < length; i++) {
				result.x.push_back(array.at(i + 1).toDouble());
			}
		} else {
			auto line = Data::StatisticalChart::Line();
			const auto length = array.size() - 1;
			line.id = (++columnIdCount);
			line.idString = columnId;
			line.isHiddenOnStart = ranges::contains(hiddenLines, columnId);
			auto values = std::vector<double>(length);
			for (auto i = 0; i < length; i++) {
				values[i] = array.at(i + 1).toDouble();
			}
			line.y.resize(length);
			const auto range
				= ChartDataRust::tdesktop_statistics_chart_round_column(
					values.data(),
					values.size(),
					line.y.data());
			line.minValue = range.min;
			line.maxValue = range.max;
			result.lines.push_back(std::move(line));
		}
	}
	if (result.x.empty()
		|| ranges::any_of(result.lines, [&](const auto &line) {
			return line.y.size() != result.x.size();
		})) {
		LOG(("API Error: Mismatched columns from stats graph received."));
		return {};
	}
	constexpr auto kOneDay = 3600 * 24 * 1000;
	result.timeStep = (result.x.size() > 1)
		? std::max(1., result.x[1] - result.x[0])
		: kOneDay;
	result.measure();
	if (result.maxValue == result.minValue) {
		if (result.minValue) {
			result.minValue = 0;
		} else {
			result.maxValue = 1;
		}
	}

	{
		const auto subchart = root.value(u"subchart"_q).toObject();
		const auto subchartShowIt = subchart.constFind(u"show"_q);
		if (subchartShowIt != subchart.constEnd()) {
			if (subchartShowIt->isBool()) {
				result.isFooterHidden = !(subchartShowIt->toBool());
			}
		}
		const auto zoom = subchart.value(u"defaultZoom"_q).toArray();
		if (zoom.empty()) {
			result.defaultZoomXIndex.max = result.x.size() - 1;
		} else {
			const auto indexes
				= ChartDataRust::tdesktop_statistics_chart_default_zoom(
					result.x.data(),
					result.x.size(),
					zoom.first().toDouble(),
					zoom.last().toDouble());
			result.defaultZoomXIndex.min = indexes.min;
			result.defaultZoomXIndex.max = indexes.max;
		}
	}
	{

		const auto percentageShowIt = root.constFind(u"percentage"_q);
		if (percentageShowIt != root.constEnd()) {
			if (percentageShowIt->isBool()) {
				result.hasPercentages = (percentageShowIt->toBool());
			}
		}
	}
	{
		const auto tooltipFormatIt = root.constFind(u"xTooltipFormatter"_q);
		if (tooltipFormatIt != root.constEnd()) {
			const auto tooltipFormat = tooltipFormatIt->toString();
			result.weekFormat = tooltipFormat.contains(u"'week'"_q);
		}
	}

	const auto colors = root.value(u"colors"_q).toObject();
	const auto names = root.value(u"names"_q).toObject();

	for (auto &line : result.lines) {
		const auto colorIt = colors.constFind(line.idString);
		if (colorIt != colors.constEnd() && (*colorIt).isString()) {
			static const auto RegExp = QRegularExpression(u"(.*)(#.*)"_q);
			const auto match = RegExp.match(
				colorIt->toString());
			if (match.hasMatch()) {
				line.colorKey = match.captured(1);
				line.color = QColor(match.captured(2));
			}
		}
		const auto nameIt = names.constFind(line.idString);
		if (nameIt != names.constEnd() && (*nameIt).isString()) {
			line.name = nameIt->toString().replace('-', QChar(8212));
		}
	}

	return result;
}

} // namespace Statistic
