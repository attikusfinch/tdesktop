/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/streaming/media_streaming_document.h"

#include "media/streaming/media_streaming_document_rust.h"

#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "data/data_streaming.h"
#include "main/main_session.h"
#include "media/streaming/media_streaming_instance.h"
#include "media/streaming/media_streaming_loader.h"
#include "media/streaming/media_streaming_reader.h"
#include "storage/file_download.h" // Storage::kMaxFileInMemory.

#include "styles/style_widgets.h"

#include <QtCore/QBuffer>

namespace Media {
namespace Streaming {
namespace {

constexpr auto kGoodThumbQuality = 87;

} // namespace

Document::Document(
	not_null<DocumentData*> document,
	std::shared_ptr<Reader> reader,
	std::vector<QualityDescriptor> otherQualities)
: Document(std::move(reader), document, {}, std::move(otherQualities)) {
	_player.fullInCache(
	) | rpl::on_next([=](bool fullInCache) {
		_document->setLoadedInMediaCache(fullInCache);
	}, _player.lifetime());
}

Document::Document(
	not_null<PhotoData*> photo,
	std::shared_ptr<Reader> reader,
	std::vector<QualityDescriptor> otherQualities)
: Document(std::move(reader), {}, photo, {}) {
}

Document::Document(std::unique_ptr<Loader> loader)
: Document(std::make_shared<Reader>(std::move(loader)), {}, {}, {}) {
}

Document::Document(
	std::shared_ptr<Reader> reader,
	DocumentData *document,
	PhotoData *photo,
	std::vector<QualityDescriptor> otherQualities)
: _document(document)
, _photo(photo)
, _reader(reader.get())
, _player(std::move(reader))
, _radial(
	[=] { waitingCallback(); },
	st::defaultInfiniteRadialAnimation)
, _otherQualities(std::move(otherQualities)) {
	resubscribe();
}

void Document::resubscribe() {
	_subscription = _player.updates(
	) | rpl::on_next_error([=](Update &&update) {
		handleUpdate(std::move(update));
	}, [=](Streaming::Error &&error) {
		handleError(std::move(error));
		resubscribe();
	});
}

Player &Document::player() {
	return _player;
}

const Player &Document::player() const {
	return _player;
}

const Information &Document::info() const {
	return _info;
}

void Document::play(const PlaybackOptions &options) {
	_player.play(options);
	_info.audio.state.position
		= _info.video.state.position
		= options.position;
	waitingChange(true);
}

void Document::saveFrameToCover() {
	_info.video.cover = _player.ready()
		? _player.currentFrameImage()
		: _info.video.cover;
}

void Document::registerInstance(not_null<Instance*> instance) {
	_instances.emplace(instance);
}

void Document::unregisterInstance(not_null<Instance*> instance) {
	_instances.remove(instance);
	_player.unregisterInstance(instance);
	refreshPlayerPriority();
}

void Document::refreshPlayerPriority() {
	if (_instances.empty()) {
		return;
	}
	const auto max = ranges::max_element(
		_instances,
		ranges::less(),
		&Instance::priority);
	_player.setLoaderPriority((*max)->priority());
}

bool Document::waitingShown() const {
	if (!DocumentRust::tg_streaming_document_waiting_active(
			_waiting,
			_fading.animating())) {
		_radial.stop(anim::type::instant);
		return false;
	}
	return _radial.animating();
}

float64 Document::waitingOpacity() const {
	return _fading.value(_waiting ? 1. : 0.);
}

Ui::RadialState Document::waitingState() const {
	return _radial.computeState();
}

rpl::producer<int> Document::switchQualityRequests() const {
	return _switchQualityRequests.events();
}

void Document::handleUpdate(Update &&update) {
	v::match(update.data, [&](Information &update) {
		ready(std::move(update));
	}, [&](PreloadedVideo update) {
		_info.video.state.receivedTill = update.till;
		checkQuality(DocumentRust::QualityCheck::Higher);
	}, [&](UpdateVideo update) {
		_info.video.state.position = update.position;
	}, [&](PreloadedAudio update) {
		_info.audio.state.receivedTill = update.till;
	}, [&](UpdateAudio update) {
		_info.audio.state.position = update.position;
	}, [&](WaitingForData update) {
		waitingChange(update.waiting);
	}, [&](SpeedEstimate update) {
		checkForQualitySwitch(update);
	}, [](MutedByOther) {
	}, [&](Finished) {
		const auto finishTrack = [](TrackState &state) {
			state.position = state.receivedTill = state.duration;
		};
		finishTrack(_info.audio.state);
		finishTrack(_info.video.state);
	});
}

void Document::setOtherQualities(std::vector<QualityDescriptor> value) {
	_otherQualities = std::move(value);
	checkForQualitySwitch(_lastSpeedEstimate);
}

void Document::checkForQualitySwitch(SpeedEstimate estimate) {
	_lastSpeedEstimate = estimate;
	checkQuality(DocumentRust::QualityCheck::HigherThenLower);
}

void Document::checkQuality(DocumentRust::QualityCheck check) {
	const auto &video = _info.video.state;
	const auto height = DocumentRust::tg_streaming_document_quality(
		check,
		{
			.duration = video.duration,
			.position = video.position,
			.receivedTill = video.receivedTill,
			.fileSize = _player.fileSize(),
			.playbackSpeed = _player.speed(),
			.bytesPerSecond = _lastSpeedEstimate.bytesPerSecond,
			.unreliable = _lastSpeedEstimate.unreliable,
			.waiting = _waiting,
			.radialAnimating = _waiting && _radial.animating(),
		},
		_otherQualities.data(),
		_otherQualities.size());
	Assert(height >= 0);
	if (height) {
		_switchQualityRequests.fire_copy(int(height));
	}
}

void Document::handleError(Error &&error) {
	if (_document) {
		if (error == Error::NotStreamable) {
			_document->setNotSupportsStreaming();
		} else if (error == Error::OpenFailed) {
			_document->setInappPlaybackFailed();
		} else if (error == Error::LoadFailed) {
			// The reader keeps its error, so a retry needs a new one.
			_document->owner().streaming().forgetFailed(
				_document,
				this,
				_reader);
		}
	} else if (_photo) {
		if (error == Error::NotStreamable || error == Error::OpenFailed) {
			_photo->setVideoPlaybackFailed();
		}
	}
	waitingChange(false);
}

void Document::ready(Information &&info) {
	_info = std::move(info);
	validateGoodThumbnail();
	waitingChange(false);
}

void Document::waitingChange(bool waiting) {
	const auto action = DocumentRust::tg_streaming_document_waiting_change(
		_waiting,
		waiting,
		_waiting != waiting && _radial.animating());
	_waiting = waiting;
	if (action.cancelTimer) {
		_timer.cancel();
	}
	if (!action.fadeDuration) {
		return;
	}
	const auto fade = [=] {
		if (!_radial.animating()) {
			_radial.start(
				st::defaultInfiniteRadialAnimation.sineDuration);
		}
		_fading.start([=] {
			waitingCallback();
		}, _waiting ? 0. : 1., _waiting ? 1. : 0., action.fadeDuration);

		checkQuality(DocumentRust::QualityCheck::Lower);
	};
	if (action.delay) {
		_timer.callOnce(action.delay);
		_timer.setCallback(fade);
	} else {
		fade();
	}
}

void Document::validateGoodThumbnail() {
	if (_info.video.cover.isNull()
		|| !_document
		|| _document->goodThumbnailChecked()) {
		return;
	}
	const auto sticker = (_document->sticker() != nullptr);
	const auto document = _document;
	const auto information = _info.video;
	const auto key = document->goodThumbnailCacheKey();
	const auto guard = base::make_weak(&document->session());
	document->owner().cache().get(key, [=](QByteArray value) {
		if (!value.isEmpty()) {
			return;
		}
		const auto image = [&] {
			auto result = information.cover;
			if (information.rotation != 0) {
				auto transform = QTransform();
				transform.rotate(information.rotation);
				result = result.transformed(transform);
			}
			if (result.size() != information.size) {
				result = result.scaled(
					information.size,
					Qt::IgnoreAspectRatio,
					Qt::SmoothTransformation);
			}
			if (!sticker && information.alpha) {
				result = Images::Opaque(std::move(result));
			}
			return result;
		}();
		auto bytes = QByteArray();
		{
			auto buffer = QBuffer(&bytes);
			image.save(&buffer, sticker ? "WEBP" : "JPG", kGoodThumbQuality);
		}
		const auto length = bytes.size();
		if (!length || length > Storage::kMaxFileInMemory) {
			LOG(("App Error: Bad thumbnail data for saving to cache."));
			bytes = "(failed)"_q;
		}
		crl::on_main(guard, [=] {
			if (const auto active = document->activeMediaView()) {
				active->setGoodThumbnail(image);
			}
			if (bytes != "(failed)"_q) {
				document->setGoodThumbnailChecked(true);
			}
			document->owner().cache().putIfEmpty(
				document->goodThumbnailCacheKey(),
				Storage::Cache::Database::TaggedValue(
					base::duplicate(bytes),
					Data::kImageCacheTag));
		});
	});
}

void Document::waitingCallback() {
	for (const auto &instance : _instances) {
		instance->callWaitingCallback();
	}
}

} // namespace Streaming
} // namespace Media
