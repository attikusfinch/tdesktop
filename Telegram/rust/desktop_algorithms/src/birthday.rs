// Keep these limits in sync with Data::Birthday's public constants.
const YEAR_MIN: i32 = 1875;
const YEAR_MAX: i32 = 2100;

#[no_mangle]
pub extern "C" fn tdesktop_birthday_month_days(year: i32, month: i32) -> i32 {
    match month {
        2 if year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) => 29,
        2 => 28,
        4 | 6 | 9 | 11 => 30,
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_birthday_create(day: i32, month: i32, year: i32) -> i32 {
    if (year == 0 || (YEAR_MIN..=YEAR_MAX).contains(&year))
        && (1..=tdesktop_birthday_month_days(year, month)).contains(&day)
    {
        day + month * 100 + year * 10000
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_birthday_from_serialized(value: i32) -> i32 {
    tdesktop_birthday_create(
        tdesktop_birthday_day(value),
        tdesktop_birthday_month(value),
        tdesktop_birthday_year(value),
    )
}

#[no_mangle]
pub extern "C" fn tdesktop_birthday_day(value: i32) -> i32 {
    value % 100
}

#[no_mangle]
pub extern "C" fn tdesktop_birthday_month(value: i32) -> i32 {
    (value / 100) % 100
}

#[no_mangle]
pub extern "C" fn tdesktop_birthday_year(value: i32) -> i32 {
    value / 10000
}

#[no_mangle]
pub extern "C" fn tdesktop_birthday_age(value: i32, year: i32, month: i32, day: i32) -> i32 {
    let birth_year = tdesktop_birthday_year(value);
    let birth_month = tdesktop_birthday_month(value);
    let birth_day = tdesktop_birthday_day(value);
    if birth_year == 0 || (birth_year, birth_month, birth_day) >= (year, month, day) {
        return 0;
    }

    // An invalid QDate (February 29 in a common year) sorts before today.
    let before_anniversary = birth_day <= tdesktop_birthday_month_days(year, birth_month)
        && (month, day) < (birth_month, birth_day);
    year - birth_year - i32::from(before_anniversary)
}

#[no_mangle]
pub extern "C" fn tdesktop_birthday_is_today(value: i32, month: i32, day: i32) -> bool {
    value != 0 && tdesktop_birthday_month(value) == month && tdesktop_birthday_day(value) == day
}
