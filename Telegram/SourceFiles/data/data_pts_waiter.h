/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <memory>

struct RustPtsWaiter;

namespace Api {
class Updates;
} // namespace Api

class PtsWaiter {
public:
	explicit PtsWaiter(not_null<Api::Updates*> owner);
	PtsWaiter(const PtsWaiter &other);
	PtsWaiter(PtsWaiter &&other) noexcept;

	// 1s wait for skipped seq or pts in updates.
	static constexpr auto kWaitForSkippedTimeout = 1000;

	void init(int32 pts);
	bool inited() const;
	void setRequesting(bool isRequesting);
	bool requesting() const;
	bool waitingForSkipped() const;
	bool waitingForShortPoll() const;
	void setWaitingForSkipped(ChannelData *channel, crl::time ms);
	void setWaitingForShortPoll(ChannelData *channel, crl::time ms);
	int32 current() const;
	bool updated(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdates &updates);
	bool updated(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdate &update);
	bool updated(
		ChannelData *channel,
		int32 pts,
		int32 count);
	bool updateAndApply(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdates &updates);
	bool updateAndApply(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdate &update);
	bool updateAndApply(
		ChannelData *channel,
		int32 pts,
		int32 count);
	void applySkippedUpdates(ChannelData *channel);
	void clearSkippedUpdates();

private:
	struct StateDeleter {
		void operator()(RustPtsWaiter *state) const;
	};
	bool run(
		ChannelData *channel,
		uint8 command,
		int32 pts = 0,
		int32 count = 0,
		crl::time delay = 0,
		const MTPUpdate *update = nullptr,
		const MTPUpdates *updates = nullptr);

	const not_null<Api::Updates*> _owner;
	std::unique_ptr<RustPtsWaiter, StateDeleter> _state;
	base::flat_map<uint64, MTPUpdate> _updateQueue;
	base::flat_map<uint64, MTPUpdates> _updatesQueue;
};
