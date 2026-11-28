/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Iv::Markdown::Structure {

struct Band {
	std::int32_t left;
	std::int32_t width;
	std::int32_t logicalWidth;
};

struct QuoteAnalysis {
	std::int32_t overhead;
	std::int32_t childWidth;
	std::int32_t childDepth;
};

struct QuoteBand {
	std::int32_t left;
	std::int32_t width;
	std::int32_t childWidth;
	std::int32_t childLogicalWidth;
	std::int32_t availableWidth;
	std::int32_t childLeft;
	std::int32_t childDepth;
};

struct PullquoteChild {
	std::int32_t textWidth;
	std::int32_t naturalWidth;
	std::int32_t overrideWidth;
	std::uint8_t canTighten;
	std::uint8_t hasOverride;
};

struct PullquoteFrame {
	std::int32_t left;
	std::int32_t width;
	std::int32_t childLeft;
	std::int32_t childWidth;
	std::int32_t centeredShift;
};

struct BaselineNode {
	const void *block;
	std::size_t childCount;
	std::int32_t height;
	std::int32_t top;
	std::int32_t baseline;
	std::uint8_t fromChildren;
};

extern "C" {

Band iv_article_structure_band(
	std::int32_t left,
	std::int32_t width,
	std::int32_t logicalWidth,
	std::int32_t paddingLeft,
	std::int32_t paddingRight) noexcept;

QuoteAnalysis iv_article_structure_quote_analysis(
	std::int32_t width,
	std::int32_t visualDepth,
	std::int32_t quoteDepth,
	std::int32_t indent,
	std::int32_t padding,
	std::int32_t reserve,
	std::int32_t maxWidth,
	std::uint8_t pullquote) noexcept;

QuoteBand iv_article_structure_quote_band(
	std::int32_t left,
	std::int32_t width,
	std::int32_t logicalWidth,
	std::int32_t visualDepth,
	std::int32_t quoteDepth,
	std::int32_t indent,
	std::int32_t paddingLeft,
	std::int32_t paddingRight,
	std::int32_t reserve,
	std::int32_t maxWidth,
	std::uint8_t pullquote) noexcept;

PullquoteFrame iv_article_structure_pullquote(
	const QuoteBand *band,
	std::int32_t paddingLeft,
	std::int32_t paddingRight,
	std::int32_t reserve,
	const PullquoteChild *children,
	std::size_t count) noexcept;

std::int32_t iv_article_structure_baseline(
	BaselineNode root,
	BaselineNode (*child)(const void *, std::size_t) noexcept,
	std::int32_t ascent,
	std::uint8_t childrenOnly) noexcept;

} // extern "C"

} // namespace Iv::Markdown::Structure
