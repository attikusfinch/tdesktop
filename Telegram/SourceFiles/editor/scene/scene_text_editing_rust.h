/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::TextEditingRust {

enum class FinishAction : std::uint8_t {
	None,
	Update,
	Create,
	Remove,
	Restore,
};

extern "C" {

[[nodiscard]] bool tdesktop_editor_text_edit_use_size_ratio(double ratio);
[[nodiscard]] double tdesktop_editor_text_edit_prefs_font(
	double ratio,
	double width,
	double height);
[[nodiscard]] double tdesktop_editor_text_edit_prefs_ratio(
	double fontSize,
	double width,
	double height);
[[nodiscard]] std::int32_t tdesktop_editor_text_edit_min_width(
	double width,
	double height,
	std::int32_t padding,
	std::int32_t maximum);
[[nodiscard]] std::int32_t tdesktop_editor_text_edit_wrap_width(
	std::int32_t maximum,
	std::int32_t floor);
[[nodiscard]] bool tdesktop_editor_text_edit_width_changed(
	double current,
	std::int32_t target);
[[nodiscard]] std::int32_t tdesktop_editor_text_edit_width_floor(double ideal);
[[nodiscard]] std::int32_t tdesktop_editor_text_edit_proxy_width(
	double ideal,
	bool empty,
	std::int32_t placeholder,
	std::int32_t minimum,
	std::int32_t maximum);
[[nodiscard]] double tdesktop_editor_text_edit_min_shrink_font(
	double width,
	double height);
[[nodiscard]] bool tdesktop_editor_text_edit_can_shrink(
	double fontSize,
	double minimum);
[[nodiscard]] bool tdesktop_editor_text_edit_fits_height(
	double measured,
	double width,
	double height);
[[nodiscard]] double tdesktop_editor_text_edit_shrink_font(
	double fontSize,
	double minimum);
[[nodiscard]] bool tdesktop_editor_text_edit_apply_scale(double scale);
[[nodiscard]] double tdesktop_editor_text_edit_rotation(
	double rotation,
	bool flipped);
[[nodiscard]] bool tdesktop_editor_text_edit_focus_finish(
	bool focused,
	bool hasFinish,
	bool inPanel);
[[nodiscard]] bool tdesktop_editor_text_edit_current(
	std::int32_t captured,
	std::int32_t current);
[[nodiscard]] bool tdesktop_editor_text_edit_commit_on_focus_loss(bool empty);
[[nodiscard]] double tdesktop_editor_text_edit_session_font(
	double current,
	double fallback);
[[nodiscard]] FinishAction tdesktop_editor_text_edit_finish_action(
	bool save,
	bool empty,
	bool existing);
[[nodiscard]] double tdesktop_editor_text_edit_zoom(double zoom);
[[nodiscard]] std::int32_t tdesktop_editor_text_edit_item_width(
	std::int32_t contentWidth,
	double handleSize,
	double zoom);

} // extern "C"

} // namespace Editor::TextEditingRust
