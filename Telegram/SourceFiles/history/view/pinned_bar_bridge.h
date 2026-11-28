#pragma once

#include <cstddef>
#include <cstdint>

namespace HistoryView::PinnedBarBridge {

enum class Lookup : std::int32_t { Empty, Found, Request };
enum class ImageKind : std::int32_t { Placeholder, Rounded, Spoiler };
enum class Title : std::int32_t { Latest, Previous, Numbered };
enum class CustomButton : std::int32_t { None, Command, JoinCall };

struct Heading {
	Title title;
	std::int32_t number;
	std::int32_t count;
	std::int32_t index;
};

extern "C" {
using Probe = bool(void *context);

Lookup tdesktop_pinned_bar_lookup(
	bool valid,
	bool alreadyLoaded,
	void *context,
	Probe *findMessage);

Heading tdesktop_pinned_bar_heading(std::int32_t index, std::int32_t count);

bool tdesktop_pinned_bar_preview_available(
	bool hasMedia,
	void *context,
	Probe *hasReplyPreview);

std::int32_t tdesktop_pinned_bar_load_level(
	void *context,
	Probe *readPreview,
	Probe *readLoaded);

std::int32_t tdesktop_pinned_bar_full_load_level();

ImageKind tdesktop_pinned_bar_preview_image(bool hasPreview, bool spoiler);

bool tdesktop_pinned_bar_single_button(std::size_t rows, std::size_t columns);

bool tdesktop_pinned_bar_call_page(
	std::uint8_t type,
	std::uint8_t voiceChat,
	std::uint8_t livestream,
	std::uint8_t conferenceCall);

bool tdesktop_pinned_bar_animate_spoiler(bool hasCallback, bool spoiler);

CustomButton tdesktop_pinned_bar_custom_button(
	bool hasMarkup,
	void *context,
	Probe *readSingleButton,
	Probe *readCallPage);

bool tdesktop_pinned_bar_emit_custom_button(
	bool previouslyPossible,
	bool possiblyHasButton);
}

} // namespace HistoryView::PinnedBarBridge
