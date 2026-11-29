#[repr(C)]
pub struct Size {
    width: i32,
    height: i32,
}

// QRect endpoints are inclusive.
#[repr(C)]
pub struct Crop {
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,
}

#[repr(C)]
pub struct QualityChoices {
    sides: [i32; 5],
    count: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_video_editor_quality_choices(edited: Size) -> QualityChoices {
    let mut choices = QualityChoices {
        sides: [0; 5],
        count: 0,
    };
    let shorter = edited.width.min(edited.height);
    if shorter > 0 {
        for side in [360, 480, 720, 1080]
            .into_iter()
            .take_while(|&side| side < shorter)
        {
            choices.sides[choices.count as usize] = side;
            choices.count += 1;
        }
        choices.count += 1; // The final zero selects the original resolution.
    }
    choices
}

#[no_mangle]
pub extern "C" fn tdesktop_video_editor_frame_size(
    dimensions: Size,
    crop: Crop,
    angle: i32,
) -> Size {
    if dimensions.width <= 0 || dimensions.height <= 0 {
        return Size {
            width: -1,
            height: -1,
        };
    }

    let left = crop.left.max(0);
    let top = crop.top.max(0);
    let right = crop.right.min(dimensions.width - 1);
    let bottom = crop.bottom.min(dimensions.height - 1);
    let mut result = if left <= right && top <= bottom {
        Size {
            width: right - left + 1,
            height: bottom - top + 1,
        }
    } else {
        dimensions
    };
    if (angle / 90) % 2 != 0 {
        std::mem::swap(&mut result.width, &mut result.height);
    }
    result
}

#[no_mangle]
pub extern "C" fn tdesktop_video_editor_edited(
    quality: i32,
    gif: bool,
    has_audio: bool,
    angle: i32,
    flipped: bool,
    canvas_placed: bool,
    crop_changed: bool,
    from: i64,
    till: i64,
    duration: i64,
) -> bool {
    quality > 0
        || gif == has_audio // Drop audio or add a silent track.
        || angle != 0
        || flipped
        || canvas_placed
        || crop_changed
        || from > 0
        || (till > 0 && till < duration)
}

#[repr(C)]
pub struct SourceSettings {
    cover_position: i64,
    target_shorter_side: i32,
    remove_audio: bool,
    silent_audio: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_video_editor_source_settings(
    quality: i32,
    exact_size_empty: bool,
    remove_audio: bool,
    gif: bool,
    cover_needed: bool,
    cover: i64,
) -> SourceSettings {
    let remove_audio = remove_audio || gif;
    SourceSettings {
        cover_position: if cover_needed { cover } else { -1 },
        target_shorter_side: if exact_size_empty { quality } else { 0 },
        remove_audio,
        silent_audio: !remove_audio,
    }
}
