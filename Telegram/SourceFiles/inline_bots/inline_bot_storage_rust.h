/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <cstddef>
#include <cstdint>

namespace InlineBots::Rust {

struct StorageState;

struct Utf16 {
	const std::uint16_t *data;
	std::size_t size;
};

struct StorageEntry {
	std::uint64_t hash;
	Utf16 key;
	Utf16 value;
};

enum class StorageChange : std::uint8_t {
	Unchanged,
	Rejected,
	Changed,
	Emptied,
};

struct Progress {
	std::uint64_t total;
	std::uint64_t ready;
	bool loading;
	bool persist;
};

struct Download {
	Utf16 url;
	Utf16 path;
	std::uint64_t total;
	std::uint64_t ready;
};

struct DownloadBot {
	std::uint64_t id;
	std::size_t count;
};

using WriteBytes = void (*)(void *, const std::uint8_t *, std::size_t);

extern "C" {

StorageState *tdesktop_inline_storage_load(
	const StorageEntry *entries,
	std::size_t count);
void tdesktop_inline_storage_drop(StorageState *state);
[[nodiscard]] StorageChange tdesktop_inline_storage_write(
	StorageState *state,
	std::uint64_t hash,
	Utf16 key,
	const Utf16 *value);
[[nodiscard]] bool tdesktop_inline_storage_read(
	const StorageState *state,
	std::uint64_t hash,
	Utf16 key,
	Utf16 *value);
void tdesktop_inline_storage_serialize(
	const StorageState *state,
	void *context,
	WriteBytes write);
[[nodiscard]] Progress tdesktop_inline_download_progress(
	std::uint64_t currentTotal,
	std::uint64_t currentReady,
	std::uint64_t previousTotal,
	std::uint64_t previousReady,
	std::uint64_t total,
	std::uint64_t ready,
	bool loading);
void tdesktop_inline_downloads_serialize(
	const DownloadBot *bots,
	std::size_t botCount,
	const Download *entries,
	std::size_t entryCount,
	void *context,
	WriteBytes write);

} // extern "C"

inline Utf16 ToUtf16(const QString &text) {
	return {
		.data = text.isNull()
			? nullptr
			: reinterpret_cast<const std::uint16_t*>(text.constData()),
		.size = std::size_t(text.size()),
	};
}

inline void SaveBytes(
		void *context,
		const std::uint8_t *data,
		std::size_t size) {
	*static_cast<QByteArray*>(context) = QByteArray(
		reinterpret_cast<const char*>(data),
		qsizetype(size));
}

} // namespace InlineBots::Rust
