// Copyright information: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::ffi::c_void;

#[repr(C)]
pub struct Band {
    left: i32,
    width: i32,
    logical_width: i32,
}

#[no_mangle]
pub extern "C" fn iv_article_structure_band(
    left: i32,
    width: i32,
    logical_width: i32,
    padding_left: i32,
    padding_right: i32,
) -> Band {
    Band {
        left: left + padding_left,
        width: (width - padding_left - padding_right).max(1),
        logical_width: (logical_width - padding_left - padding_right).max(1),
    }
}

fn quote_content_width(available: i32, max_width: i32, pullquote: u8) -> i32 {
    if pullquote != 0 {
        available.min(max_width.max(1))
    } else {
        available
    }
}

fn quote_overhead(visual_depth: i32, quote_depth: i32, indent: i32) -> i32 {
    (visual_depth - quote_depth).max(0) * indent
}

#[repr(C)]
pub struct QuoteAnalysis {
    overhead: i32,
    child_width: i32,
    child_depth: i32,
}

#[no_mangle]
pub extern "C" fn iv_article_structure_quote_analysis(
    width: i32,
    visual_depth: i32,
    quote_depth: i32,
    indent: i32,
    padding: i32,
    reserve: i32,
    max_width: i32,
    pullquote: u8,
) -> QuoteAnalysis {
    let overhead = quote_overhead(visual_depth, quote_depth, indent);
    QuoteAnalysis {
        overhead,
        child_width: quote_content_width(
            (width - overhead - padding - reserve).max(1),
            max_width,
            pullquote,
        ),
        child_depth: visual_depth + 1,
    }
}

#[repr(C)]
pub struct QuoteBand {
    left: i32,
    width: i32,
    child_width: i32,
    child_logical_width: i32,
    available_width: i32,
    child_left: i32,
    child_depth: i32,
}

fn centered_content_left(left: i32, padding: i32, reserve: i32, available: i32, width: i32) -> i32 {
    left + padding + reserve + (available - width) / 2
}

#[no_mangle]
pub extern "C" fn iv_article_structure_quote_band(
    left: i32,
    width: i32,
    logical_width: i32,
    visual_depth: i32,
    quote_depth: i32,
    indent: i32,
    padding_left: i32,
    padding_right: i32,
    reserve: i32,
    max_width: i32,
    pullquote: u8,
) -> QuoteBand {
    let overhead = quote_overhead(visual_depth, quote_depth, indent);
    let left = left + overhead;
    let width = (width - overhead).max(1);
    let logical_width = (logical_width - overhead).max(1);
    let available = (width - padding_left - padding_right - 2 * reserve).max(1);
    let logical_available = (logical_width - padding_left - padding_right - 2 * reserve).max(1);
    let child_width = quote_content_width(available, max_width, pullquote);
    let child_left = if pullquote != 0 {
        centered_content_left(left, padding_left, reserve, available, child_width)
    } else {
        left + padding_left
    };
    QuoteBand {
        left,
        width,
        child_width,
        child_logical_width: quote_content_width(logical_available, max_width, pullquote),
        available_width: available,
        child_left,
        child_depth: visual_depth + 1,
    }
}

#[repr(C)]
pub struct PullquoteChild {
    text_width: i32,
    natural_width: i32,
    override_width: i32,
    can_tighten: u8,
    has_override: u8,
}

#[repr(C)]
pub struct PullquoteFrame {
    left: i32,
    width: i32,
    child_left: i32,
    child_width: i32,
    centered_shift: i32,
}

fn tight_text_width(children: &[PullquoteChild]) -> i32 {
    let mut result = 0;
    for child in children {
        if child.can_tighten == 0 {
            return 0;
        }
        let width = if child.has_override != 0 {
            child.override_width.max(1).min(child.text_width.max(1))
        } else {
            child.natural_width.min(child.text_width)
        };
        result = result.max(width);
    }
    result
}

/// The caller lends a valid band and a contiguous array for this call only.
#[no_mangle]
pub unsafe extern "C" fn iv_article_structure_pullquote(
    band: *const QuoteBand,
    padding_left: i32,
    padding_right: i32,
    reserve: i32,
    children: *const PullquoteChild,
    count: usize,
) -> PullquoteFrame {
    let band = unsafe { &*band };
    let children = if count == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(children, count) }
    };
    let tight = tight_text_width(children);
    let (child_left, child_width) = if tight > 0 && tight < band.child_width {
        (
            centered_content_left(
                band.left,
                padding_left,
                reserve,
                band.available_width,
                tight,
            ),
            tight,
        )
    } else {
        (band.child_left, band.child_width)
    };
    let width = padding_left + 2 * reserve + child_width + padding_right;
    let shift = (band.width - width) / 2;
    PullquoteFrame {
        left: band.left + shift,
        width,
        child_left,
        child_width,
        centered_shift: shift.max(0),
    }
}

#[repr(C)]
pub struct BaselineNode {
    block: *const c_void,
    child_count: usize,
    height: i32,
    top: i32,
    baseline: i32,
    from_children: u8,
}

/// The callback borrows stable native nodes and returns metadata by value.
/// Rust only passes opaque node pointers back to it with in-range child indices.
#[no_mangle]
pub unsafe extern "C" fn iv_article_structure_baseline(
    mut node: BaselineNode,
    child: unsafe extern "C" fn(*const c_void, usize) -> BaselineNode,
    ascent: i32,
    children_only: u8,
) -> i32 {
    let mut force_children = children_only != 0;
    loop {
        if !force_children && node.baseline >= 0 {
            return node.baseline;
        }
        if force_children || node.from_children != 0 {
            let first = (0..node.child_count)
                .map(|index| unsafe { child(node.block, index) })
                .find(|candidate| candidate.height > 0);
            if let Some(first) = first {
                node = first;
                force_children = false;
                continue;
            }
        }
        return node.top + ascent;
    }
}
