use super::{borrowed, Bytes};
use std::ffi::{c_char, CStr};
use std::mem::MaybeUninit;

#[repr(C)]
pub struct TableCell {
    colspan: i32,
    rowspan: i32,
    alignment: u8,
    vertical_alignment: u8,
    header: bool,
}

#[repr(C)]
pub struct TableCellPlan {
    tag: Bytes,
    class_name: Bytes,
    colspan: i32,
    rowspan: i32,
    source_colspan: i32,
    source_rowspan: i32,
}

fn bytes(value: &'static str) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

fn span(source: i32) -> (i32, i32) {
    const MAX: i32 = 1000;
    (source.clamp(0, MAX), if source > MAX { source } else { 0 })
}

fn alignment_index(alignment: u8) -> usize {
    match alignment {
        1 => 1,
        2 => 2,
        _ => 0,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_table(
    bordered: bool,
    striped: bool,
    compact: bool,
    cells: *const TableCell,
    count: usize,
    output: *mut MaybeUninit<TableCellPlan>,
) -> *const c_char {
    const TABLE_CLASSES: [&CStr; 8] = [
        c"rich_table",
        c"rich_table bordered",
        c"rich_table striped",
        c"rich_table bordered striped",
        c"rich_table compact",
        c"rich_table bordered compact",
        c"rich_table striped compact",
        c"rich_table bordered striped compact",
    ];
    const CELL_CLASSES: [[&str; 3]; 3] = [
        [
            "rich_align_left rich_valign_top",
            "rich_align_left rich_valign_middle",
            "rich_align_left rich_valign_bottom",
        ],
        [
            "rich_align_center rich_valign_top",
            "rich_align_center rich_valign_middle",
            "rich_align_center rich_valign_bottom",
        ],
        [
            "rich_align_right rich_valign_top",
            "rich_align_right rich_valign_middle",
            "rich_align_right rich_valign_bottom",
        ],
    ];

    for (index, cell) in unsafe { borrowed(cells, count) }.iter().enumerate() {
        let horizontal = alignment_index(cell.alignment);
        let vertical = alignment_index(cell.vertical_alignment);
        let (colspan, source_colspan) = span(cell.colspan);
        let (rowspan, source_rowspan) = span(cell.rowspan);
        unsafe { &mut *output.add(index) }.write(TableCellPlan {
            tag: bytes(if cell.header { "th" } else { "td" }),
            class_name: bytes(CELL_CLASSES[horizontal][vertical]),
            colspan,
            rowspan,
            source_colspan,
            source_rowspan,
        });
    }

    TABLE_CLASSES[bordered as usize | (striped as usize) << 1 | (compact as usize) << 2].as_ptr()
}
