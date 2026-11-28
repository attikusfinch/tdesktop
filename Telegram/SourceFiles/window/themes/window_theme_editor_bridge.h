/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Window::Theme::PaletteEditorBridge {

extern "C" {

// Callbacks run synchronously and borrow their buffers only during the call.
// Colorize writes exactly size bytes to output.
using Emit = void (*)(void *context, const char *data, std::size_t size);
using Colorize = void (*)(
	const void *context,
	const char *value,
	std::size_t size,
	char *output);

bool td_theme_palette_editor_replace(
	const char *content,
	std::size_t size,
	const char *name,
	std::size_t nameSize,
	const char *value,
	std::size_t valueSize,
	void *context,
	Emit emit);
bool td_theme_palette_editor_colorize(
	char *content,
	std::size_t size,
	const void *context,
	Colorize colorize);
bool td_theme_palette_editor_read_color(
	const char *data,
	std::size_t size,
	std::uint8_t *rgba);
std::size_t td_theme_palette_editor_write_color(
	const std::uint8_t *rgba,
	char *output);

} // extern "C"
} // namespace Window::Theme::PaletteEditorBridge
