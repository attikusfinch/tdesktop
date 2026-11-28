/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * data/data_unread_value.cpp; dialogs/dialogs_common.h at
 * e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
use std::{
    mem::{align_of, size_of},
    panic::{catch_unwind, AssertUnwindSafe},
    ptr,
};

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgUnreadOptional {
    pub value: i32,
    pub present: u8,
    pub reserved: [u8; 3],
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct TgUnreadComputeInput {
    pub after_id: i64,
    pub min_read_till_id: i64,
    pub ids: *const history::MsgId,
    pub length: usize,
    pub was_read_till_id: i64,
    pub skipped_before: i32,
    pub skipped_after: i32,
    pub full_count: i32,
    pub current_unread_count_after: i32,
    pub flags: u32,
    pub reserved: u32,
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct TgUnreadReconcileInput {
    pub skipped_before: i32,
    pub skipped_after: i32,
    pub was_size: i32,
    pub now_size: i32,
    pub full_count: i32,
    pub flags: u32,
    pub to_front: u8,
    pub aliased: u8,
    pub reserved: [u8; 6],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgUnreadReconciled {
    pub skipped_before: i32,
    pub skipped_after: i32,
    pub full_count: i32,
    pub flags: u32,
}
fn guard<T>(f: impl FnOnce() -> T) -> T {
    catch_unwind(AssertUnwindSafe(f)).unwrap_or_else(|_| std::process::abort())
}
fn span<T>(p: *const T, n: usize, empty_null: bool) -> Option<(usize, usize)> {
    if empty_null && n == 0 && p.is_null() {
        return Some((0, 0));
    }
    let start = p as usize;
    if p.is_null() || !start.is_multiple_of(align_of::<T>()) {
        return None;
    }
    let bytes = size_of::<T>().checked_mul(n)?;
    if bytes > isize::MAX as usize {
        return None;
    }
    Some((start, start.checked_add(bytes)?))
}
fn overlap(a: (usize, usize), b: (usize, usize)) -> bool {
    a.0 < a.1 && b.0 < b.1 && a.0 < b.1 && b.0 < a.1
}
fn disjoint<T, U>(input: *const T, out: *mut U) -> bool {
    match (span(input, 1, false), span(out.cast_const(), 1, false)) {
        (Some(a), Some(b)) => !overlap(a, b),
        _ => false,
    }
}

/// Computes a local unread count without retaining input storage.
/// # Safety
/// Borrowed records and descending ID arrays must be initialized, aligned, live
/// single allocations. Output must be exclusively writable and disjoint from
/// all inputs; array and input record must also be disjoint. The caller guarantees
/// provenance, liveness and synchronization; shape checks cannot prove them.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_unread_compute(
    input: *const TgUnreadComputeInput,
    out: *mut TgUnreadOptional,
) -> u8 {
    guard(|| {
        if !disjoint(input, out) {
            return 255;
        }
        // SAFETY: shape checked; caller guarantees initialized live input.
        let i = unsafe { ptr::read(input) };
        if i.flags & !15 != 0 || i.reserved != 0 {
            return 255;
        }
        if i.length > i32::MAX as usize {
            return 2;
        }
        let Some(ids_range) = span(i.ids, i.length, true) else {
            return 255;
        };
        if overlap(ids_range, span(input, 1, false).unwrap())
            || overlap(ids_range, span(out.cast_const(), 1, false).unwrap())
        {
            return 255;
        }
        let ids = if i.length == 0 {
            &[][..]
        } else {
            // SAFETY: array shape/outer overlap checked; caller guarantees live
            // initialized single-allocation MsgId storage and shared access.
            unsafe { std::slice::from_raw_parts(i.ids, i.length) }
        };
        let result = history::compute_unread_count_locally(history::ComputeUnreadInput {
            after_id: i.after_id,
            min_read_till_id: i.min_read_till_id,
            list: ids,
            skipped_before: (i.flags & 1 != 0).then_some(i.skipped_before),
            skipped_after: (i.flags & 2 != 0).then_some(i.skipped_after),
            full_count: (i.flags & 4 != 0).then_some(i.full_count),
            current_unread_count_after: (i.flags & 8 != 0).then_some(i.current_unread_count_after),
            was_read_till_id: i.was_read_till_id,
        });
        let Ok(value) = result else {
            return 2;
        };
        let value = TgUnreadOptional {
            value: value.unwrap_or(0),
            present: u8::from(value.is_some()),
            reserved: [0; 3],
        };
        // SAFETY: output shape/disjointness checked; caller guarantees exclusive writable storage.
        unsafe { out.write(value) };
        0
    })
}

/// Reconciles explicit skipped-count values without mutating input.
/// # Safety
/// Input must be initialized live aligned single-allocation storage; output
/// must be exclusive writable storage disjoint from input. Caller guarantees
/// lifetime, provenance and synchronization beyond the checked outer shapes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_unread_reconcile(
    input: *const TgUnreadReconcileInput,
    out: *mut TgUnreadReconciled,
) -> u8 {
    guard(|| {
        if !disjoint(input, out) {
            return 255;
        }
        // SAFETY: outer shapes/disjointness checked; caller guarantees initialized input.
        let i = unsafe { ptr::read(input) };
        if i.flags & !3 != 0 || i.reserved != [0; 6] {
            return 255;
        }
        let result = if i.aliased != 0 {
            history::reconcile_aliased_skipped_counts(
                (i.flags & 1 != 0).then_some(i.skipped_before),
                i.was_size,
                i.now_size,
                i.full_count,
            )
        } else {
            history::reconcile_skipped_counts(
                (i.flags & 1 != 0).then_some(i.skipped_before),
                (i.flags & 2 != 0).then_some(i.skipped_after),
                i.to_front != 0,
                i.was_size,
                i.now_size,
                i.full_count,
            )
        };
        let Ok(r) = result else {
            return 2;
        };
        let value = TgUnreadReconciled {
            skipped_before: r.skipped_before.unwrap_or(0),
            skipped_after: r.skipped_after.unwrap_or(0),
            full_count: r.full_count,
            flags: u32::from(r.skipped_before.is_some())
                | (u32::from(r.skipped_after.is_some()) << 1),
        };
        // SAFETY: checked disjoint output shape and caller-guaranteed exclusive writable storage.
        unsafe { out.write(value) };
        0
    })
}

mod history {
    /*
    This file is part of Telegram Desktop's Rust migration, GPL-3.0-or-later.
    Based on data/data_unread_value.cpp at e8b22f48c1ba4900473b6982842e97a05c58ce2b.
    Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
    */
    //! Local unread-count decisions. Native code retains reactive providers.

    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub enum DomainError {
        InvalidReadRange,
        TooManyIds,
        ArithmeticOverflow,
    }

    #[repr(transparent)]
    #[derive(Clone, Copy, Debug)]
    pub struct MsgId(pub i64);

    #[derive(Clone, Copy, Debug)]
    pub struct ComputeUnreadInput<'a> {
        pub after_id: i64,
        pub min_read_till_id: i64,
        /// Original precondition: descending order, permitting duplicates.
        pub list: &'a [MsgId],
        pub skipped_before: Option<i32>,
        pub skipped_after: Option<i32>,
        pub full_count: Option<i32>,
        pub current_unread_count_after: Option<i32>,
        pub was_read_till_id: i64,
    }

    /// Mirrors the original branches; the list must satisfy descending lower-bound
    /// partitioning. Its order is not revalidated on each logarithmic lookup.
    pub fn compute_unread_count_locally(
        i: ComputeUnreadInput<'_>,
    ) -> Result<Option<i32>, DomainError> {
        if i.after_id < i.was_read_till_id {
            return Err(DomainError::InvalidReadRange);
        }
        let size = i32::try_from(i.list.len()).map_err(|_| DomainError::TooManyIds)?;
        let starting =
            i.current_unread_count_after == Some(0) && i.was_read_till_id == 1 && i.after_id > 1;
        let previous = if starting {
            Some(i.full_count.unwrap_or(0))
        } else {
            i.current_unread_count_after
        };
        let read = i.after_id.max(i.min_read_till_id);
        let back_loaded = i.skipped_before == Some(0);
        let front_loaded = i.skipped_after == Some(0);
        let full_loaded = back_loaded && front_loaded;
        let all_unread = read == i.min_read_till_id || (full_loaded && i.list.is_empty());
        if all_unread && full_loaded {
            Ok(Some(size))
        } else if front_loaded && i.list.first().is_some_and(|&first| read >= first.0) {
            Ok(Some(0))
        } else if i.was_read_till_id == read {
            Ok(previous)
        } else if front_loaded && i.list.last().is_some_and(|&last| read >= last.0) {
            Ok(Some(i.list.partition_point(|&id| id.0 > read) as i32))
        } else if i.list.is_empty() {
            Ok(None)
        } else if let Some(previous) = previous.filter(|_| {
            (front_loaded || read <= i.list[0].0)
                && (back_loaded || i.was_read_till_id >= i.list[i.list.len() - 1].0)
        }) {
            let from = i.list.partition_point(|&id| id.0 > read);
            let count = i.list[from..].partition_point(|&id| id.0 > i.was_read_till_id) as i32;
            Ok(Some(sub(previous, count)?.max(0)))
        } else {
            Ok(None)
        }
    }

    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub struct ReconciledCounts {
        pub skipped_before: Option<i32>,
        pub skipped_after: Option<i32>,
        pub full_count: i32,
    }

    fn sub(a: i32, b: i32) -> Result<i32, DomainError> {
        a.checked_sub(b).ok_or(DomainError::ArithmeticOverflow)
    }

    pub fn reconcile_skipped_counts(
        mut before: Option<i32>,
        mut after: Option<i32>,
        to_front: bool,
        was_size: i32,
        now_size: i32,
        full_count: i32,
    ) -> Result<ReconciledCounts, DomainError> {
        let decrement = if to_front { &mut after } else { &mut before };
        if let Some(value) = decrement {
            *value = sub(*value, sub(now_size, was_size)?)?.max(0);
        }
        let checked = full_count.max(now_size);
        match (before, after) {
            (Some(b), Some(a)) => {
                let (b, a) = if to_front {
                    let b = sub(sub(checked, a)?, now_size)?.max(0);
                    (b, sub(sub(checked, b)?, now_size)?)
                } else {
                    let a = sub(sub(checked, b)?, now_size)?.max(0);
                    (sub(sub(checked, a)?, now_size)?, a)
                };
                before = Some(b);
                after = Some(a);
            }
            (Some(b), None) => {
                let b = b.min(sub(checked, now_size)?);
                before = Some(b);
                after = Some(sub(sub(checked, b)?, now_size)?);
            }
            (None, Some(a)) => {
                let a = a.min(sub(checked, now_size)?);
                after = Some(a);
                before = Some(sub(sub(checked, a)?, now_size)?);
            }
            (None, None) => {}
        }
        Ok(ReconciledCounts {
            skipped_before: before,
            skipped_after: after,
            full_count: checked,
        })
    }

    /// The native references may denote the same optional object. Preserve its
    /// sequential updates rather than treating them as two independent values.
    pub fn reconcile_aliased_skipped_counts(
        mut skipped: Option<i32>,
        was_size: i32,
        now_size: i32,
        full_count: i32,
    ) -> Result<ReconciledCounts, DomainError> {
        if let Some(value) = skipped {
            skipped = Some(sub(value, sub(now_size, was_size)?)?.max(0));
        }
        let checked = full_count.max(now_size);
        if let Some(value) = skipped {
            let correct = sub(sub(checked, value)?, now_size)?.max(0);
            skipped = Some(sub(sub(checked, correct)?, now_size)?);
        }
        Ok(ReconciledCounts {
            skipped_before: skipped,
            skipped_after: skipped,
            full_count: checked,
        })
    }
}
