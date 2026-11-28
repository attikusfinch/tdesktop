/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/editor/iv_editor_clipboard_import.h"

#include "iv/editor/iv_editor_clipboard_rust.h"

#include "core/mime_type.h"
#include "iv/editor/iv_editor_page_blocks.h"
#include "iv/editor/iv_editor_session.h"
#include "iv/editor/iv_editor_text_entities.h"
#include "platform/platform_file_utilities.h"
#include "storage/storage_media_prepare.h"
#include "ui/text/text_entity.h"
#include "ui/text/text_html_tags.h"
#include "ui/text/text_utilities.h"

#include "styles/style_boxes.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QMimeData>
#include <QtCore/QUrlQuery>
#include <QtGui/QImage>

#include <array>

namespace Iv::Editor {
namespace {

constexpr auto kMaxCellLength = 4096;
constexpr auto kMaxDataUriLength = 24 * 1024 * 1024;
constexpr auto kMaxDataUriHeaderLength = 256;

[[nodiscard]] QString QtWindowsMimeName(const QString &name) {
	return u"application/x-qt-windows-mime;value=\"%1\""_q.arg(name);
}

[[nodiscard]] bool HasNativeFormat(
		not_null<const QMimeData*> data,
		const QString &name) {
	return data->hasFormat(name)
		|| data->hasFormat(QtWindowsMimeName(name));
}

[[nodiscard]] bool HasSpreadsheetHint(not_null<const QMimeData*> data) {
	static const auto kNames = std::array{
		u"Biff12"_q,
		u"Biff8"_q,
		u"Biff5"_q,
		u"XML Spreadsheet"_q,
	};
	for (const auto &name : kNames) {
		if (HasNativeFormat(data, name)) {
			return true;
		}
	}
	static const auto kPrefixes = std::array{
		u"application/x-libreoffice-internal-id-"_q,
		u"application/x-openoffice-embed-source-xml"_q,
	};
	for (const auto &format : data->formats()) {
		for (const auto &prefix : kPrefixes) {
			if (format.startsWith(prefix)) {
				return true;
			}
		}
	}
	return false;
}

[[nodiscard]] bool RangeTextIsEmpty(QStringView html, int from, int till) {
	if (from >= till) {
		return true;
	}
	const auto parsed = TextUtilities::TextWithTagsFromHtmlFragment(
		html.mid(from, till - from));
	return parsed.text.trimmed().isEmpty();
}

[[nodiscard]] bool TableCoversWholeHtml(
		QStringView html,
		const TextUtilities::HtmlTable &table) {
	return RangeTextIsEmpty(html, 0, table.sourceFrom)
		&& RangeTextIsEmpty(html, table.sourceTill, int(html.size()));
}

[[nodiscard]] RichPage::TableAlignment ConvertAlignment(
		TextUtilities::HtmlTableAlignment alignment) {
	using Source = TextUtilities::HtmlTableAlignment;
	switch (alignment) {
	case Source::Center: return RichPage::TableAlignment::Center;
	case Source::Right: return RichPage::TableAlignment::Right;
	case Source::Left:
	case Source::Default: break;
	}
	return RichPage::TableAlignment::Left;
}

[[nodiscard]] TextWithEntities ConvertImportedText(TextWithTags text) {
	return ConvertEditorTagsToRichText(std::move(text));
}

[[nodiscard]] TextWithEntities WithoutBlockOnlyEntities(
		TextWithEntities text) {
	DegradeBlockOnlyEntities(text);
	return text;
}

[[nodiscard]] TextWithEntities ConvertImportedCellText(
		const TextWithTags &text) {
	return WithoutBlockOnlyEntities({
		text.text,
		TextUtilities::ConvertTextTagsToEntities(text.tags),
	});
}

[[nodiscard]] RichPage::Block ConvertTable(
		const TextUtilities::HtmlTable &table) {
	auto result = RichPage::Block();
	result.kind = RichPage::BlockKind::Table;
	result.bordered = true;
	result.text.text = WithoutBlockOnlyEntities(
		ConvertImportedText(table.caption));
	result.tableRows.reserve(table.rows.size());
	for (const auto &row : table.rows) {
		auto converted = RichPage::TableRow();
		converted.cells.reserve(row.cells.size());
		for (const auto &cell : row.cells) {
			converted.cells.push_back({
				.text = {
					.text = ConvertImportedCellText(cell.text),
				},
				.colspan = cell.colspan,
				.rowspan = cell.rowspan,
				.header = cell.header,
				.alignment = ConvertAlignment(cell.alignment),
			});
		}
		result.tableRows.push_back(std::move(converted));
	}
	return result;
}

[[nodiscard]] RichPage::TaskState ConvertTaskState(
		TextUtilities::HtmlTaskState state) {
	using Source = TextUtilities::HtmlTaskState;
	switch (state) {
	case Source::Unchecked: return RichPage::TaskState::Unchecked;
	case Source::Checked: return RichPage::TaskState::Checked;
	case Source::None: break;
	}
	return RichPage::TaskState::None;
}

[[nodiscard]] uint64 MediaIdFromIdentity(
		const QString &identity,
		const QString &kind) {
	const auto prefix = u"tg://"_q + kind + u"?"_q;
	if (!identity.startsWith(prefix, Qt::CaseInsensitive)) {
		return 0;
	}
	const auto query = QUrlQuery(identity.mid(prefix.size()));
	const auto value = query.queryItemValue(u"id"_q);
	auto ok = false;
	const auto result = value.toULongLong(&ok);
	return ok ? result : 0;
}

[[nodiscard]] bool LooksLikeMediaExtension(const QString &suffix) {
	static const auto known = std::array{
		u"jpg"_q, u"jpeg"_q, u"png"_q, u"gif"_q, u"webp"_q, u"bmp"_q,
		u"heic"_q, u"heif"_q, u"tiff"_q, u"avif"_q,
		u"mp4"_q, u"mov"_q, u"m4v"_q, u"webm"_q, u"mkv"_q, u"avi"_q,
		u"mp3"_q, u"m4a"_q, u"ogg"_q, u"oga"_q, u"opus"_q, u"flac"_q,
		u"wav"_q, u"aac"_q,
	};
	const auto lower = suffix.toLower();
	for (const auto &entry : known) {
		if (lower == entry) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] QByteArray DataUriImageContent(const QString &source) {
	const auto comma = source.indexOf(QChar(','));
	if (comma < 0
		|| comma > kMaxDataUriHeaderLength
		|| source.size() > kMaxDataUriLength
		|| !source.startsWith(u"data:image/"_q, Qt::CaseInsensitive)) {
		return QByteArray();
	}
	auto header = source.mid(5, comma - 5);
	header.remove(QChar(' '));
	if (!header.endsWith(u";base64"_q, Qt::CaseInsensitive)) {
		return QByteArray();
	}
	const auto decoded = QByteArray::fromBase64(
		QStringView(source).mid(comma + 1).toLatin1());
	return (decoded.isEmpty() || QImage::fromData(decoded).isNull())
		? QByteArray()
		: decoded;
}

// WHY: a UNC or device path makes the exists() check below open an SMB
// session to the named host on Windows, leaking credentials on paste.
[[nodiscard]] bool IsNetworkPath(const QString &path) {
	const auto separator = [](QChar ch) {
		return (ch == u'/') || (ch == u'\\');
	};
	return (path.size() > 1) && separator(path[0]) && separator(path[1]);
}

[[nodiscard]] std::optional<ImportedLocalMedia> ResolveLocalMedia(
		const QString &source,
		const QString &basePath) {
	if (source.isEmpty()) {
		return std::nullopt;
	} else if (source.startsWith(u"file:"_q, Qt::CaseInsensitive)) {
		const auto url = QUrl(source);
		if (!url.isLocalFile() || !url.host().isEmpty()) {
			return std::nullopt;
		}
		const auto local = url.toLocalFile();
		if (IsNetworkPath(local)) {
			return std::nullopt;
		}
		const auto info = QFileInfo(local);
		const auto canonical = (info.exists()
			&& info.isFile()
			&& LooksLikeMediaExtension(info.suffix()))
			? info.canonicalFilePath()
			: QString();
		if (canonical.isEmpty()) {
			return std::nullopt;
		}
		return ImportedLocalMedia{ .path = canonical, .external = true };
	} else if (basePath.isEmpty() || source.contains(u"://"_q)) {
		return std::nullopt;
	}
	const auto decoded = QUrl::fromPercentEncoding(source.toUtf8());
	const auto absolute = QDir(basePath).absoluteFilePath(decoded);
	if (IsNetworkPath(absolute)) {
		return std::nullopt;
	}
	const auto info = QFileInfo(absolute);
	if (!info.exists() || !info.isFile()) {
		return std::nullopt;
	}
	const auto canonical = info.canonicalFilePath();
	const auto root = QDir(basePath).canonicalPath();
	if (root.isEmpty() || canonical.isEmpty()) {
		return std::nullopt;
	}
	const auto folder = root.endsWith(u'/') ? root : (root + u'/');
	const auto external = !canonical.startsWith(folder);
	if (external && !LooksLikeMediaExtension(info.suffix())) {
		return std::nullopt;
	}
	return ImportedLocalMedia{ .path = canonical, .external = external };
}

[[nodiscard]] bool FillImportedMedia(
		not_null<Main::Session*> session,
		RichPage::Block &result,
		const TextUtilities::HtmlMedia &media,
		TextUtilities::HtmlBlockKind kind) {
	using Source = TextUtilities::HtmlBlockKind;
	result.spoiler = media.spoiler;
	result.width = media.width;
	result.height = media.height;
	result.autoplay = media.autoplay;
	result.loop = media.loop;
	if (kind == Source::Photo) {
		result.kind = RichPage::BlockKind::Photo;
		const auto id = MediaIdFromIdentity(media.identity, u"photo"_q);
		if (const auto photo = UsablePhoto(session, id)) {
			result.photoId = id;
			result.photo = photo;
			return true;
		}
		return false;
	}
	result.kind = (kind == Source::Audio)
		? RichPage::BlockKind::Audio
		: RichPage::BlockKind::Video;
	const auto id = MediaIdFromIdentity(
		media.identity,
		((kind == Source::Audio) ? u"audio"_q : u"video"_q));
	if (const auto document = UsableDocument(session, id)) {
		result.documentId = id;
		result.document = document;
		return true;
	}
	return false;
}

struct ImportContext {
	Main::Session *session = nullptr;
	QString basePath;
	std::vector<ImportedLocalMedia> localMedia;
};

[[nodiscard]] std::optional<uint64> AddImportedLocalMedia(
		ImportContext &context,
		const QString &source) {
	if (int(context.localMedia.size()) >= kImportedMediaPlaceholderLimit) {
		return std::nullopt;
	}
	auto media = ImportedLocalMedia();
	if (source.startsWith(u"data:"_q, Qt::CaseInsensitive)) {
		media.content = DataUriImageContent(source);
		if (media.content.isEmpty()) {
			return std::nullopt;
		}
	} else if (auto local = ResolveLocalMedia(source, context.basePath)) {
		media = std::move(*local);
	} else {
		return std::nullopt;
	}
	const auto placeholder = ImportedMediaPlaceholderId(
		int(context.localMedia.size()));
	context.localMedia.push_back(std::move(media));
	return placeholder;
}

[[nodiscard]] std::vector<RichPage::Block> ConvertImportedBlocks(
	std::vector<TextUtilities::HtmlBlock> blocks,
	ImportContext &context);

[[nodiscard]] RichPage::Block ConvertImportedBlock(
		TextUtilities::HtmlBlock block,
		ImportContext &context) {
	using Kind = TextUtilities::HtmlBlockKind;
	auto result = RichPage::Block();
	result.anchorId = std::move(block.anchorId);
	switch (block.kind) {
	case Kind::Paragraph:
		result.kind = RichPage::BlockKind::Paragraph;
		result.text.text = ConvertImportedText(std::move(block.text));
		break;
	case Kind::Heading:
		result.kind = RichPage::BlockKind::Heading;
		result.headingLevel = std::clamp(block.headingLevel, 1, 6);
		result.text.text = ConvertImportedText(std::move(block.text));
		break;
	case Kind::Divider:
		result.kind = RichPage::BlockKind::Divider;
		break;
	case Kind::Quote:
	case Kind::Pullquote:
		result.kind = RichPage::BlockKind::Quote;
		result.pullquote = (block.kind == Kind::Pullquote);
		result.text.text = ConvertImportedText(std::move(block.text));
		result.caption.text = ConvertImportedText(std::move(block.caption));
		result.blocks = ConvertImportedBlocks(
			std::move(block.children),
			context);
		break;
	case Kind::Code:
		result.kind = RichPage::BlockKind::Code;
		result.language = std::move(block.language);
		result.text.text = ConvertImportedText(std::move(block.text));
		break;
	case Kind::Footer:
		result.kind = RichPage::BlockKind::Footer;
		result.text.text = ConvertImportedText(std::move(block.text));
		break;
	case Kind::List: {
		result.kind = RichPage::BlockKind::List;
		result.listKind = (block.listKind
			== TextUtilities::HtmlListKind::Ordered)
			? RichPage::ListKind::Ordered
			: RichPage::ListKind::Bullet;
		if (result.listKind == RichPage::ListKind::Ordered) {
			result.orderedList = RichPage::OrderedListData{
				.reversed = block.listReversed,
				.start = block.listStart,
				.type = (block.listType.isEmpty()
					? std::optional<QString>()
					: std::make_optional(block.listType)),
			};
		}
		result.listItems.reserve(block.items.size());
		for (auto &item : block.items) {
			auto converted = RichPage::ListItem();
			converted.taskState = ConvertTaskState(item.taskState);
			converted.number = RichPage::OrderedListItemData{
				.value = item.value,
			};
			converted.anchorId = std::move(item.anchorId);
			converted.text.text = ConvertImportedText(std::move(item.text));
			converted.blocks = ConvertImportedBlocks(
				std::move(item.blocks),
				context);
			result.listItems.push_back(std::move(converted));
		}
	} break;
	case Kind::Details:
		result.kind = RichPage::BlockKind::Details;
		result.open = block.detailsOpen;
		result.text.text = ConvertImportedText(std::move(block.text));
		result.blocks = ConvertImportedBlocks(
			std::move(block.children),
			context);
		if (result.blocks.empty()) {
			auto paragraph = RichPage::Block();
			paragraph.kind = RichPage::BlockKind::Paragraph;
			result.blocks.push_back(std::move(paragraph));
		}
		break;
	case Kind::Table:
		if (block.table) {
			result = ConvertTable(*block.table);
		}
		break;
	case Kind::Photo:
	case Kind::Video:
	case Kind::Audio:
		if (!FillImportedMedia(
				context.session,
				result,
				block.media,
				block.kind)) {
			const auto placeholder = AddImportedLocalMedia(
				context,
				block.media.source);
			if (!placeholder) {
				return RichPage::Block();
			} else if (result.kind == RichPage::BlockKind::Photo) {
				result.photoId = *placeholder;
			} else {
				result.documentId = *placeholder;
			}
		}
		result.caption.text = ConvertImportedText(std::move(block.caption));
		break;
	case Kind::Collage:
	case Kind::Slideshow: {
		result.kind = RichPage::BlockKind::GroupedMedia;
		result.mediaIntent = (block.kind == Kind::Slideshow)
			? RichPage::GroupedMediaIntent::Slideshow
			: RichPage::GroupedMediaIntent::Collage;
		for (auto &child : block.children) {
			auto media = RichPage::Block();
			if (!FillImportedMedia(
					context.session,
					media,
					child.media,
					child.kind)) {
				const auto placeholder = AddImportedLocalMedia(
					context,
					child.media.source);
				if (!placeholder) {
					continue;
				} else if (media.kind == RichPage::BlockKind::Photo) {
					media.photoId = *placeholder;
				} else {
					media.documentId = *placeholder;
				}
			}
			result.mediaItems.push_back({
				.kind = media.kind,
				.photo = media.photo,
				.document = media.document,
				.photoId = media.photoId,
				.documentId = media.documentId,
				.width = media.width,
				.height = media.height,
				.autoplay = media.autoplay,
				.loop = media.loop,
				.spoiler = media.spoiler,
			});
		}
		if (result.mediaItems.empty()) {
			return RichPage::Block();
		}
		result.caption.text = ConvertImportedText(std::move(block.caption));
	} break;
	case Kind::Map: {
		auto latitudeOk = false;
		auto longitudeOk = false;
		const auto latitude = block.mapPoint.latitude.toDouble(
			&latitudeOk);
		const auto longitude = block.mapPoint.longitude.toDouble(
			&longitudeOk);
		if (!latitudeOk || !longitudeOk) {
			return RichPage::Block();
		}
		result.kind = RichPage::BlockKind::Map;
		result.latitude = latitude;
		result.longitude = longitude;
		result.zoom = block.mapPoint.zoom;
		result.caption.text = ConvertImportedText(std::move(block.caption));
	} break;
	case Kind::Math:
		result.kind = RichPage::BlockKind::Math;
		result.formula = block.formula.isEmpty()
			? block.text.text
			: block.formula;
		if (result.formula.isEmpty()) {
			return RichPage::Block();
		}
		break;
	}
	return result;
}

std::vector<RichPage::Block> ConvertImportedBlocks(
		std::vector<TextUtilities::HtmlBlock> blocks,
		ImportContext &context) {
	auto result = std::vector<RichPage::Block>();
	result.reserve(blocks.size());
	for (auto &block : blocks) {
		auto converted = ConvertImportedBlock(std::move(block), context);
		if (converted.kind != RichPage::BlockKind::Unsupported) {
			result.push_back(std::move(converted));
		}
	}
	return result;
}

[[nodiscard]] TextUtilities::HtmlBlocksLimits BlocksImportLimitsFor(
		const RichMessageLimits &limits,
		int usedBlocks) {
	const auto blocks = limits.maxBlocks - usedBlocks - 1;
	const auto columns = limits.maxTableCols;
	if (blocks <= 0 || columns <= 0) {
		return { .maxBlocks = 0 };
	}
	const auto cells = std::min(
		int64(blocks) * columns,
		int64(std::numeric_limits<int>::max()));
	return {
		.maxBlocks = blocks,
		.maxDepth = limits.maxDepth,
		.maxBlockLength = limits.lengthLimit,
		.maxTotalLength = limits.lengthLimit,
		.table = {
			.maxRows = blocks,
			.maxColumns = columns,
			.maxCells = int(cells),
			.maxCellLength = kMaxCellLength,
		},
	};
}

class ClipboardRecords {
public:
	ClipboardRecords(const uint32_t *data, size_t size)
	: _next(data)
	, _end(data + size) {
	}

	[[nodiscard]] uint32_t number() {
		Expects(_next != _end);
		return *_next++;
	}

	[[nodiscard]] QString string() {
		const auto length = number();
		Expects(length <= size_t(_end - _next));
		auto result = QString();
		if (length) {
			result.resize(length);
			for (auto i = uint32_t(0); i != length; ++i) {
				result[qsizetype(i)] = QChar(ushort(number()));
			}
		}
		return result;
	}

	[[nodiscard]] std::vector<uint32_t> ids() {
		const auto count = number();
		Expects(count <= size_t(_end - _next));
		const auto end = _next + count;
		auto result = std::vector<uint32_t>(_next, end);
		_next = end;
		return result;
	}

private:
	const uint32_t *_next;
	const uint32_t *_end;
};

[[nodiscard]] std::optional<TableImportResult> TableFromDelimitedText(
		const QString &text,
		const TableImportLimits &limits) {
	auto result = std::optional<TableImportResult>();
	tdesktop_iv_clipboard_tsv(
		text.utf16(),
		text.size(),
		limits.maxRows,
		limits.maxColumns,
		limits.maxCells,
		limits.maxCellLength,
		&result,
		[](void *context, const uint32_t *data, size_t size) {
			auto records = ClipboardRecords(data, size);
			auto &result = static_cast<std::optional<TableImportResult>*>(
				context)->emplace();
			result.truncated = records.number() != 0;
			const auto rows = records.number();
			const auto columns = records.number();
			auto &block = result.block;
			block.kind = RichPage::BlockKind::Table;
			block.bordered = true;
			block.tableRows.resize(rows);
			for (auto &row : block.tableRows) {
				row.cells.resize(columns);
				for (auto &cell : row.cells) {
					cell.text.text.text = records.string();
				}
			}
		});
	return result;
}

[[nodiscard]] QString ExportedHtmlFilePath(not_null<const QMimeData*> data) {
	if (!data->hasUrls()) {
		return QString();
	}
	const auto urls = data->urls();
	if (urls.size() != 1 || !urls.front().isLocalFile()) {
		return QString();
	}
	const auto path = urls.front().toLocalFile();
	if (!path.endsWith(u".html"_q, Qt::CaseInsensitive)) {
		return QString();
	}
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly)) {
		return QString();
	}
	const auto head = QString::fromUtf8(file.read(2048));
	return head.contains(RichExportGeneratorMarker())
		? path
		: QString();
}

[[nodiscard]] std::optional<BlocksImportResult> BlocksFromHtmlSource(
		not_null<Main::Session*> session,
		const QString &html,
		const QString &basePath,
		const RichMessageLimits &limits,
		int usedBlocks) {
	auto parsed = TextUtilities::BlocksFromHtml(
		html,
		BlocksImportLimitsFor(limits, usedBlocks));
	if (!parsed) {
		return std::nullopt;
	}
	auto context = ImportContext{
		.session = session,
		.basePath = basePath,
	};
	auto blocks = ConvertImportedBlocks(std::move(parsed->blocks), context);
	if (blocks.empty() && context.localMedia.empty()) {
		return std::nullopt;
	}
	return BlocksImportResult{
		.blocks = std::move(blocks),
		.localMedia = std::move(context.localMedia),
		.truncated = parsed->truncated,
	};
}

// SplitTextIntoRichPage() spells field text with exactly these kinds.
[[nodiscard]] bool BlockKindFitsComposeField(RichPage::BlockKind kind) {
	using Kind = RichPage::BlockKind;
	return (kind == Kind::Paragraph)
		|| (kind == Kind::Code)
		|| (kind == Kind::Quote);
}

} // namespace

TableImportLimits TableImportLimitsFor(
		const RichMessageLimits &limits,
		int usedBlocks) {
	const auto rows = limits.maxBlocks - usedBlocks - 1;
	const auto columns = limits.maxTableCols;
	if (rows <= 0 || columns <= 0) {
		return TableImportLimits();
	}
	const auto cells = std::min(
		int64(rows) * columns,
		int64(std::numeric_limits<int>::max()));
	return {
		.maxRows = rows,
		.maxColumns = columns,
		.maxCells = int(cells),
		.maxCellLength = kMaxCellLength,
	};
}

bool MimeDataLooksLikeTable(not_null<const QMimeData*> data) {
	if (data->hasHtml()) {
		return TextUtilities::HtmlContainsTable(data->html());
	}
	return data->hasText()
		&& HasSpreadsheetHint(data)
		&& data->text().contains(u'\t');
}

std::optional<TableImportResult> TableFromMimeData(
		not_null<const QMimeData*> data,
		const TableImportLimits &limits) {
	if ((limits.maxRows <= 0)
		|| (limits.maxColumns <= 0)
		|| (limits.maxCells <= 0)) {
		return std::nullopt;
	}
	if (data->hasHtml()) {
		const auto html = data->html();
		auto parsed = TextUtilities::TableFromHtml(html, {
			.maxRows = limits.maxRows,
			.maxColumns = limits.maxColumns,
			.maxCells = limits.maxCells,
			.maxCellLength = limits.maxCellLength,
		});
		if (!parsed) {
			return std::nullopt;
		} else if (parsed->rows.size() < 2 && parsed->columns < 2) {
			return std::nullopt;
		} else if (!TableCoversWholeHtml(html, *parsed)) {
			return std::nullopt;
		}
		return TableImportResult{
			.block = ConvertTable(*parsed),
			.truncated = parsed->truncated,
		};
	} else if (!data->hasText() || !HasSpreadsheetHint(data)) {
		return std::nullopt;
	}
	return TableFromDelimitedText(data->text(), limits);
}

bool MimeDataLooksLikeExportedHtml(not_null<const QMimeData*> data) {
	return !ExportedHtmlFilePath(data).isEmpty();
}

bool RichBlocksCarryStructure(const std::vector<RichPage::Block> &blocks) {
	for (const auto &block : blocks) {
		if (!BlockKindFitsComposeField(block.kind)
			|| RichBlocksCarryStructure(block.blocks)) {
			return true;
		}
	}
	return false;
}

bool MimeDataHasRichStructure(
		not_null<Main::Session*> session,
		not_null<const QMimeData*> data,
		const RichMessageLimits &limits) {
	if (data->hasFormat(ClipboardMimeType())) {
		return true;
	}
	const auto imported = BlocksFromMimeData(session, data, limits, 0);
	return imported && RichBlocksCarryStructure(imported->blocks);
}

std::optional<BlocksImportResult> BlocksFromMimeData(
		not_null<Main::Session*> session,
		not_null<const QMimeData*> data,
		const RichMessageLimits &limits,
		int usedBlocks) {
	if (const auto path = ExportedHtmlFilePath(data); !path.isEmpty()) {
		auto file = QFile(path);
		if (!file.open(QIODevice::ReadOnly)) {
			return std::nullopt;
		}
		return BlocksFromHtmlSource(
			session,
			QString::fromUtf8(file.readAll()),
			QFileInfo(path).absolutePath(),
			limits,
			usedBlocks);
	} else if (!data->hasHtml()) {
		return std::nullopt;
	}
	return BlocksFromHtmlSource(
		session,
		data->html(),
		QString(),
		limits,
		usedBlocks);
}

QStringList ImportedMediaPathsToConfirm(const BlocksImportResult &imported) {
	auto result = QStringList();
	for (const auto &media : imported.localMedia) {
		if (media.external && !result.contains(media.path)) {
			result.push_back(media.path);
		}
	}
	return result;
}

bool CanPasteWithoutConfirmation(const BlocksImportResult &imported) {
	return ranges::none_of(
		imported.localMedia,
		&ImportedLocalMedia::external);
}

namespace {

struct MarkdownImport {
	std::optional<BlocksImportResult> result;
	bool beyondComposeField = false;
};

struct MarkdownBlockRecord {
	RichPage::Block block;
	std::vector<uint32_t> children;
	std::vector<std::vector<uint32_t>> itemChildren;
};

[[nodiscard]] TextWithEntities ReadMarkdownText(
		ClipboardRecords &records,
		const std::vector<QString> &tags) {
	auto text = TextWithTags();
	text.text = records.string();
	const auto count = records.number();
	text.tags.reserve(count);
	for (auto i = uint32_t(0); i != count; ++i) {
		const auto offset = int(records.number());
		const auto length = int(records.number());
		text.tags.push_back({ offset, length, tags[records.number()] });
	}
	return ConvertImportedText(std::move(text));
}

[[nodiscard]] MarkdownBlockRecord ReadMarkdownBlock(
		ClipboardRecords &records,
		const std::vector<QString> &tags) {
	using Kind = RichPage::BlockKind;
	auto result = MarkdownBlockRecord();
	auto &block = result.block;
	switch (records.number()) {
	case 0:
		block.kind = Kind::Paragraph;
		block.text.text = ReadMarkdownText(records, tags);
		break;
	case 1:
		block.kind = Kind::Code;
		block.language = records.string();
		block.text.text.text = records.string();
		break;
	case 2:
		block.kind = Kind::Heading;
		block.headingLevel = int(records.number());
		block.text.text = ReadMarkdownText(records, tags);
		break;
	case 3:
		block.kind = Kind::Divider;
		break;
	case 4:
		block.kind = Kind::Quote;
		block.text.text = ReadMarkdownText(records, tags);
		result.children = records.ids();
		break;
	case 5: {
		block.kind = Kind::Table;
		block.bordered = true;
		const auto columns = records.number();
		const auto rows = records.number();
		auto alignments = std::vector<RichPage::TableAlignment>(columns);
		for (auto &alignment : alignments) {
			const auto value = records.number();
			alignment = (value == 1)
				? RichPage::TableAlignment::Center
				: (value == 2)
				? RichPage::TableAlignment::Right
				: RichPage::TableAlignment::Left;
		}
		block.tableRows.resize(rows);
		for (auto i = uint32_t(0); i != rows; ++i) {
			auto &cells = block.tableRows[i].cells;
			cells.resize(columns);
			for (auto j = uint32_t(0); j != columns; ++j) {
				cells[j].text.text = ReadMarkdownText(records, tags);
				cells[j].header = (i == 0);
				cells[j].alignment = alignments[j];
			}
		}
	} break;
	case 6: {
		block.kind = Kind::List;
		const auto ordered = records.number() != 0;
		const auto start = int(records.number());
		block.listKind = ordered
			? RichPage::ListKind::Ordered
			: RichPage::ListKind::Bullet;
		if (ordered && start != 1) {
			block.orderedList.start = start;
		}
		const auto count = records.number();
		block.listItems.resize(count);
		result.itemChildren.reserve(count);
		for (auto &item : block.listItems) {
			const auto task = records.number();
			item.taskState = (task == 1)
				? RichPage::TaskState::Unchecked
				: (task == 2)
				? RichPage::TaskState::Checked
				: RichPage::TaskState::None;
			item.text.text = ReadMarkdownText(records, tags);
			result.itemChildren.push_back(records.ids());
		}
	} break;
	}
	return result;
}

[[nodiscard]] std::vector<RichPage::Block> TakeMarkdownBlocks(
		std::vector<MarkdownBlockRecord> &arena,
		const std::vector<uint32_t> &ids) {
	auto result = std::vector<RichPage::Block>();
	result.reserve(ids.size());
	for (const auto id : ids) {
		auto &entry = arena[id];
		auto &block = entry.block;
		if (!entry.children.empty()) {
			block.blocks = TakeMarkdownBlocks(arena, entry.children);
		}
		for (auto i = size_t(0); i != entry.itemChildren.size(); ++i) {
			block.listItems[i].blocks = TakeMarkdownBlocks(
				arena,
				entry.itemChildren[i]);
		}
		result.push_back(std::move(block));
	}
	return result;
}

void ReadMarkdownImport(void *context, const uint32_t *data, size_t size) {
	auto &import = *static_cast<MarkdownImport*>(context);
	auto records = ClipboardRecords(data, size);
	auto &result = import.result.emplace();
	result.truncated = records.number() != 0;
	import.beyondComposeField = records.number() != 0;
	const auto tagCount = records.number();
	auto tags = std::vector<QString>();
	tags.reserve(tagCount + 1);
	tags.emplace_back();
	for (auto i = uint32_t(0); i != tagCount; ++i) {
		const auto parent = records.number();
		tags.push_back(TextUtilities::TagWithAdded(
			tags[parent],
			records.string()));
	}
	const auto blockCount = records.number();
	auto arena = std::vector<MarkdownBlockRecord>();
	arena.reserve(blockCount);
	for (auto i = uint32_t(0); i != blockCount; ++i) {
		arena.push_back(ReadMarkdownBlock(records, tags));
	}
	result.blocks = TakeMarkdownBlocks(arena, records.ids());
}

void ImportMarkdown(
		const QString &text,
		const RichMessageLimits &limits,
		int usedBlocks,
		bool structureOnly,
		void *context,
		IvClipboardRecords output) {
	constexpr auto kMaxMarkdownImportLength = 256 * 1024;
	const auto budget = limits.maxBlocks - usedBlocks - 1;
	if (text.isEmpty()
		|| text.size() > kMaxMarkdownImportLength
		|| text.size() > limits.lengthLimit
		|| budget <= 0) {
		return;
	}
	auto properties = std::vector<uint8_t>();
	properties.reserve(text.size());
	for (const auto ch : text) {
		properties.push_back(uint8_t(
			(ch.isSpace() ? 1 : 0)
			| (ch.isLetterOrNumber() ? 2 : 0)
			| (ch.isDigit() ? ((ch.digitValue() + 1) << 2) : 0)));
	}
	tdesktop_iv_clipboard_markdown(
		text.utf16(),
		properties.data(),
		text.size(),
		limits.lengthLimit,
		budget,
		uint8_t(structureOnly),
		context,
		output);
}

} // namespace

bool TextHasMarkdownStructure(
		const QString &text,
		const RichMessageLimits &limits) {
	auto result = false;
	ImportMarkdown(
		text,
		limits,
		0,
		true,
		&result,
		[](void *context, const uint32_t *, size_t) {
			*static_cast<bool*>(context) = true;
		});
	return result;
}

std::optional<BlocksImportResult> BlocksFromMarkdown(
		const QString &text,
		const RichMessageLimits &limits,
		int usedBlocks,
		bool *beyondComposeField) {
	auto import = MarkdownImport();
	ImportMarkdown(text, limits, usedBlocks, false, &import, &ReadMarkdownImport);
	if (import.result && beyondComposeField) {
		*beyondComposeField = import.beyondComposeField;
	}
	return std::move(import.result);
}

std::optional<TextWithTags> ComposeFieldMarkdown(
		not_null<Main::Session*> session,
		const QString &text,
		const RichMessageLimits &limits) {
	auto beyondComposeField = false;
	auto imported = BlocksFromMarkdown(text, limits, 0, &beyondComposeField);
	if (!imported || !beyondComposeField) {
		return std::nullopt;
	}
	auto page = RichPage();
	page.blocks = std::move(imported->blocks);
	const auto simple = SerializeAsSimple(page, session);
	if (!simple) {
		return std::nullopt;
	}
	return TextWithTags{
		.text = simple->text,
		.tags = TextUtilities::ConvertEntitiesToTextTags(simple->entities),
	};
}

std::optional<ClipboardData> BlockClipboardDataFromRichText(
		TextWithEntities text) {
	const auto isBlockEntity = [](const EntityInText &entity) {
		const auto type = entity.type();
		return (type == EntityType::Pre)
			|| (type == EntityType::Blockquote);
	};
	if (!ranges::any_of(text.entities, isBlockEntity)) {
		return std::nullopt;
	}
	auto page = SplitTextIntoRichPage(std::move(text));
	if (page.blocks.empty()) {
		return std::nullopt;
	}
	auto result = ClipboardBlockData();
	result.blocks = std::move(page.blocks);
	return ClipboardData(std::move(result));
}

std::optional<ClipboardData> BlockClipboardDataFromFieldTags(
		not_null<const QMimeData*> data) {
	const auto textMime = TextUtilities::TagsTextMimeType();
	const auto tagsMime = TextUtilities::TagsMimeType();
	if (!data->hasFormat(textMime) || !data->hasFormat(tagsMime)) {
		return std::nullopt;
	}
	auto text = QString::fromUtf8(data->data(textMime));
	const auto tags = TextUtilities::DeserializeTags(
		data->data(tagsMime),
		int(text.size()));
	auto entities = TextUtilities::ConvertTextTagsToEntities(tags);
	return BlockClipboardDataFromRichText({
		std::move(text),
		std::move(entities),
	});
}

std::optional<Ui::PreparedList> PreparedMediaFromClipboard(
		not_null<const QMimeData*> data,
		bool premium) {
	const auto hasImage = data->hasImage();
	const auto urls = Core::ReadMimeUrls(data);
	if (!urls.empty()) {
		auto list = Storage::PrepareMediaList(
			urls,
			st::sendMediaPreviewSize,
			premium);
		if (list.error != Ui::PreparedList::Error::NonLocalUrl) {
			return list;
		} else if (!hasImage) {
			return std::nullopt;
		}
	}
	if (auto read = Core::ReadMimeImage(data)) {
		return Storage::PrepareMediaFromImage(
			std::move(read.image),
			std::move(read.content),
			st::sendMediaPreviewSize);
	}
	return std::nullopt;
}

bool IsAcceptableDropMedia(not_null<const QMimeData*> data) {
	if (data->hasFormat(u"application/x-td-forward"_q)) {
		return false;
	} else if (data->hasImage()) {
		return true;
	}
	const auto urls = Core::ReadMimeUrls(data);
	if (urls.isEmpty()) {
		return false;
	}
	for (const auto &url : urls) {
		if (!url.isLocalFile()
			|| QFileInfo(Platform::File::UrlToLocal(url)).isDir()) {
			return false;
		}
	}
	return true;
}

bool CanPrepareMediaFromClipboard(not_null<const QMimeData*> data) {
	return IsAcceptableDropMedia(data);
}

} // namespace Iv::Editor
