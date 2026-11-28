/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_types.h"

#include "base/openssl_help.h"
#include "media/media_common.h"
#include "storage/cache/storage_cache_types.h"
#include "ui/image/image_location_bridge.h"
#include "ui/widgets/fields/input_field.h"

namespace Data {
namespace {

constexpr auto kDocumentCacheTag = 0x0000000000000100ULL;
constexpr auto kDocumentCacheMask = 0x00000000000000FFULL;
constexpr auto kDocumentThumbCacheTag = 0x0000000000000200ULL;
constexpr auto kDocumentThumbCacheMask = 0x00000000000000FFULL;
Storage::Cache::Key DownloadHashKey(const QByteArray &url, bool web) {
	std::uint8_t hash[32];
	openssl::Sha256To(bytes::object_as_span(&hash), bytes::make_span(url));
	std::uint64_t key[2];
	tdesktop_image_download_hash_key(web, &hash, &key);
	return { key[0], key[1] };
}

} // namespace

Storage::Cache::Key DocumentCacheKey(int32 dcId, uint64 id) {
	return Storage::Cache::Key{
		Data::kDocumentCacheTag | (uint64(dcId) & Data::kDocumentCacheMask),
		id
	};
}

Storage::Cache::Key DocumentThumbCacheKey(int32 dcId, uint64 id) {
	const auto part = (uint64(dcId) & Data::kDocumentThumbCacheMask);
	return Storage::Cache::Key{
		Data::kDocumentThumbCacheTag | part,
		id
	};
}

Storage::Cache::Key WebDocumentCacheKey(const WebFileLocation &location) {
	return DownloadHashKey(location.url(), true);
}

Storage::Cache::Key UrlCacheKey(const QString &location) {
	return DownloadHashKey(location.toUtf8(), false);
}

Storage::Cache::Key GeoPointCacheKey(const GeoPointLocation &location) {
	const auto fields = ImageLocationBridge::GeoFields(location);
	std::uint64_t key[2];
	tdesktop_image_geo_key(
		&fields,
		uint64(base::SafeRound(std::abs(location.lat + 360.) * 1000000)),
		uint64(base::SafeRound(std::abs(location.lon + 360.) * 1000000)),
		false,
		&key);
	return { key[0], key[1] };
}

Storage::Cache::Key AudioAlbumThumbCacheKey(
		const AudioAlbumThumbLocation &location) {
	std::uint64_t key[2];
	tdesktop_image_album_key(location.documentId, &key);
	return { key[0], key[1] };
}

} // namespace Data

void MessageCursor::fillFrom(not_null<const Ui::InputField*> field) {
	const auto cursor = field->textCursor();
	position = cursor.position();
	anchor = cursor.anchor();
	const auto top = field->scrollTop().current();
	scroll = (top != field->scrollTopMax()) ? top : Ui::kQFixedMax;
}

void MessageCursor::applyTo(not_null<Ui::InputField*> field) {
	auto cursor = field->textCursor();
	cursor.setPosition(anchor, QTextCursor::MoveAnchor);
	cursor.setPosition(position, QTextCursor::KeepAnchor);
	field->setTextCursor(cursor);
	field->scrollTo(scroll);
}

PeerId PeerFromMessage(const MTPmessage &message) {
	return message.match([](const MTPDmessageEmpty &data) {
		return data.vpeer_id() ? peerFromMTP(*data.vpeer_id()) : PeerId(0);
	}, [](const auto &data) {
		return peerFromMTP(data.vpeer_id());
	});
}

MsgId IdFromMessage(const MTPmessage &message) {
	return message.match([](const auto &data) {
		return data.vid().v;
	});
}

TimeId DateFromMessage(const MTPmessage &message) {
	return message.match([](const MTPDmessageEmpty &) {
		return TimeId(0);
	}, [](const auto &message) {
		return message.vdate().v;
	});
}

BusinessShortcutId BusinessShortcutIdFromMessage(
		const MTPmessage &message) {
	return message.match([](const MTPDmessage &data) {
		return data.vquick_reply_shortcut_id().value_or_empty();
	}, [](const auto &) {
		return BusinessShortcutId();
	});
}

bool GoodStickerDimensions(int width, int height) {
	// Show all .webp (except very large ones) as stickers,
	// allow to open them in media viewer to see details.
	constexpr auto kLargestStickerSide = 2560;
	return ::Media::ValidFrameSize(
		width,
		height,
		kLargestStickerSide * kLargestStickerSide);
}
