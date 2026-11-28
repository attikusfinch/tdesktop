/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace MessageFieldBridge {

enum Character : std::uint8_t {
	Letter = 1,
	Word = 2,
	Space = 4,
	LinkEnd = 8,
	AlmostLinkEnd = 16,
	Sendable = 32,
};

struct Span {
	int start;
	int length;
};

struct Domain {
	int start;
	int end;
	bool valid;
	bool email;
};

struct Tag {
	Span span;
	bool transparent;
};

extern "C" {
using Classify = std::uint8_t(std::uint16_t);
Span td_message_field_inline(
	const std::uint16_t *, int size, int firstTag, Classify *);
int td_message_field_autocomplete(
	const std::uint16_t *, int cursor, bool atStart,
	bool mentions, bool hashtags, bool commands, Classify *);
bool td_message_field_has_send_text(
	const std::uint16_t *, int size, Classify *);
bool td_message_field_prevent_inline(const std::uint16_t *, int size);
int td_message_field_link_delay(int length, int lastLength);

using FindDomain = Domain(void *, int offset, int matchOffset);
using ReadTag = Tag(void *, int index);
using EmitLink = void(void *, Span, int tagIndex);
void td_message_field_links(
	const std::uint16_t *, int size, void *,
	int tags, int markdownTags, int finalOffset, Classify *,
	FindDomain *, ReadTag *, ReadTag *readMarkdown, EmitLink *);

using EqualLink = bool(void *, int index);
bool td_message_field_links_changed(
	int count, int currentCount, void *, EqualLink *);

using EmojiLength = int(void *, int offset);
int td_message_field_edit_offset(
	int size, int requested, bool isEnd, void *, EmojiLength *);
} // extern "C"

} // namespace MessageFieldBridge
