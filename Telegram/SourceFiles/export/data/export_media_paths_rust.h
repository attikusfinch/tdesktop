/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QString>
#include <QtCore/QStringView>
#include <cstdint>

namespace Export::MediaPaths {

enum class Name : std::uint32_t {
	Supplied,
	Photo,
	Story,
	Voice,
	Video,
	File,
	Contact,
};

enum class Folder : std::uint32_t {
	Video,
	Animation,
	Sticker,
	Voice,
	RoundVideo,
	File,
};

enum DocumentFlags : std::uint32_t {
	NoFlags = 0,
	Video = 1,
	Animated = 2,
	Sticker = 4,
	Voice = 8,
	RoundVideo = 16,
	Supplied = 32,
};

struct DocumentPlan {
	Name name;
	Folder folder;
};

struct Text {
	const std::uint16_t *data;
	std::int64_t size;
};

extern "C" {

// The sink copies temporary UTF-16 code units before the call returns.
using Write = void (*)(void *, const std::uint16_t *, std::int64_t) noexcept;

DocumentPlan desktop_export_media_document_plan(std::uint32_t flags);

void desktop_export_media_indexed_name(
	Name name,
	std::int32_t index,
	Text date,
	Text extension,
	Write write,
	void *context);

void desktop_export_media_collision_name(
	Text path,
	std::int32_t attempt,
	std::uint8_t splitAtDot,
	Write write,
	void *context);

} // extern "C"

inline Text Borrow(QStringView value) {
	return {
		reinterpret_cast<const std::uint16_t *>(value.data()),
		value.size(),
	};
}

inline void CopyResult(
		void *context,
		const std::uint16_t *data,
		std::int64_t size) noexcept {
	*static_cast<QString *>(context) = QString(
		reinterpret_cast<const QChar *>(data),
		qsizetype(size));
}

[[nodiscard]] inline QString IndexedName(
		Name name,
		int index,
		QStringView date = {},
		QStringView extension = {}) {
	auto result = QString();
	desktop_export_media_indexed_name(
		name,
		index,
		Borrow(date),
		Borrow(extension),
		CopyResult,
		&result);
	return result;
}

[[nodiscard]] inline QString CollisionName(
		QStringView path,
		int attempt,
		bool splitAtDot) {
	auto result = QString();
	desktop_export_media_collision_name(
		Borrow(path),
		attempt,
		splitAtDot,
		CopyResult,
		&result);
	return result;
}

} // namespace Export::MediaPaths
