/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ui/chat/attach/attach_prepare.h"

namespace SendFilesBoxBridge {

using FileType = Ui::PreparedFile::Type;
using AlbumType = Ui::AlbumType;

static_assert(int(FileType::None) == 0);
static_assert(int(FileType::Photo) == 1);
static_assert(int(FileType::Video) == 2);
static_assert(int(FileType::Music) == 3);
static_assert(int(FileType::File) == 4);
static_assert(int(AlbumType::None) == 0);
static_assert(int(AlbumType::PhotoVideo) == 1);
static_assert(int(AlbumType::Music) == 2);
static_assert(int(AlbumType::File) == 3);

enum class InitialWay {
	CheckCurrent,
	Keep,
	Documents,
	CheckPhotos,
};

enum class ConfirmAction {
	Send,
	RejectScheduledTtl,
	PickSchedule,
	Defer,
};

enum class ConfirmFact {
	Scheduled,
	HasTtl,
	ScheduledOnly,
	Preparing,
};

extern "C" {
InitialWay tdesktop_send_files_initial_way(int overridePhotos, bool onlyOne);
AlbumType tdesktop_send_files_group_type(
	FileType type, bool separate, bool group, bool photos);
bool tdesktop_send_files_split(
	AlbumType current, AlbumType next, int count, int maximum);
AlbumType tdesktop_send_files_album(AlbumType type, int count);
bool tdesktop_send_files_preview_album(FileType type, bool separate);
bool tdesktop_send_files_skip_caption(bool photos, FileType type, bool sticker);
bool tdesktop_send_files_caption_count(int count, int maximum);
bool tdesktop_send_files_caption_first(AlbumType type);
bool tdesktop_send_files_caption_target(bool sticker, bool photos);
ConfirmAction tdesktop_send_files_confirm(
	const void *context,
	bool (*read)(const void *, ConfirmFact));
}

} // namespace SendFilesBoxBridge
