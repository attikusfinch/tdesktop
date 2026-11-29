/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Media::Encode::VideoTranscodeRust {

struct Size {
	std::int32_t width;
	std::int32_t height;
};

struct Rect {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};

struct DisplayPlan {
	Size target;
	std::int32_t rotation;
	bool bake;
};

struct SkipInfo {
	Size display;
	Size exact;
	std::int64_t duration;
	std::int64_t till;
	std::int64_t videoBitrate;
	double fps;
	double fpsLimit;
	std::int32_t rotation;
	std::int32_t targetShorter;
	bool validCodec;
	bool nonfullCrop;
	bool audioChanged;
};

struct Estimate {
	Size target;
	Size coded;
	std::int64_t from;
	std::int64_t till;
	std::int64_t duration;
	std::int64_t fileSize;
	std::int64_t videoBitrate;
	std::int64_t audioBitrate;
	double fps;
	double fpsLimit;
	std::int32_t audioChannels;
	std::int32_t audioFrequency;
	std::int32_t audioBitratePerChannel;
	bool bake;
	bool videoRemuxable;
	bool audioRemuxable;
	bool hasAudio;
	bool removeAudio;
	bool silentAudio;
};

extern "C" {
using Round = double (*)(double);
std::int32_t tg_video_transcode_normalize_angle(std::int32_t angle);
Size tg_video_transcode_even_size(Size size);
Size tg_video_transcode_downscaled_size(Size size, std::int32_t target, Round round);
DisplayPlan tg_video_transcode_display_plan(
	Size display,
	Size crop,
	Size exact,
	std::int32_t shorter,
	std::int32_t angle,
	bool cropped,
	bool flipped,
	bool hasCover,
	bool hasCanvas,
	Round round);
Rect tg_video_transcode_coded_crop(Rect crop, std::int32_t rotation, Size coded);
std::int64_t tg_video_transcode_duration(
	std::int64_t from,
	std::int64_t till,
	std::int64_t duration);
std::int32_t tg_video_transcode_target_bitrate(Size size, double fps);
double tg_video_transcode_sanitized_fps(double fps);
bool tg_video_transcode_can_skip(SkipInfo info);
std::int64_t tg_video_transcode_estimate(Estimate info, Round round);
}

} // namespace Media::Encode::VideoTranscodeRust
