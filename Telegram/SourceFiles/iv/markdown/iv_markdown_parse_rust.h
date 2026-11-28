/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Iv::Markdown::Rust {

enum class SourceError : std::int32_t {
	None,
	TooLarge,
	UnsupportedBom,
	Binary,
	InvalidUtf8,
};

enum class SemanticKind : std::int32_t {
	Heading,
	Definition,
	Reference,
	Fragment,
	ExistingAnchor,
};

enum class SemanticAction : std::int32_t {
	Heading,
	DuplicateHeading,
	Definition,
	DuplicateDefinition,
	MissingDefinitionLabel,
	Reference,
	MissingReferenceLabel,
	UnresolvedReference,
	UnresolvedFragment,
};

struct SemanticInput {
	const std::uint16_t *key;
	std::size_t keySize;
	SemanticKind kind;
};

extern "C" {

using SourceOutput = void(
	void *context,
	std::size_t prefixSize,
	const std::int32_t *lineStarts,
	std::size_t lineCount);

using SemanticOutput = void(
	void *context,
	std::size_t index,
	SemanticAction action,
	std::int32_t value);

SourceError tdesktop_iv_markdown_validate(
	const std::uint8_t *bytes,
	std::size_t size,
	std::size_t maxSize,
	void *context,
	SourceOutput *output);

void tdesktop_iv_markdown_finalize_semantics(
	const SemanticInput *entries,
	std::size_t count,
	void *context,
	SemanticOutput *output);

} // extern "C"
} // namespace Iv::Markdown::Rust
