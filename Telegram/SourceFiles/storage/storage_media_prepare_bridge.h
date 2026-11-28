/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "storage/storage_media_prepare.h"
#include "boxes/send_files_box_bridge.h"

#include <cstddef>
#include <cstdint>

namespace Storage::MediaPrepareBridge {

static_assert(int(MimeDataState::None) == 0);
static_assert(int(MimeDataState::Files) == 1);
static_assert(int(MimeDataState::FilesArchive) == 2);
static_assert(int(MimeDataState::PhotoFiles) == 4);
static_assert(int(MimeDataState::PhotoFilesArchive) == 5);
static_assert(int(MimeDataState::MediaFiles) == 6);
static_assert(int(MimeDataState::MediaFilesArchive) == 7);
static_assert(int(MimeDataState::Image) == 8);
static_assert(int(MimeDataState::Media) == 9);
static_assert(int(MimeDataState::Folder) == 10);

enum DragFile : unsigned {
	Invalid = 0,
	Directory = 1,
	Regular = 2,
	SmallImage = 4,
	MediaName = 8,
};

enum class ListAction {
	Directory,
	Empty,
	TooLarge,
	Prepare,
	Queue,
};

enum class DetailAction {
	Keep,
	ImageDimensions,
	AnimatedDimensions,
	Photo,
	Video,
	SilentVideo,
};

enum class EditAction {
	Reject,
	Accept,
	CheckLocalFile,
};

struct ShownDimensions {
	int width;
	int height;
};

extern "C" {
bool tdesktop_storage_media_story_drag(MimeDataState state);
MimeDataState tdesktop_storage_media_classify_drag(
	const void *context,
	std::size_t count,
	unsigned (*read)(const void *, std::size_t, bool, bool));
ListAction tdesktop_storage_media_list_action(
	bool directory, bool readableFile, std::int64_t size,
	std::int64_t limit, std::int64_t premiumLimit, bool premium,
	std::size_t prepared, std::size_t maximum);
DetailAction tdesktop_storage_media_image_action(
	bool animated, bool imageOrEmptyMime, int width, int height);
DetailAction tdesktop_storage_media_video_action(
	bool hasAudio, int width, int height);
EditAction tdesktop_storage_media_edit_action(
	std::size_t count, bool hasImage, SendFilesBoxBridge::AlbumType album);
EditAction tdesktop_storage_media_photo_editor_action(
	std::size_t count, bool hasImage);
ShownDimensions tdesktop_storage_media_shown_dimensions(
	int width, int height, int limit);
int tdesktop_storage_media_photo_preview_width(
	int previewWidth, int scaledWidth, int ratio);
bool tdesktop_storage_media_video_scale_first(int width, int targetWidth);
}

} // namespace Storage::MediaPrepareBridge
