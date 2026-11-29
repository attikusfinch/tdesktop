/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::TrimRust {

struct Limits {
	std::int64_t duration;
	std::int64_t minimum;
	std::int64_t maximum;
};

struct Range {
	std::int64_t from;
	std::int64_t till;
};

struct View {
	double zoom;
	double from;
};

struct Projection {
	std::int64_t duration;
	View view;
	std::int32_t width;
};

struct Overview {
	double shown;
	double left;
	double width;
};

enum class Drag : std::int32_t {
	Left = 1,
	Right = 2,
	Head = 3,
	Window = 4,
};

extern "C" {

[[nodiscard]] Range tdesktop_editor_trim_initial(Limits limits, Range range);
[[nodiscard]] Range tdesktop_editor_trim_set(Limits limits, Range range);
[[nodiscard]] Range tdesktop_editor_trim_drag(
	Limits limits,
	Range range,
	Drag drag,
	std::int64_t at);
[[nodiscard]] bool tdesktop_editor_trim_drag_clamped(
	Limits limits,
	Range range,
	Drag drag,
	std::int64_t cover,
	bool forward);
[[nodiscard]] View tdesktop_editor_trim_view(
	std::int64_t duration,
	bool trimOnly,
	View requested);
[[nodiscard]] View tdesktop_editor_trim_zoom(
	Projection projection,
	bool trimOnly,
	double factor,
	std::int32_t offset);
[[nodiscard]] double tdesktop_editor_trim_scroll(
	Projection projection,
	double pixels);
[[nodiscard]] double tdesktop_editor_trim_reveal(
	std::int64_t duration,
	double zoom,
	Range range);
[[nodiscard]] std::int64_t tdesktop_editor_trim_time_at(
	Projection projection,
	std::int32_t offset);
[[nodiscard]] std::int32_t tdesktop_editor_trim_offset_at(
	Projection projection,
	std::int64_t time);

[[nodiscard]] double tdesktop_editor_trim_visible_span(
	std::int64_t duration,
	double zoom);
[[nodiscard]] std::int64_t tdesktop_editor_trim_visible_from(double from);
[[nodiscard]] std::int64_t tdesktop_editor_trim_visible_till(
	std::int64_t duration,
	View view);
[[nodiscard]] std::int32_t tdesktop_editor_trim_edge_overshoot(
	std::int32_t offset,
	std::int32_t width);
[[nodiscard]] double tdesktop_editor_trim_edge_pixels(
	std::int64_t elapsed,
	std::int32_t width,
	std::int32_t overshoot);
[[nodiscard]] bool tdesktop_editor_trim_selection_hidden(
	Projection projection,
	std::int64_t endpoint,
	bool left);
[[nodiscard]] Overview tdesktop_editor_trim_overview(
	Projection projection,
	std::int32_t origin,
	std::int32_t minWidth);

} // extern "C"
} // namespace Editor::TrimRust
