/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/scene/scene_draft.h"

#include "editor/scene/scene_draft_rust.h"

#include "data/data_channel.h"
#include "data/data_document.h"
#include "editor/scene/scene.h"
#include "editor/scene/scene_item_image.h"
#include "editor/scene/scene_item_line.h"
#include "editor/scene/scene_item_link.h"
#include "editor/scene/scene_item_location.h"
#include "editor/scene/scene_item_message.h"
#include "editor/scene/scene_item_reaction.h"
#include "editor/scene/scene_item_shape.h"
#include "editor/scene/scene_item_sticker.h"
#include "editor/scene/scene_item_text.h"
#include "editor/scene/scene_item_video.h"
#include "editor/scene/scene_item_weather.h"
#include "editor/editor_message_source.h"
#include "editor/photo_editor_common.h"
#include "history/history.h"
#include "history/history_item.h"
#include "mtproto/core_types.h"

#include <QtCore/QCryptographicHash>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace Editor {
namespace {

using namespace SceneDraftRust;

constexpr auto kNoFile = -1;

static_assert(int(LinkStyle::Framed) == 0 && int(LinkStyle::Plain) == 3);

[[nodiscard]] Kind SceneKind(int type) {
	switch (type) {
	case ItemSticker::Type: return Kind::Sticker;
	case ItemText::Type: return Kind::Text;
	case ItemShape::Type: return Kind::Shape;
	case ItemImage::Type: return Kind::Image;
	case ItemLine::Type: return Kind::Line;
	case ItemMessage::Type: return Kind::Message;
	case ItemVideo::Type: return Kind::Video;
	case ItemLink::Type: return Kind::Link;
	case ItemReaction::Type: return Kind::Reaction;
	case ItemLocation::Type: return Kind::Location;
	case ItemWeather::Type: return Kind::Weather;
	}
	return Kind::Unknown;
}

[[nodiscard]] bool IncludeInDraft(NumberedItem &item) {
	const auto normal = item.isNormalStatus();
	return tdesktop_editor_scene_draft_include(
		normal,
		normal && item.asAction());
}

[[nodiscard]] QJsonArray SerializePlacement(
		const ItemBase::Placement &placement) {
	return QJsonArray{
		placement.position.x(),
		placement.position.y(),
		placement.rotation,
		placement.scale,
		placement.zValue,
		placement.size,
		placement.aspectRatio,
		placement.flipped ? 1 : 0,
	};
}

[[nodiscard]] ItemBase::Placement DeserializePlacement(
		const QJsonArray &array) {
	const auto &defaults = *tdesktop_editor_scene_draft_parse_defaults();
	auto result = ItemBase::Placement();
	if (!tdesktop_editor_scene_draft_has_placement(array.size())) {
		return result;
	}
	result.position = QPointF(
		array.at(0).toDouble(),
		array.at(1).toDouble());
	result.rotation = array.at(2).toDouble();
	result.scale = array.at(3).toDouble(defaults.unit);
	result.zValue = array.at(4).toDouble();
	result.size = array.at(5).toDouble();
	result.aspectRatio = array.at(6).toDouble(defaults.unit);
	result.flipped = (array.size() > 7)
		&& tdesktop_editor_scene_draft_flipped(array.at(7).toInt());
	return result;
}

[[nodiscard]] QJsonArray SerializePoint(QPointF point) {
	return QJsonArray{ point.x(), point.y() };
}

[[nodiscard]] QPointF DeserializePoint(const QJsonArray &array) {
	return (array.size() == 2)
		? QPointF(array.at(0).toDouble(), array.at(1).toDouble())
		: QPointF();
}

[[nodiscard]] QString SerializeColor(const QColor &color) {
	return color.isValid() ? color.name(QColor::HexArgb) : QString();
}

[[nodiscard]] QColor DeserializeColor(const QString &name) {
	return QColor(name);
}

[[nodiscard]] QJsonObject SerializeReactionId(Data::ReactionId id) {
	if (const auto custom = id.custom()) {
		return { { u"custom"_q, qint64(custom) } };
	}
	return { { u"emoji"_q, id.emoji() } };
}

[[nodiscard]] Data::ReactionId DeserializeReactionId(
		const QJsonObject &object) {
	const auto custom = DocumentId(object[u"custom"_q].toInteger());
	if (custom) {
		return Data::ReactionId{ custom };
	}
	return Data::ReactionId{ object[u"emoji"_q].toString() };
}

[[nodiscard]] QJsonObject SerializeLinkPreview(const LinkPreview &preview) {
	return {
		{ u"url"_q, preview.url },
		{ u"name"_q, preview.name },
		{ u"above"_q, preview.captionAbove },
		{ u"large"_q, preview.largePhoto },
		{ u"preview"_q, preview.preview },
		{ u"dark"_q, preview.dark },
	};
}

[[nodiscard]] LinkPreview DeserializeLinkPreview(const QJsonObject &object) {
	const auto &defaults = *tdesktop_editor_scene_draft_parse_defaults();
	return {
		.url = object[u"url"_q].toString(),
		.name = object[u"name"_q].toString(),
		.captionAbove = object[u"above"_q].toBool(defaults.captionAbove),
		.largePhoto = object[u"large"_q].toBool(),
		.preview = object[u"preview"_q].toBool(defaults.preview),
		.dark = object[u"dark"_q].toBool(),
	};
}

[[nodiscard]] QJsonObject SerializeLocation(const LocationData &data) {
	return {
		{ u"lat"_q, data.lat },
		{ u"lon"_q, data.lon },
		{ u"title"_q, data.title },
		{ u"address"_q, data.address },
		{ u"country"_q, data.countryIso2 },
		{ u"city"_q, data.city },
		{ u"provider"_q, data.provider },
		{ u"venueId"_q, data.venueId },
		{ u"venueType"_q, data.venueType },
	};
}

[[nodiscard]] LocationData DeserializeLocation(const QJsonObject &object) {
	return {
		.lat = object[u"lat"_q].toDouble(),
		.lon = object[u"lon"_q].toDouble(),
		.title = object[u"title"_q].toString(),
		.address = object[u"address"_q].toString(),
		.countryIso2 = object[u"country"_q].toString(),
		.city = object[u"city"_q].toString(),
		.provider = object[u"provider"_q].toString(),
		.venueId = object[u"venueId"_q].toString(),
		.venueType = object[u"venueType"_q].toString(),
	};
}

[[nodiscard]] QJsonObject SerializeWeather(const WeatherData &data) {
	return {
		{ u"emoji"_q, data.emoji },
		{ u"celsius"_q, data.celsius },
		{ u"color"_q, SerializeColor(data.color) },
	};
}

[[nodiscard]] WeatherData DeserializeWeather(const QJsonObject &object) {
	return {
		.emoji = object[u"emoji"_q].toString(),
		.celsius = object[u"celsius"_q].toDouble(),
		.color = DeserializeColor(object[u"color"_q].toString()),
	};
}

[[nodiscard]] LinkStyle DeserializeStyle(int value) {
	return LinkStyle(tdesktop_editor_scene_draft_style(value));
}

[[nodiscard]] std::optional<bool> DeserializeDark(int value) {
	const auto state = tdesktop_editor_scene_draft_dark(value);
	return (state < 0) ? std::nullopt : std::optional<bool>(state == 1);
}

} // namespace

bool SceneItems::empty() const {
	return stickers.empty()
		&& texts.empty()
		&& shapes.empty()
		&& images.empty()
		&& lines.empty()
		&& messages.empty()
		&& videos.empty()
		&& links.empty()
		&& reactions.empty()
		&& locations.empty()
		&& weather.empty();
}

float64 SceneItems::maxZ() const {
	auto result = 0.;
	const auto consider = [&](float64 z) {
		result = tdesktop_editor_scene_draft_max_z(result, z);
	};
	const auto byPlacement = [&](const auto &list) {
		for (const auto &item : list) {
			consider(item.placement.zValue);
		}
	};
	byPlacement(stickers);
	byPlacement(texts);
	byPlacement(shapes);
	byPlacement(images);
	for (const auto &line : lines) {
		consider(line.z);
	}
	byPlacement(messages);
	byPlacement(videos);
	byPlacement(links);
	byPlacement(reactions);
	byPlacement(locations);
	byPlacement(weather);
	return result;
}

SceneItems CollectSceneItems(
		not_null<const Scene*> scene,
		const SceneDraftFiles &files) {
	auto result = SceneItems();
	auto storeImage = [&](const QImage &image) {
		return files.image ? files.image(image) : kNoFile;
	};
	auto storeFile = [&](const QString &path,
			const QByteArray &content,
			const QString &suffix) {
		return files.file ? files.file(path, content, suffix) : kNoFile;
	};
	for (const auto &item : scene->items(Qt::AscendingOrder)) {
		if (!IncludeInDraft(*item)) {
			continue;
		}
		const auto kind = SceneKind(item->type());
		if (kind == Kind::Line) {
			const auto line = static_cast<ItemLine*>(item.get());
			const auto pixmap = line->pixmap();
			const auto index = storeImage(pixmap.toImage());
			if (tdesktop_editor_scene_draft_has_file(index)) {
				result.lines.push_back({
					.file = QString::number(index),
					.dpr = pixmap.devicePixelRatio(),
					.z = line->zValue(),
					.position = line->pos(),
				});
			}
			continue;
		}
		const auto base = static_cast<ItemBase*>(item.get());
		const auto placement = base->placement();
		if (kind == Kind::Sticker) {
			const auto sticker = static_cast<ItemSticker*>(item.get());
			const auto document = sticker->sticker();
			const auto stickerData = document->sticker();
			result.stickers.push_back({
				.documentId = document->id,
				.setShortName = stickerData
					? stickerData->set.shortName
					: QString(),
				.setId = stickerData ? stickerData->set.id : 0,
				.setAccessHash = stickerData ? stickerData->set.accessHash : 0,
				.placement = placement,
			});
		} else if (kind == Kind::Text) {
			const auto text = static_cast<ItemText*>(item.get());
			result.texts.push_back({
				.text = text->text(),
				.color = text->color(),
				.fontSize = text->fontSize(),
				.style = text->textStyle(),
				.typeface = text->typeface(),
				.alignment = text->alignment(),
				.placement = placement,
			});
		} else if (kind == Kind::Shape) {
			const auto shape = static_cast<ItemShape*>(item.get());
			result.shapes.push_back({
				.shape = shape->shapeType(),
				.color = shape->color(),
				.strokeWidth = shape->strokeWidth(),
				.fill = shape->fill(),
				.bend = shape->bend(),
				.placement = placement,
			});
		} else if (kind == Kind::Image) {
			const auto image = static_cast<ItemImage*>(item.get());
			const auto pixmap = image->pixmap();
			const auto pixels = pixmap.toImage();
			const auto index = storeImage(placement.flipped
				? pixels.transformed(QTransform().scale(-1, 1))
				: pixels);
			if (tdesktop_editor_scene_draft_has_file(index)) {
				result.images.push_back({
					.file = QString::number(index),
					.dpr = pixmap.devicePixelRatio(),
					.placement = placement,
				});
			}
		} else if (kind == Kind::Message) {
			const auto message = static_cast<ItemMessage*>(item.get());
			const auto &source = message->source();
			const auto history = source->item();
			if (!history) {
				continue;
			}
			const auto fullId = history->fullId();
			result.messages.push_back({
				.peerBare = fullId.peer.value,
				.channelAccessHash = history->history()->peer->asChannel()
					? history->history()->peer->asChannel()->accessHash()
					: 0,
				.msgBare = fullId.msg.bare,
				.dark = message->dark(),
				.placement = placement,
			});
		} else if (kind == Kind::Video) {
			const auto video = static_cast<ItemVideo*>(item.get());
			const auto clip = video->videoClip();
			if (!clip) {
				continue;
			}
			const auto &source = *clip->source();
			if (!tdesktop_editor_scene_draft_video_source(
					!source.path.isEmpty(),
					!source.content.isEmpty())) {
				continue;
			}
			const auto index = storeFile(
				source.path,
				source.content,
				source.round ? u"webm"_q : u"mp4"_q);
			if (!tdesktop_editor_scene_draft_has_file(index)) {
				continue;
			}
			const auto trim = clip->trim();
			result.videos.push_back({
				.file = QString::number(index),
				.duration = clip->duration(),
				.round = source.round,
				.background = video->isBackground(),
				.backgroundLocked = video->isBackgroundLocked(),
				.hasAudio = clip->hasAudio(),
				.from = trim.from,
				.till = trim.till,
				.volume = clip->volume(),
				.placement = placement,
			});
		} else if (kind == Kind::Link) {
			const auto link = static_cast<ItemLink*>(item.get());
			result.links.push_back({
				.preview = link->link(),
				.style = link->style(),
				.placement = placement,
			});
		} else if (kind == Kind::Reaction) {
			const auto reaction = static_cast<ItemReaction*>(item.get());
			result.reactions.push_back({
				.reaction = reaction->reaction(),
				.dark = reaction->dark(),
				.placement = placement,
			});
		} else if (kind == Kind::Location) {
			const auto location = static_cast<ItemLocation*>(item.get());
			result.locations.push_back({
				.location = location->location(),
				.style = location->style(),
				.placement = placement,
			});
		} else if (kind == Kind::Weather) {
			const auto weather = static_cast<ItemWeather*>(item.get());
			result.weather.push_back({
				.weather = weather->weather(),
				.placement = placement,
			});
		}
	}
	return result;
}

QJsonArray SerializeSceneItems(const SceneItems &items) {
	auto result = QJsonArray();
	const auto placement = [](const auto &item) {
		return SerializePlacement(item.placement);
	};
	for (auto index = std::size_t(0);; ++index) {
		const auto kind = tdesktop_editor_scene_draft_kind_at(index);
		if (kind == Kind::Unknown) {
			return result;
		}
		const auto name = QString::fromLatin1(
			tdesktop_editor_scene_draft_kind_name(kind));
		switch (kind) {
		case Kind::Sticker:
			for (const auto &sticker : items.stickers) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"doc"_q, qint64(sticker.documentId) },
					{ u"set"_q, sticker.setShortName },
					{ u"setId"_q, QString::number(sticker.setId) },
					{ u"setHash"_q, QString::number(sticker.setAccessHash) },
					{ u"p"_q, placement(sticker) },
				});
			}
			break;
		case Kind::Text:
			for (const auto &text : items.texts) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"text"_q, text.text },
					{ u"color"_q, SerializeColor(text.color) },
					{ u"size"_q, text.fontSize },
					{ u"style"_q, int(text.style) },
					{ u"typeface"_q, int(text.typeface) },
					{ u"align"_q, int(text.alignment) },
					{ u"p"_q, placement(text) },
				});
			}
			break;
		case Kind::Shape:
			for (const auto &shape : items.shapes) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"shape"_q, int(shape.shape) },
					{ u"color"_q, SerializeColor(shape.color) },
					{ u"stroke"_q, shape.strokeWidth },
					{ u"fill"_q, shape.fill },
					{ u"bend"_q, shape.bend },
					{ u"p"_q, placement(shape) },
				});
			}
			break;
		case Kind::Image:
			for (const auto &image : items.images) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"file"_q, image.file },
					{ u"dpr"_q, image.dpr },
					{ u"p"_q, placement(image) },
				});
			}
			break;
		case Kind::Line:
			for (const auto &line : items.lines) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"file"_q, line.file },
					{ u"dpr"_q, line.dpr },
					{ u"z"_q, line.z },
					{ u"pos"_q, SerializePoint(line.position) },
				});
			}
			break;
		case Kind::Message:
			for (const auto &message : items.messages) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"peer"_q, QString::number(message.peerBare) },
					{ u"channelAccessHash"_q,
						QString::number(message.channelAccessHash) },
					{ u"msgid"_q, message.msgBare },
					{ u"dark"_q, message.dark
						? (*message.dark ? 1 : 0)
						: -1 },
					{ u"p"_q, placement(message) },
				});
			}
			break;
		case Kind::Video:
			for (const auto &video : items.videos) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"file"_q, video.file },
					{ u"duration"_q, qint64(video.duration) },
					{ u"round"_q, video.round },
					{ u"background"_q, video.background },
					{ u"locked"_q, video.backgroundLocked },
					{ u"audio"_q, video.hasAudio },
					{ u"from"_q, qint64(video.from) },
					{ u"till"_q, qint64(video.till) },
					{ u"vol"_q, video.volume },
					{ u"p"_q, placement(video) },
				});
			}
			break;
		case Kind::Link:
			for (const auto &link : items.links) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"preview"_q, SerializeLinkPreview(link.preview) },
					{ u"style"_q, int(link.style) },
					{ u"p"_q, placement(link) },
				});
			}
			break;
		case Kind::Reaction:
			for (const auto &reaction : items.reactions) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"reaction"_q, SerializeReactionId(reaction.reaction) },
					{ u"dark"_q, reaction.dark },
					{ u"p"_q, placement(reaction) },
				});
			}
			break;
		case Kind::Location:
			for (const auto &location : items.locations) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"loc"_q, SerializeLocation(location.location) },
					{ u"style"_q, int(location.style) },
					{ u"p"_q, placement(location) },
				});
			}
			break;
		case Kind::Weather:
			for (const auto &weather : items.weather) {
				result.append(QJsonObject{
					{ u"kind"_q, name },
					{ u"weather"_q, SerializeWeather(weather.weather) },
					{ u"p"_q, placement(weather) },
				});
			}
			break;
		case Kind::Unknown: break;
		}
	}
}

SceneItems ParseSceneItems(
		const QJsonArray &items,
		Fn<QString(int index)> file) {
	const auto &defaults = *tdesktop_editor_scene_draft_parse_defaults();
	auto result = SceneItems();
	for (const auto &value : items) {
		const auto object = value.toObject();
		const auto name = object[u"kind"_q].toString().toUtf8();
		const auto kind = tdesktop_editor_scene_draft_kind(
			name.constData(),
			name.size());
		const auto placement = DeserializePlacement(object[u"p"_q].toArray());
		const auto path = [&]() -> QString {
			const auto index = object[u"file"_q].toString().toInt();
			return tdesktop_editor_scene_draft_has_file(index)
				? file(index)
				: QString();
		};
		if (kind == Kind::Sticker) {
			result.stickers.push_back({
				.documentId = DocumentId(object[u"doc"_q].toInteger()),
				.setShortName = object[u"set"_q].toString(),
				.setId = object[u"setId"_q].toString().toULongLong(),
				.setAccessHash = object[u"setHash"_q].toString().toULongLong(),
				.placement = placement,
			});
		} else if (kind == Kind::Text) {
			result.texts.push_back({
				.text = object[u"text"_q].toString(),
				.color = DeserializeColor(object[u"color"_q].toString()),
				.fontSize = object[u"size"_q].toDouble(),
				.style = TextStyle(object[u"style"_q].toInt()),
				.typeface = TextTypeface(object[u"typeface"_q].toInt()),
				.alignment = TextAlignment(object[u"align"_q].toInt()),
				.placement = placement,
			});
		} else if (kind == Kind::Shape) {
			result.shapes.push_back({
				.shape = ShapeType(object[u"shape"_q].toInt()),
				.color = DeserializeColor(object[u"color"_q].toString()),
				.strokeWidth = object[u"stroke"_q].toDouble(defaults.unit),
				.fill = object[u"fill"_q].toBool(),
				.bend = object[u"bend"_q].toDouble(),
				.placement = placement,
			});
		} else if (kind == Kind::Image) {
			result.images.push_back({
				.file = path(),
				.dpr = object[u"dpr"_q].toDouble(defaults.unit),
				.placement = placement,
			});
		} else if (kind == Kind::Line) {
			result.lines.push_back({
				.file = path(),
				.dpr = object[u"dpr"_q].toDouble(defaults.unit),
				.z = object[u"z"_q].toDouble(),
				.position = DeserializePoint(object[u"pos"_q].toArray()),
			});
		} else if (kind == Kind::Message) {
			result.messages.push_back({
				.peerBare = object[u"peer"_q].toString().toULongLong(),
				.channelAccessHash = object[u"channelAccessHash"_q]
					.toString().toULongLong(),
				.msgBare = object[u"msgid"_q].toInteger(),
				.dark = DeserializeDark(
					object[u"dark"_q].toInt(defaults.dark)),
				.placement = placement,
			});
		} else if (kind == Kind::Video) {
			result.videos.push_back({
				.file = path(),
				.duration = object[u"duration"_q].toInteger(),
				.round = object[u"round"_q].toBool(),
				.background = object[u"background"_q].toBool(),
				.backgroundLocked = object[u"locked"_q].toBool(),
				.hasAudio = object[u"audio"_q].toBool(),
				.from = object[u"from"_q].toInteger(),
				.till = object[u"till"_q].toInteger(),
				.volume = object[u"vol"_q].toDouble(defaults.unit),
				.placement = placement,
			});
		} else if (kind == Kind::Link) {
			result.links.push_back({
				.preview = DeserializeLinkPreview(
					object[u"preview"_q].toObject()),
				.style = DeserializeStyle(object[u"style"_q].toInt()),
				.placement = placement,
			});
		} else if (kind == Kind::Reaction) {
			result.reactions.push_back({
				.reaction = DeserializeReactionId(
					object[u"reaction"_q].toObject()),
				.dark = object[u"dark"_q].toBool(),
				.placement = placement,
			});
		} else if (kind == Kind::Location) {
			result.locations.push_back({
				.location = DeserializeLocation(object[u"loc"_q].toObject()),
				.style = DeserializeStyle(object[u"style"_q].toInt()),
				.placement = placement,
			});
		} else if (kind == Kind::Weather) {
			result.weather.push_back({
				.weather = DeserializeWeather(
					object[u"weather"_q].toObject()),
				.placement = placement,
			});
		}
	}
	return result;
}

namespace {

void FeedItemFingerprint(
		QCryptographicHash &hash,
		quint32 type,
		const ItemBase::Placement &placement) {
	const auto feed = [&](const void *data, qsizetype size) {
		hash.addData(QByteArrayView(static_cast<const char*>(data), size));
	};
	feed(&type, sizeof(type));
	feed(&placement.position, sizeof(placement.position));
	const auto suffix = tdesktop_editor_scene_draft_fingerprint_placement(
		placement.rotation,
		placement.scale,
		placement.zValue,
		placement.size,
		placement.aspectRatio,
		placement.flipped);
	feed(suffix.bytes, sizeof(suffix.bytes));
}

void FeedFingerprintImage(
		QCryptographicHash &hash,
		const QPixmap &pixmap) {
	const auto image = pixmap.toImage();
	if (image.isNull()) {
		return;
	}
	const auto bytes = QByteArrayView(
		reinterpret_cast<const char*>(image.constBits()),
		image.sizeInBytes());
	hash.addData(bytes);
}

} // namespace

uint64 SceneFingerprint(not_null<const Scene*> scene) {
	auto hash = QCryptographicHash(QCryptographicHash::Md5);
	for (const auto &item : scene->items(Qt::AscendingOrder)) {
		if (!IncludeInDraft(*item)) {
			continue;
		}
		const auto kind = SceneKind(item->type());
		if (kind == Kind::Line) {
			FeedFingerprintImage(
				hash,
				static_cast<ItemLine*>(item.get())->pixmap());
			continue;
		}
		const auto base = static_cast<ItemBase*>(item.get());
		FeedItemFingerprint(hash, quint32(item->type()), base->placement());
		if (kind == Kind::Sticker) {
			const auto sticker = static_cast<ItemSticker*>(item.get());
			const auto id = quint64(sticker->sticker()->id);
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&id),
				sizeof(id)));
		} else if (kind == Kind::Text) {
			const auto text = static_cast<ItemText*>(item.get());
			hash.addData(text->text().toUtf8());
			const auto color = text->color().rgba();
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&color),
				sizeof(color)));
			const auto fontSize = text->fontSize();
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&fontSize),
				sizeof(fontSize)));
			const auto meta = std::array<quint8, 3>{
				quint8(text->textStyle()),
				quint8(text->typeface()),
				quint8(text->alignment()),
			};
			hash.addData(QByteArrayView(meta.data(), meta.size()));
		} else if (kind == Kind::Shape) {
			const auto shape = static_cast<ItemShape*>(item.get());
			const auto color = shape->color().rgba();
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&color),
				sizeof(color)));
			const auto meta = std::array<quint8, 2>{
				quint8(shape->shapeType()),
				quint8(shape->fill() ? 1 : 0),
			};
			hash.addData(QByteArrayView(meta.data(), meta.size()));
			const auto stroke = shape->strokeWidth();
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&stroke),
				sizeof(stroke)));
			const auto bend = shape->bend();
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&bend),
				sizeof(bend)));
		} else if (kind == Kind::Image) {
			FeedFingerprintImage(
				hash,
				static_cast<ItemImage*>(item.get())->pixmap());
		} else if (kind == Kind::Message) {
			const auto message = static_cast<ItemMessage*>(item.get());
			const auto history = message->source()->item();
			if (history) {
				const auto fullId = history->fullId();
				const auto peer = quint64(fullId.peer.value);
				const auto msg = quint64(fullId.msg.bare);
				hash.addData(QByteArrayView(
					reinterpret_cast<const char*>(&peer),
					sizeof(peer)));
				hash.addData(QByteArrayView(
					reinterpret_cast<const char*>(&msg),
					sizeof(msg)));
			}
			const auto dark = message->dark();
			const auto darkState = tdesktop_editor_scene_draft_fingerprint_dark(
				dark.has_value(),
				dark.value_or(false));
			hash.addData(QByteArrayView(&darkState, sizeof(darkState)));
			if (const auto clip = message->videoClip()) {
				const auto trim = clip->trim();
				const auto volume = clip->volume();
				hash.addData(QByteArrayView(
					reinterpret_cast<const char*>(&trim.from),
					sizeof(trim.from)));
				hash.addData(QByteArrayView(
					reinterpret_cast<const char*>(&trim.till),
					sizeof(trim.till)));
				hash.addData(QByteArrayView(
					reinterpret_cast<const char*>(&volume),
					sizeof(volume)));
			}
		} else if (kind == Kind::Video) {
			const auto video = static_cast<ItemVideo*>(item.get());
			const auto clip = video->videoClip();
			if (!clip) {
				continue;
			}
			const auto trim = clip->trim();
			const auto volume = clip->volume();
			const auto round = clip->source()->round ? quint8(1) : quint8(0);
			const auto duration = crl::time(clip->duration());
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&trim.from),
				sizeof(trim.from)));
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&trim.till),
				sizeof(trim.till)));
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&volume),
				sizeof(volume)));
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&duration),
				sizeof(duration)));
			hash.addData(QByteArrayView(&round, sizeof(round)));
		} else if (kind == Kind::Link) {
			const auto link = static_cast<ItemLink*>(item.get());
			hash.addData(link->link().url.toUtf8());
			hash.addData(QString::number(int(link->style())).toUtf8());
			hash.addData(QString::number(link->link().dark).toUtf8());
		} else if (kind == Kind::Reaction) {
			const auto reaction = static_cast<ItemReaction*>(item.get());
			const auto &id = reaction->reaction();
			hash.addData(id.emoji().toUtf8());
			const auto custom = quint64(id.custom());
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&custom),
				sizeof(custom)));
			const auto dark = reaction->dark() ? quint8(1) : quint8(0);
			hash.addData(QByteArrayView(&dark, sizeof(dark)));
		} else if (kind == Kind::Location) {
			const auto location = static_cast<ItemLocation*>(item.get());
			const auto &data = location->location();
			hash.addData(QString::number(data.lat).toUtf8());
			hash.addData(QString::number(data.lon).toUtf8());
			hash.addData(data.title.toUtf8());
			hash.addData(data.address.toUtf8());
			hash.addData(QString::number(int(location->style())).toUtf8());
		} else if (kind == Kind::Weather) {
			const auto weather = static_cast<ItemWeather*>(item.get());
			const auto &data = weather->weather();
			hash.addData(data.emoji.toUtf8());
			const auto celsius = data.celsius;
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&celsius),
				sizeof(celsius)));
			const auto color = data.color.rgba();
			hash.addData(QByteArrayView(
				reinterpret_cast<const char*>(&color),
				sizeof(color)));
		}
	}
	if (const auto audio = scene->audio()) {
		hash.addData(audio->path.toUtf8());
		hash.addData(audio->title.toUtf8());
		hash.addData(audio->performer.toUtf8());
		const auto numbers = std::array<qint64, 4>{
			qint64(audio->duration),
			qint64(audio->from),
			qint64(audio->till),
			qint64(audio->content.size()),
		};
		hash.addData(QByteArrayView(
			reinterpret_cast<const char*>(numbers.data()),
			sizeof(numbers)));
		const auto volume = audio->volume;
		hash.addData(QByteArrayView(
			reinterpret_cast<const char*>(&volume),
			sizeof(volume)));
	}
	const auto audioSelected = scene->audioSelected()
		? quint8(1)
		: quint8(0);
	hash.addData(QByteArrayView(&audioSelected, sizeof(audioSelected)));
	const auto result = hash.result();
	return *reinterpret_cast<const uint64*>(result.constData());
}

} // namespace Editor
