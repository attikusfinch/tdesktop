#pragma once

#include <cstddef>
#include <cstdint>

namespace Ui::Emoji::SuggestionsBridge {

enum class Key : std::uint8_t { Other, Enter, Tab, Previous, Next };
enum class Action : std::uint8_t { Ignore, Trigger, SelectAndTrigger, Move };

struct KeyResult {
	std::int32_t selected;
	Action action;
};

struct Layout {
	std::int32_t width;
	std::int32_t scrollMax;
};

extern "C" {
std::int32_t tdesktop_emoji_suggestions_query(
	std::size_t length, bool colon, bool lower);
bool tdesktop_emoji_suggestions_custom_enabled(
	bool hasRows, bool suggestCustom, bool suggestAnimated);
bool tdesktop_emoji_suggestions_requires_permission(bool premium, bool premiumEmoji);
std::int32_t tdesktop_emoji_suggestions_match(
	const void *const *originals, std::size_t count, const void *original);
KeyResult tdesktop_emoji_suggestions_key(Key key, std::int32_t selected, std::int32_t count);
std::int32_t tdesktop_emoji_suggestions_selection(std::int32_t index, std::int32_t count);
std::int32_t tdesktop_emoji_suggestions_hit(
	std::int32_t x, std::int32_t oneWidth, std::int32_t count);
Layout tdesktop_emoji_suggestions_layout(
	std::int32_t count, std::int32_t oneWidth, std::int32_t scrolledWidth);
std::int32_t tdesktop_emoji_suggestions_selection_scroll(
	std::int32_t selected, std::int32_t count, std::int32_t max);
std::int32_t tdesktop_emoji_suggestions_wheel(
	std::int32_t current, std::int32_t max, bool rtl,
	std::int32_t angleX, std::int32_t angleY, std::int32_t pixelX, std::int32_t pixelY);
std::int32_t tdesktop_emoji_suggestions_drag(
	std::int32_t start, std::int32_t max, bool rtl, std::int32_t delta);
bool tdesktop_emoji_suggestions_start_drag(
	std::int32_t pressed, std::int32_t max, std::int32_t distance, std::int32_t threshold);
}

} // namespace Ui::Emoji::SuggestionsBridge
