/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Storage::StreamedFileDownloadRust {

struct State;

extern "C" {
State *tg_streamed_file_download_new(std::int64_t size, std::int64_t partSize);
void tg_streamed_file_download_drop(State *state);
std::int64_t tg_streamed_file_download_next_offset(State *state);
void tg_streamed_file_download_requested(State *state);
bool tg_streamed_file_download_is_saved(const State *state, std::int64_t offset);
bool tg_streamed_file_download_mark_saved(State *state, std::int64_t offset);
bool tg_streamed_file_download_complete(const State *state);
void tg_streamed_file_download_cancel(State *state);
}

} // namespace Storage::StreamedFileDownloadRust
