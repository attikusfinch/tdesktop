/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <stdint.h>

struct TgStreamingPartsQueue;
struct TgStreamingRequestStats;

extern "C" {

// Handles are owned by C++. Clone accepts a null (moved-from) handle.
// All other operations require a live handle. Output pointers are writable.
TgStreamingPartsQueue *tg_streaming_queue_new();
TgStreamingPartsQueue *tg_streaming_queue_clone(const TgStreamingPartsQueue *queue);
void tg_streaming_queue_free(TgStreamingPartsQueue *queue);
bool tg_streaming_queue_add(TgStreamingPartsQueue *queue, int64_t value);
bool tg_streaming_queue_remove(TgStreamingPartsQueue *queue, int64_t value);
bool tg_streaming_queue_empty(const TgStreamingPartsQueue *queue);
bool tg_streaming_queue_front(const TgStreamingPartsQueue *queue, int64_t *value);
bool tg_streaming_queue_take(TgStreamingPartsQueue *queue, int64_t *value);
void tg_streaming_queue_clear(TgStreamingPartsQueue *queue);
void tg_streaming_queue_reset_priorities(TgStreamingPartsQueue *queue);
// Emits ascending values synchronously after removing them from the queue.
void tg_streaming_queue_take_range(
	TgStreamingPartsQueue *queue,
	int64_t from,
	int64_t till,
	void *context,
	void (*callback)(void *, int64_t));
bool tg_streaming_part_valid(
	int64_t offset,
	int64_t length,
	int64_t size,
	int64_t partSize,
	int64_t failedOffset);

TgStreamingRequestStats *tg_streaming_stats_new();
void tg_streaming_stats_free(TgStreamingRequestStats *stats);
void tg_streaming_stats_start(
	TgStreamingRequestStats *stats,
	int64_t offset,
	int64_t firstTime,
	int64_t start);
bool tg_streaming_stats_finish(
	TgStreamingRequestStats *stats,
	int64_t offset,
	int64_t time);
int64_t tg_streaming_stats_check_delay(
	const TgStreamingRequestStats *stats,
	int64_t time,
	int64_t interval,
	int64_t window);
bool tg_streaming_stats_estimate(
	TgStreamingRequestStats *stats,
	int64_t time,
	int64_t window,
	int64_t partSize,
	int32_t *bytesPerSecond,
	bool *unreliable);

} // extern "C"
