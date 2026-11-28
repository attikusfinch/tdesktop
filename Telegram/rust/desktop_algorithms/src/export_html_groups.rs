use std::slice;

const JOIN_WITHIN_SECONDS: u32 = 900;

#[repr(C)]
pub struct Message {
    from_id: u64,
    via_bot_id: u64,
    forwarded_from_id: u64,
    local_day: i64,
    date: i32,
    forwarded_date: i32,
    forwarded: u8,
    show_forwarded_as_original: u8,
    forwarded_from_user: u8,
    has_forwarded_name: u8,
    same_forwarded_name: u8,
    starts_next_page: u8,
}

#[repr(C)]
pub struct Grouping {
    message_wrap: u8,
    forwarded_wrap: u8,
    date_marker: u8,
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_export_html_group_slice(
    seed: *const Message,
    messages: *const Message,
    count: u32,
    groupings: *mut Grouping,
) {
    if count == 0 {
        return;
    }
    let messages = unsafe { slice::from_raw_parts(messages, count as usize) };
    let mut previous = unsafe { seed.as_ref() };
    for (index, message) in messages.iter().enumerate() {
        let grouping = if let Some(prior) = previous.filter(|_| message.starts_next_page == 0) {
            let same_day = message.local_day == prior.local_day;
            let join_within = if message.forwarded_from_id != 0 || message.has_forwarded_name != 0 {
                1
            } else {
                JOIN_WITHIN_SECONDS
            };
            let message_wrap = message.from_id == 0
                || message.from_id != prior.from_id
                || message.via_bot_id != prior.via_bot_id
                || !same_day
                || message.forwarded != prior.forwarded
                || message.show_forwarded_as_original != prior.show_forwarded_as_original
                || message.forwarded_from_id != prior.forwarded_from_id
                || message.same_forwarded_name == 0
                || message.date.abs_diff(prior.date) > join_within;
            let forwarded_wrap = message_wrap
                || message.forwarded_from_id == 0
                || message.forwarded_from_user == 0
                || message.forwarded_date.abs_diff(prior.forwarded_date) > JOIN_WITHIN_SECONDS;
            Grouping {
                message_wrap: u8::from(message_wrap),
                forwarded_wrap: u8::from(forwarded_wrap),
                date_marker: u8::from(prior.date == 0 || !same_day),
            }
        } else {
            Grouping {
                message_wrap: 1,
                forwarded_wrap: 1,
                date_marker: 1,
            }
        };
        unsafe { groupings.add(index).write(grouping) };
        previous = Some(message);
    }
}
