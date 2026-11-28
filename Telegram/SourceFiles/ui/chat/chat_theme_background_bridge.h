/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::ChatThemeBackgroundBridge {

struct Rotation {
	int angle;
	double progress;
};

struct Preparation {
	bool readImage;
	bool composePattern;
	bool setRatio;
	bool dim;
	bool checkMono;
	bool blur;
	bool gradient;
	bool useSingleColor;
};

struct Composition {
	bool tiled;
	bool regenerate;
	bool softLight;
	bool blackOverlay;
	bool waiting;
	bool symbols;
};

struct Rect {
	int x;
	int y;
	int width;
	int height;
};

struct Rects {
	Rect from;
	Rect to;
};

enum class Bubbles : int { None, Gradient, Darkened };
enum class ResizeAction : int { None, Sync, Schedule };
enum class CacheAction : int { Ignore, Retry, Apply };
enum class RotateAction : int { None, Apply, ReplaceGradient };

extern "C" {
Rotation td_chat_theme_rotation(std::size_t count, int rotation, int add);
int td_chat_theme_next_rotation(int rotation);
Preparation td_chat_theme_preparation(
	std::size_t count,
	bool pattern,
	bool hasImage,
	bool dark,
	int dimming,
	bool blurred,
	bool generate);
Composition td_chat_theme_composition(
	bool pattern,
	bool tile,
	bool image,
	bool gradient,
	int add,
	double opacity,
	bool symbols);
Rect td_chat_theme_preprocess_crop(int width, int height);
Rects td_chat_theme_crop(int fw, int fh, int iw, int ih);
ResizeAction td_chat_theme_resize_action(
	bool validArea,
	bool cached,
	bool gradient,
	bool sizeDiffers,
	bool requestedDiffers,
	bool timerActive,
	bool pending);
CacheAction td_chat_theme_cache_action(bool valid, bool matches);
bool td_chat_theme_retry_delay(std::int64_t elapsed);
bool td_chat_theme_fade(bool gradient, bool cached, bool disabled);
bool td_chat_theme_rotation_ready(
	bool saving,
	bool fading,
	bool timerActive,
	bool cached);
bool td_chat_theme_can_generate_next(
	bool nextPending,
	bool pending,
	bool hasNext,
	std::size_t count);
RotateAction td_chat_theme_rotate(bool fading, bool hasNext, bool sameSize);
Bubbles td_chat_theme_bubbles(std::size_t count, bool dark);
Rect td_chat_theme_tile_repeats(int width, int height);
std::uint32_t td_chat_theme_straight_average(
	const std::uint32_t *pixels,
	std::size_t width,
	std::size_t height,
	std::size_t stride);
bool td_chat_theme_is_mono(const std::uint32_t *pixels, std::size_t count);
void td_chat_theme_invert(std::uint32_t *pixels, std::size_t count);
} // extern "C"

} // namespace Ui::ChatThemeBackgroundBridge
