/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/timer.h"

#include "media/player/media_player_listen_rust.h"

class DocumentData;

namespace Media::Player {

struct TrackState;

class MusicListenTracker final {
public:
	MusicListenTracker();

	void update(const TrackState &state);
	void finalize();

private:
	void apply(ListenEvent event);
	void report();
	void pauseTimedOut();

	DocumentData *_document = nullptr;
	FullMsgId _contextId;
	ListenAccounting _accounting;
	base::Timer _pauseTimer;

};

} // namespace Media::Player
