/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::MessageSendingControllerRust {

enum class Launch : std::int32_t { Skip, TextFlight, Content };
enum class Media : std::int32_t { Other, Text, Sticker, Gif };
enum class Lift : std::int32_t { Ignore, Active, Pending };

using ReadFlag = bool (*)(const void *);
using ReadMedia = bool (*)(const void *, Media);

struct RevealStart {
	std::int32_t lift;
	std::int32_t held;
};

extern "C" [[nodiscard]] bool tdesktop_sending_controller_blocked(
	bool disabled, ReadFlag powerSaving);

extern "C" [[nodiscard]] bool tdesktop_sending_controller_pending_text(
	const void *entry, ReadFlag hasField);

extern "C" [[nodiscard]] bool tdesktop_sending_controller_skip_emoji(
	bool isolated, const void *view, ReadFlag customOnly);

extern "C" [[nodiscard]] Launch tdesktop_sending_controller_launch(
	bool ready, bool textFlightOnly, bool refused);

extern "C" [[nodiscard]] bool tdesktop_sending_controller_expected(
	Media type, const void *item, ReadFlag emptyText, ReadMedia matches);

extern "C" [[nodiscard]] bool tdesktop_sending_controller_too_wide(
	bool defaultMode, std::int32_t width, std::int32_t limit,
	const void *item, ReadFlag hasMedia);

extern "C" [[nodiscard]] std::int32_t tdesktop_sending_controller_held(
	std::int32_t lift);

extern "C" [[nodiscard]] RevealStart tdesktop_sending_controller_reveal_start(
	std::int32_t pendingLift, bool custom);

extern "C" [[nodiscard]] Lift tdesktop_sending_controller_lift(
	std::int32_t amount, bool active, bool custom, bool pending);

extern "C" [[nodiscard]] std::int32_t tdesktop_sending_controller_add_lift(
	std::int32_t current, std::int32_t amount);

extern "C" [[nodiscard]] std::int32_t tdesktop_sending_controller_text_x(
	std::int32_t edge, std::int32_t targetWidth,
	bool rtl);

extern "C" [[nodiscard]] double tdesktop_sending_controller_crop(
	std::int32_t width, std::int32_t scaledWidth, double progress,
	double threshold);

extern "C" [[nodiscard]] double tdesktop_sending_controller_alpha(
	double progress, double threshold);

extern "C" [[nodiscard]] double tdesktop_sending_controller_scale_offset(
	std::int32_t size, double scale, double remaining);

extern "C" [[nodiscard]] std::int32_t tdesktop_sending_controller_bubble_bottom(
	std::int32_t bottom, std::int32_t limit, std::int32_t height);

extern "C" [[nodiscard]] bool tdesktop_sending_controller_create_overlay(
	double progress, double threshold, bool text);

} // namespace Ui::MessageSendingControllerRust
