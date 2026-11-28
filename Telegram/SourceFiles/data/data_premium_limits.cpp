/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_premium_limits.h"

#include "data/data_premium_limits_rust.h"

#include "main/main_app_config.h"
#include "main/main_session.h"

namespace Data {

namespace {

int ReadLimit(
		not_null<Main::Session*> session,
		PremiumLimitsRust::Method method) {
	using namespace PremiumLimitsRust;
	const auto id = static_cast<std::uint32_t>(method);
	auto result = Plan{};
	if (tg_premium_limit_plan(id, 0, &result) != 0) {
		Unexpected("Premium or level limit method.");
	}

	auto observations = std::uint8_t(0);
	if (result.decision == NeedPremium) {
		observations = HavePremium | (session->premium() ? IsPremium : 0);
	} else if (result.decision == NeedTestMode) {
		observations = HaveTestMode
			| (session->isTestMode() ? IsTestMode : 0);
	}
	if (observations && tg_premium_limit_plan(id, observations, &result) != 0) {
		Unexpected("Premium or level limit observation.");
	}
	if (result.decision != Lookup) {
		Unexpected("Premium or level limit decision.");
	}
	return session->appConfig().get<int>(
		QString::fromLatin1(result.key),
		result.fallback);
}

} // namespace

PremiumLimits::PremiumLimits(not_null<Main::Session*> session)
: _session(session) {
}

int PremiumLimits::channelsDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelsDefault);
}
int PremiumLimits::channelsPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelsPremium);
}

int PremiumLimits::similarChannelsDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::similarChannelsDefault);
}
int PremiumLimits::similarChannelsPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::similarChannelsPremium);
}

int PremiumLimits::gifsDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::gifsDefault);
}
int PremiumLimits::gifsPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::gifsPremium);
}
int PremiumLimits::gifsCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::gifsCurrent);
}

int PremiumLimits::stickersFavedDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::stickersFavedDefault);
}
int PremiumLimits::stickersFavedPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::stickersFavedPremium);
}
int PremiumLimits::stickersFavedCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::stickersFavedCurrent);
}

int PremiumLimits::dialogFiltersDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersDefault);
}
int PremiumLimits::dialogFiltersPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersPremium);
}
int PremiumLimits::dialogFiltersCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersCurrent);
}

int PremiumLimits::dialogShareableFiltersDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogShareableFiltersDefault);
}
int PremiumLimits::dialogShareableFiltersPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogShareableFiltersPremium);
}

int PremiumLimits::dialogFiltersChatsDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersChatsDefault);
}
int PremiumLimits::dialogFiltersChatsPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersChatsPremium);
}
int PremiumLimits::dialogFiltersChatsCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersChatsCurrent);
}

int PremiumLimits::dialogFiltersLinksDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersLinksDefault);
}
int PremiumLimits::dialogFiltersLinksPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogFiltersLinksPremium);
}

int PremiumLimits::dialogsPinnedDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogsPinnedDefault);
}
int PremiumLimits::dialogsPinnedPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogsPinnedPremium);
}
int PremiumLimits::dialogsPinnedCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogsPinnedCurrent);
}

int PremiumLimits::dialogsFolderPinnedDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogsFolderPinnedDefault);
}
int PremiumLimits::dialogsFolderPinnedPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogsFolderPinnedPremium);
}
int PremiumLimits::dialogsFolderPinnedCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::dialogsFolderPinnedCurrent);
}

int PremiumLimits::topicsPinnedCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::topicsPinnedCurrent);
}

int PremiumLimits::savedSublistsPinnedDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::savedSublistsPinnedDefault);
}
int PremiumLimits::savedSublistsPinnedPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::savedSublistsPinnedPremium);
}
int PremiumLimits::savedSublistsPinnedCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::savedSublistsPinnedCurrent);
}

int PremiumLimits::channelsPublicDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelsPublicDefault);
}
int PremiumLimits::channelsPublicPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelsPublicPremium);
}

int PremiumLimits::captionLengthDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::captionLengthDefault);
}
int PremiumLimits::captionLengthPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::captionLengthPremium);
}
int PremiumLimits::captionLengthCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::captionLengthCurrent);
}

int PremiumLimits::messageLengthDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::messageLengthDefault);
}

int PremiumLimits::messageLengthPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::messageLengthPremium);
}

int PremiumLimits::messageLengthCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::messageLengthCurrent);
}

int PremiumLimits::uploadMaxDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::uploadMaxDefault);
}
int PremiumLimits::uploadMaxPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::uploadMaxPremium);
}

int PremiumLimits::aboutLengthDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::aboutLengthDefault);
}
int PremiumLimits::aboutLengthPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::aboutLengthPremium);
}

int PremiumLimits::contactNoteLengthCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::contactNoteLengthCurrent);
}

int PremiumLimits::maxBoostLevel() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::maxBoostLevel);
}

int PremiumLimits::botsCreateDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::botsCreateDefault);
}
int PremiumLimits::botsCreatePremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::botsCreatePremium);
}

int PremiumLimits::aiComposeSavedTonesDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::aiComposeSavedTonesDefault);
}
int PremiumLimits::aiComposeSavedTonesPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::aiComposeSavedTonesPremium);
}

int PremiumLimits::storyCaptionLengthDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storyCaptionLengthDefault);
}

int PremiumLimits::storyCaptionLengthPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storyCaptionLengthPremium);
}

int PremiumLimits::storyCaptionLengthCurrent() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storyCaptionLengthCurrent);
}

int PremiumLimits::storiesExpiringDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storiesExpiringDefault);
}

int PremiumLimits::storiesExpiringPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storiesExpiringPremium);
}

int PremiumLimits::storiesSentWeeklyDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storiesSentWeeklyDefault);
}

int PremiumLimits::storiesSentWeeklyPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storiesSentWeeklyPremium);
}

int PremiumLimits::storiesSentMonthlyDefault() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storiesSentMonthlyDefault);
}

int PremiumLimits::storiesSentMonthlyPremium() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::storiesSentMonthlyPremium);
}

LevelLimits::LevelLimits(not_null<Main::Session*> session)
: _session(session) {
}

int LevelLimits::channelBgIconLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelBgIconLevelMin);
}

int LevelLimits::channelProfileBgIconLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelProfileBgIconLevelMin);
}

int LevelLimits::channelEmojiStatusLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelEmojiStatusLevelMin);
}

int LevelLimits::channelWallpaperLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelWallpaperLevelMin);
}

int LevelLimits::channelCustomWallpaperLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelCustomWallpaperLevelMin);
}

int LevelLimits::channelRestrictSponsoredLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelRestrictSponsoredLevelMin);
}

int LevelLimits::channelAutoTranslateLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::channelAutoTranslateLevelMin);
}

int LevelLimits::groupTranscribeLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::groupTranscribeLevelMin);
}

int LevelLimits::groupEmojiStickersLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::groupEmojiStickersLevelMin);
}

int LevelLimits::groupProfileBgIconLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::groupProfileBgIconLevelMin);
}

int LevelLimits::groupEmojiStatusLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::groupEmojiStatusLevelMin);
}

int LevelLimits::groupWallpaperLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::groupWallpaperLevelMin);
}

int LevelLimits::groupCustomWallpaperLevelMin() const {
	return ReadLimit(_session, PremiumLimitsRust::Method::groupCustomWallpaperLevelMin);
}

} // namespace Data
