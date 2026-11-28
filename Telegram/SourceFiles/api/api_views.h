/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "mtproto/sender.h"

#include <cstdint>
#include <memory>
#include <vector>

class ApiWrap;
class PeerData;
struct ViewsQueues;

namespace Main {
class Session;
} // namespace Main

namespace Api {

class ViewsManager final {
public:
	explicit ViewsManager(not_null<ApiWrap*> api);

	void scheduleIncrement(not_null<HistoryItem*> item);
	void removeIncremented(not_null<PeerData*> peer);

	void pollExtendedMedia(not_null<HistoryItem*> item, bool force = false);

private:
	void sendRequests(bool polling);
	void finishPoll(
		not_null<PeerData*> peer,
		const std::vector<std::int64_t> &ids,
		mtpRequestId requestId);
	void done(
		not_null<PeerData*> peer,
		const QVector<MTPint> &ids,
		const MTPmessages_MessageViews &result,
		mtpRequestId requestId);
	void finishIncrement(
		not_null<PeerData*> peer,
		mtpRequestId requestId,
		bool release);

	const not_null<Main::Session*> _session;
	std::unique_ptr<ViewsQueues, void(*)(ViewsQueues*)> _queues;
	MTP::Sender _api;
	base::Timer _incrementTimer;
	base::Timer _pollTimer;
};

} // namespace Api
