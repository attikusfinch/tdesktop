/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::Stories {

enum class RecentViewsType : int;

namespace RecentViewsRust {

enum class PeerFlag : std::int32_t {
	Self,
	Broadcast,
	Service,
};

enum class RepostStatus : std::int32_t {
	Date,
	Edited,
	Commented,
};

enum class SummaryText : std::int32_t {
	Reactions,
	Views,
	ViewsWithReactions,
	NoViews,
};

enum class RowSource : std::int32_t {
	Entry,
	Repost,
	Forward,
};

struct RowPresentation {
	RowSource date;
	RowSource type;
};

struct InitialRows {
	std::int32_t entries;
	std::int32_t placeholders;
	std::int32_t counted;
};

struct PartsGeometry {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
	std::int32_t userpicsX;
	std::int32_t userpicsY;
	std::int32_t textX;
	std::int32_t textY;
};

extern "C" {

using ReadPeerFlag = bool(const void *, PeerFlag);
using ReadFlag = bool(const void *);

RecentViewsType tdesktop_story_recent_views_type(
	bool stream,
	const void *peer,
	ReadPeerFlag *read);
bool tdesktop_story_recent_views_rights(
	bool creator,
	const void *channel,
	ReadFlag *readAdmin);
RepostStatus tdesktop_story_recent_views_repost_status(
	bool modified,
	const void *repost,
	ReadFlag *readCaption);
bool tdesktop_story_recent_views_show_summary(
	RecentViewsType type,
	bool canViewReactions,
	std::int32_t reactions,
	std::int32_t forwards);
SummaryText tdesktop_story_recent_views_summary_text(
	RecentViewsType type,
	std::int32_t views,
	std::int32_t reactions);
bool tdesktop_story_recent_views_has_footer(RecentViewsType type);
bool tdesktop_story_recent_views_has_menu(
	RecentViewsType type,
	bool listEmpty);
RowPresentation tdesktop_story_recent_views_row(bool repost, bool forward);
PartsGeometry tdesktop_story_recent_views_parts_geometry(
	std::int32_t outerX,
	std::int32_t outerY,
	std::int32_t outerWidth,
	std::int32_t outerHeight,
	std::int32_t userpicsWidth,
	std::int32_t userpicsHeight,
	std::int32_t textWidth,
	std::int32_t textHeight,
	std::int32_t skip,
	std::int32_t topOffset);
std::int32_t tdesktop_story_recent_views_initial_limit();
InitialRows tdesktop_story_recent_views_initial_rows(
	std::size_t size,
	std::int32_t total);
bool tdesktop_story_recent_views_load_near_end(
	std::int32_t count,
	std::int32_t rowHeight,
	std::int32_t scrollTop,
	std::int32_t menuHeight);
std::int32_t tdesktop_story_recent_views_tail_limit(std::size_t elements);
std::int32_t tdesktop_story_recent_views_tail_rows(
	std::size_t elements,
	std::size_t size,
	std::int32_t placeholders);

} // extern "C"
} // namespace RecentViewsRust
} // namespace Media::Stories
