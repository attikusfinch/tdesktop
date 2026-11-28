/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace HistoryView::Controls::ForwardPanelBridge {

enum class SenderLabel : int { Removed, Full, Two, Many };
enum class ItemRule : int { Forced, Dropped, DropSetting, RichPage };
enum class AuthorRule : int { EditorAllowed, Premium, Forced, RichPage, DropSetting };

struct AuthorKey {
	const void *peer;
	const std::uint16_t *hidden;
	std::size_t hiddenSize;
};

using ReadAuthor = void (*)(void *, std::size_t, AuthorKey *);
using AppendAuthor = void (*)(void *);
using ReadVersion = int (*)(const void *, std::size_t);
using ReadItemRule = bool (*)(const void *, std::size_t, ItemRule);
using ReadAuthorRule = bool (*)(const void *, AuthorRule);
using ReadDropped = bool (*)(const void *);

extern "C" {
int td_forward_panel_name_version(
	int options, std::size_t count, const void *items, ReadVersion read);
void td_forward_panel_collect_authors(
	std::size_t count, void *context, ReadAuthor read, AppendAuthor append);
SenderLabel td_forward_panel_sender_label(
	int options, std::size_t authors, const void *items, ReadDropped dropped);
bool td_forward_panel_keep_captions(int options);
bool td_forward_panel_single_preview(int count);
bool td_forward_panel_filter_emoji(int options, bool dropForwardedInfo);
int td_forward_panel_normalize_option(int options, bool canHide);
int td_forward_panel_next_option(int options, int captions);
bool td_forward_panel_item_rule(
	std::size_t count, const void *items, ItemRule rule, ReadItemRule read);
bool td_forward_panel_can_hide(
	std::size_t count, const void *context, ReadAuthorRule read);
bool td_forward_panel_premium_required(
	std::size_t count, const void *context, ReadAuthorRule read);
}

} // namespace HistoryView::Controls::ForwardPanelBridge
