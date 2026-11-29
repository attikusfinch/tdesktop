/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/streaming/media_streaming_loader_mtproto.h"

#include "apiwrap.h"
#include "media/streaming/media_streaming_parts_queue_ffi.h"
#include "main/main_session.h"
#include "storage/cache/storage_cache_types.h"
#include "storage/streamed_file_downloader.h"

namespace Media {
namespace Streaming {
namespace {

constexpr auto kCheckStatsInterval = crl::time(1000);
constexpr auto kInitialStatsWait = 5 * crl::time(1000);

} // namespace

LoaderMtproto::LoaderMtproto(
	not_null<Storage::DownloadManagerMtproto*> owner,
	const StorageFileLocation &location,
	int64 size,
	Data::FileOrigin origin)
: DownloadMtprotoTask(owner, location, origin)
, _size(size)
, _api(&api().instance())
, _stats(tg_streaming_stats_new())
, _statsTimer([=] { checkStats(); }) {
}

void LoaderMtproto::StatsDeleter::operator()(
		TgStreamingRequestStats *stats) const {
	tg_streaming_stats_free(stats);
}

Storage::Cache::Key LoaderMtproto::baseCacheKey() const {
	return v::get<StorageFileLocation>(
		location().data
	).bigFileBaseCacheKey();
}

int64 LoaderMtproto::size() const {
	return _size;
}

void LoaderMtproto::load(int64 offset) {
	crl::on_main(this, [=] {
		if (_downloader) {
			auto bytes = _downloader->readLoadedPart(offset);
			if (!bytes.isEmpty()) {
				cancelForOffset(offset);
				_parts.fire({ offset, std::move(bytes) });
				return;
			}
		}
		if (haveSentRequestForOffset(offset)) {
			return;
		} else if (_requested.add(offset)) {
			addToQueueWithPriority();
		}
	});
}

void LoaderMtproto::addToQueueWithPriority() {
	addToQueue(_priority);
}

bool LoaderMtproto::havePendingWork() const {
	return !_requested.empty() || haveSentRequests();
}

void LoaderMtproto::stop() {
	crl::on_main(this, [=] {
		cancelAllRequests();
		_requested.clear();
		removeFromQueue();
	});
}

void LoaderMtproto::tryRemoveFromQueue() {
	crl::on_main(this, [=] {
		if (!havePendingWork()) {
			removeFromQueue();
		}
	});
}

void LoaderMtproto::cancel(int64 offset) {
	crl::on_main(this, [=] {
		cancelForOffset(offset);
	});
}

void LoaderMtproto::cancelForOffset(int64 offset) {
	if (haveSentRequestForOffset(offset)) {
		cancelRequestForOffset(offset);
		if (!_requested.empty()) {
			addToQueueWithPriority();
		}
	} else {
		_requested.remove(offset);
	}
}

void LoaderMtproto::attachDownloader(
		not_null<Storage::StreamedFileDownloader*> downloader) {
	_downloader = downloader;
}

void LoaderMtproto::clearAttachedDownloader() {
	_downloader = nullptr;
}

void LoaderMtproto::resetPriorities() {
	crl::on_main(this, [=] {
		_requested.resetPriorities();
	});
}

void LoaderMtproto::setPriority(int priority) {
	if (_priority == priority) {
		return;
	}
	_priority = priority;
	if (havePendingWork()) {
		addToQueueWithPriority();
	} else {
		removeFromQueue();
	}
}

bool LoaderMtproto::readyToRequest() const {
	return !_requested.empty();
}

int64 LoaderMtproto::takeNextRequestOffset() {
	const auto offset = _requested.take();
	Assert(offset.has_value());

	const auto time = crl::now();
	tg_streaming_stats_start(_stats.get(), *offset, time, crl::now());

	Ensures(offset.has_value());
	return *offset;
}

bool LoaderMtproto::feedPart(int64 offset, const QByteArray &bytes) {
	const auto time = crl::now();
	if (tg_streaming_stats_finish(_stats.get(), offset, time)
		&& !_statsTimer.isActive()) {
		_statsTimer.callOnce(tg_streaming_stats_check_delay(
			_stats.get(), time, kCheckStatsInterval, kInitialStatsWait));
	}
	_parts.fire({ offset, bytes });
	return true;
}

void LoaderMtproto::cancelOnFail() {
	_parts.fire({ LoadedPart::kFailedOffset });
}

rpl::producer<LoadedPart> LoaderMtproto::parts() const {
	return _parts.events();
}

rpl::producer<SpeedEstimate> LoaderMtproto::speedEstimate() const {
	return _speedEstimate.events();
}

void LoaderMtproto::checkStats() {
	auto bytesPerSecond = int32_t(0);
	auto unreliable = false;
	if (tg_streaming_stats_estimate(
			_stats.get(),
			crl::now(),
			kInitialStatsWait,
			Storage::kDownloadPartSize,
			&bytesPerSecond,
			&unreliable)) {
		_speedEstimate.fire({
			.bytesPerSecond = bytesPerSecond,
			.unreliable = unreliable,
		});
	}
}

} // namespace Streaming
} // namespace Media
