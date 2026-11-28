/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "boxes/send_files_box_bridge.h"

#include <cstddef>

namespace AttachPrepareBridge {

using SendFilesBoxBridge::AlbumType;
using SendFilesBoxBridge::FileType;
using ReadType = FileType (*)(const void *, std::size_t);

extern "C" {
bool tdesktop_attach_prepare_slowmode(
	const void *first, std::size_t firstCount,
	const void *second, std::size_t secondCount,
	bool pending, int maximum, ReadType read);
bool tdesktop_attach_prepare_add_caption(bool tgs, bool stickerMime, bool compress);
bool tdesktop_attach_prepare_move_caption(
	const void *list, std::size_t count, int maximum,
	bool sendingAlbum, bool compress, ReadType read);
bool tdesktop_attach_prepare_group_option(
	const void *list, std::size_t count, bool slowmode, ReadType read);
bool tdesktop_attach_prepare_photos_option(
	const void *list, std::size_t count, bool slowmode, ReadType read);
bool tdesktop_attach_prepare_spoiler(
	const void *list, std::size_t count, bool compress, ReadType read);
AlbumType tdesktop_attach_prepare_album(FileType file, bool photos);
bool tdesktop_attach_prepare_album_compatible(FileType file, AlbumType album);
bool tdesktop_attach_prepare_thumb_dimensions(int width, int height);
}

} // namespace AttachPrepareBridge
