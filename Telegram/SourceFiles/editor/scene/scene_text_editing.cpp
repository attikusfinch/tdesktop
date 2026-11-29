/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/scene/scene_text_editing.h"

#include "editor/scene/scene_text_editing_rust.h"

#include "editor/scene/scene.h"
#include "editor/scene/scene_emoji_document.h"
#include "editor/scene/scene_item_text.h"
#include "lang/lang_keys.h"
#include "ui/painter.h"

#include "styles/style_editor.h"

#include <QApplication>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsTextItem>
#include <QGraphicsView>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

namespace Editor {
namespace {

using namespace TextEditingRust;

constexpr auto kPlaceholderOpacity = 0.38;

[[nodiscard]] QString PlaceholderText() {
	return tr::lng_photo_editor_text_placeholder(tr::now);
}

class TextEditProxy final : public QGraphicsTextItem {
public:
	using QGraphicsTextItem::QGraphicsTextItem;

	Fn<void()> onFinish;
	Fn<void()> onCancel;
	QPointer<QWidget> emojiPanel;

	void setStyleInfo(
			TextStyle style,
			const QColor &color,
			float64 fontSize) {
		prepareGeometryChange();
		_style = style;
		_color = color;
		_fontSize = fontSize;
		update();
	}

	void setStyleColor(const QColor &color) {
		_color = color;
		update();
	}

	void setStyleFontSize(float64 fontSize) {
		prepareGeometryChange();
		_fontSize = fontSize;
		update();
	}

	QRectF boundingRect() const override {
		const auto pad = float64(TextBackgroundPadding(_fontSize, _style));
		return QGraphicsTextItem::boundingRect().adjusted(
			-pad,
			-pad,
			pad,
			pad);
	}

	void paint(
			QPainter *painter,
			const QStyleOptionGraphicsItem *option,
			QWidget *widget) override {
		paintBackground(painter);
		if (document()->isEmpty()) {
			paintPlaceholder(painter);
		}
		QGraphicsTextItem::paint(painter, option, widget);
	}

protected:
	void keyPressEvent(QKeyEvent *event) override {
		if (event->key() == Qt::Key_Escape) {
			fire(onCancel);
			return;
		}
		QGraphicsTextItem::keyPressEvent(event);
	}

	void focusOutEvent(QFocusEvent *event) override;

	void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override {
		event->accept();
	}

private:
	void paintBackground(QPainter *painter) {
		const auto bg = TextBackgroundColor(_color, _style);
		if (bg.alpha() <= 0) {
			return;
		}
		auto lines = std::vector<TextBackgroundLine>();
		const auto doc = document();
		if (doc->isEmpty()) {
			const auto metrics = QFontMetrics(font());
			const auto width = float64(
				metrics.horizontalAdvance(PlaceholderText()));
			const auto total = std::max(textWidth(), width);
			const auto alignment = doc->defaultTextOption().alignment();
			const auto left = (alignment & Qt::AlignLeft)
				? 0.
				: (alignment & Qt::AlignRight)
				? (total - width)
				: (total - width) / 2.;
			lines.push_back({
				.left = left,
				.top = 0.,
				.right = left + width,
				.bottom = float64(metrics.height()),
			});
			const auto path = BuildTextBackgroundPath(
				std::move(lines),
				_fontSize);
			painter->save();
			PainterHighQualityEnabler hq(*painter);
			painter->setPen(Qt::NoPen);
			painter->setBrush(bg);
			painter->drawPath(path);
			painter->restore();
			return;
		}
		for (auto block = doc->begin()
			; block.isValid()
			; block = block.next()) {
			const auto layout = block.layout();
			if (!layout) {
				continue;
			}
			const auto origin = layout->position();
			for (auto i = 0; i < layout->lineCount(); ++i) {
				// naturalTextRect includes draw-time alignment shift.
				const auto rect = layout->lineAt(i).naturalTextRect();
				lines.push_back({
					.left = origin.x() + rect.left(),
					.top = origin.y() + rect.top(),
					.right = origin.x() + rect.right(),
					.bottom = origin.y() + rect.bottom(),
				});
			}
		}
		if (lines.empty()) {
			return;
		}
		const auto path = BuildTextBackgroundPath(
			std::move(lines),
			_fontSize);
		painter->save();
		PainterHighQualityEnabler hq(*painter);
		painter->setPen(Qt::NoPen);
		painter->setBrush(bg);
		painter->drawPath(path);
		painter->restore();
	}

	void paintPlaceholder(QPainter *painter) {
		auto color = defaultTextColor();
		color.setAlphaF(color.alphaF() * kPlaceholderOpacity);
		painter->save();
		painter->setPen(color);
		painter->setFont(font());
		const auto alignment = document()->defaultTextOption().alignment();
		painter->drawText(
			QRectF(
				0,
				0,
				textWidth(),
				float64(QFontMetrics(font()).height())),
			int(alignment | Qt::AlignTop),
			PlaceholderText());
		painter->restore();
	}

	void fire(Fn<void()> &callback) {
		if (!callback) {
			return;
		}
		const auto cb = std::exchange(callback, nullptr);
		onFinish = nullptr;
		onCancel = nullptr;
		crl::on_main(cb);
	}

	TextStyle _style = TextStyle::Plain;
	QColor _color;
	float64 _fontSize = 0.;
};

void TextEditProxy::focusOutEvent(QFocusEvent *event) {
	QGraphicsTextItem::focusOutEvent(event);
	if (!emojiPanel) {
		fire(onFinish);
		return;
	}
	crl::on_main(
		this,
		[=] {
			const auto focused
				= QApplication::focusWidget();
			const auto inPanel = focused
				&& emojiPanel
				&& emojiPanel->isAncestorOf(focused);
			if (tdesktop_editor_text_edit_focus_finish(
					hasFocus(),
					bool(onFinish),
					inPanel)) {
				const auto finish = onFinish;
				finish();
			}
		});
}

} // namespace

TextEditController::TextEditController(not_null<Scene*> scene)
: _scene(scene) {
}

not_null<QGraphicsScene*> TextEditController::graphicsScene() const {
	return _scene.get();
}

void TextEditController::setDefaults(
		const QColor &color,
		float64 fontSize,
		TextStyle style,
		TextTypeface typeface,
		TextAlignment alignment) {
	_defaultColor = color;
	_defaultFontSize = fontSize;
	_defaultStyle = style;
	_defaultTypeface = typeface;
	_defaultAlignment = alignment;
}

void TextEditController::applyPrefs(const TextPrefs &prefs) {
	_defaultStyle = prefs.style;
	_defaultTypeface = prefs.typeface;
	_defaultAlignment = prefs.alignment;
	if (tdesktop_editor_text_edit_use_size_ratio(prefs.sizeRatio)) {
		const auto rect = _scene->sceneRect();
		_defaultFontSize = tdesktop_editor_text_edit_prefs_font(
			prefs.sizeRatio,
			rect.width(),
			rect.height());
	}
}

void TextEditController::noteItemPrefs(not_null<ItemText*> item) {
	_defaultStyle = item->textStyle();
	_defaultTypeface = item->typeface();
	_defaultAlignment = item->alignment();
	_defaultFontSize = item->fontSize();
	firePrefs();
}

void TextEditController::firePrefs() {
	const auto rect = _scene->sceneRect();
	_prefsUsed.fire({
		.style = _defaultStyle,
		.typeface = _defaultTypeface,
		.alignment = _defaultAlignment,
		.sizeRatio = tdesktop_editor_text_edit_prefs_ratio(
			_defaultFontSize,
			rect.width(),
			rect.height()),
	});
}

void TextEditController::setColor(const QColor &color) {
	if (_edit.proxy) {
		_edit.color = color;
		_edit.proxy->setDefaultTextColor(EffectiveTextColor(
			color,
			_editStyle));
		static_cast<TextEditProxy*>(_edit.proxy.get())->setStyleColor(color);
	} else {
		_defaultColor = color;
	}
}

void TextEditController::setEmojiPanel(QWidget *panel) {
	_emojiPanel = panel;
}

void TextEditController::insertText(const QString &text) {
	const auto proxy = _edit.proxy.get();
	if (!proxy) {
		return;
	}
	auto cursor = proxy->textCursor();
	cursor.insertText(text);
	proxy->setTextCursor(cursor);
	if (!_scene->views().isEmpty()) {
		_scene->views().first()->setFocus();
	}
	proxy->setFocus();
}

bool TextEditController::editing() const {
	return _edit.proxy != nullptr;
}

bool TextEditController::proxyContains(const QPointF &scenePos) const {
	return _edit.proxy
		&& _edit.proxy->contains(_edit.proxy->mapFromScene(scenePos));
}

rpl::producer<QColor> TextEditController::colorRequests() const {
	return _colorRequests.events();
}

rpl::producer<bool> TextEditController::editStates() const {
	return _editStates.events();
}

rpl::producer<TextPrefs> TextEditController::prefsUsed() const {
	return _prefsUsed.events();
}

void TextEditController::setEditingState(bool editing, bool notify) {
	if (_editingState == editing) {
		return;
	}
	_editingState = editing;
	if (notify) {
		_editStates.fire_copy(editing);
	}
}

int TextEditController::sessionMaxTextWidth() const {
	const auto rect = _scene->sceneRect();
	return ComputeTextLayoutSpec(
		_edit.fontSize,
		rect.size().toSize(),
		_editStyle,
		_editTypeface).maxTextWidth;
}

int TextEditController::sessionMinTextWidth() const {
	const auto rect = _scene->sceneRect();
	const auto spec = ComputeTextLayoutSpec(
		_edit.fontSize,
		rect.size().toSize(),
		_editStyle,
		_editTypeface);
	return tdesktop_editor_text_edit_min_width(
		rect.width(),
		rect.height(),
		spec.padding,
		spec.maxTextWidth);
}

int TextEditController::sessionWrapWidth() const {
	return tdesktop_editor_text_edit_wrap_width(
		sessionMaxTextWidth(),
		_edit.maxWidthFloor);
}

void TextEditController::applyAutoShrink() {
	const auto proxy = _edit.proxy.get();
	if (!proxy) {
		return;
	}
	const auto rect = _scene->sceneRect();
	const auto minFontSize = tdesktop_editor_text_edit_min_shrink_font(
		rect.width(),
		rect.height());
	const auto doc = proxy->document();
	while (tdesktop_editor_text_edit_can_shrink(
			_edit.fontSize,
			minFontSize)) {
		const auto maxWidth = sessionWrapWidth();
		if (tdesktop_editor_text_edit_width_changed(
				doc->textWidth(),
				maxWidth)) {
			doc->setTextWidth(maxWidth);
		}
		if (tdesktop_editor_text_edit_fits_height(
				doc->size().height(),
				rect.width(),
				rect.height())) {
			break;
		}
		_edit.fontSize = tdesktop_editor_text_edit_shrink_font(
			_edit.fontSize,
			minFontSize);
		const auto spec = ComputeTextLayoutSpec(
			_edit.fontSize,
			rect.size().toSize(),
			_editStyle,
			_editTypeface);
		proxy->setFont(spec.font);
		static_cast<TextEditProxy*>(proxy)->setStyleFontSize(
			_edit.fontSize);
	}
}

int TextEditController::adjustProxyWidth(
		QGraphicsTextItem *proxy,
		QTextDocument *emojiDoc,
		bool flipped) {
	applyAutoShrink();
	const auto maxTextWidth = sessionWrapWidth();
	const auto minTextWidth = sessionMinTextWidth();
	if (tdesktop_editor_text_edit_width_changed(
			emojiDoc->textWidth(),
			maxTextWidth)) {
		emojiDoc->setTextWidth(maxTextWidth);
	}
	const auto ideal = emojiDoc->idealWidth();
	const auto empty = emojiDoc->isEmpty();
	const auto placeholder = empty
		? QFontMetrics(proxy->font()).horizontalAdvance(PlaceholderText())
		: 0;
	const auto width = tdesktop_editor_text_edit_proxy_width(
		ideal,
		empty,
		placeholder,
		minTextWidth,
		maxTextWidth);
	if (tdesktop_editor_text_edit_width_changed(proxy->textWidth(), width)) {
		proxy->setTextWidth(width);
	}
	if (flipped) {
		proxy->setTransform(
			QTransform().translate(width, 0).scale(-1, 1));
	}
	return width;
}

void TextEditController::setupProxy(
		QGraphicsTextItem *proxy,
		const QColor &color,
		const TextLayoutSpec &spec,
		TextAlignment alignment) {
	static_cast<TextEditProxy*>(proxy)->emojiPanel = _emojiPanel;
	proxy->setTextInteractionFlags(Qt::TextEditorInteraction);
	proxy->setDefaultTextColor(color);

	auto *emojiDoc = new EmojiDocument(proxy);
	emojiDoc->setDocumentMargin(0);
	proxy->setDocument(emojiDoc);
	proxy->setFont(spec.font);

	{
		auto option = emojiDoc->defaultTextOption();
		option.setAlignment((alignment == TextAlignment::Left)
			? Qt::AlignLeft
			: (alignment == TextAlignment::Right)
			? Qt::AlignRight
			: Qt::AlignCenter);
		option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
		emojiDoc->setDefaultTextOption(option);
	}
}

void TextEditController::createAtCenter(int rotation, bool flipped) {
	if (_edit.proxy) {
		finishEditing(true);
	}

	const auto generation = ++_generation;

	_scene->clearSelection();
	_scene->cancelDrawing();
	setEditingState(true);
	_editStyle = _defaultStyle;
	_editTypeface = _defaultTypeface;
	_editAlignment = _defaultAlignment;
	_edit.flipped = flipped;
	_edit.fontSize = _defaultFontSize;
	_edit.maxWidthFloor = 0;

	const auto sceneRect = _scene->sceneRect();
	const auto spec = ComputeTextLayoutSpec(
		_defaultFontSize,
		sceneRect.size().toSize(),
		_editStyle,
		_editTypeface);

	_edit.proxy.reset(new TextEditProxy());
	const auto proxy = _edit.proxy.get();
	setupProxy(
		proxy,
		EffectiveTextColor(_defaultColor, _editStyle),
		spec,
		_editAlignment);
	static_cast<TextEditProxy*>(proxy)->setStyleInfo(
		_editStyle,
		_defaultColor,
		_defaultFontSize);

	const auto emojiDoc = proxy->document();
	const auto sceneCenter = _scene->canvasRect().center();
	const auto adjustWidth = [=] {
		const auto width = adjustProxyWidth(proxy, emojiDoc, flipped);
		const auto anchor = QPointF(width / 2., 0.);
		proxy->setTransformOriginPoint(anchor);
		proxy->setPos(sceneCenter - anchor);
	};
	adjustWidth();
	proxy->setRotation(int(tdesktop_editor_text_edit_rotation(
		rotation,
		flipped)));

	QObject::connect(
		emojiDoc,
		&QTextDocument::contentsChange,
		[=](int position, int removed, int added) {
			if (!emojiDoc->availableRedoSteps()) {
				SanitizeRange(emojiDoc, position, position + added);
				ReplaceEmojiInRange(emojiDoc, position, position + added);
			}
			adjustWidth();
		});

	graphicsScene()->addItem(proxy);
	proxy->setZValue((*_scene->lastZ())++);
	proxy->setFocus();
	if (!_scene->views().isEmpty()) {
		_scene->views().first()->setFocus();
	}

	const auto raw = static_cast<TextEditProxy*>(proxy);
	raw->onFinish = crl::guard(_scene, [=] {
		if (tdesktop_editor_text_edit_current(generation, _generation)) {
			finishEditing(true);
		}
	});
	raw->onCancel = crl::guard(_scene, [=] {
		if (tdesktop_editor_text_edit_current(generation, _generation)) {
			finishEditing(false);
		}
	});

	_edit.item.reset();
	_colorRequests.fire_copy(_defaultColor);
}

void TextEditController::startEditing(ItemText *item) {
	if (_edit.proxy) {
		finishEditing(true);
	}
	if (!item) {
		return;
	}

	const auto generation = ++_generation;

	_scene->cancelDrawing();
	setEditingState(true);
	_editStyle = item->textStyle();
	_editTypeface = item->typeface();
	_editAlignment = item->alignment();
	_edit.flipped = item->flipped();
	_edit.fontSize = item->fontSize();

	const auto sceneRect = _scene->sceneRect();
	const auto spec = ComputeTextLayoutSpec(
		item->fontSize(),
		sceneRect.size().toSize(),
		item->textStyle(),
		item->typeface());

	_edit.proxy.reset(new TextEditProxy());
	const auto proxy = _edit.proxy.get();
	setupProxy(
		proxy,
		EffectiveTextColor(item->color(), item->textStyle()),
		spec,
		_editAlignment);
	static_cast<TextEditProxy*>(proxy)->setStyleInfo(
		item->textStyle(),
		item->color(),
		item->fontSize());

	proxy->setPlainText(item->text());
	ReplaceEmoji(proxy->document());

	const auto emojiDoc = proxy->document();
	emojiDoc->setTextWidth(-1);
	_edit.maxWidthFloor = tdesktop_editor_text_edit_width_floor(
		emojiDoc->idealWidth());
	const auto anchor = item->scenePos();
	const auto flipped = item->flipped();
	const auto adjustWidth = [=] {
		adjustProxyWidth(proxy, emojiDoc, flipped);
		const auto center = proxy->boundingRect().center();
		proxy->setTransformOriginPoint(center);
		proxy->setPos(anchor - center);
	};
	adjustWidth();

	QObject::connect(
		emojiDoc,
		&QTextDocument::contentsChange,
		[=](int position, int removed, int added) {
			if (!emojiDoc->availableRedoSteps()) {
				SanitizeRange(emojiDoc, position, position + added);
				ReplaceEmojiInRange(emojiDoc, position, position + added);
			}
			adjustWidth();
		});

	const auto scale = item->scale() * item->editScale();
	proxy->setRotation(tdesktop_editor_text_edit_rotation(
		item->rotation(),
		flipped));
	if (tdesktop_editor_text_edit_apply_scale(scale)) {
		proxy->setScale(scale);
	}

	graphicsScene()->addItem(proxy);
	proxy->setZValue((*_scene->lastZ())++);
	proxy->setFocus();

	auto cursor = proxy->textCursor();
	cursor.select(QTextCursor::Document);
	proxy->setTextCursor(cursor);

	item->setVisible(false);

	const auto raw = static_cast<TextEditProxy*>(proxy);
	raw->onFinish = crl::guard(_scene, [=] {
		if (!tdesktop_editor_text_edit_current(generation, _generation)
			|| !_edit.proxy) {
			return;
		}
		// Focus loss with cleared text cancels instead of removing.
		const auto empty = RecoverTextFromDocument(
			_edit.proxy->document()).trimmed().isEmpty();
		finishEditing(tdesktop_editor_text_edit_commit_on_focus_loss(empty));
	});
	raw->onCancel = crl::guard(_scene, [=] {
		if (tdesktop_editor_text_edit_current(generation, _generation)) {
			finishEditing(false);
		}
	});

	_edit.item = _scene->itemShared(item);
	_colorRequests.fire_copy(item->color());
}

void TextEditController::finishEditing(bool save, bool notify) {
	if (!_edit.proxy) {
		return;
	}

	const auto text = save
		? RecoverWrappedTextFromDocument(
			_edit.proxy->document()).trimmed()
		: QString();
	const auto proxyRect = _edit.proxy->boundingRect();
	const auto proxyCenter = _edit.proxy->mapToScene(proxyRect.center());
	const auto flipped = std::exchange(_edit.flipped, false);
	const auto proxyRotation = int(tdesktop_editor_text_edit_rotation(
		_edit.proxy->rotation(),
		flipped));
	const auto sessionFontSize = tdesktop_editor_text_edit_session_font(
		_edit.fontSize,
		_defaultFontSize);
	const auto lockedItem = _edit.item.lock();
	auto *existingItem = lockedItem
		? static_cast<ItemText*>(lockedItem.get())
		: (ItemText*)(nullptr);

	const auto raw = static_cast<TextEditProxy*>(_edit.proxy.get());
	raw->onFinish = nullptr;
	raw->onCancel = nullptr;
	graphicsScene()->removeItem(_edit.proxy.get());
	_edit.proxy = nullptr;
	_edit.item.reset();
	const auto stagedColor = base::take(_edit.color);
	setEditingState(false, notify);

	const auto defaultStyle = _defaultStyle;

	switch (tdesktop_editor_text_edit_finish_action(
			save,
			text.isEmpty(),
			existingItem != nullptr)) {
	case FinishAction::Update:
		if (stagedColor) {
			existingItem->setColor(*stagedColor);
		}
		existingItem->setFontSize(sessionFontSize);
		existingItem->setText(text);
		existingItem->setVisible(true);
		break;
	case FinishAction::Create: {
		const auto imageSize = _scene->sceneRect().size().toSize();
		const auto contentSize = ItemText::computeContentSize(
			text,
			sessionFontSize,
			imageSize,
			defaultStyle,
			_defaultTypeface);
		const auto zoom = tdesktop_editor_text_edit_zoom(
			_scene->currentZoom());
		const auto size = tdesktop_editor_text_edit_item_width(
			contentSize.width(),
			st::photoEditorItemHandleSize,
			zoom);
		auto data = ItemBase::Data{
			.initialZoom = zoom,
			.zPtr = _scene->lastZ(),
			.size = size,
			.x = int(proxyCenter.x()),
			.y = int(proxyCenter.y()),
			.flipped = flipped,
			.rotation = proxyRotation,
			.imageSize = imageSize,
		};
		auto item = std::make_shared<ItemText>(
			text,
			stagedColor.value_or(_defaultColor),
			sessionFontSize,
			defaultStyle,
			_defaultTypeface,
			_defaultAlignment,
			imageSize,
			std::move(data));
		_scene->addItem(item);
		firePrefs();
	} break;
	case FinishAction::Remove:
		_scene->removeItem(existingItem);
		break;
	case FinishAction::Restore:
		existingItem->setVisible(true);
		break;
	case FinishAction::None:
		break;
	}
}

} // namespace Editor
