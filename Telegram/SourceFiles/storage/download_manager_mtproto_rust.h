/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Storage::DownloadSessionsRust {

constexpr auto kResetGenerationDelay = std::int64_t(200);
constexpr auto kIdleTimeout = std::int64_t(15000);

struct Scheduler;

enum class IdleAction : std::int32_t { None, Cancel, Schedule };
struct AmountChange {
	std::int32_t amount;
	IdleAction idle;
};
struct IdleEntry {
	std::int64_t when;
	std::int32_t dcId;
	bool retry;
};

extern "C" {
Scheduler *tg_download_sessions_new(std::int32_t partSize);
void tg_download_sessions_drop(Scheduler *state);
void tg_download_sessions_enqueue(Scheduler *, std::int32_t dc, void *task, std::int32_t priority);
void tg_download_sessions_remove(Scheduler *, std::int32_t dc, void *task);
void tg_download_sessions_reset_generation(Scheduler *);
void *tg_download_sessions_next(
	Scheduler *,
	std::int32_t dc,
	bool (*ready)(const void *),
	std::int32_t *index);
AmountChange tg_download_sessions_change(Scheduler *, std::int32_t dc, std::int32_t index, std::int32_t delta);
bool tg_download_sessions_overloaded(
	const Scheduler *, std::int32_t dc, std::int32_t index, std::int32_t amount, std::int64_t sent);
std::int32_t tg_download_sessions_success_limit(
	Scheduler *, std::int32_t dc, std::int32_t index, std::int32_t amount, std::int64_t duration);
bool tg_download_sessions_record_success(Scheduler *, std::int32_t dc, std::int32_t index);
std::int32_t tg_download_sessions_try_add(Scheduler *, std::int32_t dc, std::int64_t now);
std::int32_t tg_download_sessions_choose(const Scheduler *, std::int32_t dc);
bool tg_download_sessions_has_session(const Scheduler *, std::int32_t dc, std::int32_t index);
std::int32_t tg_download_sessions_timeout(Scheduler *, std::int32_t dc);
void tg_download_sessions_begin_remove(Scheduler *, std::int32_t dc, std::int32_t index);
void *tg_download_sessions_task_at(const Scheduler *, std::int32_t dc, std::size_t position);
void tg_download_sessions_finish_remove(Scheduler *, std::int32_t dc, std::int32_t index);
bool tg_download_sessions_is_idle(const Scheduler *, std::int32_t dc);
void tg_download_sessions_mark_removed(Scheduler *, std::int32_t dc, std::int64_t now);
bool tg_download_sessions_has_idle_deadline(const Scheduler *, std::int32_t dc);
bool tg_download_sessions_has_idle_deadlines(const Scheduler *);
void tg_download_sessions_schedule_idle(Scheduler *, std::int32_t dc, std::int64_t now, bool retry);
bool tg_download_sessions_cancel_idle(Scheduler *, std::int32_t dc);
bool tg_download_sessions_next_idle(const Scheduler *, std::int64_t after, IdleEntry *entry);
std::int32_t tg_download_sessions_prepare_idle(Scheduler *, std::int32_t dc, bool retry);
bool tg_download_sessions_finish_idle(
	Scheduler *, std::int32_t dc, std::int64_t now, bool retired, std::int64_t *when);
}

} // namespace Storage::DownloadSessionsRust
