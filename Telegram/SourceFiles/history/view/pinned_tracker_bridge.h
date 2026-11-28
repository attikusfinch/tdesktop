#pragma once

#include <cstdint>

namespace HistoryView::PinnedTrackerBridge {

struct OptionalCount {
	std::int32_t value;
	bool known;
};

struct Selection {
	// A negative offset denotes an empty selection when update is true.
	std::int32_t offset;
	std::int32_t index;
	std::int32_t count;
	bool update;
	bool refreshViewer;
};

extern "C" {
using PositionAt = std::int64_t(const void *context, std::int32_t offset);

std::int32_t tdesktop_pinned_tracker_next(
	const void *context,
	PositionAt *positionAt,
	std::int32_t size,
	std::int64_t around);

Selection tdesktop_pinned_tracker_select(
	const void *context,
	PositionAt *positionAt,
	std::int32_t size,
	std::int64_t around,
	OptionalCount fullCount,
	OptionalCount skippedBefore,
	OptionalCount skippedAfter);
}

} // namespace HistoryView::PinnedTrackerBridge
