/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace WebFileDownloadRust {

struct State;

struct Enqueue {
	std::int32_t timeoutMs;
	std::int32_t next;
};

enum class Response : std::int32_t { Ignore, Redirect, BadStatus, BadSize, Read };
struct Progress {
	Response response;
	std::int64_t total;
};

enum class Redirect : std::int32_t { Invalid, Exhausted, Follow };
enum class Delivery : std::int32_t {
	TooLarge,
	Progress,
	Finished,
	ProgressAndFinished,
};

extern "C" {
State *tdesktop_web_download_new();
void tdesktop_web_download_drop(State *state);
Enqueue tdesktop_web_download_enqueue(State *state, std::int32_t id, bool valid);
void tdesktop_web_download_reset(State *state);
std::int32_t tdesktop_web_download_remove(
	State *state, std::int32_t id, bool cancel);
Progress tdesktop_web_download_progress(
	std::int32_t status,
	std::int64_t ready,
	std::int64_t total,
	bool hasOriginal,
	std::int64_t original,
	bool tracked);
Redirect tdesktop_web_download_redirect(State *state, std::int32_t id, bool valid);
Delivery tdesktop_web_download_deliver(
	bool stream,
	std::int64_t ready,
	std::int64_t total,
	std::int64_t buffered,
	std::int64_t memoryLimit);
}

} // namespace WebFileDownloadRust
