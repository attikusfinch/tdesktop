/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::RoundCheckboxRust {

using SafeRound = std::int32_t (*)(double);

enum class Transition : std::int32_t {
	Keep,
	Stop,
	Start,
};

struct Point {
	std::int32_t x;
	std::int32_t y;
};

struct Square {
	Point origin;
	std::int32_t size;
};

struct SquareF {
	double x;
	double y;
	double size;
};

struct FramesSetup {
	std::int32_t count;
	bool prepareOuter;
};

struct CacheLayout {
	std::int32_t wideSize;
	std::int32_t skip;
};

struct CheckPaint {
	Square destination;
	std::int32_t pixelSize;
};

struct CheckFrame {
	Square outer;
	double checkWidth;
	SquareF cutout;
};

struct ImageFrame {
	Square photo;
	double opacity;
	bool drawOutline;
};

struct BadgeFrame {
	Point destination;
	std::int32_t logicalSize;
	std::int32_t pixelSize;
	bool rebuild;
};

enum class OutlineKind : std::int32_t {
	Default,
	Single,
	Segmented,
};

struct Outline {
	SquareF bounds;
	std::int32_t photoSize;
	OutlineKind kind;
};

extern "C" [[nodiscard]] Transition tdesktop_round_checkbox_transition(
	bool changed, bool normal, bool instant);
extern "C" [[nodiscard]] FramesSetup tdesktop_round_checkbox_frames_setup(
	std::int32_t duration, bool displayInactive);
extern "C" [[nodiscard]] std::int32_t tdesktop_round_checkbox_frame_index(
	double progress, std::int32_t count, SafeRound round);
extern "C" [[nodiscard]] CacheLayout tdesktop_round_checkbox_cache_layout(
	std::int32_t size);
extern "C" [[nodiscard]] SquareF tdesktop_round_checkbox_cache_ellipse(
	std::int32_t size, std::int32_t borderWidth, bool outer, bool displayInactive);
extern "C" [[nodiscard]] CheckPaint tdesktop_round_checkbox_paint(
	Point origin, std::int32_t size, std::int32_t dpr, double scale,
	SafeRound round);
extern "C" [[nodiscard]] CheckFrame tdesktop_round_checkbox_frame(
	std::int32_t size,
	std::int32_t borderWidth,
	bool displayInactive,
	std::int32_t index,
	std::int32_t count,
	double bgDuration,
	double fgDuration,
	SafeRound round);
extern "C" [[nodiscard]] BadgeFrame tdesktop_round_checkbox_badge_frame(
	Point origin,
	std::int32_t radius,
	std::int32_t added,
	std::int32_t dpr,
	std::int32_t cachedWidth);
extern "C" [[nodiscard]] ImageFrame tdesktop_round_checkbox_image_frame(
	Point origin,
	std::int32_t radius,
	std::int32_t targetRadius,
	bool animating,
	double selection,
	SafeRound round);
extern "C" [[nodiscard]] Outline tdesktop_round_checkbox_outline(
	Point origin,
	std::int32_t radius,
	std::int32_t extendTwice,
	std::int32_t outerWidth,
	bool rtl,
	std::int32_t segments);
extern "C" [[nodiscard]] Point tdesktop_round_checkbox_icon_position(
	Point origin,
	std::int32_t radius,
	std::int32_t selectWidth,
	std::int32_t checkSize);

} // namespace Ui::RoundCheckboxRust
