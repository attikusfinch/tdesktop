/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_birthday.h"

#include "data/data_birthday_bridge.h"

#include "base/timer_rpl.h"
#include "lang/lang_keys.h"

#include <QtCore/QDate>

namespace Data {
Birthday::Birthday(int day, int month, int year)
: _value(tdesktop_birthday_create(day, month, year)) {
}

Birthday Birthday::FromSerialized(int value) {
	auto result = Birthday();
	result._value = tdesktop_birthday_from_serialized(value);
	return result;
}

int Birthday::serialize() const {
	return _value;
}

bool Birthday::valid() const {
	return _value != 0;
}

int Birthday::day() const {
	return tdesktop_birthday_day(_value);
}

int Birthday::month() const {
	return tdesktop_birthday_month(_value);
}

int Birthday::year() const {
	return tdesktop_birthday_year(_value);
}

QString BirthdayText(Birthday date, bool fullMonth) {
	const auto wrapMonth = fullMonth
		? Lang::MonthDay
		: Lang::MonthSmall;
	if (const auto year = date.year()) {
		return tr::lng_month_day_year(
			tr::now,
			lt_month,
			wrapMonth(date.month())(tr::now),
			lt_day,
			QString::number(date.day()),
			lt_year,
			QString::number(year));
	} else if (date) {
		return tr::lng_month_day(
			tr::now,
			lt_month,
			wrapMonth(date.month())(tr::now),
			lt_day,
			QString::number(date.day()));
	}
	return QString();
}

QString BirthdayCake() {
	return QString::fromUtf8("\xf0\x9f\x8e\x82");
}

int BirthdayAge(Birthday date) {
	if (!date.year()) {
		return 0;
	}
	const auto now = QDate::currentDate();
	return tdesktop_birthday_age(
		date.serialize(),
		now.year(),
		now.month(),
		now.day());
}

bool IsBirthdayToday(Birthday date) {
	if (!date) {
		return false;
	}
	const auto now = QDate::currentDate();
	return tdesktop_birthday_is_today(date.serialize(), now.month(), now.day());
}

rpl::producer<bool> IsBirthdayTodayValue(Birthday date) {
	return rpl::single() | rpl::then(base::timer_each(
		60 * crl::time(1000)
	)) | rpl::map([=] {
		return IsBirthdayToday(date);
	}) | rpl::distinct_until_changed();
}

} // namespace Data
