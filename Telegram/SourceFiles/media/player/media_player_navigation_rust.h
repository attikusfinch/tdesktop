/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

extern "C" {

struct TgPlayerShuffle;

struct TgPlayerPageId {
	std::int64_t id;
	bool currentPeer;
};

enum class TgPlayerPlaylistRefresh : int {
	Keep,
	Reload,
	CheckDistance,
};

enum class TgPlayerPlaylistViewer : int {
	Merged,
	Scheduled,
	SavedMusic,
};

enum class TgPlayerPlaylistModeChange : int {
	Refresh,
	ValidateShuffle,
	ClearShuffle,
	Keep,
};

TgPlayerPlaylistRefresh tdesktop_player_playlist_refresh(
	bool hasKey,
	bool hasSlice,
	bool matchesRequest,
	bool sliceMatchesRequest);
bool tdesktop_player_playlist_distance_valid(int distance);
TgPlayerPlaylistViewer tdesktop_player_playlist_viewer(
	std::int64_t topic,
	std::int64_t scheduledTopic,
	std::int64_t savedMusicTopic);
std::int64_t tdesktop_player_playlist_opposite_anchor(
	bool atStart,
	bool migrated,
	std::int64_t serverMaxId);
TgPlayerPlaylistModeChange tdesktop_player_playlist_mode_change(
	bool repeatChanged,
	int mode);

bool tdesktop_player_playlist_same_domain(
	const void *left,
	const void *right,
	bool (*equal)(const void *, const void *, int));
std::int64_t tdesktop_player_playlist_universal_id(
	std::int64_t id,
	bool currentPeer,
	std::int64_t serverMaxId);
std::int64_t tdesktop_player_playlist_key_topic(
	const void *item,
	const void *data,
	bool (*matches)(const void *, int),
	std::int64_t (*readTopic)(const void *),
	std::int64_t scheduledTopic,
	std::int64_t savedMusicTopic);
bool tdesktop_player_playlist_other_valid(
	bool hasKey,
	bool hasSlice,
	bool matchesRequest);
bool tdesktop_player_playlist_has_opposite_edge(
	const void *slice,
	bool (*atEdge)(const void *, bool));

bool tdesktop_player_repeat_all(int mode);
bool tdesktop_player_repeat_current(int mode);
bool tdesktop_player_order_shuffle(int mode);
bool tdesktop_player_order_reverse(int mode);
bool tdesktop_player_autoplay_advance(
	bool disabled,
	const void *context,
	bool (*advance)(const void *));

struct TgPlayerPlaylistMove {
	int unwrapped;
	int index;
};

enum class TgPlayerShuffleRecenter : int {
	Keep,
	Restart,
	Reload,
};

struct TgPlayerShuffleLoad {
	std::int64_t anchor;
	bool readScheduled;
};

TgPlayerPlaylistMove tdesktop_player_playlist_move(
	int index,
	int delta,
	bool reverse,
	int completeSize);
int tdesktop_player_playlist_fallback(
	int unwrapped,
	int size,
	bool atStart,
	bool atEnd);
bool tdesktop_player_playlist_moves_toward_start(int delta, bool reverse);
bool tdesktop_player_playlist_available(
	int index,
	int size,
	int delta,
	bool reverse);

int tdesktop_player_playlist_opposite_edge(bool atStart, bool atEnd);

TgPlayerShuffle *tdesktop_player_shuffle_new();
void tdesktop_player_shuffle_free(TgPlayerShuffle *state);
void tdesktop_player_shuffle_clear(TgPlayerShuffle *state);
TgPlayerShuffleRecenter tdesktop_player_shuffle_recenter(
	TgPlayerShuffle *state,
	std::int64_t current);
TgPlayerShuffleLoad tdesktop_player_shuffle_plan_load(
	const TgPlayerShuffle *state,
	bool scheduled,
	int scheduledCount,
	std::int64_t serverMaxId);
void tdesktop_player_shuffle_load_scheduled(
	TgPlayerShuffle *state,
	const std::int64_t *ids,
	std::size_t count);
bool tdesktop_player_shuffle_append_page(
	TgPlayerShuffle *state,
	const TgPlayerPageId *ids,
	std::size_t count,
	std::int64_t serverMaxId,
	bool atStart);
void tdesktop_player_shuffle_remove(TgPlayerShuffle *state, std::int64_t id);
bool tdesktop_player_shuffle_available(
	const TgPlayerShuffle *state,
	int delta,
	std::int64_t current);
bool tdesktop_player_shuffle_move(
	TgPlayerShuffle *state,
	std::int64_t current,
	int delta,
	bool repeatAll,
	int (*draw)(int),
	std::int64_t *target);

} // extern "C"
