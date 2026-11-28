/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "lang/lang_tag.h"

#include "core/credits_amount.h"
#include "lang/lang_keys.h"
#include "lang/lang_plural_rules_rust.h"
#include "lang/lang_values_runtime_rust.h"
#include "ui/text/text.h"
#include "base/qt/qt_common_adapters.h"
#include "base/qt/qt_string_view.h"

#include <QtCore/QLocale>

namespace Lang {
namespace {

auto PluralRule = kTdLangPluralDefaultRule;

char ConvertKeyChar(char ch) {
	return (ch == '_') ? '-' : QChar::toLower(ch);
}

} // namespace

int FindTagReplacementPosition(const QString &original, ushort tag) {
	static_assert(kTagReplacementSize == 4);
	return td_lang_value_find_tag(
		original.utf16(),
		original.size(),
		tag,
		kTextCommand,
		kTextCommandLangTag);
}

QString FormatDouble(float64 value) {
	auto result = QString::number(value, 'f', 6);
	while (result.endsWith('0')) {
		result.chop(1);
	}
	if (result.endsWith('.')) {
		result.chop(1);
	}
	return result;
}

int NonZeroPartToInt(QString value) {
	auto zeros = 0;
	for (const auto &ch : value) {
		if (ch == '0') {
			++zeros;
		} else {
			break;
		}
	}
	return (zeros > 0)
		? (zeros < value.size() ? base::StringViewMid(value, zeros).toInt() : 0)
		: (value.isEmpty() ? 0 : value.toInt());
}

ShortenedCount FormatCountToShort(int64 number, bool onlyK) {
	auto result = ShortenedCount{ number };
	const auto abs = std::abs(number);
	const auto shorten = [&](int64 divider, char multiplier) {
		const auto sign = (number > 0) ? 1 : -1;
		const auto rounded = abs / (divider / 10);
		result.string = QString::number(sign * rounded / 10);
		if (rounded % 10) {
			result.string += '.' + QString::number(rounded % 10) + multiplier;
		} else {
			result.string += multiplier;
		}
		// Update given number.
		// E.g. 12345 will be 12000.
		result.number = rounded * divider;
		result.shortened = true;
	};
	if (!onlyK && abs >= 1'000'000'000) {
		shorten(1'000'000'000, 'B');
	} else if (!onlyK && abs >= 1'000'000) {
		shorten(1'000'000, 'M');
	} else if (abs >= 10'000) {
		shorten(1'000, 'K');
	} else {
		result.string = QString::number(number);
	}
	return result;
}

QString FormatCountDecimal(int64 number) {
	return QLocale().toString(number);
}

QString FormatExactCountDecimal(float64 number) {
	const auto locale = QLocale();
	if (qFuzzyCompare(number, base::SafeRound(number))) {
		return locale.toString(int64(base::SafeRound(number)));
	}

	// Somehow using QLocale::FloatingPointShortest sometimes produces
	// "0.8500000000000001" on some systems / locales,
	// so I want to stick to 6 digits max (default third argument value).
	auto result = locale.toString(number, 'f');
	const auto zero = locale.zeroDigit();
	while (result.endsWith(zero)) {
		result.chop(1);
	}
	if (result.endsWith(locale.decimalPoint())) {
		return locale.toString(int64(base::SafeRound(number)));
	}
	return result;
}

ShortenedCount FormatCreditsAmountToShort(CreditsAmount amount) {
	const auto attempt = FormatCountToShort(amount.whole());
	return attempt.shortened ? attempt : ShortenedCount{
		.string = FormatCreditsAmountDecimal(amount),
	};
}

QString FormatCreditsAmountDecimal(CreditsAmount amount) {
	return FormatExactCountDecimal(amount.value());
}

QString FormatCreditsAmountRounded(CreditsAmount amount) {
	const auto value = amount.value();
	return FormatExactCountDecimal(base::SafeRound(value * 100.) / 100.);
}

PluralResult Plural(
		ushort keyBase,
		float64 value,
		lngtag_count type) {
	// To correctly select a shift for PluralType::Short
	// we must first round the number.
	const auto shortened = (type == lt_count_short)
		? FormatCountToShort(int(base::SafeRound(value)))
		: ShortenedCount();

	// Simplified.
	const auto n = std::abs(shortened.number ? float64(shortened.number) : value);
	const auto i = int(std::floor(n));
	const auto integer = (int(std::ceil(n)) == i);
	const auto formatted = integer ? QString() : FormatDouble(n);
	const auto dot = formatted.indexOf('.');
	const auto fraction = (dot >= 0) ? formatted.mid(dot + 1) : QString();
	const auto v = fraction.size();
	const auto f = NonZeroPartToInt(fraction);

	const auto useLanguageRule = (PluralRule != kTdLangPluralDefaultRule)
		&& (keyBase == kPluralKeyBaseForCloudValue
			|| Lang::details::IsNonDefaultPlural(keyBase));
	const auto shift = td_lang_plural_shift(
		PluralRule,
		useLanguageRule,
		integer ? i : -1,
		i,
		v,
		f);
	if (integer) {
		const auto round = int(base::SafeRound(value));
		if (type == lt_count_short) {
			return { shift, shortened.string };
		} else if (type == lt_count_decimal) {
			return { shift, FormatCountDecimal(round) };
		}
		return { shift, QString::number(round) };
	}
	return { shift, FormatDouble(value).replace('.', QLocale().decimalPoint()) };
}

void UpdatePluralRules(const QString &languageId) {
	auto parent = uint64(0);
	auto key = uint64(0);
	for (const auto &ch : languageId) {
		// Preserve the original byte conversion and packed-key truncation.
		const auto converted = ConvertKeyChar(ch.unicode());
		if (converted == '-' && !parent) {
			parent = key;
		}
		key = (key << 8) | uint64(converted);
	}
	PluralRule = td_lang_plural_rule(key, parent);
}

QString ReplaceTag<QString>::Replace(QString &&original, const QString &replacement, int replacementPosition) {
	auto result = QString();
	result.reserve(original.size() + replacement.size() - kTagReplacementSize);
	if (replacementPosition > 0) {
		result.append(base::StringViewMid(original, 0, replacementPosition));
	}
	result.append(replacement);
	if (replacementPosition + kTagReplacementSize < original.size()) {
		result.append(base::StringViewMid(original, replacementPosition + kTagReplacementSize));
	}
	return result;
}

} // namespace Lang
