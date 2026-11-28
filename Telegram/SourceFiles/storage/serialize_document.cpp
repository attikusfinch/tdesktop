/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "storage/serialize_document.h"

#include "storage/serialize_document_rust.h"

#include "data/stickers/data_stickers.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "storage/serialize_common.h"
#include "storage/serialize_peer.h"
#include "ui/image/image.h"

#include <type_traits>

namespace Serialize {
namespace {

using DocumentCodec::Field;
using DocumentCodec::StickerAttribute;

bool IsSpecialSet(const Document::StickerSetInfo *info) {
	return info && (info->setId == Data::Stickers::DefaultSetId
		|| info->setId == Data::Stickers::CloudRecentSetId
		|| info->setId == Data::Stickers::CloudRecentAttachedSetId
		|| info->setId == Data::Stickers::FavedSetId
		|| info->setId == Data::Stickers::CustomSetId
		|| info->setId == Data::Stickers::CollectibleSetId);
}

} // namespace

void Document::writeToStream(QDataStream &stream, DocumentData *document) {
	writeOrSize(&stream, document);
}

int Document::writeOrSize(QDataStream *stream, DocumentData *document) {
	struct Context {
		QDataStream *stream;
		DocumentData *document;
		decltype(document->sticker()) sticker;
	};
	auto context = Context{ stream, document, document->sticker() };
	const auto transfer = +[](
			void *opaque,
			Field field,
			std::int32_t value) -> std::int32_t {
		const auto &context = *static_cast<Context*>(opaque);
		const auto document = context.document;
		const auto stream = context.stream;
		const auto fieldValue = [=](const auto &data) -> int {
			if (stream) {
				*stream << data;
				return 0;
			}
			using Type = std::decay_t<decltype(data)>;
			if constexpr (std::is_same_v<Type, QString>) {
				return stringSize(data);
			} else if constexpr (std::is_same_v<Type, QByteArray>) {
				return bytearraySize(data);
			} else {
				return sizeof(Type);
			}
		};
		const auto image = [=](const ImageLocation &location) -> int {
			if (stream) {
				writeImageLocation(*stream, location);
				return 0;
			}
			return imageLocationSize(location);
		};
		switch (field) {
		case Field::Id:
			return fieldValue(quint64(document->id));
		case Field::Access:
			return fieldValue(quint64(document->_access));
		case Field::Date:
			return fieldValue(qint32(document->date));
		case Field::FileReference:
			return fieldValue(document->_fileReference);
		case Field::VersionTag:
			return fieldValue(qint32(value));
		case Field::Version:
			return fieldValue(qint32(value));
		case Field::Name:
			return fieldValue(document->filename());
		case Field::Mime:
			return fieldValue(document->mimeString());
		case Field::Dc:
			return fieldValue(qint32(document->_dc));
		case Field::Size:
			return fieldValue(qint32(uint32(document->size)));
		case Field::Width:
			return fieldValue(qint32(document->dimensions.width()));
		case Field::Height:
			return fieldValue(qint32(document->dimensions.height()));
		case Field::Type:
			return fieldValue(qint32(document->type));
		case Field::Alt:
			return fieldValue(context.sticker->alt);
		case Field::SetType:
			return fieldValue(qint32(value));
		case Field::Duration:
			return fieldValue(qint64(document->hasDuration() ? document->duration() : -1));
		case Field::OldDuration:
			return fieldValue(qint32(0));
		case Field::Premium:
			return fieldValue(qint32(document->isPremiumSticker() || document->isPremiumEmoji()));
		case Field::TextColor:
			return fieldValue(qint32(document->emojiUsesTextColor()));
		case Field::Thumbnail:
			return image(document->thumbnailLocation());
		case Field::ThumbnailSize:
			return fieldValue(qint32(document->thumbnailByteSize()));
		case Field::VideoThumbnail:
			return image(document->videoThumbnailLocation());
		case Field::VideoThumbnailSize:
			return fieldValue(qint32(document->videoThumbnailByteSize()));
		case Field::InlinePath:
			return fieldValue(qint32(document->inlineThumbnailIsPath()));
		case Field::InlineBytes:
			return fieldValue(document->inlineThumbnailBytes());
		}
		return 0;
	};
	const auto sticker = context.sticker;
	return DocumentCodec::tdesktop_storage_document_write_or_size(
		&context,
		transfer,
		stream == nullptr,
		sticker != nullptr,
		document->type == StickerDocument,
		sticker && sticker->setType == Data::StickersType::Emoji,
		sticker && sticker->setType == Data::StickersType::Masks,
		sticker && sticker->set.id);
}

DocumentData *Document::readFromStreamHelper(
		not_null<Main::Session*> session,
		int streamAppVersion,
		QDataStream &stream,
		const StickerSetInfo *info) {
	struct Context {
		QDataStream &stream;
		int appVersion;
		quint64 id = 0, access = 0;
		QString name, mime, alt;
		QByteArray fileReference, inlineThumbnailBytes;
		qint32 date = 0, dc = 0, size = 0, width = 0, height = 0, type = 0;
		qint32 versionTag = 0, version = 0, setType = 0;
		qint64 duration = -1;
		qint32 oldDuration = -1, isPremiumSticker = 0, useTextColor = 0;
		qint32 thumbnailByteSize = 0, videoThumbnailByteSize = 0;
		qint32 inlineThumbnailIsPath = 0;
		std::optional<ImageLocation> thumb;
		std::optional<ImageLocation> videoThumb = ImageLocation();
	};
	auto context = Context{ stream, streamAppVersion };
	const auto read = +[](void *opaque, Field field) -> std::int64_t {
		auto &context = *static_cast<Context*>(opaque);
		auto &stream = context.stream;
		switch (field) {
		case Field::Id:
			stream >> context.id;
			return 0;
		case Field::Access:
			stream >> context.access;
			return 0;
		case Field::Date:
			stream >> context.date;
			return 0;
		case Field::FileReference:
			stream >> context.fileReference;
			return 0;
		case Field::VersionTag:
			stream >> context.versionTag;
			return context.versionTag;
		case Field::Version:
			stream >> context.version;
			return context.version;
		case Field::Name:
			stream >> context.name;
			return 0;
		case Field::Mime:
			stream >> context.mime;
			return 0;
		case Field::Dc:
			stream >> context.dc;
			return 0;
		case Field::Size:
			stream >> context.size;
			return 0;
		case Field::Width:
			stream >> context.width;
			return 0;
		case Field::Height:
			stream >> context.height;
			return 0;
		case Field::Type:
			stream >> context.type;
			return context.type;
		case Field::Alt:
			stream >> context.alt;
			return 0;
		case Field::SetType:
			stream >> context.setType;
			return context.setType;
		case Field::Duration:
			stream >> context.duration;
			return context.duration;
		case Field::OldDuration:
			stream >> context.oldDuration;
			return context.oldDuration;
		case Field::Premium:
			stream >> context.isPremiumSticker;
			return 0;
		case Field::TextColor:
			stream >> context.useTextColor;
			return 0;
		case Field::Thumbnail:
			context.thumb = readImageLocation(context.appVersion, stream);
			return 0;
		case Field::ThumbnailSize:
			stream >> context.thumbnailByteSize;
			return 0;
		case Field::VideoThumbnail:
			context.videoThumb = readImageLocation(context.appVersion, stream);
			return 0;
		case Field::VideoThumbnailSize:
			stream >> context.videoThumbnailByteSize;
			return 0;
		case Field::InlinePath:
			stream >> context.inlineThumbnailIsPath;
			return 0;
		case Field::InlineBytes:
			stream >> context.inlineThumbnailBytes;
			return 0;
		}
		return 0;
	};
	auto duration = std::int64_t(-1);
	const auto attribute = DocumentCodec::tdesktop_storage_document_read(
		&context,
		read,
		streamAppVersion,
		StickerDocument,
		info != nullptr,
		IsSpecialSet(info),
		&duration);
	if (attribute == StickerAttribute::Corrupt) {
		stream.setStatus(QDataStream::ReadCorruptData);
		return nullptr;
	}

	QVector<MTPDocumentAttribute> attributes;
	if (!context.name.isEmpty()) {
		attributes.push_back(MTP_documentAttributeFilename(MTP_string(context.name)));
	}
	switch (attribute) {
	case StickerAttribute::Empty:
		attributes.push_back(MTP_documentAttributeSticker(
			MTP_flags(0),
			MTP_string(context.alt),
			MTP_inputStickerSetEmpty(),
			MTPMaskCoords()));
		break;
	case StickerAttribute::Id:
	case StickerAttribute::Masks:
		attributes.push_back(MTP_documentAttributeSticker(
			MTP_flags((attribute == StickerAttribute::Masks)
				? MTPDdocumentAttributeSticker::Flag::f_mask
				: MTPDdocumentAttributeSticker::Flag(0)),
			MTP_string(context.alt),
			MTP_inputStickerSetID(MTP_long(info->setId), MTP_long(info->accessHash)),
			MTPMaskCoords()));
		break;
	case StickerAttribute::Emoji: {
		using Flag = MTPDdocumentAttributeCustomEmoji::Flag;
		attributes.push_back(MTP_documentAttributeCustomEmoji(
			MTP_flags((context.isPremiumSticker ? Flag(0) : Flag::f_free)
				| (context.useTextColor ? Flag::f_text_color : Flag(0))),
			MTP_string(context.alt),
			MTP_inputStickerSetID(MTP_long(info->setId), MTP_long(info->accessHash))));
	} break;
	case StickerAttribute::None:
	case StickerAttribute::Corrupt:
		break;
	}
	if (context.type == AnimatedDocument) {
		attributes.push_back(MTP_documentAttributeAnimated());
	}
	if (context.width > 0 && context.height > 0) {
		if (duration >= 0) {
			auto flags = MTPDdocumentAttributeVideo::Flags(0);
			if (context.type == RoundVideoDocument) {
				flags |= MTPDdocumentAttributeVideo::Flag::f_round_message;
			}
			attributes.push_back(MTP_documentAttributeVideo(
				MTP_flags(flags),
				MTP_double(duration / 1000.),
				MTP_int(context.width),
				MTP_int(context.height),
				MTPint(), // preload_prefix_size
				MTPdouble(), // video_start_ts
				MTPstring())); // video_codec
		} else {
			attributes.push_back(MTP_documentAttributeImageSize(
				MTP_int(context.width),
				MTP_int(context.height)));
		}
	}

	if ((stream.status() != QDataStream::Ok)
		|| (!context.dc && !context.access)
		|| !context.thumb
		|| !context.videoThumb) {
		stream.setStatus(QDataStream::ReadCorruptData);
		return nullptr;
	}
	const auto storage = std::get_if<StorageFileLocation>(
		&context.thumb->file().data);
	if (context.thumb->valid()
		&& (!storage || !storage->isDocumentThumbnail())) {
		stream.setStatus(QDataStream::ReadCorruptData);
		// We can't convert legacy thumbnail location to modern, because
		// context.size letter ('s' or 'm') is lost, it was not saved in legacy.
		return nullptr;
	}
	return session->data().document(
		context.id,
		context.access,
		context.fileReference,
		context.date,
		attributes,
		context.mime,
		InlineImageLocation{
			context.inlineThumbnailBytes,
			(context.inlineThumbnailIsPath == 1),
		},
		ImageWithLocation{
			.location = *context.thumb,
			.bytesCount = context.thumbnailByteSize
		},
		ImageWithLocation{
			.location = *context.videoThumb,
			.bytesCount = context.videoThumbnailByteSize
		},
		(context.isPremiumSticker == 1),
		context.dc,
		int64(uint32(context.size)));
}

DocumentData *Document::readStickerFromStream(
		not_null<Main::Session*> session,
		int streamAppVersion,
		QDataStream &stream,
		const StickerSetInfo &info) {
	return readFromStreamHelper(session, streamAppVersion, stream, &info);
}

DocumentData *Document::readFromStream(
		not_null<Main::Session*> session,
		int streamAppVersion,
		QDataStream &stream) {
	return readFromStreamHelper(session, streamAppVersion, stream, nullptr);
}

int Document::sizeInStream(DocumentData *document) {
	return writeOrSize(nullptr, document);
}

} // namespace Serialize
