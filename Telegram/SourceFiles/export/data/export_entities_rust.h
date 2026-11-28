/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Export::Data::Entities {

struct Range {
	std::int32_t start;
	std::int32_t length;
};

struct Part {
	std::int32_t start;
	std::int32_t length;
	std::int64_t entity;
};

struct Key {
	const std::uint16_t *data;
	std::int64_t size;
};

extern "C" {

std::int64_t desktop_export_entity_parts(
	std::int32_t textSize,
	const Range *ranges,
	std::int64_t count,
	Part *parts);

std::int64_t desktop_export_reaction_groups(
	const Key *keys,
	std::int64_t count,
	std::int64_t *groups);

} // extern "C"

} // namespace Export::Data::Entities
