/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/editor_message_video.h"
#include "editor/editor_message_video_rust.h"

#include "core/mime_type.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_groups.h"
#include "data/data_media_types.h"
#include "data/data_session.h"
#include "data/data_streaming.h"
#include "editor/video/video_clip.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "media/media_video_encode.h"
#include "storage/storage_media_prepare.h"
#include "storage/streamed_file_downloader.h"
#include "ui/image/image_prepare.h"

#include <QtCore/QTemporaryFile>

namespace Editor {
using namespace MessageVideoRust;

namespace {

constexpr auto kMaxExtensionLength = 5;

[[nodiscard]] QString VideoExtension(not_null<DocumentData*> document) {
	const auto extension = Core::FileExtension(document->filename());
	const auto valid = !extension.isEmpty()
		&& (extension.size() <= kMaxExtensionLength)
		&& ranges::all_of(extension, [](QChar ch) {
			return ch.isLetterOrNumber();
		});
	return valid ? extension : u"mp4"_q;
}

[[nodiscard]] std::shared_ptr<const QString> MakeTempVideo(
		not_null<DocumentData*> document) {
	const auto fileTemplate = Media::Encode::TempFileTemplate(
		VideoExtension(document));
	if (fileTemplate.isEmpty()) {
		return nullptr;
	}
	auto temp = QTemporaryFile(fileTemplate);
	if (!temp.open()) {
		return nullptr;
	}
	temp.setAutoRemove(false);
	return std::shared_ptr<const QString>(
		new QString(temp.fileName()),
		[](const QString *path) {
			QFile::remove(*path);
			delete path;
		});
}

} // namespace

DocumentData *MessageVideo::Find(not_null<HistoryItem*> item) {
	const auto media = item->media();
	const auto document = media ? media->document() : nullptr;
	if (!document
		|| media->webpage()
		|| item->history()->owner().groups().find(item)) {
		return nullptr;
	}
	const auto video = document->isVideoFile()
		|| document->isGifv()
		|| document->isVideoMessage();
	return tdesktop_editor_message_video_eligible(
		video,
		document->size,
		Images::kReadBytesLimit) ? document : nullptr;
}

MessageVideo::MessageVideo(not_null<HistoryItem*> item)
: MessageVideo(Find(item), item->fullId(), Images::kReadBytesLimit) {
}

MessageVideo::MessageVideo(
	not_null<DocumentData*> document,
	Data::FileOrigin origin,
	int64 sizeLimit)
: _document(document)
, _origin(std::move(origin))
, _sizeLimit(sizeLimit) {
}

MessageVideo::~MessageVideo() {
	_lifetime.destroy();
	_loader = nullptr;
}

not_null<DocumentData*> MessageVideo::document() const {
	return _document;
}

void MessageVideo::load() {
	if (state() != State::Idle) {
		return;
	}
	_media = _document->createMediaView();
	const auto loaded = _media->loaded(true);
	switch (tdesktop_editor_message_video_load(
			loaded,
			!loaded && _document->loading())) {
	case LoadAction::ReadLocal: {
		const auto path = _document->filepath(true);
		readSource(path, path.isEmpty() ? _media->bytes() : QByteArray());
		return;
	}
	case LoadAction::WaitForDocument:
		waitForLoader();
		return;
	case LoadAction::Stream:
		break;
	}
	auto reader = _document->owner().streaming().sharedReader(
		_document,
		_origin,
		true);
	_temporaryPath = reader ? MakeTempVideo(_document) : nullptr;
	if (!_temporaryPath) {
		fail();
		return;
	}
	_loader = _document->createStreamedDownloader(
		std::move(reader),
		_origin,
		std::nullopt,
		*_temporaryPath,
		LoadToFileOnly,
		LoadFromCloudOrLocal,
		false);
	_loader->updates(
	) | rpl::on_next_error_done(
		[=] { _changes.fire({}); },
		[=](FileLoader::Error) {
			crl::on_main(base::make_weak(this), [=] { fail(); });
		},
		[=] { readSource(*_temporaryPath, QByteArray()); },
		_lifetime);
	_loader->start();
	_changes.fire({});
}

State MessageVideo::state() const {
	return tdesktop_editor_message_video_state(
		_loader != nullptr,
		_waiting,
		_reading,
		_source != nullptr,
		_failed);
}

bool MessageVideo::loading() const {
	const auto current = state();
	return current != State::Idle && current != State::Settled;
}

float64 MessageVideo::progress() const {
	switch (state()) {
	case State::Streaming: return _loader->currentProgress();
	case State::Waiting: return _document->progress();
	case State::Reading: return 1.;
	case State::Idle:
	case State::Settled: return 0.;
	}
	Unexpected("Message video state.");
}

std::shared_ptr<VideoClipSource> MessageVideo::source() const {
	return _source;
}

std::shared_ptr<const QString> MessageVideo::temporaryPath() const {
	return _temporaryPath;
}

rpl::producer<> MessageVideo::changes() const {
	return _changes.events();
}

void MessageVideo::waitForLoader() {
	_waiting = true;
	_document->owner().documentLoadProgress(
	) | rpl::filter([=](not_null<DocumentData*> document) {
		return document == _document;
	}) | rpl::on_next([=] {
		if (_document->loading()) {
			_changes.fire({});
			return;
		}
		_lifetime.destroy();
		_waiting = false;
		load();
	}, _lifetime);
	_changes.fire({});
}

void MessageVideo::readSource(
		const QString &path,
		const QByteArray &content) {
	_reading = true;
	const auto done = crl::guard(this, [=](
			Storage::PhotoEditorMedia &&media) {
		_reading = false;
		_loader = nullptr;
		const auto hasPath = !media.videoPath.isEmpty();
		const auto action = tdesktop_editor_message_video_read_finished(
			hasPath,
			!hasPath && !media.videoContent.isEmpty());
		if (action == ReadAction::Fail) {
			fail();
			return;
		}
		_source = std::make_shared<VideoClipSource>(VideoClipSource{
			.path = std::move(media.videoPath),
			.content = std::move(media.videoContent),
			.thumbnail = std::move(media.image),
			.duration = media.videoDuration,
			.hasAudio = media.videoHasAudio,
		});
		_changes.fire({});
	});
	crl::async([=, sizeLimit = _sizeLimit, temporary = _temporaryPath] {
		auto media = Storage::ReadPhotoEditorMedia(
			temporary ? *temporary : path,
			content,
			sizeLimit);
		crl::on_main([=, media = std::move(media)]() mutable {
			done(std::move(media));
		});
	});
}

void MessageVideo::fail() {
	_failed = true;
	_loader = nullptr;
	_changes.fire({});
}

} // namespace Editor
