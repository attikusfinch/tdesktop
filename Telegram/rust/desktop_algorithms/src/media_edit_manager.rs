// Private ABI shared with media_edit_manager_bridge.h.
#[repr(u8)]
pub enum Effect {
    Update,
    ChooseCover,
    RemoveCover,
}

#[repr(u8)]
pub enum Removal {
    Update,
    RefreshPreview,
}

#[repr(C)]
pub struct Transition {
    effect: Effect,
    spoilered: bool,
    invert_caption: bool,
}

#[repr(C)]
pub struct Menu {
    spoiler: u8,
    caption: u8,
    cover: u8,
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_preference(
    overridden: bool,
    value: bool,
    original: bool,
) -> bool {
    if overridden {
        value
    } else {
        original
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_apply(
    action: u8,
    mut spoilered: bool,
    mut invert_caption: bool,
) -> Transition {
    let effect = match action {
        // SendMenu::ActionType values checked at the C++ call site.
        2 => {
            spoilered = true;
            Effect::Update
        }
        3 => {
            spoilered = false;
            Effect::Update
        }
        4 => {
            invert_caption = true;
            Effect::Update
        }
        5 => {
            invert_caption = false;
            Effect::Update
        }
        8 => Effect::ChooseCover,
        9 => Effect::RemoveCover,
        _ => Effect::Update,
    };
    Transition {
        effect,
        spoilered,
        invert_caption,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_show_menu(preview: bool, webpage: bool) -> bool {
    preview && !webpage
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_spoiler_allowed(
    valid_photo: bool,
    video_or_gif: bool,
) -> bool {
    valid_photo || video_or_gif
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_caption_allowed(
    editable: bool,
    has_text: bool,
    photo: bool,
    video_or_gif: bool,
) -> bool {
    editable && has_text && (photo || video_or_gif)
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_cover_allowed(
    video: bool,
    has_dimensions: bool,
    broadcast: bool,
    self_peer: bool,
    bot: bool,
) -> bool {
    video && has_dimensions && (broadcast || self_peer || bot)
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_menu(
    spoiler_allowed: bool,
    spoilered: bool,
    caption_allowed: bool,
    invert_caption: bool,
    cover_allowed: bool,
    uploaded: bool,
    uploading: bool,
    existing_cover: bool,
    cover_cleared: bool,
) -> Menu {
    // SendMenu state values checked in the bridge header.
    let has_cover = uploaded || uploading || (existing_cover && !cover_cleared);
    Menu {
        spoiler: match (spoiler_allowed, spoilered) {
            (false, _) => 0,
            (true, true) => 1,
            (true, false) => 2,
        },
        caption: match (caption_allowed, invert_caption) {
            (false, _) => 0,
            (true, false) => 1,
            (true, true) => 2,
        },
        cover: match (cover_allowed, has_cover) {
            (false, _) => 0,
            (true, false) => 1,
            (true, true) => 2,
        },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_remove_cover(existing_cover: bool) -> Removal {
    if existing_cover {
        Removal::RefreshPreview
    } else {
        Removal::Update
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_media_edit_save_clear(cleared: bool, uploaded: bool) -> bool {
    cleared && !uploaded
}
