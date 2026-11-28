/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "iv/markdown/iv_markdown_prepare_serialize.h"

#include "iv/markdown/iv_inline_objects_bridge.h"

#include "base/variant.h"
#include "ui/text/text.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/fields/input_field.h"

#include "styles/style_iv.h"

#include <QtCore/QByteArray>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <utility>

namespace Iv::Markdown {
namespace {

using namespace InlineObjectsBridge;

template <typename Fields>
[[nodiscard]] QString SerializeFields(
		const Fields &fields,
		char16_t separator,
		bool richLabel = false) {
	auto views = std::vector<Field>();
	views.reserve(fields.size());
	for (const auto &field : fields) {
		views.push_back({
			reinterpret_cast<const char16_t *>(field.utf16()),
			std::size_t(field.size()),
		});
	}
	auto result = QString();
	td_iv_inline_serialize_fields(
		views.data(),
		views.size(),
		separator,
		richLabel,
		&result,
		[](void *context, const char16_t *data, std::size_t size) noexcept {
			*static_cast<QString *>(context) = size
				? QString::fromUtf16(data, qsizetype(size))
				: u""_q;
		});
	return result;
}

[[nodiscard]] QString EncodeInlineTextObjectBytes(const QByteArray &value) {
	return QString::fromUtf8(value.toPercentEncoding());
}

[[nodiscard]] QByteArray DecodeInlineTextObjectBytes(QStringView value) {
	return QByteArray::fromPercentEncoding(value.toLatin1());
}

[[nodiscard]] QString EncodeInlineTextObjectField(const QString &value) {
	return EncodeInlineTextObjectBytes(value.toUtf8());
}

[[nodiscard]] QString DecodeInlineTextObjectField(QStringView value) {
	return QString::fromUtf8(DecodeInlineTextObjectBytes(value));
}

[[nodiscard]] QString RichButtonLabelEntityName(EntityType type) {
	return (type == EntityType::CustomEmoji)
		? u"custom-emoji"_q
		: (type == EntityType::FormattedDate)
		? u"formatted-date"_q
		: QString();
}

[[nodiscard]] EntityType RichButtonLabelEntityType(QStringView name) {
	return (name == u"custom-emoji"_q)
		? EntityType::CustomEmoji
		: (name == u"formatted-date"_q)
		? EntityType::FormattedDate
		: EntityType::Invalid;
}

[[nodiscard]] QString SerializeRichButtonLabel(const TextWithEntities &text) {
	auto fields = std::vector<QString>{ EncodeInlineTextObjectField(text.text) };
	for (const auto &entity : text.entities) {
		const auto name = RichButtonLabelEntityName(entity.type());
		if (name.isEmpty()) {
			continue;
		}
		fields.push_back(name);
		fields.push_back(QString::number(entity.offset()));
		fields.push_back(QString::number(entity.length()));
		fields.push_back(EncodeInlineTextObjectField(entity.data()));
	}
	return (fields.size() == 1)
		? std::move(fields.front())
		: SerializeFields(fields, u'|', true);
}

[[nodiscard]] TextWithEntities ParseRichButtonLabel(QStringView data) {
	const auto parts = data.split(QChar('|'), Qt::KeepEmptyParts);
	if (parts.empty()) {
		return {};
	}
	auto result = TextWithEntities{
		DecodeInlineTextObjectField(parts[0]),
	};
	const auto size = int(result.text.size());
	for (auto i = 1, count = int(parts.size()); i != count; ++i) {
		const auto fields = parts[i].split(QChar(','), Qt::KeepEmptyParts);
		if (fields.size() != 4) {
			continue;
		}
		auto offsetOk = false;
		auto lengthOk = false;
		const auto type = RichButtonLabelEntityType(fields[0]);
		const auto offset = fields[1].toInt(&offsetOk);
		const auto length = fields[2].toInt(&lengthOk);
		if (type == EntityType::Invalid
			|| !offsetOk
			|| !lengthOk
			|| offset < 0
			|| length <= 0
			|| offset + length > size) {
			continue;
		}
		result.entities.push_back(EntityInText(
			type,
			offset,
			length,
			DecodeInlineTextObjectField(fields[3])));
	}
	return result;
}

[[nodiscard]] std::optional<InlineTextObjectButtonData> InlineLinkButtonFor(
		const EntityInText &entity) {
	if (entity.type() != EntityType::CustomEmoji) {
		return std::nullopt;
	}
	const auto parsed = ParseInlineTextObjectEntity(entity.data());
	if (!parsed) {
		return std::nullopt;
	}
	const auto button = std::get_if<InlineTextObjectButtonData>(&parsed->data);
	return (button && button->link)
		? std::make_optional(*button)
		: std::nullopt;
}

void ReplaceEntityText(
		TextWithEntities *text,
		EntitiesInText::iterator selected,
		const QString &replacement,
		bool date) {
	auto &entities = text->entities;
	const auto index = std::size_t(selected - entities.begin());
	auto ranges = std::vector<Range>();
	ranges.reserve(entities.size());
	for (const auto &entity : entities) {
		ranges.push_back({ entity.offset(), entity.length(), false });
	}
	text->text.replace(selected->offset(), selected->length(), replacement);
	td_iv_inline_rewrite_ranges(
		ranges.data(),
		ranges.size(),
		index,
		int(replacement.size()),
		date);
	if (date) {
		auto updated = EntitiesInText();
		updated.reserve(entities.size());
		for (auto i = std::size_t(); i != ranges.size(); ++i) {
			const auto &range = ranges[i];
			if (!range.drop) {
				const auto &entity = entities[i];
				updated.push_back(EntityInText(
					entity.type(),
					range.offset,
					range.length,
					entity.data()));
			}
		}
		entities = std::move(updated);
	} else {
		for (auto i = std::size_t(); i != ranges.size(); ++i) {
			auto &entity = entities[i];
			entity.shiftRight(ranges[i].offset - entity.offset());
			entity.shrinkFromRight(entity.length() - ranges[i].length);
		}
	}
}

[[nodiscard]] EntitiesInText::iterator ExpandInlineObjectEntities(
		TextWithEntities *text,
		EntitiesInText::iterator i,
		const EntitiesInText &nested) {
	auto &entities = text->entities;
	const auto offset = i->offset();
	auto at = int(i - entities.begin());
	entities.erase(i);
	for (const auto &entity : nested) {
		entities.insert(at++, EntityInText(
			entity.type(),
			entity.offset() + offset,
			entity.length(),
			entity.data()));
	}
	return entities.begin() + at;
}

void TrimTextOffsets(
		std::vector<int> *offsets,
		const QString &untrimmed,
		const QString &trimmed) {
	const auto size = int64(untrimmed.size());
	const auto length = int64(trimmed.size());
	const auto kept = ranges::find_if_not(untrimmed, Ui::Text::IsTrimmed);
	const auto leading = int64(kept - untrimmed.begin());
	if (leading + length > size
		|| QStringView(untrimmed).mid(leading, length) != trimmed
		|| !td_iv_inline_offsets_trim(
			offsets->data(), offsets->size(), size, leading, length)) {
		offsets->clear();
	}
}

[[nodiscard]] bool RecordDateReplacement(
		std::vector<PreparedTextReplacement> *records,
		int64 size,
		int64 position,
		int64 length,
		int64 added) {
	auto input = std::vector<Replacement>();
	input.reserve(records->size());
	for (const auto &record : *records) {
		input.push_back({ record.position, record.skipped, record.added });
	}
	auto output = std::vector<Replacement>(input.size() + 1);
	const auto count = td_iv_inline_record_date(
		input.data(), input.size(), size, position, length, added, output.data());
	if (!count) {
		return false;
	}
	records->clear();
	records->reserve(count);
	for (auto i = std::size_t(); i != count; ++i) {
		const auto &record = output[i];
		records->push_back({ record.position, record.skipped, record.added });
	}
	return true;
}

[[nodiscard]] int TextSizeForFormula(const style::TextStyle &textStyle) {
	return std::max(textStyle.font->height, 1);
}

} // namespace

QString SerializeInlineTextObjectEntity(const InlineTextObjectEntity &object) {
	switch (object.kind) {
	case InlineTextObjectKind::Formula: {
		const auto data = std::get_if<InlineTextObjectFormulaData>(&object.data);
		if (!data) {
			return QString();
		}
		return SerializeFields(std::array{
			u"iv-markdown:inline-text-object"_q,
			u"formula"_q,
			EncodeInlineTextObjectField(data->copySource),
			EncodeInlineTextObjectField(data->trimmedTex),
		}, u';');
	} break;
	case InlineTextObjectKind::IvImage: {
		const auto data = std::get_if<InlineTextObjectIvImageData>(&object.data);
		if (!data) {
			return QString();
		}
		return SerializeFields(std::array{
			u"iv-markdown:inline-text-object"_q,
			u"iv-image"_q,
			QString::number(data->documentId),
			QString::number(data->width),
			QString::number(data->height),
			EncodeInlineTextObjectField(data->replacementText),
		}, u';');
	} break;
	case InlineTextObjectKind::Button: {
		const auto data = std::get_if<InlineTextObjectButtonData>(&object.data);
		if (!data) {
			return QString();
		}
		return SerializeFields(std::array{
			u"iv-markdown:inline-text-object"_q,
			u"button"_q,
			EncodeInlineTextObjectField(SerializeRichButtonLabel(data->label)),
			QString::number(int(data->color)),
			QString::number(int(data->type)),
			QString::number(data->link ? 1 : 0),
			EncodeInlineTextObjectBytes(data->data),
			QString::number(data->buttonId),
			QString::number(data->peerTypes.value()),
		}, u';');
	} break;
	}
	return QString();
}

std::optional<InlineTextObjectEntity> ParseInlineTextObjectEntity(
		QStringView data) {
	const auto parts = data.split(QChar(';'), Qt::KeepEmptyParts);
	if (parts.size() < 2
		|| parts[0] != u"iv-markdown:inline-text-object"_q) {
		return std::nullopt;
	}
	if (parts[1] == u"formula"_q) {
		if (parts.size() != 4) {
			return std::nullopt;
		}
		return InlineTextObjectEntity{
			.kind = InlineTextObjectKind::Formula,
			.data = InlineTextObjectFormulaData{
				.copySource = DecodeInlineTextObjectField(parts[2]),
				.trimmedTex = DecodeInlineTextObjectField(parts[3]),
			},
		};
	} else if (parts[1] == u"iv-image"_q) {
		if (parts.size() != 6) {
			return std::nullopt;
		}
		auto documentIdOk = false;
		auto widthOk = false;
		auto heightOk = false;
		const auto documentId = parts[2].toULongLong(&documentIdOk);
		const auto width = parts[3].toInt(&widthOk);
		const auto height = parts[4].toInt(&heightOk);
		if (!documentIdOk || !widthOk || !heightOk) {
			return std::nullopt;
		}
		return InlineTextObjectEntity{
			.kind = InlineTextObjectKind::IvImage,
			.data = InlineTextObjectIvImageData{
				.documentId = documentId,
				.width = width,
				.height = height,
				.replacementText = DecodeInlineTextObjectField(parts[5]),
			},
		};
	} else if (parts[1] == u"button"_q) {
		if (parts.size() != 9) {
			return std::nullopt;
		}
		using Color = HistoryMessageMarkupButton::Color;
		using Type = HistoryMessageMarkupButton::Type;
		using PeerTypes = InlineBots::PeerTypes;
		auto colorOk = false;
		auto typeOk = false;
		auto buttonIdOk = false;
		auto peerTypesOk = false;
		const auto color = parts[3].toInt(&colorOk);
		const auto type = parts[4].toInt(&typeOk);
		const auto buttonId = parts[7].toLongLong(&buttonIdOk);
		const auto peerTypes = parts[8].toUInt(&peerTypesOk);
		if (!colorOk
			|| color < 0
			|| color > int(Color::Success)
			|| !typeOk
			|| type < 0
			|| type >= int(Type::kCount)
			|| !buttonIdOk
			|| !peerTypesOk
			|| peerTypes > uint(
				std::numeric_limits<PeerTypes::Type>::max())) {
			return std::nullopt;
		}
		const auto label = DecodeInlineTextObjectField(parts[2]);
		return InlineTextObjectEntity{
			.kind = InlineTextObjectKind::Button,
			.data = InlineTextObjectButtonData{
				.label = ParseRichButtonLabel(label),
				.data = DecodeInlineTextObjectBytes(parts[6]),
				.buttonId = buttonId,
				.type = Type(type),
				.color = Color(color),
				.peerTypes = PeerTypes::from_raw(PeerTypes::Type(peerTypes)),
				.link = (parts[5] == u"1"_q),
			},
		};
	}
	return std::nullopt;
}

TextWithEntities ResolveRichButtonLabelDates(
		TextWithEntities label,
		const Ui::Text::FormattedDateFactory &dates,
		std::vector<PreparedTextReplacement> *replacements) {
	if (replacements) {
		replacements->clear();
	}
	// BlockParser::checkEntities hands a FormattedDate entity its own internal
	// index, createBlock promotes that index to the block's link index, and
	// the renderer then paints such a block with the link pen and with an
	// underlined font, and publishes a FormattedDateClickHandler for it. None
	// of that belongs to a button label, which reads as one label in one font,
	// one pen and one click target, so the date is resolved here exactly the
	// way the parser would resolve it and the entity is dropped before layout.
	// The list is searched from the front again after every replacement,
	// because a normalized label orders its entities as a laminar family in
	// post-order rather than by offset, and a textDate may itself contain a
	// textCustomEmoji, whose entry the rewrite drops together with the text it
	// covered — which is what the parser does today when it jumps past the
	// date it substituted.
	while (true) {
		const auto i = ranges::find_if(label.entities, [](
				const EntityInText &entity) {
			return (entity.type() == EntityType::FormattedDate);
		});
		if (i == label.entities.end()) {
			return label;
		}
		const auto offset = i->offset();
		const auto length = i->length();
		const auto [date, flags] = DeserializeFormattedDateData(i->data());
		if ((flags == FormattedDateFlags()) || !dates) {
			label.entities.erase(i);
			continue;
		}
		const auto replacement = dates(date, flags).text;
		if (replacements
			&& !RecordDateReplacement(
				replacements,
				label.text.size(),
				offset,
				length,
				replacement.size())) {
			replacements->clear();
			replacements = nullptr;
		}
		ReplaceEntityText(&label, i, replacement, true);
	}
}

void ExpandInlineTextObjects(
		TextWithEntities *text,
		bool withIcons,
		std::vector<int> *offsets) {
	const auto map = std::unique_ptr<OffsetMap, decltype(
		&td_iv_inline_offsets_destroy)>(
		offsets ? td_iv_inline_offsets_create(text->text.size()) : nullptr,
		&td_iv_inline_offsets_destroy);
	auto &entities = text->entities;
	for (auto i = entities.begin(); i != entities.end();) {
		if (i->type() != EntityType::CustomEmoji) {
			++i;
			continue;
		}
		const auto object = ParseInlineTextObjectEntity(i->data());
		if (!object) {
			++i;
			continue;
		}
		auto nested = EntitiesInText();
		const auto replacement = v::match(object->data, [](
				const InlineTextObjectFormulaData &data) {
			return data.trimmedTex;
		}, [](const InlineTextObjectIvImageData &data) {
			return data.replacementText;
		}, [&](const InlineTextObjectButtonData &data) {
			nested = data.label.entities;
			return data.label.text;
		});
		const auto offset = i->offset();
		if (offsets) {
			td_iv_inline_offsets_replace(
				map.get(),
				text->text.size(),
				offset,
				i->length(),
				replacement.size());
		}
		ReplaceEntityText(text, i, replacement, false);
		const auto formula = (object->kind
			== InlineTextObjectKind::Formula);
		if (withIcons && formula && !replacement.isEmpty()) {
			const auto icon = Ui::Text::IconEmoji(
				&st::ivSummaryMathIcon,
				replacement);
			*i = EntityInText(
				EntityType::CustomEmoji,
				offset,
				int(replacement.size()),
				icon.entities.front().data());
			++i;
		} else {
			i = ExpandInlineObjectEntities(text, i, nested);
		}
	}
	if (offsets) {
		offsets->resize(td_iv_inline_offsets_count(map.get()));
		td_iv_inline_offsets_write(map.get(), offsets->data());
	}
}

bool TextHasInlineLinkButton(const TextWithEntities &text) {
	return ranges::any_of(text.entities, [](const EntityInText &entity) {
		return InlineLinkButtonFor(entity).has_value();
	});
}

std::vector<InlineLinkButtonSpan> ExpandInlineLinkButtons(
		TextWithEntities *text,
		RichButtonLabelDates dates,
		const Ui::Text::FormattedDateFactory &factory,
		std::vector<PreparedTextReplacement> *replacements,
		std::vector<PreparedTextReplacement> *labelDates) {
	auto result = std::vector<InlineLinkButtonSpan>();
	auto records = std::vector<PreparedTextReplacement>();
	auto &entities = text->entities;
	for (auto i = entities.begin(); i != entities.end();) {
		const auto button = InlineLinkButtonFor(*i);
		if (!button) {
			++i;
			continue;
		}
		auto label = (dates == RichButtonLabelDates::Resolve)
			? ResolveRichButtonLabelDates(
				button->label,
				factory,
				labelDates ? &records : nullptr)
			: button->label;
		const auto actionable = (button->type
			!= HistoryMessageMarkupButton::Type::Disabled);
		auto data = actionable ? i->data() : QString();
		const auto offset = i->offset();
		if (replacements) {
			replacements->push_back({
				.position = offset,
				.skipped = i->length(),
				.added = int(label.text.size()),
			});
		}
		if (labelDates) {
			for (const auto &record : records) {
				labelDates->push_back({
					.position = offset + record.position,
					.skipped = record.skipped,
					.added = record.added,
				});
			}
		}
		ReplaceEntityText(text, i, label.text, false);
		i = ExpandInlineObjectEntities(text, i, label.entities);
		if (actionable && !label.text.isEmpty()) {
			result.push_back({
				.offset = offset,
				.length = int(label.text.size()),
				.data = std::move(data),
			});
		}
	}
	return result;
}

TextWithEntities NormalizeRichButtonLabel(
		TextWithEntities text,
		std::vector<int> *offsets) {
	ExpandInlineTextObjects(&text, false, offsets);
	text.entities.erase(
		ranges::remove_if(text.entities, [](const EntityInText &entity) {
			const auto type = entity.type();
			return (type != EntityType::CustomEmoji)
				&& (type != EntityType::FormattedDate);
		}),
		text.entities.end());
	for (auto i = text.entities.begin(); i != text.entities.end();) {
		if (i->type() != EntityType::FormattedDate) {
			++i;
			continue;
		}
		auto [date, flags] = DeserializeFormattedDateData(i->data());
		if (date <= 0
			&& i->data().startsWith(Ui::InputField::kCustomDateTagStart)) {
			date = int32(i->data().mid(
				Ui::InputField::kCustomDateTagStart.size()).toInt());
		}
		if (date <= 0) {
			i = text.entities.erase(i);
			continue;
		}
		if (!flags) {
			flags |= FormattedDateFlag::ShortDate;
		}
		*i = EntityInText(
			EntityType::FormattedDate,
			i->offset(),
			i->length(),
			SerializeFormattedDateData(date, flags));
		++i;
	}
	const auto untrimmed = offsets ? text.text : QString();
	TextUtilities::Trim(text);
	if (offsets) {
		TrimTextOffsets(offsets, untrimmed, text.text);
	}
	return text;
}

QString InlineFormulaCopySource(const QString &source) {
	return u"$"_q + source + u"$"_q;
}

MarkdownPrepareDimensions CaptureMarkdownPrepareDimensions() {
	return CaptureMarkdownPrepareDimensions(st::defaultMarkdown);
}

MarkdownPrepareDimensions CaptureMarkdownPrepareDimensions(
		const style::Markdown &st) {
	auto result = MarkdownPrepareDimensions();
	result.bodyTextSize = TextSizeForFormula(st.body);
	result.headingTextSizes = {
		TextSizeForFormula(st.heading1),
		TextSizeForFormula(st.heading2),
		TextSizeForFormula(st.heading3),
		TextSizeForFormula(st.heading4),
		TextSizeForFormula(st.heading5),
		TextSizeForFormula(st.heading6),
	};
	result.tableHeaderTextSize = TextSizeForFormula(
		st.table.headerStyle);
	result.tableBodyTextSize = TextSizeForFormula(
		st.table.bodyStyle);
	result.displayMathTextSize = st.displayMath.textSize;
	result.displayMathMaxRenderWidth = st.displayMath.maxRenderWidth;
	result.displayMathMaxRenderHeight = st.displayMath.maxRenderHeight;
	return result;
}

} // namespace Iv::Markdown
