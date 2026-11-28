#pragma once

#include <cstdint>

namespace Api::SendProgressBridge {

struct State;

struct Cancellation {
	std::int32_t requestId;
	bool pending;
};

struct Update {
	Cancellation cancellation;
	bool send;
};

extern "C" {
State *tdesktop_send_progress_create();
void tdesktop_send_progress_destroy(State *state);
Update tdesktop_send_progress_update(
	State *state,
	std::uintptr_t history,
	std::int64_t topic,
	std::int32_t type,
	std::int64_t now,
	bool doing);
Cancellation tdesktop_send_progress_cancel(
	State *state,
	std::uintptr_t history,
	std::int64_t topic,
	std::int32_t type);
void tdesktop_send_progress_cancelled(
	State *state,
	std::uintptr_t history,
	std::int64_t topic,
	std::int32_t type,
	std::int32_t requestId);
std::int64_t tdesktop_send_progress_sent(
	State *state,
	std::uintptr_t history,
	std::int64_t topic,
	std::int32_t type,
	std::int32_t requestId);
void tdesktop_send_progress_done(State *state, std::int32_t requestId);
}

} // namespace Api::SendProgressBridge
