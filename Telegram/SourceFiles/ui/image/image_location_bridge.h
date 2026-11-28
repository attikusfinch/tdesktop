/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace ImageLocationBridge {

struct StorageFields {
	std::uint64_t id;
	std::uint64_t accessHash;
	std::uint64_t volume;
	std::uint64_t messagePeer;
	std::int32_t dc;
	std::int32_t local;
	std::int32_t message;
	std::uint8_t kind;
	std::uint8_t letter;
};

inline constexpr auto kNullBytes = std::uint32_t(0xFFFFFFFF);

} // namespace ImageLocationBridge

extern "C" {

bool tdesktop_image_storage_valid(
	const ImageLocationBridge::StorageFields *location);
std::uint8_t tdesktop_image_storage_encode(
	const ImageLocationBridge::StorageFields *location,
	std::uint32_t referenceSize,
	std::uint8_t (*out)[44]);
bool tdesktop_image_storage_decode(
	const std::uint8_t *bytes,
	std::size_t size,
	ImageLocationBridge::StorageFields *out,
	std::uint32_t *referenceSize,
	std::size_t *referenceOffset);
void tdesktop_image_storage_cache_key(
	const ImageLocationBridge::StorageFields *location,
	std::uint64_t (*out)[2]);
bool tdesktop_image_storage_big_key(
	const ImageLocationBridge::StorageFields *location,
	std::uint64_t (*out)[2]);
bool tdesktop_image_dimensions_encode(
	bool hasFile,
	std::int32_t width,
	std::int32_t height,
	std::uint8_t (*out)[8]);
void tdesktop_image_dimensions_decode(
	const std::uint8_t (*bytes)[8],
	std::int32_t *width,
	std::int32_t *height);

} // extern "C"
