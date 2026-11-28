use std::slice;

#[repr(C)]
pub struct Plan {
    splits: *mut i32,
    splits_count: usize,
    full_chats_mask: u32,
    folder_number: i32,
    only_my_messages: u8,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_finalize_dialogs(
    plans: *mut Plan,
    chats_count: usize,
    left_count: usize,
    full_chats: u32,
    single_peer: u8,
) -> i32 {
    let full_count = chats_count + left_count;
    if full_count == 0 {
        return 0;
    }
    let plans = unsafe { slice::from_raw_parts_mut(plans, full_count) };
    for (index, plan) in plans.iter_mut().enumerate() {
        let left = index >= chats_count;
        plan.folder_number = if left || single_peer == 0 {
            (index + 1) as i32
        } else {
            0
        };
        plan.only_my_messages =
            u8::from(left || (full_chats & plan.full_chats_mask) != plan.full_chats_mask);
        if !left && plan.splits_count > 1 {
            let splits = unsafe { slice::from_raw_parts_mut(plan.splits, plan.splits_count) };
            splits.sort_unstable();
        }
    }
    (full_count - 1).to_string().len() as i32
}
