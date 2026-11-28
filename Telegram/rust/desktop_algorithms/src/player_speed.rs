/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const SNAP_SPEEDS: [f64; 7] = [0.8, 1.0, 1.2, 1.5, 1.7, 2.0, 2.2];
const SNAP_RADIUS: f64 = 0.05;
const BOOST_THROTTLE_MS: i64 = 200;
const BOOST_SETTLE_MS: i64 = 120;

#[no_mangle]
pub extern "C" fn tdesktop_player_speed_snap(value: f64, speed: f64, min: f64, max: f64) -> f64 {
    for target in SNAP_SPEEDS {
        if speed > target - SNAP_RADIUS && speed < target + SNAP_RADIUS {
            return (target - min) / (max - min);
        }
    }
    value
}

#[no_mangle]
pub extern "C" fn tdesktop_player_speed_boost_drag(
    speed: f64,
    delta: i32,
    per_unit: f64,
    min: f64,
    max: f64,
) -> f64 {
    (speed + f64::from(delta) / per_unit).clamp(min, max)
}

#[no_mangle]
pub extern "C" fn tdesktop_player_speed_boost_settle(
    speed: f64,
    applied_speed: f64,
    elapsed_ms: i64,
) -> i64 {
    if speed == applied_speed {
        -1
    } else if elapsed_ms >= BOOST_THROTTLE_MS {
        0
    } else {
        BOOST_SETTLE_MS
    }
}
