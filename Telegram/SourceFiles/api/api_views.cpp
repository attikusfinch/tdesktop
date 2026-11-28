/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_views.h"

#include "api/api_views_ffi.h"
#include "apiwrap.h"
#include "data/data_peer.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"

namespace Api {
namespace {

std::uintptr_t PeerKey(not_null<PeerData*> peer) {
	return reinterpret_cast<std::uintptr_t>(peer.get());
}

void ArmTimer(base::Timer &timer, std::int64_t delay) {
	if (delay) {
		timer.callOnce(delay);
	}
}

} // namespace

ViewsManager::ViewsManager(not_null<ApiWrap*> api)
: _session(&api->session())
, _queues(td_views_new(), td_views_free)
, _api(&api->instance())
, _incrementTimer([=] { sendRequests(false); })
, _pollTimer([=] { sendRequests(true); }) {
}

void ViewsManager::scheduleIncrement(not_null<HistoryItem*> item) {
	const auto peer = item->history()->peer;
	ArmTimer(_incrementTimer, td_views_increment(
		_queues.get(),
		PeerKey(peer),
		item->id.bare));
}

void ViewsManager::removeIncremented(not_null<PeerData*> peer) {
	td_views_forget(_queues.get(), PeerKey(peer));
}

void ViewsManager::pollExtendedMedia(
		not_null<HistoryItem*> item,
		bool force) {
	if (!item->isRegular()) {
		return;
	}
	ArmTimer(_pollTimer, td_views_poll(
		_queues.get(),
		PeerKey(item->history()->peer),
		item->id.bare,
		force,
		crl::now(),
		_pollTimer.isActive()));
}

void ViewsManager::sendRequests(bool polling) {
	const auto plan = std::unique_ptr<ViewsPlan, decltype(&td_views_plan_free)>(
		td_views_prepare(_queues.get(), polling, polling ? crl::now() : 0),
		td_views_plan_free);
	auto batch = ViewsBatch();
	for (auto index = std::size_t();
			td_views_batch(plan.get(), index, &batch);
			++index) {
		const auto peer = not_null{ reinterpret_cast<PeerData*>(batch.peer) };
		auto ids = QVector<MTPint>();
		ids.reserve(batch.count);
		for (auto i = std::size_t(); i != batch.count; ++i) {
			ids.push_back(MTP_int(batch.ids[i]));
		}
		const auto requestId = _api.allocateRequestId();
		td_views_bind(_queues.get(), polling, batch.peer, requestId);
		if (polling) {
			const auto finish = [=, sent = std::vector<std::int64_t>(
					batch.ids,
					batch.ids + batch.count)](mtpRequestId id) {
				finishPoll(peer, sent, id);
			};
			_api.request(MTPmessages_GetExtendedMedia(
				peer->input(),
				MTP_vector<MTPint>(ids)
			)).done([=](const MTPUpdates &result, mtpRequestId id) {
				_session->api().applyUpdates(result);
				finish(id);
			}).fail([=](const MTP::Error &, mtpRequestId id) {
				finish(id);
			}).overrideId(requestId).send();
		} else {
			_api.request(MTPmessages_GetMessagesViews(
				peer->input(),
				MTP_vector<MTPint>(ids),
				MTP_bool(true)
			)).done([=](const MTPmessages_MessageViews &result, mtpRequestId id) {
				done(peer, ids, result, id);
			}).fail([=](const MTP::Error &, mtpRequestId id) {
				finishIncrement(peer, id, true);
			}).afterDelay(5).overrideId(requestId).send();
		}
	}
	if (polling) {
		ArmTimer(_pollTimer, td_views_plan_delay(plan.get()));
	}
}

void ViewsManager::finishPoll(
		not_null<PeerData*> peer,
		const std::vector<std::int64_t> &ids,
		mtpRequestId requestId) {
	const auto now = crl::now();
	const auto key = PeerKey(peer);
	if (!td_views_has_poll(_queues.get(), key, requestId)) {
		return;
	}
	// Keep the request registered while repaint notifications can enqueue polls.
	const auto owner = &_session->data();
	const auto peerId = peer->id;
	for (const auto id : ids) {
		if (const auto item = owner->message(peerId, MsgId(id))) {
			owner->requestItemRepaint(item);
		}
	}
	ArmTimer(_pollTimer, td_views_finish_poll(
		_queues.get(),
		key,
		requestId,
		now,
		_pollTimer.isActive()));
}

void ViewsManager::done(
		not_null<PeerData*> peer,
		const QVector<MTPint> &ids,
		const MTPmessages_MessageViews &result,
		mtpRequestId requestId) {
	const auto &data = result.c_messages_messageViews();
	auto &owner = _session->data();
	owner.processUsers(data.vusers());
	owner.processChats(data.vchats());
	const auto &views = data.vviews().v;
	const auto apply = td_views_apply_increment(
		_queues.get(),
		PeerKey(peer),
		requestId,
		ids.size(),
		views.size());
	if (apply) {
		const auto peerId = peer->id;
		for (auto j = 0, l = int(ids.size()); j < l; ++j) {
			if (const auto item = owner.message(peerId, ids[j].v)) {
				views[j].match([&](const MTPDmessageViews &data) {
					if (const auto views = data.vviews()) {
						if (item->changeViewsCount(views->v)) {
							owner.notifyItemDataChange(item);
						}
					}
					if (const auto forwards = data.vforwards()) {
						item->setForwardsCount(forwards->v);
					}
					if (const auto replies = data.vreplies()) {
						item->setReplies(HistoryMessageRepliesData(replies));
					}
				});
			}
		}
	}
	finishIncrement(peer, requestId, apply);
}

void ViewsManager::finishIncrement(
		not_null<PeerData*> peer,
		mtpRequestId requestId,
		bool release) {
	ArmTimer(_incrementTimer, td_views_finish_increment(
		_queues.get(),
		PeerKey(peer),
		requestId,
		release,
		_incrementTimer.isActive()));
}

} // namespace Api
