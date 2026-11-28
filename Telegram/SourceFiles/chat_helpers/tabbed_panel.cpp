/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "chat_helpers/tabbed_panel.h"

#include "chat_helpers/tabbed_panel_bridge.h"

#include "base/options.h"
#include "chat_helpers/tabbed_selector.h"
#include "core/application.h"
#include "data/stickers/data_stickers.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "ui/image/image_prepare.h"
#include "ui/widgets/shadow.h"
#include "ui/ui_utility.h"
#include "window/window_session_controller.h"

#include "styles/style_chat_helpers.h"

namespace ChatHelpers {
namespace {

using namespace TabbedPanelBridge;

base::options::toggle TabbedPanelShowOnClick({
	.id = kOptionTabbedPanelShowOnClick,
	.name = "Show tabbed panel by click",
	.description = "Show Emoji / Stickers / GIFs panel only after a click.",
});

} // namespace

const char kOptionTabbedPanelShowOnClick[] = "tabbed-panel-show-on-click";

bool ShowPanelOnClick() {
	return TabbedPanelShowOnClick.value();
}

TabbedPanel::TabbedPanel(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	not_null<TabbedSelector*> selector)
: TabbedPanel(parent, {
	.regularWindow = controller,
	.nonOwnedSelector = selector,
}) {
}

TabbedPanel::TabbedPanel(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	object_ptr<TabbedSelector> selector)
: TabbedPanel(parent, {
	.regularWindow = controller,
	.ownedSelector = std::move(selector),
}) {
}

TabbedPanel::TabbedPanel(
	QWidget *parent,
	TabbedPanelDescriptor &&descriptor)
: RpWidget(parent)
, _regularWindow(descriptor.regularWindow)
, _ownedSelector(std::move(descriptor.ownedSelector))
, _selector(descriptor.nonOwnedSelector
	? descriptor.nonOwnedSelector
	: _ownedSelector.data())
, _heightRatio(st::emojiPanHeightRatio)
, _minContentHeight(st::emojiPanMinHeight)
, _maxContentHeight(st::emojiPanMaxHeight)
, _shadow(_selector->st().showAnimation.shadow) {
	Expects(_selector != nullptr);

	_selector->setParent(this);
	_selector->setRoundRadius(st::emojiPanRadius);
	_selector->setAfterShownCallback([=](SelectorTab tab) {
		if (_regularWindow) {
			_regularWindow->enableGifPauseReason(_selector->level());
		}
	});
	_selector->setBeforeHidingCallback([=](SelectorTab tab) {
		if (_regularWindow) {
			_regularWindow->disableGifPauseReason(_selector->level());
		}
	});
	_selector->showRequests(
	) | rpl::on_next([=] {
		showFromSelector();
	}, lifetime());

	resize(
		QRect(0, 0, st::emojiPanWidth, st::emojiPanMaxHeight).marginsAdded(
			innerPadding()).size());

	_contentMaxHeight = st::emojiPanMaxHeight;
	_contentHeight = _contentMaxHeight;

	_selector->resize(st::emojiPanWidth, _contentHeight);
	_selector->move(innerRect().topLeft());

	_hideTimer.setCallback([this] { hideByTimerOrLeave(); });

	_selector->checkForHide(
	) | rpl::on_next([=] {
		const auto delay = tdesktop_tabbed_panel_cursor_delay(
			rect().contains(mapFromGlobal(QCursor::pos())));
		if (delay != kSkipLeave) {
			_hideTimer.callOnce(delay);
		}
	}, lifetime());

	_selector->cancelled(
	) | rpl::on_next([=] {
		hideAnimated();
	}, lifetime());

	if (_regularWindow) {
		_regularWindow->session().data().stickers().gifWithCaptionSent(
		) | rpl::on_next([=] {
			hideAnimated();
		}, lifetime());
	}

	_selector->slideFinished(
	) | rpl::on_next([=] {
		InvokeQueued(this, [=] {
			if (_hideAfterSlide) {
				startOpacityAnimation(true);
			}
		});
	}, lifetime());

	macWindowDeactivateEvents(
	) | rpl::filter([=] {
		const auto hidden = isHidden();
		return tdesktop_tabbed_panel_can_hide(
			hidden, !hidden && preventAutoHide());
	}) | rpl::on_next([=] {
		hideAnimated();
	}, lifetime());

	setAttribute(Qt::WA_OpaquePaintEvent, false);

	hideChildren();
	hide();
}

not_null<TabbedSelector*> TabbedPanel::selector() const {
	return _selector;
}

void TabbedPanel::moveBottomRight(int bottom, int right) {
	const auto isNew = tdesktop_tabbed_panel_reposition(
		_bottom, _right, bottom, right);
	_bottom = bottom;
	_right = right;
	// If the panel is already shown, update the position.
	if (!isHidden() && isNew) {
		moveHorizontally();
	} else {
		updateContentHeight();
	}
}

void TabbedPanel::moveTopRight(int top, int right) {
	const auto isNew = tdesktop_tabbed_panel_reposition(
		_top, _right, top, right);
	_top = top;
	_right = right;
	// If the panel is already shown, update the position.
	if (!isHidden() && isNew) {
		moveHorizontally();
	} else {
		updateContentHeight();
	}
}

void TabbedPanel::setDesiredHeightValues(
		float64 ratio,
		int minHeight,
		int maxHeight) {
	_heightRatio = ratio;
	_minContentHeight = minHeight;
	_maxContentHeight = maxHeight;
	updateContentHeight();
}

void TabbedPanel::setShowAnimationOrigin(Ui::PanelAnimation::Origin origin) {
	_showAnimationOrigin = origin;
}

void TabbedPanel::setDropDown(bool dropDown) {
	selector()->setDropDown(dropDown);
	_dropDown = dropDown;
}

void TabbedPanel::updateContentHeight() {
	const auto padding = innerPadding();
	const auto margins = _selector->marginTop() + _selector->marginBottom();
	const auto geometry = tdesktop_tabbed_panel_geometry(
		_dropDown,
		_dropDown ? parentWidget()->height() : 0,
		_dropDown ? _top : _bottom,
		padding.top() + padding.bottom(),
		margins,
		_heightRatio,
		_minContentHeight,
		_maxContentHeight,
		_contentHeight);
	if (!geometry.resize) {
		move(x(), geometry.top);
		return;
	}

	_contentHeight = geometry.contentHeight;
	resize(QRect(0, 0, innerRect().width(), _contentHeight).marginsAdded(innerPadding()).size());
	move(x(), geometry.top);

	_selector->resize(innerRect().width(), _contentHeight);

	update();
}

void TabbedPanel::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);

	// This call can finish _a_show animation and destroy _showAnimation.
	auto opacityAnimating = _a_opacity.animating();

	auto showAnimating = _a_show.animating();
	if (_showAnimation && !showAnimating) {
		_showAnimation.reset();
		if (!opacityAnimating) {
			showChildren();
			_selector->afterShown();
		}
	}

	if (showAnimating) {
		Assert(_showAnimation != nullptr);
		if (auto opacity = _a_opacity.value(_hiding ? 0. : 1.)) {
			_showAnimation->paintFrame(p, 0, 0, width(), _a_show.value(1.), opacity);
		}
	} else if (opacityAnimating) {
		p.setOpacity(_a_opacity.value(_hiding ? 0. : 1.));
		p.drawPixmap(0, 0, _cache);
	} else if (_hiding || isHidden()) {
		hideFinished();
	} else {
		if (!_cache.isNull()) _cache = QPixmap();
		_shadow.paint(p, innerRect(), st::emojiPanRadius);
	}
}

void TabbedPanel::moveHorizontally() {
	const auto padding = innerPadding();
	const auto innerWidth = innerRect().width();
	const auto right = tdesktop_tabbed_panel_right(
		parentWidget()->width(), _right, innerWidth, padding.left(), padding.right());
	moveToRight(right, y());
	updateContentHeight();
}

void TabbedPanel::enterEventHook(QEnterEvent *e) {
	Core::App().registerLeaveSubscription(this);
	showAnimated();
}

bool TabbedPanel::preventAutoHide() const {
	return _selector->preventAutoHide();
}

void TabbedPanel::leaveEventHook(QEvent *e) {
	Core::App().unregisterLeaveSubscription(this);
	const auto blocked = preventAutoHide();
	const auto animating = !blocked
		&& (_a_show.animating() || _a_opacity.animating());
	const auto delay = tdesktop_tabbed_panel_leave_delay(
		blocked, animating, false, false);
	if (delay == kSkipLeave) {
		return;
	} else if (delay == kHideNow) {
		hideAnimated();
	} else {
		_hideTimer.callOnce(delay);
	}
	return RpWidget::leaveEventHook(e);
}

void TabbedPanel::otherEnter() {
	showAnimated();
}

void TabbedPanel::otherLeave() {
	const auto blocked = preventAutoHide();
	const auto animating = !blocked && _a_opacity.animating();
	// With animations disabled, allow cursor travel past emoji suggestions.
	const auto delay = tdesktop_tabbed_panel_leave_delay(
		blocked, animating, true, !blocked && !animating && anim::Disabled());
	if (delay == kHideNow) {
		hideByTimerOrLeave();
	} else if (delay != kSkipLeave) {
		_hideTimer.callOnce(delay);
	}
}

void TabbedPanel::hideFast() {
	if (isHidden()) return;

	if (_selector && !_selector->isHidden()) {
		_selector->beforeHiding();
	}
	_hideTimer.cancel();
	_hiding = false;
	_a_opacity.stop();
	hideFinished();
}

void TabbedPanel::opacityAnimationCallback() {
	update();
	const auto opacityAnimating = _a_opacity.animating();
	const auto hiding = _hiding;
	const auto showAnimating = !opacityAnimating && !hiding && _a_show.animating();
	switch (tdesktop_tabbed_panel_opacity(opacityAnimating, hiding, showAnimating)) {
	case Opacity::Hidden:
		_hiding = false;
		hideFinished();
		break;
	case Opacity::Shown:
		showChildren();
		_selector->afterShown();
		break;
	case Opacity::Pending:
		break;
	}
}

void TabbedPanel::hideByTimerOrLeave() {
	const auto hidden = isHidden();
	if (!tdesktop_tabbed_panel_can_hide(hidden, !hidden && preventAutoHide())) {
		return;
	}
	hideAnimated();
}

void TabbedPanel::prepareCacheFor(bool hiding) {
	if (_a_opacity.animating()) {
		_hiding = hiding;
		return;
	}

	auto showAnimation = base::take(_a_show);
	auto showAnimationData = base::take(_showAnimation);
	_hiding = false;
	showChildren();

	_cache = Ui::GrabWidget(this);

	_a_show = base::take(showAnimation);
	_showAnimation = base::take(showAnimationData);
	_hiding = hiding;
	if (_a_show.animating()) {
		hideChildren();
	}
}

void TabbedPanel::startOpacityAnimation(bool hiding) {
	if (_selector && !_selector->isHidden()) {
		_selector->beforeHiding();
	}
	prepareCacheFor(hiding);
	hideChildren();
	_a_opacity.start(
		[=] { opacityAnimationCallback(); },
		_hiding ? 1. : 0.,
		_hiding ? 0. : 1.,
		st::emojiPanDuration);
}

void TabbedPanel::startShowAnimation() {
	if (!_a_show.animating()) {
		const auto ratio = style::DevicePixelRatio();
		auto image = grabForAnimation();
		if (image.size() != size() * ratio) {
			// Rendering the selector can relayout the window and resize us.
			image = grabForAnimation();
		}

		const auto origin = _showAnimationOrigin.value_or(_dropDown
			? Ui::PanelAnimation::Origin::TopRight
			: Ui::PanelAnimation::Origin::BottomRight);
		_showAnimation = std::make_unique<Ui::PanelAnimation>(
			_selector->st().showAnimation,
			origin);
		const auto full = QRect(QPoint(), image.size() / ratio);
		const auto inner = full.marginsRemoved(st::emojiPanMargins);
		_showAnimation->setFinalImage(
			std::move(image),
			QRect(inner.topLeft() * ratio, inner.size() * ratio),
			st::emojiPanRadius);
		_showAnimation->setCornerMasks(Images::CornersMask(st::emojiPanRadius));
		_showAnimation->start();
	}
	hideChildren();
	_a_show.start([this] { update(); }, 0., 1., st::emojiPanShowDuration);
}

QImage TabbedPanel::grabForAnimation() {
	auto cache = base::take(_cache);
	auto opacityAnimation = base::take(_a_opacity);
	auto showAnimationData = base::take(_showAnimation);
	auto showAnimation = base::take(_a_show);

	showChildren();
	Ui::SendPendingMoveResizeEvents(this);

	auto result = QImage(
		size() * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(style::DevicePixelRatio());
	result.fill(Qt::transparent);
	if (_selector) {
		QPainter p(&result);
		Ui::RenderWidget(p, _selector, _selector->pos());
	}

	_a_show = base::take(showAnimation);
	_showAnimation = base::take(showAnimationData);
	_a_opacity = base::take(opacityAnimation);
	_cache = base::take(cache);

	return result;
}

void TabbedPanel::hideAnimated() {
	if (!tdesktop_tabbed_panel_can_hide(isHidden(), _hiding)) {
		return;
	}

	_hideTimer.cancel();
	if (_selector->isSliding()) {
		_hideAfterSlide = true;
	} else {
		startOpacityAnimation(true);
	}

	// There is no reason to worry about the message scheduling box
	// while it moves the user to the separate scheduled section.
	_shouldFinishHide = _selector->hasMenu();
}

void TabbedPanel::toggleAnimated() {
	if (tdesktop_tabbed_panel_toggle_show(isHidden(), _hiding, _hideAfterSlide)) {
		showAnimated();
	} else {
		hideAnimated();
	}
}

void TabbedPanel::hideFinished() {
	hide();
	_a_show.stop();
	_showAnimation.reset();
	_cache = QPixmap();
	_hiding = false;
	_shouldFinishHide = false;
	_selector->hideFinished();
}

void TabbedPanel::showAnimated() {
	_hideTimer.cancel();
	_hideAfterSlide = false;
	showStarted();
}

void TabbedPanel::showStarted() {
	switch (tdesktop_tabbed_panel_show(
			_shouldFinishHide, !_shouldFinishHide && isHidden(), _hiding)) {
	case Show::Open:
		_selector->showStarted();
		moveHorizontally();
		raise();
		show();
		startShowAnimation();
		break;
	case Show::Reverse:
		startOpacityAnimation(false);
		break;
	case Show::Skip:
		break;
	}
}

bool TabbedPanel::eventFilter(QObject *obj, QEvent *e) {
	const auto clickOnly = TabbedPanelShowOnClick.value();
	const auto type = clickOnly ? QEvent::None : e->type();
	switch (tdesktop_tabbed_panel_hover(
			clickOnly, type == QEvent::Enter, type == QEvent::Leave)) {
	case Hover::Enter: otherEnter(); break;
	case Hover::Leave: otherLeave(); break;
	case Hover::Ignore: break;
	}
	return false;
}

void TabbedPanel::showFromSelector() {
	if (isHidden()) {
		moveHorizontally();
		startShowAnimation();
		show();
	}
	showChildren();
	showAnimated();
}

style::margins TabbedPanel::innerPadding() const {
	return st::emojiPanMargins;
}

QRect TabbedPanel::innerRect() const {
	return rect().marginsRemoved(innerPadding());
}

bool TabbedPanel::overlaps(const QRect &globalRect) const {
	const auto hidden = isHidden();
	if (!tdesktop_tabbed_panel_can_hide(hidden, !hidden && !_cache.isNull())) {
		return false;
	}

	struct Rectangles {
		QRect test;
		QRect inner;
	};
	const auto rectangles = Rectangles{
		QRect(mapFromGlobal(globalRect.topLeft()), globalRect.size()),
		innerRect(),
	};
	return tdesktop_tabbed_panel_overlap(
		st::emojiPanRadius,
		&rectangles,
		[](const void *context, int horizontal, int vertical) {
			const auto &rects = *static_cast<const Rectangles*>(context);
			return rects.inner.marginsRemoved(
				QMargins(horizontal, vertical, horizontal, vertical)
			).contains(rects.test);
		});
}

TabbedPanel::~TabbedPanel() {
	hideFast();
	if (!_ownedSelector && _regularWindow) {
		_regularWindow->takeTabbedSelectorOwnershipFrom(this);
	}
}

} // namespace ChatHelpers
