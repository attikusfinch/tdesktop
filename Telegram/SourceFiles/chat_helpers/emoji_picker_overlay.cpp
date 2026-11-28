/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "chat_helpers/emoji_picker_overlay.h"

#include "chat_helpers/emoji_keywords.h"
#include "chat_helpers/emoji_picker_overlay_bridge.h"
#include "chat_helpers/stickers_list_footer.h"
#include "core/application.h"
#include "lang/lang_keys.h"
#include "ui/controls/tabbed_search.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/scroll_area.h"
#include "ui/abstract_button.h"
#include "ui/emoji_config.h"
#include "ui/painter.h"

#include "styles/style_chat_helpers.h"
#include "styles/style_emoji_picker_overlay.h"

#include <QtCore/QEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>

namespace ChatHelpers {
namespace {

[[nodiscard]] std::vector<EmojiPtr> BuildAllEmojis() {
	using Section = Ui::Emoji::Section;
	auto result = std::vector<EmojiPtr>();
	for (auto i = int(Section::People); i <= int(Section::Symbols); ++i) {
		const auto section = Ui::Emoji::GetSection(Section(i));
		result.reserve(result.size() + section.size());
		for (const auto emoji : section) {
			result.push_back(emoji);
		}
	}
	return result;
}

[[nodiscard]] std::vector<EmojiPtr> DefaultRecentVector() {
	const auto src = Ui::Emoji::GetDefaultRecent();
	return std::vector<EmojiPtr>(src.begin(), src.end());
}

} // namespace

class EmojiPickerOverlay::Strip final : public Ui::RpWidget {
public:
	Strip(QWidget *parent, not_null<EmojiPickerOverlay*> owner);

	void refresh();

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	struct Cell {
		EmojiPtr emoji = nullptr;
		QRect rect;
	};

	[[nodiscard]] int cellAtPoint(QPoint p) const;
	void updateHover(int index);

	const not_null<EmojiPickerOverlay*> _owner;
	std::vector<Cell> _cells;
	EmojiOverlayCells _layout = {};
	int _hover = -1;
	int _pressed = -1;

};

class EmojiPickerOverlay::Grid final : public Ui::RpWidget {
public:
	Grid(QWidget *parent, not_null<EmojiPickerOverlay*> owner);

	void setEmojis(std::vector<EmojiPtr> emojis);
	int resizeGetHeight(int newWidth) override;
	void refresh();

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	struct Cell {
		EmojiPtr emoji = nullptr;
		QRect rect;
	};

	[[nodiscard]] int cellAtPoint(QPoint p) const;
	void relayoutCells();
	void updateHover(int index);

	const not_null<EmojiPickerOverlay*> _owner;
	std::vector<EmojiPtr> _emojis;
	std::vector<Cell> _cells;
	EmojiOverlayCells _layout = {};
	int _hover = -1;
	int _pressed = -1;

};

namespace {

void DrawEmojiCell(
		QPainter &p,
		const QRect &cell,
		EmojiPtr emoji,
		bool selected,
		bool hovered) {
	if (selected) {
		p.setPen(Qt::NoPen);
		p.setBrush(st::stickersEmojiPickerSelectedBg);
		p.drawEllipse(cell);
	} else if (hovered) {
		p.setPen(Qt::NoPen);
		p.setBrush(anim::with_alpha(st::windowSubTextFg->c, 0.12));
		p.drawEllipse(cell);
	}
	if (!emoji) {
		return;
	}
	const auto esize = Ui::Emoji::GetSizeLarge();
	const auto dpr = style::DevicePixelRatio();
	const auto pixelSize = esize / dpr;
	const auto drawSize = std::min(
		pixelSize,
		st::stickersEmojiPickerItemSize - 4);
	const auto x = cell.x() + (cell.width() - drawSize) / 2;
	const auto y = cell.y() + (cell.height() - drawSize) / 2;
	if (drawSize == pixelSize) {
		Ui::Emoji::Draw(p, emoji, esize, x, y);
	} else {
		const auto target = QRect(x, y, drawSize, drawSize);
		auto buffer = QImage(
			QSize(pixelSize, pixelSize) * dpr,
			QImage::Format_ARGB32_Premultiplied);
		buffer.fill(Qt::transparent);
		buffer.setDevicePixelRatio(dpr);
		{
			auto q = QPainter(&buffer);
			Ui::Emoji::Draw(q, emoji, esize, 0, 0);
		}
		p.drawImage(target, buffer);
	}
}

} // namespace

EmojiPickerOverlay::Strip::Strip(
	QWidget *parent,
	not_null<EmojiPickerOverlay*> owner)
: RpWidget(parent)
, _owner(owner) {
	setMouseTracking(true);
}

void EmojiPickerOverlay::Strip::refresh() {
	const auto &sel = _owner->_selectedList;
	const auto &recent = _owner->_recent;
	_layout = td_emoji_overlay_cells(
		width(),
		height(),
		st::stickersEmojiPickerItemSize,
		st::stickersEmojiPickerItemSkip,
		true);
	_cells.clear();
	if (!_layout.columns) {
		update();
		return;
	}

	auto order = std::vector<EmojiPtr>(std::min(
		std::size_t(_layout.columns),
		sel.size() + recent.size()));
	const auto count = td_emoji_overlay_strip_order(
		sel.data(),
		sel.size(),
		recent.data(),
		recent.size(),
		order.data(),
		order.size());
	_cells.reserve(count);
	for (auto i = 0; i != int(count); ++i) {
		const auto point = td_emoji_overlay_cell_origin(_layout, i);
		const auto item = _layout.item;
		_cells.push_back({ order[i], QRect(point.x, point.y, item, item) });
	}
	_hover = -1;
	_pressed = -1;
	update();
}

int EmojiPickerOverlay::Strip::cellAtPoint(QPoint p) const {
	return td_emoji_overlay_hit(_layout, int(_cells.size()), p.x(), p.y());
}

void EmojiPickerOverlay::Strip::updateHover(int index) {
	if (_hover == index) {
		return;
	}
	_hover = index;
	update();
}

void EmojiPickerOverlay::Strip::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	for (auto i = 0; i != int(_cells.size()); ++i) {
		const auto &cell = _cells[i];
		const auto selected = _owner->_selectedList.end()
			!= std::find(
				_owner->_selectedList.begin(),
				_owner->_selectedList.end(),
				cell.emoji);
		DrawEmojiCell(p, cell.rect, cell.emoji, selected, i == _hover);
	}
}

void EmojiPickerOverlay::Strip::mouseMoveEvent(QMouseEvent *e) {
	updateHover(cellAtPoint(e->pos()));
}

void EmojiPickerOverlay::Strip::mousePressEvent(QMouseEvent *e) {
	_pressed = cellAtPoint(e->pos());
}

void EmojiPickerOverlay::Strip::mouseReleaseEvent(QMouseEvent *e) {
	const auto released = cellAtPoint(e->pos());
	const auto index = _pressed;
	_pressed = -1;
	if (td_emoji_overlay_activate(index, released, int(_cells.size()))) {
		_owner->toggleEmoji(_cells[index].emoji, false);
	}
}

void EmojiPickerOverlay::Strip::leaveEventHook(QEvent *e) {
	updateHover(-1);
}

EmojiPickerOverlay::Grid::Grid(
	QWidget *parent,
	not_null<EmojiPickerOverlay*> owner)
: RpWidget(parent)
, _owner(owner) {
	setMouseTracking(true);
}

void EmojiPickerOverlay::Grid::setEmojis(std::vector<EmojiPtr> emojis) {
	_emojis = std::move(emojis);
	relayoutCells();
}

int EmojiPickerOverlay::Grid::resizeGetHeight(int newWidth) {
	resize(newWidth, 0);
	relayoutCells();
	return height();
}

void EmojiPickerOverlay::Grid::refresh() {
	update();
}

void EmojiPickerOverlay::Grid::relayoutCells() {
	const auto w = width();
	_layout = td_emoji_overlay_cells(
		w,
		0,
		st::stickersEmojiPickerItemSize,
		st::stickersEmojiPickerItemSkip,
		false);
	_cells.clear();
	_cells.reserve(_emojis.size());
	for (auto i = 0; i != int(_emojis.size()); ++i) {
		const auto point = td_emoji_overlay_cell_origin(_layout, i);
		const auto item = _layout.item;
		_cells.push_back({ _emojis[i], QRect(point.x, point.y, item, item) });
	}
	resize(w, td_emoji_overlay_grid_height(_layout, int(_cells.size())));
	_hover = -1;
	_pressed = -1;
	update();
}

int EmojiPickerOverlay::Grid::cellAtPoint(QPoint p) const {
	return td_emoji_overlay_hit(_layout, int(_cells.size()), p.x(), p.y());
}

void EmojiPickerOverlay::Grid::updateHover(int index) {
	if (_hover == index) {
		return;
	}
	_hover = index;
	update();
}

void EmojiPickerOverlay::Grid::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto clip = e->rect();
	for (auto i = 0; i != int(_cells.size()); ++i) {
		const auto &cell = _cells[i];
		if (!cell.rect.intersects(clip)) {
			continue;
		}
		const auto selected = _owner->_selectedList.end()
			!= std::find(
				_owner->_selectedList.begin(),
				_owner->_selectedList.end(),
				cell.emoji);
		DrawEmojiCell(p, cell.rect, cell.emoji, selected, i == _hover);
	}
}

void EmojiPickerOverlay::Grid::mouseMoveEvent(QMouseEvent *e) {
	updateHover(cellAtPoint(e->pos()));
}

void EmojiPickerOverlay::Grid::mousePressEvent(QMouseEvent *e) {
	_pressed = cellAtPoint(e->pos());
}

void EmojiPickerOverlay::Grid::mouseReleaseEvent(QMouseEvent *e) {
	const auto released = cellAtPoint(e->pos());
	const auto index = _pressed;
	_pressed = -1;
	if (td_emoji_overlay_activate(index, released, int(_cells.size()))) {
		_owner->toggleEmoji(_cells[index].emoji, true);
	}
}

void EmojiPickerOverlay::Grid::leaveEventHook(QEvent *e) {
	updateHover(-1);
}

namespace {

[[nodiscard]] EmojiOverlayHeights ComputeHeights(
		int aboutHeight,
		QMargins shadow,
		int tail) {
	const auto &pad = st::stickersEmojiPickerPadding;
	return td_emoji_overlay_heights(
		aboutHeight,
		st::stickersEmojiPickerStripHeight,
		pad.top(),
		pad.bottom(),
		st::stickersEmojiPickerExpandedHeight,
		shadow.top(),
		shadow.bottom(),
		tail);
}

} // namespace

EmojiPickerOverlay::Metrics EmojiPickerOverlay::EstimateMetrics(
		const QString &aboutText) {
	const auto tailHeight = st::stickersEmojiPickerStripBubble.height();
	const auto shadowExtent = Ui::BoxShadow::ExtendFor(
		st::stickersEmojiPickerBoxShadow);
	auto about = Ui::FlatLabel(
		nullptr,
		aboutText,
		st::stickersEmojiPickerAbout);
	const auto heights = ComputeHeights(about.height(), shadowExtent, tailHeight);
	return {
		.shadowExtent = shadowExtent,
		.tailHeight = tailHeight,
		.collapsedHeight = heights.collapsed,
		.expandedHeight = heights.expanded,
		.totalCollapsedHeight = heights.totalCollapsed,
		.totalExpandedHeight = heights.totalExpanded,
	};
}

EmojiPickerOverlay::EmojiPickerOverlay(
	QWidget *parent,
	EmojiPickerOverlayDescriptor descriptor)
: RpWidget(parent)
, _aboutText(std::move(descriptor.aboutText))
, _recent(descriptor.recent.empty()
	? DefaultRecentVector()
	: std::move(descriptor.recent))
, _maxSelected(descriptor.maxSelected)
, _allowExpand(descriptor.allowExpand)
, _selectedList(std::move(descriptor.initialSelected))
, _shadow(st::stickersEmojiPickerBoxShadow) {
	_allForGrid = BuildAllEmojis();

	_about = std::make_unique<Ui::FlatLabel>(
		this,
		_aboutText,
		st::stickersEmojiPickerAbout);

	_strip = Ui::CreateChild<Strip>(this, this);

	if (_allowExpand) {
		_expandButton = Ui::CreateChild<Ui::AbstractButton>(this);
		_expandButton->resize(
			st::stickersEmojiPickerExpandSize,
			st::stickersEmojiPickerExpandSize);
		_expandButton->setClickedCallback([=] {
			setExpanded(!_expanded.current());
		});
		_expandButton->paintRequest(
		) | rpl::on_next([=](const QRect &clip) {
			auto p = QPainter(_expandButton);
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(st::stickersEmojiPickerExpandBg);
			p.drawEllipse(_expandButton->rect());
			const auto &icon = _expanded.current()
				? st::stickersEmojiPickerCollapseIcon
				: st::stickersEmojiPickerExpandIcon;
			const auto x = (_expandButton->width() - icon.width()) / 2;
			const auto y = (_expandButton->height() - icon.height()) / 2;
			icon.paint(p, x, y, _expandButton->width());
		}, _expandButton->lifetime());

		_scroll = std::make_unique<Ui::ScrollArea>(
			this,
			st::stickersEmojiPickerScroll);
		_scroll->setFrameStyle(QFrame::NoFrame);
		_scroll->hide();
		const auto gridPtr = _scroll->setOwnedWidget(
			object_ptr<Grid>(_scroll.get(), this));
		_grid = gridPtr.data();
		_grid->setEmojis(_allForGrid);

		setupSearch();
	}

	_selectedVar = _selectedList;
	resize(width(), totalExpandedHeight());
}

QMargins EmojiPickerOverlay::shadowExtent() const {
	return _shadow.extend();
}

int EmojiPickerOverlay::totalCollapsedHeight() const {
	const auto ext = _shadow.extend();
	return ComputeHeights(
		_about ? _about->height() : 0, ext, tailHeight()).totalCollapsed;
}

int EmojiPickerOverlay::totalExpandedHeight() const {
	const auto ext = _shadow.extend();
	return ComputeHeights(
		_about ? _about->height() : 0, ext, tailHeight()).totalExpanded;
}

QRect EmojiPickerOverlay::bubbleRect() const {
	const auto ext = _shadow.extend();
	const auto rect = td_emoji_overlay_bubble(
		width(), height(),
		ext.left(), ext.top(), ext.right(), ext.bottom(),
		tailHeight());
	return QRect(rect.x, rect.y, rect.width, rect.height);
}

QRect EmojiPickerOverlay::bubbleShownRect() const {
	const auto r = bubbleRect();
	return QRect(r.x(), r.y(), r.width(), currentShownHeight());
}

EmojiPickerOverlay::~EmojiPickerOverlay() = default;

const std::vector<EmojiPtr> &EmojiPickerOverlay::selected() const {
	return _selectedList;
}

rpl::producer<std::vector<EmojiPtr>>
EmojiPickerOverlay::selectedValue() const {
	return _selectedVar.value();
}

void EmojiPickerOverlay::setupSearch() {
	_search = Ui::CreateChild<Ui::SearchWithGroups>(
		this,
		Ui::SearchDescriptor{
			.st = st::defaultTabbedSearch,
			.groups = rpl::single(std::vector<Ui::EmojiGroup>()),
		});
	_search->hide();

	_notFound = Ui::CreateChild<Ui::FlatLabel>(
		this,
		tr::lng_emoji_nothing_found(tr::now),
		st::stickersEmojiPickerAbout);
	_notFound->hide();

	_search->queryValue(
	) | rpl::on_next([=](std::vector<QString> query) {
		applySearchQuery(std::move(query));
	}, _search->lifetime());

	Core::App().emojiKeywords().refreshed(
	) | rpl::on_next([=] {
		if (!_query.empty()) {
			refreshGridEmojis();
		}
	}, lifetime());
}

void EmojiPickerOverlay::applySearchQuery(std::vector<QString> query) {
	if (_query == query) {
		return;
	}
	_query = std::move(query);
	refreshGridEmojis();
}

void EmojiPickerOverlay::refreshGridEmojis() {
	if (!_grid) {
		return;
	}
	auto found = base::flat_set<EmojiPtr>();
	auto list = _query.empty()
		? _allForGrid
		: SearchEmoji(_query, found);
	_nothingFound = list.empty() && !_query.empty();
	_grid->setEmojis(std::move(list));
	if (_scroll) {
		_scroll->scrollToY(0);
	}
	relayout();
}

void EmojiPickerOverlay::setExpanded(bool expanded) {
	if (!td_emoji_overlay_change_expansion(
		_allowExpand, _expanded.current(), expanded)) {
		return;
	}
	startExpandAnimation(expanded);
	_expanded = expanded;
	if (_expandButton) {
		_expandButton->update();
	}
	if (_search && !expanded) {
		_search->cancel();
		_search->returnFocus();
	}
}

void EmojiPickerOverlay::startExpandAnimation(bool expanded) {
	const auto from = _expandAnim.value(expanded ? 0. : 1.);
	const auto to = expanded ? 1. : 0.;
	_expandAnim.start(
		[=] { applyExpandProgress(); },
		from,
		to,
		st::slideWrapDuration,
		anim::easeOutCirc);
	applyExpandProgress();
}

float64 EmojiPickerOverlay::currentExpandValue() const {
	return _expandAnim.value(_expanded.current() ? 1. : 0.);
}

int EmojiPickerOverlay::currentShownHeight() const {
	const auto progress = currentExpandValue();
	return anim::interpolate(
		collapsedHeight(),
		expandedHeight(),
		progress);
}

void EmojiPickerOverlay::applyExpandProgress() {
	if (_scroll) {
		const auto progress = currentExpandValue();
		_scroll->setVisible(progress > 0.);
	}
	relayout();
	update();
}

bool EmojiPickerOverlay::expanded() const {
	return _expanded.current();
}

rpl::producer<bool> EmojiPickerOverlay::expandedValue() const {
	return _expanded.value();
}

int EmojiPickerOverlay::collapsedHeight() const {
	return ComputeHeights(_about ? _about->height() : 0, {}, 0).collapsed;
}

int EmojiPickerOverlay::expandedHeight() const {
	return ComputeHeights(_about ? _about->height() : 0, {}, 0).expanded;
}

void EmojiPickerOverlay::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto progress = currentExpandValue();
	const auto shown = bubbleShownRect();
	const auto radius = st::stickersEmojiPickerExpandedRadius;

	_shadow.paint(p, shown, radius);
	p.setPen(Qt::NoPen);
	p.setBrush(st::stickersEmojiPickerBg);
	p.drawRoundedRect(shown, radius, radius);

	if (progress < 1.) {
		paintTailBubble(p, shown, 1. - progress);
	}
}

void EmojiPickerOverlay::paintTailBubble(
		QPainter &p,
		const QRect &bubble,
		float64 opacity) {
	const auto &icon = st::stickersEmojiPickerStripBubble;
	const auto offsetRight = st::stickersEmojiPickerStripBubbleRight;
	const auto x = bubble.right() + 1 - offsetRight - icon.width();
	const auto y = bubble.bottom() + 1;
	if (opacity >= 1.) {
		icon.paint(p, x, y, width());
	} else {
		p.save();
		p.setOpacity(opacity);
		icon.paint(p, x, y, width());
		p.restore();
	}
}

void EmojiPickerOverlay::resizeEvent(QResizeEvent *e) {
	relayout();
}

void EmojiPickerOverlay::mousePressEvent(QMouseEvent *e) {
	if (!bubbleShownRect().contains(e->pos())) {
		e->ignore();
	}
}

void EmojiPickerOverlay::keyPressEvent(QKeyEvent *e) {
	switch (td_emoji_overlay_escape(
		e->key() == Qt::Key_Escape,
		_expanded.current(),
		!_query.empty())) {
	case EmojiOverlayEscape::Forward:
		RpWidget::keyPressEvent(e);
		return;
	case EmojiOverlayEscape::ClearSearch:
		_search->cancel();
		break;
	case EmojiOverlayEscape::Collapse:
		setExpanded(false);
		break;
	}
	e->accept();
}

int EmojiPickerOverlay::tailHeight() const {
	return st::stickersEmojiPickerStripBubble.height();
}

void EmojiPickerOverlay::relayout() {
	const auto &pad = st::stickersEmojiPickerPadding;
	const auto bubble = bubbleRect();
	const auto bubbleShown = currentShownHeight();
	const auto contentLeft = bubble.left() + pad.left();
	const auto contentWidth = bubble.width() - pad.left() - pad.right();
	const auto aboutTop = bubble.top() + pad.top();
	if (_about) {
		_about->resizeToWidth(contentWidth);
		_about->moveToLeft(contentLeft, aboutTop);
	}
	const auto stripTop = _about ? (_about->y() + _about->height()) : aboutTop;
	const auto stripH = st::stickersEmojiPickerStripHeight;
	const auto layout = td_emoji_overlay_layout(
		contentLeft,
		contentWidth,
		stripTop,
		stripH,
		_expandButton ? _expandButton->width() : 0,
		_expandButton ? st::stickersEmojiPickerItemSkip : 0,
		_search ? st::defaultTabbedSearch.height : 0,
		_search ? st::stickersEmojiPickerSearchSkip : 0,
		bubble.top() + bubbleShown,
		pad.right(),
		pad.bottom());

	_strip->setGeometry(contentLeft, stripTop, layout.stripWidth, stripH);
	_strip->refresh();

	if (_expandButton) {
		_expandButton->moveToLeft(layout.buttonX, layout.buttonY);
	}

	if (_search) {
		_search->resizeToWidth(contentWidth);
		_search->moveToLeft(contentLeft, layout.searchTop);
		if (_search->isHidden() == layout.searchFits) {
			_search->setVisible(layout.searchFits);
			if (layout.searchFits && _expanded.current()) {
				_search->stealFocus();
			}
		}
	}

	if (_scroll) {
		_scroll->setGeometry(
			contentLeft,
			layout.scrollTop,
			layout.scrollWidth,
			layout.scrollHeight);
		if (_grid) {
			_grid->resizeGetHeight(contentWidth);
		}
		if (_notFound) {
			_notFound->setVisible(_nothingFound && (layout.scrollHeight > 0));
			_notFound->resizeToWidth(contentWidth);
			_notFound->moveToLeft(
				contentLeft,
				td_emoji_overlay_empty_label_top(
					layout.scrollTop,
					layout.scrollHeight,
					_notFound->height()));
		}
	}
}

void EmojiPickerOverlay::toggleEmoji(EmojiPtr emoji, bool fromGrid) {
	const auto index = td_emoji_overlay_selection(
		_selectedList.data(), _selectedList.size(), emoji, _maxSelected);
	if (index == kEmojiOverlayReject) {
		return;
	} else if (index == kEmojiOverlayAppend) {
		_selectedList.push_back(emoji);
	} else {
		_selectedList.erase(_selectedList.begin() + index);
	}
	notifySelectionChanged();
	if (td_emoji_overlay_collapse_after_pick(fromGrid, !_query.empty())) {
		setExpanded(false);
	}
}

void EmojiPickerOverlay::notifySelectionChanged() {
	_selectedVar = _selectedList;
	if (_strip) {
		_strip->refresh();
	}
	if (_grid) {
		_grid->refresh();
	}
}

} // namespace ChatHelpers
