use std::slice;

const MESSAGES_PER_PAGE: i32 = 1000;

#[repr(C)]
pub struct PageWindow {
    page: i32,
    remaining: i32,
    starts_next_page: bool,
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_export_html_page_window(written: i32) -> PageWindow {
    let offset = written % MESSAGES_PER_PAGE;
    PageWindow {
        page: written / MESSAGES_PER_PAGE,
        remaining: MESSAGES_PER_PAGE - offset,
        starts_next_page: written > 0 && offset == 0,
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_export_html_link_page(
    last_ids: *const i32,
    count: u32,
    message_id: i32,
) -> i32 {
    if count == 0 {
        return -1;
    }
    let last_ids = unsafe { slice::from_raw_parts(last_ids, count as usize) };
    let page = last_ids.partition_point(|&id| id < message_id);
    if page == last_ids.len() {
        -1
    } else {
        page as i32
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_export_html_page_filename(page: i32, output: *mut [u8; 24]) -> u32 {
    let filename = if page > 0 {
        format!("messages{}.html", i64::from(page) + 1)
    } else {
        String::from("messages.html")
    };
    let output = unsafe { &mut *output };
    output[..filename.len()].copy_from_slice(filename.as_bytes());
    filename.len() as u32
}
