/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/player/media_player_button.h"

#include "media/player/media_player_button_rust.h"

#include "media/media_common.h"
#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"

#include "styles/style_media_player.h"
#include "styles/style_media_view.h"

#include <QtGui/QPainterPathStroker>

namespace Media::Player {
namespace {

[[nodiscard]] QString SpeedText(float64 speed) {
	return QString::number(base::SafeRound(speed * 10) / 10.) + 'X';
}

void AddQuad(
		QPainterPath &path,
		const ButtonGeometry::Polygon &polygon,
		float64 radius) {
	const auto &points = polygon.points;
	const auto count = polygon.count;
	auto skeleton = QPainterPath();
	skeleton.moveTo(points[0].x, points[0].y);
	for (auto i = uint32(1); i != count; ++i) {
		skeleton.lineTo(points[i].x, points[i].y);
	}
	if (count > 2) {
		skeleton.closeSubpath();
	}
	auto stroker = QPainterPathStroker();
	stroker.setWidth(radius * 2.);
	stroker.setJoinStyle(Qt::RoundJoin);
	stroker.setCapStyle(Qt::RoundCap);
	path.addPath(stroker.createStroke(skeleton));
	path.addPath(skeleton);
}

void PaintShape(
		QPainter &p,
		const ButtonGeometry::Frame &shape,
		const QBrush &brush) {
	auto path = QPainterPath();
	AddQuad(path, shape.left, shape.radius);
	AddQuad(path, shape.right, shape.radius);
	path.setFillRule(Qt::WindingFill);
	p.fillPath(path, brush);
}

} // namespace

PlayButtonLayout::PlayButtonLayout(
	const style::MediaPlayerPlayIcon &st,
	Fn<void()> callback)
: _st(st)
, _callback(std::move(callback)) {
}

void PlayButtonLayout::setState(State state) {
	if (_nextState == state) {
		return;
	}
	_nextState = state;
	const auto animating = _transformProgress.animating();
	const auto transition = ButtonGeometry::tdesktop_player_button_transition(
		animating,
		_state,
		_oldState,
		_nextState,
		_transformBackward);
	switch (transition.action) {
	case ButtonGeometry::Action::Stay:
	case ButtonGeometry::Action::Start:
		_oldState = _state;
		_state = _nextState;
		_transformBackward = false;
		if (transition.action == ButtonGeometry::Action::Start) {
			startTransform(transition.from, transition.to);
			if (_callback) _callback();
		}
		break;
	case ButtonGeometry::Action::Reverse:
		std::swap(_oldState, _state);
		startTransform(transition.from, transition.to);
		_transformBackward = !_transformBackward;
		break;
	case ButtonGeometry::Action::Queue:
		break;
	}
}

void PlayButtonLayout::finishTransform() {
	_transformProgress.stop();
	_transformBackward = false;
	if (_callback) _callback();
}

void PlayButtonLayout::paint(QPainter &p, const QBrush &brush) {
	const auto spec = [&](State state) {
		switch (state) {
		case State::Play:
			return ButtonGeometry::ShapeSpec{
				style::ConvertScaleExact(_st.playRadius),
				_st.playPosition.x(),
				_st.playPosition.y(),
				_st.playSize.width(),
				_st.playSize.height(),
				0,
				state,
			};
		case State::Pause:
			return ButtonGeometry::ShapeSpec{
				style::ConvertScaleExact(_st.pauseRadius),
				_st.pausePosition.x(),
				_st.pausePosition.y(),
				_st.pauseSize.width(),
				_st.pauseSize.height(),
				_st.pauseBarWidth,
				state,
			};
		case State::Cancel:
			return ButtonGeometry::ShapeSpec{
				style::ConvertScaleExact(_st.cancelRadius),
				_st.cancelPosition.x(),
				_st.cancelPosition.y(),
				_st.cancelSize.width(),
				_st.cancelSize.height(),
				0,
				state,
			};
		}
		Unexpected("State in Media::Player::PlayButtonLayout.");
	};
	const auto progress = _transformProgress.value(1.);
	const auto animating = _transformProgress.animating();
	const auto to = spec(_state);
	const auto from = animating ? spec(_oldState) : to;
	const auto current = ButtonGeometry::tdesktop_player_button_frame(
		from,
		to,
		animating,
		progress,
		_transformBackward);

	PainterHighQualityEnabler hq(p);
	PaintShape(p, current, brush);
}

void PlayButtonLayout::animationCallback() {
	if (!_transformProgress.animating()) {
		const auto finalState = _nextState;
		_nextState = _state;
		setState(finalState);
	}
	_callback();
}

void PlayButtonLayout::startTransform(float64 from, float64 to) {
	_transformProgress.start(
		[=] { animationCallback(); },
		from,
		to,
		_st.duration);
}

PlayButton::PlayButton(
	QWidget *parent,
	const style::MediaPlayerPlayButton &st)
: RippleButton(parent, st.ripple)
, _st(st)
, _layout(st.icon, [=] { update(); }) {
	resize(st.size);
	setCursor(style::cur_pointer);
}

void PlayButton::setState(State state) {
	_layout.setState(state);
}

void PlayButton::finishTransform() {
	_layout.finishTransform();
}

void PlayButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);

	paintRipple(p, _st.rippleAreaPosition);
	p.translate(_st.iconPosition);
	_layout.paint(p, _st.color);
}

QPoint PlayButton::prepareRippleStartPosition() const {
	const auto result = mapFromGlobal(QCursor::pos())
		- _st.rippleAreaPosition;
	const auto area = QRect(0, 0, _st.rippleAreaSize, _st.rippleAreaSize);
	return area.contains(result)
		? result
		: DisabledRippleStartPosition();
}

QImage PlayButton::prepareRippleMask() const {
	return Ui::RippleAnimation::EllipseMask(
		QSize(_st.rippleAreaSize, _st.rippleAreaSize));
}

SpeedButtonLayout::SpeedButtonLayout(
	const style::MediaSpeedButton &st,
	Fn<void()> callback,
	float64 speed)
: _st(st)
, _speed(speed)
, _metrics(_st.font->f)
, _text(SpeedText(speed))
, _textWidth(_metrics.horizontalAdvance(_text))
, _callback(std::move(callback)) {
	const auto result = style::FindAdjustResult(_st.font->f);
	_adjustedAscent = result ? result->ascent : _metrics.ascent();
	_adjustedHeight = result ? result->height : _metrics.height();
}

void SpeedButtonLayout::setSpeed(float64 speed) {
	speed = base::SafeRound(speed * 10.) / 10.;
	if (!EqualSpeeds(_speed, speed)) {
		_speed = speed;
		_text = SpeedText(_speed);
		_textWidth = _metrics.horizontalAdvance(_text);
		if (_callback) _callback();
	}
}

void SpeedButtonLayout::paint(QPainter &p, bool over, bool active) {
	const auto &color = active ? _st.activeFg : over ? _st.overFg : _st.fg;
	const auto inner = QRect(QPoint(), _st.size).marginsRemoved(_st.padding);
	_st.icon.paintInCenter(p, inner, color->c);

	p.setPen(color);
	p.setFont(_st.font);

	p.drawText(
		QPointF(inner.topLeft()) + QPointF(
			(inner.width() - _textWidth) / 2.,
			(inner.height() - _adjustedHeight) / 2. + _adjustedAscent),
		_text);
}

SpeedButton::SpeedButton(QWidget *parent, const style::MediaSpeedButton &st)
: RippleButton(parent, st.ripple)
, _st(st)
, _layout(st, [=] { update(); }, 2.)
, _isDefault(true) {
	resize(_st.size);
}

void SpeedButton::setSpeed(float64 speed) {
	_isDefault = EqualSpeeds(speed, 1.);
	_layout.setSpeed(speed);
	update();
}

void SpeedButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);

	paintRipple(
		p,
		QPoint(_st.padding.left(), _st.padding.top()),
		_isDefault ? nullptr : &_st.rippleActiveColor->c);
	_layout.paint(p, isOver(), !_isDefault);
}

QPoint SpeedButton::prepareRippleStartPosition() const {
	const auto inner = rect().marginsRemoved(_st.padding);
	const auto result = mapFromGlobal(QCursor::pos()) - inner.topLeft();
	return inner.contains(result)
		? result
		: DisabledRippleStartPosition();
}

QImage SpeedButton::prepareRippleMask() const {
	return Ui::RippleAnimation::RoundRectMask(
		rect().marginsRemoved(_st.padding).size(),
		_st.rippleRadius);
}

SettingsButton::SettingsButton(
	QWidget *parent,
	const style::MediaSpeedButton &st)
: RippleButton(parent, st.ripple)
, _st(st)
, _isDefaultSpeed(true) {
	resize(_st.size);
}

void SettingsButton::setSpeed(float64 speed) {
	if (_speed != speed) {
		_speed = speed;
		_isDefaultSpeed = EqualSpeeds(speed, 1.);
		update();
	}
}

void SettingsButton::setQuality(Media::VideoQuality quality) {
	if (_quality != quality) {
		_quality = quality;
		update();
	}
}

void SettingsButton::setActive(bool active) {
	if (_active == active) {
		return;
	}
	_active = active;
	_activeAnimation.start([=] {
		update();
	}, active ? 0. : 1., active ? 1. : 0., st::mediaviewOverDuration);
}

void SettingsButton::onStateChanged(State was, StateChangeSource source) {
	RippleButton::onStateChanged(was, source);

	const auto nowOver = isOver();
	const auto wasOver = static_cast<bool>(was & StateFlag::Over);
	if (nowOver != wasOver) {
		_overAnimation.start([=] {
			update();
		}, nowOver ? 0. : 1., nowOver ? 1. : 0., st::mediaviewOverDuration);
	}
}

void SettingsButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);

	paintRipple(
		p,
		QPoint(_st.padding.left(), _st.padding.top()),
		_isDefaultSpeed ? nullptr : &_st.rippleActiveColor->c);

	prepareFrame();
	p.drawImage(0, 0, _frameCache);
}

void SettingsButton::prepareFrame() {
	const auto ratio = style::DevicePixelRatio();
	if (_frameCache.size() != _st.size * ratio) {
		_frameCache = QImage(
			_st.size * ratio,
			QImage::Format_ARGB32_Premultiplied);
		_frameCache.setDevicePixelRatio(ratio);
	}
	_frameCache.fill(Qt::transparent);
	auto p = QPainter(&_frameCache);

	const auto inner = QRect(
		QPoint(),
		_st.size
	).marginsRemoved(_st.padding);

	auto hq = std::optional<PainterHighQualityEnabler>();
	const auto over = _overAnimation.value(isOver() ? 1. : 0.);
	const auto color = anim::color(_st.fg, _st.overFg, over);
	const auto active = _activeAnimation.value(_active ? 1. : 0.);
	if (active > 0.) {
		const auto shift = QRectF(inner).center();
		p.save();
		p.translate(shift);
		p.rotate(active * 60.);
		p.translate(-shift);
		hq.emplace(p);
	}
	_st.icon.paintInCenter(p, inner, color);
	if (active > 0.) {
		p.restore();
		hq.reset();
	}

	const auto rounded = int(base::SafeRound(_speed * 10));
	if (rounded != 10) {
		const auto text = (rounded % 10)
			? QString::number(rounded / 10.)
			: u"%1X"_q.arg(rounded / 10);
		paintBadge(p, text, RectPart::TopLeft, color);
	}
	const auto height = _quality.height;
	const auto text = !height
		? QString()
		: (height > 2000)
		? u"4K"_q
		: (height > 1000)
		? u"FHD"_q
		: (height > 700)
		? u"HD"_q
		: u"SD"_q;
	if (!text.isEmpty()) {
		paintBadge(p, text, RectPart::BottomRight, color);
	}
}

void SettingsButton::paintBadge(
		QPainter &p,
		const QString &text,
		RectPart origin,
		QColor color) {
	auto hq = PainterHighQualityEnabler(p);
	const auto xpadding = style::ConvertScale(2.);
	const auto ypadding = 0;
	const auto skip = style::ConvertScale(2.);
	const auto width = _st.font->width(text);
	const auto height = _st.font->height;
	const auto radius = height / 3.;
	const auto left = (origin == RectPart::TopLeft)
		|| (origin == RectPart::BottomLeft);
	const auto top = (origin == RectPart::TopLeft)
		|| (origin == RectPart::TopRight);
	const auto x = left ? 0 : (_st.size.width() - width - 2 * xpadding);
	const auto y = top
		? skip
		: (_st.size.height() - height - 2 * ypadding - skip);
	p.setCompositionMode(QPainter::CompositionMode_Source);
	const auto stroke = style::ConvertScaleExact(1.);
	p.setPen(QPen(Qt::transparent, stroke));
	p.setFont(_st.font);
	p.setBrush(color);
	p.drawRoundedRect(
		QRectF(
			x - stroke / 2.,
			y - stroke / 2.,
			width + 2 * xpadding + stroke,
			height + 2 * ypadding + stroke),
		radius,
		radius);
	p.setPen(Qt::transparent);
	p.drawText(x + xpadding, y + ypadding + _st.font->ascent, text);
}

QPoint SettingsButton::prepareRippleStartPosition() const {
	const auto inner = rect().marginsRemoved(_st.padding);
	const auto result = mapFromGlobal(QCursor::pos()) - inner.topLeft();
	return inner.contains(result)
		? result
		: DisabledRippleStartPosition();
}

QImage SettingsButton::prepareRippleMask() const {
	return Ui::RippleAnimation::RoundRectMask(
		rect().marginsRemoved(_st.padding).size(),
		_st.rippleRadius);
}

} // namespace Media::Player
