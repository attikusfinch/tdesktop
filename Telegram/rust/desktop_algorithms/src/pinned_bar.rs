use core::ffi::c_void;

type Probe = extern "C" fn(*mut c_void) -> bool;

#[repr(i32)]
pub enum Lookup {
    Empty,
    Found,
    Request,
}

#[repr(i32)]
pub enum ImageKind {
    Placeholder,
    Rounded,
    Spoiler,
}

#[repr(i32)]
enum Title {
    Latest,
    Previous,
    Numbered,
}

#[repr(i32)]
pub enum CustomButton {
    None,
    Command,
    JoinCall,
}

#[repr(C)]
pub struct Heading {
    title: Title,
    number: i32,
    count: i32,
    index: i32,
}

const FULL_LOAD_LEVEL: i32 = 2;

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_lookup(
    valid: bool,
    already_loaded: bool,
    context: *mut c_void,
    find_message: Probe,
) -> Lookup {
    if !valid {
        Lookup::Empty
    } else if find_message(context) {
        Lookup::Found
    } else if already_loaded {
        Lookup::Empty
    } else {
        Lookup::Request
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_heading(index: i32, count: i32) -> Heading {
    let number = index.wrapping_add(1);
    let title = if number >= count {
        Title::Latest
    } else if count == 2 {
        Title::Previous
    } else {
        Title::Numbered
    };
    let count = count.max(1);
    Heading {
        title,
        number,
        count,
        index: index.clamp(0, count - 1),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_preview_available(
    has_media: bool,
    context: *mut c_void,
    has_reply_preview: Probe,
) -> bool {
    has_media && has_reply_preview(context)
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_load_level(
    context: *mut c_void,
    read_preview: Probe,
    read_loaded: Probe,
) -> i32 {
    let has_preview = read_preview(context);
    if read_loaded(context) {
        FULL_LOAD_LEVEL
    } else {
        i32::from(has_preview)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_full_load_level() -> i32 {
    FULL_LOAD_LEVEL
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_preview_image(has_preview: bool, spoiler: bool) -> ImageKind {
    match (has_preview, spoiler) {
        (false, _) => ImageKind::Placeholder,
        (true, false) => ImageKind::Rounded,
        (true, true) => ImageKind::Spoiler,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_single_button(rows: usize, columns: usize) -> bool {
    rows == 1 && columns == 1
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_call_page(
    page_type: u8,
    voice_chat: u8,
    livestream: u8,
    conference_call: u8,
) -> bool {
    [voice_chat, livestream, conference_call].contains(&page_type)
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_animate_spoiler(has_callback: bool, spoiler: bool) -> bool {
    has_callback && spoiler
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_custom_button(
    has_markup: bool,
    context: *mut c_void,
    read_single_button: Probe,
    read_call_page: Probe,
) -> CustomButton {
    if has_markup {
        if read_single_button(context) {
            CustomButton::Command
        } else {
            CustomButton::None
        }
    } else if read_call_page(context) {
        CustomButton::JoinCall
    } else {
        CustomButton::None
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_bar_emit_custom_button(
    previously_possible: bool,
    possibly_has_button: bool,
) -> bool {
    previously_possible || possibly_has_button
}
