/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::SingleMediaPreviewRust {

struct Size {
	std::int32_t width;
	std::int32_t height;
};

struct Rect {
	std::int32_t left;
	std::int32_t top;
	std::int32_t width;
	std::int32_t height;
};

struct Layout {
	Rect preview;
	std::int32_t widgetHeight;
};

struct Background {
	std::int32_t width;
	std::int32_t leftGap;
	std::int32_t rightGap;
	bool fillAll;
};

struct Badges {
	bool highQuality;
	bool animated;
	bool videoQuality;
	bool ttl;
};

extern "C" {
Size tdesktop_attach_single_media_prepare_size(
	std::int32_t width,
	std::int32_t height,
	std::int32_t limitWidth,
	std::int32_t limitHeight);
Layout tdesktop_attach_single_media_layout(
	std::int32_t imageWidth,
	std::int32_t imageHeight,
	std::int32_t limitWidth,
	std::int32_t limitHeight,
	std::int32_t boxWidth,
	std::int32_t minHeight,
	std::int32_t previousTop);
Background tdesktop_attach_single_media_background(
	Rect preview,
	std::int32_t widgetWidth,
	std::int32_t paddingLeft,
	std::int32_t paddingRight);
bool tdesktop_attach_single_media_show_play(bool animated, bool ready, bool spoiler);
Rect tdesktop_attach_single_media_play_rect(Rect preview, std::int32_t size);
Badges tdesktop_attach_single_media_badges(
	bool highQuality,
	bool animated,
	bool videoQuality,
	bool ttl,
	bool largePhotos,
	bool asPhotos);
bool tdesktop_attach_single_media_contains(
	Rect preview,
	std::int32_t x,
	std::int32_t y);
bool tdesktop_attach_single_media_can_modify(
	bool photo,
	bool allowed,
	bool asPhotos);
} // extern "C"

} // namespace Ui::SingleMediaPreviewRust
