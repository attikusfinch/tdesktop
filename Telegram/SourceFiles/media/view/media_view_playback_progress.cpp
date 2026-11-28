/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/view/media_view_playback_progress.h"

#include "media/audio/media_audio.h"
#include "media/player/media_player_progress_rust.h"
#include "media/view/media_view_playback_progress_rust.h"

namespace Media {
namespace View {
namespace {

constexpr auto kPlaybackAnimationDurationMs = crl::time(200);

} // namespace

PlaybackProgress::PlaybackProgress()
: _valueAnimation([=](crl::time now) {
	return valueAnimationCallback(now);
})
, _availableTillAnimation([=](crl::time now) {
	return availableTillAnimationCallback(now);
}) {
}

void PlaybackProgress::updateState(
		const Player::TrackState &state,
		float64 loadedTillPercent) {
	_playing = !Player::IsStopped(state.state);
	const auto length = state.length;
	const auto samples = PlayerProgressRust::tdesktop_player_progress_samples(
		state.position,
		length,
		state.receivedTill,
		loadedTillPercent,
		Player::IsStoppedAtEnd(state.state),
		Player::IsStoppedOrStopping(state.state));

	const auto wasInLoadingState = _inLoadingState;
	if (wasInLoadingState) {
		_inLoadingState = false;
		if (_inLoadingStateChanged) {
			_inLoadingStateChanged(false);
		}
	}

	const auto position = samples.position;
	if (PlaybackProgressRust::tdesktop_media_playback_progress_changed(
			length,
			_length,
			position,
			_position,
			wasInLoadingState)) {
		const auto target =
			PlaybackProgressRust::tdesktop_media_playback_progress_target(
				length,
				_length,
				position,
				_position,
				state.frequency,
				kPlaybackAnimationDurationMs,
				value(),
				samples.progress);
		setValue(target.value, target.animated);
		_position = position;
		_length = length;
	}
	if (samples.availableTill != _availableTill) {
		setAvailableTill(samples.availableTillProgress);
		_availableTill = samples.availableTill;
	}
}

void PlaybackProgress::updateLoadingState(float64 progress) {
	if (!_inLoadingState) {
		_inLoadingState = true;
		if (_inLoadingStateChanged) {
			_inLoadingStateChanged(true);
		}
	}
	auto animated = (progress > value());
	setValue(progress, animated);
}

float64 PlaybackProgress::value() const {
	return std::min(a_value.current(), 1.);
}

void PlaybackProgress::setValue(float64 value, bool animated) {
	if (animated) {
		valueAnimationCallback(crl::now());
		a_value.start(value);
		_valueAnimation.start();
	} else {
		a_value = anim::value(value, value);
		_valueAnimation.stop();
	}
	emitUpdatedValue();
}

void PlaybackProgress::setAvailableTill(float64 value) {
	using PlaybackProgressRust::AvailableUpdate;
	const auto update =
		PlaybackProgressRust::tdesktop_media_playback_progress_available_update(
			value,
			a_availableTill.current(),
			a_value.current());
	switch (update) {
	case AvailableUpdate::Retarget:
		availableTillAnimationCallback(crl::now());
		a_availableTill.start(value);
		_availableTillAnimation.start();
		break;
	case AvailableUpdate::StartFromProgress:
		a_availableTill = anim::value(a_value.current(), value);
		_availableTillAnimation.start();
		break;
	case AvailableUpdate::Clear:
		a_availableTill = anim::value(-1., -1.);
		_availableTillAnimation.stop();
		break;
	}
	emitUpdatedValue();
}

bool PlaybackProgress::valueAnimationCallback(float64 now) {
	const auto dt =
		PlaybackProgressRust::tdesktop_media_playback_progress_fraction(
			now,
			_valueAnimation.started(),
			kPlaybackAnimationDurationMs,
			anim::Disabled());
	if (dt >= 1.) {
		a_value.finish();
	} else {
		a_value.update(dt, anim::linear);
	}
	emitUpdatedValue();
	return (dt < 1.);
}

bool PlaybackProgress::availableTillAnimationCallback(float64 now) {
	const auto dt =
		PlaybackProgressRust::tdesktop_media_playback_progress_fraction(
			now,
			_availableTillAnimation.started(),
			kPlaybackAnimationDurationMs,
			anim::Disabled());
	if (dt >= 1.) {
		a_availableTill.finish();
	} else {
		a_availableTill.update(dt, anim::linear);
	}
	emitUpdatedValue();
	return (dt < 1.);
}

void PlaybackProgress::emitUpdatedValue() {
	if (_valueChanged) {
		const auto value = a_value.current();
		const auto availableTill = a_availableTill.current();
		_valueChanged(value, std::max(value, availableTill));
	}
}

} // namespace View
} // namespace Media
