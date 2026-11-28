/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_send_progress.h"

#include "api/api_send_progress_bridge.h"

#include "apiwrap.h"
#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_peer_values.h"
#include "data/data_user.h"
#include "history/history.h"
#include "main/main_session.h"

namespace Api {
namespace {

using namespace SendProgressBridge;

static_assert(int(SendProgressType::Typing) == 0);
static_assert(int(SendProgressType::Speaking) == 13);

constexpr auto kSendTypingsToOfflineFor = TimeId(30);

} // namespace

SendProgressManager::SendProgressManager(not_null<Main::Session*> session)
: _session(session)
, _activity(tdesktop_send_progress_create())
, _stopTypingTimer([=] { cancelTyping(base::take(_stopTypingHistory)); }) {
}

SendProgressManager::~SendProgressManager() = default;

void SendProgressManager::StateDeleter::operator()(
		SendProgressBridge::State *state) const {
	tdesktop_send_progress_destroy(state);
}

void SendProgressManager::cancel(
		not_null<History*> history,
		SendProgressType type) {
	cancel(history, 0, type);
}

void SendProgressManager::cancel(
		not_null<History*> history,
		MsgId topMsgId,
		SendProgressType type) {
	const auto cancellation = tdesktop_send_progress_cancel(
		_activity.get(),
		reinterpret_cast<std::uintptr_t>(history.get()),
		topMsgId.bare,
		int(type));
	if (cancellation.pending) {
		cancelPending(Key{ history, topMsgId, type }, cancellation.requestId);
	}
}

void SendProgressManager::cancelPending(const Key &key, mtpRequestId requestId) {
	_session->api().request(requestId).cancel();
	tdesktop_send_progress_cancelled(
		_activity.get(),
		reinterpret_cast<std::uintptr_t>(key.history.get()),
		key.topMsgId.bare,
		int(key.type),
		requestId);
}

void SendProgressManager::cancelTyping(not_null<History*> history) {
	_stopTypingTimer.cancel();
	cancel(history, SendProgressType::Typing);
}

void SendProgressManager::update(
		not_null<History*> history,
		SendProgressType type,
		int progress) {
	update(history, 0, type, progress);
}

void SendProgressManager::update(
		not_null<History*> history,
		MsgId topMsgId,
		SendProgressType type,
		int progress) {
	const auto peer = history->peer;
	if (peer->isSelf()
		|| (peer->isChannel()
			&& !peer->isMegagroup()
			&& type != SendProgressType::Speaking)) {
		return;
	}

	const auto update = tdesktop_send_progress_update(
		_activity.get(),
		reinterpret_cast<std::uintptr_t>(history.get()),
		topMsgId.bare,
		int(type),
		crl::now(),
		progress >= 0);
	if (update.cancellation.pending) {
		cancelPending(Key{ history, topMsgId, type }, update.cancellation.requestId);
	}
	if (update.send) {
		send(Key{ history, topMsgId, type }, progress);
	}
}

void SendProgressManager::send(const Key &key, int progress) {
	if (skipRequest(key)) {
		return;
	}
	using Type = SendProgressType;
	const auto action = [&]() -> MTPsendMessageAction {
		const auto p = MTP_int(progress);
		switch (key.type) {
		case Type::Typing: return MTP_sendMessageTypingAction();
		case Type::RecordVideo: return MTP_sendMessageRecordVideoAction();
		case Type::UploadVideo: return MTP_sendMessageUploadVideoAction(p);
		case Type::RecordVoice: return MTP_sendMessageRecordAudioAction();
		case Type::UploadVoice: return MTP_sendMessageUploadAudioAction(p);
		case Type::RecordRound: return MTP_sendMessageRecordRoundAction();
		case Type::UploadRound: return MTP_sendMessageUploadRoundAction(p);
		case Type::UploadPhoto: return MTP_sendMessageUploadPhotoAction(p);
		case Type::UploadFile: return MTP_sendMessageUploadDocumentAction(p);
		case Type::ChooseLocation: return MTP_sendMessageGeoLocationAction();
		case Type::ChooseContact: return MTP_sendMessageChooseContactAction();
		case Type::PlayGame: return MTP_sendMessageGamePlayAction();
		case Type::Speaking: return MTP_speakingInGroupCallAction();
		case Type::ChooseSticker: return MTP_sendMessageChooseStickerAction();
		default: return MTP_sendMessageTypingAction();
		}
	}();
	const auto requestId = _session->api().request(MTPmessages_SetTyping(
		MTP_flags(key.topMsgId
			? MTPmessages_SetTyping::Flag::f_top_msg_id
			: MTPmessages_SetTyping::Flag(0)),
		key.history->peer->input(),
		MTP_int(key.topMsgId),
		action
	)).done([=](const MTPBool &result, mtpRequestId requestId) {
		done(requestId);
	}).send();
	const auto timeout = tdesktop_send_progress_sent(
		_activity.get(),
		reinterpret_cast<std::uintptr_t>(key.history.get()),
		key.topMsgId.bare,
		int(key.type),
		requestId);
	if (timeout) {
		_stopTypingHistory = key.history;
		_stopTypingTimer.callOnce(timeout);
	}
}

bool SendProgressManager::skipRequest(const Key &key) const {
	const auto user = key.history->peer->asUser();
	if (!user) {
		return false;
	} else if (user->isSelf()) {
		return true;
	} else if (user->isBot() && !user->isSupport()) {
		return true;
	}
	const auto recently = base::unixtime::now() - kSendTypingsToOfflineFor;
	const auto lastseen = user->lastseen();
	if (lastseen.isRecently()) {
		return false;
	} else if (const auto value = lastseen.onlineTill()) {
		return (value < recently);
	}
	return true;
}

void SendProgressManager::done(mtpRequestId requestId) {
	tdesktop_send_progress_done(_activity.get(), requestId);
}

} // namespace Api
