/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/streaming/media_streaming_audio_track.h"

#include "media/streaming/media_streaming_audio_track_rust.h"

#include "media/audio/media_audio.h"
#include "media/audio/media_child_ffmpeg_loader.h"
#include "media/player/media_player_instance.h"
#include "media/streaming/media_streaming_utility.h"

namespace Media {
namespace Streaming {

AudioTrack::AudioTrack(
	const PlaybackOptions &options,
	Stream &&stream,
	AudioMsgId audioId,
	FnMut<void(const Information &)> ready,
	Fn<void(Error)> error)
: _options(options)
, _stream(std::move(stream))
, _audioId(audioId)
, _ready(std::move(ready))
, _error(std::move(error))
, _playPosition(options.position) {
	Expects(_stream.duration > 1);
	Expects(_stream.duration != kDurationUnavailable); // Not supported.
	Expects(_ready != nullptr);
	Expects(_error != nullptr);
	Expects(_audioId.externalPlayId() != 0);
}

int AudioTrack::streamIndex() const {
	// Thread-safe, because _stream.index is immutable.
	return _stream.index;
}

AVRational AudioTrack::streamTimeBase() const {
	return _stream.timeBase;
}

crl::time AudioTrack::streamDuration() const {
	return _stream.duration;
}

void AudioTrack::process(std::vector<FFmpeg::Packet> &&packets) {
	using namespace AudioTrackRust;
	switch (tg_streaming_audio_batch(
			packets.size(),
			!packets.empty() && packets.front().empty())) {
	case BatchAction::Ignore: return;
	case BatchAction::End:
		Assert(packets.size() == 1);
		_readTillEnd = true;
		break;
	case BatchAction::Decode: break;
	}
	for (auto i = begin(packets), e = end(packets); i != e; ++i) {
		if (initialized()) {
			mixerEnqueue(gsl::make_span(&*i, (e - i)));
			break;
		} else if (!tryReadFirstFrame(std::move(*i))) {
			_error(Error::InvalidData);
			break;
		}
	}
}

void AudioTrack::waitForData() {
	if (initialized()) {
		mixerForceToBuffer();
	}
}

bool AudioTrack::initialized() const {
	return !_ready;
}

bool AudioTrack::tryReadFirstFrame(FFmpeg::Packet &&packet) {
	if (ProcessPacket(_stream, std::move(packet)).failed()) {
		return false;
	}
	using namespace AudioTrackRust;
	while (true) {
		const auto error = ReadNextFrame(_stream);
		const auto position = error ? kTimeUnknown : FramePosition(_stream);
		switch (tg_streaming_audio_frame(
				error.code(),
				AVERROR_EOF,
				AVERROR(EAGAIN),
				_readTillEnd,
				bool(_initialSkippingFrame),
				position,
				kTimeUnknown,
				_options.position)) {
		case FrameAction::Fail: return false;
		case FrameAction::Wait: return true;
		case FrameAction::UseSkipped:
			_stream.decodedFrame = std::move(_initialSkippingFrame);
			return processFirstFrame();
		case FrameAction::Start:
			_startedPosition = position;
			return processFirstFrame();
		case FrameAction::Skip:
			_startedPosition = position;
			break;
		}

		// A backward seek can decode frames before the requested position.
		std::swap(_initialSkippingFrame, _stream.decodedFrame);
		if (!_stream.decodedFrame) {
			_stream.decodedFrame = FFmpeg::MakeFramePointer();
		}
	}
}

bool AudioTrack::processFirstFrame() {
	if (!FFmpeg::FrameHasData(_stream.decodedFrame.get())) {
		return false;
	}
	mixerInit();
	callReady();
	return true;
}

void AudioTrack::mixerInit() {
	Expects(!initialized());

	auto data = std::make_unique<ExternalSoundData>();
	data->frame = std::move(_stream.decodedFrame);
	data->codec = std::move(_stream.codec);
	data->duration = _stream.duration;
	data->speed = _options.speed;
	data->volume = _options.volume;

	Media::Player::mixer()->play(
		_audioId,
		std::move(data),
		_startedPosition);
}

void AudioTrack::callReady() {
	Expects(_ready != nullptr);

	auto data = AudioInformation();
	data.state.duration = _stream.duration;
	data.state.position = _startedPosition;
	data.state.receivedTill = AudioTrackRust::tg_streaming_audio_received(
		_readTillEnd,
		_stream.duration,
		_startedPosition);
	base::take(_ready)({ VideoInformation(), data });
}

void AudioTrack::mixerEnqueue(gsl::span<FFmpeg::Packet> packets) {
	Media::Player::mixer()->feedFromExternal({
		_audioId,
		packets
	});
}

void AudioTrack::mixerForceToBuffer() {
	Media::Player::mixer()->forceToBufferExternal(_audioId);
}

void AudioTrack::pause(crl::time time) {
	Expects(initialized());

	Media::Player::mixer()->pause(_audioId, true);
}

void AudioTrack::resume(crl::time time) {
	Expects(initialized());

	Media::Player::mixer()->resume(_audioId, true);
}

void AudioTrack::stop() {
	if (_audioId.externalPlayId()) {
		Media::Player::mixer()->stop(_audioId);
	}
}

void AudioTrack::setSpeed(float64 speed) {
	_options.speed = speed;
	Media::Player::mixer()->setSpeedFromExternal(_audioId, speed);
}

void AudioTrack::setVolume(float64 volume) {
	_options.volume = volume;
	Media::Player::mixer()->setVolumeFromExternal(_audioId, volume);
}

rpl::producer<> AudioTrack::waitingForData() const {
	return _waitingForData.events();
}

rpl::producer<crl::time> AudioTrack::playPosition() {
	Expects(_ready == nullptr);

	if (!_subscription) {
		_subscription = Media::Player::Updated(
		) | rpl::on_next([=](const AudioMsgId &id) {
			using namespace AudioTrackRust;
			using State = Media::Player::State;
			static_assert(int(State::Stopped) == 0x01
				&& int(State::StoppedAtEnd) == 0x02
				&& int(State::StoppedAtError) == 0x03
				&& int(State::StoppedAtStart) == 0x04
				&& int(State::Starting) == 0x08
				&& int(State::Playing) == 0x10
				&& int(State::Stopping) == 0x18
				&& int(State::Pausing) == 0x20
				&& int(State::Paused) == 0x28
				&& int(State::PausedAtEnd) == 0x30
				&& int(State::Resuming) == 0x38);
			if (id != _audioId) {
				return;
			}
			const auto state = Media::Player::mixer()->currentState(
				_audioId.type());
			if (state.id != _audioId) {
				// #TODO streaming later muted by other
				return;
			}
			switch (tg_streaming_audio_mixer_update(int(state.state))) {
			case MixerAction::Finish:
				_playPosition.reset();
				return;
			case MixerAction::Fail:
				_error(Error::InvalidData);
				return;
			case MixerAction::Publish:
				if (state.waitingForData) {
					_waitingForData.fire({});
				}
				_playPosition = tg_streaming_audio_position(
					state.position,
					state.frequency,
					_stream.duration);
				return;
			case MixerAction::Ignore: return;
			}
		});
	}
	return _playPosition.value();
}

AudioTrack::~AudioTrack() {
	stop();
}

} // namespace Streaming
} // namespace Media
