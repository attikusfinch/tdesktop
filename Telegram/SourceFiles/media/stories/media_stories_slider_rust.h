/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Stories::SliderRust {

struct Selection {
	std::int32_t index;
	std::int32_t total;
};

struct Segment {
	double left;
	double width;
	double height;
};

struct Layout {
	std::int32_t count;
	std::int32_t activeLeft;
	std::int32_t activeWidth;
};

struct Fill {
	double activeWidth;
	double inactiveLeft;
	double inactiveWidth;
};

extern "C" {

Selection tdesktop_story_slider_normalize(std::int32_t index, std::int32_t total);
Layout tdesktop_story_slider_layout(
	Selection selection,
	std::int32_t width,
	std::int32_t single,
	std::int32_t skip,
	Segment *segments);
Fill tdesktop_story_slider_fill(
	double progress,
	double left,
	double width,
	double height);

} // extern "C"

} // namespace Media::Stories::SliderRust
