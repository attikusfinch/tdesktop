/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Data::GroupCallParticipantsBridge {

enum class Action : std::uint8_t { Skip, Apply, Wait };

struct PageSizes {
	std::size_t ssrcs, peers;
	bool takeAllSsrcs, takeAllPeers;
};

struct ParticipantState {
	std::int32_t lastActive, volume;
	bool applyVolumeFromMin, mutedByMe, onlyMinLoaded;
	bool sounding, speaking, additionalSounding, additionalSpeaking;
};

struct ParticipantFields {
	std::int32_t lastActive, volume;
	bool hasLastActive, minimal, volumeByAdmin, mutedByMe;
	bool muted, canSelfUnmute;
};

struct ParticipantMerge {
	ParticipantState state;
	bool canSelfUnmute;
};

struct SoundStatus {
	bool sounding, speaking;
};

struct ActiveStatus {
	std::int64_t finishes;
	std::int32_t lastActive;
	bool apply;
};

extern "C" {
bool tdesktop_group_call_page_needed(bool saved, bool pending, bool loaded);
bool tdesktop_group_call_extend_reload(
	std::ptrdiff_t received, int serverCount, std::size_t current);
PageSizes tdesktop_group_call_unknown_page(
	std::size_t ssrcs, std::size_t peers, std::size_t limit);
int tdesktop_group_call_full_count(int local, int server, bool loaded, bool hidden);
int tdesktop_group_call_count_after_update(int count, bool left, bool joined);
int tdesktop_group_call_normalize_version(int version);
Action tdesktop_group_call_dispatch(
	int current, int version, bool applying, bool call, bool incremented);
Action tdesktop_group_call_queue_head(
	int current, int version, bool incremented, bool initial);
bool tdesktop_group_call_reload_stale(std::int64_t now, std::int64_t last);
ParticipantMerge tdesktop_group_call_merge_participant(
	ParticipantFields fields, ParticipantState previous, bool existing);
SoundStatus tdesktop_group_call_sound_status(
	std::int64_t anything, std::int64_t voice, std::int64_t now,
	std::int64_t keep, bool canSelfUnmute);
ActiveStatus tdesktop_group_call_active_status(
	std::int64_t anything, std::int64_t now, std::int32_t unixNow,
	std::int32_t previous);
std::size_t tdesktop_group_call_stale_ids(
	const std::uint64_t *access, std::size_t accessCount,
	const std::uint64_t *existing, std::size_t existingCount,
	std::uint64_t *stale);
std::int64_t tdesktop_group_call_expired_active(
	const std::int64_t *deadlines, std::size_t count, std::int64_t now,
	std::uint8_t *expired);
bool tdesktop_group_call_cap_active(
	std::int64_t *deadlines, std::size_t count, std::int64_t latest);
}

} // namespace Data::GroupCallParticipantsBridge
