/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Serialize::PeerCodec {

enum class Field : std::int32_t {
	Id,
	VersionTag,
	Version,
	PhotoId,
	Image,
	PhotoVideo,
	First,
	Last,
	Phone,
	Username,
	Access,
	Flags,
	Placeholder,
	Lastseen,
	Contact,
	BotVersion,
	Guest,
	Name,
	Count,
	Date,
	BodyVersion,
	CreatorLow,
	CreatorHigh,
	OldForbidden,
	Invite,
	Width,
	Height,
	Dc,
	Volume,
	Local,
	Secret,
	Reference,
	ImageTag,
	ImageBytes,
	Status,
	ValidId,
};

enum class Kind : std::int32_t {
	Unknown,
	User,
	Chat,
	Channel,
	PeekUserPhone,
};

enum class ImageFormat : std::int32_t {
	Invalid,
	Legacy,
	Modern,
};

struct FlagMapping {
	std::uint64_t saved;
	std::uint64_t current;
};

// Qt transfers each requested field on the original stream. For sizing,
// variable fields report their historical size estimate.
using Transfer = std::uint64_t (*)(void *, Field, std::uint64_t);

extern "C" std::int32_t tdesktop_storage_peer_read_header(
	void *context, Transfer transfer);
extern "C" ImageFormat tdesktop_storage_peer_read_image(
	void *context, Transfer transfer, std::int32_t appVersion);
extern "C" std::int32_t tdesktop_storage_peer_read_body(
	void *context, Transfer transfer, Kind kind,
	std::int32_t appVersion, std::int32_t version);
extern "C" void tdesktop_storage_peer_write_image(
	void *context, Transfer transfer);
extern "C" std::uint32_t tdesktop_storage_peer_image_size(
	std::uint32_t payloadSize);
extern "C" std::uint32_t tdesktop_storage_peer_write_or_size(
	void *context, Transfer transfer, Kind kind,
	std::uint64_t creator, std::int32_t sizing);
extern "C" std::uint64_t tdesktop_storage_peer_creator(
	std::uint32_t low, std::uint32_t high);
extern "C" std::uint64_t tdesktop_storage_peer_flags(
	Kind kind, std::int32_t appVersion, std::uint32_t saved,
	std::uint64_t current, std::int32_t legacyField,
	std::uint64_t left, std::uint64_t forbidden,
	const FlagMapping *mapping, std::uint32_t count);

} // namespace Serialize::PeerCodec
