/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QByteArray>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Export::Output::HtmlRust {

struct Bytes {
	const char *data = nullptr;
	std::size_t size = 0;

	Bytes() = default;
	Bytes(std::string_view value) : data(value.data()), size(value.size()) {
	}
	Bytes(const char *value) : Bytes(std::string_view(value)) {
	}
	Bytes(const QByteArray &value)
	: data(value.constData()), size(std::size_t(value.size())) {
	}
};

enum class Target : std::uint32_t {
	Trusted = 0,
	Plain = 1,
	Text = 2,
	TextTail = 3,
	ScriptTail = 4,
};

// Prefix, afterTarget and suffix are trusted markup. Text is plain bytes.
struct Part {
	Bytes text;
	Bytes prefix;
	Bytes target;
	Bytes afterTarget;
	Bytes suffix;
	Target targetType = Target::Trusted;
};

struct Attribute {
	Bytes name;
	Bytes value;
};

using Write = void (*)(void *, const char *, std::size_t);

// All buffers are borrowed for the duration of the call. The sink consumes
// the output synchronously and owns any storage needed after it returns.
extern "C" {

void tg_export_html_escape(
	Bytes value, bool linkify, void *context, Write write);
void tg_export_html_list(
	const Bytes *values, std::size_t count, void *context, Write write);
void tg_export_html_text(
	const Part *parts, std::size_t count, void *context, Write write);

void tg_export_html_open_tag(
	Bytes name,
	const Attribute *attributes,
	std::size_t count,
	std::size_t indent,
	bool block,
	bool empty,
	void *context,
	Write write);

} // extern "C"
} // namespace Export::Output::HtmlRust
