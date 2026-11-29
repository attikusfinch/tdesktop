/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "storage/file_download.h"
#include "storage/file_download_rust.h"

#include "apiwrap.h"
#include "base/bytes.h"
#include "core/application.h"
#include "core/crash_reports.h"
#include "core/file_location.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "mainwindow.h"
#include "platform/platform_file_utilities.h"
#include "storage/file_download_mtproto.h"
#include "storage/file_download_web.h"
#include "storage/storage_account.h"

using namespace FileDownloadRust;

namespace {

constexpr char kPartialPrefix[] = "partial:";
constexpr auto kPartialPrefixSize = int(sizeof(kPartialPrefix) - 1);

[[nodiscard]] QByteArray OwningBytes(const QByteArray &data) {
	// QByteArray::fromRawData() makes an array whose bytes live outside its
	// own refcounted block, and every copy of it keeps pointing there, so it
	// dangles once those bytes are freed. Qt marks such an array by leaving
	// its allocated capacity at zero, while an array that owns its block
	// always reports a capacity of at least size(), so only a borrowing one
	// can report capacity() < size(). Measured on Qt 5.15.19 and 6.11.1.
	return (data.capacity() < data.size())
		? QByteArray(data.constData(), data.size())
		: data;
}

class FromMemoryLoader final : public FileLoader {
public:
	FromMemoryLoader(
		not_null<Main::Session*> session,
		const QByteArray &data,
		const QString &toFile,
		int64 loadSize,
		int64 fullSize,
		LocationType locationType,
		LoadToCacheSetting toCache,
		LoadFromCloudSetting fromCloud,
		bool autoLoading,
		uint8 cacheTag);

private:
	Storage::Cache::Key cacheKey() const override;
	std::optional<MediaKey> fileLocationKey() const override;
	void cancelHook() override;
	void startLoading() override;

	QByteArray _data;

};

FromMemoryLoader::FromMemoryLoader(
	not_null<Main::Session*> session,
	const QByteArray &data,
	const QString &toFile,
	int64 loadSize,
	int64 fullSize,
	LocationType locationType,
	LoadToCacheSetting toCache,
	LoadFromCloudSetting fromCloud,
	bool autoLoading,
	uint8 cacheTag
) : FileLoader(
	session,
	toFile,
	loadSize,
	fullSize,
	locationType,
	toCache,
	fromCloud,
	autoLoading,
	cacheTag)
, _data(data) {
}

Storage::Cache::Key FromMemoryLoader::cacheKey() const {
	return {};
}

std::optional<MediaKey> FromMemoryLoader::fileLocationKey() const {
	return std::nullopt;
}

void FromMemoryLoader::cancelHook() {
}

void FromMemoryLoader::startLoading() {
	finishWithBytes(_data);
}

} // namespace

FileLoader::FileLoader(
	not_null<Main::Session*> session,
	const QString &toFile,
	int64 loadSize,
	int64 fullSize,
	LocationType locationType,
	LoadToCacheSetting toCache,
	LoadFromCloudSetting fromCloud,
	bool autoLoading,
	uint8 cacheTag)
: _session(session)
, _cacheTag(cacheTag)
, _filename(toFile)
, _file(_filename)
, _toCache(toCache)
, _loadSize(loadSize)
, _fullSize(fullSize)
, _locationType(locationType)
, _downloadState(tdesktop_file_download_new(
	autoLoading,
	fromCloud == LoadFromLocalOnly)) {
	Expects(_loadSize <= _fullSize);
	Expects(!_filename.isEmpty() || (_fullSize <= Storage::kMaxFileInMemory));
}

FileLoader::~FileLoader() {
	Expects(_finished);
	tdesktop_file_download_drop(_downloadState);
}

bool FileLoader::loadingLocal() const {
	return tdesktop_file_download_loading_local(_downloadState);
}

bool FileLoader::autoLoading() const {
	return tdesktop_file_download_auto_loading(_downloadState);
}

Main::Session &FileLoader::session() const {
	return *_session;
}

void FileLoader::finishWithBytes(const QByteArray &data) {
	_data = OwningBytes(data);
	tdesktop_file_download_loaded(_downloadState);
	if (tdesktop_file_download_write_cached_file(
			!_filename.isEmpty(),
			_toCache == LoadToCacheAsWell)) {
		if (!_fileIsOpen) _fileIsOpen = _file.open(QIODevice::WriteOnly);
		if (!_fileIsOpen) {
			cancel(FailureReason::FileWriteFailure);
			return;
		}
		_file.seek(0);
		if (_file.write(_data) != qint64(_data.size())) {
			cancel(FailureReason::FileWriteFailure);
			return;
		}
	}

	_finished = true;
	if (_fileIsOpen) {
		_file.close();
		_fileIsOpen = false;
		Platform::File::PostprocessDownloaded(
			QFileInfo(_file).absoluteFilePath());
	}
	const auto session = _session;
	_updates.fire_done();
	session->notifyDownloaderTaskFinished();
}

QImage FileLoader::imageData() const {
	if (_imageData.isNull() && _locationType == UnknownFileLocation) {
		readImage();
	}
	return _imageData;
}

void FileLoader::readImage() const {
	const auto buffer = (_loadSize > 0 && _loadSize < _data.size())
		? QByteArray::fromRawData(_data.data(), _loadSize)
		: _data;
	auto read = Images::Read({ .content = buffer });
	if (!read.image.isNull()) {
		_imageData = std::move(read.image);
		_imageFormat = read.format;
	}
}

Data::FileOrigin FileLoader::fileOrigin() const {
	return Data::FileOrigin();
}

float64 FileLoader::currentProgress() const {
	return _finished
		? 1.
		: !_loadSize
		? 0.
		: tdesktop_file_download_progress(currentOffset(), _loadSize);
}

bool FileLoader::setFileName(const QString &fileName) {
	if (_toCache != LoadToCacheAsWell || !_filename.isEmpty()) {
		return fileName.isEmpty() || (fileName == _filename);
	}
	_filename = fileName;
	_file.setFileName(_filename);
	return true;
}

void FileLoader::permitLoadFromCloud() {
	tdesktop_file_download_permit_cloud(_downloadState);
}

void FileLoader::increaseLoadSize(int64 size, bool autoLoading) {
	Expects(tdesktop_file_download_can_increase(_loadSize, _fullSize, size));

	_loadSize = size;
	tdesktop_file_download_set_auto_loading(_downloadState, autoLoading);
}

void FileLoader::notifyAboutProgress() {
	_updates.fire({});
}

void FileLoader::localLoaded(
		const StorageImageSaved &result,
		const QByteArray &imageFormat,
		const QImage &imageData) {
	_localLoading = nullptr;
	const auto action = tdesktop_file_download_cache_result(
		_downloadState,
		result.data.size(),
		result.data.startsWith(kPartialPrefix),
		_loadSize);
	if (action == CacheResult::Miss) {
		start();
		return;
	}
	if (action == CacheResult::Resume) {
		if (checkForOpen()) {
			startLoadingWithPartial(result.data);
		}
		return;
	}
	if (!imageData.isNull()) {
		_imageFormat = imageFormat;
		_imageData = imageData;
	}
	finishWithBytes((action == CacheResult::CompletePartial)
		? QByteArray::fromRawData(
			result.data.data() + kPartialPrefixSize,
			result.data.size() - kPartialPrefixSize)
		: result.data);
}

void FileLoader::start() {
	if (_finished || tryLoadLocal()) {
		return;
	} else if (tdesktop_file_download_local_only(_downloadState)) {
		cancel();
		return;
	}

	if (checkForOpen()) {
		startLoading();
	}
}

bool FileLoader::checkForOpen() {
	if (!tdesktop_file_download_open_for_stream(
			!_filename.isEmpty(),
			_toCache == LoadToFileOnly,
			_fileIsOpen)) {
		return true;
	}
	_fileIsOpen = _file.open(QIODevice::WriteOnly);
	if (_fileIsOpen) {
		return true;
	}
	cancel(FailureReason::FileWriteFailure);
	return false;
}

void FileLoader::loadLocal(const Storage::Cache::Key &key) {
	const auto readImage = (_locationType != AudioFileLocation);
	auto done = [=, guard = _localLoading.make_guard()](
			QByteArray &&value,
			QImage &&image,
			QByteArray &&format) mutable {
		crl::on_main(std::move(guard), [
			=,
			value = std::move(value),
			image = std::move(image),
			format = std::move(format)
		]() mutable {
			localLoaded(
				StorageImageSaved(std::move(value)),
				format,
				std::move(image));
		});
	};
	_session->data().cache().get(key, [=, callback = std::move(done)](
			QByteArray &&value) mutable {
		if (readImage && !value.startsWith(kPartialPrefix)) {
			crl::async([
				value = std::move(value),
				done = std::move(callback)
			]() mutable {
				auto read = Images::Read({ .content = value });
				if (!read.image.isNull()) {
					done(
						std::move(value),
						std::move(read.image),
						std::move(read.format));
				} else {
					done(std::move(value), {}, {});
				}
			});
		} else {
			callback(std::move(value), {}, {});
		}
	});
}

bool FileLoader::tryLoadLocal() {
	switch (tdesktop_file_download_local_action(
			_downloadState,
			_toCache == LoadToCacheAsWell)) {
	case LocalAction::Skip: return false;
	case LocalAction::Wait: return true;
	case LocalAction::Bypass: break;
	case LocalAction::Lookup: {
		const auto key = cacheKey();
		if (key.low || key.high) {
			loadLocal(key);
			notifyAboutProgress();
		}
	} break;
	}
	return tdesktop_file_download_wait_local(
		_downloadState,
		bool(_localLoading),
		_finished);
}

void FileLoader::cancel() {
	cancel(FailureReason::NoFailure);
}

void FileLoader::cancel(FailureReason fail) {
	const auto started = tdesktop_file_download_started(currentOffset());

	cancelHook();

	_cancelled = true;
	_finished = true;
	if (_fileIsOpen) {
		_file.close();
		_fileIsOpen = false;
		_file.remove();
	}
	_data = QByteArray();

	const auto weak = base::make_weak(this);
	if (fail != FailureReason::NoFailure) {
		_updates.fire_error_copy({ fail, started });
	} else {
		_updates.fire_done();
	}
	if (weak) {
		_filename = QString();
		_file.setFileName(_filename);
	}
}

int64 FileLoader::currentOffset() const {
	return tdesktop_file_download_offset(
		_downloadState,
		_fileIsOpen ? _file.size() : _data.size());
}

bool FileLoader::writeResultPart(int64 offset, bytes::const_span buffer) {
	Expects(!_finished);

	if (buffer.empty()) {
		return true;
	}
	if (_fileIsOpen) {
		tdesktop_file_download_part(
			_downloadState, _file.size(), offset, buffer.size());
		_file.seek(offset);
		if (_file.write(reinterpret_cast<const char*>(buffer.data()), buffer.size()) != qint64(buffer.size())) {
			cancel(FailureReason::FileWriteFailure);
			return false;
		}
		return true;
	}
	_data.reserve(offset + buffer.size());
	const auto action = tdesktop_file_download_part(
		_downloadState, _data.size(), offset, buffer.size());
	if (action == PartAction::FillGap) {
		_data.resize(offset);
	}
	if (action != PartAction::Overwrite) {
		_data.append(reinterpret_cast<const char*>(buffer.data()), buffer.size());
	} else {
		if (int64(offset + buffer.size()) > _data.size()) {
			_data.resize(offset + buffer.size());
		}
		const auto dst = bytes::make_detached_span(_data).subspan(
			offset,
			buffer.size());
		bytes::copy(dst, buffer);
	}
	return true;
}

QByteArray FileLoader::readLoadedPartBack(int64 offset, int size) {
	Expects(offset >= 0 && size > 0);

	if (_fileIsOpen) {
		if (_file.openMode() == QIODevice::WriteOnly) {
			_file.close();
			_fileIsOpen = _file.open(QIODevice::ReadWrite);
			if (!_fileIsOpen) {
				cancel(FailureReason::FileWriteFailure);
				return QByteArray();
			}
		}
		if (!_file.seek(offset)) {
			return QByteArray();
		}
		auto result = _file.read(size);
		return (result.size() == size) ? result : QByteArray();
	}
	return (offset + size <= _data.size())
		? _data.mid(offset, size)
		: QByteArray();
}

bool FileLoader::finalizeResult() {
	Expects(!_finished);

	if (!tdesktop_file_download_complete(_downloadState)) {
		cancel(FailureReason::OtherFailure);
		return false;
	}
	if (tdesktop_file_download_write_cached_file(
			!_filename.isEmpty(),
			_toCache == LoadToCacheAsWell)) {
		if (!_fileIsOpen) {
			_fileIsOpen = _file.open(QIODevice::WriteOnly);
		}
		_file.seek(0);
		if (!_fileIsOpen || _file.write(_data) != qint64(_data.size())) {
			cancel(FailureReason::FileWriteFailure);
			return false;
		}
	}

	_finished = true;
	if (_fileIsOpen) {
		_file.close();
		_fileIsOpen = false;
		Platform::File::PostprocessDownloaded(
			QFileInfo(_file).absoluteFilePath());
	}
	if (tdesktop_file_download_cache_missed(_downloadState)) {
		if (const auto key = fileLocationKey()) {
			if (!_filename.isEmpty()) {
				_session->local().writeFileLocation(
					*key,
					Core::FileLocation(_filename));
			}
		}
		const auto key = cacheKey();
		if (tdesktop_file_download_store_cache(
				_toCache == LoadToCacheAsWell,
				_data.size(),
				Storage::kMaxFileInMemory,
				key.low || key.high)) {
			const auto partial = tdesktop_file_download_partial(
				_data.size(),
				_fullSize);
			_session->data().cache().put(
				cacheKey(),
				Storage::Cache::Database::TaggedValue(
					base::duplicate(partial ? (kPartialPrefix + _data) : _data),
					_cacheTag));
		}
	}
	const auto session = _session;
	_updates.fire_done();
	session->notifyDownloaderTaskFinished();
	return true;
}

std::unique_ptr<FileLoader> CreateFileLoader(
		not_null<Main::Session*> session,
		const DownloadLocation &location,
		Data::FileOrigin origin,
		const QString &toFile,
		int64 loadSize,
		int64 fullSize,
		LocationType locationType,
		LoadToCacheSetting toCache,
		LoadFromCloudSetting fromCloud,
		bool autoLoading,
		uint8 cacheTag) {
	auto result = std::unique_ptr<FileLoader>();
	v::match(location.data, [&](const StorageFileLocation &data) {
		result = std::make_unique<mtpFileLoader>(
			session,
			data,
			origin,
			locationType,
			toFile,
			loadSize,
			fullSize,
			toCache,
			fromCloud,
			autoLoading,
			cacheTag);
	}, [&](const WebFileLocation &data) {
		result = std::make_unique<mtpFileLoader>(
			session,
			data,
			loadSize,
			fullSize,
			fromCloud,
			autoLoading,
			cacheTag);
	}, [&](const GeoPointLocation &data) {
		result = std::make_unique<mtpFileLoader>(
			session,
			data,
			loadSize,
			fullSize,
			fromCloud,
			autoLoading,
			cacheTag);
	}, [&](const PlainUrlLocation &data) {
		result = std::make_unique<webFileLoader>(
			session,
			data.url,
			toFile,
			fromCloud,
			autoLoading,
			cacheTag);
	}, [&](const AudioAlbumThumbLocation &data) {
		result = std::make_unique<mtpFileLoader>(
			session,
			data,
			loadSize,
			fullSize,
			fromCloud,
			autoLoading,
			cacheTag);
	}, [&](const InMemoryLocation &data) {
		result = std::make_unique<FromMemoryLoader>(
			session,
			data.bytes,
			toFile,
			loadSize,
			fullSize,
			locationType,
			toCache,
			LoadFromCloudOrLocal,
			autoLoading,
			cacheTag);
	});

	Ensures(result != nullptr);
	return result;
}
