/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/video/video_timeline.h"

#include "editor/video/video_timeline_rust.h"
#include "media/media_video_frames.h"
#include "ui/painter.h"
#include "ui/rect.h"

#include "styles/style_editor.h"

namespace Editor {
namespace {

constexpr auto kDotDuration = crl::time(500);
constexpr auto kFramesFadeDuration = crl::time(200);
constexpr auto kReloadDelay = crl::time(150);

[[nodiscard]] VideoTimelineRust::FrameSet DescribeFrames(
		const VideoTimelineFrames &set) {
	return {
		.from = set.from,
		.span = set.span,
		.count = int(set.frames.size()),
		.width = set.box.width(),
		.height = set.box.height(),
	};
}

[[nodiscard]] TrimTimelineDescriptor TrimDescriptor(
		const VideoTimelineDescriptor &descriptor) {
	return {
		.duration = descriptor.duration,
		.maxDuration = descriptor.maxDuration,
		.minDuration = descriptor.minDuration,
		.from = descriptor.from,
		.till = descriptor.till,
		.cover = descriptor.cover,
		.trimOnly = descriptor.trimOnly,
	};
}

void PaintFramePart(
		QPainter &p,
		const QImage &frame,
		const QRect &target,
		int sourceLeft) {
	const auto ratio = frame.devicePixelRatio();
	p.drawImage(target, frame, QRect(
		int(base::SafeRound(sourceLeft * ratio)),
		0,
		int(base::SafeRound(target.width() * ratio)),
		frame.height()));
}

} // namespace

const VideoTimelineFrames *VideoTimelineFramesCache::find(
		Fn<bool(const VideoTimelineFrames &set)> matches) const {
	for (const auto &set : ranges::views::reverse(_sets)) {
		if (matches(set)) {
			return &set;
		}
	}
	return nullptr;
}

void VideoTimelineFramesCache::add(VideoTimelineFrames set) {
	_sets.push_back(std::move(set));
	if (VideoTimelineRust::tdesktop_video_timeline_cache_over_limit(_sets.size())) {
		_sets.erase(_sets.begin());
	}
}

int VideoTimelineFramesCache::size() const {
	return int(_sets.size());
}

VideoTimeline::VideoTimeline(
	not_null<Ui::RpWidget*> parent,
	VideoTimelineDescriptor descriptor)
: TrimTimeline(parent, TrimDescriptor(descriptor))
, _path(descriptor.path)
, _content(descriptor.content)
, _preview(std::move(descriptor.preview))
, _dimensions(descriptor.dimensions)
, _cache(descriptor.cache)
, _reloadTimer([=] { reloadFrames(); }) {
	sizeValue(
	) | rpl::filter([=](QSize size) {
		return !size.isEmpty();
	}) | rpl::on_next([=] {
		reloadFrames();
	}, lifetime());
}

VideoTimeline::~VideoTimeline() {
	if (_loading) {
		_loading->cancel->store(true);
	}
}

QPoint VideoTimeline::coverDot() const {
	return QPoint(
		xAt(cover()),
		VideoTimelineRust::tdesktop_video_timeline_cover_y(
			stripRect().y(),
			st::videoTimelinePlayheadOverflow,
			st::videoTimelinePlayheadOutline,
			st::videoTimelineDotSkip,
			st::videoTimelineDotActiveSize));
}

void VideoTimeline::headGrabChanged(bool grabbed) {
	_dotActive.start(
		[=] { update(); },
		grabbed ? 0. : 1.,
		grabbed ? 1. : 0.,
		kDotDuration,
		anim::easeOutQuint);
}

void VideoTimeline::visibleRangeChanged() {
	_reloadTimer.callOnce(kReloadDelay);
}

void VideoTimeline::reloadFrames() {
	const auto strip = stripRect();
	const auto height = strip.height();
	const auto [count, frameWidth] =
		VideoTimelineRust::tdesktop_video_timeline_strip(
			strip.width(),
			height,
			_dimensions.width(),
			_dimensions.height());
	if (!count) {
		return;
	}
	const auto from = visibleFrom();
	const auto span = visibleTill() - from;
	if (span <= 0) {
		return;
	}
	const auto wanted = VideoTimelineRust::FrameSet{
		.from = from,
		.span = span,
		.count = count,
		.width = frameWidth,
		.height = height,
	};
	const auto matches = [&](const VideoTimelineFrames &set) {
		return VideoTimelineRust::tdesktop_video_timeline_matches(
			wanted,
			DescribeFrames(set));
	};
	if (_loading && matches(_loading->set)) {
		return;
	} else if (_loading) {
		_loading->cancel->store(true);
		_loading = nullptr;
	}
	if (matches(_frames)) {
		return;
	}
	const auto cached = _cache ? _cache->find(matches) : nullptr;
	if (cached) {
		_frames = *cached;
		update();
		return;
	}
	_loading = std::make_unique<Loading>(Loading{
		.set = {
			.frames = std::vector<QImage>(count),
			.from = from,
			.span = span,
			.box = QSize(frameWidth, height),
		},
		.cancel = std::make_shared<std::atomic<bool>>(false),
	});

	auto positions = std::vector<crl::time>();
	positions.reserve(count);
	for (auto i = 0; i != count; ++i) {
		positions.push_back(
			VideoTimelineRust::tdesktop_video_timeline_sample(wanted, i));
	}
	const auto cancel = _loading->cancel;
	const auto path = _path;
	const auto content = _content;
	const auto box = _loading->set.box * style::DevicePixelRatio();
	crl::async([=, weak = base::make_weak(this)] {
		auto acceptFrame = [&](int index, QImage &&frame) {
			if (cancel->load()) {
				return false;
			}
			frame.setDevicePixelRatio(style::DevicePixelRatio());
			auto showFrame = [=, frame = std::move(frame)](
				) mutable {
				if (cancel->load()
					|| !_loading
					|| index >= int(_loading->set.frames.size())) {
					return;
				}
				_loading->set.frames[index] = std::move(frame);
				if (!_frames.frames.empty()
					|| _preview.isNull()) {
					update();
				}
			};
			crl::on_main(weak, std::move(showFrame));
			return true;
		};
		Media::Video::ExtractFrames(
			path,
			content,
			{
				.positions = positions,
				.box = box,
				.cover = true,
			},
			std::move(acceptFrame));
		auto finishLoading = [=] {
			if (cancel->load() || !_loading) {
				return;
			}
			const auto fade = _frames.frames.empty()
				&& !_preview.isNull()
				&& ranges::any_of(
					_loading->set.frames,
					[](const QImage &frame) {
						return !frame.isNull();
					});
			_frames = std::move(_loading->set);
			_loading = nullptr;
			if (_cache) {
				_cache->add(_frames);
			}
			if (fade) {
				_framesShown.start(
					[=] { update(); },
					0.,
					1.,
					kFramesFadeDuration,
					anim::linear);
			}
			update();
		};
		crl::on_main(weak, std::move(finishLoading));
	});
}

void VideoTimeline::paintStrip(QPainter &p, const QRect &strip) {
	p.fillRect(strip, st::videoTimelinePlaceholderBg);
	const auto initialPreview = _frames.frames.empty()
		&& !_preview.isNull();
	const auto opacity = _framesShown.value(1.);
	if (initialPreview || opacity < 1.) {
		const auto width = VideoTimelineRust::tdesktop_video_timeline_preview_width(
			strip.width(),
			_preview.size().scaled(
				strip.width(),
				strip.height(),
				Qt::KeepAspectRatio).width());
		p.save();
		p.setOpacity(p.opacity() * 0.35);
		for (auto x = strip.x(); x < rect::right(strip); x += width) {
			p.drawImage(
				QRect(x, strip.y(), width, strip.height()),
				_preview);
		}
		p.restore();
	}
	p.save();
	p.setOpacity(p.opacity() * opacity);
	paintFrames(p, strip, _frames);
	if (_loading && !initialPreview) {
		paintFrames(p, strip, _loading->set);
	}
	p.restore();
}

void VideoTimeline::paintFrames(
		QPainter &p,
		const QRect &strip,
		const VideoTimelineFrames &set) {
	const auto info = DescribeFrames(set);
	if (!info.count || info.span <= 0) {
		return;
	}
	const auto stripRight = rect::right(strip);
	for (auto i = 0; i != info.count; ++i) {
		const auto &frame = set.frames[i];
		if (frame.isNull()) {
			continue;
		}
		const auto left = xAt(
			VideoTimelineRust::tdesktop_video_timeline_boundary(info, i));
		const auto right = xAt(
			VideoTimelineRust::tdesktop_video_timeline_boundary(info, i + 1));
		const auto slot = VideoTimelineRust::tdesktop_video_timeline_slot(
			left,
			right,
			strip.x(),
			stripRight);
		if (!slot) {
			continue;
		}
		const auto tile = VideoTimelineRust::tdesktop_video_timeline_tile(
			slot,
			info.width);
		for (auto offset = 0; offset < slot; offset += tile.width) {
			PaintFramePart(
				p,
				frame,
				QRect(
					left + offset,
					strip.y(),
					std::min(tile.width, slot - offset),
					strip.height()),
				tile.sourceLeft);
		}
	}
}

void VideoTimeline::paintOverlay(QPainter &p) {
	if (trimOnly()) {
		return;
	}
	const auto strip = stripRect();
	const auto centre = coverDot();
	if (!VideoTimelineRust::tdesktop_video_timeline_cover_visible(
			centre.x(),
			strip.x(),
			rect::right(strip))) {
		return;
	}
	const auto active = _dotActive.value(draggingHead() ? 1. : 0.);
	const auto size = st::videoTimelineDotSize
		+ (st::videoTimelineDotActiveSize - st::videoTimelineDotSize)
			* active;
	p.setPen(Qt::NoPen);
	p.setBrush(st::videoTimelineDotFg);
	p.drawEllipse(QRectF(
		centre.x() - size / 2.,
		centre.y() - size / 2.,
		size,
		size));
}

} // namespace Editor
