/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/video/video_editor_quality.h"

#include "editor/video/video_editor_settings_rust.h"

#include "lang/lang_keys.h"
#include "media/media_video_encode.h"

namespace Editor {

std::vector<VideoQualityLevel> VideoQualityLevels(QSize edited) {
	const auto choices = SettingsRust::tdesktop_video_editor_quality_choices({
		edited.width(),
		edited.height(),
	});
	auto result = std::vector<VideoQualityLevel>();
	for (auto i = 0; i != choices.count; ++i) {
		const auto side = choices.sides[i];
		const auto resolution = side
			? Media::Encode::DownscaledSize(edited, side)
			: edited;
		if (!resolution.isEmpty()) {
			result.push_back({ .shorterSide = side, .resolution = resolution });
		}
	}
	return result;
}

QString VideoQualityLabel(const VideoQualityLevel &level) {
	return level.shorterSide
		? (QString::number(level.shorterSide) + 'p')
		: tr::lng_video_quality_original(tr::now);
}

} // namespace Editor
