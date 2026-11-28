/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Export::Output::HtmlPagesRust {

struct PageWindow {
	std::int32_t page;
	std::int32_t remaining;
	bool startsNextPage;
};

extern "C" {

PageWindow tg_export_html_page_window(std::int32_t written);

std::int32_t tg_export_html_link_page(
	const std::int32_t *lastIds,
	std::uint32_t count,
	std::int32_t messageId);

std::uint32_t tg_export_html_page_filename(
	std::int32_t page,
	char (*output)[24]);

} // extern "C"
} // namespace Export::Output::HtmlPagesRust
