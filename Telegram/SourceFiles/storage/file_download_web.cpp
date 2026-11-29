/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "storage/file_download_web.h"

#include "storage/file_download_web_rust.h"

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "storage/cache/storage_cache_types.h"

#include <QtNetwork/QAuthenticator>

namespace {

using namespace WebFileDownloadRust;

std::weak_ptr<WebLoadManager> GlobalLoadManager;

[[nodiscard]] std::shared_ptr<WebLoadManager> GetManager() {
	auto result = GlobalLoadManager.lock();
	if (!result) {
		GlobalLoadManager = result = std::make_shared<WebLoadManager>();
	}
	return result;
}

enum class Error {
};

struct DownloadProgress {
	qint64 ready = 0;
	qint64 total = 0;
	QByteArray streamed;
};

using Update = std::variant<DownloadProgress, QByteArray, Error>;

struct UpdateForLoader {
	not_null<webFileLoader*> loader;
	Update data;
};

// Only http(s) requests are ever performed by this loader. Otherwise a
// web content URL (or a redirect target chosen by some server) could be
// a file: URL, which on Windows opens UNC paths like \\host\share\file
// and discloses the user's NTLM credentials to that host.
[[nodiscard]] bool IsSupportedWebUrl(const QUrl &url) {
	const auto scheme = url.scheme();
	return url.isValid()
		&& (scheme == QLatin1String("http")
			|| scheme == QLatin1String("https"));
}

} // namespace

class WebLoadManager final : public base::has_weak_ptr {
public:
	WebLoadManager();
	~WebLoadManager();

	void enqueue(not_null<webFileLoader*> loader);
	void remove(not_null<webFileLoader*> loader);

	[[nodiscard]] rpl::producer<Update> updates(
		not_null<webFileLoader*> loader) const;

private:
	struct Enqueued {
		QString url;
		bool stream = false;
	};
	struct Sent {
		QString url;
		not_null<QNetworkReply*> reply;
		bool stream = false;
		QByteArray data;
	};

	// Constructor.
	void handleNetworkErrors();

	// Worker thread.
	void enqueue(int id, const QString &url, bool stream);
	void remove(int id);
	void resetGeneration();
	void sendNext(int id);
	[[nodiscard]] not_null<QNetworkReply*> send(int id, const QString &url);
	[[nodiscard]] Sent *findSent(int id, not_null<QNetworkReply*> reply);
	void removeSent(int id, bool cancel = false);
	void progress(
		int id,
		not_null<QNetworkReply*> reply,
		int64 ready,
		int64 total);
	void failed(
		int id,
		not_null<QNetworkReply*> reply,
		QNetworkReply::NetworkError error);
	void redirect(int id, not_null<QNetworkReply*> reply);
	void failed(int id, not_null<QNetworkReply*> reply);
	void finished(int id, not_null<QNetworkReply*> reply);
	void deleteDeferred(not_null<QNetworkReply*> reply);
	void queueProgressUpdate(
		int id,
		int64 ready,
		int64 total,
		QByteArray streamed);
	void queueFailedUpdate(int id);
	void queueFinishedUpdate(int id, const QByteArray &data);
	void clear();

	// Main thread.
	void sendUpdate(int id, Update &&data);

	QThread _thread;
	std::unique_ptr<QNetworkAccessManager> _network;
	base::Timer _resetGenerationTimer;

	// Main thread.
	rpl::event_stream<UpdateForLoader> _updates;
	int _autoincrement = 0;
	base::flat_map<not_null<webFileLoader*>, int> _ids;

	// Worker thread.
	std::unique_ptr<State, decltype(&tdesktop_web_download_drop)> _policy{
		tdesktop_web_download_new(),
		&tdesktop_web_download_drop,
	};
	base::flat_map<int, Enqueued> _pending;
	base::flat_map<int, Sent> _sent;
	std::vector<QPointer<QNetworkReply>> _repliesBeingDeleted;

};

WebLoadManager::WebLoadManager()
: _network(std::make_unique<QNetworkAccessManager>())
, _resetGenerationTimer(&_thread, [=] { resetGeneration(); }) {
	// Follow redirects in Qt itself (the default in Qt 6, but not in Qt 5),
	// so that unsafe targets (scheme changes or https -> http downgrades)
	// are rejected by the HTTP layer, not re-issued by redirect() below.
	_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
	handleNetworkErrors();

	_network->moveToThread(&_thread);
	QObject::connect(&_thread, &QThread::finished, [=] {
		clear();
		_network = nullptr;
	});
	_thread.start();
}

void WebLoadManager::handleNetworkErrors() {
	const auto fail = [=](QNetworkReply *reply) {
		for (const auto &[id, sent] : _sent) {
			if (sent.reply == reply) {
				failed(id, reply);
				return;
			}
		}
	};
	QObject::connect(
		_network.get(),
		&QNetworkAccessManager::authenticationRequired,
		fail);
	QObject::connect(
		_network.get(),
		&QNetworkAccessManager::sslErrors,
		fail);
}

WebLoadManager::~WebLoadManager() {
	_thread.quit();
	_thread.wait();
}

rpl::producer<Update> WebLoadManager::updates(
		not_null<webFileLoader*> loader) const {
	return _updates.events(
	) | rpl::filter([=](const UpdateForLoader &update) {
		return (update.loader == loader);
	}) | rpl::map([=](UpdateForLoader &&update) {
		return std::move(update.data);
	});
}

void WebLoadManager::enqueue(not_null<webFileLoader*> loader) {
	const auto id = [&] {
		const auto i = _ids.find(loader);
		return (i != end(_ids))
			? i->second
			: _ids.emplace(loader, ++_autoincrement).first->second;
	}();
	const auto url = loader->url();
	const auto stream = loader->streamLoading();
	InvokeQueued(_network.get(), [=] {
		enqueue(id, url, stream);
	});
}

void WebLoadManager::remove(not_null<webFileLoader*> loader) {
	const auto i = _ids.find(loader);
	if (i == end(_ids)) {
		return;
	}
	const auto id = i->second;
	_ids.erase(i);
	InvokeQueued(_network.get(), [=] {
		remove(id);
	});
}

void WebLoadManager::enqueue(int id, const QString &url, bool stream) {
	const auto action = tdesktop_web_download_enqueue(
		_policy.get(), id, IsSupportedWebUrl(QUrl(url)));
	if (!action.timeoutMs) {
		return;
	} else if (action.timeoutMs < 0) {
		LOG(("Network Error: "
			"Bad url requested in WebLoadManager::enqueue(): '%1'"
			).arg(url));
		queueFailedUpdate(id);
		return;
	}
	_pending.erase(id);
	_pending.emplace(id, Enqueued{ url, stream });
	if (!_resetGenerationTimer.isActive()) {
		_resetGenerationTimer.callOnce(crl::time(action.timeoutMs));
	}
	sendNext(action.next);
}

void WebLoadManager::remove(int id) {
	_pending.erase(id);
	removeSent(id, true);
}

void WebLoadManager::resetGeneration() {
	tdesktop_web_download_reset(_policy.get());
}

void WebLoadManager::sendNext(int id) {
	if (!id) {
		return;
	}
	const auto i = _pending.find(id);
	Assert(i != end(_pending));
	const auto entry = std::move(i->second);
	_pending.erase(i);
	_sent.emplace(id, Sent{ entry.url, send(id, entry.url), entry.stream });
}

void WebLoadManager::removeSent(int id, bool cancel) {
	if (const auto i = _sent.find(id); i != end(_sent)) {
		deleteDeferred(i->second.reply);
		_sent.erase(i);
	}
	sendNext(tdesktop_web_download_remove(_policy.get(), id, cancel));
}

not_null<QNetworkReply*> WebLoadManager::send(int id, const QString &url) {
	const auto result = _network->get(QNetworkRequest(url));
	const auto handleProgress = [=](qint64 ready, qint64 total) {
		progress(id, result, ready, total);
	};
	const auto handleError = [=](QNetworkReply::NetworkError error) {
		failed(id, result, error);
	};
	QObject::connect(
		result,
		&QNetworkReply::downloadProgress,
		handleProgress);
	QObject::connect(result, &QNetworkReply::errorOccurred, handleError);
	return result;
}

WebLoadManager::Sent *WebLoadManager::findSent(
		int id,
		not_null<QNetworkReply*> reply) {
	const auto i = _sent.find(id);
	return (i != end(_sent) && i->second.reply == reply)
		? &i->second
		: nullptr;
}

void WebLoadManager::progress(
		int id,
		not_null<QNetworkReply*> reply,
		int64 ready,
		int64 total) {
	const auto original = (total <= 0)
		? reply->attribute(QNetworkRequest::OriginalContentLengthAttribute)
		: QVariant();
	const auto originalLength = original.isValid() ? original.toLongLong() : 0;
	const auto statusCode = reply->attribute(
		QNetworkRequest::HttpStatusCodeAttribute);
	const auto status = statusCode.isValid() ? statusCode.toInt() : 200;
	const auto sent = findSent(id, reply);
	const auto action = tdesktop_web_download_progress(
		status, ready, total, original.isValid(), originalLength, !!sent);
	total = action.total;
	switch (action.response) {
	case Response::Ignore:
		return;
	case Response::Redirect:
		redirect(id, reply);
		return;
	case Response::BadStatus:
		LOG(("Network Error: "
			"Bad HTTP status received in WebLoadManager::onProgress() %1"
			).arg(status));
		failed(id, reply);
		return;
	case Response::BadSize:
		LOG(("Network Error: "
			"Bad size received for HTTP download progress "
			"in WebLoadManager::onProgress(): %1 / %2 (bytes %3)"
			).arg(ready).arg(total).arg(sent->data.size()));
		failed(id, reply);
		return;
	case Response::Read:
		break;
	}

	auto bytes = reply->readAll();
	if (!sent->stream) {
		sent->data.append(std::move(bytes));
		bytes = QByteArray();
	}
	const auto delivery = tdesktop_web_download_deliver(
		sent->stream, ready, total, sent->data.size(), Storage::kMaxFileInMemory);
	switch (delivery) {
	case Delivery::TooLarge:
		if (sent->stream) {
			LOG(("Network Error: "
				"Bad size received for HTTP download progress "
				"in WebLoadManager::onProgress(): %1 / %2"
				).arg(ready).arg(total));
		} else {
			LOG(("Network Error: "
				"Bad size received for HTTP download progress "
				"in WebLoadManager::onProgress(): %1 / %2 (bytes %3)"
				).arg(ready).arg(total).arg(sent->data.size()));
		}
		failed(id, reply);
		return;
	case Delivery::Progress:
		queueProgressUpdate(id, ready, total, std::move(bytes));
		return;
	case Delivery::ProgressAndFinished:
		queueProgressUpdate(id, ready, total, std::move(bytes));
		[[fallthrough]];
	case Delivery::Finished:
		finished(id, reply);
		return;
	}
}

void WebLoadManager::redirect(int id, not_null<QNetworkReply*> reply) {
	// The cooked LocationHeader value is empty for relative targets,
	// because Qt parses it into a QUrl only when it carries a scheme.
	const auto raw = reply->rawHeader("Location");
	auto url = QUrl(QString::fromUtf8(raw));
	if (!url.isValid()) {
		url = QUrl(QString::fromLatin1(raw));
	}

	if (const auto sent = findSent(id, reply)) {
		const auto next = reply->url().resolved(url);
		const auto decision = tdesktop_web_download_redirect(
			_policy.get(), id, !raw.isEmpty() && IsSupportedWebUrl(next));
		if (decision == Redirect::Invalid) {
			LOG(("Network Error: "
				"Bad redirect target in WebLoadManager::redirect() "
				"for web file loader: %1").arg(QString::fromUtf8(raw)));
			failed(id, reply);
			return;
		} else if (decision == Redirect::Exhausted) {
			LOG(("Network Error: "
				"Too many HTTP redirects in onFinished() "
				"for web file loader: %1").arg(next.toString()));
			failed(id, reply);
			return;
		}
		const auto target = next.toString();
		deleteDeferred(reply);
		sent->url = target;
		sent->reply = send(id, target);
	}
}

void WebLoadManager::failed(
		int id,
		not_null<QNetworkReply*> reply,
		QNetworkReply::NetworkError error) {
	if (const auto sent = findSent(id, reply)) {
		LOG(("Network Error: "
			"Failed to request '%1', error %2 (%3)"
			).arg(sent->url
			).arg(int(error)
			).arg(reply->errorString()));
		failed(id, reply);
	}
}

void WebLoadManager::failed(int id, not_null<QNetworkReply*> reply) {
	if ([[maybe_unused]] const auto sent = findSent(id, reply)) {
		removeSent(id);
		queueFailedUpdate(id);
	}
}

void WebLoadManager::deleteDeferred(not_null<QNetworkReply*> reply) {
	reply->deleteLater();
	_repliesBeingDeleted.erase(
		ranges::remove(_repliesBeingDeleted, nullptr),
		end(_repliesBeingDeleted));
	_repliesBeingDeleted.emplace_back(reply.get());
}

void WebLoadManager::finished(int id, not_null<QNetworkReply*> reply) {
	if (const auto sent = findSent(id, reply)) {
		const auto data = base::take(sent->data);
		removeSent(id);
		queueFinishedUpdate(id, data);
	}
}

void WebLoadManager::clear() {
	for (const auto &[id, sent] : base::take(_sent)) {
		sent.reply->abort();
		delete sent.reply;
	}
	for (const auto &reply : base::take(_repliesBeingDeleted)) {
		if (reply) {
			delete reply;
		}
	}
}

void WebLoadManager::queueProgressUpdate(
		int id,
		int64 ready,
		int64 total,
		QByteArray streamed) {
	crl::on_main(this, [=, bytes = std::move(streamed)]() mutable {
		sendUpdate(id, DownloadProgress{ ready, total, std::move(bytes) });
	});
}

void WebLoadManager::queueFailedUpdate(int id) {
	crl::on_main(this, [=] {
		sendUpdate(id, Error{});
	});
}

void WebLoadManager::queueFinishedUpdate(int id, const QByteArray &data) {
	crl::on_main(this, [=] {
		for (const auto &[loader, loaderId] : _ids) {
			if (loaderId == id) {
				break;
			}
		}
		sendUpdate(id, QByteArray(data));
	});
}

void WebLoadManager::sendUpdate(int id, Update &&data) {
	for (const auto &[loader, loaderId] : _ids) {
		if (loaderId == id) {
			_updates.fire(UpdateForLoader{ loader, std::move(data) });
			return;
		}
	}
}

webFileLoader::webFileLoader(
	not_null<Main::Session*> session,
	const QString &url,
	const QString &to,
	LoadFromCloudSetting fromCloud,
	bool autoLoading,
	uint8 cacheTag)
: FileLoader(
	session,
	QString(),
	0,
	0,
	UnknownFileLocation,
	LoadToCacheAsWell,
	fromCloud,
	autoLoading,
	cacheTag)
, _url(url) {
}

webFileLoader::webFileLoader(
	not_null<Main::Session*> session,
	const QString &url,
	const QString &path,
	WebRequestType type)
: FileLoader(
	session,
	path,
	0,
	0,
	UnknownFileLocation,
	LoadToFileOnly,
	LoadFromCloudOrLocal,
	false,
	0)
, _url(url)
, _requestType(type) {
}

webFileLoader::~webFileLoader() {
	if (!_finished) {
		cancel();
	}
}

QString webFileLoader::url() const {
	return _url;
}

WebRequestType webFileLoader::requestType() const {
	return _requestType;
}

bool webFileLoader::streamLoading() const {
	return (_toCache == LoadToFileOnly);
}

void webFileLoader::startLoading() {
	if (_finished) {
		return;
	} else if (!_manager) {
		_manager = GetManager();
		_manager->updates(
			this
		) | rpl::on_next([=](const Update &data) {
			if (const auto progress = std::get_if<DownloadProgress>(&data)) {
				loadProgress(
					progress->ready,
					progress->total,
					progress->streamed);
			} else if (const auto bytes = std::get_if<QByteArray>(&data)) {
				loadFinished(*bytes);
			} else {
				loadFailed();
			}
		}, _managerLifetime);
	}
	_manager->enqueue(this);
}

int64 webFileLoader::currentOffset() const {
	return _ready;
}

void webFileLoader::loadProgress(
		qint64 ready,
		qint64 total,
		const QByteArray &streamed) {
	_fullSize = _loadSize = total;
	_ready = ready;
	if (!streamed.isEmpty()
		&& !writeResultPart(_streamedOffset, bytes::make_span(streamed))) {
		loadFailed();
	} else {
		_streamedOffset += streamed.size();
		notifyAboutProgress();
	}
}

void webFileLoader::loadFinished(const QByteArray &data) {
	cancelRequest();
	if (writeResultPart(0, bytes::make_span(data))) {
		finalizeResult();
	}
}

void webFileLoader::loadFailed() {
	cancel(FailureReason::OtherFailure);
}

Storage::Cache::Key webFileLoader::cacheKey() const {
	return Data::UrlCacheKey(_url);
}

std::optional<MediaKey> webFileLoader::fileLocationKey() const {
	return std::nullopt;
}

void webFileLoader::cancelHook() {
	cancelRequest();
}

void webFileLoader::cancelRequest() {
	if (!_manager) {
		return;
	}
	_managerLifetime.destroy();
	_manager->remove(this);
	_manager = nullptr;
}
