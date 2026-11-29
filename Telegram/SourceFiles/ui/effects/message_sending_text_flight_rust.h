/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::MessageSendingTextFlightRust {

using RoundPixel = std::int32_t (*)(double);

struct Rect {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};

struct Point {
	std::int32_t x;
	std::int32_t y;
};

struct Span {
	std::int32_t source;
	std::int32_t sourceSize;
	std::int32_t target;
	std::int32_t targetSize;
};

struct MorphLayout {
	Rect source;
	Rect from;
	Point cut;
	std::int32_t edgeRow;
};

struct Padding {
	std::int32_t left;
	std::int32_t right;
	std::int32_t top;
};

struct PaintSpans {
	Span column;
	Span rows[3];
};

struct ResizePlan {
	PaintSpans parts[9];
};

extern "C" [[nodiscard]] Rect tdesktop_message_sending_text_flight_ink(
	Rect ink,
	std::int32_t ratio);

extern "C" [[nodiscard]] bool tdesktop_message_sending_text_flight_scroll_eligible(
	std::int32_t hidden,
	std::int32_t top,
	std::int32_t line,
	std::int32_t descent);

extern "C" [[nodiscard]] bool tdesktop_message_sending_text_flight_too_tall(
	std::int32_t height,
	std::int32_t fieldMax);

extern "C" [[nodiscard]] bool tdesktop_message_sending_text_flight_simple(
	bool singleLine,
	std::int32_t textHeight,
	std::int32_t sourceHeight,
	std::int32_t line);

extern "C" [[nodiscard]] MorphLayout tdesktop_message_sending_text_flight_morph_layout(
	Rect source,
	Rect text,
	Rect bubble,
	Rect body,
	Rect info,
	std::int32_t infoWidth,
	std::int32_t radius,
	Padding padding,
	bool infoLeft,
	bool rtl);

extern "C" [[nodiscard]] ResizePlan tdesktop_message_sending_text_flight_resize(
	Rect source,
	Rect target,
	Point cut,
	Rect info,
	std::int32_t edgeRow);

extern "C" [[nodiscard]] double tdesktop_message_sending_text_flight_mix(
	double progress,
	double duration,
	double fadeDuration);

extern "C" [[nodiscard]] std::int32_t tdesktop_message_sending_text_flight_reveal(
	std::int32_t height,
	std::int32_t lift,
	std::int32_t lead,
	double rise,
	double progress,
	double duration,
	double fadeDuration,
	RoundPixel roundPixel);

extern "C" [[nodiscard]] Rect tdesktop_message_sending_text_flight_box(
	Rect from,
	Rect to,
	double progress,
	RoundPixel roundPixel);

extern "C" [[nodiscard]] std::int32_t tdesktop_message_sending_text_flight_target_y(
	std::int32_t y,
	std::int32_t top,
	std::int32_t bottom,
	std::int32_t height,
	std::int32_t padding);

extern "C" [[nodiscard]] Point tdesktop_message_sending_text_flight_offset(
	Point residual,
	double progress,
	double duration,
	double slideDuration,
	double rise,
	RoundPixel roundPixel);

extern "C" [[nodiscard]] Rect tdesktop_message_sending_text_flight_refresh_bounds(
	Rect bubble,
	Rect source,
	Rect text,
	Rect previous);

} // namespace Ui::MessageSendingTextFlightRust
