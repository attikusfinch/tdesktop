use std::slice;

const MESSAGES_PER_PAGE: i32 = 1000;

#[repr(C)]
pub struct MessagePlacement {
    offset: u32,
    page: i32,
    starts_next_page: u32,
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_export_html_plan_slice(
    included: *const u8,
    count: u32,
    written: i32,
    placements: *mut MessagePlacement,
) -> u32 {
    if count == 0 {
        return 0;
    }
    let included = unsafe { slice::from_raw_parts(included, count as usize) };
    let mut page = written.saturating_sub(1).max(0) / MESSAGES_PER_PAGE;
    let mut written = written;
    let mut size = 0;
    for (offset, _) in included.iter().enumerate().filter(|(_, flag)| **flag != 0) {
        let next_page = written / MESSAGES_PER_PAGE;
        unsafe {
            placements.add(size).write(MessagePlacement {
                offset: offset as u32,
                page: next_page,
                starts_next_page: u32::from(page != next_page),
            });
        }
        page = next_page;
        written += 1;
        size += 1;
    }
    size as u32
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
