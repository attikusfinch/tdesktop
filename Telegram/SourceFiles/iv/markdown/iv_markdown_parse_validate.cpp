/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/markdown/iv_markdown_parse_validate.h"

#include "iv/markdown/iv_markdown_parse_rust.h"

#include <utility>

namespace Iv::Markdown {
namespace {

extern "C" void CollectIvMarkdownValidatedSource(
		void *context,
		std::size_t prefixSize,
		const std::int32_t *lineStarts,
		std::size_t lineCount) {
	auto &source = *static_cast<ValidatedMarkdownSource*>(context);
	if (prefixSize) {
		source.normalized.remove(0, prefixSize);
	}
	source.lineStarts.assign(lineStarts, lineStarts + lineCount);
}

} // namespace

ParseResult Failure(QString sourceName, QString error) {
	auto result = ParseResult();
	result.document = EmptyDocument(std::move(sourceName));
	result.error = std::move(error);
	result.ok = false;
	return result;
}

MarkdownSourceValidationResult ValidationFailure(
		QString sourceName,
		QString error) {
	auto result = MarkdownSourceValidationResult();
	result.source.sourceName = std::move(sourceName);
	result.error = std::move(error);
	result.ok = false;
	return result;
}

MarkdownSourceValidationResult ValidateMarkdownSourceForIv(
		const QByteArray &source,
		ParseOptions options) {
	auto result = MarkdownSourceValidationResult();
	result.source.normalized = source;
	const auto error = Rust::tdesktop_iv_markdown_validate(
		reinterpret_cast<const std::uint8_t*>(source.constData()),
		source.size(),
		ParseLimitsForIv().maxSourceBytes,
		&result.source,
		&CollectIvMarkdownValidatedSource);
	switch (error) {
	case Rust::SourceError::TooLarge:
		return ValidationFailure(
			std::move(options.sourceName),
			u"source-too-large"_q);
	case Rust::SourceError::UnsupportedBom:
		return ValidationFailure(
			std::move(options.sourceName),
			u"source-unsupported-bom"_q);
	case Rust::SourceError::Binary:
		return ValidationFailure(
			std::move(options.sourceName),
			u"source-binary"_q);
	case Rust::SourceError::InvalidUtf8:
		return ValidationFailure(
			std::move(options.sourceName),
			u"source-invalid-utf8"_q);
	case Rust::SourceError::None:
		break;
	}
	result.source.decoded = QString::fromUtf8(
		result.source.normalized.constData(),
		result.source.normalized.size());
	result.source.sourceName = std::move(options.sourceName);
	return result;
}

} // namespace Iv::Markdown
