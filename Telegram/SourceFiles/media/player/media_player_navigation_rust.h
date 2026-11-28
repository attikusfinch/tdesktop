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
