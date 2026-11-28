/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Api::ChatLinksBridge {

enum class Result : std::uint8_t {
	Created,
	Edited,
	Deleted,
	Loaded,
	LoadFailed,
};

enum class Effect : std::uint8_t {
	Match,
	Find,
	Apply,
	Publish,
	Changed,
	Missing,
	Done,
	Failed,
};

extern "C" {
using ApplyEffect = bool(void *, Effect);
void td_business_chat_links_apply(
	Result result,
	void *context,
	ApplyEffect *apply);
} // extern "C"

// The callback is synchronous. Each invocation has its own context, including
// when publication or completion reenters ChatLinks.
template <typename Callback>
void Run(Result result, Callback callback) {
	td_business_chat_links_apply(
		result,
		&callback,
		[](void *context, Effect effect) {
			return (*static_cast<Callback*>(context))(effect);
		});
}

} // namespace Api::ChatLinksBridge
