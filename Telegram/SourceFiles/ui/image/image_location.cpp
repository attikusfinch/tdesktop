/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/image/image_location.h"

#include "ui/image/image_location_bridge.h"

#include "base/overload.h"
#include "data/data_file_origin.h"
#include "data/data_location.h"
#include "main/main_session.h"
#include "platform/platform_specific.h"
#include "storage/cache/storage_cache_types.h"
#include "storage/serialize_common.h"
#include "ui/image/image.h"

#include <QtCore/QBuffer>

#include <cstring>

namespace {

using namespace ImageLocationBridge;

struct DownloadEncoding {
	QByteArray payload;
	std::uint8_t fixed[44];
	std::uint8_t fixedSize = 0;
	bool hasPayload = false;
};

DownloadEncoding EncodeDownload(const DownloadLocation &location) {
	auto result = DownloadEncoding();
	const auto fields = v::match(location.data, [&](const WebFileLocation &data) {
		result.payload = data.url();
		return DownloadFields{ .value = data.accessHash(), .kind = Web };
	}, [&](const PlainUrlLocation &data) {
		result.payload = data.url.toUtf8();
		return DownloadFields{ .kind = Url };
	}, [&](const InMemoryLocation &data) {
		result.payload = data.bytes;
		return DownloadFields{ .kind = Memory };
	}, [](const AudioAlbumThumbLocation &data) {
		return DownloadFields{ .value = data.documentId, .kind = Album };
	}, [](const GeoPointLocation &data) {
		return GeoFields(data);
	}, [](const StorageFileLocation &) -> DownloadFields {
		Unexpected("Variant in EncodeDownload.");
	});
	auto wire = fields;
	result.hasPayload = (wire.kind == Web || wire.kind == Url || wire.kind == Memory);
	// Oversized arrays use the native stream's version-specific behavior.
	wire.byteSize = (std::uint64_t(result.payload.size()) >= kNullBytes)
		? 1
		: std::uint32_t(result.payload.size());
	result.fixedSize = tdesktop_image_download_encode(&wire, &result.fixed);
	return result;
}

void AppendDimensions(QByteArray &bytes, int width, int height) {
	std::uint8_t dimensions[8];
	if (tdesktop_image_dimensions_encode(
			!bytes.isEmpty(), width, height, &dimensions)) {
		bytes.append(reinterpret_cast<const char *>(dimensions),
			sizeof(dimensions));
	}
}

std::optional<std::pair<int, int>> ReadDimensions(
		const QByteArray &bytes) {
	if (bytes.isEmpty()) {
		return std::pair(0, 0);
	} else if (bytes.size() < 8) {
		return std::nullopt;
	}
	std::uint8_t dimensions[8];
	std::memcpy(dimensions, bytes.constData() + bytes.size() - 8, 8);
	auto width = std::int32_t();
	auto height = std::int32_t();
	tdesktop_image_dimensions_decode(&dimensions, &width, &height);
	return std::pair(width, height);
}

MTPInputPeer GenerateInputPeer(
		PeerId id,
		uint64 accessHash,
		PeerId inMessagePeerId,
		int32 inMessageId,
		UserId self) {
	const auto bareId = [&] {
		return peerToBareMTPInt(id);
	};
	if (inMessageId && peerIsUser(inMessagePeerId)) {
		return MTP_inputPeerUserFromMessage(
			GenerateInputPeer(id, accessHash, 0, 0, self),
			MTP_int(inMessageId),
			MTP_long(peerToUser(inMessagePeerId).bare));
	} else if (inMessageId && peerIsChannel(inMessagePeerId)) {
		return MTP_inputPeerChannelFromMessage(
			GenerateInputPeer(id, accessHash, 0, 0, self),
			MTP_int(inMessageId),
			MTP_long(peerToChannel(inMessagePeerId).bare));
	} else if (!id) {
		return MTP_inputPeerEmpty();
	} else if (id == peerFromUser(self)) {
		return MTP_inputPeerSelf();
	} else if (peerIsUser(id)) {
		return MTP_inputPeerUser(bareId(), MTP_long(accessHash));
	} else if (peerIsChat(id)) {
		return MTP_inputPeerChat(bareId());
	} else if (peerIsChannel(id)) {
		return MTP_inputPeerChannel(bareId(), MTP_long(accessHash));
	} else {
		return MTP_inputPeerEmpty();
	}
}

} // namespace

WebFileLocation WebFileLocation::Null;

StorageFileLocation::StorageFileLocation(
	int32 dcId,
	UserId self,
	const MTPInputFileLocation &tl)
: _dcId(dcId) {
	tl.match([&](const MTPDinputFileLocation &data) {
		_type = Type::Legacy;
		_volumeId = data.vvolume_id().v;
		_localId = data.vlocal_id().v;
		_accessHash = data.vsecret().v;
		_fileReference = data.vfile_reference().v;
	}, [&](const MTPDinputEncryptedFileLocation &data) {
		_type = Type::Encrypted;
		_id = data.vid().v;
		_accessHash = data.vaccess_hash().v;
	}, [&](const MTPDinputDocumentFileLocation &data) {
		_type = Type::Document;
		_id = data.vid().v;
		_accessHash = data.vaccess_hash().v;
		_fileReference = data.vfile_reference().v;
		_sizeLetter = data.vthumb_size().v.isEmpty()
			? uint8(0)
			: uint8(data.vthumb_size().v[0]);
	}, [&](const MTPDinputSecureFileLocation &data) {
		_type = Type::Secure;
		_id = data.vid().v;
		_accessHash = data.vaccess_hash().v;
	}, [&](const MTPDinputTakeoutFileLocation &data) {
		_type = Type::Takeout;
	}, [&](const MTPDinputPhotoFileLocation &data) {
		_type = Type::Photo;
		_id = data.vid().v;
		_accessHash = data.vaccess_hash().v;
		_fileReference = data.vfile_reference().v;
		_sizeLetter = data.vthumb_size().v.isEmpty()
			? char(0)
			: data.vthumb_size().v[0];
	}, [&](const MTPDinputPhotoLegacyFileLocation &data) {
		_type = Type::Legacy;
		_volumeId = data.vvolume_id().v;
		_localId = data.vlocal_id().v;
		_accessHash = data.vsecret().v;
		_fileReference = data.vfile_reference().v;
	}, [&](const MTPDinputPeerPhotoFileLocation &data) {
		_type = Type::PeerPhoto;
		const auto fillPeer = base::overload([&](
				const MTPDinputPeerEmpty &data) {
			_id = 0;
		}, [&](const MTPDinputPeerSelf &data) {
			_id = peerFromUser(self).value;
		}, [&](const MTPDinputPeerChat &data) {
			_id = peerFromChat(data.vchat_id()).value;
		}, [&](const MTPDinputPeerUser &data) {
			_id = peerFromUser(data.vuser_id()).value;
			_accessHash = data.vaccess_hash().v;
		}, [&](const MTPDinputPeerChannel &data) {
			_id = peerFromChannel(data.vchannel_id()).value;
			_accessHash = data.vaccess_hash().v;
		});
		data.vpeer().match(fillPeer, [&](
				const MTPDinputPeerUserFromMessage &data) {
			data.vpeer().match(fillPeer, [&](auto &&) {
				// Bad data provided.
				_id = _accessHash = 0;
			});
			_inMessagePeerId = peerFromUser(data.vuser_id());
			_inMessageId = data.vmsg_id().v;
		}, [&](const MTPDinputPeerChannelFromMessage &data) {
			data.vpeer().match(fillPeer, [&](auto &&) {
				// Bad data provided.
				_id = _accessHash = 0;
			});
			_inMessagePeerId = peerFromChannel(data.vchannel_id());
			_inMessageId = data.vmsg_id().v;
		});
		_volumeId = data.vphoto_id().v;
		_sizeLetter = data.is_big() ? 'c' : 'a';

		// _localId place is used in serialization.
		Ensures(_localId == 0);
	}, [&](const MTPDinputStickerSetThumb &data) {
		_type = Type::StickerSetThumb;
		data.vstickerset().match([&](const MTPDinputStickerSetEmpty &data) {
			_id = 0;
		}, [&](const MTPDinputStickerSetID &data) {
			_id = data.vid().v;
			_accessHash = data.vaccess_hash().v;
		}, [&](const auto &data) {
			Unexpected("InputStickerSet type in StorageFileLocation.");
		});
		_volumeId = 0;
		_localId = data.vthumb_version().v;
	}, [&](const MTPDinputGroupCallStream &data) {
		_type = Type::GroupCallStream;
		data.vcall().match([&](const MTPDinputGroupCall &data) {
			_id = data.vid().v;
			_accessHash = data.vaccess_hash().v;
		}, [](const auto &data) {
			Unexpected("slug/msg in inputGroupCallStream.");
		});
		_volumeId = data.vtime_ms().v;
		_localId = data.vscale().v;
		_sizeLetter = uint8(data.vvideo_channel().value_or_empty() & 0x3F)
			| uint8((data.vvideo_quality().value_or_empty() & 0x03) << 6);
	});
}

StorageFileLocation StorageFileLocation::convertToModernPeerPhoto(
		uint64 id,
		uint64 accessHash,
		uint64 photoId) const {
	if (_type != Type::Legacy && _type != Type::PeerPhoto) {
		return *this;
	} else if (!photoId) {
		return StorageFileLocation();
	}

	auto result = *this;
	result._type = Type::PeerPhoto;
	result._id = id;
	result._accessHash = accessHash;
	result._sizeLetter = uint8('a');
	result._volumeId = photoId;
	result._localId = 0;
	result._inMessagePeerId = 0;
	result._inMessageId = 0;
	return result;
}

int32 StorageFileLocation::dcId() const {
	return _dcId;
}

uint64 StorageFileLocation::objectId() const {
	return _id;
}

MTPInputFileLocation StorageFileLocation::tl(UserId self) const {
	switch (_type) {
	case Type::Legacy:
		return MTP_inputFileLocation(
			MTP_long(_volumeId),
			MTP_int(_localId),
			MTP_long(_accessHash),
			MTP_bytes(_fileReference));

	case Type::Encrypted:
		return MTP_inputSecureFileLocation(
			MTP_long(_id),
			MTP_long(_accessHash));

	case Type::Document:
		return MTP_inputDocumentFileLocation(
			MTP_long(_id),
			MTP_long(_accessHash),
			MTP_bytes(_fileReference),
			MTP_string(_sizeLetter
				? std::string(1, char(_sizeLetter))
				: std::string()));

	case Type::Secure:
		return MTP_inputSecureFileLocation(
			MTP_long(_id),
			MTP_long(_accessHash));

	case Type::Takeout:
		return MTP_inputTakeoutFileLocation();

	case Type::Photo:
		return MTP_inputPhotoFileLocation(
			MTP_long(_id),
			MTP_long(_accessHash),
			MTP_bytes(_fileReference),
			MTP_string(std::string(1, char(_sizeLetter))));

	case Type::PeerPhoto:
		return MTP_inputPeerPhotoFileLocation(
			MTP_flags((_sizeLetter == 'c')
				? MTPDinputPeerPhotoFileLocation::Flag::f_big
				: MTPDinputPeerPhotoFileLocation::Flag(0)),
			GenerateInputPeer(
				PeerId(_id),
				_accessHash,
				_inMessagePeerId,
				_inMessageId,
				self),
			MTP_long(_volumeId));

	case Type::StickerSetThumb:
		return MTP_inputStickerSetThumb(
			MTP_inputStickerSetID(MTP_long(_id), MTP_long(_accessHash)),
			MTP_int(_localId));

	case Type::GroupCallStream:
		return MTP_inputGroupCallStream(
			MTP_flags((_sizeLetter != 0)
				? (MTPDinputGroupCallStream::Flag::f_video_channel
					| MTPDinputGroupCallStream::Flag::f_video_quality)
				: MTPDinputGroupCallStream::Flag(0)),
			MTP_inputGroupCall(MTP_long(_id), MTP_long(_accessHash)),
			MTP_long(_volumeId),
			MTP_int(_localId),
			MTP_int(_sizeLetter & 0x3F),
			MTP_int((_sizeLetter >> 6) & 0x03));

	}
	Unexpected("Type in StorageFileLocation::tl.");
}

ImageLocationBridge::StorageFields StorageFileLocation::storageFields() const {
	return {
		.id = _id,
		.accessHash = _accessHash,
		.volume = _volumeId,
		.messagePeer = _inMessagePeerId.value,
		.dc = _dcId,
		.local = _localId,
		.message = std::int32_t(_inMessageId),
		.kind = std::uint8_t(_type),
		.letter = _sizeLetter,
	};
}

QByteArray StorageFileLocation::serialize() const {
	const auto fields = storageFields();
	std::uint8_t prefix[44];
	const auto size = _fileReference.isNull()
		? ImageLocationBridge::kNullBytes
		: std::uint32_t(_fileReference.size());
	const auto encoded = tdesktop_image_storage_encode(&fields, size, &prefix);
	if (!encoded) {
		return QByteArray();
	}
	Assert(encoded == 1);
	auto result = QByteArray();
	// Qt owns the size-limit behavior when the legacy length cannot fit.
	if (_fileReference.size() >= ImageLocationBridge::kNullBytes) {
		result.append(reinterpret_cast<const char *>(prefix), 40);
		auto buffer = QBuffer(&result);
		buffer.open(QIODevice::WriteOnly | QIODevice::Append);
		auto stream = QDataStream(&buffer);
		stream.setVersion(QDataStream::Qt_5_1);
		stream << _fileReference;
		return result;
	}
	result.reserve(sizeof(prefix) + _fileReference.size());
	result.append(reinterpret_cast<const char *>(prefix), sizeof(prefix));
	result.append(_fileReference);
	return result;
}

int StorageFileLocation::serializeSize() const {
	return valid()
		? int(sizeof(uint64) * 5 + Serialize::bytearraySize(_fileReference))
		: 0;
}

std::optional<StorageFileLocation> StorageFileLocation::FromSerialized(
		const QByteArray &serialized) {
	if (serialized.isEmpty()) {
		return StorageFileLocation();
	}
	auto fields = ImageLocationBridge::StorageFields();
	auto length = std::uint32_t();
	auto offset = std::size_t();
	if (!tdesktop_image_storage_decode(
			reinterpret_cast<const std::uint8_t *>(serialized.constData()),
			serialized.size(),
			&fields,
			&length,
			&offset)) {
		return std::nullopt;
	}
	auto result = StorageFileLocation();
	result._dcId = fields.dc;
	result._type = Type(fields.kind);
	result._sizeLetter = fields.letter;
	result._localId = fields.local;
	result._id = fields.id;
	result._accessHash = fields.accessHash;
	result._volumeId = fields.volume;
	result._inMessagePeerId = PeerId(fields.messagePeer);
	result._inMessageId = fields.message;
	if (!length) {
		// Match the zero-length QByteArray extraction in QDataStream.
		result._fileReference.resize(0);
		(void)result._fileReference.data();
	} else if (length != ImageLocationBridge::kNullBytes) {
		result._fileReference = QByteArray(
			serialized.constData() + offset,
			length);
	}
	return result;
}

StorageFileLocation::Type StorageFileLocation::type() const {
	return _type;
}

bool StorageFileLocation::valid() const {
	const auto fields = storageFields();
	return tdesktop_image_storage_valid(&fields);
}

bool StorageFileLocation::isLegacy() const {
	return (_type == Type::Legacy);
}

bool StorageFileLocation::isDocumentThumbnail() const {
	return (_type == Type::Document) && (_sizeLetter != 0);
}

Storage::Cache::Key StorageFileLocation::cacheKey() const {
	const auto fields = storageFields();
	std::uint64_t key[2];
	tdesktop_image_storage_cache_key(&fields, &key);
	return { key[0], key[1] };
}

Storage::Cache::Key StorageFileLocation::bigFileBaseCacheKey() const {
	const auto fields = storageFields();
	std::uint64_t key[2];
	if (tdesktop_image_storage_big_key(&fields, &key)) {
		Ensures((key[1] & ((_type == Type::Document) ? 0x1FF : 0xFF)) == 0);
		return { key[0], key[1] };
	}
	if (_type <= Type::GroupCallStream) {
		Unexpected("Not implemented file location type.");
	}
	Unexpected("Invalid file location type.");
}

QByteArray StorageFileLocation::fileReference() const {
	return _fileReference;
}

bool StorageFileLocation::refreshFileReference(
		const Data::UpdatedFileReferences &updates) {
	const auto i = (_type == Type::Document)
		? updates.data.find(Data::DocumentFileLocationId{ _id })
		: (_type == Type::Photo)
		? updates.data.find(Data::PhotoFileLocationId{ _id })
		: end(updates.data);
	return (i != end(updates.data))
		? refreshFileReference(i->second)
		: false;
}

bool StorageFileLocation::refreshFileReference(const QByteArray &data) {
	if (data.isEmpty() || _fileReference == data) {
		return false;
	}
	_fileReference = data;
	return true;
}

const StorageFileLocation &StorageFileLocation::Invalid() {
	static auto result = StorageFileLocation();
	return result;
}

bool operator==(const StorageFileLocation &a, const StorageFileLocation &b) {
	const auto valid = a.valid();
	if (valid != b.valid()) {
		return false;
	} else if (!valid) {
		return true;
	}
	const auto type = a._type;
	if (type != b._type) {
		return false;
	}

	using Type = StorageFileLocation::Type;
	switch (type) {
	case Type::Legacy:
		return (a._dcId == b._dcId)
			&& (a._volumeId == b._volumeId)
			&& (a._localId == b._localId);

	case Type::Encrypted:
	case Type::Secure:
		return (a._dcId == b._dcId) && (a._id == b._id);

	case Type::Photo:
	case Type::Document:
		return (a._dcId == b._dcId)
			&& (a._id == b._id)
			&& (a._sizeLetter == b._sizeLetter);

	case Type::Takeout:
		return true;

	case Type::PeerPhoto:
		return (a._dcId == b._dcId)
			&& (a._volumeId == b._volumeId)
			&& (a._localId == b._localId)
			&& (a._id == b._id)
			&& (a._sizeLetter == b._sizeLetter);

	case Type::StickerSetThumb:
		return (a._dcId == b._dcId)
			&& (a._volumeId == b._volumeId)
			&& (a._localId == b._localId)
			&& (a._id == b._id);

	case Type::GroupCallStream:
		return (a._dcId == b._dcId)
			&& (a._id == b._id)
			&& (a._localId == b._localId)
			&& (a._sizeLetter == b._sizeLetter);
	};
	Unexpected("Type in StorageFileLocation::operator==.");
}

bool operator<(const StorageFileLocation &a, const StorageFileLocation &b) {
	const auto valid = a.valid();
	if (valid != b.valid()) {
		return !valid;
	} else if (!valid) {
		return false;
	}
	const auto type = a._type;
	if (type != b._type) {
		return (type < b._type);
	}

	using Type = StorageFileLocation::Type;
	switch (type) {
	case Type::Legacy:
		return std::tie(a._localId, a._volumeId, a._dcId)
			< std::tie(b._localId, b._volumeId, b._dcId);

	case Type::Encrypted:
	case Type::Secure:
		return std::tie(a._id, a._dcId) < std::tie(b._id, b._dcId);

	case Type::Photo:
	case Type::Document:
		return std::tie(a._id, a._dcId, a._sizeLetter)
			< std::tie(b._id, b._dcId, b._sizeLetter);

	case Type::Takeout:
		return false;

	case Type::PeerPhoto:
		return std::tie(
			a._id,
			a._sizeLetter,
			a._localId,
			a._volumeId,
			a._dcId)
			< std::tie(
				b._id,
				b._sizeLetter,
				b._localId,
				b._volumeId,
				b._dcId);

	case Type::StickerSetThumb:
		return std::tie(a._id, a._localId, a._volumeId, a._dcId)
			< std::tie(b._id, b._localId, b._volumeId, b._dcId);

	case Type::GroupCallStream:
		return std::tie(a._id, a._localId, a._dcId, a._sizeLetter)
			< std::tie(b._id, b._localId, b._dcId, b._sizeLetter);
	};
	Unexpected("Type in StorageFileLocation::operator==.");
}

InMemoryKey inMemoryKey(const StorageFileLocation &location) {
	const auto key = location.cacheKey();
	return { key.high, key.low };
}

InMemoryKey inMemoryKey(const WebFileLocation &location) {
	auto result = InMemoryKey();
	const auto &url = location.url();
	const auto sha = hashSha1(url.data(), url.size());
	bytes::copy(
		bytes::object_as_span(&result),
		bytes::make_span(sha).subspan(0, sizeof(result)));
	return result;
}

InMemoryKey inMemoryKey(const GeoPointLocation &location) {
	const auto fields = GeoFields(location);
	std::uint64_t key[2];
	tdesktop_image_geo_key(
		&fields,
		uint64(base::SafeRound(std::abs(location.lat + 360.) * 1000000)),
		uint64(base::SafeRound(std::abs(location.lon + 360.) * 1000000)),
		true,
		&key);
	return { key[0], key[1] };
}

InMemoryKey inMemoryKey(const PlainUrlLocation &location) {
	auto result = InMemoryKey();
	const auto &url = location.url;
	const auto sha = hashSha1(url.data(), url.size() * sizeof(QChar));
	bytes::copy(
		bytes::object_as_span(&result),
		bytes::make_span(sha).subspan(0, sizeof(result)));
	return result;
}

InMemoryKey inMemoryKey(const AudioAlbumThumbLocation &location) {
	const auto key = Data::AudioAlbumThumbCacheKey(location);
	return { key.high, key.low };
}

InMemoryKey inMemoryKey(const InMemoryLocation &location) {
	auto result = InMemoryKey();
	const auto &data = location.bytes;
	const auto sha = hashSha1(data.data(), data.size());
	bytes::copy(
		bytes::object_as_span(&result),
		bytes::make_span(sha).subspan(0, sizeof(result)));
	return result;
}

InMemoryKey inMemoryKey(const DownloadLocation &location) {
	return v::match(location.data, [](const auto &data) {
		return inMemoryKey(data);
	});
}

StorageImageLocation::StorageImageLocation(
	const StorageFileLocation &file,
	int width,
	int height)
: _file(file)
, _width(width)
, _height(height) {
}

QByteArray StorageImageLocation::serialize() const {
	auto result = _file.serialize();
	AppendDimensions(result, _width, _height);
	return result;
}

int StorageImageLocation::serializeSize() const {
	const auto partial = _file.serializeSize();
	return (partial > 0 || _width > 0 || _height > 0)
		? (partial + 2 * sizeof(qint32))
		: 0;
}

std::optional<StorageImageLocation> StorageImageLocation::FromSerialized(
		const QByteArray &serialized) {
	if (const auto file = StorageFileLocation::FromSerialized(serialized)) {
		if (const auto dimensions = ReadDimensions(serialized)) {
			return StorageImageLocation(*file, dimensions->first, dimensions->second);
		}
	}
	return std::nullopt;
}

QByteArray DownloadLocation::serialize() const {
	if (v::is<StorageFileLocation>(data)) {
		return v::get<StorageFileLocation>(data).serialize();
	}
	const auto encoding = EncodeDownload(*this);
	if (!encoding.fixedSize) {
		return {};
	}
	const auto fixed = reinterpret_cast<const char *>(encoding.fixed);
	if (!encoding.hasPayload) {
		return QByteArray(fixed, encoding.fixedSize);
	}
	if (std::uint64_t(encoding.payload.size()) >= kNullBytes) {
		auto result = QByteArray(fixed, 4);
		auto buffer = QBuffer(&result);
		buffer.open(QIODevice::WriteOnly | QIODevice::Append);
		auto stream = QDataStream(&buffer);
		stream.setVersion(QDataStream::Qt_5_1);
		stream << encoding.payload;
		if (v::is<WebFileLocation>(data)) {
			stream << quint64(v::get<WebFileLocation>(data).accessHash());
		}
		return result;
	}
	auto result = QByteArray();
	result.reserve(encoding.fixedSize + encoding.payload.size());
	result.append(fixed, 8);
	result.append(encoding.payload);
	result.append(fixed + 8, encoding.fixedSize - 8);
	return result;
}

int DownloadLocation::serializeSize() const {
	if (v::is<StorageFileLocation>(data)) {
		return v::get<StorageFileLocation>(data).serializeSize();
	}
	const auto encoding = EncodeDownload(*this);
	return encoding.fixedSize
		? int(std::uint64_t(encoding.fixedSize) + encoding.payload.size())
		: 0;
}

std::optional<DownloadLocation> DownloadLocation::FromSerialized(
		const QByteArray &serialized) {
	auto fields = DownloadFields();
	const auto status = tdesktop_image_download_decode(
		reinterpret_cast<const std::uint8_t *>(serialized.constData()),
		serialized.size(),
		&fields);
	if (status == 0) {
		const auto storage = StorageFileLocation::FromSerialized(serialized);
		return storage
			? std::make_optional(DownloadLocation{ *storage })
			: std::nullopt;
	} else if (status != 2) {
		return std::nullopt;
	}
	const auto payload = [&] {
		if (fields.byteSize == kNullBytes) {
			return QByteArray();
		}
		if (!fields.byteSize) {
			// Stream extraction calls resize and data even for length zero.
			auto empty = QByteArray();
			empty.resize(0);
			(void)empty.data();
			return empty;
		}
		return QByteArray(serialized.constData() + 8, fields.byteSize);
	};
	switch (fields.kind) {
	case Web:
		return DownloadLocation{ WebFileLocation(payload(), fields.value) };
	case Geo:
		return DownloadLocation{ GeoPointLocation{
			.lat = fields.lat,
			.lon = fields.lon,
			.access = fields.value,
			.width = fields.width,
			.height = fields.height,
			.zoom = fields.zoom,
			.scale = fields.scale,
		} };
	case Url:
		return DownloadLocation{ PlainUrlLocation{ base::FromUtf8Safe(payload()) } };
	case Memory:
		return DownloadLocation{ InMemoryLocation{ payload() } };
	case Album:
		return DownloadLocation{ AudioAlbumThumbLocation{ fields.value } };
	}
	return std::nullopt;
}

DownloadLocation DownloadLocation::convertToModernPeerPhoto(
		uint64 id,
		uint64 accessHash,
		uint64 photoId) const {
	if (!v::is<StorageFileLocation>(data)) {
		return *this;
	}
	auto &file = v::get<StorageFileLocation>(data);
	return DownloadLocation{
		file.convertToModernPeerPhoto(id, accessHash, photoId)
	};
}

Storage::Cache::Key DownloadLocation::cacheKey() const {
	return v::match(data, [](const GeoPointLocation &data) {
		return Data::ValidGeoCoordinates(data.lat, data.lon)
			? Data::GeoPointCacheKey(data)
			: Storage::Cache::Key();
	}, [](const StorageFileLocation &data) {
		return data.valid()
			? data.cacheKey()
			: Storage::Cache::Key();
	}, [](const WebFileLocation &data) {
		return data.isNull()
			? Storage::Cache::Key()
			: Data::WebDocumentCacheKey(data);
	}, [](const PlainUrlLocation &data) {
		return data.url.isEmpty()
			? Storage::Cache::Key()
			: Data::UrlCacheKey(data.url);
	}, [](const AudioAlbumThumbLocation &data) {
		return Data::AudioAlbumThumbCacheKey(data);
	}, [](const InMemoryLocation &data) {
		return Storage::Cache::Key();
	});
}

Storage::Cache::Key DownloadLocation::bigFileBaseCacheKey() const {
	return v::is<StorageFileLocation>(data)
		? v::get<StorageFileLocation>(data).bigFileBaseCacheKey()
		: Storage::Cache::Key();
}

bool DownloadLocation::valid() const {
	if (v::is<StorageFileLocation>(data)) {
		return v::get<StorageFileLocation>(data).valid();
	}
	const auto fields = v::match(data, [](const GeoPointLocation &data) {
		return GeoFields(data);
	}, [](const WebFileLocation &data) {
		return DownloadFields{ .byteSize = !data.isNull(), .kind = Web };
	}, [](const PlainUrlLocation &data) {
		return DownloadFields{ .byteSize = !data.url.isEmpty(), .kind = Url };
	}, [](const AudioAlbumThumbLocation &data) {
		return DownloadFields{ .value = data.documentId, .kind = Album };
	}, [](const InMemoryLocation &data) {
		return DownloadFields{ .byteSize = !data.bytes.isEmpty(), .kind = Memory };
	}, [](const StorageFileLocation &) -> DownloadFields {
		Unexpected("Variant in DownloadLocation::valid.");
	});
	return tdesktop_image_download_valid(&fields);
}

bool DownloadLocation::isLegacy() const {
	return v::is<StorageFileLocation>(data)
		? v::get<StorageFileLocation>(data).isLegacy()
		: false;
}

QByteArray DownloadLocation::fileReference() const {
	if (!v::is<StorageFileLocation>(data)) {
		return QByteArray();
	}
	return v::get<StorageFileLocation>(data).fileReference();
}

bool DownloadLocation::refreshFileReference(const QByteArray &data) {
	if (!v::is<StorageFileLocation>(this->data)) {
		return false;
	}
	auto &file = v::get<StorageFileLocation>(this->data);
	return file.refreshFileReference(data);
}

bool DownloadLocation::refreshFileReference(
	const Data::UpdatedFileReferences &updates) {
	if (!v::is<StorageFileLocation>(data)) {
		return false;
	}
	auto &file = v::get<StorageFileLocation>(data);
	return file.refreshFileReference(updates);
}

ImageLocation::ImageLocation(
	const DownloadLocation &file,
	int width,
	int height)
: _file(file)
, _width(width)
, _height(height) {
}

QByteArray ImageLocation::serialize() const {
	auto result = _file.serialize();
	AppendDimensions(result, _width, _height);
	return result;
}

int ImageLocation::serializeSize() const {
	const auto partial = _file.serializeSize();
	return (partial > 0 || _width > 0 || _height > 0)
		? (partial + 2 * sizeof(qint32))
		: 0;
}

std::optional<ImageLocation> ImageLocation::FromSerialized(
		const QByteArray &serialized) {
	if (const auto file = DownloadLocation::FromSerialized(serialized)) {
		if (const auto dimensions = ReadDimensions(serialized)) {
			return ImageLocation(*file, dimensions->first, dimensions->second);
		}
	}
	return std::nullopt;
}
