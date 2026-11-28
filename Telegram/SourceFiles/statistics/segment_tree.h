/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "statistics/statistics_types.h"

#include <memory>

namespace Statistic {

struct TgStatisticsSegmentTree;

class SegmentTree final {
public:
	SegmentTree() = default;
	SegmentTree(std::vector<ChartValue> array);

	[[nodiscard]] bool empty() const {
		return !_tree;
	}
	[[nodiscard]] explicit operator bool() const {
		return !empty();
	}

	[[nodiscard]] ChartValue rMaxQ(int from, int to);
	[[nodiscard]] ChartValue rMinQ(int from, int to);

private:
	std::shared_ptr<const TgStatisticsSegmentTree> _tree;

};

} // namespace Statistic
