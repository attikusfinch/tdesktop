/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "statistics/statistics_types.h"

namespace Statistic::ChartDataRust {

struct Range {
	ChartValue min;
	ChartValue max;
};

struct Zoom {
	size_t min;
	size_t max;
};

extern "C" {

Range tdesktop_statistics_chart_round_column(
	const double *values,
	size_t size,
	ChartValue *rounded);

Range tdesktop_statistics_chart_merge_ranges(
	const Range *ranges,
	size_t size,
	Range initial);

double tdesktop_statistics_chart_normalize_axis(
	const double *x,
	size_t size,
	double timeStep,
	double *percentages);

Zoom tdesktop_statistics_chart_default_zoom(
	const double *x,
	size_t size,
	double first,
	double last);

int tdesktop_statistics_chart_start_index(
	const double *percentages,
	size_t size,
	double value);

int tdesktop_statistics_chart_end_index(
	const double *percentages,
	size_t size,
	int left,
	double value);

} // extern "C"

} // namespace Statistic::ChartDataRust
