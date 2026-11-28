/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

extern "C" {

using SponsoredPredicate = bool (*)(const void *, std::size_t);
using SponsoredAdvance = bool (*)(void *, std::int32_t *);

enum class SponsoredPlacement : std::uint8_t {
	None,
	Append,
	Inject,
	TopBar,
};

enum class SponsoredAppend : std::uint8_t {
	Exhausted,
	Loading,
	Ready,
};

enum class SponsoredReportOption : std::uint8_t {
	Send,
	Erase,
	Silence,
};

enum class SponsoredPosition : std::uint8_t {
	Unavailable,
	End,
	After,
};

std::int64_t tdesktop_sponsored_request_interval();
bool tdesktop_sponsored_request_fresh(std::int64_t received, std::int64_t now);
bool tdesktop_sponsored_request_blocked(
	bool pending,
	std::int64_t received,
	std::int64_t now);
bool tdesktop_sponsored_request_expired(
	bool pending,
	std::int64_t received,
	std::int64_t now);
bool tdesktop_sponsored_video_cached(
	std::size_t count,
	std::size_t index,
	std::int64_t leftTillShow);
SponsoredPlacement tdesktop_sponsored_placement(bool hasSpacing, bool channel);
std::size_t tdesktop_sponsored_find(
	std::size_t count,
	const void *context,
	SponsoredPredicate matches);
bool tdesktop_sponsored_append_allowed(
	bool exhausted,
	std::int32_t postsBetween,
	bool fresh);
SponsoredAppend tdesktop_sponsored_append_action(bool found, bool preloading);
bool tdesktop_sponsored_inject_allowed(
	std::int32_t postsBetween,
	std::size_t count,
	std::size_t injected);
SponsoredPosition tdesktop_sponsored_position(
	const std::int32_t *postsBetween,
	std::int32_t betweenHeight,
	const std::size_t *injectedCount,
	void *context,
	SponsoredAdvance advance);
std::uint8_t tdesktop_sponsored_click_flags(bool media, bool fullscreen);

SponsoredReportOption tdesktop_sponsored_report_option(
	std::size_t size,
	std::uint8_t first,
	std::uint8_t second);

} // extern "C"
