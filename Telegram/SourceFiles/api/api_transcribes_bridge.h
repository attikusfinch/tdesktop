/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Api::TranscribesBridge {

using Notify = void (*)(void *context, bool view);

extern "C" {
bool tdesktop_transcribe_group_free(std::int32_t level, std::int32_t minimum);
bool tdesktop_transcribe_trials_supported(std::int32_t count, std::int32_t until);
bool tdesktop_transcribe_read_trial_config(std::int32_t cached);
std::int32_t tdesktop_transcribe_configured_count(std::int32_t count);
std::int32_t tdesktop_transcribe_duration_ms(std::int32_t seconds);
bool tdesktop_transcribe_trial_changed(std::int32_t current, std::int32_t supplied);
bool tdesktop_transcribe_can_request(bool historyEntry, bool local);
bool tdesktop_transcribe_toggle(std::int32_t request, bool *shown);
void tdesktop_transcribe_toggle_summary(bool premiumRequired, bool *shown);
void tdesktop_transcribe_start(
	std::int32_t request,
	std::int32_t *requestId,
	bool *shown,
	bool *failed,
	bool *pending);
void tdesktop_transcribe_clear_request(std::int32_t *requestId);
void tdesktop_transcribe_fail(
	std::int32_t *requestId,
	bool *pending,
	bool *failed);
void tdesktop_transcribe_latch_error(bool matched, bool *flag);
void tdesktop_transcribe_summary_request(
	bool active,
	std::int32_t request,
	std::int32_t *requestId,
	bool *shown,
	bool *loading);
void tdesktop_transcribe_finish_summary(
	std::int32_t *requestId,
	bool *loading,
	bool *premiumRequired);
void tdesktop_transcribe_notify(bool roundview, void *context, Notify notify);
}

} // namespace Api::TranscribesBridge
