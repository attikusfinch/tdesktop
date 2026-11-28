/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

enum class GifsListRequestAction : int {
	Skip,
	WaitForBot,
	Request,
};

extern "C" {
bool td_gifs_list_near_end(int top, int bottom, int height);
GifsListRequestAction td_gifs_list_request_action(
	bool pending, bool hasPeer, bool hasQuery, bool hasBot);
bool td_gifs_list_can_request_page(bool cached, bool hasOffset);
}
