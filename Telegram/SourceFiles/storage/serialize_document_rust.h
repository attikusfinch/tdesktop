/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Serialize::DocumentCodec {

enum class Field : std::int32_t {
	Id,
	Access,
	Date,
	FileReference,
	VersionTag,
	Version,
	Name,
	Mime,
	Dc,
	Size,
	Width,
	Height,
	Type,
	Alt,
	SetType,
	Duration,
	OldDuration,
	Premium,
	TextColor,
	Thumbnail,
	ThumbnailSize,
	VideoThumbnail,
	VideoThumbnailSize,
	InlinePath,
	InlineBytes,
};

enum class StickerAttribute : std::int32_t {
	Corrupt,
	None,
	Empty,
	Id,
	Masks,
	Emoji,
};

// Qt performs each field operation on the caller's stream in place.
using ReadField = std::int64_t (*)(void *, Field);
using WriteField = std::int32_t (*)(void *, Field, std::int32_t);

extern "C" StickerAttribute tdesktop_storage_document_read(
	void *context,
	ReadField read,
	std::int32_t appVersion,
	std::int32_t stickerType,
	std::int32_t hasSetInfo,
	std::int32_t specialSet,
	std::int64_t *duration);
extern "C" std::int32_t tdesktop_storage_document_write_or_size(
	void *context,
	WriteField transfer,
	std::int32_t sizing,
	std::int32_t hasSticker,
	std::int32_t isStickerType,
	std::int32_t isEmoji,
	std::int32_t isMasks,
	std::int32_t hasSetId);

} // namespace Serialize::DocumentCodec
