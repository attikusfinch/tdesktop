/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace ChatHelpers::FieldAutocompleteBridge {

struct Mention {
	std::size_t user;
	std::int32_t online;
	std::uint8_t source;
	bool accessible;
	bool usernamePrefix;
	bool usernameEqualLength;
	bool usernameExact;
	bool namePrefix;
};
struct Match {
	bool prefix;
	bool equalLength;
};
enum class Action : int { None, Sticker, Mention, Hashtag, Command };

struct Selection {
	int index;
	bool handled;
};
struct ScrollRange {
	int top;
	int bottom;
};

struct Hit {
	int index;
	bool overDelete;
};

extern "C" {
void td_field_autocomplete_sticker_reuse(
	const std::size_t *previous, std::size_t previousCount,
	const std::size_t *current, std::size_t currentCount,
	std::size_t *destinations);
std::size_t td_field_autocomplete_mentions(
	const Mention *input, std::size_t seeded, std::size_t len, bool all,
	std::size_t *order, std::uint8_t *sources);
std::size_t td_field_autocomplete_matches(
	const Match *matches, std::size_t len, bool all, bool excludeEqualLength,
	std::size_t *order);
void td_field_autocomplete_command_order(
	std::size_t bots, const std::size_t *authors, std::size_t len,
	std::size_t *order);
bool td_field_autocomplete_with_username(bool hasUsername, bool hasBots);
int td_field_autocomplete_initial(int mentions, int hashtags, int commands,
	bool shortcutEdit);
ScrollRange td_field_autocomplete_scroll(int index, int columns, int height,
	int padding, int bottomSkip);
Selection td_field_autocomplete_move(int index, int count, int columns,
	int direction, bool horizontal);
Hit td_field_autocomplete_hit(int x, int y, int width, int count,
	int rowHeight, int columns, int padding, int cellWidth, int cellHeight);
Action td_field_autocomplete_action(int index, bool enter, bool mouse,
	int stickers, int mentions, int hashtags, int commands);
}

} // namespace ChatHelpers::FieldAutocompleteBridge
