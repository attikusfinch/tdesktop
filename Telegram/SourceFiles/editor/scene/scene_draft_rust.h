/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Editor::SceneDraftRust {

enum class Kind : std::uint8_t {
	Unknown,
	Sticker,
	Text,
	Shape,
	Image,
	Line,
	Message,
	Video,
	Link,
	Reaction,
	Location,
	Weather,
};

struct ParseDefaults {
	double unit;
	std::int32_t dark;
	bool captionAbove;
	bool preview;
};

struct FingerprintPlacement {
	char bytes[41];
};

extern "C" {

[[nodiscard]] Kind tdesktop_editor_scene_draft_kind(const char *data, std::size_t size);
[[nodiscard]] const char *tdesktop_editor_scene_draft_kind_name(Kind kind);
[[nodiscard]] Kind tdesktop_editor_scene_draft_kind_at(std::size_t index);
[[nodiscard]] bool tdesktop_editor_scene_draft_include(bool normal, bool action);
[[nodiscard]] bool tdesktop_editor_scene_draft_has_file(std::int32_t index);
[[nodiscard]] bool tdesktop_editor_scene_draft_video_source(bool hasPath, bool hasContent);
[[nodiscard]] const ParseDefaults *tdesktop_editor_scene_draft_parse_defaults();
[[nodiscard]] bool tdesktop_editor_scene_draft_has_placement(std::size_t size);
[[nodiscard]] bool tdesktop_editor_scene_draft_flipped(std::int32_t value);
[[nodiscard]] std::int32_t tdesktop_editor_scene_draft_style(std::int32_t value);
[[nodiscard]] std::int32_t tdesktop_editor_scene_draft_dark(std::int32_t value);
[[nodiscard]] double tdesktop_editor_scene_draft_max_z(double current, double z);
[[nodiscard]] FingerprintPlacement tdesktop_editor_scene_draft_fingerprint_placement(
	double rotation,
	double scale,
	double z,
	double size,
	double aspectRatio,
	bool flipped);
[[nodiscard]] std::uint8_t tdesktop_editor_scene_draft_fingerprint_dark(
	bool present,
	bool dark);

} // extern "C"

} // namespace Editor::SceneDraftRust
