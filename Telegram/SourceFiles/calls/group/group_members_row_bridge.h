/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Calls::Group::MembersRowBridge {

enum class Status : std::uint8_t { Standard, About, MutedByMe, NotJoined };
enum class Caption : std::uint8_t { Active, RaisedHand, Inactive };

inline constexpr std::uint8_t kActive = 1;
inline constexpr std::uint8_t kMuted = 2;
inline constexpr std::uint8_t kRaisedHand = 4;
inline constexpr std::uint8_t kInvited = 8;
inline constexpr std::uint8_t kCalling = 16;
inline constexpr std::uint8_t kNotJoined = 32;

extern "C" {
bool tdesktop_group_members_row_audio(
	bool primary,
	bool hasPrimaryAudio,
	bool additional,
	bool hasAdditionalAudio);
std::uint8_t tdesktop_group_members_row_participant(
	bool muted,
	bool sounding,
	bool canSelfUnmute);
std::uint8_t tdesktop_group_members_row_blocked(bool raisedHand);
std::uint8_t tdesktop_group_members_row_indication(std::uint8_t state);
bool tdesktop_group_members_row_speaker(
	bool speaking,
	bool mutedByMe,
	std::uint8_t state);
Status tdesktop_group_members_row_status(
	std::uint8_t state,
	bool speaking,
	bool raisedHandStatus,
	bool mutedByMe,
	bool hasAbout,
	bool video);
Caption tdesktop_group_members_row_caption(bool speaking, bool raisedHandStatus);
bool tdesktop_group_members_row_action_unavailable(std::uint8_t state);
bool tdesktop_group_members_row_status_icon_visible(bool hasIcon, bool speaking);
double tdesktop_group_members_row_blob_enter(
	double enter,
	std::int64_t now,
	std::int64_t lastTime,
	std::int64_t lastSounding,
	std::int64_t keptFor,
	std::int64_t duration);
}

} // namespace Calls::Group::MembersRowBridge
