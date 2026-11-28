/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "calls/group/calls_volume_item.h"

#include "calls/group/calls_group_common.h"
#include "calls/group/volume_item_bridge.h"
#include "ui/effects/animation_value.h"
#include "ui/effects/cross_line.h"
#include "ui/paint/arcs.h"
#include "ui/widgets/continuous_sliders.h"
#include "ui/color_int_conversion.h"
#include "ui/rect.h"

#include "styles/style_calls.h"

namespace Calls {
namespace {

using namespace VolumeItemBridge;

std::vector<float> SpeakerThresholds() {
	const auto thresholds = tdesktop_call_volume_thresholds();
	return { thresholds.quiet, thresholds.medium, thresholds.loud };
}

} // namespace

MenuVolumeItem::MenuVolumeItem(
	not_null<Ui::Menu::Menu*> parent,
	const style::Menu &st,
	const style::MediaSlider &stSlider,
	rpl::producer<Group::ParticipantState> participantState,
	int startVolume,
	int maxVolume,
	bool muted,
	const QMargins &padding)
: Ui::Menu::ItemBase(parent, st)
, _maxVolume(maxVolume)
, _cloudMuted(muted)
, _localMuted(muted)
, _slider(base::make_unique_q<Ui::MediaSlider>(this, stSlider))
, _dummyAction(new QAction(parent))
, _st(st)
, _stCross(st::groupCallMuteCrossLine)
, _padding(padding)
, _crossLineMute(std::make_unique<Ui::CrossLineAnimation>(_stCross, true))
, _arcs(std::make_unique<Ui::Paint::ArcsAnimation>(
	st::groupCallSpeakerArcsAnimation,
	SpeakerThresholds(),
	_localMuted ? 0. : tdesktop_call_volume_initial_arc(startVolume, maxVolume),
	Ui::Paint::ArcsAnimation::Direction::Right)) {

	fitToMenuWidth();
	enableMouseSelecting();
	enableMouseSelecting(_slider.get());

	_slider->setAlwaysDisplayMarker(true);

	sizeValue(
	) | rpl::on_next([=](const QSize &size) {
		const auto geometry = QRect(QPoint(), size);
		_itemRect = geometry - _padding;
		_speakerRect = QRect(_itemRect.topLeft(), _stCross.icon.size());
		_arcPosition = _speakerRect.center()
			+ QPoint(0, st::groupCallMenuSpeakerArcsSkip);
		_slider->setGeometry(
			st::groupCallMenuVolumeMargin.left(),
			_speakerRect.y(),
			(geometry.width()
				- st::groupCallMenuVolumeMargin.left()
				- st::groupCallMenuVolumeMargin.right()),
			_speakerRect.height());
	}, lifetime());

	setCloudVolume(startVolume);

	paintRequest(
	) | rpl::on_next([=](const QRect &clip) {
		auto p = QPainter(this);

		const auto volume = _localMuted
			? 0
			: base::SafeRound(tdesktop_call_volume_percent(_slider->value()));
		const auto muteProgress
			= _crossLineAnimation.value((!volume) ? 1. : 0.);

		const auto selected = isSelected();
		p.fillRect(clip, selected ? st.itemBgOver : st.itemBg);

		const auto mutePen = anim::color(
			unmuteColor(),
			muteColor(),
			muteProgress);

		_crossLineMute->paint(
			p,
			_speakerRect.topLeft(),
			muteProgress,
			(muteProgress > 0) ? std::make_optional(mutePen) : std::nullopt);

		{
			p.translate(_arcPosition);
			_arcs->paint(p);
		}
	}, lifetime());

	_slider->setChangeProgressCallback([=](float64 value) {
		const auto progress = tdesktop_call_volume_progress(value);
		const auto newMuted = progress.muted;
		if (_localMuted != newMuted) {
			_localMuted = newMuted;
			_toggleMuteLocallyRequests.fire_copy(newMuted);

			_crossLineAnimation.start(
				[=] { update(_speakerRect); },
				_localMuted ? 0. : 1.,
				_localMuted ? 1. : 0.,
				st::callPanelDuration);
		}
		if (progress.changeVolume) {
			_changeVolumeLocallyRequests.fire(
				tdesktop_call_volume_scaled(value, _maxVolume));
		}
		_arcs->setValue(value);
		updateSliderColor(value);
	});

	const auto returnVolume = [=] {
		_changeVolumeLocallyRequests.fire_copy(_cloudVolume);
	};

	_slider->setChangeFinishedCallback([=](float64 value) {
		const auto newVolume = base::SafeRound(
			tdesktop_call_volume_scaled(value, _maxVolume));
		const auto muted = tdesktop_call_volume_progress(value).muted;

		// Publishing a request can synchronously update _cloudMuted.

		if (tdesktop_call_volume_finish(_cloudMuted, muted)
				== Finish::Mute) {
			returnVolume();
			_localMuted = true;
			_toggleMuteRequests.fire(true);
		}
		if (tdesktop_call_volume_finish(_cloudMuted, muted)
				== Finish::Restore) {
			returnVolume();
		}
		if (tdesktop_call_volume_finish(_cloudMuted, muted)
				== Finish::Unmute) {
			_waitingForUpdateVolume = true;
			_localMuted = false;
			_toggleMuteRequests.fire(false);
		}
		if (tdesktop_call_volume_finish(_cloudMuted, muted)
				== Finish::ChangeVolume) {
			_changeVolumeRequests.fire_copy(newVolume);
		}
		updateSliderColor(value);
	});

	std::move(
		participantState
	) | rpl::on_next([=](const Group::ParticipantState &state) {
		const auto newMuted = state.mutedByMe;
		const auto newVolume = state.volume.value_or(0);

		_cloudMuted = _localMuted = newMuted;

		const auto action = tdesktop_call_volume_participant(
			newVolume,
			&_waitingForUpdateVolume);
		if (action == ParticipantUpdate::MuteOnly) {
			return;
		}
		if (action == ParticipantUpdate::Reconcile) {
			const auto localVolume = base::SafeRound(
				tdesktop_call_volume_scaled(_slider->value(), _maxVolume));
			if (tdesktop_call_volume_reconcile(
					localVolume,
					newVolume,
					&_cloudVolume)) {
				_changeVolumeRequests.fire(int(localVolume));
			}
		} else {
			setCloudVolume(newVolume);
		}
		_waitingForUpdateVolume = false;
	}, lifetime());

	_slider->setAdjustCallback([=](float64 value) {
		return tdesktop_call_volume_adjust(value, &_canMute);
	});

	initArcsAnimation();
}

void MenuVolumeItem::setCanMute(bool canMute) {
	_canMute = canMute;
}

void MenuVolumeItem::initArcsAnimation() {
	const auto lastTime = lifetime().make_state<int>(0);
	_arcsAnimation.init([=](crl::time now) {
		_arcs->update(now);
		update(_speakerRect);
	});

	_arcs->startUpdateRequests(
	) | rpl::on_next([=] {
		if (!_arcsAnimation.animating()) {
			*lastTime = crl::now();
			_arcsAnimation.start();
		}
	}, lifetime());

	_arcs->stopUpdateRequests(
	) | rpl::on_next([=] {
		_arcsAnimation.stop();
	}, lifetime());
}

QColor MenuVolumeItem::unmuteColor() const {
	return (isSelected()
		? _st.itemFgOver
		: isEnabled()
		? _st.itemFg
		: _st.itemFgDisabled)->c;
}

QColor MenuVolumeItem::muteColor() const {
	return (isSelected()
		? st::attentionButtonFgOver
		: st::attentionButtonFg)->c;
}

void MenuVolumeItem::setCloudVolume(int volume) {
	if (!tdesktop_call_volume_cloud_changed(_cloudVolume, volume)) {
		return;
	}
	_cloudVolume = volume;
	if (!_slider->isChanging()) {
		setSliderVolume(tdesktop_call_volume_displayed(volume, _cloudMuted));
	}
}

void MenuVolumeItem::setSliderVolume(int volume) {
	const auto value = tdesktop_call_volume_ratio(volume, _maxVolume);
	_slider->setValue(value);
	updateSliderColor(value);
}

void MenuVolumeItem::updateSliderColor(float64 value) {
	const auto color = tdesktop_call_volume_color(value);
	_slider->setColorOverrides({
		.activeFg = anim::color(
			Ui::ColorFromSerialized(color.from),
			Ui::ColorFromSerialized(color.to),
			color.progress),
	});
}

not_null<QAction*> MenuVolumeItem::action() const {
	return _dummyAction;
}

bool MenuVolumeItem::isEnabled() const {
	return true;
}

int MenuVolumeItem::contentHeight() const {
	return rect::m::sum::v(_padding) + _stCross.icon.height();
}

rpl::producer<bool> MenuVolumeItem::toggleMuteRequests() const {
	return _toggleMuteRequests.events();
}

rpl::producer<bool> MenuVolumeItem::toggleMuteLocallyRequests() const {
	return _toggleMuteLocallyRequests.events();
}

rpl::producer<int> MenuVolumeItem::changeVolumeRequests() const {
	return _changeVolumeRequests.events();
}

rpl::producer<int> MenuVolumeItem::changeVolumeLocallyRequests() const {
	return _changeVolumeLocallyRequests.events();
}

} // namespace Calls
