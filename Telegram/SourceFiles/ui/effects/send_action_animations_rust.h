/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::SendActionAnimationsRust {

using Ease = double (*)(double);

struct Timing {
	std::int64_t now;
	std::int64_t started;
	std::int32_t period;
	bool disabled;
};

struct Point {
	double x;
	double y;
};

struct Rect {
	double x;
	double y;
	double width;
	double height;
};

struct Dot {
	Point center;
	double radius;
};

struct TypingFrame {
	Dot dots[3];
};

struct Arc {
	Rect rect;
	double opacity;
};

struct RecordFrame {
	Arc arcs[4];
};

struct RoundFrame {
	Dot dot;
	double opacity;
};

struct UploadFrame {
	Point position;
	Point restore;
	double size;
	double opacity[3];
};

struct SpeakingFade {
	std::int64_t startStarted;
	std::int64_t finishStarted;
};

struct SpeakingFinish {
	std::int64_t finishStarted;
	bool finished;
};

struct SpeakingFrame {
	Rect bars[3];
	double radius;
};

struct Eye {
	double outWidth;
	double outHeight;
	double step;
	double inLeftOffset;
	double inRightOffset;
	double outXOffset;
	double inSize;
};

struct EyeRects {
	Rect outline;
	Rect pupil;
};

struct StickerFrame {
	EyeRects eyes[2];
};

extern "C" [[nodiscard]] TypingFrame tdesktop_send_action_animations_typing(
	Timing timing,
	std::int32_t x,
	std::int32_t y,
	Point offset,
	std::int32_t step,
	std::int32_t delay,
	std::int32_t half,
	std::int32_t small,
	std::int32_t large,
	double denominator,
	Ease easeOutCirc);

extern "C" [[nodiscard]] RecordFrame tdesktop_send_action_animations_record(
	Timing timing,
	std::int32_t x,
	std::int32_t y,
	std::int32_t offsetX,
	std::int32_t offsetY,
	std::int32_t step);

extern "C" [[nodiscard]] std::int32_t tdesktop_send_action_animations_round_period();

extern "C" [[nodiscard]] RoundFrame tdesktop_send_action_animations_round(
	Timing timing,
	bool disabled,
	std::int32_t x,
	std::int32_t y,
	std::int32_t offsetX,
	std::int32_t offsetY,
	std::int32_t radius);

extern "C" [[nodiscard]] UploadFrame tdesktop_send_action_animations_upload(
	Timing timing,
	std::int32_t x,
	std::int32_t y,
	Point offset,
	std::int32_t step,
	std::int32_t sizeNumerator,
	double denominator);

extern "C" [[nodiscard]] std::int32_t tdesktop_send_action_animations_speaking_period();

extern "C" [[nodiscard]] SpeakingFade tdesktop_send_action_animations_speaking_restart(
	SpeakingFade fade,
	std::int64_t now);

extern "C" [[nodiscard]] SpeakingFinish tdesktop_send_action_animations_speaking_finish(
	SpeakingFade fade,
	std::int64_t now);

extern "C" [[nodiscard]] SpeakingFrame tdesktop_send_action_animations_speaking(
	Timing timing,
	SpeakingFade fade,
	bool idle,
	std::int32_t x,
	std::int32_t y,
	std::int32_t badgeSize,
	std::int32_t numerator,
	double denominator);

extern "C" [[nodiscard]] StickerFrame tdesktop_send_action_animations_sticker(
	Timing timing,
	std::int32_t x,
	std::int32_t y,
	Eye eye,
	Ease easeInCirc,
	Ease easeOutCirc,
	Ease easeOutQuint);

} // namespace Ui::SendActionAnimationsRust
