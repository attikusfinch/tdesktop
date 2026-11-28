/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Api::ChatInviteBridge {

enum class Route : std::uint8_t { Confirm, Subscribe, Invalid };
enum class ChatRoute : std::uint8_t {
	Ignore,
	Open,
	ClearPeekAndOpen,
	SetPeekAndOpen,
};
enum class Badge : std::uint8_t { None, Verified, Scam, Fake };
enum class Status : std::uint8_t {
	Private,
	InviteMembers,
	Subscribers,
	Members,
	Channel,
	Group,
};
enum class Button : std::uint8_t { Request, Channel, Group };
enum class ImportError : std::uint8_t {
	Limit,
	GroupRequest,
	ChannelRequest,
	NoRoom,
	BadLink,
};
enum class JoinRoute : std::uint8_t { Updates, WebView, Invalid };
enum class CheckError : std::uint8_t { Ignore, Flood, BadLink };

extern "C" {

Route tdesktop_chat_invite_route(bool pricing, bool refill, bool form);
ChatRoute tdesktop_chat_invite_chat_route(bool already, bool channel);
bool tdesktop_chat_invite_is_channel(bool channel, bool megagroup);
Badge tdesktop_chat_invite_badge(bool verified, bool scam, bool fake);
Status tdesktop_chat_invite_status(
	bool peek,
	bool hasParticipants,
	std::int32_t participants,
	std::int32_t count,
	bool channel);
Button tdesktop_chat_invite_button(bool request, bool channel);
ImportError tdesktop_chat_invite_import_error(
	bool channelsLimit,
	bool requestSent,
	bool usersLimit,
	bool broadcast);
CheckError tdesktop_chat_invite_check_error(bool flood, std::int32_t code);
JoinRoute tdesktop_chat_invite_join_route(bool ok, bool webView);
bool tdesktop_chat_invite_open_guard(bool bot, bool show);
bool tdesktop_chat_invite_send_credits(bool success, bool already);

} // extern "C"
} // namespace Api::ChatInviteBridge
