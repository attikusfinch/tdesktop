/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace InlineBots::Rust {

enum class MediaAuto : std::uint8_t {
	Photo,
	Game,
	File,
	Reject,
	MissingDocument,
};

enum class AudioAttribute : std::uint8_t {
	Missing,
	Music,
	Voice,
};

inline constexpr auto kAnimationFilename = 1U << 0;
inline constexpr auto kAnimationMp4Filename = 1U << 1;
inline constexpr auto kAnimated = 1U << 2;
inline constexpr auto kMarkVoice = 1U << 3;
inline constexpr auto kAudioFilename = 1U << 4;

enum class Choose : std::uint8_t {
	Send,
	Wait,
	Load,
	Cancel,
};

} // namespace InlineBots::Rust

extern "C" {

std::uint8_t td_inline_bot_result_type(
	const char *data,
	std::size_t size,
	bool widget);
InlineBots::Rust::MediaAuto td_inline_bot_media_auto(
	std::uint8_t type,
	bool photo,
	bool document);
std::uint32_t td_inline_bot_adjust_attributes(
	std::uint8_t type,
	bool filename,
	bool animated,
	InlineBots::Rust::AudioAttribute audio,
	bool mp4,
	bool ogg);
InlineBots::Rust::Choose td_inline_bot_choose(
	bool gif,
	bool ready,
	bool usingThumbnail,
	bool loading);

} // extern "C"
