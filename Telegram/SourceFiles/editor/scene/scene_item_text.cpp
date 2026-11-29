/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/scene/scene_item_text.h"

#include "editor/scene/scene_item_text_rust.h"

#include "editor/scene/scene.h"
#include "editor/scene/scene_emoji_document.h"
#include "lang/lang_keys.h"
#include "lottie/lottie_icon.h"
#include "ui/widgets/menu/menu_action.h"
#include "ui/widgets/popup_menu.h"
#include "ui/emoji_config.h"
#include "ui/painter.h"

#include "styles/style_editor.h"
#include "styles/style_media_player.h"
#include "styles/style_media_view.h"
#include "styles/style_menu_icons.h"

#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneContextMenuEvent>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextOption>

namespace Editor {
namespace {

static_assert(int(TextStyle::Framed) == 0);
static_assert(int(TextStyle::SemiTransparent) == 1);
static_assert(int(TextStyle::Plain) == 2);
static_assert(int(TextStyle::Opaque) == 3);
static_assert(int(TextAlignment::Center) == 0);
static_assert(int(TextAlignment::Left) == 1);
static_assert(int(TextAlignment::Right) == 2);

constexpr auto kNoWrapWidth = 1e9;

struct LayoutMetrics {
	int contentWidth = 0;
	int contentHeight = 0;
	int padding = 0;
};

constexpr auto kCondensedStretch = 78;

QFont TextFont(float64 fontSize, TextTypeface typeface) {
	auto font = QFont();
	font.setPixelSize(tdesktop_editor_text_pixels(fontSize));
	font.setWeight(QFont::DemiBold);
	switch (typeface) {
	case TextTypeface::Default:
		break;
	case TextTypeface::Italic:
		font.setItalic(true);
		break;
	case TextTypeface::Serif:
		font.setStyleHint(QFont::Serif);
		font.setFamily(u"serif"_q);
		break;
	case TextTypeface::Condensed:
		font.setStretch(kCondensedStretch);
		break;
	case TextTypeface::Monospace:
		font.setStyleHint(QFont::Monospace);
		font.setFamily(u"monospace"_q);
		break;
	}
	return font;
}

[[nodiscard]] float64 AlignOffset(
		int contentWidth,
		float64 lineWidth,
		TextAlignment alignment) {
	return tdesktop_editor_text_offset(
		contentWidth,
		lineWidth,
		std::uint8_t(alignment));
}

struct PreparedLayout {
	std::unique_ptr<QTextLayout> layout;
	LayoutMetrics metrics;
};

[[nodiscard]] PreparedLayout PrepareLayout(
		const QString &processedText,
		float64 fontSize,
		const QSize &imageSize,
		TextStyle style,
		TextTypeface typeface,
		const QVector<QTextLayout::FormatRange> &formats = {}) {
	const auto spec = ComputeTextLayoutSpec(
		fontSize,
		imageSize,
		style,
		typeface);

	auto option = QTextOption();
	option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);

	auto layout = std::make_unique<QTextLayout>(processedText, spec.font);
	layout->setTextOption(option);
	if (!formats.isEmpty()) {
		layout->setFormats(formats);
	}
	layout->beginLayout();

	auto totalHeight = 0.;
	auto maxWidth = 0.;
	while (true) {
		auto line = layout->createLine();
		if (!line.isValid()) {
			break;
		}
		line.setLineWidth(kNoWrapWidth);
		line.setPosition(QPointF(0, totalHeight));
		totalHeight += line.height();
		maxWidth = std::max(maxWidth, float64(line.naturalTextWidth()));
	}
	layout->endLayout();
	const auto measured = tdesktop_editor_text_measured(maxWidth, totalHeight);

	return {
		.layout = std::move(layout),
		.metrics = {
			.contentWidth = measured.width,
			.contentHeight = measured.height,
			.padding = spec.padding,
		},
	};
}

[[nodiscard]] TextAlignment NextAlignment(TextAlignment alignment) {
	return TextAlignment(tdesktop_editor_text_next_alignment(
		std::uint8_t(alignment)));
}

class AlignAction final : public Ui::Menu::Action {
public:
	AlignAction(
		not_null<Ui::Menu::Menu*> parent,
		const style::Menu &st,
		not_null<QAction*> action,
		TextAlignment alignment);

	void cycle(TextAlignment alignment);

private:
	void paintEvent(QPaintEvent *e) override;

	const std::unique_ptr<Lottie::Icon> _icon;
	TextAlignment _alignment;

};

AlignAction::AlignAction(
	not_null<Ui::Menu::Menu*> parent,
	const style::Menu &st,
	not_null<QAction*> action,
	TextAlignment alignment)
: Ui::Menu::Action(parent, st, action, nullptr, nullptr)
, _icon(Lottie::MakeIcon({
	.path = u":/animations/photo_editor_text_align.tgs"_q,
	.color = &st::mediaviewMenuFg,
	.sizeOverride = QSize(
		st::photoEditorAlignIconSize,
		st::photoEditorAlignIconSize),
	.frame = tdesktop_editor_text_rest_frame(std::uint8_t(alignment)),
}))
, _alignment(alignment) {
}

void AlignAction::cycle(TextAlignment alignment) {
	if (_alignment == alignment) {
		return;
	}
	const auto frames = tdesktop_editor_text_frames(
		std::uint8_t(_alignment),
		std::uint8_t(alignment));
	_alignment = alignment;
	_icon->animate([=] { update(); }, frames.from, frames.to);
}

void AlignAction::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);
	const auto selected = isSelected();
	paintBackground(p, selected);
	paintRipple(p, 0, 0);
	p.setPen(selected ? st().itemFgOver : st().itemFg);
	paintText(p);
	const auto position = st().itemIconPosition;
	_icon->paint(p, position.x(), position.y());
}

QPainterPath BuildConnectedBackground(
		const QTextLayout &layout,
		int contentWidth,
		int padding,
		float64 fontSize,
		TextAlignment alignment) {
	auto lines = std::vector<TextBackgroundLine>();
	lines.reserve(layout.lineCount());
	for (auto i = 0; i < layout.lineCount(); ++i) {
		const auto line = layout.lineAt(i);
		const auto width = float64(line.naturalTextWidth());
		const auto left = padding
			+ AlignOffset(contentWidth, width, alignment);
		lines.push_back({
			.left = left,
			.top = padding + float64(line.y()),
			.right = left + width,
			.bottom = padding + float64(line.y() + line.height()),
		});
	}
	return BuildTextBackgroundPath(std::move(lines), fontSize);
}

[[nodiscard]] QColor ResolveTextColor(
		const QColor &color,
		TextStyle style,
		bool background) {
	const auto resolved = tdesktop_editor_text_color(
		color.red(),
		color.green(),
		color.blue(),
		std::uint8_t(style),
		background);
	if (resolved == -1) {
		return color;
	}
	const auto gray = resolved >> 8;
	return QColor(gray, gray, gray, resolved & 0xFF);
}

} // namespace

QPainterPath BuildTextBackgroundPath(
		std::vector<TextBackgroundLine> lines,
		float64 fontSize) {
	struct Paths {
		QPainterPath result;
		QPainterPath group;
	};
	auto paths = Paths();
	tdesktop_editor_text_background(
		lines.data(),
		lines.size(),
		fontSize,
		&paths,
		[](void *context, std::uint8_t op, double x, double y,
				double a, double b, double radius) {
			auto &paths = *static_cast<Paths*>(context);
			switch (EditorTextPathOp(op)) {
			case EditorTextPathOp::Move: paths.group.moveTo(x, y); break;
			case EditorTextPathOp::Line: paths.group.lineTo(x, y); break;
			case EditorTextPathOp::Quad: paths.group.quadTo(x, y, a, b); break;
			case EditorTextPathOp::RoundedRect:
				paths.group.addRoundedRect(QRectF(x, y, a, b), radius, radius);
				break;
			case EditorTextPathOp::Close: paths.group.closeSubpath(); break;
			case EditorTextPathOp::AddGroup:
				paths.result.addPath(paths.group);
				paths.group = QPainterPath();
				break;
			}
		});
	return paths.result;
}

QColor TextBackgroundColor(const QColor &color, TextStyle style) {
	return ResolveTextColor(color, style, true);
}

int TextBackgroundPadding(float64 fontSize, TextStyle style) {
	return tdesktop_editor_text_padding(fontSize, std::uint8_t(style));
}

TextLayoutSpec ComputeTextLayoutSpec(
		float64 fontSize,
		const QSize &imageSize,
		TextStyle style,
		TextTypeface typeface) {
	const auto padding = TextBackgroundPadding(fontSize, style);
	const auto shortSide = std::min(imageSize.width(), imageSize.height());
	return {
		.font = TextFont(fontSize, typeface),
		.padding = padding,
		.maxTextWidth = tdesktop_editor_text_max_width(shortSide, padding),
	};
}

QColor EffectiveTextColor(const QColor &color, TextStyle style) {
	return ResolveTextColor(color, style, false);
}

ItemText::ItemText(
	const QString &text,
	const QColor &color,
	float64 fontSize,
	TextStyle style,
	TextTypeface typeface,
	TextAlignment alignment,
	const QSize &imageSize,
	ItemBase::Data data)
: ItemBase(std::move(data))
, _text(text)
, _color(color)
, _fontSize(fontSize)
, _textStyle(style)
, _typeface(typeface)
, _alignment(alignment)
, _imageSize(imageSize) {
	renderContent();
}

void ItemText::renderContent() {
	if (_text.isEmpty()) {
		_pixmap = QPixmap();
		setAspectRatio(1.);
		return;
	}

	const auto font = TextFont(_fontSize, _typeface);

	auto processedText = _text;
	processedText.replace('\n', QChar::LineSeparator);

	struct EmojiPos {
		int start = 0;
		int length = 0;
		EmojiPtr emoji = nullptr;
	};
	auto emojiFormats = QVector<QTextLayout::FormatRange>();
	auto emojiPositions = std::vector<EmojiPos>();
	{
		auto pos = 0;
		const auto begin = processedText.constData();
		const auto end = begin + processedText.size();
		while (pos < processedText.size()) {
			auto emojiLen = 0;
			const auto emoji = Ui::Emoji::Find(
				begin + pos,
				end,
				&emojiLen);
			if (emoji && emojiLen > 0) {
				auto fmt = QTextCharFormat();
				fmt.setForeground(QColor(0, 0, 0, 0));
				emojiFormats.append({ pos, emojiLen, fmt });
				emojiPositions.push_back({ pos, emojiLen, emoji });
				pos += emojiLen;
			} else {
				++pos;
			}
		}
	}

	const auto prepared = PrepareLayout(
		processedText,
		_fontSize,
		_imageSize,
		_textStyle,
		_typeface,
		emojiFormats);
	const auto &m = prepared.metrics;
	const auto &layout = *prepared.layout;
	const auto pixWidth = m.contentWidth + 2 * m.padding;
	const auto pixHeight = m.contentHeight + 2 * m.padding;

	const auto textColor = EffectiveTextColor(_color, _textStyle);
	const auto bgColor = TextBackgroundColor(_color, _textStyle);
	const auto hasBackground = (bgColor.alpha() > 0);

	const auto dpr = style::DevicePixelRatio();
	auto pixmap = QPixmap(QSize(pixWidth, pixHeight) * dpr);
	pixmap.setDevicePixelRatio(dpr);
	pixmap.fill(Qt::transparent);

	{
		auto p = QPainter(&pixmap);
		auto hq = PainterHighQualityEnabler(p);

		if (hasBackground) {
			const auto bgPath = BuildConnectedBackground(
				layout,
				m.contentWidth,
				m.padding,
				_fontSize,
				_alignment);
			p.setPen(Qt::NoPen);
			p.setBrush(bgColor);
			p.drawPath(bgPath);
		}

		const auto lineCount = layout.lineCount();
		p.setPen(textColor);
		for (auto i = 0; i < lineCount; ++i) {
			const auto line = layout.lineAt(i);
			const auto xOffset = AlignOffset(
				m.contentWidth,
				line.naturalTextWidth(),
				_alignment);
			line.draw(&p, QPointF(m.padding + xOffset, m.padding));
		}

		p.setRenderHint(QPainter::SmoothPixmapTransform, true);
		const auto factor = style::DevicePixelRatio();
		const auto source = Ui::Emoji::GetSizeLarge();
		const auto sourceLogical = source / float64(factor);
		const auto emojiSize = float64(QFontMetrics(font).height());
		const auto emojiScale = emojiSize / sourceLogical;
		for (const auto &ep : emojiPositions) {
			auto lineIndex = -1;
			for (auto i = 0; i < lineCount; ++i) {
				const auto line = layout.lineAt(i);
				const auto lineStart = line.textStart();
				const auto lineEnd = lineStart + line.textLength();
				if (ep.start >= lineStart && ep.start < lineEnd) {
					lineIndex = i;
					break;
				}
			}
			if (lineIndex < 0) {
				continue;
			}
			const auto line = layout.lineAt(lineIndex);
			const auto lineStart = line.textStart();
			const auto lineEnd = lineStart + line.textLength();
			const auto drawEnd = std::min(ep.start + ep.length, lineEnd);
			const auto xOffset = AlignOffset(
				m.contentWidth,
				line.naturalTextWidth(),
				_alignment);
			const auto x = line.cursorToX(ep.start);
			const auto nextX = line.cursorToX(drawEnd);
			const auto glyphWidth = float64(nextX - x);
			const auto drawX = m.padding
				+ xOffset
				+ x
				+ (glyphWidth - emojiSize) / 2.;
			const auto drawY = m.padding
				+ line.y()
				+ (line.height() - emojiSize) / 2.;
			p.save();
			p.translate(drawX, drawY);
			p.scale(emojiScale, emojiScale);
			Ui::Emoji::Draw(p, ep.emoji, source, 0, 0);
			p.restore();
		}
	}

	_pixmap = std::move(pixmap);
	const auto handleMargin = std::max(
		innerRect().width() - contentRect().width(),
		0.);
	applyStretch(
		pixWidth + handleMargin,
		pixHeight + handleMargin);
}

QSize ItemText::computeContentSize(
		const QString &text,
		float64 fontSize,
		const QSize &imageSize,
		TextStyle style,
		TextTypeface typeface) {
	if (text.isEmpty()) {
		return {};
	}
	auto processedText = text;
	processedText.replace('\n', QChar::LineSeparator);
	const auto m = PrepareLayout(
		processedText,
		fontSize,
		imageSize,
		style,
		typeface).metrics;
	return QSize(
		m.contentWidth + 2 * m.padding,
		m.contentHeight + 2 * m.padding);
}

void ItemText::paint(
		QPainter *p,
		const QStyleOptionGraphicsItem *option,
		QWidget *w) {
	if (!_pixmap.isNull()) {
		const auto resultRect = visibleRect();
		p->save();
		p->setRenderHint(QPainter::SmoothPixmapTransform);
		if (flipped()) {
			const auto center = resultRect.center();
			p->translate(center);
			p->scale(-1, 1);
			p->translate(-center);
		}
		p->drawPixmap(resultRect, _pixmap, QRectF(_pixmap.rect()));
		p->restore();
	}
	ItemBase::paint(p, option, w);
}

QRectF ItemText::visibleRect() const {
	return fittedRect(_pixmap.size() / style::DevicePixelRatio());
}

int ItemText::type() const {
	return Type;
}

const QString &ItemText::text() const {
	return _text;
}

void ItemText::setText(const QString &text) {
	if (_text == text) {
		return;
	}
	_text = text;
	renderContent();
	update();
}

const QColor &ItemText::color() const {
	return _color;
}

void ItemText::setColor(const QColor &color) {
	if (_color == color) {
		return;
	}
	_color = color;
	renderContent();
	update();
}

float64 ItemText::fontSize() const {
	return _fontSize;
}

void ItemText::setFontSize(float64 fontSize) {
	fontSize = tdesktop_editor_text_min_font(fontSize);
	if (_fontSize == fontSize) {
		return;
	}
	_fontSize = fontSize;
	renderContent();
	update();
}

float64 ItemText::editScale() const {
	const auto natural = computeContentSize(
		_text,
		_fontSize,
		_imageSize,
		_textStyle,
		_typeface);
	if (natural.width() <= 0) {
		return 1.;
	}
	const auto handleMargin = std::max(
		innerRect().width() - contentRect().width(),
		0.);
	return tdesktop_editor_text_edit_scale(
		natural.width(),
		size(),
		handleMargin);
}

void ItemText::bakeScale() {
	const auto factor = editScale() * scale();
	if (!tdesktop_editor_text_should_bake(_text.isEmpty(), factor)) {
		return;
	}
	_fontSize = tdesktop_editor_text_min_font(_fontSize * factor);
	setScale(1.);
	renderContent();
	update();
	notifyPrefsUsed();
}

void ItemText::notifyPrefsUsed() {
	if (const auto s = static_cast<Scene*>(scene())) {
		s->noteTextItemPrefs(this);
	}
}

ItemBase::Placement ItemText::placement() const {
	auto result = ItemBase::placement();
	result.fontSize = _fontSize;
	return result;
}

void ItemText::applyPlacement(const Placement &placement) {
	if ((placement.fontSize > 0.) && (placement.fontSize != _fontSize)) {
		_fontSize = placement.fontSize;
		renderContent();
	}
	ItemBase::applyPlacement(placement);
}

TextStyle ItemText::textStyle() const {
	return _textStyle;
}

void ItemText::setTextStyle(TextStyle style) {
	if (_textStyle == style) {
		return;
	}
	_textStyle = style;
	renderContent();
	update();
}

TextTypeface ItemText::typeface() const {
	return _typeface;
}

void ItemText::setTypeface(TextTypeface typeface) {
	if (_typeface == typeface) {
		return;
	}
	_typeface = typeface;
	renderContent();
	update();
}

TextAlignment ItemText::alignment() const {
	return _alignment;
}

void ItemText::setAlignment(TextAlignment alignment) {
	if (_alignment == alignment) {
		return;
	}
	_alignment = alignment;
	renderContent();
	update();
}

void ItemText::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
	const auto resized = isHandling()
		&& (event->button() == Qt::LeftButton);
	ItemBase::mouseReleaseEvent(event);
	if (resized) {
		bakeScale();
	}
}

void ItemText::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) {
	if ((event->button() != Qt::LeftButton)
		|| !contentRect().contains(event->pos())) {
		ItemBase::mouseDoubleClickEvent(event);
		return;
	}
	if (const auto s = static_cast<Scene*>(scene())) {
		s->startTextEditing(this);
	}
}

void ItemText::contextMenuEvent(QGraphicsSceneContextMenuEvent *event) {
	if (scene()) {
		scene()->clearSelection();
		setSelected(true);
	}

	_contextMenu = base::make_unique_q<Ui::PopupMenu>(
		nullptr,
		st::mediaviewPopupMenu);
	const auto add = [&](
			const QString &text,
			TextStyle style,
			const style::icon *icon) {
		const auto checked = (_textStyle == style);
		_contextMenu->addAction(
			text,
			[=] {
				setTextStyle(style);
				notifyPrefsUsed();
			},
			checked ? &st::mediaPlayerMenuCheck : icon);
	};
	add(
		tr::lng_photo_editor_text_style_plain(tr::now),
		TextStyle::Plain,
		&st::mediaMenuIconTextStylePlain);
	add(
		tr::lng_photo_editor_text_style_framed(tr::now),
		TextStyle::Framed,
		&st::mediaMenuIconTextStyleFramed);
	add(
		tr::lng_photo_editor_text_style_semi_transparent(tr::now),
		TextStyle::SemiTransparent,
		&st::mediaMenuIconTextStyleSemiTransparent);
	add(
		tr::lng_photo_editor_text_style_opaque(tr::now),
		TextStyle::Opaque,
		&st::mediaMenuIconTextStyleOpaque);

	auto fonts = std::make_unique<Ui::PopupMenu>(
		_contextMenu.get(),
		st::mediaviewPopupMenu);
	const auto addFont = [&](
			const QString &text,
			TextTypeface typeface) {
		const auto checked = (_typeface == typeface);
		fonts->addAction(
			text,
			[=] {
				setTypeface(typeface);
				notifyPrefsUsed();
			},
			checked ? &st::mediaPlayerMenuCheck : nullptr);
	};
	addFont(
		tr::lng_photo_editor_font_default(tr::now),
		TextTypeface::Default);
	addFont(
		tr::lng_photo_editor_font_italic(tr::now),
		TextTypeface::Italic);
	addFont(
		tr::lng_photo_editor_font_serif(tr::now),
		TextTypeface::Serif);
	addFont(
		tr::lng_photo_editor_font_condensed(tr::now),
		TextTypeface::Condensed);
	addFont(
		tr::lng_photo_editor_font_monospace(tr::now),
		TextTypeface::Monospace);
	_contextMenu->addAction(
		tr::lng_photo_editor_font(tr::now),
		std::move(fonts),
		&st::mediaMenuIconFont);

	auto align = base::make_unique_q<AlignAction>(
		_contextMenu->menu(),
		_contextMenu->st().menu,
		new QAction(tr::lng_photo_editor_align(tr::now), _contextMenu.get()),
		_alignment);
	const auto alignRaw = align.get();
	align->setActionTriggered([=] {
		const auto next = NextAlignment(_alignment);
		setAlignment(next);
		notifyPrefsUsed();
		alignRaw->cycle(next);
	});
	align->setPreventClose(true);
	_contextMenu->addAction(std::move(align));

	_contextMenu->addSeparator();

	_contextMenu->addAction(
		tr::lng_photo_editor_menu_duplicate(tr::now),
		[=] { actionDuplicate(); },
		&st::mediaMenuIconCopy);
	_contextMenu->addAction(
		tr::lng_photo_editor_menu_delete(tr::now),
		[=] { actionDelete(); },
		&st::mediaMenuIconDelete);

	_contextMenu->popup(event->screenPos());
}

void ItemText::actionFlip() {
}

void ItemText::performFlip() {
	update();
}

std::shared_ptr<ItemBase> ItemText::duplicate(ItemBase::Data data) const {
	return std::make_shared<ItemText>(
		_text,
		_color,
		_fontSize,
		_textStyle,
		_typeface,
		_alignment,
		_imageSize,
		std::move(data));
}

void ItemText::save(SaveState state) {
	ItemBase::save(state);
	auto &saved = (state == SaveState::Keep) ? _keepedState : _savedState;
	saved = {
		.text = _text,
		.color = _color,
		.fontSize = _fontSize,
		.textStyle = _textStyle,
		.typeface = _typeface,
		.alignment = _alignment,
	};
}

void ItemText::restore(SaveState state) {
	if (!hasState(state)) {
		return;
	}
	const auto &saved = (state == SaveState::Keep) ? _keepedState : _savedState;
	const auto changed = (_text != saved.text)
		|| (_color != saved.color)
		|| (_fontSize != saved.fontSize)
		|| (_textStyle != saved.textStyle)
		|| (_typeface != saved.typeface)
		|| (_alignment != saved.alignment);
	_text = saved.text;
	_color = saved.color;
	_fontSize = saved.fontSize;
	_textStyle = saved.textStyle;
	_typeface = saved.typeface;
	_alignment = saved.alignment;
	if (changed) {
		renderContent();
	}
	ItemBase::restore(state);
}

} // namespace Editor
