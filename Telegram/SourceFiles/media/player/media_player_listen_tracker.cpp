/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/player/media_player_listen_tracker.h"

#include "apiwrap.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "main/main_session.h"
#include "media/audio/media_audio.h"

#include <crl/crl_time.h>

namespace Media::Player {
namespace {

extern "C" std::int64_t PlayerListenNow() {
	return crl::now();
}

} // namespace

MusicListenTracker::MusicListenTracker()
: _pauseTimer([=] { pauseTimedOut(); }) {
}

void MusicListenTracker::update(const TrackState &state) {
	const auto document = state.id.audio();
	if (!document || !document->isSong()) {
		finalize();
		return;
	} else if (_document != document) {
		finalize();
		_document = document;
		_contextId = state.id.contextId();
		apply(ListenEvent::Replace);
	}
	apply(IsStopped(state.state)
		? ListenEvent::Stop
		: IsPausedOrPausing(state.state)
		? ListenEvent::Pause
		: ListenEvent::Play);
}

void MusicListenTracker::finalize() {
	apply(ListenEvent::Finalize);
}

void MusicListenTracker::apply(ListenEvent event) {
	const auto action = tdesktop_player_listen_update(
		&_accounting,
		event,
		&PlayerListenNow);
	switch (action) {
	case ListenAction::None: break;
	case ListenAction::CancelTimer: _pauseTimer.cancel(); break;
	case ListenAction::ArmTimer:
		_pauseTimer.callOnce(60 * crl::time(1000));
		break;
	case ListenAction::Report: report(); break;
	case ListenAction::CancelTimerAndReport:
		_pauseTimer.cancel();
		report();
		break;
	}
}

void MusicListenTracker::report() {
	const auto document = base::take(_document);
	const auto contextId = base::take(_contextId);
	const auto duration = tdesktop_player_listen_take_duration(
		&_accounting,
		document != nullptr);
	if (!duration) {
		return;
	}

	const auto origin = Data::FileOrigin(
		Data::FileOriginMessage(contextId));
	const auto send = [=](auto resend) -> void {
		const auto usedFileReference = document->fileReference();
		document->session().api().request(MTPmessages_ReportMusicListen(
			document->mtpInput(),
			MTP_int(duration)
		)).fail([=](const MTP::Error &error) {
			if (error.code() == 400
				&& error.type().startsWith(u"FILE_REFERENCE_"_q)) {
				document->session().api().refreshFileReference(
					origin,
					[=](const auto &) {
						if (document->fileReference() != usedFileReference) {
							resend(resend);
						}
					});
			}
		}).send();
	};
	send(send);
}

void MusicListenTracker::pauseTimedOut() {
	report();
}

} // namespace Media::Player
