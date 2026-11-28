/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"
#include "statistics/statistics_types.h"

#include <cstddef>
#include <cstdint>

namespace Statistic {

struct ProjectionRange {
	std::size_t start;
	std::size_t end;
};

struct ProjectionGeometry {
	float64 xMin;
	float64 xMax;
	float64 yMin;
	float64 yMax;
	float64 width;
	float64 height;
};

struct ProjectedPoint {
	float64 x;
	float64 y;
};

struct SelectedProjectionSample {
	ChartValue value;
	float64 ratio;
	float64 y;
};

extern "C" ProjectionRange tdesktop_statistics_projection_range(
	std::size_t count,
	float64 min,
	float64 max);

extern "C" std::size_t tdesktop_statistics_project_polyline(
	const float64 *percentages,
	const ChartValue *values,
	std::size_t count,
	ProjectionGeometry geometry,
	float64 ratio,
	ProjectedPoint *points);

extern "C" float64 tdesktop_statistics_project_selected(
	float64 percentage,
	ProjectionGeometry geometry,
	SelectedProjectionSample *samples,
	std::size_t count);

extern "C" std::int32_t tdesktop_statistics_nearest_index(
	const float64 *percentages,
	std::size_t count,
	float64 min,
	float64 max,
	float64 offset,
	float64 width);

extern "C" std::int32_t tdesktop_statistics_bar_hit_index(
	float64 start,
	float64 end,
	float64 leftStart,
	float64 step,
	float64 pointer);

} // namespace Statistic
