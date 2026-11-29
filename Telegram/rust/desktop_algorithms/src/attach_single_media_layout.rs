use crate::message_bar::tdesktop_message_bar_center as center;

const MIN_PREVIEW_WIDTH: i32 = 20;

#[repr(C)]
pub struct Size {
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct Rect {
    left: i32,
    top: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct Layout {
    preview: Rect,
    widget_height: i32,
}

#[repr(C)]
pub struct Background {
    width: i32,
    left_gap: i32,
    right_gap: i32,
    fill_all: bool,
}

#[repr(C)]
pub struct Badges {
    high_quality: bool,
    animated: bool,
    video_quality: bool,
    ttl: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_prepare_size(
    mut width: i32,
    mut height: i32,
    limit_width: i32,
    limit_height: i32,
) -> Size {
    width = width.max(1);
    height = height.max(1);
    let w = i64::from(width);
    let h = i64::from(height);
    let limit_w = i64::from(limit_width);
    let limit_h = i64::from(limit_height);
    if w * limit_h > h * limit_w {
        if width < limit_width {
            height = (h * limit_w / w) as i32;
            width = limit_width;
        }
    } else if height < limit_height {
        width = (w * limit_h / h) as i32;
        height = limit_height;
    }
    Size { width, height }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_layout(
    image_width: i32,
    image_height: i32,
    limit_width: i32,
    limit_height: i32,
    box_width: i32,
    min_height: i32,
    previous_top: i32,
) -> Layout {
    let (original_width, original_height) = if image_width == 0 || image_height == 0 {
        (1, 1)
    } else {
        (image_width, image_height)
    };
    let mut width = if image_width < limit_width {
        image_width.max(MIN_PREVIEW_WIDTH)
    } else {
        limit_width
    };
    let max_height = (1.5 * f64::from(width)).round() as i32;
    let max_height = max_height.min(limit_height);
    let mut height =
        (f64::from(original_height) * f64::from(width) / f64::from(original_width)).round() as i32;
    if height > max_height {
        width = ((f64::from(width) * f64::from(max_height) / f64::from(height)).round() as i32)
            .max(MIN_PREVIEW_WIDTH);
        height = max_height;
    }
    Layout {
        preview: Rect {
            left: center(box_width, width),
            top: if height < min_height {
                center(min_height, height)
            } else {
                previous_top
            },
            width,
            height,
        },
        widget_height: height.max(min_height),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_background(
    preview: Rect,
    widget_width: i32,
    padding_left: i32,
    padding_right: i32,
) -> Background {
    Background {
        width: widget_width - padding_left - padding_right,
        left_gap: preview.left - padding_left,
        right_gap: widget_width - padding_right - preview.left - preview.width,
        fill_all: preview.top > 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_show_play(
    animated: bool,
    ready: bool,
    spoiler: bool,
) -> bool {
    animated && !ready && !spoiler
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_play_rect(preview: Rect, size: i32) -> Rect {
    Rect {
        left: preview.left + center(preview.width, size),
        top: preview.top + center(preview.height, size),
        width: size,
        height: size,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_badges(
    high_quality: bool,
    animated: bool,
    video_quality: bool,
    ttl: bool,
    large_photos: bool,
    as_photos: bool,
) -> Badges {
    Badges {
        high_quality: high_quality && large_photos,
        animated,
        video_quality: video_quality && as_photos,
        ttl: ttl && as_photos,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_contains(preview: Rect, x: i32, y: i32) -> bool {
    let dx = i64::from(x) - i64::from(preview.left);
    let dy = i64::from(y) - i64::from(preview.top);
    dx >= 0 && dx < i64::from(preview.width) && dy >= 0 && dy < i64::from(preview.height)
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_media_can_modify(
    photo: bool,
    allowed: bool,
    as_photos: bool,
) -> bool {
    photo || (allowed && as_photos)
}
