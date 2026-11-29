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
#include <cstring>

namespace InlineBots::Rust {

struct StorageState;

struct Utf16 {
	const std::uint16_t *data;
	std::size_t size;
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
	const void *entry;
	std::uint64_t total;
	std::uint64_t ready;
};

struct DownloadBot {
	std::uint64_t id;
	std::size_t count;
};

using WriteBytes = void (*)(void *, const std::uint8_t *, std::size_t);

using HashKey = std::uint64_t (*)(Utf16);
using ReadDownloadU32 = std::uint32_t (*)(void *);
using ReadDownloadGroup = std::uint64_t (*)(void *, std::uint32_t *);
using BeginDownloadGroup = bool (*)(void *, std::uint64_t, std::uint32_t);
using ReadDownloadEntry = void (*)(void *);

using WriteDownloadU32 = void (*)(void *, std::uint32_t);
using WriteDownloadGroup = void (*)(void *, std::uint64_t, std::uint32_t);
using WriteDownloadEntry = void (*)(void *, const void *);

extern "C" {

[[nodiscard]] StorageState *tdesktop_inline_storage_new();
[[nodiscard]] StorageState *tdesktop_inline_storage_deserialize(
	const std::uint8_t *data,
	std::size_t size,
	HashKey hashKey);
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
[[nodiscard]] bool tdesktop_inline_downloads_deserialize(
	void *context,
	ReadDownloadU32 readU32,
	ReadDownloadGroup readGroup,
	BeginDownloadGroup beginGroup,
	ReadDownloadEntry readEntry);
void tdesktop_inline_downloads_serialize(
	const DownloadBot *bots,
	std::size_t botCount,
	const Download *entries,
	std::size_t entryCount,
	void *context,
	WriteDownloadU32 writeU32,
	WriteDownloadGroup writeGroup,
	WriteDownloadEntry writeEntry);

} // extern "C"

inline Utf16 ToUtf16(const QString &text) {
	return {
		.data = text.isNull()
			? nullptr
			: reinterpret_cast<const std::uint16_t*>(text.constData()),
		.size = std::size_t(text.size()),
	};
}

inline QString FromUtf16(Utf16 text) {
	if (!text.data) {
		return QString();
	} else if (!text.size) {
		return u""_q;
	}
	auto result = QString(qsizetype(text.size), Qt::Uninitialized);
	std::memcpy(result.data(), text.data, text.size * sizeof(char16_t));
	return result;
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
