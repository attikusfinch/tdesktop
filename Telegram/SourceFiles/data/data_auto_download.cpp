/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_auto_download.h"

#include "data/data_auto_download_rust.h"

#include "data/data_document.h"
#include "data/data_peer.h"
#include "data/data_photo.h"

#include <QtCore/QBuffer>

#include <algorithm>

namespace Data {
namespace AutoDownload {

struct FullAccess {
	static const auto &Limits(const Full &data) {
		return data._limits;
	}
	static auto &Limits(Full &data) {
		return data._limits;
	}
};

namespace {

constexpr auto kVersion = 3;

static_assert(kSourcesCount == 3 && kTypesCount == 7);
static_assert(kMaxBytesLimit == 4194304000LL);
static_assert(int(Source::User) == 0 && int(Source::Group) == 1
	&& int(Source::Channel) == 2);
static_assert(int(Type::Photo) == 0 && int(Type::AutoPlayVideo) == 1
	&& int(Type::VoiceMessage) == 2 && int(Type::AutoPlayVideoMessage) == 3
	&& int(Type::Music) == 4 && int(Type::AutoPlayGIF) == 5
	&& int(Type::File) == 6);
static_assert(int(Override::Default) == 0 && int(Override::ForceAllow) == 1
	&& int(Override::ForceDeny) == 2);

int SourceIndex(Source source) {
	const auto index = static_cast<int>(source);
	Expects(index >= 0 && index < kSourcesCount);
	return index;
}

int TypeIndex(Type type) {
	const auto index = static_cast<int>(type);
	Expects(index >= 0 && index < kTypesCount);
	return index;
}

const std::int32_t *Row(const Full &data, Source source) {
	return FullAccess::Limits(data).data() + SourceIndex(source) * kTypesCount;
}

std::int32_t *Row(Full &data, Source source) {
	return FullAccess::Limits(data).data() + SourceIndex(source) * kTypesCount;
}

Source SourceFromPeer(not_null<PeerData*> peer) {
	if (peer->isUser()) {
		return Source::User;
	} else if (peer->isChat() || peer->isMegagroup()) {
		return Source::Group;
	} else {
		return Source::Channel;
	}
}

std::uint32_t DocumentFlags(not_null<DocumentData*> document) {
	return (document->sticker() ? Rust::kSticker : 0U)
		| (document->isGifv() ? Rust::kGifv : 0U)
		| (document->isVoiceMessage() ? Rust::kVoice : 0U)
		| (document->isVideoMessage() ? Rust::kVideoMessage : 0U)
		| (document->isSong() ? Rust::kSong : 0U)
		| (document->isVideoFile() ? Rust::kVideo : 0U);
}

bool Decide(
		const Full &data,
		not_null<PeerData*> peer,
		std::uint32_t media,
		std::uint32_t flags,
		int64 size) {
	const auto source = SourceFromPeer(peer);
	return tg_auto_download_media(
		Row(data, source),
		int(source),
		int(data.peerOverride(peer->id)),
		media,
		flags,
		size);
}

} // namespace

void SetDefaultsForSource(Full &data, Source source) {
	tg_auto_download_defaults(Row(data, source), SourceIndex(source));
}

void SetDisabledForSource(Full &data, Source source) {
	std::fill_n(Row(data, source), kTypesCount, 0);
}

bool HasEnabledTypes(const Full &data, Source source) {
	return tg_auto_download_has_enabled(Row(data, source), SourceIndex(source));
}

void Full::setBytesLimit(Source source, Type type, int64 bytesLimit) {
	Expects(bytesLimit >= 0 && bytesLimit <= kMaxBytesLimit);
	Row(*this, source)[TypeIndex(type)] = int32(uint32(bytesLimit));
}

bool Full::shouldDownload(Source source, Type type, int64 fileSize) const {
	if (type == Type::VoiceMessage || type == Type::Music) {
		// These types used to short-circuit even for an invalid source.
		return false;
	}
	return tg_auto_download_should(
		Row(*this, source), SourceIndex(source), TypeIndex(type), fileSize);
}

int64 Full::bytesLimit(Source source, Type type) const {
	return tg_auto_download_limit(
		Row(*this, source), SourceIndex(source), TypeIndex(type));
}

void Full::setPeerOverride(PeerId peerId, Override value) {
	if (value == Override::Default) {
		_peerOverrides.remove(peerId);
	} else {
		_peerOverrides[peerId] = value;
	}
}

Override Full::peerOverride(PeerId peerId) const {
	const auto i = _peerOverrides.find(peerId);
	return (i != end(_peerOverrides)) ? i->second : Override::Default;
}

void Full::enumeratePeerOverrides(
		Fn<void(PeerId, Override)> callback) const {
	for (const auto &[peerId, value] : _peerOverrides) {
		callback(peerId, value);
	}
}

QByteArray Full::serialize() const {
	auto result = QByteArray();
	auto size = sizeof(qint8);
	size += kSourcesCount * kTypesCount * sizeof(qint32);
	size += sizeof(qint32);
	size += _peerOverrides.size() * (sizeof(quint64) + sizeof(qint8));
	result.reserve(size);
	{
		auto buffer = QBuffer(&result);
		buffer.open(QIODevice::WriteOnly);
		auto stream = QDataStream(&buffer);
		stream << qint8(kVersion);
		for (const auto limit : _limits) {
			stream << qint32(limit);
		}
		stream << qint32(_peerOverrides.size());
		for (const auto &[peerId, override] : _peerOverrides) {
			stream
				<< SerializePeerId(peerId)
				<< qint8(static_cast<char>(override));
		}
	}
	return result;
}

bool Full::setFromSerialized(const QByteArray &serialized) {
	if (serialized.isEmpty()) {
		return false;
	}

	auto stream = QDataStream(serialized);
	auto version = qint8();
	stream >> version;
	if (stream.status() != QDataStream::Ok
		|| !tg_auto_download_supported_version(version)) {
		return false;
	}
	auto temp = Full();
	for (auto &limit : temp._limits) {
		auto value = qint32();
		stream >> value;
		limit = value;
	}
	// Older readers accepted a short limit table, retaining the zeroes
	// left by QDataStream's failed reads.
	if (!tg_auto_download_normalize(temp._limits.data(), version)) {
		return false;
	}
	if (version >= kVersion && !stream.atEnd()) {
		auto count = qint32();
		stream >> count;
		if (stream.status() != QDataStream::Ok || count < 0) {
			return false;
		}
		for (auto i = 0; i != count; ++i) {
			auto serializedPeerId = quint64();
			auto rawOverride = qint8();
			stream >> serializedPeerId >> rawOverride;
			if (stream.status() != QDataStream::Ok) {
				return false;
			}
			const auto value = static_cast<Override>(
				tg_auto_download_decode_override(rawOverride));
			if (value != Override::Default) {
				temp.setPeerOverride(
					DeserializePeerId(serializedPeerId),
					value);
			}
		}
	}
	_limits = temp._limits;
	_peerOverrides = std::move(temp._peerOverrides);
	return true;
}

Full Full::FullDisabled() {
	auto result = Full();
	result._limits.fill(0);
	return result;
}

bool Should(
		const Full &data,
		not_null<PeerData*> peer,
		not_null<DocumentData*> document) {
	return Decide(
		data, peer, Rust::kDocument, DocumentFlags(document), document->size);
}

bool Should(
		const Full &data,
		not_null<DocumentData*> document) {
	return tg_auto_download_document_without_peer(
		FullAccess::Limits(data).data(), DocumentFlags(document), document->size);
}

bool Should(
		const Full &data,
		not_null<PeerData*> peer,
		not_null<PhotoData*> photo) {
	return Decide(
		data, peer, Rust::kPhoto, 0, photo->imageByteSize(PhotoSize::Large));
}

bool ShouldAutoPlay(
		const Full &data,
		not_null<PeerData*> peer,
		not_null<DocumentData*> document) {
	return Decide(
		data, peer, Rust::kPlayDocument, DocumentFlags(document), document->size);
}

bool ShouldAutoPlay(
		const Full &data,
		not_null<PeerData*> peer,
		not_null<PhotoData*> photo) {
	const auto hasVideo = photo->hasVideo();
	return Decide(
		data,
		peer,
		Rust::kPlayPhoto,
		hasVideo ? Rust::kHasVideo : 0,
		hasVideo ? photo->videoByteSize(PhotoSize::Large) : 0);
}

Full WithDisabledAutoPlay(const Full &data) {
	auto result = data;
	tg_auto_download_disable_autoplay(FullAccess::Limits(result).data());
	auto toClear = std::vector<PeerId>();
	data.enumeratePeerOverrides([&](PeerId id, Override value) {
		if (value == Override::ForceAllow) {
			toClear.push_back(id);
		}
	});
	for (const auto id : toClear) {
		result.setPeerOverride(id, Override::Default);
	}
	return result;
}

} // namespace AutoDownload
} // namespace Data
