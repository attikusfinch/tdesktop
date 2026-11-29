/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::ColorPickerRust {

struct PaletteLayout {
	int32_t width;
	int32_t step;
};

struct SliderHoverArea {
	int32_t top;
	int32_t width;
	int32_t height;
};

struct MousePosition {
	int32_t y;
	float ratio;
};

extern "C" {

[[nodiscard]] int32_t tdesktop_color_picker_tool_index(uint8_t tool);
[[nodiscard]] uint8_t tdesktop_color_picker_tool_from_index(int32_t index);
[[nodiscard]] bool tdesktop_color_picker_fixed_color(uint8_t tool);
[[nodiscard]] bool tdesktop_color_picker_show_tools(
	bool visible, bool palette, bool suppressed);
[[nodiscard]] bool tdesktop_color_picker_press_hits(bool handle, bool control);
[[nodiscard]] bool tdesktop_color_picker_blocks_keys(bool animating, bool pressed);
[[nodiscard]] bool tdesktop_color_picker_expanded(
	bool pressed, bool areaHovered, bool controlHovered);
[[nodiscard]] PaletteLayout tdesktop_color_picker_palette_layout(
	int32_t count, int32_t size, int32_t gap);
[[nodiscard]] bool tdesktop_color_picker_drop_swatch(
	int32_t count, int32_t size, int32_t gap, int32_t available);
[[nodiscard]] SliderHoverArea tdesktop_color_picker_slider_hover_area(
	int32_t width,
	int32_t height,
	int32_t canvasTop,
	int32_t canvasHeight,
	int32_t controlHeight,
	int32_t padding);
[[nodiscard]] int32_t tdesktop_color_picker_slider_y(
	int32_t height, int32_t controlHeight, bool hasCanvas, int32_t canvasCenterY);
[[nodiscard]] MousePosition tdesktop_color_picker_mouse_position(
	int32_t y, int32_t top, int32_t bottom);
[[nodiscard]] int32_t tdesktop_color_picker_y_from_ratio(
	float ratio, int32_t top, int32_t bottom);
[[nodiscard]] int32_t tdesktop_color_picker_interpolate(
	int32_t from, int32_t to, double progress);
[[nodiscard]] double tdesktop_color_picker_center_x(
	int32_t padding,
	int32_t collapsed,
	int32_t shift,
	int32_t expanded,
	double progress);
[[nodiscard]] double tdesktop_color_picker_handle_size(
	double ratio, int32_t minWidth, int32_t maxWidth);

} // extern "C"

} // namespace Editor::ColorPickerRust
