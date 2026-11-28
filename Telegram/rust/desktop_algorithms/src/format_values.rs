/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const KIB: i64 = 1024;
const MIB: i64 = KIB * KIB;

#[repr(i32)]
enum SizeUnit {
    Bytes,
    Kilobytes,
    Megabytes,
}

#[repr(C)]
pub struct Size {
    ready: i64,
    total: i64,
    unit: SizeUnit,
}

fn tenths(bytes: i64, divisor: i64) -> i64 {
    // Scale in a wider integer so large byte counts retain truncation toward zero.
    (i128::from(bytes) * 10 / i128::from(divisor)) as i64
}

#[no_mangle]
pub extern "C" fn tdesktop_format_size(ready: i64, total: i64, progress: bool) -> Size {
    let (ready, total, unit) = if total >= MIB {
        (tenths(ready, MIB), tenths(total, MIB), SizeUnit::Megabytes)
    } else if total >= KIB {
        let (ready, total) = if progress {
            (ready / KIB, total / KIB)
        } else {
            (tenths(ready, KIB), tenths(total, KIB))
        };
        (ready, total, SizeUnit::Kilobytes)
    } else {
        (ready, total, SizeUnit::Bytes)
    };
    Size { ready, total, unit }
}

#[repr(C)]
pub struct Duration {
    hours: i64,
    minutes: i64,
    seconds: i64,
}

#[no_mangle]
pub extern "C" fn tdesktop_format_duration(seconds: i64, clock: bool) -> Duration {
    if clock {
        Duration {
            hours: seconds / 3600,
            minutes: seconds % 3600 / 60,
            seconds: seconds % 60,
        }
    } else if seconds >= 60 {
        Duration {
            hours: 0,
            minutes: seconds / 60,
            seconds: seconds % 60,
        }
    } else {
        Duration {
            hours: 0,
            minutes: 0,
            seconds,
        }
    }
}

const MINUTE: f64 = 60.0;
const HOUR: f64 = 60.0 * MINUTE;
const DAY: f64 = 24.0 * HOUR;
const WEEK: f64 = 7.0 * DAY;
const MONTH: f64 = 31.0 * DAY;
const YEAR: f64 = 365.0 * DAY;

#[repr(i32)]
pub enum TtlStyle {
    Full,
    After,
    Tiny,
    Mute,
    MuteTiny,
}

#[repr(i32)]
enum TtlUnit {
    Empty,
    Seconds,
    Minutes,
    Hours,
    Days,
    Weeks,
    Months,
    Years,
}

#[repr(C)]
pub struct Ttl {
    count: f64,
    extra_days: i32,
    unit: TtlUnit,
}

fn ttl(unit: TtlUnit, count: f64) -> Ttl {
    Ttl {
        count,
        extra_days: -1,
        unit,
    }
}

fn full_ttl(seconds: f64) -> Ttl {
    use TtlUnit::*;

    if seconds < DAY {
        ttl(Hours, f64::from((seconds / HOUR) as i32))
    } else if seconds < WEEK {
        ttl(Days, f64::from((seconds / DAY) as i32))
    } else if seconds < MONTH {
        let days = (seconds / DAY) as i32;
        let mut result = ttl(Weeks, f64::from(days / 7));
        // The original weeks-only rule tests the whole seconds, including when
        // the residual day count is zero.
        if seconds as i32 % 7 != 0 {
            result.extra_days = days % 7;
        }
        result
    } else if seconds <= 11.0 * MONTH {
        ttl(Months, f64::from((seconds / MONTH) as i32))
    } else {
        ttl(Years, (seconds / YEAR).round())
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_format_ttl(seconds: f64, style: TtlStyle) -> Ttl {
    use TtlUnit::*;

    let (hour_limit, capped, round_counts) = match style {
        TtlStyle::Full => return full_ttl(seconds),
        TtlStyle::Mute if seconds <= MINUTE => return ttl(Seconds, seconds),
        TtlStyle::Mute if seconds <= 59.0 * MINUTE => {
            return ttl(Minutes, f64::from((seconds / MINUTE) as i32));
        }
        TtlStyle::Mute => return full_ttl(seconds),
        TtlStyle::MuteTiny if seconds <= MINUTE => return ttl(Empty, 0.0),
        TtlStyle::MuteTiny if seconds <= 59.0 * MINUTE => {
            return ttl(Minutes, (seconds / MINUTE).round());
        }
        TtlStyle::MuteTiny => (23.0 * HOUR, true, true),
        TtlStyle::After => (23.0 * HOUR, false, false),
        TtlStyle::Tiny => (9.0 * HOUR, true, false),
    };
    let (unit, count) = if seconds <= hour_limit {
        (Hours, seconds / HOUR)
    } else if seconds <= 6.0 * DAY {
        (Days, seconds / DAY)
    } else if seconds <= 3.0 * WEEK {
        (Weeks, seconds / WEEK)
    } else if seconds <= 11.0 * MONTH {
        (Months, seconds / MONTH)
    } else if !capped || seconds <= 366.0 * DAY {
        return ttl(Years, (seconds / YEAR).round());
    } else {
        return ttl(Empty, 0.0);
    };
    ttl(
        unit,
        if round_counts {
            count.round()
        } else {
            f64::from(count as i32)
        },
    )
}

#[repr(i32)]
pub enum SongTitle {
    Unknown,
    Filename,
    Metadata,
}

#[no_mangle]
pub extern "C" fn tdesktop_format_song_title(
    filename: bool,
    title: bool,
    performer: bool,
) -> SongTitle {
    if title {
        SongTitle::Metadata
    } else if !performer && filename {
        SongTitle::Filename
    } else {
        SongTitle::Unknown
    }
}
