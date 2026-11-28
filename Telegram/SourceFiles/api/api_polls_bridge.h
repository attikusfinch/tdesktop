/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "data/data_msg_id.h"
#include "data/data_poll.h"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace Api::PollsBridge {

struct Requests;

enum class Kind : std::uint8_t { Votes, AddAnswer, Close, Reload };
enum class VoteAction : std::uint8_t { None, ShowSending, ClearChosen };
enum class Restriction : std::uint8_t { None, Recent, Subscribers, Countries };

using Send = bool (*)(void *, std::int32_t *);
using Voted = bool (*)(const void *);

extern "C" {
Requests *td_poll_requests_new();
void td_poll_requests_drop(Requests *requests);
void td_poll_requests_start(
	Requests *requests,
	Kind kind,
	std::uint64_t peer,
	std::int64_t message,
	void *context,
	Send send);
void td_poll_requests_finish(
	Requests *requests,
	Kind kind,
	std::uint64_t peer,
	std::int64_t message);
VoteAction td_poll_request_vote(
	bool optionsEmpty,
	const void *poll,
	Voted voted);
Restriction td_poll_request_restriction(
	const char *folded,
	std::size_t size);
bool td_poll_request_stats_allowed(bool regular, bool hasPoll);
bool td_poll_request_stats_load_graph(bool resolved, bool hasToken);
}

template <typename Callback>
void Start(Requests *requests, Kind kind, FullMsgId id, Callback send) {
	td_poll_requests_start(
		requests,
		kind,
		id.peer.value,
		id.msg.bare,
		std::addressof(send),
		[](void *context, std::int32_t *requestId) {
			const auto result = (*static_cast<Callback*>(context))();
			if (!result) {
				return false;
			}
			*requestId = *result;
			return true;
		});
}

inline void Finish(Requests *requests, Kind kind, FullMsgId id) {
	td_poll_requests_finish(requests, kind, id.peer.value, id.msg.bare);
}

[[nodiscard]] inline VoteAction PrepareVote(
		const PollData *poll,
		bool optionsEmpty) {
	return td_poll_request_vote(optionsEmpty, poll, [](const void *poll) {
		return static_cast<const PollData*>(poll)->voted();
	});
}

} // namespace Api::PollsBridge
