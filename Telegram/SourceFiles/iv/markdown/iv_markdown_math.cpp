/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/markdown/iv_markdown_math.h"

#include <QtCore/QString>

#include <cstddef>
#include <cstdint>
#include <utility>

namespace Iv::Markdown {
namespace Rust {

struct MathRange {
	std::int32_t available;
	std::int32_t startLine;
	std::int32_t startColumn;
	std::int32_t endLine;
	std::int32_t endColumn;
	std::int32_t startOffset;
	std::int32_t endOffset;
};

enum class MathScanError : std::int32_t {
	None,
	FormulaTooLarge,
	TooManyFormulas,
};

extern "C" {

using LineOutput = void(*)(void*, const std::int32_t*, std::size_t);
using FormulaOutput = void(*)(
	void*,
	std::int32_t,
	const std::uint8_t*,
	std::size_t,
	const MathRange*,
	std::size_t);

void tdesktop_iv_markdown_line_starts(
	const std::uint8_t *source,
	std::int32_t size,
	void *context,
	LineOutput output);
MathRange tdesktop_iv_markdown_range_columns(
	const std::int32_t *lineStarts,
	std::size_t lineCount,
	std::int32_t sourceSize,
	std::int32_t startLine,
	std::int32_t startColumn,
	std::int32_t endLine,
	std::int32_t endColumn);
MathRange tdesktop_iv_markdown_range_offsets(
	const std::int32_t *lineStarts,
	std::size_t lineCount,
	std::int32_t sourceSize,
	std::int32_t startOffset,
	std::int32_t endOffset);
MathScanError tdesktop_iv_markdown_extract_math(
	const std::uint8_t *source,
	std::int32_t size,
	const std::uint8_t *mask,
	std::size_t maskCount,
	const std::int32_t *lineStarts,
	std::size_t lineCount,
	const MathRange *blocks,
	std::size_t blockCount,
	std::int32_t maxFormulaBytes,
	std::int32_t maxFormulaCount,
	void *context,
	FormulaOutput output);

} // extern "C"
} // namespace Rust
namespace {

[[nodiscard]] bool SetError(QString *error, QString value) {
	if (error) {
		*error = std::move(value);
	}
	return false;
}

[[nodiscard]] Rust::MathRange ToRust(const SourceRange &range) {
	return {
		range.available,
		range.startLine,
		range.startColumn,
		range.endLine,
		range.endColumn,
		range.startOffset,
		range.endOffset,
	};
}

[[nodiscard]] SourceRange FromRust(const Rust::MathRange &range) {
	return {
		range.available != 0,
		range.startLine,
		range.startColumn,
		range.endLine,
		range.endColumn,
		range.startOffset,
		range.endOffset,
	};
}

struct FormulaCollector {
	const std::vector<MathScanBlock> &blocks;
	std::vector<MathFormula> formulas;
};

extern "C" void CollectIvMarkdownLineStarts(
		void *context,
		const std::int32_t *starts,
		std::size_t count) {
	static_cast<std::vector<int>*>(context)->assign(starts, starts + count);
}

extern "C" void CollectIvMarkdownFormula(
		void *context,
		std::int32_t display,
		const std::uint8_t *tex,
		std::size_t texSize,
		const Rust::MathRange *range,
		std::size_t parent) {
	auto &collector = *static_cast<FormulaCollector*>(context);
	const auto &blocks = collector.blocks;
	collector.formulas.push_back(MathFormula{
		.index = static_cast<int>(collector.formulas.size()) + 1,
		.kind = display ? MathKind::Display : MathKind::Inline,
		.tex = QString::fromUtf8(
			texSize ? reinterpret_cast<const char*>(tex) : "",
			texSize),
		.range = FromRust(*range),
		.parentNodeKind = (parent < blocks.size())
			? blocks[parent].nodeKind
			: u"document"_q,
	});
}

} // namespace

std::vector<int> BuildLineStarts(const QByteArray &source) {
	auto result = std::vector<int>();
	Rust::tdesktop_iv_markdown_line_starts(
		reinterpret_cast<const std::uint8_t*>(source.constData()),
		static_cast<int>(source.size()),
		&result,
		&CollectIvMarkdownLineStarts);
	return result;
}

SourceRange RangeFromLineColumns(
		const std::vector<int> &lineStarts,
		int sourceSize,
		int startLine,
		int startColumn,
		int endLine,
		int endColumn) {
	return FromRust(Rust::tdesktop_iv_markdown_range_columns(
		lineStarts.data(),
		lineStarts.size(),
		sourceSize,
		startLine,
		startColumn,
		endLine,
		endColumn));
}

SourceRange RangeForOffsets(
		const std::vector<int> &lineStarts,
		int sourceSize,
		int startOffset,
		int endOffset) {
	return FromRust(Rust::tdesktop_iv_markdown_range_offsets(
		lineStarts.data(),
		lineStarts.size(),
		sourceSize,
		startOffset,
		endOffset));
}

bool ExtractMathRegions(
		const QByteArray &source,
		const std::vector<bool> &mask,
		const std::vector<int> &lineStarts,
		const std::vector<MathScanBlock> &blocks,
		int maxFormulaBytes,
		int maxFormulaCount,
		std::vector<MathFormula> *out,
		QString *error) {
	if (!out) {
		return SetError(error, u"invalid-output"_q);
	}
	const auto maskBytes = std::vector<std::uint8_t>(mask.begin(), mask.end());
	auto blockRanges = std::vector<Rust::MathRange>();
	blockRanges.reserve(blocks.size());
	for (const auto &block : blocks) {
		blockRanges.push_back(ToRust(block.range));
	}
	auto collector = FormulaCollector{ blocks, {} };
	const auto result = Rust::tdesktop_iv_markdown_extract_math(
		reinterpret_cast<const std::uint8_t*>(source.constData()),
		static_cast<int>(source.size()),
		maskBytes.data(),
		maskBytes.size(),
		lineStarts.data(),
		lineStarts.size(),
		blockRanges.data(),
		blockRanges.size(),
		maxFormulaBytes,
		maxFormulaCount,
		&collector,
		&CollectIvMarkdownFormula);
	switch (result) {
	case Rust::MathScanError::FormulaTooLarge:
		return SetError(error, u"formula-too-large"_q);
	case Rust::MathScanError::TooManyFormulas:
		return SetError(error, u"too-many-formulas"_q);
	case Rust::MathScanError::None:
		break;
	}
	*out = std::move(collector.formulas);
	if (error) {
		error->clear();
	}
	return true;
}

} // namespace Iv::Markdown
