/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "export/output/export_output_json.h"

#include "export/output/export_output_result.h"
#include "export/output/export_output_json_rust.h"
#include "export/data/export_data_types.h"
#include "core/utils.h"

#include <array>
#include <cmath>

#include <QtCore/QDateTime>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonValue>

namespace Export {
namespace Output {
namespace {

using Context = details::JsonContext;

struct RichSerializeContext {
	Context &json;
	const Data::RichMessage &message;
};

details::JsonBytes BorrowJsonBytes(const QByteArray &value) {
	return { value.constData(), std::size_t(value.size()) };
}

details::JsonBytes BorrowOptionalJsonBytes(const std::optional<QByteArray> &value) {
	return !value
		? details::JsonBytes{}
		: value->isEmpty()
		? details::JsonBytes{ "", 0 }
		: BorrowJsonBytes(*value);
}

extern "C" void WriteExportJson(
		void *context,
		const char *data,
		std::size_t size) noexcept {
	*static_cast<QByteArray*>(context) = QByteArray(data, qsizetype(size));
}

extern "C" void AppendExportJson(
		void *context,
		const char *data,
		std::size_t size) noexcept {
	static_cast<QByteArray*>(context)->append(data, qsizetype(size));
}

QByteArray SerializeString(const QByteArray &value) {
	auto result = QByteArray();
	details::desktop_export_json_string(
		BorrowJsonBytes(value),
		WriteExportJson,
		&result);
	return result;
}

QByteArray LocalIsoDate(TimeId date) {
	return QDateTime::fromSecsSinceEpoch(date).toString(Qt::ISODate).toUtf8();
}

QByteArray SerializeDate(TimeId date) {
	return SerializeString(LocalIsoDate(date));
}

QByteArray SerializeDateRaw(TimeId date) {
	return SerializeString(QString::number(date).toUtf8());
}

QByteArray StringAllowNull(const Data::Utf8String &data) {
	return data.isEmpty() ? QByteArray("null") : SerializeString(data);
}

QByteArray FloatAllowNull(float64 value) {
	return std::isfinite(value)
		? Data::NumberToString(value)
		: QByteArray("null");
}

QByteArray SerializeObject(
		Context &context,
		const std::vector<std::pair<QByteArray, QByteArray>> &values) {
	auto fields = std::vector<details::JsonField>();
	fields.reserve(values.size());
	for (const auto &[key, value] : values) {
		fields.push_back({ BorrowJsonBytes(key), BorrowJsonBytes(value) });
	}
	auto result = QByteArray();
	details::desktop_export_json_object(
		fields.data(),
		fields.size(),
		context.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeArray(
		Context &context,
		const std::vector<QByteArray> &values) {
	auto items = std::vector<details::JsonBytes>();
	items.reserve(values.size());
	for (const auto &value : values) {
		items.push_back(BorrowJsonBytes(value));
	}
	auto result = QByteArray();
	details::desktop_export_json_array(
		items.data(),
		items.size(),
		context.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

std::uint8_t JsonTextKind(Data::TextPart::Type type) {
	using Type = Data::TextPart::Type;
	switch (type) {
	case Type::Unknown: return 0;
	case Type::Mention: return 1;
	case Type::Hashtag: return 2;
	case Type::BotCommand: return 3;
	case Type::Url: return 4;
	case Type::Email: return 5;
	case Type::Bold: return 6;
	case Type::Italic: return 7;
	case Type::Code: return 8;
	case Type::Pre: return 9;
	case Type::Text: return 10;
	case Type::TextUrl: return 11;
	case Type::MentionName: return 12;
	case Type::Phone: return 13;
	case Type::Cashtag: return 14;
	case Type::Underline: return 15;
	case Type::Strike: return 16;
	case Type::Blockquote: return 17;
	case Type::BankCard: return 18;
	case Type::TonAddress: return 19;
	case Type::Spoiler: return 20;
	case Type::CustomEmoji: return 21;
	}
	Unexpected("Type in SerializeText.");
}

QByteArray SerializeText(
		Context &context,
		const std::vector<Data::TextPart> &data,
		bool serializeToObjects = false) {
	auto parts = std::vector<details::JsonTextPart>();
	parts.reserve(data.size());
	for (const auto &part : data) {
		parts.push_back({
			BorrowJsonBytes(part.text),
			BorrowJsonBytes(part.additional),
			JsonTextKind(part.type),
		});
	}
	auto result = QByteArray();
	details::desktop_export_json_text(
		parts.data(),
		parts.size(),
		context.nesting.size(),
		serializeToObjects ? 1 : 0,
		WriteExportJson,
		&result);
	return result;
}

Data::Utf8String FormatUsername(const Data::Utf8String &username) {
	return username.isEmpty() ? username : ('@' + username);
}

QByteArray FormatFilePath(const Data::File &file) {
	return file.relativePath.toUtf8();
}

std::uint8_t PhotoSkipReason(Data::File::SkipReason reason) {
	using Reason = Data::File::SkipReason;
	switch (reason) {
	case Reason::None: return 0;
	case Reason::Unavailable: return 1;
	case Reason::FileSize: return 2;
	case Reason::FileType: return 3;
	case Reason::DateLimits: break;
	}
	Unexpected("Skip reason while writing exported photo path.");
}

QByteArray SerializeTodoItems(
		Context &context,
		const std::vector<Data::TodoListItem> &items,
		const Data::TodoList *list = nullptr) {
	const auto depth = context.nesting.size();
	if (list) {
		context.nesting.push_back(Context::kObject);
	}
	context.nesting.push_back(Context::kArray);
	auto storage = std::vector<QByteArray>();
	auto entries = std::vector<details::JsonTodoItem>();
	storage.reserve(items.size());
	entries.reserve(items.size());
	for (const auto &item : items) {
		const auto &text = storage.emplace_back(SerializeText(context, item.text));
		entries.push_back({ BorrowJsonBytes(text), item.id });
	}
	context.nesting.pop_back();
	auto result = QByteArray();
	if (list) {
		context.nesting.pop_back();
		details::desktop_export_json_todo_list(
			BorrowJsonBytes(SerializeText(context, list->title)),
			list->othersCanAppend ? 1 : 0,
			list->othersCanComplete ? 1 : 0,
			entries.data(),
			entries.size(),
			depth,
			WriteExportJson,
			&result);
	} else {
		details::desktop_export_json_todo_items(
			entries.data(),
			entries.size(),
			depth,
			WriteExportJson,
			&result);
	}
	return result;
}

template <typename Value>
QByteArray SerializeRichNumberString(Value value) {
	return SerializeString(Data::NumberToString(value));
}

const Data::Photo *FindRichPhoto(
		const RichSerializeContext &context,
		uint64 photoId) {
	const auto i = context.message.photos.find(photoId);
	return (i != end(context.message.photos)) ? &i->second : nullptr;
}

const Data::Document *FindRichDocument(
		const RichSerializeContext &context,
		uint64 documentId) {
	const auto i = context.message.documents.find(documentId);
	return (i != end(context.message.documents)) ? &i->second : nullptr;
}

struct RichJsonField {
	QByteArray key;
	QByteArray value;
	bool isString = false;
};

details::JsonRichField BorrowRichJsonField(const RichJsonField &field) {
	return {
		BorrowJsonBytes(field.key),
		BorrowJsonBytes(field.value),
		std::uint8_t(field.isString),
	};
}

QByteArray SerializeRichObject(
		Context &context,
		const std::vector<RichJsonField> &values) {
	auto fields = std::vector<details::JsonRichField>();
	fields.reserve(values.size());
	for (const auto &field : values) {
		fields.push_back(BorrowRichJsonField(field));
	}
	auto result = QByteArray();
	details::desktop_export_json_rich_object(
		fields.data(),
		fields.size(),
		context.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

void AppendRichFileAvailability(
		std::vector<RichJsonField> &values,
		const Data::File *file,
		const QByteArray &pathKey,
		const QByteArray &reasonKey) {
	using SkipReason = Data::File::SkipReason;
	if (file) {
		switch (file->skipReason) {
		case SkipReason::Unavailable:
			values.emplace_back(reasonKey, "unavailable", true);
			return;
		case SkipReason::FileType:
			values.emplace_back(reasonKey, "file_type", true);
			return;
		case SkipReason::FileSize:
			values.emplace_back(reasonKey, "file_size", true);
			return;
		case SkipReason::DateLimits:
			values.emplace_back(reasonKey, "date_limits", true);
			return;
		case SkipReason::None:
			if (!file->relativePath.isEmpty()) {
				values.emplace_back(pathKey, file->relativePath.toUtf8(), true);
				return;
			}
			break;
		}
	}
	values.emplace_back(reasonKey, "unavailable", true);
}

void AppendRichPhotoMetadata(
		std::vector<RichJsonField> &values,
		const Data::Photo *photo,
		const QByteArray &pathKey,
		const QByteArray &reasonKey,
		const QByteArray &sizeKey,
		const QByteArray &widthKey,
		const QByteArray &heightKey) {
	AppendRichFileAvailability(
		values,
		photo ? &photo->image.file : nullptr,
		pathKey,
		reasonKey);
	if (!photo) {
		return;
	}
	values.emplace_back(
		sizeKey,
		Data::NumberToString(photo->image.file.size));
	if (photo->image.width && photo->image.height) {
		values.emplace_back(
			widthKey,
			Data::NumberToString(photo->image.width));
		values.emplace_back(
			heightKey,
			Data::NumberToString(photo->image.height));
	}
}

void AppendRichDocumentMetadata(
		std::vector<RichJsonField> &values,
		const Data::Document *document,
		bool includeDimensions) {
	AppendRichFileAvailability(
		values,
		document ? &document->file : nullptr,
		"file",
		"file_skip_reason");
	if (!document) {
		return;
	}
	if (!document->name.isEmpty()) {
		values.emplace_back("file_name", document->name, true);
	}
	values.emplace_back(
		"file_size",
		Data::NumberToString(document->file.size));
	if (document->thumb.width > 0) {
		AppendRichFileAvailability(
			values,
			&document->thumb.file,
			"thumbnail",
			"thumbnail_skip_reason");
		values.emplace_back(
			"thumbnail_file_size",
			Data::NumberToString(document->thumb.file.size));
	}
	if (document->isSticker) {
		values.emplace_back("media_type", "sticker", true);
		if (!document->stickerEmoji.isEmpty()) {
			values.emplace_back("sticker_emoji", document->stickerEmoji, true);
		}
	} else if (document->isVideoMessage) {
		values.emplace_back("media_type", "video_message", true);
	} else if (document->isVoiceMessage) {
		values.emplace_back("media_type", "voice_message", true);
	} else if (document->isAnimated) {
		values.emplace_back("media_type", "animation", true);
	} else if (document->isVideoFile) {
		values.emplace_back("media_type", "video_file", true);
	} else if (document->isAudioFile) {
		values.emplace_back("media_type", "audio_file", true);
		if (!document->songPerformer.isEmpty()) {
			values.emplace_back("performer", document->songPerformer, true);
		}
		if (!document->songTitle.isEmpty()) {
			values.emplace_back("title", document->songTitle, true);
		}
	}
	if (!document->mime.isEmpty()) {
		values.emplace_back("mime_type", document->mime, true);
	}
	if (document->duration) {
		values.emplace_back(
			"duration_seconds",
			Data::NumberToString(document->duration));
	}
	if (includeDimensions && document->width && document->height) {
		values.emplace_back("width", Data::NumberToString(document->width));
		values.emplace_back("height", Data::NumberToString(document->height));
	}
}

template <typename Value, typename Serializer>
QByteArray SerializeRichArray(
		Context &context,
		const std::vector<Value> &data,
		Serializer &&serializer) {
	if (data.empty()) {
		return "[]";
	}
	auto values = std::vector<QByteArray>();
	values.reserve(data.size());
	{
		context.nesting.push_back(Context::kArray);
		const auto guard = gsl::finally([&] {
			context.nesting.pop_back();
		});
		for (const auto &value : data) {
			values.push_back(serializer(value));
		}
	}
	return SerializeArray(context, values);
}

details::JsonRichKind JsonRichTextKind(Data::RichText::Type type) {
	using Type = Data::RichText::Type;
	using Kind = details::JsonRichKind;
	switch (type) {
	case Type::Empty: return Kind::Empty;
	case Type::Plain: return Kind::Plain;
	case Type::Concat: return Kind::Concat;
	case Type::Bold: return Kind::Bold;
	case Type::Italic: return Kind::Italic;
	case Type::Underline: return Kind::Underline;
	case Type::Strike: return Kind::Strike;
	case Type::Fixed: return Kind::Fixed;
	case Type::Url: return Kind::Url;
	case Type::Email: return Kind::Email;
	case Type::Phone: return Kind::Phone;
	case Type::Subscript: return Kind::Subscript;
	case Type::Superscript: return Kind::Superscript;
	case Type::Marked: return Kind::Marked;
	case Type::Anchor: return Kind::Anchor;
	case Type::Math: return Kind::Math;
	case Type::CustomEmoji: return Kind::CustomEmoji;
	case Type::Spoiler: return Kind::Spoiler;
	case Type::Mention: return Kind::Mention;
	case Type::Hashtag: return Kind::Hashtag;
	case Type::BotCommand: return Kind::BotCommand;
	case Type::Cashtag: return Kind::Cashtag;
	case Type::AutoUrl: return Kind::AutoUrl;
	case Type::AutoEmail: return Kind::AutoEmail;
	case Type::AutoPhone: return Kind::AutoPhone;
	case Type::BankCard: return Kind::BankCard;
	case Type::TonAddress: return Kind::TonAddress;
	case Type::MentionName: return Kind::MentionName;
	case Type::FormattedDate: return Kind::FormattedDate;
	case Type::InlineImage: return Kind::InlineImage;
	case Type::Diff: return Kind::Diff;
	case Type::Button: return Kind::Button;
	}
	Unexpected("Type in RichText::Type.");
}

QByteArray SerializeRichButtonAction(
		Context &context,
		const Data::InlineButtonAction &action) {
	using Type = Data::InlineButtonAction::Type;
	const auto type = Data::InlineButtonAction::TypeToString(action);
	auto callback = QByteArray();
	auto text = &action.url;
	auto peerNames = std::vector<QByteArray>();
	switch (action.type) {
	case Type::Callback:
	case Type::CallbackWithPassword:
		callback = action.callbackData.toBase64(
			QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
		text = &callback;
		break;
	case Type::SwitchInline:
	case Type::SwitchInlineSame:
		text = &action.query;
		if (action.peerTypes) {
			peerNames.reserve(action.peerTypes->size());
			for (const auto peer : *action.peerTypes) {
				peerNames.push_back(Data::InlineButtonPeerTypeToString(peer));
			}
		}
		break;
	case Type::CopyText:
		text = &action.copyText;
		break;
	default:
		break;
	}
	auto peers = std::vector<details::JsonBytes>();
	peers.reserve(peerNames.size());
	for (const auto &name : peerNames) {
		peers.push_back(BorrowJsonBytes(name));
	}
	const auto input = details::JsonButtonAction{
		.type = BorrowJsonBytes(type),
		.text = BorrowJsonBytes(*text),
		.forwardText = action.forwardText
			? BorrowJsonBytes(*action.forwardText)
			: details::JsonBytes{},
		.peers = peers.data(),
		.peerCount = peers.size(),
		.userId = action.userId,
		.buttonId = action.buttonId,
		.hasForwardText = std::uint8_t(action.forwardText.has_value()),
		.hasPeerTypes = std::uint8_t(action.peerTypes.has_value()),
		.requiresPassword = std::uint8_t(action.requiresPassword),
		.samePeer = std::uint8_t(action.samePeer),
	};
	auto result = QByteArray();
	details::desktop_export_json_button_action(
		&input,
		context.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

struct RichTextInput {
	std::vector<details::JsonRichNode> nodes;
	std::vector<details::JsonRichField> extras;
	std::vector<std::vector<RichJsonField>> storage;
};

void CollectRichText(
		RichSerializeContext &context,
		const Data::RichText &data,
		RichTextInput &input) {
	using Type = Data::RichText::Type;
	const auto index = input.nodes.size();
	input.nodes.push_back({
		.text = BorrowJsonBytes(data.text),
		.additional = BorrowJsonBytes((data.type == Type::CustomEmoji)
			? data.customEmojiData
			: data.data),
		.id = data.id,
		.width = data.width,
		.height = data.height,
		.kind = JsonRichTextKind(data.type),
		.dateFlags = std::uint8_t(
			(data.relative ? 1 : 0)
			| (data.shortTime ? 2 : 0)
			| (data.longTime ? 4 : 0)
			| (data.shortDate ? 8 : 0)
			| (data.longDate ? 16 : 0)
			| (data.dayOfWeek ? 32 : 0)),
	});

	auto &nesting = context.json.nesting;
	nesting.push_back(Context::kObject);
	const auto guard = gsl::finally([&] { nesting.pop_back(); });
	const auto child = [&](const std::vector<Data::RichText> &children) {
		Expects(children.size() == 1);
		CollectRichText(context, children.front(), input);
	};
	switch (data.type) {
	case Type::Empty:
	case Type::Plain:
	case Type::Math:
	case Type::CustomEmoji:
	case Type::InlineImage:
		break;
	case Type::Concat: {
		nesting.push_back(Context::kArray);
		const auto guard = gsl::finally([&] { nesting.pop_back(); });
		for (const auto &part : data.children) {
			CollectRichText(context, part, input);
		}
	} break;
	case Type::Diff:
		child(data.children);
		child(data.oldChildren);
		break;
	default:
		child(data.children);
		break;
	}

	const auto firstExtra = input.extras.size();
	if (data.type == Type::FormattedDate
		|| data.type == Type::InlineImage
		|| data.type == Type::Button) {
		auto &values = input.storage.emplace_back();
		if (data.type == Type::FormattedDate) {
			values.emplace_back("date", SerializeDate(data.date));
			values.emplace_back("date_unixtime", SerializeDateRaw(data.date));
		} else if (data.type == Type::InlineImage) {
			AppendRichDocumentMetadata(
				values,
				FindRichDocument(context, data.id),
				false);
		} else {
			Expects(data.button != nullptr);
			values.emplace_back(
				"button",
				SerializeRichButtonAction(context.json, data.button->action));
			if (data.button->style) {
				values.emplace_back(
					"style",
					SerializeString(Data::RichButtonStyleToString(
						*data.button->style)));
			}
		}
		for (const auto &field : values) {
			input.extras.push_back(BorrowRichJsonField(field));
		}
	}
	auto &node = input.nodes[index];
	node.subtreeSize = input.nodes.size() - index;
	node.firstExtra = firstExtra;
	node.extraCount = input.extras.size() - firstExtra;
}

QByteArray SerializeRichText(
		RichSerializeContext &context,
		const Data::RichText &data,
		bool omitType = false) {
	auto input = RichTextInput();
	CollectRichText(context, data, input);
	auto result = QByteArray();
	details::desktop_export_json_rich_text(
		input.nodes.data(),
		input.nodes.size(),
		input.extras.data(),
		input.extras.size(),
		context.json.nesting.size(),
		omitType,
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichButton(
		RichSerializeContext &context,
		const Data::RichText &data) {
	Expects(data.type == Data::RichText::Type::Button);
	return SerializeRichText(context, data, true);
}

QByteArray SerializeRichButtons(
		RichSerializeContext &context,
		const std::vector<Data::RichText> &data) {
	return SerializeRichArray(
		context.json,
		data,
		[&](const Data::RichText &button) {
			return SerializeRichButton(context, button);
		});
}

QByteArray SerializeRichCaption(
		RichSerializeContext &context,
		const Data::RichCaption &data) {
	context.json.nesting.push_back(Context::kObject);
	const auto guard = gsl::finally([&] {
		context.json.nesting.pop_back();
	});
	const auto text = SerializeRichText(context, data.text);
	const auto credit = SerializeRichText(context, data.credit);
	const auto caption = details::JsonRichCaption{
		.text = BorrowJsonBytes(text),
		.credit = BorrowJsonBytes(credit),
	};
	auto result = QByteArray();
	details::desktop_export_json_rich_caption(
		&caption,
		context.json.nesting.size() - 1,
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichBlock(
		RichSerializeContext &context,
		const Data::RichBlock &data);

QByteArray SerializeRichBlocks(
		RichSerializeContext &context,
		const std::vector<Data::RichBlock> &data);

QByteArray SerializeRichListItems(
		RichSerializeContext &context,
		const std::vector<Data::RichListItem> &data) {
	using Content = Data::RichListItemContent;
	const auto empty = Data::RichText();
	auto contents = std::vector<QByteArray>();
	auto items = std::vector<details::JsonRichListItem>();
	contents.reserve(data.size());
	items.reserve(data.size());
	{
		context.json.nesting.push_back(Context::kArray);
		const auto arrayGuard = gsl::finally([&] {
			context.json.nesting.pop_back();
		});
		context.json.nesting.push_back(Context::kObject);
		const auto objectGuard = gsl::finally([&] {
			context.json.nesting.pop_back();
		});
		for (const auto &item : data) {
			const auto blocks = (item.content == Content::Blocks);
			const auto &content = contents.emplace_back(blocks
				? SerializeRichBlocks(context, item.blocks)
				: SerializeRichText(context, item.text ? *item.text : empty));
			items.push_back({
				.content = BorrowJsonBytes(content),
				.num = BorrowOptionalJsonBytes(item.num),
				.itemType = BorrowOptionalJsonBytes(item.type),
				.value = item.value.value_or(0),
				.taskState = std::uint8_t(item.taskState),
				.hasBlocks = std::uint8_t(blocks),
				.hasValue = std::uint8_t(item.value.has_value()),
			});
		}
	}
	auto result = QByteArray();
	details::desktop_export_json_list_items(
		items.data(),
		items.size(),
		context.json.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichTableRows(
		RichSerializeContext &context,
		const std::vector<Data::RichTableRow> &data) {
	auto rowSizes = std::vector<std::size_t>();
	rowSizes.reserve(data.size());
	auto cellCount = std::size_t(0);
	for (const auto &row : data) {
		rowSizes.push_back(row.cells.size());
		cellCount += row.cells.size();
	}
	auto texts = std::vector<QByteArray>();
	auto cells = std::vector<details::JsonTableCell>();
	texts.reserve(cellCount);
	cells.reserve(cellCount);
	auto &nesting = context.json.nesting;
	const auto depth = nesting.size();
	{
		nesting.insert(nesting.end(), {
			Context::kArray,
			Context::kObject,
			Context::kArray,
			Context::kObject,
		});
		const auto guard = gsl::finally([&] { nesting.resize(depth); });
		for (const auto &row : data) {
			for (const auto &cell : row.cells) {
				const auto text = cell.text
					? BorrowJsonBytes(texts.emplace_back(
						SerializeRichText(context, *cell.text)))
					: details::JsonBytes{};
				cells.push_back({
					.text = text,
					.colspan = cell.colspan.value_or(0),
					.rowspan = cell.rowspan.value_or(0),
					.hasColspan = cell.colspan.has_value(),
					.hasRowspan = cell.rowspan.has_value(),
					.header = cell.header,
					.alignment = std::uint8_t(cell.alignment),
					.verticalAlignment = std::uint8_t(cell.verticalAlignment),
				});
			}
		}
	}
	auto result = QByteArray();
	details::desktop_export_json_table_rows(
		rowSizes.data(),
		rowSizes.size(),
		cells.data(),
		cells.size(),
		depth,
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichRelatedArticles(
		RichSerializeContext &context,
		const std::vector<Data::RichRelatedArticle> &data) {
	struct ArticleStorage {
		std::vector<RichJsonField> photo;
		std::vector<details::JsonRichField> photoFields;
		QByteArray date;
		QByteArray unixtime;
	};
	auto storage = std::vector<ArticleStorage>(data.size());
	auto articles = std::vector<details::JsonRelatedArticle>();
	articles.reserve(data.size());
	for (const auto &article : data) {
		auto &stored = storage[articles.size()];
		if (article.photoId) {
			AppendRichPhotoMetadata(
				stored.photo,
				FindRichPhoto(context, *article.photoId),
				"photo",
				"photo_skip_reason",
				"photo_file_size",
				"photo_width",
				"photo_height");
			stored.photoFields.reserve(stored.photo.size());
			for (const auto &field : stored.photo) {
				stored.photoFields.push_back(BorrowRichJsonField(field));
			}
		}
		if (article.publishedDate) {
			stored.date = LocalIsoDate(*article.publishedDate);
			stored.unixtime = QString::number(*article.publishedDate).toUtf8();
		}
		articles.push_back({
			.url = BorrowJsonBytes(article.url),
			.title = BorrowOptionalJsonBytes(article.title),
			.description = BorrowOptionalJsonBytes(article.description),
			.author = BorrowOptionalJsonBytes(article.author),
			.date = BorrowJsonBytes(stored.date),
			.unixtime = BorrowJsonBytes(stored.unixtime),
			.photoFields = stored.photoFields.data(),
			.photoFieldCount = stored.photoFields.size(),
			.webpageId = article.webpageId,
			.photoId = article.photoId.value_or(0),
			.hasPhoto = std::uint8_t(article.photoId.has_value()),
			.hasDate = std::uint8_t(article.publishedDate.has_value()),
		});
	}
	auto result = QByteArray();
	details::desktop_export_json_related_articles(
		articles.data(),
		articles.size(),
		context.json.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichChannel(
		RichSerializeContext &context,
		const Data::RichChannel &data) {
	const auto channel = details::JsonRichChannel{
		.title = data.title ? BorrowJsonBytes(*data.title) : details::JsonBytes{},
		.username = data.username
			? BorrowJsonBytes(*data.username)
			: details::JsonBytes{},
		.id = data.id,
		.accessHash = data.accessHash.value_or(0),
		.source = std::uint8_t(data.source),
		.hasTitle = data.title.has_value(),
		.hasUsername = data.username.has_value(),
		.hasAccessHash = data.accessHash.has_value(),
		.broadcast = data.broadcast,
		.megagroup = data.megagroup,
		.monoforum = data.monoforum,
	};
	auto result = QByteArray();
	details::desktop_export_json_rich_channel(
		&channel,
		context.json.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichMapPoint(
		RichSerializeContext &context,
		const Data::RichMapPoint &data) {
	const auto latitude = FloatAllowNull(data.latitude);
	const auto longitude = FloatAllowNull(data.longitude);
	const auto point = details::JsonRichMapPoint{
		.latitude = BorrowJsonBytes(latitude),
		.longitude = BorrowJsonBytes(longitude),
		.accessHash = data.accessHash.value_or(0),
		.accuracyRadius = data.accuracyRadius.value_or(0),
		.source = std::uint8_t(data.source),
		.hasAccessHash = data.accessHash.has_value(),
		.hasAccuracyRadius = data.accuracyRadius.has_value(),
	};
	auto result = QByteArray();
	details::desktop_export_json_rich_map_point(
		&point,
		context.json.nesting.size(),
		WriteExportJson,
		&result);
	return result;
}

QByteArray RichBlockKindToString(Data::RichBlock::Kind kind) {
	using Kind = Data::RichBlock::Kind;
	switch (kind) {
	case Kind::Unsupported: return "unsupported";
	case Kind::Heading: return "heading";
	case Kind::Paragraph: return "paragraph";
	case Kind::Footer: return "footer";
	case Kind::Thinking: return "thinking";
	case Kind::AuthorDate: return "author_date";
	case Kind::Code: return "code";
	case Kind::Divider: return "divider";
	case Kind::Anchor: return "anchor";
	case Kind::List: return "list";
	case Kind::Quote: return "quote";
	case Kind::Photo: return "photo";
	case Kind::Video: return "video";
	case Kind::Cover: return "cover";
	case Kind::Embed: return "embed";
	case Kind::EmbedPost: return "embed_post";
	case Kind::Collage: return "collage";
	case Kind::Slideshow: return "slideshow";
	case Kind::Channel: return "channel";
	case Kind::Audio: return "audio";
	case Kind::File: return "file";
	case Kind::Math: return "math";
	case Kind::Table: return "table";
	case Kind::Details: return "details";
	case Kind::RelatedArticles: return "related_articles";
	case Kind::Map: return "map";
	case Kind::InputMap: return "input_map";
	case Kind::ButtonRow: return "button_row";
	case Kind::Unknown: return "unsupported";
	}
	Unexpected("Kind in RichBlock::Kind.");
}

QByteArray SerializeRichEmbed(
		RichSerializeContext &context,
		const Data::RichBlock &data) {
	auto photo = std::vector<RichJsonField>();
	if (data.posterPhotoId) {
		AppendRichPhotoMetadata(
			photo,
			FindRichPhoto(context, *data.posterPhotoId),
			"poster_photo",
			"poster_photo_skip_reason",
			"poster_photo_file_size",
			"poster_photo_width",
			"poster_photo_height");
	}
	const auto photoFields = photo
		| ranges::views::transform(BorrowRichJsonField)
		| ranges::to_vector;
	const auto caption = SerializeRichCaption(context, data.caption);
	const auto embed = details::JsonEmbed{
		.url = BorrowOptionalJsonBytes(data.optionalUrl),
		.html = BorrowOptionalJsonBytes(data.html),
		.caption = BorrowJsonBytes(caption),
		.photoFields = photoFields.data(),
		.photoFieldCount = photoFields.size(),
		.posterPhotoId = data.posterPhotoId.value_or(0),
		.width = data.width.value_or(0),
		.height = data.height.value_or(0),
		.hasPosterPhoto = data.posterPhotoId.has_value(),
		.hasWidth = data.width.has_value(),
		.hasHeight = data.height.has_value(),
		.fullWidth = data.fullWidth,
		.allowScrolling = data.allowScrolling,
	};
	auto result = QByteArray();
	details::desktop_export_json_embed(
		&embed,
		context.json.nesting.size() - 1,
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichEmbedPost(
		RichSerializeContext &context,
		const Data::RichBlock &data) {
	auto photo = std::vector<RichJsonField>();
	AppendRichPhotoMetadata(
		photo,
		FindRichPhoto(context, data.authorPhotoId),
		"author_photo",
		"author_photo_skip_reason",
		"author_photo_file_size",
		"author_photo_width",
		"author_photo_height");
	const auto photoFields = photo
		| ranges::views::transform(BorrowRichJsonField)
		| ranges::to_vector;
	const auto date = LocalIsoDate(data.date);
	const auto unixtime = QString::number(data.date).toUtf8();
	const auto blocks = SerializeRichBlocks(context, data.blocks);
	const auto caption = SerializeRichCaption(context, data.caption);
	const auto post = details::JsonEmbedPost{
		.url = BorrowJsonBytes(data.url),
		.author = BorrowJsonBytes(data.author),
		.date = BorrowJsonBytes(date),
		.unixtime = BorrowJsonBytes(unixtime),
		.blocks = BorrowJsonBytes(blocks),
		.caption = BorrowJsonBytes(caption),
		.photoFields = photoFields.data(),
		.photoFieldCount = photoFields.size(),
		.webpageId = data.webpageId,
		.authorPhotoId = data.authorPhotoId,
	};
	auto result = QByteArray();
	details::desktop_export_json_embed_post(
		&post,
		context.json.nesting.size() - 1,
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeRichBlock(
		RichSerializeContext &context,
		const Data::RichBlock &data) {
	using Kind = Data::RichBlock::Kind;
	auto values = std::vector<RichJsonField>();
	if (data.kind != Kind::Embed
		&& data.kind != Kind::EmbedPost
		&& data.kind != Kind::List
		&& data.kind != Kind::Quote
		&& data.kind != Kind::Table
		&& data.kind != Kind::Details
		&& data.kind != Kind::Photo
		&& data.kind != Kind::Video
		&& data.kind != Kind::Audio
		&& data.kind != Kind::File
		&& data.kind != Kind::Cover
		&& data.kind != Kind::Collage
		&& data.kind != Kind::Slideshow
		&& data.kind != Kind::Map
		&& data.kind != Kind::InputMap) {
		values.emplace_back(
			"type",
			SerializeString(RichBlockKindToString(data.kind)));
	}
	{
		context.json.nesting.push_back(Context::kObject);
		const auto guard = gsl::finally([&] {
			context.json.nesting.pop_back();
		});
		switch (data.kind) {
		case Kind::Unsupported:
			values.emplace_back(
				"source_type",
				SerializeString("page_block_unsupported"));
			values.emplace_back("unsupported", "true");
			break;
		case Kind::Heading:
			values.emplace_back(
				"level",
				Data::NumberToString(data.headingLevel));
			values.emplace_back(
				"text",
				SerializeRichText(context, data.text));
			break;
		case Kind::Paragraph:
		case Kind::Footer:
		case Kind::Thinking:
			values.emplace_back(
				"text",
				SerializeRichText(context, data.text));
			break;
		case Kind::AuthorDate:
			values.emplace_back(
				"author",
				SerializeRichText(context, data.text));
			values.emplace_back("date", SerializeDate(data.date));
			values.emplace_back(
				"date_unixtime",
				SerializeDateRaw(data.date));
			break;
		case Kind::Code:
			values.emplace_back(
				"text",
				SerializeRichText(context, data.text));
			values.emplace_back(
				"language",
				SerializeString(data.language));
			break;
		case Kind::Divider:
			break;
		case Kind::Anchor:
			values.emplace_back("name", SerializeString(data.name));
			break;
		case Kind::List: {
			const auto items = SerializeRichListItems(context, data.listItems);
			const auto block = details::JsonListBlock{
				.items = BorrowJsonBytes(items),
				.listType = BorrowOptionalJsonBytes(data.orderedList.type),
				.start = data.orderedList.start.value_or(0),
				.ordered = data.listKind == Data::RichListKind::Ordered,
				.reversed = data.orderedList.reversed,
				.hasStart = data.orderedList.start.has_value(),
			};
			auto result = QByteArray();
			details::desktop_export_json_list_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::Quote: {
			const auto hasBlocks = (data.quoteContent
				== Data::RichQuoteContent::Blocks);
			const auto content = hasBlocks
				? SerializeRichBlocks(context, data.blocks)
				: SerializeRichText(context, data.text);
			const auto caption = SerializeRichText(context, data.quoteCaption);
			const auto block = details::JsonQuoteBlock{
				.content = BorrowJsonBytes(content),
				.caption = BorrowJsonBytes(caption),
				.hasBlocks = hasBlocks,
				.pullquote = data.pullquote,
			};
			auto result = QByteArray();
			details::desktop_export_json_quote_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::Photo: {
			auto photo = std::vector<RichJsonField>();
			AppendRichPhotoMetadata(
				photo,
				FindRichPhoto(context, data.photoId),
				"photo",
				"photo_skip_reason",
				"photo_file_size",
				"width",
				"height");
			const auto fields = photo
				| ranges::views::transform(BorrowRichJsonField)
				| ranges::to_vector;
			const auto caption = SerializeRichCaption(context, data.caption);
			const auto block = details::JsonPhotoBlock{
				.url = BorrowOptionalJsonBytes(data.optionalUrl),
				.caption = BorrowJsonBytes(caption),
				.fields = fields.data(),
				.fieldCount = fields.size(),
				.photoId = data.photoId,
				.webpageId = data.optionalWebpageId.value_or(0),
				.hasWebpageId = data.optionalWebpageId.has_value(),
				.spoiler = data.spoiler,
			};
			auto result = QByteArray();
			details::desktop_export_json_photo_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::Embed:
			return SerializeRichEmbed(context, data);
		case Kind::EmbedPost:
			return SerializeRichEmbedPost(context, data);
		case Kind::Cover:
		case Kind::Collage:
		case Kind::Slideshow: {
			const auto cover = (data.kind == Kind::Cover);
			if (cover) {
				Expects(data.blocks.size() == 1);
			}
			const auto content = cover
				? SerializeRichBlock(context, data.blocks.front())
				: SerializeRichBlocks(context, data.blocks);
			const auto caption = cover
				? QByteArray()
				: SerializeRichCaption(context, data.caption);
			const auto block = details::JsonRichGalleryBlock{
				.content = BorrowJsonBytes(content),
				.caption = BorrowJsonBytes(caption),
				.kind = std::uint8_t(
					cover ? 0 : (data.kind == Kind::Collage) ? 1 : 2),
			};
			auto result = QByteArray();
			details::desktop_export_json_rich_gallery_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::Channel:
			values.emplace_back(
				"channel",
				SerializeRichChannel(context, data.channel));
			break;
		case Kind::Video:
		case Kind::Audio:
		case Kind::File: {
			auto document = std::vector<RichJsonField>();
			AppendRichDocumentMetadata(
				document,
				FindRichDocument(context, data.documentId),
				true);
			const auto fields = document
				| ranges::views::transform(BorrowRichJsonField)
				| ranges::to_vector;
			const auto caption = SerializeRichCaption(context, data.caption);
			using DocumentKind = details::JsonDocumentBlockKind;
			const auto kind = (data.kind == Kind::Video)
				? DocumentKind::Video
				: (data.kind == Kind::Audio)
				? DocumentKind::Audio
				: DocumentKind::File;
			const auto block = details::JsonDocumentBlock{
				.caption = BorrowJsonBytes(caption),
				.fields = fields.data(),
				.fieldCount = fields.size(),
				.documentId = data.documentId,
				.kind = kind,
				.autoplay = data.autoplay,
				.loop = data.loop,
				.spoiler = data.spoiler,
			};
			auto result = QByteArray();
			details::desktop_export_json_document_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::Math:
			values.emplace_back("formula", SerializeString(data.formula));
			break;
		case Kind::Table: {
			const auto title = SerializeRichText(context, data.text);
			const auto rows = SerializeRichTableRows(context, data.tableRows);
			const auto block = details::JsonTableBlock{
				.title = BorrowJsonBytes(title),
				.rows = BorrowJsonBytes(rows),
				.bordered = data.bordered,
				.striped = data.striped,
				.compact = data.compact,
			};
			auto result = QByteArray();
			details::desktop_export_json_table_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::Details: {
			const auto title = SerializeRichText(context, data.text);
			const auto blocks = SerializeRichBlocks(context, data.blocks);
			const auto block = details::JsonDetailsBlock{
				.title = BorrowJsonBytes(title),
				.blocks = BorrowJsonBytes(blocks),
				.open = data.open,
			};
			auto result = QByteArray();
			details::desktop_export_json_details_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::RelatedArticles:
			values.emplace_back(
				"title",
				SerializeRichText(context, data.text));
			values.emplace_back(
				"articles",
				SerializeRichRelatedArticles(
					context,
					data.relatedArticles));
			break;
		case Kind::Map:
		case Kind::InputMap: {
			const auto geo = SerializeRichMapPoint(context, data.mapPoint);
			const auto zoom = Data::NumberToString(data.zoom);
			const auto width = Data::NumberToString(data.mapWidth);
			const auto height = Data::NumberToString(data.mapHeight);
			const auto caption = SerializeRichCaption(context, data.caption);
			const auto block = details::JsonRichMapBlock{
				.geo = BorrowJsonBytes(geo),
				.zoom = BorrowJsonBytes(zoom),
				.width = BorrowJsonBytes(width),
				.height = BorrowJsonBytes(height),
				.caption = BorrowJsonBytes(caption),
				.input = (data.kind == Kind::InputMap),
			};
			auto result = QByteArray();
			details::desktop_export_json_rich_map_block(
				&block,
				context.json.nesting.size() - 1,
				WriteExportJson,
				&result);
			return result;
		}
		case Kind::ButtonRow:
			values.emplace_back(
				"alignment",
				SerializeString(Data::RichButtonAlignmentToString(
					data.buttonAlignment)));
			values.emplace_back(
				"buttons",
				SerializeRichButtons(context, data.buttons));
			break;
		case Kind::Unknown:
			values.emplace_back(
				"source_type",
				SerializeString("unknown"));
			values.emplace_back("unsupported", "true");
			break;
		}
	}
	return SerializeRichObject(context.json, values);
}

QByteArray SerializeRichBlocks(
		RichSerializeContext &context,
		const std::vector<Data::RichBlock> &data) {
	return SerializeRichArray(
		context.json,
		data,
		[&](const Data::RichBlock &block) {
			return SerializeRichBlock(context, block);
		});
}

QByteArray SerializeRichMessage(
		Context &context,
		const Data::RichMessage &data) {
	auto richContext = RichSerializeContext{ context, data };
	context.nesting.push_back(Context::kObject);
	const auto guard = gsl::finally([&] {
		context.nesting.pop_back();
	});
	const auto blocks = SerializeRichBlocks(richContext, data.blocks);
	const auto message = details::JsonRichMessage{
		.blocks = BorrowJsonBytes(blocks),
		.rtl = data.rtl,
		.part = data.part,
	};
	auto result = QByteArray();
	details::desktop_export_json_rich_message(
		&message,
		context.nesting.size() - 1,
		WriteExportJson,
		&result);
	return result;
}

QByteArray SerializeMessage(
		Context &context,
		const Data::Message &message,
		const std::map<PeerId, Data::Peer> &peers,
		const QString &internalLinksDomain) {
	using namespace Data;

	if (v::is<UnsupportedMedia>(message.media.content)
		&& !message.richMessage) {
		return SerializeObject(context, {
			{ "id", Data::NumberToString(message.id) },
			{ "type", SerializeString("unsupported") }
		});
	}

	const auto peer = [&](PeerId peerId) -> const Peer& {
		if (const auto i = peers.find(peerId); i != end(peers)) {
			return i->second;
		}
		static auto empty = Peer{ User() };
		return empty;
	};
	const auto user = [&](UserId userId) -> const User& {
		if (const auto result = peer(userId).user()) {
			return *result;
		}
		static auto empty = User();
		return empty;
	};

	auto values = std::vector<std::pair<QByteArray, QByteArray>>{
	{ "id", NumberToString(message.id) },
	{
		"type",
		SerializeString(!v::is_null(message.action.content)
			? "service"
			: "message")
	},
	{ "date", SerializeDate(message.date) },
	{ "date_unixtime", SerializeDateRaw(message.date) },
	};
	context.nesting.push_back(Context::kObject);
	const auto serialized = [&] {
		context.nesting.pop_back();
		return SerializeObject(context, values);
	};

	const auto pushBare = [&](
			const QByteArray &key,
			const QByteArray &value) {
		if (!value.isEmpty()) {
			values.emplace_back(key, value);
		}
	};
	if (message.edited) {
		pushBare("edited", SerializeDate(message.edited));
		pushBare("edited_unixtime", SerializeDateRaw(message.edited));
	}

	const auto wrapPeerId = [&](PeerId peerId) {
		if (const auto chat = peerToChat(peerId)) {
			return SerializeString("chat"
				+ Data::NumberToString(chat.bare));
		} else if (const auto channel = peerToChannel(peerId)) {
			return SerializeString("channel"
				+ Data::NumberToString(channel.bare));
		}
		return SerializeString("user"
			+ Data::NumberToString(peerToUser(peerId).bare));
	};
	const auto push = [&](const QByteArray &key, const auto &value) {
		using V = std::decay_t<decltype(value)>;
		if constexpr (std::is_same_v<V, bool>) {
			pushBare(key, value ? "true" : "false");
		} else if constexpr (std::is_arithmetic_v<V>) {
			pushBare(key, Data::NumberToString(value));
		} else if constexpr (std::is_same_v<V, PeerId>) {
			pushBare(key, wrapPeerId(value));
		} else {
			const auto wrapped = QByteArray(value);
			if (!wrapped.isEmpty()) {
				pushBare(key, SerializeString(wrapped));
			}
		}
	};
	const auto wrapPeerName = [&](PeerId peerId) {
		return StringAllowNull(peer(peerId).name());
	};
	const auto wrapUserName = [&](UserId userId) {
		return StringAllowNull(user(userId).name());
	};
	const auto pushReplyToMsgId = [&](const QByteArray &label) {
		if (message.replyToMsgId) {
			push(label, message.replyToMsgId);
			if (message.replyToPeerId) {
				push("reply_to_peer_id", message.replyToPeerId);
			}
		}
	};
	const auto serializeUserNames = [&](const std::vector<UserId> &ids) {
		auto names = std::vector<QByteArray>();
		names.reserve(ids.size());
		for (const auto id : ids) {
			names.push_back(wrapUserName(id));
		}
		return SerializeArray(context, names);
	};
	const auto pushActor = [&] {
		if (message.fromId) {
			pushBare("actor", wrapPeerName(message.fromId));
			push("actor_id", message.fromId);
		}
	};
	const auto pushAction = [&](const QByteArray &action) {
		push("action", action);
	};
	const auto actionPrice = [](CreditsAmount price) {
		return details::JsonActionPrice{
			price.whole(),
			price.nano(),
			std::uint8_t(price.ton()),
		};
	};
	using Fields = decltype(values);
	const auto appendFields = [](
			void *context,
			const details::JsonField *fields,
			std::size_t count) noexcept {
		auto &result = *static_cast<Fields*>(context);
		for (auto i = std::size_t(); i != count; ++i) {
			const auto &[key, value] = fields[i];
			result.emplace_back(
				QByteArray(key.data, qsizetype(key.size)),
				QByteArray(value.data, qsizetype(value.size)));
		}
	};
	const auto pushTTL = [&](
			const QByteArray &label = "self_destruct_period_seconds") {
		if (const auto ttl = message.media.ttl) {
			push(label, ttl);
		}
	};

	using SkipReason = Data::File::SkipReason;
	const auto formatPath = [](
			const Data::File &file,
			const QByteArray &name = QByteArray()) -> QByteArray {
		Expects(!file.relativePath.isEmpty()
			|| file.skipReason != SkipReason::None);

		const auto pre = name.isEmpty() ? QByteArray() : name + ' ';
		switch (file.skipReason) {
		case SkipReason::Unavailable:
			return pre + "(File unavailable, please try again later)";
		case SkipReason::FileSize:
			return pre + "(File exceeds maximum size. "
				"Change data exporting settings to download.)";
		case SkipReason::FileType:
			return pre + "(File not included. "
				"Change data exporting settings to download.)";
		case SkipReason::None: return FormatFilePath(file);
		}
		Unexpected("Skip reason while writing file path.");
	};
	const auto pushPath = [&](const Data::File &file, const QByteArray &label) {
		push(label, formatPath(file));
	};
	const auto pushPhoto = [&](const Image &image) {
		pushPath(image.file, "photo");
		push("photo_file_size", image.file.size);
		if (image.width && image.height) {
			push("width", image.width);
			push("height", image.height);
		}
	};
	const auto pushSpoiler = [&](const auto &media) {
		if (media.spoilered) {
			push("media_spoiler", true);
		}
	};

	const auto pushMembership = [&](const details::JsonMembershipAction &input) {
		details::desktop_export_json_membership_action(
			&input,
			appendFields,
			&values);
	};
	v::match(message.action.content, [&](const ActionChatCreate &data) {
		pushActor();
		const auto members = serializeUserNames(data.userIds);
		pushMembership({
			BorrowJsonBytes(data.title),
			BorrowJsonBytes(members),
			details::JsonMembershipAction::CreateGroup,
		});
	}, [&](const ActionChatEditTitle &data) {
		pushActor();
		pushMembership({
			BorrowJsonBytes(data.title),
			{},
			details::JsonMembershipAction::EditGroupTitle,
		});
	}, [&](const ActionChatEditPhoto &data) {
		pushActor();
		const auto &image = data.photo.image;
		const auto path = formatPath(image.file);
		const auto input = details::JsonGroupPhotoAction{
			BorrowJsonBytes(path),
			image.file.size,
			image.width,
			image.height,
			std::uint8_t(data.photo.spoilered),
		};
		details::desktop_export_json_group_photo_action(
			&input,
			appendFields,
			&values);
	}, [&](const ActionChatDeletePhoto &data) {
		pushActor();
		pushAction("delete_group_photo");
	}, [&](const ActionChatAddUser &data) {
		pushActor();
		const auto members = serializeUserNames(data.userIds);
		pushMembership({
			{},
			BorrowJsonBytes(members),
			details::JsonMembershipAction::InviteMembers,
		});
	}, [&](const ActionChatDeleteUser &data) {
		pushActor();
		const auto members = serializeUserNames({ data.userId });
		pushMembership({
			{},
			BorrowJsonBytes(members),
			details::JsonMembershipAction::RemoveMembers,
		});
	}, [&](const ActionChatJoinedByLink &data) {
		pushActor();
		const auto inviter = wrapUserName(data.inviterId);
		pushMembership({
			{},
			BorrowJsonBytes(inviter),
			details::JsonMembershipAction::JoinGroupByLink,
		});
	}, [&](const ActionChannelCreate &data) {
		pushActor();
		pushMembership({
			BorrowJsonBytes(data.title),
			{},
			details::JsonMembershipAction::CreateChannel,
		});
	}, [&](const ActionChatMigrateTo &data) {
		pushActor();
		pushAction("migrate_to_supergroup");
	}, [&](const ActionChannelMigrateFrom &data) {
		pushActor();
		pushMembership({
			BorrowJsonBytes(data.title),
			{},
			details::JsonMembershipAction::MigrateFromGroup,
		});
	}, [&](const ActionPinMessage &data) {
		pushActor();
		pushAction("pin_message");
		pushReplyToMsgId("message_id");
	}, [&](const ActionHistoryClear &data) {
		pushActor();
		pushAction("clear_history");
	}, [&](const ActionGameScore &data) {
		pushActor();
		pushAction("score_in_game");
		pushReplyToMsgId("game_message_id");
		push("score", data.score);
	}, [&](const ActionPaymentSent &data) {
		const auto replyToPeerId = (message.replyToMsgId
				&& message.replyToPeerId)
			? wrapPeerId(message.replyToPeerId)
			: QByteArray();
		const auto input = details::JsonPaymentSent{
			.amount = data.amount,
			.currency = BorrowJsonBytes(data.currency),
			.replyToPeerId = BorrowJsonBytes(replyToPeerId),
			.replyToMsgId = message.replyToMsgId,
			.recurringUsed = std::uint8_t(data.recurringUsed),
			.recurringInit = std::uint8_t(data.recurringInit),
		};
		details::desktop_export_json_payment_sent(
			&input,
			appendFields,
			&values);
	}, [&](const ActionPhoneCall &data) {
		pushActor();
		using State = ActionPhoneCall::State;
		static_assert(std::uint8_t(State::Unknown) == 0
			&& std::uint8_t(State::Missed) == 1
			&& std::uint8_t(State::Disconnect) == 2
			&& std::uint8_t(State::Hangup) == 3
			&& std::uint8_t(State::Busy) == 4
			&& std::uint8_t(State::MigrateConferenceCall) == 5
			&& std::uint8_t(State::Invitation) == 6
			&& std::uint8_t(State::Active) == 7);
		const auto input = details::JsonPhoneCall{
			.duration = data.duration,
			.conference = std::uint8_t(data.conferenceId != 0),
			.state = std::uint8_t(data.state),
		};
		details::desktop_export_json_phone_call(
			&input,
			appendFields,
			&values);
	}, [&](const ActionScreenshotTaken &data) {
		pushActor();
		pushAction("take_screenshot");
	}, [&](const ActionCustomAction &data) {
		pushActor();
		push("information_text", data.message);
	}, [&](const ActionBotAllowed &data) {
		const auto input = details::JsonBotAllowed{
			.appId = data.appId,
			.app = BorrowJsonBytes(data.app),
			.domain = BorrowJsonBytes(data.domain),
			.attachMenu = std::uint8_t(data.attachMenu),
			.fromRequest = std::uint8_t(data.fromRequest),
		};
		details::desktop_export_json_bot_allowed(&input, appendFields, &values);
	}, [&](const ActionSecureValuesSent &data) {
		auto types = std::vector<std::int32_t>();
		types.reserve(data.types.size());
		for (const auto type : data.types) {
			types.push_back(std::int32_t(type));
		}
		details::desktop_export_json_secure_values_sent(
			types.data(),
			types.size(),
			context.nesting.size(),
			appendFields,
			&values);
	}, [&](const ActionContactSignUp &data) {
		pushActor();
		pushAction("joined_telegram");
	}, [&](const ActionGeoProximityReached &data) {
		const auto from = data.fromId
			? wrapPeerName(data.fromId)
			: QByteArray();
		const auto fromId = data.fromId
			? wrapPeerId(data.fromId)
			: QByteArray();
		const auto to = data.toId
			? wrapPeerName(data.toId)
			: QByteArray();
		const auto toId = data.toId
			? wrapPeerId(data.toId)
			: QByteArray();
		const auto input = details::JsonGeoProximityReached{
			.from = BorrowJsonBytes(from),
			.fromId = BorrowJsonBytes(fromId),
			.to = BorrowJsonBytes(to),
			.toId = BorrowJsonBytes(toId),
			.distance = data.distance,
		};
		details::desktop_export_json_geo_proximity_reached(
			&input,
			appendFields,
			&values);
	}, [&](const ActionPhoneNumberRequest &data) {
		pushActor();
		pushAction("requested_phone_number");
	}, [&](const ActionGroupCall &data) {
		pushActor();
		const auto input = details::JsonGroupCall{ .duration = data.duration };
		details::desktop_export_json_group_call(
			&input,
			appendFields,
			&values);
	}, [&](const ActionInviteToGroupCall &data) {
		pushActor();
		const auto members = serializeUserNames(data.userIds);
		const auto input = details::JsonInviteToGroupCall{
			.members = BorrowJsonBytes(members),
		};
		details::desktop_export_json_invite_to_group_call(
			&input,
			appendFields,
			&values);
	}, [&](const ActionSetMessagesTTL &data) {
		pushActor();
		pushAction("set_messages_ttl");
		push("period", data.period);
	}, [&](const ActionGroupCallScheduled &data) {
		pushActor();
		const auto input = details::JsonGroupCallScheduled{ .date = data.date };
		details::desktop_export_json_group_call_scheduled(
			&input,
			appendFields,
			&values);
	}, [&](const ActionSetChatTheme &data) {
		pushActor();
		pushAction("edit_chat_theme");
		if (!data.emoji.isEmpty()) {
			push("emoticon", data.emoji.toUtf8());
		}
	}, [&](const ActionChatJoinedByRequest &data) {
		pushActor();
		pushAction("join_group_by_request");
	}, [&](const ActionChatJoinedViaCommunity &data) {
		pushActor();
		pushAction("join_group_via_community");
		push("community_id", data.communityId.bare);
	}, [&](const ActionWebViewDataSent &data) {
		pushAction("send_webview_data");
		push("button_text", data.text);
	}, [&](const ActionGiftPremium &data) {
		pushActor();
		const auto input = details::JsonGiftPremium{
			.cost = BorrowJsonBytes(data.cost),
			.days = data.days,
		};
		details::desktop_export_json_gift_premium(
			&input,
			appendFields,
			&values);
	}, [&](const ActionTopicCreate &data) {
		pushActor();
		pushAction("topic_created");
		push("title", data.title);
	}, [&](const ActionTopicEdit &data) {
		pushActor();
		pushAction("topic_edit");
		if (!data.title.isEmpty()) {
			push("new_title", data.title);
		}
		if (data.iconEmojiId) {
			push("new_icon_emoji_id", *data.iconEmojiId);
		}
	}, [&](const ActionSuggestProfilePhoto &data) {
		pushActor();
		pushAction("suggest_profile_photo");
		pushPhoto(data.photo.image);
		pushSpoiler(data.photo);
	}, [&](const ActionRequestedPeer &data) {
		pushActor();
		auto peers = std::vector<std::uint64_t>();
		peers.reserve(data.peers.size());
		for (const auto &one : data.peers) {
			peers.push_back(one.value);
		}
		const auto input = details::JsonRequestedPeer{
			.peers = peers.data(),
			.count = peers.size(),
			.depth = context.nesting.size(),
			.buttonId = data.buttonId,
		};
		details::desktop_export_json_requested_peer(
			&input,
			appendFields,
			&values);
	}, [&](const ActionGiftCode &data) {
		const auto boostPeerId = data.boostPeerId
			? wrapPeerId(data.boostPeerId)
			: QByteArray();
		const auto input = details::JsonGiftCode{
			.code = BorrowJsonBytes(data.code),
			.boostPeerId = BorrowJsonBytes(boostPeerId),
			.days = data.days,
			.unclaimed = std::uint8_t(data.unclaimed),
			.viaGiveaway = std::uint8_t(data.viaGiveaway),
		};
		details::desktop_export_json_gift_code(
			&input,
			appendFields,
			&values);
	}, [&](const ActionGiveawayLaunch &data) {
		pushAction("giveaway_launch");
	}, [&](const ActionGiveawayResults &data) {
		const auto input = details::JsonGiveawayServiceResults{
			.winners = data.winners,
			.unclaimed = data.unclaimed,
			.credits = std::uint8_t(data.credits),
		};
		details::desktop_export_json_giveaway_service_results(
			&input,
			appendFields,
			&values);
	}, [&](const ActionSetChatWallPaper &data) {
		pushActor();
		pushAction(data.same
			? "set_same_chat_wallpaper"
			: "set_chat_wallpaper");
		pushReplyToMsgId("message_id");
	}, [&](const ActionBoostApply &data) {
		pushActor();
		pushAction("boost_apply");
		push("boosts", data.boosts);
	}, [&](const ActionPaymentRefunded &data) {
		const auto peerName = wrapPeerName(data.peerId);
		const auto peerId = wrapPeerId(data.peerId);
		const auto input = details::JsonPaymentRefunded{
			.amount = data.amount,
			.currency = BorrowJsonBytes(data.currency),
			.peerName = BorrowJsonBytes(peerName),
			.peerId = BorrowJsonBytes(peerId),
			.chargeId = BorrowJsonBytes(data.transactionId),
		};
		details::desktop_export_json_payment_refunded(
			&input,
			appendFields,
			&values);
	}, [&](const ActionGiftCredits &data) {
		pushActor();
		const auto input = details::JsonGiftCredits{
			.cost = BorrowJsonBytes(data.cost),
			.whole = data.amount.whole(),
			.nano = data.amount.nano(),
			.ton = std::uint8_t(data.amount.ton()),
			.hasAmount = std::uint8_t(bool(data.amount)),
		};
		details::desktop_export_json_gift_credits(
			&input,
			appendFields,
			&values);
	}, [&](const ActionPrizeStars &data) {
		pushActor();
		const auto peerId = wrapPeerId(data.peerId);
		const auto peerName = wrapPeerName(data.peerId);
		const auto input = details::JsonPrizeStars{
			.peerId = BorrowJsonBytes(peerId),
			.peerName = BorrowJsonBytes(peerName),
			.amount = data.amount,
			.transactionId = BorrowJsonBytes(data.transactionId),
			.giveawayMsgId = data.giveawayMsgId,
			.isUnclaimed = std::uint8_t(data.isUnclaimed),
		};
		details::desktop_export_json_prize_stars(
			&input,
			appendFields,
			&values);
	}, [&](const ActionStarGift &data) {
		pushActor();
		const auto input = details::JsonStarGiftAction{
			.price = actionPrice(data.offerPrice),
			.giftId = data.giftId,
			.stars = data.stars,
			.expires = data.offerExpireAt,
			.limited = std::uint8_t(data.limited),
			.anonymous = std::uint8_t(data.anonymous),
			.offer = std::uint8_t(data.offer),
			.outcome = std::uint8_t(data.offerOutcome),
			.expired = std::uint8_t(data.offerExpired),
			.accepted = std::uint8_t(data.offerAccepted),
			.declined = std::uint8_t(data.offerDeclined),
		};
		details::desktop_export_json_star_gift_action(
			&input,
			appendFields,
			&values);
		if (!data.offer) {
			pushBare("gift_text", SerializeText(context, data.text));
		}
	}, [&](const ActionPaidMessagesRefunded &data) {
		pushActor();
		const auto input = details::JsonPaidMessagesRefunded{
			.messages = data.messages,
			.stars = data.stars,
		};
		details::desktop_export_json_paid_messages_refund(
			&input,
			appendFields,
			&values);
	}, [&](const ActionPaidMessagesPrice &data) {
		pushActor();
		const auto input = details::JsonPaidMessagesPrice{
			.stars = data.stars,
			.broadcastAllowed = std::uint8_t(data.broadcastAllowed),
		};
		details::desktop_export_json_paid_messages_price_change(
			&input,
			appendFields,
			&values);
	}, [&](const ActionTodoCompletions &data) {
		pushActor();
		pushAction("todo_completions");
		const auto serializeIds = [](const std::vector<int> &ids) {
			auto result = QByteArray();
			details::desktop_export_json_todo_completion_ids(
				ids.data(),
				ids.size(),
				WriteExportJson,
				&result);
			return result;
		};
		pushBare("completed", serializeIds(data.completed));
		pushBare("incompleted", serializeIds(data.incompleted));
	}, [&](const ActionTodoAppendTasks &data) {
		pushActor();
		pushAction("todo_append_tasks");
		pushBare("items", SerializeTodoItems(context, data.items));
	}, [&](const ActionPollAppendAnswer &data) {
		pushActor();
		pushAction("poll_append_answer");
		push("option", data.option);
	}, [&](const ActionPollDeleteAnswer &data) {
		pushActor();
		pushAction("poll_delete_answer");
		push("option", data.option);
	}, [&](const ActionSuggestedPostApproval &data) {
		pushActor();
		const auto input = details::JsonSuggestedPostApproval{
			.price = actionPrice(data.price),
			.comment = BorrowJsonBytes(data.rejectComment),
			.scheduledDate = data.scheduleDate,
			.rejected = std::uint8_t(data.rejected),
		};
		details::desktop_export_json_suggested_post_approval(
			&input,
			appendFields,
			&values);
	}, [&](const ActionSuggestedPostSuccess &data) {
		pushActor();
		const auto price = actionPrice(data.price);
		details::desktop_export_json_suggested_post_success(
			&price,
			appendFields,
			&values);
	}, [&](const ActionSuggestedPostRefund &data) {
		pushActor();
		details::desktop_export_json_suggested_post_refund(
			std::uint8_t(data.payerInitiated),
			appendFields,
			&values);
	}, [&](const ActionSuggestBirthday &data) {
		pushActor();
		pushAction("suggest_birthday");
		push("day", data.birthday.day());
		push("month", data.birthday.month());
		if (const auto year = data.birthday.year()) {
			push("year", year);
		}
	}, [&](const ActionNoForwardsToggle &data) {
		pushActor();
		pushAction("no_forwards_toggle");
		push("new_value", data.newValue);
	}, [&](const ActionNoForwardsRequest &data) {
		pushActor();
		pushAction("no_forwards_request");
		push("expired", data.expired);
		push("new_value", data.newValue);
	}, [&](const ActionNewCreatorPending &data) {
		pushActor();
		pushAction("new_creator_pending");
		pushBare("new_creator", wrapUserName(data.newCreatorId));
	}, [&](const ActionChangeCreator &data) {
		pushActor();
		pushAction("change_creator");
		pushBare("new_creator", wrapUserName(data.newCreatorId));
	}, [&](const ActionManagedBotCreated &data) {
		pushActor();
		pushAction("managed_bot_created");
		pushBare("bot", wrapUserName(data.botId));
	}, [&](const ActionGramTransfer &data) {
		pushActor();
		const auto input = details::JsonGramTransfer{
			.amount = data.amount,
			.peerAddress = BorrowJsonBytes(data.peerAddress),
			.transactionId = BorrowJsonBytes(data.transactionId),
			.comment = BorrowJsonBytes(data.comment),
			.onrampProviderName = BorrowJsonBytes(data.onrampProviderName),
			.commentEncrypted = std::uint8_t(data.commentEncrypted),
			.out = std::uint8_t(message.out),
		};
		details::desktop_export_json_gram_transfer(
			&input,
			appendFields,
			&values);
	}, [&](const ActionWalletTonConnectRequest &data) {
		pushActor();
		const auto input = details::JsonWalletTonConnectRequest{
			.sessionId = data.sessionId,
			.expires = data.expires,
			.topic = BorrowJsonBytes(data.topic),
			.traceId = BorrowJsonBytes(data.traceId),
			.accepted = std::uint8_t(data.accepted),
			.declined = std::uint8_t(data.declined),
		};
		details::desktop_export_json_ton_connect_request(
			&input,
			appendFields,
			&values);
	}, [&](const ActionNoPaidMessagesTokenUsed &data) {
		pushActor();
		pushAction("no_paid_messages_token_used");
	}, [&](const ActionBotInvite &data) {
		pushActor();
		pushAction("bot_invite");
		pushBare("inviter", wrapUserName(data.inviterId));
	}, [](v::null_t) {});

	if (v::is_null(message.action.content)) {
		const auto from = message.fromId
			? wrapPeerName(message.fromId)
			: QByteArray();
		const auto fromId = message.fromId
			? wrapPeerId(message.fromId)
			: QByteArray();
		const auto forwardedFrom = message.forwardedFromId
			? wrapPeerName(message.forwardedFromId)
			: !message.forwardedFromName.isEmpty()
			? StringAllowNull(message.forwardedFromName)
			: QByteArray();
		const auto forwardedFromId = message.forwardedFromId
			? wrapPeerId(message.forwardedFromId)
			: QByteArray();
		const auto savedFrom = message.savedFromChatId
			? wrapPeerName(message.savedFromChatId)
			: QByteArray();
		const auto replyToMessageId = message.replyToMsgId
			? NumberToString(message.replyToMsgId)
			: QByteArray();
		const auto replyToPeerId = (message.replyToMsgId && message.replyToPeerId)
			? wrapPeerId(message.replyToPeerId)
			: QByteArray();
		const auto viaBot = message.viaBotId
			? FormatUsername(user(message.viaBotId).username)
			: QByteArray();
		const auto origins = details::JsonMessageOrigins{
			BorrowJsonBytes(from),
			BorrowJsonBytes(fromId),
			BorrowJsonBytes(message.signature),
			BorrowJsonBytes(forwardedFrom),
			BorrowJsonBytes(forwardedFromId),
			BorrowJsonBytes(savedFrom),
			BorrowJsonBytes(replyToMessageId),
			BorrowJsonBytes(replyToPeerId),
			BorrowJsonBytes(viaBot),
		};
		details::desktop_export_json_message_origins(
			&origins,
			appendFields,
			&values);
	}

	v::match(message.media.content, [&](const Photo &photo) {
		pushPhoto(photo.image);
		pushSpoiler(photo);
		pushTTL();
	}, [&](const Document &data) {
		const auto filePath = formatPath(data.file);
		const auto thumbnailPath = (data.thumb.width > 0)
			? formatPath(data.thumb.file)
			: QByteArray();
		const auto fileSize = NumberToString(data.file.size);
		const auto thumbnailSize = (data.thumb.width > 0)
			? NumberToString(data.thumb.file.size)
			: QByteArray();
		const auto duration = data.duration ? NumberToString(data.duration) : QByteArray();
		const auto dimensions = (data.width && data.height);
		const auto width = dimensions ? NumberToString(data.width) : QByteArray();
		const auto height = dimensions ? NumberToString(data.height) : QByteArray();
		const auto ttl = message.media.ttl ? NumberToString(message.media.ttl) : QByteArray();
		const auto input = details::JsonDocumentMetadata{
			BorrowJsonBytes(filePath),
			BorrowJsonBytes(data.name),
			BorrowJsonBytes(fileSize),
			BorrowJsonBytes(thumbnailPath),
			BorrowJsonBytes(thumbnailSize),
			BorrowJsonBytes(data.stickerEmoji),
			BorrowJsonBytes(data.songPerformer),
			BorrowJsonBytes(data.songTitle),
			BorrowJsonBytes(data.mime),
			BorrowJsonBytes(duration),
			BorrowJsonBytes(width),
			BorrowJsonBytes(height),
			BorrowJsonBytes(ttl),
			std::uint8_t(data.isSticker),
			std::uint8_t(data.isVideoMessage),
			std::uint8_t(data.isVoiceMessage),
			std::uint8_t(data.isAnimated),
			std::uint8_t(data.isVideoFile),
			std::uint8_t(data.isAudioFile),
			std::uint8_t(data.spoilered),
		};
		details::desktop_export_json_document_metadata(
			&input,
			appendFields,
			&values);
	}, [&](const SharedContact &data) {
		const auto phone = FormatPhoneNumber(data.info.phoneNumber);
		const auto hasVcard = !data.vcard.content.isEmpty();
		const auto path = hasVcard ? formatPath(data.vcard) : QByteArray();
		const auto size = hasVcard
			? NumberToString(data.vcard.size)
			: QByteArray();
		const auto input = details::JsonMessageSharedContact{
			BorrowJsonBytes(data.info.firstName),
			BorrowJsonBytes(data.info.lastName),
			BorrowJsonBytes(phone),
			BorrowJsonBytes(path),
			BorrowJsonBytes(size),
			context.nesting.size(),
		};
		details::desktop_export_json_message_shared_contact(
			&input,
			appendFields,
			&values);
	}, [&](const GeoPoint &data) {
		const auto latitude = data.valid
			? NumberToString(data.latitude)
			: QByteArray();
		const auto longitude = data.valid
			? NumberToString(data.longitude)
			: QByteArray();
		const auto ttl = message.media.ttl
			? NumberToString(message.media.ttl)
			: QByteArray();
		const auto input = details::JsonMessageGeoPoint{
			BorrowJsonBytes(latitude),
			BorrowJsonBytes(longitude),
			BorrowJsonBytes(ttl),
			context.nesting.size(),
		};
		details::desktop_export_json_message_geo_point(
			&input,
			appendFields,
			&values);
	}, [&](const Venue &data) {
		const auto latitude = data.point.valid
			? NumberToString(data.point.latitude)
			: QByteArray();
		const auto longitude = data.point.valid
			? NumberToString(data.point.longitude)
			: QByteArray();
		const auto input = details::JsonMessageVenue{
			BorrowJsonBytes(data.title),
			BorrowJsonBytes(data.address),
			BorrowJsonBytes(latitude),
			BorrowJsonBytes(longitude),
			context.nesting.size(),
		};
		details::desktop_export_json_message_venue(
			&input,
			appendFields,
			&values);
	}, [&](const Game &data) {
		auto link = QByteArray();
		if (data.botId != 0 && !data.shortName.isEmpty()) {
			const auto bot = user(data.botId);
			if (bot.isBot && !bot.username.isEmpty()) {
				link = internalLinksDomain.toUtf8()
					+ bot.username
					+ "?game="
					+ data.shortName;
			}
		}
		const auto input = details::JsonMessageGame{
			BorrowJsonBytes(data.title),
			BorrowJsonBytes(data.description),
			BorrowJsonBytes(link),
		};
		details::desktop_export_json_message_game(
			&input,
			appendFields,
			&values);
	}, [&](const Invoice &data) {
		const auto amount = NumberToString(data.amount);
		const auto receipt = data.receiptMsgId
			? NumberToString(data.receiptMsgId)
			: QByteArray();
		const auto input = details::JsonMessageInvoice{
			BorrowJsonBytes(data.title),
			BorrowJsonBytes(data.description),
			BorrowJsonBytes(amount),
			BorrowJsonBytes(data.currency),
			BorrowJsonBytes(receipt),
			context.nesting.size(),
		};
		details::desktop_export_json_message_invoice(
			&input,
			appendFields,
			&values);
	}, [&](const Poll &data) {
		context.nesting.push_back(Context::kObject);
		context.nesting.push_back(Context::kArray);
		auto storage = std::vector<QByteArray>();
		auto answers = std::vector<details::JsonPollAnswer>();
		storage.reserve(data.answers.size());
		answers.reserve(data.answers.size());
		for (const auto &answer : data.answers) {
			const auto &text = storage.emplace_back(
				SerializeText(context, answer.text));
			answers.push_back({
				BorrowJsonBytes(text),
				answer.votes,
				std::uint8_t(answer.my),
			});
		}
		context.nesting.pop_back();
		context.nesting.pop_back();

		const auto question = SerializeText(context, data.question);
		auto result = QByteArray();
		details::desktop_export_json_poll(
			BorrowJsonBytes(question),
			data.closed ? 1 : 0,
			data.totalVotes,
			answers.data(),
			answers.size(),
			context.nesting.size(),
			WriteExportJson,
			&result);
		pushBare("poll", result);
	}, [&](const TodoList &data) {
		pushBare("todo_list", SerializeTodoItems(context, data.items, &data));
	}, [&](const GiveawayStart &data) {
		const auto channels = ranges::views::all(
			data.channels
		) | ranges::views::transform([](ChannelId id) {
			return std::uint64_t(id.bare);
		}) | ranges::to_vector;
		const auto countryStrings = ranges::views::all(
			data.countries
		) | ranges::views::transform([](const QString &code) {
			return code.toUtf8();
		}) | ranges::to_vector;
		const auto countries = ranges::views::all(
			countryStrings
		) | ranges::views::transform(BorrowJsonBytes) | ranges::to_vector;
		const auto additionalPrize = data.additionalPrize.toUtf8();
		const auto untilDate = LocalIsoDate(data.untilDate);
		const auto input = details::JsonGiveawayStart{
			.channels = channels.data(),
			.channelCount = channels.size(),
			.countries = countries.data(),
			.countryCount = countries.size(),
			.additionalPrize = BorrowJsonBytes(additionalPrize),
			.untilDate = BorrowJsonBytes(untilDate),
			.stars = data.credits,
			.quantity = data.quantity,
			.months = data.months,
			.onlyNewSubscribers = std::uint8_t(!data.all),
		};
		auto result = QByteArray();
		details::desktop_export_json_giveaway_start(
			&input,
			context.nesting.size(),
			WriteExportJson,
			&result);
		pushBare("giveaway_information", result);
	}, [&](const GiveawayResults &data) {
		const auto winners = ranges::views::all(
			data.winners
		) | ranges::views::transform([](PeerId id) {
			return std::uint64_t(id.value);
		}) | ranges::to_vector;
		const auto additionalPrize = data.additionalPrize.toUtf8();
		const auto untilDate = LocalIsoDate(data.untilDate);
		const auto input = details::JsonGiveawayResults{
			.winners = winners.data(),
			.winnerCount = winners.size(),
			.additionalPrize = BorrowJsonBytes(additionalPrize),
			.untilDate = BorrowJsonBytes(untilDate),
			.channel = data.channel.bare,
			.stars = data.credits,
			.launchMessageId = data.launchId,
			.additionalPeersCount = data.additionalPeersCount,
			.winnersCount = data.winnersCount,
			.unclaimedCount = data.unclaimedCount,
			.months = data.months,
			.refunded = std::uint8_t(data.refunded),
			.onlyNewSubscribers = std::uint8_t(!data.all),
		};
		auto result = QByteArray();
		details::desktop_export_json_giveaway_results(
			&input,
			context.nesting.size(),
			WriteExportJson,
			&result);
		pushBare("giveaway_results", result);
	}, [&](const PaidMedia &data) {
		push("paid_stars_amount", data.stars);
	}, [&](const UnsupportedMedia &) {
		Expects(message.richMessage.has_value());
	}, [](v::null_t) {});

	if (message.richMessage) {
		pushBare(
			"rich_message",
			SerializeRichMessage(context, *message.richMessage));
	} else {
		pushBare("text", SerializeText(context, message.text));
		pushBare("text_entities", SerializeText(context, message.text, true));
	}

	if (!message.inlineButtonRows.empty()) {
		auto rowSizes = std::vector<std::size_t>();
		rowSizes.reserve(message.inlineButtonRows.size());
		auto buttonCount = std::size_t(0);
		for (const auto &row : message.inlineButtonRows) {
			rowSizes.push_back(row.size());
			buttonCount += row.size();
		}
		struct ButtonStrings {
			QByteArray type;
			QByteArray text;
			QByteArray data;
			QByteArray forwardText;
		};
		auto strings = std::vector<ButtonStrings>();
		auto buttons = std::vector<details::JsonKeyboardButton>();
		strings.reserve(buttonCount);
		buttons.reserve(buttonCount);
		for (const auto &row : message.inlineButtonRows) {
			for (const auto &entry : row) {
				using Type = HistoryMessageMarkupButton::Type;
				const auto isCallback = (entry.type == Type::Callback)
					|| (entry.type == Type::CallbackWithPassword);
				const auto &values = strings.emplace_back(
					ButtonStrings{
						HistoryMessageMarkupButton::TypeToString(entry),
						entry.text.toUtf8(),
						isCallback
							? entry.data.toBase64(QByteArray::Base64UrlEncoding
								| QByteArray::OmitTrailingEquals)
							: entry.data,
						entry.forwardText.toUtf8(),
					});
				buttons.push_back({
					.type = BorrowJsonBytes(values.type),
					.text = BorrowJsonBytes(values.text),
					.data = BorrowJsonBytes(values.data),
					.forwardText = BorrowJsonBytes(values.forwardText),
					.buttonId = entry.buttonId,
					.isCallback = isCallback,
				});
			}
		}
		auto result = QByteArray();
		details::desktop_export_json_keyboard_rows(
			rowSizes.data(),
			rowSizes.size(),
			buttons.data(),
			buttons.size(),
			context.nesting.size(),
			WriteExportJson,
			&result);
		pushBare("inline_bot_buttons", result);
	}

	if (!message.reactions.empty()) {
		auto recentCount = std::size_t(0);
		for (const auto &reaction : message.reactions) {
			recentCount += reaction.recent.size();
		}
		auto reactionBytes = std::vector<std::array<QByteArray, 2>>();
		auto recentBytes = std::vector<std::array<QByteArray, 3>>();
		auto reactions = std::vector<details::JsonReaction>();
		auto recents = std::vector<details::JsonRecentReaction>();
		reactionBytes.reserve(message.reactions.size());
		recentBytes.reserve(recentCount);
		reactions.reserve(message.reactions.size());
		recents.reserve(recentCount);
		for (const auto &reaction : message.reactions) {
			auto key = details::JsonBytes{};
			auto value = QByteArray();
			switch (reaction.type) {
			case Reaction::Type::Emoji:
				key = { "emoji", sizeof("emoji") - 1 };
				value = reaction.emoji.toUtf8();
				break;
			case Reaction::Type::CustomEmoji:
				key = { "document_id", sizeof("document_id") - 1 };
				value = reaction.documentId;
				break;
			case Reaction::Type::Empty:
			case Reaction::Type::Paid:
				break;
			}
			reactionBytes.push_back({
				Reaction::TypeToString(reaction),
				std::move(value),
			});
			const auto &bytes = reactionBytes.back();
			reactions.push_back({
				.type = BorrowJsonBytes(bytes[0]),
				.valueKey = key,
				.value = BorrowJsonBytes(bytes[1]),
				.recentCount = reaction.recent.size(),
				.count = reaction.count,
			});
			for (const auto &recent : reaction.recent) {
				recentBytes.push_back({
					wrapPeerName(recent.peerId),
					wrapPeerId(recent.peerId),
					SerializeDate(recent.date),
				});
				const auto &recentValues = recentBytes.back();
				recents.push_back({
					BorrowJsonBytes(recentValues[0]),
					BorrowJsonBytes(recentValues[1]),
					BorrowJsonBytes(recentValues[2]),
				});
			}
		}
		auto result = QByteArray();
		details::desktop_export_json_reactions(
			reactions.data(),
			reactions.size(),
			recents.data(),
			recents.size(),
			context.nesting.size() + 1,
			WriteExportJson,
			&result);
		pushBare("reactions", result);
	}

	return serialized();
}

} // namespace

Result JsonWriter::start(
		const Settings &settings,
		const Environment &environment,
		Stats *stats) {
	Expects(_output == nullptr);
	Expects(settings.path.endsWith('/'));

	_settings = base::duplicate(settings);
	_environment = environment;
	_stats = stats;
	_output = fileWithRelativePath(mainFileRelativePath());
	if (_settings.onlySinglePeer()) {
		return Result::Success();
	}
	auto block = pushNesting(Context::kObject);
	block.append(prepareObjectItemStart("about"));
	block.append(SerializeString(_environment.aboutTelegram));
	return _output->writeBlock(block);
}

QByteArray JsonWriter::pushNesting(Context::Type type) {
	Expects(_output != nullptr);

	_context.nesting.push_back(type);
	_currentNestingHadItem = false;
	return (type == Context::kObject ? "{" : "[");
}

QByteArray JsonWriter::prepareObjectItemStart(const QByteArray &key) {
	const auto guard = gsl::finally([&] { _currentNestingHadItem = true; });
	const auto bytes = BorrowJsonBytes(key);
	auto result = QByteArray();
	details::desktop_export_json_item_start(
		&bytes,
		_context.nesting.size(),
		_currentNestingHadItem,
		WriteExportJson,
		&result);
	return result;
}

QByteArray JsonWriter::prepareArrayItemStart() {
	const auto guard = gsl::finally([&] { _currentNestingHadItem = true; });
	auto result = QByteArray();
	details::desktop_export_json_item_start(
		nullptr,
		_context.nesting.size(),
		_currentNestingHadItem,
		WriteExportJson,
		&result);
	return result;
}

QByteArray JsonWriter::popNesting() {
	Expects(_output != nullptr);
	Expects(!_context.nesting.empty());

	const auto type = Context::Type(_context.nesting.back());
	_context.nesting.pop_back();

	_currentNestingHadItem = true;
	auto result = QByteArray();
	details::desktop_export_json_close(
		_context.nesting.size(),
		(type == Context::kObject ? '}' : ']'),
		WriteExportJson,
		&result);
	return result;
}

Result JsonWriter::writePersonal(const Data::PersonalInfo &data) {
	Expects(_output != nullptr);

	const auto &info = data.user.info;
	const auto phone = Data::FormatPhoneNumber(info.phoneNumber);
	const auto username = FormatUsername(data.user.username);
	auto block = QByteArray();
	details::desktop_export_json_personal({
		data.user.bareId,
		BorrowJsonBytes(info.firstName),
		BorrowJsonBytes(info.lastName),
		BorrowJsonBytes(phone),
		BorrowJsonBytes(username),
		BorrowJsonBytes(data.bio),
	}, _context.nesting.size(), _currentNestingHadItem, WriteExportJson, &block);
	_currentNestingHadItem = true;
	return _output->writeBlock(block);
}

Result JsonWriter::writeUserpicsStart(const Data::UserpicsInfo &data) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart("profile_pictures");
	return _output->writeBlock(block + pushNesting(Context::kArray));
}

Result JsonWriter::writeUserpicsSlice(const Data::UserpicsSlice &data) {
	Expects(_output != nullptr);
	Expects(!data.list.empty());

	auto storage = std::vector<std::array<QByteArray, 3>>();
	auto items = std::vector<details::JsonUserpicSliceItem>();
	storage.reserve(data.list.size());
	items.reserve(data.list.size());
	for (const auto &userpic : data.list) {
		using SkipReason = Data::File::SkipReason;
		const auto &file = userpic.image.file;
		Assert(!file.relativePath.isEmpty()
			|| file.skipReason != SkipReason::None);
		const auto skipReason = PhotoSkipReason(file.skipReason);
		storage.push_back({
			userpic.date ? LocalIsoDate(userpic.date) : QByteArray(),
			userpic.date
				? QString::number(userpic.date).toUtf8()
				: QByteArray(),
			skipReason ? QByteArray() : FormatFilePath(file),
		});
		const auto &bytes = storage.back();
		items.push_back({
			BorrowJsonBytes(bytes[0]),
			BorrowJsonBytes(bytes[1]),
			BorrowJsonBytes(bytes[2]),
			skipReason,
		});
	}
	auto block = QByteArray();
	details::desktop_export_json_userpics_slice(
		items.data(),
		items.size(),
		_context.nesting.size(),
		_currentNestingHadItem,
		WriteExportJson,
		&block);
	_currentNestingHadItem = true;
	return _output->writeBlock(block);
}

Result JsonWriter::writeUserpicsEnd() {
	Expects(_output != nullptr);

	return _output->writeBlock(popNesting());
}

Result JsonWriter::writeStoriesStart(const Data::StoriesInfo &data) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart("stories");
	return _output->writeBlock(block + pushNesting(Context::kArray));
}

Result JsonWriter::writeStoriesSlice(const Data::StoriesSlice &data) {
	Expects(_output != nullptr);

	if (data.list.empty()) {
		return Result::Success();
	}

	auto storage = std::vector<std::array<QByteArray, 5>>();
	auto items = std::vector<details::JsonStorySliceItem>();
	storage.reserve(data.list.size());
	items.reserve(data.list.size());
	for (const auto &story : data.list) {
		using SkipReason = Data::File::SkipReason;
		const auto &file = story.file();
		Assert(!file.relativePath.isEmpty()
			|| file.skipReason != SkipReason::None);
		const auto skipReason = PhotoSkipReason(file.skipReason);
		storage.push_back({
			story.date ? LocalIsoDate(story.date) : QByteArray(),
			story.date
				? QString::number(story.date).toUtf8()
				: QByteArray(),
			story.expires ? LocalIsoDate(story.expires) : QByteArray(),
			story.expires
				? QString::number(story.expires).toUtf8()
				: QByteArray(),
			skipReason ? QByteArray() : FormatFilePath(file),
		});
		const auto &bytes = storage.back();
		items.push_back({
			BorrowJsonBytes(bytes[0]),
			BorrowJsonBytes(bytes[1]),
			BorrowJsonBytes(bytes[2]),
			BorrowJsonBytes(bytes[3]),
			BorrowJsonBytes(bytes[4]),
			skipReason,
			std::uint8_t(story.pinned),
		});
	}
	auto block = QByteArray();
	details::desktop_export_json_stories_slice(
		items.data(),
		items.size(),
		_context.nesting.size(),
		_currentNestingHadItem,
		WriteExportJson,
		&block);
	_currentNestingHadItem = true;
	return _output->writeBlock(block);
}

Result JsonWriter::writeStoriesEnd() {
	Expects(_output != nullptr);

	return _output->writeBlock(popNesting());
}

Result JsonWriter::writeProfileMusicStart(const Data::ProfileMusicInfo &data) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart("profile_music");
	return _output->writeBlock(block + pushNesting(Context::kArray));
}

Result JsonWriter::writeProfileMusicSlice(const Data::ProfileMusicSlice &data) {
	Expects(_output != nullptr);

	if (data.list.empty()) {
		return Result::Success();
	}

	auto block = QByteArray();
	for (const auto &message : data.list) {
		block.append(prepareArrayItemStart());
		block.append(SerializeMessage(_context, message, {}, QString()));
	}
	return _output->writeBlock(block);
}

Result JsonWriter::writeProfileMusicEnd() {
	Expects(_output != nullptr);

	return _output->writeBlock(popNesting());
}

Result JsonWriter::writeContactsList(const Data::ContactsList &data) {
	Expects(_output != nullptr);

	if (const auto result = writeSavedContacts(data); !result) {
		return result;
	} else if (const auto result = writeFrequentContacts(data); !result) {
		return result;
	}
	return Result::Success();
}

Result JsonWriter::writeSavedContacts(const Data::ContactsList &data) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart("contacts");
	block.append(pushNesting(Context::kObject));
	block.append(prepareObjectItemStart("about"));
	block.append(SerializeString(_environment.aboutContacts));
	block.append(prepareObjectItemStart("list"));
	const auto indices = Data::SortedContactsIndices(data);
	auto values = std::vector<std::array<QByteArray, 4>>();
	auto contacts = std::vector<details::JsonSavedContact>();
	values.reserve(indices.size());
	contacts.reserve(indices.size());
	for (const auto index : indices) {
		const auto &contact = data.list[index];
		const auto hasDetails = !contact.firstName.isEmpty()
			|| !contact.lastName.isEmpty()
			|| !contact.phoneNumber.isEmpty();
		values.push_back({
			(hasDetails && contact.userId
				? Data::NumberToString(contact.userId.bare)
				: QByteArray()),
			(hasDetails
				? Data::FormatPhoneNumber(contact.phoneNumber)
				: QByteArray()),
			LocalIsoDate(contact.date),
			QString::number(contact.date).toUtf8(),
		});
		const auto &bytes = values.back();
		contacts.push_back({
			BorrowJsonBytes(bytes[0]),
			BorrowJsonBytes(contact.firstName),
			BorrowJsonBytes(contact.lastName),
			BorrowJsonBytes(bytes[1]),
			BorrowJsonBytes(bytes[2]),
			BorrowJsonBytes(bytes[3]),
			std::uint8_t(hasDetails),
		});
	}
	details::desktop_export_json_saved_contacts(
		contacts.data(),
		contacts.size(),
		_context.nesting.size(),
		AppendExportJson,
		&block);
	return _output->writeBlock(block + popNesting());
}

Result JsonWriter::writeFrequentContacts(const Data::ContactsList &data) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart("frequent_contacts");
	block.append(pushNesting(Context::kObject));
	block.append(prepareObjectItemStart("about"));
	block.append(SerializeString(_environment.aboutFrequent));
	block.append(prepareObjectItemStart("list"));
	const auto count = data.correspondents.size()
		+ data.inlineBots.size()
		+ data.phoneCalls.size();
	auto values = std::vector<std::array<QByteArray, 3>>();
	auto contacts = std::vector<details::JsonFrequentContact>();
	values.reserve(count);
	contacts.reserve(count);
	const auto writeList = [&](
			const std::vector<Data::TopPeer> &peers,
			details::JsonBytes category) {
		for (const auto &top : peers) {
			const auto type = [&] {
				if (const auto chat = top.peer.chat()) {
					return chat->username.isEmpty()
						? (chat->isBroadcast
							? "private_channel"
							: (chat->isSupergroup
								? "private_supergroup"
								: "private_group"))
						: (chat->isBroadcast
							? "public_channel"
							: "public_supergroup");
				}
				return "user";
			}();
			values.push_back({
				Data::NumberToString(Data::PeerToBareId(top.peer.id())),
				top.peer.name(),
				FloatAllowNull(top.rating),
			});
			const auto &bytes = values.back();
			contacts.push_back({
				BorrowJsonBytes(bytes[0]),
				category,
				{ type, std::char_traits<char>::length(type) },
				BorrowJsonBytes(bytes[1]),
				BorrowJsonBytes(bytes[2]),
			});
		}
	};
	writeList(data.correspondents, { "people", sizeof("people") - 1 });
	writeList(data.inlineBots, { "inline_bots", sizeof("inline_bots") - 1 });
	writeList(data.phoneCalls, { "calls", sizeof("calls") - 1 });
	details::desktop_export_json_frequent_contacts(
		contacts.data(),
		contacts.size(),
		_context.nesting.size(),
		AppendExportJson,
		&block);
	return _output->writeBlock(block + popNesting());
}

Result JsonWriter::writeSessionsList(const Data::SessionsList &data) {
	Expects(_output != nullptr);

	if (const auto result = writeSessions(data); !result) {
		return result;
	} else if (const auto result = writeWebSessions(data); !result) {
		return result;
	}
	return Result::Success();
}

Result JsonWriter::writeOtherData(const Data::File &data) {
	Expects(_output != nullptr);
	Expects(data.skipReason == Data::File::SkipReason::None);
	Expects(!data.relativePath.isEmpty());

	QFile f(pathWithRelativePath(data.relativePath));
	if (!f.open(QIODevice::ReadOnly)) {
		return Result(Result::Type::FatalError, f.fileName());
	}
	const auto content = f.readAll();
	if (content.isEmpty()) {
		return Result::Success();
	}
	auto error = QJsonParseError{ 0, QJsonParseError::NoError };
	const auto document = QJsonDocument::fromJson(content, &error);
	if (error.error != QJsonParseError::NoError) {
		return Result(Result::Type::FatalError, f.fileName());
	}
	auto block = prepareObjectItemStart("other_data");
	constexpr auto kBatchCount = 128;
	constexpr auto kBatchBytes = 64 * 1024;
	auto tokens = std::array<details::JsonOtherDataToken, kBatchCount>();
	auto storage = std::array<std::array<QByteArray, 2>, kBatchCount>();
	auto state = details::JsonOtherDataState{ _context.nesting.size(), 0, 0 };
	auto count = std::size_t(0);
	auto bytes = std::size_t(0);
	const auto flush = [&] {
		details::desktop_export_json_other_data_batch(
			tokens.data(),
			count,
			&state,
			AppendExportJson,
			&block);
		for (auto i = std::size_t(0); i != count; ++i) {
			storage[i] = {};
		}
		count = bytes = 0;
	};
	const auto emitToken = [&](
			std::uint8_t kind,
			QByteArray *key = nullptr,
			QByteArray value = {}) {
		const auto size = std::size_t(value.size())
			+ (key ? std::size_t(key->size()) : 0);
		if (count && (count == kBatchCount
				|| size > kBatchBytes
				|| bytes > kBatchBytes - size)) {
			flush();
		}
		auto &[keyBytes, valueBytes] = storage[count];
		keyBytes = key ? std::move(*key) : QByteArray();
		valueBytes = std::move(value);
		tokens[count++] = {
			.key = !key
				? details::JsonBytes{}
				: keyBytes.isEmpty()
				? details::JsonBytes{ "", 0 }
				: BorrowJsonBytes(keyBytes),
			.value = BorrowJsonBytes(valueBytes),
			.kind = kind,
		};
		bytes += size;
	};
	const auto visit = [&](
			const auto &self,
			const QJsonValue &value,
			QByteArray *key) -> void {
		switch (value.type()) {
		case QJsonValue::Undefined:
			return;
		case QJsonValue::Null:
			return emitToken('r', key, "null");
		case QJsonValue::Bool:
			return emitToken('r', key, value.toBool() ? "true" : "false");
		case QJsonValue::Double:
			return emitToken('r', key, Data::NumberToString(value.toDouble()));
		case QJsonValue::String:
			return emitToken('"', key, value.toString().toUtf8());
		case QJsonValue::Array: {
			emitToken('[', key);
			const auto array = value.toArray();
			for (const auto item : array) {
				self(self, item, nullptr);
			}
			return emitToken(']');
		}
		case QJsonValue::Object: {
			emitToken('{', key);
			const auto object = value.toObject();
			for (auto i = object.begin(); i != object.end(); ++i) {
				auto itemKey = i.key().toUtf8();
				self(self, *i, &itemKey);
			}
			return emitToken('}');
		}
		}
		Unexpected("Type of JSON value in JsonWriter::writeOtherData.");
	};
	visit(visit, document.isObject()
		? QJsonValue(document.object())
		: QJsonValue(document.array()), nullptr);
	flush();
	return _output->writeBlock(block);
}

Result JsonWriter::writeSessions(const Data::SessionsList &data) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart("sessions");
	block.append(pushNesting(Context::kObject));
	block.append(prepareObjectItemStart("about"));
	block.append(SerializeString(_environment.aboutSessions));
	block.append(prepareObjectItemStart("list"));
	auto dates = std::vector<std::array<QByteArray, 2>>();
	auto items = std::vector<details::JsonSession>();
	dates.reserve(data.list.size());
	items.reserve(data.list.size());
	for (const auto &session : data.list) {
		const auto &values = dates.emplace_back(std::array{
			LocalIsoDate(session.lastActive),
			LocalIsoDate(session.created),
		});
		items.push_back({
			.lastActiveDate = BorrowJsonBytes(values[0]),
			.ip = BorrowJsonBytes(session.ip),
			.country = BorrowJsonBytes(session.country),
			.region = BorrowJsonBytes(session.region),
			.applicationName = BorrowJsonBytes(session.applicationName),
			.applicationVersion = BorrowJsonBytes(session.applicationVersion),
			.deviceModel = BorrowJsonBytes(session.deviceModel),
			.platform = BorrowJsonBytes(session.platform),
			.systemVersion = BorrowJsonBytes(session.systemVersion),
			.createdDate = BorrowJsonBytes(values[1]),
			.lastActive = session.lastActive,
			.created = session.created,
		});
	}
	details::desktop_export_json_sessions(
		items.data(),
		items.size(),
		_context.nesting.size(),
		AppendExportJson,
		&block);
	return _output->writeBlock(block + popNesting());
}

Result JsonWriter::writeWebSessions(const Data::SessionsList &data) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart("web_sessions");
	block.append(pushNesting(Context::kObject));
	block.append(prepareObjectItemStart("about"));
	block.append(SerializeString(_environment.aboutWebSessions));
	block.append(prepareObjectItemStart("list"));
	auto dates = std::vector<std::array<QByteArray, 2>>();
	auto items = std::vector<details::JsonWebSession>();
	dates.reserve(data.webList.size());
	items.reserve(data.webList.size());
	for (const auto &session : data.webList) {
		const auto &values = dates.emplace_back(std::array{
			LocalIsoDate(session.lastActive),
			LocalIsoDate(session.created),
		});
		items.push_back({
			.lastActiveDate = BorrowJsonBytes(values[0]),
			.ip = BorrowJsonBytes(session.ip),
			.region = BorrowJsonBytes(session.region),
			.botUsername = BorrowJsonBytes(session.botUsername),
			.domain = BorrowJsonBytes(session.domain),
			.browser = BorrowJsonBytes(session.browser),
			.platform = BorrowJsonBytes(session.platform),
			.createdDate = BorrowJsonBytes(values[1]),
			.lastActive = session.lastActive,
			.created = session.created,
		});
	}
	details::desktop_export_json_web_sessions(
		items.data(),
		items.size(),
		_context.nesting.size(),
		AppendExportJson,
		&block);
	return _output->writeBlock(block + popNesting());
}

Result JsonWriter::writeDialogsStart(const Data::DialogsInfo &data) {
	return Result::Success();
}

Result JsonWriter::writeDialogStart(const Data::DialogInfo &data) {
	Expects(_output != nullptr);

	if (!_settings.onlySinglePeer()) {
		const auto result = validateDialogsMode(data.isLeftChannel);
		if (!result) {
			return result;
		}
	}

	const auto header = details::JsonDialogHeader{
		.name = BorrowJsonBytes(data.name),
		.id = Data::PeerToBareId(data.peerId),
		.type = static_cast<std::int32_t>(data.type),
	};
	auto block = QByteArray();
	details::desktop_export_json_dialog_header(
		&header,
		_context.nesting.size(),
		_settings.onlySinglePeer(),
		_currentNestingHadItem,
		WriteExportJson,
		&block);
	_context.nesting.push_back(Context::kObject);
	_context.nesting.push_back(Context::kArray);
	_currentNestingHadItem = false;
	return _output->writeBlock(block);
}

Result JsonWriter::validateDialogsMode(bool isLeftChannel) {
	const auto mode = isLeftChannel
		? DialogsMode::Left
		: DialogsMode::Chats;
	if (_dialogsMode == mode) {
		return Result::Success();
	} else if (_dialogsMode != DialogsMode::None) {
		if (const auto result = writeChatsEnd(); !result) {
			return result;
		}
	}
	_dialogsMode = mode;
	return writeChatsStart(
		isLeftChannel ? "left_chats" : "chats",
		(isLeftChannel
			? _environment.aboutLeftChats
			: _environment.aboutChats));
}

Result JsonWriter::writeDialogSlice(const Data::MessagesSlice &data) {
	Expects(_output != nullptr);

	auto block = QByteArray();
	for (const auto &message : data.list) {
		if (Data::SkipMessageByDate(message, _settings)) {
			continue;
		}
		block.append(prepareArrayItemStart() + SerializeMessage(
			_context,
			message,
			data.peers,
			_environment.internalLinksDomain));
	}
	return block.isEmpty() ? Result::Success() : _output->writeBlock(block);
}

Result JsonWriter::writeDialogEnd() {
	Expects(_output != nullptr);

	auto block = popNesting();
	return _output->writeBlock(block + popNesting());
}

Result JsonWriter::writeDialogsEnd() {
	if (_settings.onlySinglePeer()) {
		return Result::Success();
	}
	return writeChatsEnd();
}

Result JsonWriter::writeChatsStart(
		const QByteArray &listName,
		const QByteArray &about) {
	Expects(_output != nullptr);

	auto block = prepareObjectItemStart(listName);
	block.append(pushNesting(Context::kObject));
	block.append(prepareObjectItemStart("about"));
	block.append(SerializeString(about));
	block.append(prepareObjectItemStart("list"));
	return _output->writeBlock(block + pushNesting(Context::kArray));
}

Result JsonWriter::writeChatsEnd() {
	Expects(_output != nullptr);

	auto block = popNesting();
	return _output->writeBlock(block + popNesting());
}

Result JsonWriter::finish() {
	Expects(_output != nullptr);

	if (_settings.onlySinglePeer()) {
		Assert(_context.nesting.empty());
		return Result::Success();
	}
	auto block = popNesting();
	Assert(_context.nesting.empty());
	return _output->writeBlock(block);
}

QString JsonWriter::mainFilePath() {
	return pathWithRelativePath(mainFileRelativePath());
}

QString JsonWriter::mainFileRelativePath() const {
	return "result.json";
}

QString JsonWriter::pathWithRelativePath(const QString &path) const {
	return _settings.path + path;
}

std::unique_ptr<File> JsonWriter::fileWithRelativePath(
		const QString &path) const {
	return std::make_unique<File>(pathWithRelativePath(path), _stats);
}

} // namespace Output
} // namespace Export
