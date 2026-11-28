/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(i32)]
pub enum InlineBotPanelRequest {
    Skip,
    Exhausted,
    FirstPage,
    NextPage,
}

#[repr(C)]
pub struct InlineBotPanelQuery {
    refresh: i32,
    delay: i32,
}

#[repr(C)]
pub struct InlineBotPanelCompletion {
    reset_scroll: i32,
    clear_offset: i32,
}

#[repr(C)]
pub struct InlineBotPanelGeometry {
    content_height: i32,
    top: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_panel_query(changed: i32, cached: i32) -> InlineBotPanelQuery {
    InlineBotPanelQuery {
        refresh: i32::from(changed != 0 && cached != 0),
        delay: if changed != 0 && cached == 0 { 400 } else { 0 },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_panel_request(
    ready: i32,
    cached: i32,
    has_offset: i32,
) -> InlineBotPanelRequest {
    match (ready != 0, cached != 0, has_offset != 0) {
        (false, _, _) => InlineBotPanelRequest::Skip,
        (true, false, _) => InlineBotPanelRequest::FirstPage,
        (true, true, false) => InlineBotPanelRequest::Exhausted,
        (true, true, true) => InlineBotPanelRequest::NextPage,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_panel_complete(
    cached: i32,
    recognized: i32,
    added: i32,
) -> InlineBotPanelCompletion {
    InlineBotPanelCompletion {
        reset_scroll: i32::from(cached == 0),
        clear_offset: i32::from((cached != 0 || recognized != 0) && added == 0),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_panel_geometry(
    bottom: i32,
    padding: i32,
    height_ratio: f64,
    min_height: i32,
    max_height: i32,
    content_max_height: i32,
) -> InlineBotPanelGeometry {
    let available_height = bottom - padding;
    let wanted_height = (height_ratio * f64::from(bottom)).round() as i32 - padding;
    let content_height = wanted_height
        .max(min_height)
        .min(max_height)
        .min(available_height)
        .min(content_max_height);
    InlineBotPanelGeometry {
        content_height,
        top: available_height - content_height,
    }
}
