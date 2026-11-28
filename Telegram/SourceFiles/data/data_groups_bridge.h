/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

extern "C" {

using MessageGroupIdAt = std::int64_t (*)(const void *, std::size_t);
using MessageGroupItemAt = const void *(*)(const void *, std::size_t);
using MessageGroupCopyItem = void (*)(void *, std::size_t, std::size_t);
using MessageGroupHasText = bool (*)(const void *, std::size_t);

bool tdesktop_message_groups_register(
	const void *items,
	std::size_t size,
	std::int64_t id,
	MessageGroupIdAt idAt,
	std::size_t *position);

std::size_t tdesktop_message_groups_remove(
	void *items,
	std::size_t size,
	const void *item,
	MessageGroupItemAt itemAt,
	MessageGroupCopyItem copyItem);

void tdesktop_message_groups_reposition(
	const void *items,
	std::size_t size,
	const void *item,
	std::int64_t id,
	MessageGroupIdAt idAt,
	MessageGroupItemAt itemAt,
	std::size_t *current,
	std::size_t *position);

std::size_t tdesktop_message_groups_edit(
	const void *items,
	std::size_t size,
	MessageGroupHasText hasText);

} // extern "C"
