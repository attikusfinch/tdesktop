/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Data::PremiumLimitsRust {

enum class Method : std::uint32_t {
	channelsDefault = 1,
	channelsPremium = 2,
	similarChannelsDefault = 3,
	similarChannelsPremium = 4,
	gifsDefault = 5,
	gifsPremium = 6,
	gifsCurrent = 7,
	stickersFavedDefault = 8,
	stickersFavedPremium = 9,
	stickersFavedCurrent = 10,
	dialogFiltersDefault = 11,
	dialogFiltersPremium = 12,
	dialogFiltersCurrent = 13,
	dialogShareableFiltersDefault = 14,
	dialogShareableFiltersPremium = 15,
	dialogFiltersChatsDefault = 16,
	dialogFiltersChatsPremium = 17,
	dialogFiltersChatsCurrent = 18,
	dialogFiltersLinksDefault = 19,
	dialogFiltersLinksPremium = 20,
	dialogsPinnedDefault = 21,
	dialogsPinnedPremium = 22,
	dialogsPinnedCurrent = 23,
	dialogsFolderPinnedDefault = 24,
	dialogsFolderPinnedPremium = 25,
	dialogsFolderPinnedCurrent = 26,
	topicsPinnedCurrent = 27,
	savedSublistsPinnedDefault = 28,
	savedSublistsPinnedPremium = 29,
	savedSublistsPinnedCurrent = 30,
	channelsPublicDefault = 31,
	channelsPublicPremium = 32,
	captionLengthDefault = 33,
	captionLengthPremium = 34,
	captionLengthCurrent = 35,
	messageLengthDefault = 36,
	messageLengthPremium = 37,
	messageLengthCurrent = 38,
	uploadMaxDefault = 39,
	uploadMaxPremium = 40,
	aboutLengthDefault = 41,
	aboutLengthPremium = 42,
	contactNoteLengthCurrent = 43,
	maxBoostLevel = 44,
	botsCreateDefault = 45,
	botsCreatePremium = 46,
	aiComposeSavedTonesDefault = 47,
	aiComposeSavedTonesPremium = 48,
	channelBgIconLevelMin = 49,
	channelProfileBgIconLevelMin = 50,
	channelEmojiStatusLevelMin = 51,
	channelWallpaperLevelMin = 52,
	channelCustomWallpaperLevelMin = 53,
	channelRestrictSponsoredLevelMin = 54,
	channelAutoTranslateLevelMin = 55,
	groupTranscribeLevelMin = 56,
	groupEmojiStickersLevelMin = 57,
	groupProfileBgIconLevelMin = 58,
	groupEmojiStatusLevelMin = 59,
	groupWallpaperLevelMin = 60,
	groupCustomWallpaperLevelMin = 61,
	storyCaptionLengthDefault = 62,
	storyCaptionLengthPremium = 63,
	storyCaptionLengthCurrent = 64,
	storiesExpiringDefault = 65,
	storiesExpiringPremium = 66,
	storiesSentWeeklyDefault = 67,
	storiesSentWeeklyPremium = 68,
	storiesSentMonthlyDefault = 69,
	storiesSentMonthlyPremium = 70,
};

enum Observation : std::uint8_t {
	HavePremium = 1,
	IsPremium = 2,
	HaveTestMode = 4,
	IsTestMode = 8,
};

enum Decision : std::uint8_t {
	Lookup,
	NeedPremium,
	NeedTestMode,
};

struct Plan {
	std::int32_t fallback;
	std::uint8_t decision;
	std::uint8_t reserved[3];
	char key[64];
};

static_assert(sizeof(Plan) == 72);

// Supply a live, aligned, exclusively writable Plan. No pointer is retained.
// A lookup returns a NUL-terminated ASCII key. A nonzero status leaves out
// untouched.
extern "C" std::uint8_t tg_premium_limit_plan(
	std::uint32_t method,
	std::uint8_t observations,
	Plan *out);

} // namespace Data::PremiumLimitsRust
