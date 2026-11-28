#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::MessageBarBridge {

struct Transition {
	std::int32_t body;
	std::int32_t direction;
	bool imageChanged;
	bool bodyChanged;
	bool stopBar;
	bool moveBar;
};

struct Rect {
	std::int32_t x, y, width, height;
};

struct BarState {
	double scroll, size, skip, offset;
};

struct BarWindow {
	double activeFrom, activeTill, single;
	std::int32_t from, till, fullHeight;
};

struct BarSegment {
	double top, partFrom, partTill;
	bool active, overlay;
};

extern "C" {
Transition tdesktop_message_bar_transition(
	std::int32_t currentBody,
	std::int32_t fromIndex,
	std::int32_t toIndex,
	bool countChanged,
	bool titleChanged,
	bool textChanged,
	bool previewChanged,
	bool previewPresenceChanged,
	std::size_t same,
	std::size_t oldLength,
	std::size_t newLength);
bool tdesktop_message_bar_split_title(
	std::size_t same,
	std::size_t oldLength,
	std::size_t newLength);

Rect tdesktop_message_bar_image_rect(
	std::int32_t skip, std::int32_t height, std::int32_t preview);
Rect tdesktop_message_bar_body_rect(
	std::int32_t width, std::int32_t height, std::int32_t skip,
	std::int32_t preview, std::int32_t top, std::int32_t right,
	bool withImage, Rect margins);
Rect tdesktop_message_bar_title_rect(
	Rect body, std::int32_t height, std::int32_t left, std::int32_t right);
Rect tdesktop_message_bar_text_rect(Rect body, std::int32_t titleHeight);
std::int32_t tdesktop_message_bar_center(std::int32_t extent, std::int32_t size);

BarState tdesktop_message_bar_state(
	std::int32_t index, std::int32_t count, std::int32_t line, std::int32_t height);
BarWindow tdesktop_message_bar_window(
	BarState state, double scroll, double offset,
	std::int32_t count, std::int32_t height, std::int32_t barSkip);
BarSegment tdesktop_message_bar_segment(
	BarWindow window, std::int32_t index, double scroll, double size, std::int32_t line);
std::int32_t tdesktop_message_bar_gradient_size(double segmentSize);
}

} // namespace Ui::MessageBarBridge
