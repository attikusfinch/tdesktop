/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Api::PeerSearchBridge {

enum class RequestAction : std::int32_t {
	PublishCached,
	DropCallback,
	AwaitPending,
	RequestPeers,
	RequestBoth,
};

struct RequestPlan {
	RequestAction action;
	std::int32_t peerLimit;
};

extern "C" {
RequestPlan tdesktop_peer_search_plan(
	bool peersReady,
	bool sponsoredReady,
	bool requested,
	bool cacheOnly,
	bool withSponsored,
	bool typed,
	std::size_t queryLength,
	std::int32_t defaultLimit);
}

} // namespace Api::PeerSearchBridge
