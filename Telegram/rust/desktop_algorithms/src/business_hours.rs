use std::{ffi::c_void, slice};

const DAY: i32 = 24 * 3600;
const WEEK: i32 = 7 * DAY;
const NEXT_DAY_MAX: i32 = 6 * 3600;

#[repr(C)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub struct Interval {
    start: i32,
    end: i32,
}

impl Interval {
    fn new(start: i32, end: i32) -> Self {
        Self { start, end }
    }

    fn valid(self) -> bool {
        self.start < self.end
    }

    fn intersect(self, other: Self) -> Option<Self> {
        let overlap = Self::new(self.start.max(other.start), self.end.min(other.end));
        overlap.valid().then_some(overlap)
    }

    fn shift(self, offset: i32) -> Self {
        Self::new(
            self.start.wrapping_add(offset),
            self.end.wrapping_add(offset),
        )
    }
}

fn sort_and_merge(list: &mut Vec<Interval>) {
    list.retain(|interval| interval.valid());
    list.sort_unstable_by_key(|interval| interval.start);
    let mut count = 0;
    for index in 0..list.len() {
        let interval = list[index];
        if count != 0 && interval.start <= list[count - 1].end {
            list[count - 1].end = list[count - 1].end.max(interval.end);
        } else {
            list[count] = interval;
            count += 1;
        }
    }
    list.truncate(count);
}

fn normalize(mut list: Vec<Interval>) -> Vec<Interval> {
    sort_and_merge(&mut list);
    // The wrapped intervals cannot intersect the rollover window again.
    let mut wrapped = Vec::new();
    let window = Interval::new(WEEK, WEEK + DAY);
    while let Some(last) = list.last_mut() {
        let Some(tail) = last.intersect(window) else {
            break;
        };
        last.end = tail.start;
        if !last.valid() {
            list.pop();
        }
        wrapped.push(tail.shift(-WEEK));
    }
    list.append(&mut wrapped);
    sort_and_merge(&mut list);
    list
}

fn extract_day(intervals: &[Interval], day: i32) -> Vec<Interval> {
    let mut list = Vec::new();
    for &interval in intervals {
        for offset in [day, day + 7, day - 7] {
            let window = Interval::new((offset - 1) * DAY, (offset + 2) * DAY);
            if let Some(overlap) = interval.intersect(window) {
                list.push(overlap.shift(-offset * DAY));
            }
        }
    }
    let mut list = normalize(list);
    list.retain(|interval| interval.end > 0 && interval.start < DAY);
    let day_window = Interval::new(0, DAY);
    if let Some(last) = list.last_mut() {
        if last.start <= 0 && last.end >= DAY {
            *last = day_window;
        } else if last.end > DAY + NEXT_DAY_MAX {
            *last = last.intersect(day_window).unwrap();
        }
    }
    if let Some(first) = list.first_mut() {
        if first.start <= 0 {
            if first.start < 0 && first.end <= NEXT_DAY_MAX && first.start > -DAY {
                list.remove(0);
            } else if let Some(overlap) = first.intersect(day_window) {
                *first = overlap;
            } else {
                list.remove(0);
            }
        }
    }
    list
}

fn remove_day(intervals: &[Interval], day: i32) -> Vec<Interval> {
    let mut list = normalize(intervals.to_vec());
    let start = day.wrapping_mul(DAY);
    let end = start.wrapping_add(DAY);
    let before = Interval::new(0, start);
    let after = Interval::new(end, WEEK);
    let mut index = 0;
    let mut count = list.len();
    while index < count {
        let interval = list[index];
        if interval.end <= start || interval.start >= end {
            index += 1;
            continue;
        }
        // Keep a short continuation from the previous day, including Sunday into Monday.
        if interval.end <= start.wrapping_add(NEXT_DAY_MAX)
            && (interval.start < start
                || (day == 0 && interval.start == start && list.last().unwrap().end >= WEEK))
        {
            index += 1;
            continue;
        }
        if let Some(first) = interval.intersect(before) {
            // The native editor clips to the earlier part first. An interval
            // spanning both sides of the removed day loses its later part.
            list[index] = first;
        } else if let Some(second) = interval.intersect(after) {
            list[index] = second;
        } else {
            list.remove(index);
            count -= 1;
            continue;
        }
        index += 1;
    }
    normalize(list)
}

type Output = unsafe extern "C" fn(*mut c_void, *const Interval, usize);

unsafe fn input<'a>(list: *const Interval, count: usize) -> &'a [Interval] {
    if count == 0 {
        &[]
    } else {
        slice::from_raw_parts(list, count)
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_business_hours_normalize(
    list: *const Interval,
    count: usize,
    context: *mut c_void,
    output: Output,
) {
    let result = normalize(input(list, count).to_vec());
    output(context, result.as_ptr(), result.len());
}

#[no_mangle]
pub unsafe extern "C" fn tg_business_hours_extract_day(
    list: *const Interval,
    count: usize,
    day: i32,
    context: *mut c_void,
    output: Output,
) {
    let result = extract_day(input(list, count), day);
    output(context, result.as_ptr(), result.len());
}

#[no_mangle]
pub unsafe extern "C" fn tg_business_hours_remove_day(
    list: *const Interval,
    count: usize,
    day: i32,
    context: *mut c_void,
    output: Output,
) {
    let result = remove_day(input(list, count), day);
    output(context, result.as_ptr(), result.len());
}

#[no_mangle]
pub unsafe extern "C" fn tg_business_hours_replace_day(
    list: *const Interval,
    count: usize,
    day: i32,
    replacement: *const Interval,
    replacement_count: usize,
    context: *mut c_void,
    output: Output,
) {
    let mut result = remove_day(input(list, count), day);
    let offset = day.wrapping_mul(DAY);
    result.extend(
        input(replacement, replacement_count)
            .iter()
            .map(|interval| interval.shift(offset)),
    );
    let result = normalize(result);
    output(context, result.as_ptr(), result.len());
}

#[no_mangle]
pub unsafe extern "C" fn tg_business_hours_is_full_open(
    list: *const Interval,
    count: usize,
) -> bool {
    // Either accepted first interval is valid by itself, so no scan is needed.
    input(list, count)
        .first()
        .is_some_and(|first| first.start == 0 && (first.end == DAY || first.end == DAY - 60))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn removing_a_day_from_a_continuous_week_keeps_the_earlier_part() {
        let result = remove_day(&[Interval::new(0, WEEK)], 2);
        assert!(result == [Interval::new(0, 2 * DAY)]);
    }
}
