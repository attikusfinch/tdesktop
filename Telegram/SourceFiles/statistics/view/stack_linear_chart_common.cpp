/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "statistics/view/stack_linear_chart_common.h"

#include "data/data_statistics_chart.h"
#include "statistics/chart_lines_filter_controller.h"
#include "statistics/statistics_common.h"

#include <cstdint>

namespace Statistic {
namespace {

struct PiePart {
	float64 roundedPercentage;
	float64 stackedAngle;
	std::int32_t displayPercentage;
};

struct PieLine {
	const ChartValue *values;
	std::size_t count;
	float64 alpha;
};

extern "C" bool tdesktop_statistics_pie_parts(
	const float64 *sums,
	std::size_t count,
	float64 total,
	bool round,
	PiePart *parts);

extern "C" bool tdesktop_statistics_pie_parts_by_indices(
	const PieLine *lines,
	std::size_t count,
	float64 min,
	float64 max,
	bool filtered,
	PiePart *parts);

PiePartData MakePiePartData(
		const std::vector<PiePart> &parts,
		bool singlePart) {
	auto result = PiePartData();
	result.pieHasSinglePart = singlePart;
	result.parts.reserve(parts.size());
	for (const auto &part : parts) {
		result.parts.push_back({
			part.roundedPercentage,
			part.stackedAngle,
			QString::number(part.displayPercentage) + '%',
		});
	}
	return result;
}

} // namespace

PiePartData PiePartsPercentage(
		const std::vector<float64> &sums,
		float64 totalSum,
		bool round) {
	auto parts = std::vector<PiePart>(sums.size());
	const auto singlePart = tdesktop_statistics_pie_parts(
		sums.data(),
		sums.size(),
		totalSum,
		round,
		parts.data());
	return MakePiePartData(parts, singlePart);
}

PiePartData PiePartsPercentageByIndices(
		const Data::StatisticalChart &chartData,
		const std::shared_ptr<LinesFilterController> &linesFilter,
		const Limits &xIndices) {
	auto lines = std::vector<PieLine>();
	lines.reserve(chartData.lines.size());
	for (const auto &line : chartData.lines) {
		lines.push_back({
			line.y.data(),
			line.y.size(),
			linesFilter ? linesFilter->alpha(line.id) : 1.,
		});
	}
	auto parts = std::vector<PiePart>(lines.size());
	const auto singlePart = tdesktop_statistics_pie_parts_by_indices(
		lines.data(),
		lines.size(),
		xIndices.min,
		xIndices.max,
		bool(linesFilter),
		parts.data());
	return MakePiePartData(parts, singlePart);
}

} // namespace Statistic
