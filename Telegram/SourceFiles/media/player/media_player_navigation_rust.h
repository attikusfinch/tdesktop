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

struct TgPlayerPlaylistMove {
	int unwrapped;
	int index;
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

TgPlayerShuffle *tdesktop_player_shuffle_new();
void tdesktop_player_shuffle_free(TgPlayerShuffle *state);
void tdesktop_player_shuffle_reset(
	TgPlayerShuffle *state,
	const std::int64_t *ids,
	std::size_t count);
void tdesktop_player_shuffle_replace_unplayed(
	TgPlayerShuffle *state,
	const std::int64_t *ids,
	std::size_t count);
void tdesktop_player_shuffle_append(
	TgPlayerShuffle *state,
	const std::int64_t *ids,
	std::size_t count);
void tdesktop_player_shuffle_remove(TgPlayerShuffle *state, std::int64_t id);
bool tdesktop_player_shuffle_matches(
	const TgPlayerShuffle *state,
	std::int64_t current);
bool tdesktop_player_shuffle_available(
	const TgPlayerShuffle *state,
	int delta,
	std::int64_t current);
bool tdesktop_player_shuffle_move(
	TgPlayerShuffle *state,
	std::int64_t current,
	int delta,
	bool repeatAll,
	int playlistSize,
	int (*draw)(int),
	std::int64_t *target);

} // extern "C"
