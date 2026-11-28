use super::Write;
use std::ffi::c_void;
use std::io::Write as _;

#[repr(C)]
pub struct HistoryCalendarTime {
    hour: i32,
    minute: i32,
}

#[repr(C)]
pub struct HistoryCalendarDateTime {
    day: i32,
    month: i32,
    year: i32,
    time: HistoryCalendarTime,
}

fn append_date(output: &mut Vec<u8>, date: &HistoryCalendarDateTime) {
    let month = match date.month {
        1 => "January",
        2 => "February",
        3 => "March",
        4 => "April",
        5 => "May",
        6 => "June",
        7 => "July",
        8 => "August",
        9 => "September",
        10 => "October",
        11 => "November",
        12 => "December",
        _ => "Unknown",
    };
    write!(output, "{} {} {}", date.day, month, date.year).unwrap();
}

pub(super) fn append_time(output: &mut Vec<u8>, time: &HistoryCalendarTime) {
    write!(output, "{:02}:{:02}", time.hour, time.minute).unwrap();
}

pub(super) fn append_date_and_time(output: &mut Vec<u8>, date: &HistoryCalendarDateTime) {
    append_date(output, date);
    output.extend_from_slice(b" at ");
    append_time(output, &date.time);
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_history_calendar(
    date: &HistoryCalendarDateTime,
    include_time: bool,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    if include_time {
        append_date_and_time(&mut output, date);
    } else {
        append_date(&mut output, date);
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
