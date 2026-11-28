/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::GroupCallUserpicsBridge {

struct Participant {
	std::uint64_t id;
	bool speaking, hiding;
};

// Each index refers to the list immediately before that input is applied.
// A from index equal to the current length means append.
struct Update {
	std::size_t from, to;
	bool show;
};

struct State {
	bool speaking, hide, topMost;
};

struct UpdateResult {
	std::size_t count, topMost;
	bool hasBlobs;
};

struct Position {
	int left;
	bool animate;
};

struct Visibility {
	double from, to;
	bool start;
};

struct Speaking {
	std::int64_t hideSince;
	bool start;
};

enum class TimerAction : std::uint8_t {
	Keep,
	Stop,
	Start,
};

extern "C" {
UpdateResult tdesktop_group_call_userpics_update(
	const Participant *current,
	std::size_t count,
	const Participant *incoming,
	std::size_t incomingCount,
	Update *updates,
	State *states);
int tdesktop_group_call_userpics_max_width(int size, int shift);
int tdesktop_group_call_userpics_first_left(
	int size, int shift, int count, bool left, bool center);
Position tdesktop_group_call_userpics_position(
	int first, int step, int index, bool initialized, int previous);
Visibility tdesktop_group_call_userpics_visibility(
	bool hiding, bool animating, bool show);
bool tdesktop_group_call_userpics_remove(bool hiding, bool animating);
bool tdesktop_group_call_userpics_refresh(
	bool empty, bool hiding, bool keyChanged, bool masked, bool topMost,
	bool moving);
Speaking tdesktop_group_call_userpics_speaking(
	bool hide, bool animating, std::int64_t last, std::int64_t now);
bool tdesktop_group_call_userpics_stop_speaking(
	std::int64_t last, std::int64_t now);
TimerAction tdesktop_group_call_userpics_timer(bool hasBlobs, bool active);
int tdesktop_group_call_userpics_random_range(bool skip, bool hasBlobs);
double tdesktop_group_call_userpics_random_level(int index);
double tdesktop_group_call_userpics_scale(
	double shown, bool hasBlobs, double level, bool hidingBlobs);
}

} // namespace Ui::GroupCallUserpicsBridge
