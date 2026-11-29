const MIN_BRUSH_SIZE: f64 = 0.1;

#[repr(C)]
pub struct PaletteLayout {
    width: i32,
    step: i32,
}

#[repr(C)]
pub struct SliderHoverArea {
    top: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct MousePosition {
    y: i32,
    ratio: f32,
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_tool_index(tool: u8) -> i32 {
    match tool {
        1 | 2 => i32::from(tool),
        3 => 4,
        4 => 3,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_tool_from_index(index: i32) -> u8 {
    match index {
        1 | 2 => index as u8,
        3 => 4,
        4 => 3,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_fixed_color(tool: u8) -> bool {
    matches!(tool, 3 | 4)
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_show_tools(
    visible: bool,
    palette: bool,
    suppressed: bool,
) -> bool {
    visible && !palette && !suppressed
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_press_hits(handle: bool, control: bool) -> bool {
    handle || control
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_blocks_keys(animating: bool, pressed: bool) -> bool {
    animating || pressed
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_expanded(
    pressed: bool,
    area_hovered: bool,
    control_hovered: bool,
) -> bool {
    pressed || area_hovered || control_hovered
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_palette_layout(
    count: i32,
    size: i32,
    gap: i32,
) -> PaletteLayout {
    PaletteLayout {
        width: count * size + (count - 1).max(0) * gap + gap + size,
        step: size + gap,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_drop_swatch(
    count: i32,
    size: i32,
    gap: i32,
    available: i32,
) -> bool {
    count > 2 && tdesktop_color_picker_palette_layout(count, size, gap).width > available
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_slider_hover_area(
    width: i32,
    height: i32,
    canvas_top: i32,
    canvas_height: i32,
    control_height: i32,
    padding: i32,
) -> SliderHoverArea {
    let (top, area_height) = if canvas_height > 0 {
        (canvas_top, canvas_height)
    } else {
        ((height - control_height) / 2, control_height)
    };
    SliderHoverArea {
        top: top.clamp(0, (height - area_height).max(0)),
        width: width.min(padding),
        height: area_height.min(height),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_slider_y(
    height: i32,
    control_height: i32,
    has_canvas: bool,
    canvas_center_y: i32,
) -> i32 {
    let available = height - control_height;
    let y = if has_canvas {
        canvas_center_y - control_height / 2
    } else {
        available / 2
    };
    y.clamp(0, available.max(0))
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_mouse_position(
    y: i32,
    top: i32,
    bottom: i32,
) -> MousePosition {
    if bottom <= top {
        return MousePosition { y: top, ratio: 1.0 };
    }
    let y = y.clamp(top, bottom);
    let ratio = 1.0 - f64::from(y - top) / f64::from(bottom - top);
    MousePosition {
        y,
        ratio: ratio.clamp(MIN_BRUSH_SIZE, 1.0) as f32,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_y_from_ratio(ratio: f32, top: i32, bottom: i32) -> i32 {
    if bottom <= top {
        return top;
    }
    let normalized = ((f64::from(ratio) - MIN_BRUSH_SIZE) / (1.0 - MIN_BRUSH_SIZE)).clamp(0.0, 1.0);
    tdesktop_color_picker_interpolate(bottom, top, normalized).clamp(top, bottom)
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_interpolate(from: i32, to: i32, progress: f64) -> i32 {
    (f64::from(from) + f64::from(to - from) * progress).round() as i32
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_center_x(
    padding: i32,
    collapsed: i32,
    shift: i32,
    expanded: i32,
    progress: f64,
) -> f64 {
    let from = f64::from(collapsed) / 2.0;
    let to = f64::from(shift) + f64::from(expanded) / 2.0;
    f64::from(padding) + (from + (to - from) * progress)
}

#[no_mangle]
pub extern "C" fn tdesktop_color_picker_handle_size(
    ratio: f64,
    min_width: i32,
    max_width: i32,
) -> f64 {
    (1.0 + 24.0 * ratio).clamp(f64::from(min_width), f64::from(max_width))
}
