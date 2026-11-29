const TAIL_EXTENT: f64 = 0.12;
const REACTION_SIZE: f64 = 0.7;
const BACKGROUND_CACHE_SIDE: f64 = 600.0;
const CLICK_SLOP: f64 = 10.0;

#[repr(C)]
pub struct TailPart {
    offset: f64,
    size: f64,
    rotation: f64,
}

#[repr(C)]
pub struct Background {
    radius: f64,
    big: TailPart,
    small: TailPart,
    side: i32,
    blur_shadow: bool,
}

#[repr(C)]
pub struct PaintGeometry {
    extent: f64,
    icon_side: f64,
    visible: bool,
    rebuild_background: bool,
}

fn tail_part(bubble: f64, offset: f64, size: f64, angle: f64, flipped: bool) -> TailPart {
    let initial = if flipped { 180.0 - angle } else { angle };
    TailPart {
        offset: offset * bubble,
        size: bubble * size,
        rotation: (-initial).rem_euclid(360.0),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_reaction_extent(bubble: f64) -> f64 {
    bubble * TAIL_EXTENT
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_reaction_background(flipped: bool, dark: bool) -> Background {
    let bubble = BACKGROUND_CACHE_SIDE / (1.0 + 2.0 * TAIL_EXTENT);
    let extent = tdesktop_editor_reaction_extent(bubble);
    let big = tail_part(bubble, 0.464, 0.264, -42.29, flipped);
    let mut small = tail_part(bubble, 0.697, 0.110, -40.87, flipped);
    small.rotation -= big.rotation;
    Background {
        radius: bubble / 2.0,
        big,
        small,
        side: (bubble + 2.0 * extent).ceil() as i32,
        blur_shadow: !dark,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_reaction_paint_geometry(
    bubble: f64,
    background_ready: bool,
) -> PaintGeometry {
    let visible = bubble > 0.0;
    PaintGeometry {
        extent: tdesktop_editor_reaction_extent(bubble),
        icon_side: bubble * REACTION_SIZE,
        visible,
        rebuild_background: visible && !background_ready,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_reaction_release_picks(
    pressed_selected: bool,
    left_button: bool,
    moved: f64,
) -> bool {
    pressed_selected && left_button && moved < CLICK_SLOP
}
