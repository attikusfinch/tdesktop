/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "statistics/segment_tree.h"

namespace Statistic {

extern "C" {

const TgStatisticsSegmentTree *tg_statistics_segment_tree_new(
	const ChartValue *values,
	size_t size);
void tg_statistics_segment_tree_free(const TgStatisticsSegmentTree *tree);
ChartValue tg_statistics_segment_tree_max(
	const TgStatisticsSegmentTree *tree,
	int from,
	int to);
ChartValue tg_statistics_segment_tree_min(
	const TgStatisticsSegmentTree *tree,
	int from,
	int to);

} // extern "C"

SegmentTree::SegmentTree(std::vector<ChartValue> array) {
	if (!array.empty()) {
		_tree = std::shared_ptr<const TgStatisticsSegmentTree>(
			tg_statistics_segment_tree_new(array.data(), array.size()),
			&tg_statistics_segment_tree_free);
	}
}

ChartValue SegmentTree::rMaxQ(int from, int to) {
	return tg_statistics_segment_tree_max(_tree.get(), from, to);
}

ChartValue SegmentTree::rMinQ(int from, int to) {
	return tg_statistics_segment_tree_min(_tree.get(), from, to);
}

} // namespace Statistic
