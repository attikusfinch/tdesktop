#pragma once

#include "api/api_send_progress.h"

#include <cstdint>
#include <memory>

namespace HistoryView::SendActionBridge {

using User = std::uintptr_t;
using Time = std::int64_t;
using Type = Api::SendProgressType;

struct State;

struct Group {
	enum class Size : int { None, One, Two, Many };

	Size size;
	int count;
	User first;
	User last;
};

enum class Candidate : int { Skip, Shown, EmptyAfterReplacement };

enum class Notify : int { Never, IfAnimationsEnabled, Always };

struct Update {
	enum class Status : int { Keep, Finish, Typing, Action, Game };
	enum class Speaking : int { Keep, FinishIfAnimating, Finish, Start };

	Group group;
	Status status;
	Speaking speaking;
	Notify actionNotify;
	Notify speakingNotify;
	bool actionActive;
	bool speakingActive;
};

struct Paint {
	int animationLeft;
	int textOffset;
	int textWidth;
};

extern "C" {
State *tdesktop_send_action_create();
void tdesktop_send_action_destroy(State *state);
void tdesktop_send_action_record(State *state, User user, Time now, Type type, int progress);
Time tdesktop_send_action_clear(State *state, User user, Time (*clock)());
Update tdesktop_send_action_update(
	State *state,
	Time now,
	bool force,
	void *context,
	bool (*isSpeaking)(void *),
	Candidate (*showAction)(void *, User, Type));
Paint tdesktop_send_action_paint(int available, int left, int width);
}

struct Destroy {
	void operator()(State *state) const {
		tdesktop_send_action_destroy(state);
	}
};

using Activity = std::unique_ptr<State, Destroy>;

static_assert(int(Type::Typing) == 0);
static_assert(int(Type::PlayGame) == 12);
static_assert(int(Type::Speaking) == 13);

} // namespace HistoryView::SendActionBridge
