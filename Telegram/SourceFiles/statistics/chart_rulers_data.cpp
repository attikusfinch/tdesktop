/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "statistics/chart_rulers_data.h"

#include "lang/lang_tag.h"

#include <QLocale>

#include <cstdint>

namespace Statistic::ChartRulersRust {

struct Tick {
	std::int64_t absoluteValue;
	double relativeValue;
	std::int64_t scaledValue;
	bool hasCaption;
	bool hasScaledCaption;
};

struct Rulers {
	Tick ticks[7];
	std::int32_t count;
};

extern "C" {
Rulers tdesktop_statistics_chart_rulers(
	std::int64_t maxHeight,
	std::int64_t minHeight,
	bool useMinHeight,
	double rightRatio);
double tdesktop_statistics_chart_ruler_relative(
	double absoluteValue,
	std::int64_t maxHeight,
	std::int64_t minHeight);
} // extern "C"

} // namespace Statistic::ChartRulersRust

namespace Statistic {
namespace {

[[nodiscard]] QString Format(ChartValue absoluteValue) {
	static constexpr auto kTooMuch = ChartValue(10'000);
	return (absoluteValue >= kTooMuch)
		? Lang::FormatCountToShort(absoluteValue).string
		: QLocale().toString(absoluteValue);
}

} // namespace

ChartRulersData::ChartRulersData(
		ChartValue newMaxHeight,
		ChartValue newMinHeight,
		bool useMinHeight,
		float64 rightRatio,
		Fn<QString(float64)> leftCustomCaption,
		Fn<QString(float64)> rightCustomCaption) {
	const auto rulers = ChartRulersRust::tdesktop_statistics_chart_rulers(
		newMaxHeight,
		newMinHeight,
		useMinHeight,
		rightRatio);
	lines.resize(rulers.count);
	for (auto i = 0; i < rulers.count; i++) {
		const auto &tick = rulers.ticks[i];
		auto &line = lines[i];
		line.absoluteValue = tick.absoluteValue;
		line.relativeValue = tick.relativeValue;
		if (!useMinHeight) {
			if (tick.hasCaption) {
				line.caption = Lang::FormatCountToShort(
					tick.absoluteValue).string;
			}
			continue;
		}
		line.caption = leftCustomCaption
			? leftCustomCaption(line.absoluteValue)
			: Format(tick.absoluteValue);
		if (rightCustomCaption) {
			line.scaledLineCaption = rightCustomCaption(line.absoluteValue);
		} else if (tick.hasScaledCaption) {
			line.scaledLineCaption = Format(tick.scaledValue);
		}
	}
}

void ChartRulersData::computeRelative(
		ChartValue newMaxHeight,
		ChartValue newMinHeight) {
	for (auto &line : lines) {
		line.relativeValue =
			ChartRulersRust::tdesktop_statistics_chart_ruler_relative(
				line.absoluteValue,
				newMaxHeight,
				newMinHeight);
	}
}

} // namespace Statistic
