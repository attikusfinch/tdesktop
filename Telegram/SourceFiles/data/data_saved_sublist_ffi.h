/*
This file is part of Telegram Desktop.
For license and copyright information see the LEGAL file.
*/
#pragma once

#include "data/data_replies_list_ffi.h"

struct FullMsgId;

extern "C" {

// The writable list has length + pageLength initialized slots.
std::size_t tg_saved_sublist_merge_page(
	MsgId *ids,
	std::size_t length,
	const MsgId *page,
	std::size_t pageLength,
	std::uint8_t toFront);

void tg_saved_sublist_sort_local(FullMsgId *ids, std::size_t length);

} // extern "C"
