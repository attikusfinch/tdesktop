/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace ChatHelpers::EmojiInteractionsBridge {

struct Single {
	std::int32_t index;
	double time;
};

extern "C" {
std::int32_t tdesktop_emoji_interactions_choice_count(
	std::int32_t count, bool hasLast);
std::int32_t tdesktop_emoji_interactions_incoming_index(
	std::int32_t wireIndex,
	std::int32_t count,
	std::int64_t at,
	bool hasLast,
	std::int64_t lastAt);
bool tdesktop_emoji_interactions_stale(
	std::int64_t scheduled, std::int64_t started, std::int64_t now);
std::int64_t tdesktop_emoji_interactions_play_at(
	std::int64_t lastStarted, std::int64_t now);
bool tdesktop_emoji_interactions_expired_incoming(
	std::int64_t started, std::int64_t now);
std::int64_t tdesktop_emoji_interactions_batch_end(std::int64_t firstStarted);
bool tdesktop_emoji_interactions_in_batch(
	std::int64_t started, std::int64_t end);
Single tdesktop_emoji_interactions_batch_entry(
	std::int32_t index, std::int64_t started, std::int64_t firstStarted);
std::int64_t tdesktop_emoji_interactions_delay(
	std::int64_t next, std::int64_t now, bool hasSeen, bool hasSent);
std::int64_t tdesktop_emoji_interactions_seen_delay();
std::int64_t tdesktop_emoji_interactions_sent_delay();
bool tdesktop_emoji_interactions_seen_expired(
	std::int64_t sent, std::int64_t now);
bool tdesktop_emoji_interactions_seen_repeated(
	std::int64_t sent, std::int64_t now);
bool tdesktop_emoji_interactions_sent_expired(
	std::int64_t done, std::int64_t now);
std::int32_t tdesktop_emoji_interactions_json_version();
bool tdesktop_emoji_interactions_valid_index(std::int32_t index);
bool tdesktop_emoji_interactions_valid_time(
	double time, bool hasLast, double last);
} // extern "C"

} // namespace ChatHelpers::EmojiInteractionsBridge
