/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/stories/media_stories_slider.h"

#include "media/audio/media_audio.h"
#include "media/stories/media_stories_controller.h"
#include "media/stories/media_stories_slider_rust.h"
#include "media/view/media_view_playback_progress.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"

#include "styles/style_media_view.h"

namespace Media::Stories {
namespace {

constexpr auto kOpacityInactive = 0.4;
constexpr auto kOpacityActive = 1.;

} // namespace

Slider::Slider(not_null<Controller*> controller)
: _controller(controller)
, _progress(std::make_unique<View::PlaybackProgress>()) {
}

Slider::~Slider() {
}

void Slider::show(SliderData data) {
	resetProgress();
	const auto selection = SliderRust::tdesktop_story_slider_normalize(
		data.index,
		data.total);
	data.index = selection.index;
	data.total = selection.total;

	if (_data == data) {
		return;
	}
	_data = data;

	const auto parent = _controller->wrap();
	auto widget = std::make_unique<Ui::RpWidget>(parent);
	const auto raw = widget.get();

	_segments.resize(_data.total);

	raw->widthValue() | rpl::filter([=](int width) {
		return (width >= st::storiesSliderWidth);
	}) | rpl::on_next([=](int width) {
		layout(width);
	}, raw->lifetime());

	raw->paintRequest(
	) | rpl::filter([=] {
		return !_data.videoStream
			&& (raw->width() >= st::storiesSliderWidth);
	}) | rpl::on_next([=](QRect clip) {
		paint(QRectF(clip));
	}, raw->lifetime());

	raw->show();
	_widget = std::move(widget);

	_progress->setValueChangedCallback([=](float64, float64) {
		_widget->update(_activeBoundingRect);
	});

	_controller->layoutValue(
	) | rpl::on_next([=](const Layout &layout) {
		raw->setGeometry(layout.slider - st::storiesSliderMargin);
	}, raw->lifetime());
}

void Slider::raise() {
	if (_widget) {
		_widget->raise();
	}
}

void Slider::updatePlayback(const Player::TrackState &state) {
	_progress->updateState(state);
}

void Slider::resetProgress() {
	_progress->updateState({});
}

void Slider::layout(int width) {
	const auto single = st::storiesSliderWidth;
	const auto skip = st::storiesSliderSkip;
	const auto [count, activeLeft, activeWidth] =
		SliderRust::tdesktop_story_slider_layout(
			{ _data.index, _data.total },
			width,
			single,
			skip,
			_segments.data());
	Assert(count > 0);
	if (_data.index < count) {
		_activeBoundingRect = QRect(activeLeft, 0, activeWidth, single);
	}
	std::fill(_segments.begin() + count, _segments.end(), SliderRust::Segment{});
}

void Slider::paint(QRectF clip) {
	auto p = QPainter(_widget.get());
	auto hq = PainterHighQualityEnabler(p);

	p.setBrush(st::mediaviewControlFg);
	p.setPen(Qt::NoPen);
	const auto radius = st::storiesSliderWidth / 2.;
	for (auto i = 0; i != int(_segments.size()); ++i) {
		const auto &segment = _segments[i];
		const auto rect = QRectF(segment.left, 0., segment.width, segment.height);
		if (rect.isEmpty()) {
			break;
		} else if (!rect.intersects(clip)) {
			continue;
		} else if (i == _data.index) {
			const auto progress = _progress->value();
			const auto full = rect.width();
			const auto height = rect.height();
			const auto activeLeft = rect.left();
			const auto [activeWidth, inactiveLeft, inactiveWidth] =
				SliderRust::tdesktop_story_slider_fill(
					progress,
					activeLeft,
					full,
					height);
			p.setOpacity(kOpacityInactive);
			p.drawRoundedRect(
				QRectF(inactiveLeft, 0, inactiveWidth, height),
				radius,
				radius);
			if (activeWidth > 0.) {
				p.setOpacity(kOpacityActive);
				p.drawRoundedRect(
					QRectF(activeLeft, 0, activeWidth, height),
					radius,
					radius);
			}
		} else {
			p.setOpacity((i < _data.index)
				? kOpacityActive
				: kOpacityInactive);
			p.drawRoundedRect(rect, radius, radius);
		}
	}
}

} // namespace Media::Stories
