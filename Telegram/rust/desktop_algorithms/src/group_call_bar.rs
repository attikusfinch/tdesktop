// Private ABI shared with group_call_bar_bridge.h.
const DAY: i64 = 24 * 60 * 60;

#[repr(C)]
pub struct Countdown {
    days: i64,
    hours: i64,
    minutes: i64,
    seconds: i64,
    late: bool,
}

#[repr(u8)]
pub enum Schedule {
    Join,
    ClearSchedule,
    CreateSchedule,
    UpdateSchedule,
}

#[repr(C)]
pub struct ButtonPosition {
    inset: i32,
    top: i32,
    centered: bool,
}

#[repr(C)]
pub struct TextGeometry {
    status_top: i32,
    available: i32,
    elide: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_precise_date(now: i64, date: i32, unix_now: i32) -> i64 {
    now + (i64::from(date) - i64::from(unix_now)) * 1000
}

fn rounded_seconds(duration: i64) -> i64 {
    ((duration.abs() as f64) / 1000.0).round() as i64
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_countdown(duration: i64) -> Countdown {
    let left = rounded_seconds(duration);
    Countdown {
        days: left / DAY,
        hours: (left % DAY) / 3600,
        minutes: (left % 3600) / 60,
        seconds: left % 60,
        late: duration < 0 && left > 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_next_tick(duration: i64, days: bool) -> i64 {
    if days {
        return (rounded_seconds(duration) % DAY) * 1000;
    }
    let next = duration.abs() % 1000;
    let fraction = (next + 500) % 1000;
    if (400..=600).contains(&fraction) {
        -1
    } else if duration < 0 {
        1000 - next
    } else {
        next
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_schedule(date: i32, scheduled: bool) -> Schedule {
    match (date != 0, scheduled) {
        (false, false) => Schedule::Join,
        (false, true) => Schedule::ClearSchedule,
        (true, false) => Schedule::CreateSchedule,
        (true, true) => Schedule::UpdateSchedule,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_narrow(width: i32, min_width: i32) -> bool {
    width < min_width / 2
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_content_top(height: i32, line: i32, item_height: i32) -> i32 {
    (height - line - item_height) / 2 + line
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_button(
    width: i32,
    button_width: i32,
    min_width: i32,
    height: i32,
    line: i32,
    button_height: i32,
) -> ButtonPosition {
    let top = tdesktop_group_call_content_top(height, line, button_height);
    let centered = tdesktop_group_call_narrow(width, min_width);
    ButtonPosition {
        inset: if centered {
            (width - button_width) / 2
        } else {
            top
        },
        top,
        centered,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_text(
    left: i32,
    title_top: i32,
    font_height: i32,
    button_x: i32,
    title_width: i32,
) -> TextGeometry {
    let available = button_x - left;
    TextGeometry {
        status_top: title_top + font_height,
        available,
        elide: title_width > available,
    }
}
