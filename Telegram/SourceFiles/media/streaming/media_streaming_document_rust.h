/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Media::Streaming {

struct QualityDescriptor;

namespace DocumentRust {

enum class QualityCheck : std::int32_t { Higher, Lower, HigherThenLower };

struct QualityState {
	std::int64_t duration;
	std::int64_t position;
	std::int64_t receivedTill;
	std::int64_t fileSize;
	double playbackSpeed;
	std::int32_t bytesPerSecond;
	bool unreliable;
	bool waiting;
	bool radialAnimating;
};

struct WaitingAction {
	std::int64_t delay;
	std::int64_t fadeDuration;
	bool cancelTimer;
};

extern "C" {
// Returns -1 for an invalid file size on an eligible quality check.
std::int64_t tg_streaming_document_quality(
	QualityCheck check,
	QualityState state,
	const QualityDescriptor *qualities,
	std::size_t count);
WaitingAction tg_streaming_document_waiting_change(
	bool wasWaiting,
	bool waiting,
	bool radialAnimating);
bool tg_streaming_document_waiting_active(bool waiting, bool fading);

} // extern "C"
} // namespace DocumentRust
} // namespace Media::Streaming
