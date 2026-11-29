/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::LinkPillRust {

struct Layout {
	double width;
	double height;
	double textScale;
};

extern "C" {

[[nodiscard]] std::uint8_t tdesktop_editor_link_pill_cycle_style(
	std::uint8_t style,
	bool reverse);
[[nodiscard]] double tdesktop_editor_link_pill_density(std::int32_t canvasWidth);
[[nodiscard]] std::int32_t tdesktop_editor_link_pill_text_width(
	std::int32_t maxWidth,
	double fixedWidth);
[[nodiscard]] bool tdesktop_editor_link_pill_should_split(
	std::int32_t textWidth,
	std::int32_t maxTextWidth);
[[nodiscard]] Layout tdesktop_editor_link_pill_layout(
	double fixedWidth,
	double verticalPadding,
	double iconHeight,
	std::int32_t lineWidth,
	double unscaledTextHeight,
	std::int32_t maxTextWidth,
	bool scaleText);

} // extern "C"

} // namespace Editor::LinkPillRust
