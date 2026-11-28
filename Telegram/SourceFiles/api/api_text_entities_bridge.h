/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Api::MessageEntitiesBridge {

enum class Kind : std::uint8_t {
	Ignore,
	Mention,
	Hashtag,
	BotCommand,
	Url,
	Email,
	Bold,
	Italic,
	Code,
	Phone,
	Cashtag,
	Underline,
	StrikeOut,
	BankCard,
	TonAddress,
	Spoiler,
	Pre,
	CustomUrl,
	MentionName,
	InputMentionName,
	CustomEmoji,
	Blockquote,
	FormattedDate,
};

enum class MentionInput : std::uint8_t { FromMessage, Self, Loaded, Fields };

extern "C" {
Kind td_message_entity_from(Kind kind, bool hasSession);
Kind td_message_entity_to(Kind kind, std::int32_t length, bool skipLocal);
bool td_message_entity_keep_url(bool internal);
bool td_message_entity_use_external_url(bool externalEmpty);
bool td_message_entity_valid_mention(std::uint64_t userId, std::uint64_t selfId,
	std::uint64_t sessionId);
MentionInput td_message_entity_mention_input(bool hasMessage, bool self, bool loaded);
bool td_message_entity_keep_emoji(std::uint64_t id);
bool td_message_entity_keep_date(std::int32_t date);
bool td_message_entity_collapsed(bool dataEmpty);
std::uint8_t td_message_entity_quote_marker(bool collapsed);
std::uint8_t td_message_entity_date_flags(std::uint8_t flags);
} // extern "C"

} // namespace Api::MessageEntitiesBridge
