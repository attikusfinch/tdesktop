/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Data::DownloadHistory {

struct Record {
	std::uint64_t objectId;
	std::int64_t started;
	std::uint64_t peer;
	std::int64_t message;
	std::uint64_t accessHash;
	std::uint32_t size;
	std::int32_t type;
	const char16_t *path;
	std::size_t pathLength;
};

struct ResolveEntry {
	std::uint64_t peer;
	std::uint64_t accessHash;
	std::int32_t message;
};

using WriteBytes = void (*)(void*, const char*, std::size_t);
using ReadRecord = void (*)(void*, const Record*);
using ResolveMessage = void (*)(void*, const ResolveEntry*);

// Inputs and contexts are borrowed for each call. Callback data is valid
// until the callback returns. Discard all emitted records if read fails.
extern "C" {
void tdesktop_download_history_write(
	const Record *records,
	std::size_t count,
	void *context,
	WriteBytes write);
bool tdesktop_download_history_read(
	const char *bytes,
	std::size_t size,
	void *context,
	ReadRecord read);
bool tdesktop_download_history_valid_size(std::int64_t size);
std::int32_t tdesktop_download_history_batch_size(
	std::int32_t needed,
	std::int32_t sent);
void tdesktop_download_history_group(
	const ResolveEntry *entries,
	std::size_t count,
	void *context,
	ResolveMessage append);
// indices must have room for count entries. Matches are in source order.
std::size_t tdesktop_download_history_matches(
	const std::uintptr_t *items,
	std::size_t count,
	std::uintptr_t item,
	std::size_t *indices);
bool tdesktop_download_history_needs_generated(
	std::int32_t type,
	std::uint64_t expected,
	const std::uint64_t *document,
	const std::uint64_t *photo);
} // extern "C"

} // namespace Data::DownloadHistory
