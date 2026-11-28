#[no_mangle]
pub extern "C" fn td_gifs_list_near_end(top: i32, bottom: i32, height: i32) -> bool {
    bottom + (bottom - top) > height
}

#[repr(i32)]
pub enum RequestAction {
    Skip,
    WaitForBot,
    Request,
}

#[no_mangle]
pub extern "C" fn td_gifs_list_request_action(
    pending: bool,
    has_peer: bool,
    has_query: bool,
    has_bot: bool,
) -> RequestAction {
    if pending || !has_peer || !has_query {
        RequestAction::Skip
    } else if !has_bot {
        RequestAction::WaitForBot
    } else {
        RequestAction::Request
    }
}

#[no_mangle]
pub extern "C" fn td_gifs_list_can_request_page(cached: bool, has_offset: bool) -> bool {
    !cached || has_offset
}
