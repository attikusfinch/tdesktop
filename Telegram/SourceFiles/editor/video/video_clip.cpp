/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/video/video_clip.h"

#include "editor/video/video_clip_rust.h"

#include "editor/video/video_segment_player.h"
#include "editor/video/video_timeline.h"
#include "ui/image/image_prepare.h"

#include <QtCore/QFile>

namespace Editor {

VideoClip::VideoClip(
	std::shared_ptr<VideoClipSource> source,
	Fn<void()> repaint)
: _source(std::move(source))
, _player(std::make_unique<SegmentPlayer>(
	_source->path,
	_source->content)) {
	_player->repaints(
	) | rpl::on_next(std::move(repaint), _lifetime);
	_player->start();
	setTrim(_source->initialTrim);
	setVolume(_source->initialVolume);
}

VideoClip::~VideoClip() = default;

const std::shared_ptr<VideoClipSource> &VideoClip::source() const {
	return _source;
}

crl::time VideoClip::duration() const {
	return _source->duration;
}

not_null<SegmentPlayer*> VideoClip::player() const {
	return _player.get();
}

auto VideoClip::timelineFrames()
-> const std::shared_ptr<VideoTimelineFramesCache> & {
	if (!_timelineFrames) {
		_timelineFrames = std::make_shared<VideoTimelineFramesCache>();
	}
	return _timelineFrames;
}

VideoTrim VideoClip::trim() const {
	return _trim;
}

void VideoClip::setTrim(VideoTrim trim) {
	const auto bounded = VideoClipRust::tdesktop_editor_video_clip_trim(
		{ trim.from, trim.till },
		duration());
	trim = { bounded.from, bounded.till };
	if (_trim == trim) {
		return;
	}
	_trim = trim;
	_player->setSegment(_trim.from, _trim.till);
}

crl::time VideoClip::loopDuration() const {
	return VideoClipRust::tdesktop_editor_video_clip_loop_duration(
		{ _trim.from, _trim.till },
		duration());
}

bool VideoClip::hasAudio() const {
	return _source->hasAudio;
}

float64 VideoClip::volume() const {
	return _volume;
}

void VideoClip::setVolume(float64 volume) {
	_volume = VideoClipRust::tdesktop_editor_video_clip_volume(volume);
	_player->setVolume(_volume);
}

bool VideoClip::sounding() const {
	return VideoClipRust::tdesktop_editor_video_clip_sounding(
		hasAudio(),
		_volume);
}

void VideoClip::setSoundEnabled(bool enabled) {
	_player->setSound(VideoClipRust::tdesktop_editor_video_clip_sound_enabled(
		enabled,
		hasAudio()));
}

VideoClip::State VideoClip::state() const {
	return { .trim = _trim, .volume = _volume };
}

void VideoClip::restore(const State &state) {
	setTrim(state.trim);
	setVolume(state.volume);
}

bool VideoClip::animated() const {
	return hasContent() || _released;
}

bool VideoClip::hasContent() const {
	return !_source->path.isEmpty() || !_source->content.isEmpty();
}

QByteArray VideoClip::content() const {
	if (_source->path.isEmpty()) {
		return _source->content;
	}
	auto file = QFile(_source->path);
	if (file.size() > Images::kReadBytesLimit
		|| !file.open(QIODevice::ReadOnly)) {
		return QByteArray();
	}
	return file.readAll();
}

QImage VideoClip::frame(QSize size) {
	return _player->frame(size);
}

void VideoClip::stop() {
	if (!animated()) {
		return;
	}
	_released = true;
	_stopped = true;
	_player->stop();
}

void VideoClip::resume() {
	if (base::take(_stopped)) {
		_player->start();
	}
}

} // namespace Editor
