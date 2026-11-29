/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/video/video_editor_common.h"

#include "editor/video/video_editor_settings_rust.h"

#include "media/media_video_frames.h"

namespace Editor {

QSize EditedFrameSize(QSize dimensions, const PhotoModifications &geometry) {
	const auto &crop = geometry.crop;
	const auto size = SettingsRust::tdesktop_video_editor_frame_size(
		{ dimensions.width(), dimensions.height() },
		{ crop.left(), crop.top(), crop.right(), crop.bottom() },
		geometry.angle);
	return { size.width, size.height };
}

bool VideoEdited(
		const VideoModifications &modifications,
		QSize dimensions,
		crl::time duration,
		bool hasAudio) {
	const auto &geometry = modifications.geometry;
	const auto full = QRect(QPoint(), dimensions);
	return SettingsRust::tdesktop_video_editor_edited(
		modifications.quality,
		modifications.gif,
		hasAudio,
		geometry.angle,
		geometry.flipped,
		!modifications.canvasMediaRect.isEmpty(),
		geometry.crop.isValid() && (geometry.crop != full),
		modifications.from,
		modifications.till,
		duration);
}

Media::Encode::VideoSource ComposeVideoSource(
		const QString &path,
		const VideoModifications &modifications,
		const VideoEditorData &data,
		bool coverNeeded) {
	const auto &geometry = modifications.geometry;
	const auto settings = SettingsRust::tdesktop_video_editor_source_settings(
		modifications.quality,
		data.exactSize.isEmpty(),
		data.removeAudio,
		modifications.gif,
		coverNeeded,
		modifications.cover);
	return {
		.path = path,
		.targetShorterSide = settings.targetShorterSide,
		.exactSize = data.exactSize,
		.crop = geometry.crop,
		.rotation = geometry.angle,
		.flipped = geometry.flipped,
		.from = modifications.from,
		.till = modifications.till,
		.mode = (data.webmSticker
			? Media::Encode::VideoSource::Mode::WebmSticker
			: Media::Encode::VideoSource::Mode::Mp4),
		.removeAudio = settings.removeAudio,
		.silentAudio = settings.silentAudio,
		.fpsLimit = data.fpsLimit,
		.coverPosition = settings.coverPosition,
		.canvas = data.canvas,
		.canvasMediaRect = modifications.canvasMediaRect,
	};
}

QImage ExtractCoverImage(
		const QString &path,
		const QByteArray &content,
		const VideoModifications &modifications,
		QSize dimensions,
		int side,
		const VideoEditorData *data) {
	if (dimensions.isEmpty() || side <= 0) {
		return {};
	}
	auto mods = modifications.geometry;
	mods.paint = nullptr;
	const auto crop = mods.crop;
	const auto cropSide = crop.isValid()
		? std::min(crop.width(), crop.height())
		: std::min(dimensions.width(), dimensions.height());
	const auto ratio = (cropSide > 0)
		? std::min(side / float64(cropSide), 1.)
		: 1.;
	const auto box = QSize(
		std::max(int(base::SafeRound(dimensions.width() * ratio)), 2),
		std::max(int(base::SafeRound(dimensions.height() * ratio)), 2));
	auto frame = Media::Video::ExtractFrame(
		path,
		content,
		modifications.cover,
		box);
	if (frame.isNull()) {
		return {};
	}
	if (crop.isValid()) {
		const auto scale = frame.width() / float64(dimensions.width());
		mods.crop = QRect(
			int(base::SafeRound(crop.x() * scale)),
			int(base::SafeRound(crop.y() * scale)),
			std::max(int(base::SafeRound(crop.width() * scale)), 1),
			std::max(int(base::SafeRound(crop.height() * scale)), 1));
	}
	auto result = ImageModified(std::move(frame), mods);
	if (data && data->canvas && !data->exactSize.isEmpty()) {
		const auto &exact = data->exactSize;
		const auto canvas = QSize(
			side,
			side * exact.height() / exact.width());
		const auto k = canvas.width() / float64(exact.width());
		const auto &media = modifications.canvasMediaRect;
		const auto placement = media.isEmpty()
			? QRect()
			: QRectF(
				media.x() * k,
				media.y() * k,
				media.width() * k,
				media.height() * k).toRect();
		result = Media::Encode::FitOnCanvas(
			result,
			canvas,
			*data->canvas,
			placement);
	}
	return result;
}

} // namespace Editor
