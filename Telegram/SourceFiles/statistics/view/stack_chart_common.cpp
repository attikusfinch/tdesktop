/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "statistics/view/stack_chart_common.h"

#include "data/data_statistics_chart.h"
#include "statistics/statistics_common.h"

#include <cstdint>

namespace Statistic {
namespace {

struct StackChartPair {
	float64 first;
	float64 second;
};

extern "C" StackChartPair tdesktop_statistics_stack_left_start_and_step(
	const float64 *percentages,
	std::size_t count,
	float64 min,
	float64 max,
	std::int32_t rectX,
	std::int32_t rectWidth,
	float64 startIndex);

extern "C" StackChartPair tdesktop_statistics_stack_find_x_indices(
	const float64 *percentages,
	std::size_t count,
	float64 rawMin,
	float64 rawMax,
	float64 zoomMin,
	float64 zoomMax);

} // namespace

LeftStartAndStep ComputeLeftStartAndStep(
		const Data::StatisticalChart &chartData,
		const Limits &xPercentageLimits,
		const QRect &rect,
		float64 xIndexStart) {
	const auto &percentages = chartData.xPercentage;
	const auto [start, step] = tdesktop_statistics_stack_left_start_and_step(
		percentages.data(),
		percentages.size(),
		xPercentageLimits.min,
		xPercentageLimits.max,
		rect.x(),
		rect.width(),
		xIndexStart);
	return { start, step };
}

Limits FindStackXIndicesFromRawXPercentages(
		const Data::StatisticalChart &chartData,
		const Limits &rawXPercentageLimits,
		const Limits &zoomedInLimitXIndices) {
	const auto &percentages = chartData.xPercentage;
	const auto [min, max] = tdesktop_statistics_stack_find_x_indices(
		percentages.data(),
		percentages.size(),
		rawXPercentageLimits.min,
		rawXPercentageLimits.max,
		zoomedInLimitXIndices.min,
		zoomedInLimitXIndices.max);
	return { min, max };
}

} // namespace Statistic
