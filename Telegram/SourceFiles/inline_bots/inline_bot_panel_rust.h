/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

enum class InlineBotPanelRequest : std::int32_t {
	Skip,
	Exhausted,
	FirstPage,
	NextPage,
};

struct InlineBotPanelQuery {
	std::int32_t refresh;
	std::int32_t delay;
};

struct InlineBotPanelCompletion {
	std::int32_t resetScroll;
	std::int32_t clearOffset;
};

struct InlineBotPanelGeometry {
	std::int32_t contentHeight;
	std::int32_t top;
};

extern "C" InlineBotPanelQuery tdesktop_inline_panel_query(
	std::int32_t changed,
	std::int32_t cached);

extern "C" InlineBotPanelRequest tdesktop_inline_panel_request(
	std::int32_t ready,
	std::int32_t cached,
	std::int32_t hasOffset);

extern "C" InlineBotPanelCompletion tdesktop_inline_panel_complete(
	std::int32_t cached,
	std::int32_t recognized,
	std::int32_t added);

extern "C" InlineBotPanelGeometry tdesktop_inline_panel_geometry(
	std::int32_t bottom,
	std::int32_t padding,
	double heightRatio,
	std::int32_t minHeight,
	std::int32_t maxHeight,
	std::int32_t contentMaxHeight);
