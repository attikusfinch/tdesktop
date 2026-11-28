/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/flat_map.h"

#include <array>
#include <cstdint>

namespace Data {
namespace AutoDownload {

constexpr auto kMaxBytesLimit = 8000 * int64(512 * 1024);

enum class Source {
	User    = 0x00,
	Group   = 0x01,
	Channel = 0x02,
};

constexpr auto kSourcesCount = 3;

enum class Type {
	Photo                = 0x00,
	AutoPlayVideo        = 0x01,
	VoiceMessage         = 0x02,
	AutoPlayVideoMessage = 0x03,
	Music                = 0x04,
	AutoPlayGIF          = 0x05,
	File                 = 0x06,
};

inline constexpr auto kAutoPlayTypes = {
	Type::AutoPlayVideo,
	Type::AutoPlayVideoMessage,
	Type::AutoPlayGIF,
};

inline constexpr auto kStreamedTypes = {
	Type::VoiceMessage,
	Type::Music,
};

constexpr auto kTypesCount = 7;

enum class Override : char {
	Default    = 0,
	ForceAllow = 1,
	ForceDeny  = 2,
};

class Full {
public:
	void setBytesLimit(Source source, Type type, int64 bytesLimit);

	[[nodiscard]] bool shouldDownload(
		Source source,
		Type type,
		int64 fileSize) const;
	[[nodiscard]] int64 bytesLimit(Source source, Type type) const;

	void setPeerOverride(PeerId peerId, Override value);
	[[nodiscard]] Override peerOverride(PeerId peerId) const;
	void enumeratePeerOverrides(
		Fn<void(PeerId, Override)> callback) const;

	[[nodiscard]] QByteArray serialize() const;
	bool setFromSerialized(const QByteArray &serialized);

	[[nodiscard]] static Full FullDisabled();

private:
	friend struct FullAccess;

	std::array<std::int32_t, kSourcesCount * kTypesCount> _limits = [] {
		auto result = std::array<std::int32_t, kSourcesCount * kTypesCount>();
		result.fill(-1);
		return result;
	}();
	base::flat_map<PeerId, Override> _peerOverrides;

};

void SetDefaultsForSource(Full &data, Source source);
void SetDisabledForSource(Full &data, Source source);
[[nodiscard]] bool HasEnabledTypes(const Full &data, Source source);

[[nodiscard]] bool Should(
	const Full &data,
	not_null<PeerData*> peer,
	not_null<DocumentData*> document);
[[nodiscard]] bool Should(
	const Full &data,
	not_null<DocumentData*> document);
[[nodiscard]] bool Should(
	const Full &data,
	not_null<PeerData*> peer,
	not_null<PhotoData*> photo);

[[nodiscard]] bool ShouldAutoPlay(
	const Full &data,
	not_null<PeerData*> peer,
	not_null<DocumentData*> document);
[[nodiscard]] bool ShouldAutoPlay(
	const Full &data,
	not_null<PeerData*> peer,
	not_null<PhotoData*> photo);

[[nodiscard]] Full WithDisabledAutoPlay(const Full &data);

} // namespace AutoDownload
} // namespace Data
