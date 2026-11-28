/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

const TOP: i32 = 1 << 1;
const LEFT: i32 = 1 << 3;
const RIGHT: i32 = 1 << 5;
const BOTTOM: i32 = 1 << 7;

#[repr(C)]
pub struct AlbumSize {
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct AlbumPlacement {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    sides: i32,
}

fn place(x: i32, y: i32, width: i32, height: i32, sides: i32) -> AlbumPlacement {
    AlbumPlacement {
        x,
        y,
        width,
        height,
        sides,
    }
}

fn round(value: f64) -> i32 {
    // base::SafeRound uses std::round, including negative half ties.
    assert!(!value.is_nan());
    value.round() as i32
}

// Preserve the operand order of std::min and std::max, including unordered values.
fn min(first: f64, second: f64) -> f64 {
    if second < first {
        second
    } else {
        first
    }
}

fn max(first: f64, second: f64) -> f64 {
    if first < second {
        second
    } else {
        first
    }
}

struct Grid {
    width: i32,
    min_width: i32,
    gap: i32,
}

impl Grid {
    fn layout(&self, sizes: &[AlbumSize], output: &mut [AlbumPlacement]) {
        let width = self.width;
        match sizes {
            [] => return,
            [size] => {
                let height = size.height * width / size.width;
                output[0] = place(0, 0, width, height, LEFT | TOP | RIGHT | BOTTOM);
                return;
            }
            _ => {}
        }

        let ratios: Vec<_> = sizes
            .iter()
            .map(|size| f64::from(size.width) / f64::from(size.height))
            .collect();
        let average = ratios.iter().fold(1.0, |sum, ratio| sum + ratio) / sizes.len() as f64;
        if sizes.len() >= 5 || ratios.iter().any(|&ratio| ratio > 2.0) {
            self.complex(&ratios, average, output);
            return;
        }

        let proportion = |ratio: f64| {
            if ratio > 1.2 {
                'w'
            } else if ratio < 0.8 {
                'n'
            } else {
                'q'
            }
        };
        let first = proportion(ratios[0]);
        match ratios.as_slice() {
            &[a, b] => {
                let second = proportion(b);
                if first == 'w'
                    && second == 'w'
                    && average > 1.4 * (f64::from(width) / f64::from(width))
                    && b - a < 0.2
                {
                    self.two_stacked(a, b, output);
                } else {
                    let equal = first == second && first != 'n';
                    self.two_columns(a, b, equal, output);
                }
            }
            &[a, b, c] if first == 'n' => self.three_left(a, b, c, output),
            &[a, b, c] => self.three_top(a, b, c, output),
            &[a, b, c, d] if first == 'w' => self.four_top(a, b, c, d, output),
            &[a, b, c, d] => self.four_left(a, b, c, d, output),
            _ => unreachable!(),
        }
    }

    fn two_stacked(&self, a: f64, b: f64, output: &mut [AlbumPlacement]) {
        let width = self.width;
        let gap = self.gap;
        let height = round(min(
            f64::from(width) / a,
            min(f64::from(width) / b, f64::from(width - gap) / 2.0),
        ));
        output[0] = place(0, 0, width, height, LEFT | TOP | RIGHT);
        output[1] = place(0, height + gap, width, height, LEFT | BOTTOM | RIGHT);
    }

    fn two_columns(&self, a: f64, b: f64, equal: bool, output: &mut [AlbumPlacement]) {
        let width = self.width;
        let gap = self.gap;
        let available = width - gap;
        let (left, right, height) = if equal {
            let half = available / 2;
            let height = round(min(
                f64::from(half) / a,
                min(f64::from(half) / b, f64::from(width)),
            ));
            (half, half, height)
        } else {
            let minimum = round(f64::from(self.min_width) * 1.5);
            let right = round(max(
                0.4 * f64::from(available),
                f64::from(available) / a / (1.0 / a + 1.0 / b),
            ))
            .min(available - minimum);
            let left = width - right - gap;
            let height = width.min(round(min(f64::from(left) / a, f64::from(right) / b)));
            (left, right, height)
        };
        output[0] = place(0, 0, left, height, TOP | LEFT | BOTTOM);
        output[1] = place(left + gap, 0, right, height, TOP | RIGHT | BOTTOM);
    }

    fn three_left(&self, a: f64, b: f64, c: f64, output: &mut [AlbumPlacement]) {
        let width = self.width;
        let gap = self.gap;
        let available = f64::from(width - gap);
        let third = round(min(available / 2.0, b * available / (c + b)));
        let second = width - third - gap;
        let right = self.min_width.max(round(min(
            available / 2.0,
            min(f64::from(third) * c, f64::from(second) * b),
        )));
        let left = round(f64::from(width) * a).min(width - gap - right);
        output[0] = place(0, 0, left, width, TOP | LEFT | BOTTOM);
        output[1] = place(left + gap, 0, right, second, TOP | RIGHT);
        output[2] = place(left + gap, second + gap, right, third, BOTTOM | RIGHT);
    }

    fn three_top(&self, a: f64, b: f64, c: f64, output: &mut [AlbumPlacement]) {
        let width = self.width;
        let gap = self.gap;
        let top = round(min(f64::from(width) / a, f64::from(width - gap) * 0.66));
        let left = (width - gap) / 2;
        let bottom = (width - top - gap).min(round(min(f64::from(left) / b, f64::from(left) / c)));
        let right = width - left - gap;
        output[0] = place(0, 0, width, top, LEFT | TOP | RIGHT);
        output[1] = place(0, top + gap, left, bottom, BOTTOM | LEFT);
        output[2] = place(left + gap, top + gap, right, bottom, BOTTOM | RIGHT);
    }

    fn four_top(&self, a: f64, b: f64, c: f64, d: f64, output: &mut [AlbumPlacement]) {
        let width = self.width;
        let gap = self.gap;
        let top = round(min(f64::from(width) / a, f64::from(width - gap) * 0.66));
        let available = f64::from(width - 2 * gap);
        let height = round(available / (b + c + d));
        let left = self
            .min_width
            .max(round(min(available * 0.4, f64::from(height) * b)));
        let right = round(max(
            max(f64::from(self.min_width), available * 0.33),
            f64::from(height) * d,
        ));
        let middle = width - left - right - 2 * gap;
        let bottom = (width - top - gap).min(height);
        output[0] = place(0, 0, width, top, LEFT | TOP | RIGHT);
        output[1] = place(0, top + gap, left, bottom, BOTTOM | LEFT);
        output[2] = place(left + gap, top + gap, middle, bottom, BOTTOM);
        output[3] = place(
            left + gap + middle + gap,
            top + gap,
            right,
            bottom,
            RIGHT | BOTTOM,
        );
    }

    fn four_left(&self, a: f64, b: f64, c: f64, d: f64, output: &mut [AlbumPlacement]) {
        let width = self.width;
        let gap = self.gap;
        let left = round(min(f64::from(width) * a, f64::from(width - gap) * 0.6));
        let ideal_right = round(f64::from(width - 2 * gap) / (1.0 / b + 1.0 / c + 1.0 / d));
        let top = round(f64::from(ideal_right) / b);
        let middle = round(f64::from(ideal_right) / c);
        let bottom = width - top - middle - 2 * gap;
        let right = self.min_width.max((width - left - gap).min(ideal_right));
        output[0] = place(0, 0, left, width, TOP | LEFT | BOTTOM);
        output[1] = place(left + gap, 0, right, top, TOP | RIGHT);
        output[2] = place(left + gap, top + gap, right, middle, RIGHT);
        output[3] = place(
            left + gap,
            top + middle + 2 * gap,
            right,
            bottom,
            BOTTOM | RIGHT,
        );
    }

    fn complex(&self, ratios: &[f64], average: f64, output: &mut [AlbumPlacement]) {
        let cropped: Vec<_> = ratios
            .iter()
            .map(|&ratio| {
                if average > 1.1 {
                    ratio.clamp(1.0, 2.75)
                } else {
                    ratio.clamp(0.6667, 1.0)
                }
            })
            .collect();
        let count = cropped.len();
        let gap = self.gap;
        let target_height = f64::from(self.width * 4 / 3);
        let mut best_counts = [0; 4];
        let mut best_heights = [0.0; 4];
        let mut best_rows = 0;
        let mut best_diff = 0.0;
        let mut consider = |counts: &[usize]| {
            let mut heights = [0.0; 4];
            let mut offset = 0;
            for (&length, height) in counts.iter().zip(&mut heights) {
                let sum = cropped[offset..offset + length]
                    .iter()
                    .fold(0.0, |sum, ratio| sum + ratio);
                *height = f64::from(self.width - (length as i32 - 1) * gap) / sum;
                offset += length;
            }
            let heights = &heights[..counts.len()];
            let total_height = heights.iter().fold(0.0, |sum, height| sum + height)
                + f64::from(gap * (counts.len() as i32 - 1));
            let min_height = heights[1..].iter().copied().fold(heights[0], min);
            let short = if min_height < f64::from(self.min_width) {
                1.5
            } else {
                1.0
            };
            let descending = if counts.windows(2).any(|pair| pair[0] > pair[1]) {
                1.5
            } else {
                1.0
            };
            let diff = (total_height - target_height).abs() * short * descending;
            if best_rows == 0 || diff < best_diff {
                best_rows = counts.len();
                best_counts[..best_rows].copy_from_slice(counts);
                best_heights[..best_rows].copy_from_slice(heights);
                best_diff = diff;
            }
        };

        // Candidate order breaks ties. Enumerate two, three, then four rows.
        for first in 1..count {
            let second = count - first;
            if first <= 3 && second <= 3 {
                consider(&[first, second]);
            }
        }
        let middle_limit = if average < 0.85 { 4 } else { 3 };
        for first in 1..count - 1 {
            for second in 1..count - first {
                let third = count - first - second;
                if first <= 3 && second <= middle_limit && third <= 3 {
                    consider(&[first, second, third]);
                }
            }
        }
        for first in 1..count - 1 {
            for second in 1..count - first {
                for third in 1..count - first - second {
                    let fourth = count - first - second - third;
                    if first <= 3 && second <= 3 && third <= 3 && fourth <= 3 {
                        consider(&[first, second, third, fourth]);
                    }
                }
            }
        }
        assert!(best_rows != 0);

        let mut index = 0;
        let mut y = 0;
        for row in 0..best_rows {
            let columns = best_counts[row];
            let line_height = best_heights[row];
            let height = round(line_height);
            let row_sides =
                (if row == 0 { TOP } else { 0 }) | (if row + 1 == best_rows { BOTTOM } else { 0 });
            let mut x = 0;
            for column in 0..columns {
                let last = column + 1 == columns;
                let sides = row_sides
                    | (if column == 0 { LEFT } else { 0 })
                    | (if last { RIGHT } else { 0 });
                let width = if last {
                    self.width - x
                } else {
                    round(cropped[index] * line_height)
                };
                output[index] = place(x, y, width, height, sides);
                x += width + gap;
                index += 1;
            }
            y += height + gap;
        }
    }
}

/// # Safety
///
/// For nonzero count, sizes must point to count initialized inputs and output
/// must point to count initialized, writable placements. Both buffers must be
/// aligned, valid for the call, and non-overlapping.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_album_layout(
    sizes: *const AlbumSize,
    count: usize,
    max_width: i32,
    min_width: i32,
    spacing: i32,
    output: *mut AlbumPlacement,
) {
    if count == 0 {
        return;
    }
    let sizes = unsafe { slice::from_raw_parts(sizes, count) };
    let output = unsafe { slice::from_raw_parts_mut(output, count) };
    Grid {
        width: max_width,
        min_width,
        gap: spacing,
    }
    .layout(sizes, output);
}
