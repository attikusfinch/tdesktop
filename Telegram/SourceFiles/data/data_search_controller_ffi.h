/*
This file is part of Telegram Desktop.
For license and copyright information see the LEGAL file.
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct SearchPageRequest {
	std::int32_t offsetId;
	std::int32_t addOffset;
	std::int32_t limit;
};

struct SearchPageBounds {
	std::int64_t from;
	std::int64_t till;
};

extern "C" {

std::int32_t tg_search_global_limit(std::uint8_t hasOffsetPeer);

std::int32_t tg_search_filtered_count(
	std::size_t materialized,
	std::size_t retained);

// Direction values correspond to Data::LoadDirection.
SearchPageRequest tg_search_page_request(
	std::int64_t anchor,
	std::uint8_t direction,
	std::uint8_t history);

// The bounds are initialized with the anchor. Each batch includes every
// materialized ID, even when its message does not match the media filter.
void tg_search_extend_bounds(
	SearchPageBounds *bounds,
	const std::int64_t *ids,
	std::size_t length);

void tg_search_finish_bounds(
	SearchPageBounds *bounds,
	std::int64_t anchor,
	std::int64_t serverMax,
	std::uint8_t direction,
	std::uint8_t hasMatches);

} // extern "C"
