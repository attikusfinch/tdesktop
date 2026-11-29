/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace FileDownloadRust {

struct State;

enum class LocalAction : std::int32_t { Skip, Wait, Lookup, Bypass };
enum class CacheResult : std::int32_t { Miss, Resume, Complete, CompletePartial };
enum class PartAction : std::int32_t { Append, FillGap, Overwrite };

extern "C" {
State *tdesktop_file_download_new(bool autoLoading, bool localOnly);
void tdesktop_file_download_drop(State *state);
bool tdesktop_file_download_started(std::int64_t offset);
bool tdesktop_file_download_auto_loading(const State *state);
bool tdesktop_file_download_can_increase(
	std::int64_t loadSize, std::int64_t fullSize, std::int64_t size);
void tdesktop_file_download_set_auto_loading(State *state, bool autoLoading);
void tdesktop_file_download_permit_cloud(State *state);
bool tdesktop_file_download_local_only(const State *state);
bool tdesktop_file_download_loading_local(const State *state);
bool tdesktop_file_download_cache_missed(const State *state);
LocalAction tdesktop_file_download_local_action(const State *state, bool toCache);
bool tdesktop_file_download_wait_local(State *state, bool pending, bool finished);
CacheResult tdesktop_file_download_cache_result(
	State *state, std::int64_t size, bool partial, std::int64_t loadSize);
void tdesktop_file_download_loaded(State *state);
double tdesktop_file_download_progress(std::int64_t offset, std::int64_t loadSize);
bool tdesktop_file_download_open_for_stream(bool hasName, bool fileOnly, bool open);
bool tdesktop_file_download_write_cached_file(bool hasName, bool toCache);
bool tdesktop_file_download_store_cache(
	bool toCache, std::int64_t size, std::int64_t limit, bool hasKey);
bool tdesktop_file_download_partial(std::int64_t size, std::int64_t fullSize);
PartAction tdesktop_file_download_part(
	State *state, std::int64_t size, std::int64_t offset, std::int64_t count);
std::int64_t tdesktop_file_download_offset(const State *state, std::int64_t size);
bool tdesktop_file_download_complete(const State *state);
}

} // namespace FileDownloadRust
