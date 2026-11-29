/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Storage::UploadRust {

struct Sessions;

struct PartLayout {
	std::int32_t size;
	std::uint16_t count;
};

struct SessionChoice {
	std::int32_t index;
	bool added;
};

struct EntryState {
	std::size_t slicedCount;
	std::uint16_t slicedSent;
	std::uint16_t documentSent;
	std::uint16_t documentCount;
	std::uint16_t slicedWaiting;
	std::uint16_t documentWaiting;
	bool preparing;
};

using ReadEntry = EntryState (*)(const void *, std::size_t) noexcept;

enum class Sample : std::int32_t {
	Ignored,
	Fast,
	Slowish,
	Slow,
	Remove,
};

extern "C" {

PartLayout tdesktop_upload_part_layout(std::int64_t size) noexcept;
std::size_t tdesktop_upload_next_entry(
	const void *queue,
	std::size_t count,
	ReadEntry read) noexcept;
bool tdesktop_upload_front_ready(EntryState entry) noexcept;

Sessions *tdesktop_upload_sessions_new() noexcept;
void tdesktop_upload_sessions_free(Sessions *state) noexcept;
std::int32_t tdesktop_upload_idle_count(const Sessions *state) noexcept;
void tdesktop_upload_sessions_clear(Sessions *state) noexcept;
void tdesktop_upload_reset_bytes(Sessions *state) noexcept;
SessionChoice tdesktop_upload_choose_session(
	Sessions *state,
	std::uint32_t used) noexcept;
void tdesktop_upload_session_added(Sessions *state, std::int64_t now) noexcept;
bool tdesktop_upload_part_fits(
	const Sessions *state,
	std::uint8_t index,
	std::int64_t bytes,
	bool document) noexcept;
std::int32_t tdesktop_upload_adjust_bytes(
	Sessions *state,
	std::uint8_t index,
	std::int32_t delta) noexcept;
std::uint32_t tdesktop_upload_mark_used(
	const Sessions *state,
	std::uint8_t index,
	std::uint32_t used) noexcept;
Sample tdesktop_upload_sample(
	Sessions *state,
	std::uint8_t index,
	std::int64_t sent,
	std::int64_t now,
	std::int32_t total) noexcept;
std::uint8_t tdesktop_upload_last_session(const Sessions *state) noexcept;
bool tdesktop_upload_pop_session(Sessions *state) noexcept;
void tdesktop_upload_session_removed(Sessions *state, std::int64_t now) noexcept;

} // extern "C"
} // namespace Storage::UploadRust
