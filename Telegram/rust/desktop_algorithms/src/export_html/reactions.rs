use std::ffi::c_char;

#[repr(C)]
pub struct ReactionRow {
    recent_count: usize,
    count: u32,
    paid: bool,
    active: bool,
    show_count: bool,
    classes: *const c_char,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_reactions(rows: *mut ReactionRow, count: usize) {
    if count == 0 {
        return;
    }
    for row in unsafe { std::slice::from_raw_parts_mut(rows, count) } {
        let classes: &[u8] = match (row.active, row.paid) {
            (false, false) => b"reaction\0",
            (true, false) => b"reaction active\0",
            (false, true) => b"reaction paid\0",
            (true, true) => b"reaction active paid\0",
        };
        row.classes = classes.as_ptr().cast();
        row.show_count = row.recent_count == 0 || row.count as usize > row.recent_count;
    }
}
