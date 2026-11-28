use std::collections::HashMap;

// PreparedEditBlockContainerKind::ListItemChildren.
const LIST_ITEM_CHILDREN: i32 = 2;

#[repr(C)]
#[derive(PartialEq, Eq, PartialOrd, Ord, Hash)]
pub struct Step {
    kind: i32,
    block: i32,
    item: i32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Path {
    steps: *const Step,
    count: usize,
    index: i32,
}

impl Path {
    // Every ABI caller keeps its backing arrays alive throughout the call.
    unsafe fn steps(&self) -> &[Step] {
        if self.count == 0 {
            &[]
        } else {
            unsafe { std::slice::from_raw_parts(self.steps, self.count) }
        }
    }

    unsafe fn key(&self) -> (&[Step], i32) {
        (unsafe { self.steps() }, self.index)
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Range {
    from: i32,
    till: i32,
}

impl Range {
    const EMPTY: Self = Self { from: -1, till: -1 };

    fn valid(self) -> bool {
        self.from >= 0 && self.till > self.from
    }

    fn contains(self, index: i32) -> bool {
        index >= self.from && index < self.till
    }

    fn encloses(self, inner: Self) -> bool {
        self.from <= inner.from && self.till >= inner.till
    }

    fn union(self, other: Self) -> Self {
        Self {
            from: self.from.min(other.from),
            till: self.till.max(other.till),
        }
    }
}

#[repr(C)]
pub struct Lift {
    depth: usize,
    range: Range,
}

#[repr(C)]
pub struct ListSource {
    block: Path,
    item: i32,
}

#[repr(C)]
pub struct ListMatch {
    anchor: usize,
    range: Range,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Rect {
    rows: Range,
    columns: Range,
}

impl Rect {
    const EMPTY: Self = Self {
        rows: Range::EMPTY,
        columns: Range::EMPTY,
    };

    fn valid(self) -> bool {
        self.rows.valid() && self.columns.valid()
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_selection_compare(a: Path, b: Path) -> i32 {
    unsafe { a.key().cmp(&b.key()) as i32 }
}

#[no_mangle]
pub unsafe extern "C" fn iv_selection_in_range(
    path: Path,
    range: Path,
    bounds: Range,
    list: bool,
    nested: bool,
) -> bool {
    let Some(suffix) = (unsafe { path.steps().strip_prefix(range.steps()) }) else {
        return false;
    };
    match suffix.first() {
        Some(step) if list => {
            step.kind == LIST_ITEM_CHILDREN
                && step.block == range.index
                && bounds.contains(step.item)
        }
        Some(step) => bounds.contains(step.block),
        None => !list && !nested && bounds.contains(path.index),
    }
}

#[no_mangle]
pub extern "C" fn iv_selection_normalize(a: i32, b: i32) -> Range {
    if a < 0 || b < 0 {
        return Range::EMPTY;
    }
    let Some(till) = a.max(b).checked_add(1) else {
        return Range::EMPTY;
    };
    Range {
        from: a.min(b),
        till,
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_selection_lift(a: Path, b: Path) -> Lift {
    if a.index < 0 || b.index < 0 {
        return Lift {
            depth: 0,
            range: Range::EMPTY,
        };
    }
    let (first, second) = unsafe { (a.steps(), b.steps()) };
    let depth = first.iter().zip(second).take_while(|(a, b)| a == b).count();
    Lift {
        depth,
        range: iv_selection_normalize(
            first.get(depth).map_or(a.index, |step| step.block),
            second.get(depth).map_or(b.index, |step| step.block),
        ),
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_selection_list_context(
    path: Path,
    explicit_source: *const ListSource,
    depths: *mut usize,
) -> usize {
    let steps = unsafe { path.steps() };
    let explicit = unsafe { explicit_source.as_ref() };
    let mut count = 0;
    for (depth, step) in steps.iter().enumerate().rev() {
        if step.kind != LIST_ITEM_CHILDREN || step.block < 0 || step.item < 0 {
            continue;
        }
        if let Some(source) = explicit {
            if source.block.count == depth
                && source.block.index == step.block
                && source.item == step.item
                && unsafe { source.block.steps() == &steps[..depth] }
            {
                continue;
            }
        }
        unsafe { depths.add(count).write(depth) };
        count += 1;
    }
    count
}

#[no_mangle]
pub unsafe extern "C" fn iv_selection_list_match(
    anchor: *const ListSource,
    anchor_count: usize,
    focus: *const ListSource,
    focus_count: usize,
) -> ListMatch {
    if anchor_count != 0 && focus_count != 0 {
        let anchor = unsafe { std::slice::from_raw_parts(anchor, anchor_count) };
        let focus = unsafe { std::slice::from_raw_parts(focus, focus_count) };
        let mut first_focus = HashMap::with_capacity(focus.len());
        for source in focus {
            if iv_selection_normalize(source.item, source.item).valid() {
                first_focus
                    .entry(unsafe { source.block.key() })
                    .or_insert(source.item);
            }
        }
        for (index, source) in anchor.iter().enumerate() {
            if let Some(&item) = first_focus.get(&unsafe { source.block.key() }) {
                let range = iv_selection_normalize(source.item, item);
                if range.valid() {
                    return ListMatch {
                        anchor: index,
                        range,
                    };
                }
            }
        }
    }
    ListMatch {
        anchor: 0,
        range: Range::EMPTY,
    }
}

#[no_mangle]
pub extern "C" fn iv_selection_cell_rect(
    row: i32,
    column: i32,
    rowspan: i32,
    colspan: i32,
) -> Rect {
    match (row.checked_add(rowspan), column.checked_add(colspan)) {
        (Some(row_end), Some(column_end))
            if row >= 0 && column >= 0 && rowspan > 0 && colspan > 0 =>
        {
            Rect {
                rows: Range {
                    from: row,
                    till: row_end,
                },
                columns: Range {
                    from: column,
                    till: column_end,
                },
            }
        }
        _ => Rect::EMPTY,
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_selection_rect_union(
    a: Path,
    first: Rect,
    b: Path,
    second: Rect,
) -> Rect {
    if first.valid() && second.valid() && unsafe { a.key() == b.key() } {
        Rect {
            rows: first.rows.union(second.rows),
            columns: first.columns.union(second.columns),
        }
    } else {
        Rect::EMPTY
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_selection_rect_contains(
    a: Path,
    outer: Rect,
    b: Path,
    inner: Rect,
) -> bool {
    outer.valid()
        && inner.valid()
        && unsafe { a.key() == b.key() }
        && outer.rows.encloses(inner.rows)
        && outer.columns.encloses(inner.columns)
}

#[no_mangle]
pub extern "C" fn iv_selection_edge(range: Range, forward: bool) -> Range {
    if !range.valid() {
        return Range::EMPTY;
    }
    let index = if forward { range.till - 1 } else { range.from };
    iv_selection_normalize(index, index)
}

#[no_mangle]
pub extern "C" fn iv_selection_owner(
    kind: i32,
    index: i32,
    item: i32,
    row: i32,
    cell: i32,
    column: i32,
    rowspan: i32,
    colspan: i32,
) -> bool {
    if index < 0 {
        return false;
    }
    match kind {
        1 => true,
        2 => item >= 0,
        3 => row >= 0,
        4 => row >= 0 && cell >= 0 && column >= 0 && rowspan > 0 && colspan > 0,
        _ => false,
    }
}
