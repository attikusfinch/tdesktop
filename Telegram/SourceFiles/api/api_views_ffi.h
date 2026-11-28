/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

struct ViewsQueues;
struct ViewsPlan;

struct ViewsBatch {
	std::uintptr_t peer;
	const std::int64_t *ids;
	std::size_t count;
};

extern "C" {
ViewsQueues *td_views_new();
void td_views_free(ViewsQueues *queues);
std::int64_t td_views_increment(
	ViewsQueues *queues, std::uintptr_t peer, std::int64_t id);
void td_views_forget(ViewsQueues *queues, std::uintptr_t peer);
std::int64_t td_views_poll(
	ViewsQueues *queues,
	std::uintptr_t peer,
	std::int64_t id,
	bool force,
	std::int64_t now,
	bool timerActive);
ViewsPlan *td_views_prepare(ViewsQueues *queues, bool polling, std::int64_t now);
void td_views_plan_free(ViewsPlan *plan);
bool td_views_batch(const ViewsPlan *plan, std::size_t index, ViewsBatch *out);
std::int64_t td_views_plan_delay(const ViewsPlan *plan);
void td_views_bind(
	ViewsQueues *queues, bool polling, std::uintptr_t peer, std::int32_t id);
bool td_views_apply_increment(
	const ViewsQueues *queues,
	std::uintptr_t peer,
	std::int32_t id,
	std::size_t expected,
	std::size_t actual);
std::int64_t td_views_finish_increment(
	ViewsQueues *queues,
	std::uintptr_t peer,
	std::int32_t id,
	bool release,
	bool timerActive);
bool td_views_has_poll(
	const ViewsQueues *queues, std::uintptr_t peer, std::int32_t id);
std::int64_t td_views_finish_poll(
	ViewsQueues *queues,
	std::uintptr_t peer,
	std::int32_t id,
	std::int64_t now,
	bool timerActive);
}
