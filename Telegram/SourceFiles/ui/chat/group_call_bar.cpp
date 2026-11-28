/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/group_call_bar.h"

#include "ui/chat/group_call_bar_bridge.h"

#include "base/unixtime.h"
#include "lang/lang_keys.h"
#include "styles/palette.h"
#include "ui/chat/group_call_userpics.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/shadow.h"
#include "ui/painter.h"

#include "styles/style_calls.h"
#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_info.h" // st::topBarArrowPadding, like TopBarWidget.
#include "styles/style_window.h" // st::columnMinimalWidthLeft

#include <QtGui/QtEvents>
#include <QtCore/QLocale>

namespace Ui {
namespace {

namespace Bridge = GroupCallBarBridge;

} // namespace

GroupCallScheduledLeft::GroupCallScheduledLeft(TimeId date)
: _date(date)
, _datePrecise(computePreciseDate())
, _timer([=] { update(); }) {
	update();
	base::unixtime::updates(
	) | rpl::on_next([=] {
		restart();
	}, _lifetime);
}

crl::time GroupCallScheduledLeft::computePreciseDate() const {
	const auto now = crl::now();
	return Bridge::tdesktop_group_call_precise_date(
		now,
		_date,
		base::unixtime::now());
}

void GroupCallScheduledLeft::setDate(TimeId date) {
	if (_date == date) {
		return;
	}
	_date = date;
	restart();
}

void GroupCallScheduledLeft::restart() {
	_datePrecise = computePreciseDate();
	_timer.cancel();
	update();
}

rpl::producer<QString> GroupCallScheduledLeft::text(Negative negative) const {
	return (negative == Negative::Show)
		? _text.value()
		: _textNonNegative.value();
}

rpl::producer<bool> GroupCallScheduledLeft::late() const {
	return _late.value();
}

void GroupCallScheduledLeft::update() {
	const auto now = crl::now();
	const auto duration = (_datePrecise - now);
	const auto countdown = Bridge::tdesktop_group_call_countdown(duration);
	const auto [days, hours, minutes, seconds, late] = countdown;
	_late = late;
	if (days) {
		_textNonNegative = tr::lng_days(tr::now, lt_count, days);
		_text = late
			? tr::lng_days(tr::now, lt_count, -days)
			: _textNonNegative.current();
	} else {
		_textNonNegative = (hours > 0)
			? (u"%1:%2:%3"_q
				.arg(hours, 2, 10, QChar('0'))
				.arg(minutes, 2, 10, QChar('0'))
				.arg(seconds, 2, 10, QChar('0')))
			: (u"%1:%2"_q
				.arg(minutes, 2, 10, QChar('0'))
				.arg(seconds, 2, 10, QChar('0')));
		_text = (late ? QString(QChar(0x2212)) : QString())
			+ _textNonNegative.current();
	}
	const auto delay = Bridge::tdesktop_group_call_next_tick(duration, days != 0);
	if (delay >= 0) {
		_timer.callOnce(delay);
	} else if (!_timer.isActive()) {
		_timer.callEach(1000);
	}
}

GroupCallBar::GroupCallBar(
	not_null<QWidget*> parent,
	rpl::producer<GroupCallBarContent> content,
	rpl::producer<bool> &&hideBlobs)
: _wrap(parent, object_ptr<RpWidget>(parent))
, _inner(_wrap.entity())
, _shadow(std::make_unique<PlainShadow>(_wrap.parentWidget()))
, _userpics(std::make_unique<GroupCallUserpics>(
		st::historyGroupCallUserpics,
		std::move(hideBlobs),
		[=] { updateUserpics(); })) {
	_wrap.hide(anim::type::instant);
	_shadow->hide();

	_wrap.entity()->paintRequest(
	) | rpl::on_next([=](QRect clip) {
		QPainter(_wrap.entity()).fillRect(clip, st::historyPinnedBg);
	}, lifetime());
	_wrap.setAttribute(Qt::WA_OpaquePaintEvent);

	auto copy = std::move(
		content
	) | rpl::start_spawning(_wrap.lifetime());

	rpl::duplicate(
		copy
	) | rpl::on_next([=](GroupCallBarContent &&content) {
		_content = content;
		_userpics->update(_content.users, !_wrap.isHidden());
		_inner->update();
		refreshScheduledProcess();
	}, lifetime());
	if (!_open && !_join) {
		refreshScheduledProcess();
	}

	std::move(
		copy
	) | rpl::map([=](const GroupCallBarContent &content) {
		return !content.shown;
	}) | rpl::on_next_done([=](bool hidden) {
		_shouldBeShown = !hidden;
		if (!_forceHidden) {
			_wrap.toggle(_shouldBeShown, anim::type::normal);
		}
	}, [=] {
		_forceHidden = true;
		_wrap.toggle(false, anim::type::normal);
	}, lifetime());

	setupInner();
}

GroupCallBar::~GroupCallBar() = default;

void GroupCallBar::refreshOpenBrush() {
	Expects(_open != nullptr);

	const auto width = _open->width();
	if (_openBrushForWidth == width) {
		return;
	}
	auto gradient = QLinearGradient(QPoint(width, 0), QPoint(0, 0));
	gradient.setStops(QGradientStops{
		{ 0.0, st::groupCallForceMutedBar1->c },
		{ .7, st::groupCallForceMutedBar2->c },
		{ 1.0, st::groupCallForceMutedBar3->c }
	});
	_openBrushOverride = QBrush(std::move(gradient));
	_openBrushForWidth = width;
	_open->setBrushOverride(_openBrushOverride);
}

void GroupCallBar::refreshScheduledProcess() {
	const auto date = _content.scheduleDate;
	switch (Bridge::tdesktop_group_call_schedule(date, !!_scheduledProcess)) {
	case Bridge::Schedule::ClearSchedule:
		_scheduledProcess = nullptr;
		_open = nullptr;
		_openBrushForWidth = 0;
		[[fallthrough]];
	case Bridge::Schedule::Join:
		if (!_join) {
			_join = std::make_unique<RoundButton>(
				_inner.get(),
				tr::lng_group_call_join(),
				st::groupCallTopBarJoin);
			setupRightButton(_join.get());
		}
		break;
	case Bridge::Schedule::CreateSchedule:
		_scheduledProcess = std::make_unique<GroupCallScheduledLeft>(date);
		_join = nullptr;
		_open = std::make_unique<RoundButton>(
			_inner.get(),
			_scheduledProcess->text(GroupCallScheduledLeft::Negative::Show),
			st::groupCallTopBarOpen);
		_open->setTextTransform(RoundButtonTextTransform::ToUpper);
		setupRightButton(_open.get());
		_open->widthValue(
		) | rpl::on_next([=] {
			refreshOpenBrush();
		}, _open->lifetime());
		break;
	case Bridge::Schedule::UpdateSchedule:
		_scheduledProcess->setDate(date);
		break;
	}
}

void GroupCallBar::setupInner() {
	_inner->resize(0, st::historyReplyHeight);
	_inner->paintRequest(
	) | rpl::on_next([=](QRect rect) {
		auto p = Painter(_inner);
		paint(p);
	}, _inner->lifetime());

	// Clicks.
	_inner->setCursor(style::cur_pointer);
	_inner->events(
	) | rpl::filter([=](not_null<QEvent*> event) {
		return (event->type() == QEvent::MouseButtonPress)
			&& (static_cast<QMouseEvent*>(event.get())->button()
				== Qt::LeftButton);
	}) | rpl::map([=] {
		return _inner->events(
		) | rpl::filter([=](not_null<QEvent*> event) {
			return (event->type() == QEvent::MouseButtonRelease);
		}) | rpl::take(1) | rpl::filter([=](not_null<QEvent*> event) {
			return _inner->rect().contains(
				static_cast<QMouseEvent*>(event.get())->pos());
		});
	}) | rpl::flatten_latest(
	) | rpl::to_empty | rpl::start_to_stream(_barClicks, _inner->lifetime());

	_wrap.geometryValue(
	) | rpl::on_next([=](QRect rect) {
		updateShadowGeometry(rect);
		updateControlsGeometry(rect);
	}, _inner->lifetime());
}

void GroupCallBar::setupRightButton(not_null<RoundButton*> button) {
	button->setFullRadius(true);
	rpl::combine(
		_inner->widthValue(),
		button->widthValue()
	) | rpl::on_next([=](int outerWidth, int buttonWidth) {
		// Skip shadow of the bar above.
		const auto position = Bridge::tdesktop_group_call_button(
			outerWidth,
			buttonWidth,
			st::columnMinimalWidthLeft,
			st::historyReplyHeight,
			st::lineWidth,
			button->height());
		if (position.centered) {
			button->moveToLeft(position.inset, position.top, outerWidth);
		} else {
			button->moveToRight(position.inset, position.top, outerWidth);
		}
	}, button->lifetime());

	button->clicks() | rpl::start_to_stream(_joinClicks, button->lifetime());

	// This button is created and replaced deeper in the tree than the bars
	// container watches, so it wouldn't be placed in the visual Tab order.
	RefreshVisualTabOrder(button);
}

void GroupCallBar::paint(Painter &p) {
	p.fillRect(_inner->rect(), st::historyComposeAreaBg);

	const auto narrow = Bridge::tdesktop_group_call_narrow(
		_inner->width(),
		st::columnMinimalWidthLeft);
	if (!narrow) {
		paintTitleAndStatus(p);
		paintUserpics(p);
	}
}

void GroupCallBar::paintTitleAndStatus(Painter &p) {
	const auto left = st::topBarArrowPadding.right();
	const auto titleTop = st::msgReplyPadding.top();
	const auto fontHeight = st::msgServiceNameFont->height;
	const auto width = _inner->width();
	const auto &font = st::defaultMessageBar.title.font;
	p.setPen(st::defaultMessageBar.textFg);
	p.setFont(font);

	const auto buttonX = _join ? _join->x() : _open->x();
	const auto titleWidth = font->width(_content.title);
	const auto geometry = Bridge::tdesktop_group_call_text(
		left,
		titleTop,
		fontHeight,
		buttonX,
		titleWidth);
	p.drawTextLeft(
		left,
		titleTop,
		width,
		(!_content.scheduleDate
			? (_content.livestream
				? tr::lng_group_call_title_channel
				: tr::lng_group_call_title)(tr::now)
			: _content.title.isEmpty()
			? (_content.livestream
				? tr::lng_group_call_scheduled_title_channel
				: tr::lng_group_call_scheduled_title)(tr::now)
			: geometry.elide
			? font->elided(_content.title, geometry.available)
			: _content.title));
	p.setPen(st::historyStatusFg);
	p.setFont(st::defaultMessageBar.text.font);
	const auto when = [&] {
		if (!_content.scheduleDate) {
			return QString();
		}
		const auto parsed = base::unixtime::parse(_content.scheduleDate);
		const auto date = parsed.date();
		const auto time = QLocale().toString(
			parsed.time(),
			QLocale::ShortFormat);
		const auto today = QDate::currentDate();
		if (date == today) {
			return tr::lng_group_call_starts_today(tr::now, lt_time, time);
		} else if (date == today.addDays(1)) {
			return tr::lng_group_call_starts_tomorrow(
				tr::now,
				lt_time,
				time);
		} else {
			return tr::lng_group_call_starts_date(
				tr::now,
				lt_date,
				langDayOfMonthFull(date),
				lt_time,
				time);
		}
	}();
	p.drawTextLeft(
		left,
		geometry.statusTop,
		width,
		(_content.scheduleDate
			? (_content.title.isEmpty()
				? tr::lng_group_call_starts_short
				: _content.livestream
				? tr::lng_group_call_starts_channel
				: tr::lng_group_call_starts)(tr::now, lt_when, when)
			: _content.count > 0
			? tr::lng_group_call_members(
				tr::now,
				lt_count_decimal,
				_content.count)
			: tr::lng_group_call_no_members(tr::now)));
}

void GroupCallBar::paintUserpics(Painter &p) {
	const auto size = st::historyGroupCallUserpics.size;
	// Skip shadow of the bar above.
	const auto top = Bridge::tdesktop_group_call_content_top(
		st::historyReplyHeight,
		st::lineWidth,
		size);
	_userpics->paint(p, _inner->width() / 2, top, size);
}

void GroupCallBar::updateControlsGeometry(QRect wrapGeometry) {
	const auto hidden = _wrap.isHidden() || !wrapGeometry.height();
	if (_shadow->isHidden() != hidden) {
		_shadow->setVisible(!hidden);
	}
}

void GroupCallBar::setShadowGeometryPostprocess(Fn<QRect(QRect)> postprocess) {
	_shadowGeometryPostprocess = std::move(postprocess);
	updateShadowGeometry(_wrap.geometry());
}

void GroupCallBar::updateShadowGeometry(QRect wrapGeometry) {
	const auto regular = QRect(
		wrapGeometry.x(),
		wrapGeometry.y() + wrapGeometry.height(),
		wrapGeometry.width(),
		st::lineWidth);
	_shadow->setGeometry(_shadowGeometryPostprocess
		? _shadowGeometryPostprocess(regular)
		: regular);
}

void GroupCallBar::updateUserpics() {
	const auto widget = _wrap.entity();
	const auto middle = widget->width() / 2;
	const auto width = _userpics->maxWidth();
	widget->update(
		(middle - width / 2),
		0,
		width,
		widget->height());
}

void GroupCallBar::show() {
	if (!_forceHidden) {
		return;
	}
	_forceHidden = false;
	if (_shouldBeShown) {
		_wrap.show(anim::type::instant);
		_shadow->show();
	}
}

void GroupCallBar::hide() {
	if (_forceHidden) {
		return;
	}
	_forceHidden = true;
	_wrap.hide(anim::type::instant);
	_shadow->hide();
}

void GroupCallBar::raise() {
	_wrap.raise();
	_shadow->raise();
}

void GroupCallBar::finishAnimating() {
	_wrap.finishAnimating();
}

void GroupCallBar::move(int x, int y) {
	_wrap.move(x, y);
}

void GroupCallBar::resizeToWidth(int width) {
	_wrap.entity()->resizeToWidth(width);
	_inner->resizeToWidth(width);
}

int GroupCallBar::height() const {
	return !_forceHidden
		? _wrap.height()
		: _shouldBeShown
		? st::historyReplyHeight
		: 0;
}

rpl::producer<int> GroupCallBar::heightValue() const {
	return _wrap.heightValue();
}

rpl::producer<> GroupCallBar::barClicks() const {
	return _barClicks.events();
}

rpl::producer<> GroupCallBar::joinClicks() const {
	using namespace rpl::mappers;
	return _joinClicks.events()
		| rpl::filter(_1 == Qt::LeftButton)
		| rpl::to_empty;
}

} // namespace Ui
