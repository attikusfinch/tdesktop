/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/streaming/media_streaming_loader.h"

#include "media/streaming/media_streaming_parts_queue_ffi.h"

namespace Media::Streaming {

bool LoadedPart::valid(int64 size) const {
	return tg_streaming_part_valid(
		offset, bytes.size(), size, Loader::kPartSize, kFailedOffset);
}

PriorityQueue::PriorityQueue()
: _queue(tg_streaming_queue_new()) {
}

PriorityQueue::PriorityQueue(const PriorityQueue &other)
: _queue(tg_streaming_queue_clone(other._queue.get())) {
}

PriorityQueue &PriorityQueue::operator=(const PriorityQueue &other) {
	if (this != &other) {
		_queue.reset(tg_streaming_queue_clone(other._queue.get()));
	}
	return *this;
}

PriorityQueue::PriorityQueue(PriorityQueue &&other) noexcept = default;

PriorityQueue &PriorityQueue::operator=(PriorityQueue &&other) noexcept
	= default;

void PriorityQueue::Deleter::operator()(TgStreamingPartsQueue *queue) const {
	tg_streaming_queue_free(queue);
}

bool PriorityQueue::add(int64 value) {
	if (!_queue) {
		_queue.reset(tg_streaming_queue_new());
	}
	return tg_streaming_queue_add(_queue.get(), value);
}

bool PriorityQueue::remove(int64 value) {
	return _queue && tg_streaming_queue_remove(_queue.get(), value);
}

bool PriorityQueue::empty() const {
	return !_queue || tg_streaming_queue_empty(_queue.get());
}

std::optional<int64> PriorityQueue::front() const {
	auto value = int64_t(0);
	return _queue && tg_streaming_queue_front(_queue.get(), &value)
		? std::make_optional(int64(value))
		: std::nullopt;
}

std::optional<int64> PriorityQueue::take() {
	auto value = int64_t(0);
	return _queue && tg_streaming_queue_take(_queue.get(), &value)
		? std::make_optional(int64(value))
		: std::nullopt;
}

base::flat_set<int64> PriorityQueue::takeInRange(int64 from, int64 till) {
	auto result = base::flat_set<int64>();
	if (_queue) {
		tg_streaming_queue_take_range(
			_queue.get(), from, till, &result, [](void *context, int64_t value) {
				static_cast<base::flat_set<int64>*>(context)->emplace(value);
			});
	}
	return result;
}

void PriorityQueue::clear() {
	if (_queue) {
		tg_streaming_queue_clear(_queue.get());
	}
}

void PriorityQueue::resetPriorities() {
	if (_queue) {
		tg_streaming_queue_reset_priorities(_queue.get());
	}
}

} // namespace Media::Streaming
