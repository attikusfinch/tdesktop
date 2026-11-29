/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Editor::SettingsRust {

struct Size {
	std::int32_t width;
	std::int32_t height;
};

struct Crop {
	std::int32_t left;
	std::int32_t top;
	std::int32_t right;
	std::int32_t bottom;
};

struct QualityChoices {
	std::int32_t sides[5];
	std::int32_t count;
};

struct SourceSettings {
	std::int64_t coverPosition;
	std::int32_t targetShorterSide;
	bool removeAudio;
	bool silentAudio;
};

extern "C" {

[[nodiscard]] QualityChoices tdesktop_video_editor_quality_choices(Size edited);

[[nodiscard]] Size tdesktop_video_editor_frame_size(
	Size dimensions,
	Crop crop,
	std::int32_t angle);

[[nodiscard]] bool tdesktop_video_editor_edited(
	std::int32_t quality,
	bool gif,
	bool hasAudio,
	std::int32_t angle,
	bool flipped,
	bool canvasPlaced,
	bool cropChanged,
	std::int64_t from,
	std::int64_t till,
	std::int64_t duration);

[[nodiscard]] SourceSettings tdesktop_video_editor_source_settings(
	std::int32_t quality,
	bool exactSizeEmpty,
	bool removeAudio,
	bool gif,
	bool coverNeeded,
	std::int64_t cover);

} // extern "C"

} // namespace Editor::SettingsRust
