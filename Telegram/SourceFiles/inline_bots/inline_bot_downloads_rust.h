/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace InlineBots::Rust {

enum class DownloadEvent : std::uint8_t {
	Start,
	Progress,
	Fail,
	Done,
	Cancel,
};

enum class DownloadEffect : std::uint8_t {
	Wait,
	Update,
	Fail,
	Remove,
};

struct DownloadTransition {
	DownloadEffect effect;
	bool loading;
	bool failed;
};

enum class DownloadAction : std::uint8_t {
	Ignore,
	Open,
	Retry,
	Cancel,
};

extern "C" DownloadTransition tdesktop_inline_download_transition(
	DownloadEvent event,
	std::int64_t total,
	std::int64_t ready);

extern "C" DownloadAction tdesktop_inline_download_action(
	std::int32_t action);

} // namespace InlineBots::Rust
