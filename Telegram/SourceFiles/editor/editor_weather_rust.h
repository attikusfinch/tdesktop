/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::WeatherRust {

struct Size {
	double width;
	double height;
};

struct Layout {
	double left;
	double top;
	double scale;
	double radius;
	double emojiSize;
	double emojiLeft;
	double emojiTop;
	double textLeft;
	double textWidth;
};

enum ReleaseQuery : std::uint32_t {
	LeftButton,
	Handling,
	DragThresholdPassed,
};

extern "C" {

using ReadRelease = bool (*)(void *context, std::uint32_t query);

[[nodiscard]] bool tdesktop_editor_weather_celsius(
	bool hasSaved,
	bool saved,
	std::uint32_t country);
[[nodiscard]] double tdesktop_editor_weather_temperature(
	double celsius,
	bool inCelsius);
[[nodiscard]] bool tdesktop_editor_weather_dark_text(
	double red,
	double green,
	double blue);
[[nodiscard]] std::uint32_t tdesktop_editor_weather_color(std::uint32_t index);
[[nodiscard]] std::uint32_t tdesktop_editor_weather_next_color(
	std::uint32_t index);
[[nodiscard]] Size tdesktop_editor_weather_size(
	double density,
	std::int32_t textWidth,
	bool hasEmoji);
[[nodiscard]] Layout tdesktop_editor_weather_layout(
	double width,
	double height,
	double x,
	double y,
	double rectWidth,
	double rectHeight,
	std::int32_t textWidth,
	bool hasEmoji);
[[nodiscard]] bool tdesktop_editor_weather_clicked(
	bool pressedSelected,
	void *context,
	ReadRelease read);

} // extern "C"

} // namespace Editor::WeatherRust
