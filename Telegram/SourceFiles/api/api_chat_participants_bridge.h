/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::ChatParticipantsBridge {

struct Role {
	std::uint8_t kind;
	std::uint8_t editable;
};

struct Row {
	std::uint64_t peerId;
	std::uint64_t userId;
	std::uint8_t kind;
	std::uint8_t isUser;
	std::uint8_t hasRank;
	std::uint8_t hasAdminRights;
	std::uint8_t hasRestrictions;
};

struct Recent {
	std::uint8_t creator;
	std::uint8_t append;
	std::uint8_t cacheAdmin;
	std::uint8_t cacheRestricted;
	std::uint8_t storeRank;
};

struct Admin {
	std::uint64_t userId;
	std::size_t rankSource;
};

struct AdminPlan {
	std::size_t count;
	std::size_t creatorSource;
	std::uint8_t empty;
};

enum Action : std::uint8_t {
	Skip = 0,
	Remove = 1,
	Add = 2,
};

enum BotState : std::uint8_t {
	BotFound = 1,
	NeedBotInfo = 2,
	KeyboardFound = 4,
	InsertCurrentBot = 8,
};

enum RecentBotAction : std::uint8_t {
	InsertBot = 1,
	MarkHasBots = 2,
};

extern "C" {
Role tdesktop_chat_participants_role(
	std::uint8_t kind, bool canEdit, bool blocksView);
std::int32_t tdesktop_chat_participants_date(
	std::uint8_t kind, std::uint8_t requested, std::int32_t date);
std::uint8_t tdesktop_chat_participants_creator(
	std::uint8_t kind, bool isUser, bool hasRank);
std::uint8_t tdesktop_chat_participants_refresh(
	std::uint8_t kind, bool isUser);
bool tdesktop_chat_participants_apply_recent(
	std::size_t cached, std::size_t received);
void tdesktop_chat_participants_recent(
	const Row *rows, std::size_t count, Recent *output);
std::uint8_t tdesktop_chat_participants_recent_bot(bool isBot, bool noBots);
std::uint8_t tdesktop_chat_participants_bot(
	std::uint8_t state, bool isBot, bool needsInfo, bool keyboardMatches);
AdminPlan tdesktop_chat_participants_admins(
	const Row *rows,
	std::size_t count,
	const std::uint64_t *old,
	std::size_t oldCount,
	Admin *additions,
	std::uint8_t *removals);
} // extern "C"

} // namespace Api::ChatParticipantsBridge
