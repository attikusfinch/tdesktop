/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace ChatHelpers::EmojiKeywordsRust {

struct Dictionary;

// A null pointer with zero length represents a null QString.
struct Text {
	const char16_t *data;
	std::size_t size;
};

struct Entry {
	std::uintptr_t emoji;
	Text text;
};

struct Change {
	Text key;
	const Entry *entries;
	std::size_t count;
	std::uint8_t remove;
};

struct Locale {
	const Dictionary *dictionary;
	std::uint8_t skip;
};

struct Match {
	std::uintptr_t emoji;
	Text label;
	Text replacement;
};

using CacheSink = void(*)(
	const void *, std::int32_t, const Change *, std::size_t) noexcept;
using MatchSink = void(*)(void *, const Match *, std::size_t) noexcept;

// All slices and callback data are borrowed for the duration of the call.
extern "C" {
Dictionary *td_emoji_keywords_new();
Dictionary *td_emoji_keywords_clone(const Dictionary *dictionary);
void td_emoji_keywords_free(Dictionary *dictionary);
std::int32_t td_emoji_keywords_version(const Dictionary *dictionary);
void td_emoji_keywords_reset_version(Dictionary *dictionary);
std::size_t td_emoji_keywords_max_length(const Dictionary *dictionary);
void td_emoji_keywords_apply(
	Dictionary *dictionary,
	std::int32_t version,
	const Change *changes,
	std::size_t count);
void td_emoji_keywords_snapshot(
	const Dictionary *dictionary,
	const void *context,
	CacheSink sink);
void td_emoji_keywords_query(
	const Locale *locales,
	std::size_t localeCount,
	Text query,
	std::uint8_t exact,
	const Match *suggestions,
	std::size_t suggestionCount,
	void *context,
	MatchSink sink);
void td_emoji_keywords_rank(
	const std::uintptr_t *matches,
	std::size_t matchCount,
	const std::uintptr_t *recent,
	std::size_t recentCount,
	std::size_t *order);
} // extern "C"

} // namespace ChatHelpers::EmojiKeywordsRust
