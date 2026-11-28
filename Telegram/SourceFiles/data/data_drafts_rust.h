/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Data::DraftsRust {

enum class Compare : std::uint8_t {
	RichPage = 0,
	TextWithTags = 1,
	Reply = 2,
	Suggest = 3,
	WebPage = 4,
};

enum class Reconcile : std::uint8_t {
	Keep = 0,
	Clear = 1,
	Clone = 2,
	Copy = 3,
	KeepAndSetDate = 4,
	ResetCloud = 5,
};

enum class Preview : std::uint8_t {
	Large = 1,
	Small = 2,
	Invert = 4,
	Manual = 8,
	Removed = 16,
};

extern "C" {

using CheckEmpty = std::uint8_t(const void *);
using CompareField = std::uint8_t(const void *, const void *, std::uint8_t);

std::int64_t td_draft_key(
	std::uint8_t operation, std::int64_t value, std::uint64_t peer,
	std::uint8_t user);
std::uint8_t td_draft_is_null(
	const void *, std::uint8_t rich, std::uint8_t reply, std::uint8_t suggest,
	CheckEmpty *);
std::uint8_t td_draft_equal(
	const void *, const void *, std::uint8_t aNull, std::uint8_t bNull,
	std::uint8_t aRich, std::uint8_t bRich, CompareField *);
std::uint8_t td_draft_preview(
	std::uint8_t large, std::uint8_t small,
	std::uint8_t invert, std::uint8_t manual, std::uint8_t removed);
std::uint8_t td_draft_parse_preview(std::uint8_t rich, std::uint8_t hasMedia);
Reconcile td_draft_local_from_cloud(
	std::uint8_t cloudPresent, std::uint8_t cloudNull, std::uint8_t cloudRich,
	std::int32_t cloudDate, std::uint8_t localPresent, std::uint8_t localNull,
	std::int32_t localDate, std::uint8_t sameDraft);
Reconcile td_draft_cloud_from_local(
	std::uint8_t sourceNull, std::uint8_t cloudPresent, std::uint8_t sameDraft);
std::uint8_t td_draft_skip_cloud(
	std::uint8_t composeOpen, std::uint8_t saving, std::uint8_t hasDeadline,
	std::int32_t date, std::int32_t deadline);
std::int32_t td_draft_accept_cloud_after(std::int32_t after, std::int32_t savedAt);

} // extern "C"
} // namespace Data::DraftsRust
