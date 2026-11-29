/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/effects/round_checkbox.h"

#include "ui/effects/round_checkbox_rust.h"

#include "lang/lang_keys.h"
#include "ui/effects/outline_segments.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"

#include "styles/style_calls.h"
#include "styles/style_dialogs.h"
#include "styles/style_widgets.h"

#include <QtCore/QCoreApplication>

namespace Ui {
namespace {

using namespace RoundCheckboxRust;

extern "C" std::int32_t RoundCheckboxSafeRound(double value) {
	return int(base::SafeRound(value));
}

[[nodiscard]] QRect ToRect(Square square) {
	return QRect(square.origin.x, square.origin.y, square.size, square.size);
}

[[nodiscard]] QRectF ToRect(SquareF square) {
	return QRectF(square.x, square.y, square.size, square.size);
}

class CheckCaches : public QObject {
public:
	CheckCaches(QObject *parent) : QObject(parent) {
		Expects(parent != nullptr);

		style::PaletteChanged(
		) | rpl::on_next([=] {
			_data.clear();
		}, _lifetime);
	}

	QPixmap frame(
		const style::RoundCheckbox *st,
		bool displayInactive,
		float64 progress);

private:
	struct Frames {
		bool displayInactive = false;
		std::vector<QPixmap> list;
		QPixmap outerWide;
		QPixmap inner;
		QPixmap check;
	};

	Frames &framesForStyle(
		const style::RoundCheckbox *st,
		bool displayInactive);
	void prepareFramesData(
		const style::RoundCheckbox *st,
		bool displayInactive,
		Frames &frames);
	QPixmap paintFrame(
		const style::RoundCheckbox *st,
		const Frames &frames,
		int index,
		int count);

	std::map<const style::RoundCheckbox *, Frames> _data;
	rpl::lifetime _lifetime;

};

QPixmap PrepareOuterWide(const style::RoundCheckbox *st) {
	const auto size = st->size;
	const auto wideSize = tdesktop_round_checkbox_cache_layout(size).wideSize;
	auto result = QImage(
		QSize(wideSize, wideSize) * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(style::DevicePixelRatio());
	result.fill(Qt::transparent);
	{
		auto p = QPainter(&result);
		PainterHighQualityEnabler hq(p);

		p.setPen(Qt::NoPen);
		p.setBrush(st->border);
		p.drawEllipse(ToRect(tdesktop_round_checkbox_cache_ellipse(
			size, st->width, true, false)));
	}
	return Ui::PixmapFromImage(std::move(result));
}

QPixmap PrepareInner(const style::RoundCheckbox *st, bool displayInactive) {
	const auto size = st->size;
	auto result = QImage(
		QSize(size, size) * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(style::DevicePixelRatio());
	result.fill(Qt::transparent);
	{
		auto p = QPainter(&result);
		PainterHighQualityEnabler hq(p);

		p.setPen(Qt::NoPen);
		p.setBrush(st->bgActive);
		p.drawEllipse(ToRect(tdesktop_round_checkbox_cache_ellipse(
			size, st->width, false, displayInactive)));
	}
	return Ui::PixmapFromImage(std::move(result));
}

QPixmap PrepareCheck(const style::RoundCheckbox *st) {
	const auto size = st->size;
	auto result = QImage(
		QSize(size, size) * style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(style::DevicePixelRatio());
	result.fill(Qt::transparent);
	{
		auto p = QPainter(&result);
		st->check.paint(p, 0, 0, size);
	}
	return Ui::PixmapFromImage(std::move(result));
}

CheckCaches::Frames &CheckCaches::framesForStyle(
		const style::RoundCheckbox *st,
		bool displayInactive) {
	auto i = _data.find(st);
	if (i == _data.end()) {
		i = _data.emplace(st, Frames()).first;
		prepareFramesData(st, displayInactive, i->second);
	} else if (i->second.displayInactive != displayInactive) {
		i->second = Frames();
		prepareFramesData(st, displayInactive, i->second);
	}
	return i->second;
}

void CheckCaches::prepareFramesData(
		const style::RoundCheckbox *st,
		bool displayInactive,
		Frames &frames) {
	const auto setup = tdesktop_round_checkbox_frames_setup(
		st->duration, displayInactive);
	frames.list.resize(setup.count);
	frames.displayInactive = displayInactive;

	if (setup.prepareOuter) {
		frames.outerWide = PrepareOuterWide(st);
	}
	frames.inner = PrepareInner(st, frames.displayInactive);
	frames.check = PrepareCheck(st);
}

QPixmap CheckCaches::frame(
		const style::RoundCheckbox *st,
		bool displayInactive,
		float64 progress) {
	auto &frames = framesForStyle(st, displayInactive);

	const auto frameCount = int(frames.list.size());
	const auto frameIndex = tdesktop_round_checkbox_frame_index(
		progress, frameCount, RoundCheckboxSafeRound);
	Assert(frameIndex >= 0 && frameIndex < frameCount);

	if (!frames.list[frameIndex]) {
		frames.list[frameIndex] = paintFrame(st, frames, frameIndex, frameCount);
	}
	return frames.list[frameIndex];
}

QPixmap CheckCaches::paintFrame(
		const style::RoundCheckbox *st,
		const Frames &frames,
		int index,
		int count) {
	const auto size = st->size;
	const auto [wideSize, skip] = tdesktop_round_checkbox_cache_layout(size);
	auto result = QImage(wideSize * style::DevicePixelRatio(), wideSize * style::DevicePixelRatio(), QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(style::DevicePixelRatio());
	result.fill(Qt::transparent);

	{
		auto p = QPainter(&result);
		PainterHighQualityEnabler hq(p);

		const auto geometry = tdesktop_round_checkbox_frame(
			size,
			frames.displayInactive ? 0 : st->width,
			frames.displayInactive,
			index,
			count,
			st->bgDuration,
			st->fgDuration,
			RoundCheckboxSafeRound);

		if (!frames.displayInactive) {
			const auto outerTo = ToRect(geometry.outer);
			const auto outerFrom = QRect(
				QPoint(0, 0),
				QSize(wideSize, wideSize) * style::DevicePixelRatio());
			p.drawPixmap(outerTo, frames.outerWide, outerFrom);
		}
		p.drawPixmap(skip, skip, frames.inner);

		const auto divider = geometry.checkWidth;
		const auto checkTo = QRect(skip, skip, divider, st->size);
		const auto checkFrom = QRect(
			QPoint(0, 0),
			QSize(divider, st->size) * style::DevicePixelRatio());
		p.drawPixmap(checkTo, frames.check, checkFrom);

		p.setCompositionMode(QPainter::CompositionMode_Source);
		p.setPen(Qt::NoPen);
		p.setBrush(Qt::transparent);
		p.drawEllipse(ToRect(geometry.cutout));
	}
	return Ui::PixmapFromImage(std::move(result));
}

CheckCaches *FrameCaches() {
	static QPointer<CheckCaches> Instance;

	if (const auto instance = Instance.data()) {
		return instance;
	}
	const auto result = new CheckCaches(QCoreApplication::instance());
	Instance = result;
	return result;
}

} // namespace

RoundCheckbox::RoundCheckbox(const style::RoundCheckbox &st, Fn<void()> updateCallback)
: _st(st)
, _updateCallback(updateCallback) {
}

void RoundCheckbox::paint(QPainter &p, int x, int y, int outerWidth, float64 masterScale) const {
	if (!_st.size
		|| (!_checkedProgress.animating()
			&& !_checked
			&& !_displayInactive)) {
		return;
	}

	const auto frameGeometry = tdesktop_round_checkbox_paint(
		{ x, y }, _st.size, style::DevicePixelRatio(), masterScale,
		RoundCheckboxSafeRound);
	const auto cacheSize = frameGeometry.pixelSize;
	const auto cacheFrom = QRect(0, 0, cacheSize, cacheSize);
	const auto inactiveTo = ToRect(frameGeometry.destination);

	PainterHighQualityEnabler hq(p);
	if (!_inactiveCacheBg.isNull()) {
		p.drawPixmap(inactiveTo, _inactiveCacheBg, cacheFrom);
	}

	const auto progress = _checkedProgress.value(_checked ? 1. : 0.);
	if (progress > 0.) {
		auto frame = FrameCaches()->frame(&_st, _displayInactive, progress);
		p.drawPixmap(inactiveTo, frame, cacheFrom);
	}

	if (!_inactiveCacheFg.isNull()) {
		p.drawPixmap(inactiveTo, _inactiveCacheFg, cacheFrom);
	}
}

void RoundCheckbox::setChecked(bool newChecked, anim::type animated) {
	const auto changed = (_checked != newChecked);
	const auto transition = tdesktop_round_checkbox_transition(
		changed, animated == anim::type::normal, animated == anim::type::instant);
	if (changed) {
		_checked = newChecked;
	}
	switch (transition) {
	case Transition::Keep: break;
	case Transition::Stop:
		_checkedProgress.stop();
		break;
	case Transition::Start:
		_checkedProgress.start(
			_updateCallback,
			_checked ? 0. : 1.,
			_checked ? 1. : 0.,
			_st.duration,
			anim::linear);
		break;
	}
}

void RoundCheckbox::finishAnimating() {
	_checkedProgress.stop();
}

void RoundCheckbox::invalidateCache() {
	if (!_inactiveCacheBg.isNull() || !_inactiveCacheFg.isNull()) {
		prepareInactiveCache();
	}
}

void RoundCheckbox::setDisplayInactive(bool displayInactive) {
	if (_displayInactive != displayInactive) {
		_displayInactive = displayInactive;
		if (_displayInactive) {
			prepareInactiveCache();
		} else {
			_inactiveCacheBg = _inactiveCacheFg = QPixmap();
		}
	}
}

void RoundCheckbox::prepareInactiveCache() {
	const auto size = _st.size;
	const auto [wideSize, skip] = tdesktop_round_checkbox_cache_layout(size);
	const auto ellipse = QRect(skip, skip, size, size);

	auto cacheBg = QImage(wideSize * style::DevicePixelRatio(), wideSize * style::DevicePixelRatio(), QImage::Format_ARGB32_Premultiplied);
	cacheBg.setDevicePixelRatio(style::DevicePixelRatio());
	cacheBg.fill(Qt::transparent);
	auto cacheFg = cacheBg;
	if (_st.bgInactive) {
		auto p = QPainter(&cacheBg);
		PainterHighQualityEnabler hq(p);

		p.setPen(Qt::NoPen);
		p.setBrush(_st.bgInactive);
		p.drawEllipse(ellipse);
	}
	_inactiveCacheBg = Ui::PixmapFromImage(std::move(cacheBg));

	{
		auto p = QPainter(&cacheFg);
		PainterHighQualityEnabler hq(p);

		auto pen = _st.border->p;
		pen.setWidth(_st.width);
		p.setPen(pen);
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(ellipse);
	}
	_inactiveCacheFg = Ui::PixmapFromImage(std::move(cacheFg));
}

RoundImageCheckbox::RoundImageCheckbox(
	const style::RoundImageCheckbox &st,
	Fn<void()> updateCallback,
	PaintRoundImage &&paintRoundImage,
	Fn<std::optional<int>(int size)> roundingRadius)
: _st(st)
, _updateCallback(updateCallback)
, _paintRoundImage(std::move(paintRoundImage))
, _roundingRadius(std::move(roundingRadius))
, _check(_st.check, _updateCallback) {
}

RoundImageCheckbox::RoundImageCheckbox(RoundImageCheckbox&&) = default;

RoundImageCheckbox::~RoundImageCheckbox() = default;

void RoundImageCheckbox::paint(
		Painter &p,
		int x,
		int y,
		int outerWidth) const {
	if (_liveBadge) {
		const auto ratio = style::DevicePixelRatio();
		const auto added = _st.selectWidth;
		const auto frame = tdesktop_round_checkbox_badge_frame(
			{ x, y }, _st.imageRadius, added, ratio, _liveBadgeCache.width());
		if (frame.rebuild) {
			_liveBadgeCache = QImage(
				QSize(frame.pixelSize, frame.pixelSize),
				QImage::Format_ARGB32_Premultiplied);
			_liveBadgeCache.setDevicePixelRatio(ratio);
		}
		_liveBadgeCache.fill(Qt::transparent);
		auto q = Painter(&_liveBadgeCache);
		paintFrame(q, added, added, frame.logicalSize);
		q.end();

		p.drawImage(frame.destination.x, frame.destination.y, _liveBadgeCache);
	} else {
		paintFrame(p, x, y, outerWidth);
	}
}

void RoundImageCheckbox::paintFrame(
		Painter &p,
		int x,
		int y,
		int outerWidth) const {
	const auto selectionLevel = _selection.value(checked() ? 1. : 0.);
	const auto animating = _selection.animating();
	const auto imageRadius = _st.imageRadius;
	const auto targetRadius = (animating || checked())
		? _st.imageSmallRadius
		: imageRadius;
	const auto frame = tdesktop_round_checkbox_image_frame(
		{ x, y }, imageRadius, targetRadius, animating, selectionLevel,
		RoundCheckboxSafeRound);
	if (animating) {
		const auto from = QRect(QPoint(0, 0), _wideCache.size());

		PainterHighQualityEnabler hq(p);
		p.drawPixmapLeft(ToRect(frame.photo), outerWidth, _wideCache, from);
	} else {
		_paintRoundImage(
			p, frame.photo.origin.x, frame.photo.origin.y, outerWidth,
			frame.photo.size);
	}

	if (frame.drawOutline) {
		PainterHighQualityEnabler hq(p);
		p.setOpacity(frame.opacity);
		p.setBrush(Qt::NoBrush);
		const auto segments = int(_segments.size());
		const auto outline = tdesktop_round_checkbox_outline(
			{ x, y }, _st.imageRadius, _st.selectExtendTwice, outerWidth,
			style::RightToLeft(), segments);
		const auto bounds = ToRect(outline.bounds);
		if (outline.kind != OutlineKind::Segmented) {
			const auto radius = _roundingRadius
				? _roundingRadius(outline.photoSize)
				: std::optional<int>();
			const auto custom = (outline.kind == OutlineKind::Single);
			const auto pen = QPen(
				custom ? _segments.front().brush : _st.selectFg->b,
				custom ? _segments.front().width : _st.selectWidth);
			p.setPen(pen);
			if (!radius) {
				p.drawEllipse(bounds);
			} else {
				p.drawRoundedRect(bounds, *radius, *radius);
			}
		} else {
			PaintOutlineSegments(p, bounds, _segments);
		}

		if (_liveBadge) {
			PaintLiveBadge(p, x, y, _st.imageRadius * 2);
		}

		p.setOpacity(1.);
	}
	if (_st.check.size > 0) {
		const auto icon = tdesktop_round_checkbox_icon_position(
			{ x, y }, _st.imageRadius, _st.selectWidth, _st.check.size);
		_check.paint(p, icon.x, icon.y, outerWidth);
	}
}

float64 RoundImageCheckbox::checkedAnimationRatio() const {
	return std::clamp(_selection.value(checked() ? 1. : 0.), 0., 1.);
}

void RoundImageCheckbox::setChecked(bool newChecked, anim::type animated) {
	const auto changed = (checked() != newChecked);
	_check.setChecked(newChecked, animated);
	const auto transition = tdesktop_round_checkbox_transition(
		changed, animated == anim::type::normal, animated == anim::type::instant);
	switch (transition) {
	case Transition::Keep: return;
	case Transition::Stop:
		_selection.stop();
		_wideCache = QPixmap();
		return;
	case Transition::Start: break;
	}

	// Cache painting can call back into the owner before we read checked().
	prepareWideCache();
	const auto from = checked() ? 0. : 1.;
	const auto to = checked() ? 1. : 0.;
	_selection.start(
		[=](float64 value) {
			if (_updateCallback) {
				_updateCallback();
			}
			if (value == to) {
				_wideCache = QPixmap();
			}
		},
		from,
		to,
		_st.selectDuration,
		anim::bumpy(1.25));
}

void RoundImageCheckbox::prepareWideCache() {
	if (_wideCache.isNull()) {
		const auto size = _st.imageRadius * 2;
		const auto [wideSize, skip] = tdesktop_round_checkbox_cache_layout(size);
		QImage cache(wideSize * style::DevicePixelRatio(), wideSize * style::DevicePixelRatio(), QImage::Format_ARGB32_Premultiplied);
		cache.setDevicePixelRatio(style::DevicePixelRatio());
		{
			auto p = Painter(&cache);
			p.setCompositionMode(QPainter::CompositionMode_Source);
			p.fillRect(0, 0, wideSize, wideSize, Qt::transparent);
			p.setCompositionMode(QPainter::CompositionMode_SourceOver);
			_paintRoundImage(p, skip, skip, wideSize, size);
		}
		_wideCache = Ui::PixmapFromImage(std::move(cache));
	}
}

void RoundImageCheckbox::setColorOverride(std::optional<QBrush> fg) {
	if (fg) {
		setCustomizedSegments({
			{ .brush = *fg, .width = float64(_st.selectWidth) }
		}, false);
	} else {
		setCustomizedSegments({}, false);
	}
}

void RoundImageCheckbox::setCustomizedSegments(
		std::vector<Ui::OutlineSegment> segments,
		bool liveBadge) {
	_segments = std::move(segments);
	_liveBadge = liveBadge;
}

void PaintLiveBadge(
		QPainter &p,
		int x,
		int y,
		int photoSize,
		std::optional<QColor> outline) {
	const auto &st = st::groupCallMessageBadge;
	const auto text = tr::lng_video_stream_live(tr::now);
	auto string = Ui::Text::String(st.style, text);
	const auto size = QSize(string.maxWidth(), string.minHeight());

	const auto full = QSize(
		(st.width < 0) ? (size.width() - st.width) : st.width,
		st.height);
	const auto left = x + (photoSize - full.width()) / 2;
	const auto top = y + photoSize - full.height();

	const auto stroke = st::dialogsStories.lineTwice / 2.;
	auto pen = QPen(outline.value_or(QColor(Qt::transparent)));
	pen.setWidthF(stroke);

	const auto half = stroke / 2.;
	if (!outline) {
		p.setCompositionMode(QPainter::CompositionMode_Source);
	}
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(pen);
	p.setBrush(st.textBg);

	const auto r = st.radius + half;
	const auto rect = QRectF(left, top, full.width(), full.height());
	const auto sub = QMarginsF(half, half, half, half);
	p.drawRoundedRect(rect.marginsAdded(sub), r, r);

	if (!outline) {
		p.setCompositionMode(QPainter::CompositionMode_SourceOver);
	}
	const auto textLeft = (full.width() - size.width()) / 2;
	p.setPen(st.textFg);
	string.draw(p, { .position = { left + textLeft, top + st.textTop } });
}

} // namespace Ui
