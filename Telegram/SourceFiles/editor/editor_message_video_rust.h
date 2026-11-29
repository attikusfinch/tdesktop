/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::MessageVideoRust {

enum class State : std::uint8_t {
	Idle,
	Streaming,
	Waiting,
	Reading,
	Settled,
};

enum class LoadAction : std::uint8_t {
	ReadLocal,
	WaitForDocument,
	Stream,
};

enum class ReadAction : std::uint8_t {
	Fail,
	Publish,
};

extern "C" {

[[nodiscard]] bool tdesktop_editor_message_video_eligible(
	bool video,
	std::int64_t size,
	std::int64_t limit);
[[nodiscard]] State tdesktop_editor_message_video_state(
	bool hasLoader,
	bool waiting,
	bool reading,
	bool hasSource,
	bool failed);
[[nodiscard]] LoadAction tdesktop_editor_message_video_load(
	bool loaded,
	bool documentLoading);
[[nodiscard]] ReadAction tdesktop_editor_message_video_read_finished(
	bool hasPath,
	bool hasContent);

} // extern "C"
} // namespace Editor::MessageVideoRust
