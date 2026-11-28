/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_pts_waiter.h"

#include "api/api_updates.h"

#include <cstdint>
#include <limits>
#include <utility>

// The waiter is opaque and the callback receives only fixed-width scalars.
// Effects run inline and can reenter the waiter through Api::Updates.
extern "C" {
using PtsWaiterEffect = void(
	void *, std::uint8_t, std::uint8_t, std::uint64_t, std::int64_t);

RustPtsWaiter *tg_rust_pts_waiter_new();
RustPtsWaiter *tg_rust_pts_waiter_copy(const RustPtsWaiter *state);
RustPtsWaiter *tg_rust_pts_waiter_take(RustPtsWaiter *state);
void tg_rust_pts_waiter_free(RustPtsWaiter *state);
std::int32_t tg_rust_pts_waiter_query(
	const RustPtsWaiter *state,
	std::uint8_t field);
std::uint8_t tg_rust_pts_waiter_run(
	RustPtsWaiter *state,
	void *context,
	PtsWaiterEffect *effect,
	std::uint8_t command,
	std::uint8_t kind,
	std::int32_t pts,
	std::int32_t count,
	std::int64_t delay);
} // extern "C"

namespace {

static_assert(std::numeric_limits<int32>::digits == 31);
static_assert(std::numeric_limits<uint64>::digits == 64);
static_assert(std::numeric_limits<crl::time>::digits == 63);

enum Command : std::uint8_t {
	Init = 0,
	SetRequesting = 1,
	WaitSkipped = 2,
	WaitShort = 3,
	Clear = 4,
	Replay = 5,
	Updated = 6,
	UpdateAndApply = 7,
};

enum Field : std::uint8_t {
	Current = 0,
	Requesting = 1,
	WaitingSkipped = 2,
	WaitingShort = 3,
};

enum Payload : std::uint8_t {
	Plain = 0,
	Update = 1,
	Updates = 2,
};

enum Effect : std::uint8_t {
	Timer = 0,
	Store = 1,
	ApplyInput = 2,
	ApplyQueued = 3,
	ClearPayloads = 4,
};

struct Context {
	Api::Updates *owner;
	ChannelData *channel;
	base::flat_map<uint64, MTPUpdate> &updateQueue;
	base::flat_map<uint64, MTPUpdates> &updatesQueue;
	const MTPUpdate *update;
	const MTPUpdates *updates;
};

extern "C" void PtsWaiterApplyEffect(
		void *opaque,
		std::uint8_t effect,
		std::uint8_t kind,
		std::uint64_t key,
		std::int64_t delay) noexcept {
	const auto &context = *static_cast<Context*>(opaque);
	switch (effect) {
	case Timer:
		context.owner->ptsWaiterStartTimerFor(context.channel, delay);
		return;
	case Store:
		if (kind == Update) {
			context.updateQueue.emplace(key, *context.update);
		} else {
			context.updatesQueue.emplace(key, *context.updates);
		}
		return;
	case ApplyInput:
		if (kind == Update) {
			context.owner->applyUpdateNoPtsCheck(*context.update);
		} else {
			context.owner->applyUpdatesNoPtsCheck(*context.updates);
		}
		return;
	case ApplyQueued:
		if (kind == Update) {
			const auto update = context.updateQueue[key];
			context.owner->applyUpdateNoPtsCheck(update);
		} else {
			const auto updates = context.updatesQueue[key];
			context.owner->applyUpdatesNoPtsCheck(updates);
		}
		return;
	case ClearPayloads:
		context.updateQueue.clear();
		context.updatesQueue.clear();
		return;
	}
	Unexpected("Unknown PTS waiter effect.");
}

} // namespace

void PtsWaiter::StateDeleter::operator()(RustPtsWaiter *state) const {
	tg_rust_pts_waiter_free(state);
}

PtsWaiter::PtsWaiter(not_null<Api::Updates*> owner)
: _owner(owner)
, _state(tg_rust_pts_waiter_new()) {
}

PtsWaiter::PtsWaiter(const PtsWaiter &other)
: _owner(other._owner)
, _state(tg_rust_pts_waiter_copy(other._state.get()))
, _updateQueue(other._updateQueue)
, _updatesQueue(other._updatesQueue) {
}

PtsWaiter::PtsWaiter(PtsWaiter &&other) noexcept
: _owner(other._owner)
, _state(tg_rust_pts_waiter_take(other._state.get()))
, _updateQueue(std::move(other._updateQueue))
, _updatesQueue(std::move(other._updatesQueue)) {
}

bool PtsWaiter::run(
		ChannelData *channel,
		uint8 command,
		int32 pts,
		int32 count,
		crl::time delay,
		const MTPUpdate *update,
		const MTPUpdates *updates) {
	auto context = Context{
		_owner.get(),
		channel,
		_updateQueue,
		_updatesQueue,
		update,
		updates,
	};
	const auto kind = update ? Update : (updates ? Updates : Plain);
	return tg_rust_pts_waiter_run(
		_state.get(),
		&context,
		PtsWaiterApplyEffect,
		command,
		kind,
		pts,
		count,
		delay) != 0;
}

void PtsWaiter::init(int32 pts) {
	run(nullptr, Init, pts);
}

bool PtsWaiter::inited() const {
	return current() > 0;
}

void PtsWaiter::setRequesting(bool isRequesting) {
	run(nullptr, SetRequesting, isRequesting);
}

bool PtsWaiter::requesting() const {
	return tg_rust_pts_waiter_query(_state.get(), Requesting) != 0;
}

bool PtsWaiter::waitingForSkipped() const {
	return tg_rust_pts_waiter_query(_state.get(), WaitingSkipped) != 0;
}

bool PtsWaiter::waitingForShortPoll() const {
	return tg_rust_pts_waiter_query(_state.get(), WaitingShort) != 0;
}

int32 PtsWaiter::current() const {
	return tg_rust_pts_waiter_query(_state.get(), Current);
}

void PtsWaiter::setWaitingForSkipped(ChannelData *channel, crl::time ms) {
	run(channel, WaitSkipped, 0, 0, ms);
}

void PtsWaiter::setWaitingForShortPoll(ChannelData *channel, crl::time ms) {
	run(channel, WaitShort, 0, 0, ms);
}

void PtsWaiter::applySkippedUpdates(ChannelData *channel) {
	run(channel, Replay);
}

void PtsWaiter::clearSkippedUpdates() {
	run(nullptr, Clear);
}

bool PtsWaiter::updated(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdates &updates) {
	return run(channel, Updated, pts, count, 0, nullptr, &updates);
}

bool PtsWaiter::updated(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdate &update) {
	return run(channel, Updated, pts, count, 0, &update);
}

bool PtsWaiter::updated(
		ChannelData *channel,
		int32 pts,
		int32 count) {
	return run(channel, Updated, pts, count);
}

bool PtsWaiter::updateAndApply(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdates &updates) {
	return run(channel, UpdateAndApply, pts, count, 0, nullptr, &updates);
}

bool PtsWaiter::updateAndApply(
		ChannelData *channel,
		int32 pts,
		int32 count,
		const MTPUpdate &update) {
	return run(channel, UpdateAndApply, pts, count, 0, &update);
}

bool PtsWaiter::updateAndApply(
		ChannelData *channel,
		int32 pts,
		int32 count) {
	return run(channel, UpdateAndApply, pts, count);
}
