use core::ffi::c_void;

#[repr(C)]
pub struct Selection {
    icon: i32,
    subicon: i32,
}

type ReadId = extern "C" fn(*const c_void, i32) -> u64;

#[no_mangle]
pub extern "C" fn td_stickers_footer_select(
    count: i32,
    target: u64,
    favorite: u64,
    recent: u64,
    search: u64,
    all_emoji: u64,
    emoji_subindex: i32,
    context: *const c_void,
    read: ReadId,
) -> Selection {
    let mut fallback = -1;
    let mut result = Selection {
        icon: -1,
        subicon: 0,
    };
    for index in 0..count {
        let id = read(context, index);
        if id == target || (id == favorite && target == recent) {
            // A preceding all-emoji match still supplies the subindex.
            result.icon = index;
            break;
        } else if id == favorite && target != search {
            fallback = index;
        } else if emoji_subindex >= 0 && id == all_emoji {
            result.icon = index;
            result.subicon = emoji_subindex;
        }
    }
    if result.icon < 0 {
        result.icon = fallback;
    }
    result
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Strip {
    count: i32,
    shift: i32,
    right: i32,
    single_width: i32,
}

#[repr(C)]
pub struct Icon {
    index: i32,
    left: i32,
    adjusted_left: i32,
    width: i32,
    visible: bool,
}

type ReadWidth = extern "C" fn(*const c_void, i32) -> f64;
type Visit = extern "C" fn(*const c_void, Icon) -> bool;

impl Strip {
    fn visit(self, mut read_width: impl FnMut(i32) -> f64, mut visit: impl FnMut(Icon) -> bool) {
        let mut left = 0;
        for index in 0..self.count {
            let width = read_width(index);
            let adjusted_left = self.shift + left;
            if !visit(Icon {
                index,
                left,
                adjusted_left,
                width: width.round() as i32,
                visible: f64::from(adjusted_left) + width > 0.0 && adjusted_left < self.right,
            }) {
                break;
            }
            // Advance by the fractional width, truncating the new offset.
            left = (f64::from(left) + width) as i32;
        }
    }
}

#[no_mangle]
pub extern "C" fn td_stickers_footer_enumerate(
    strip: Strip,
    widths: *const c_void,
    read_width: Option<ReadWidth>,
    context: *const c_void,
    visit: Visit,
    visible_only: bool,
) {
    strip.visit(
        |index| read_width.map_or(f64::from(strip.single_width), |read| read(widths, index)),
        |icon| {
            if !visible_only || icon.visible {
                visit(context, icon)
            } else {
                icon.adjusted_left <= 0
            }
        },
    );
}

#[no_mangle]
pub extern "C" fn td_stickers_footer_icon(
    strip: Strip,
    widths: *const c_void,
    read_width: Option<ReadWidth>,
    index: i32,
) -> Icon {
    let mut result = Icon {
        index: 0,
        left: 0,
        adjusted_left: 0,
        width: 0,
        visible: false,
    };
    if index >= 0 && index < strip.count {
        strip.visit(
            |i| read_width.map_or(f64::from(strip.single_width), |read| read(widths, i)),
            |icon| {
                if icon.index == index {
                    result = icon;
                    false
                } else {
                    true
                }
            },
        );
    }
    result
}

#[repr(C)]
pub struct Hover {
    x: i32,
    y: i32,
    top: i32,
    height: i32,
    left: i32,
    right: i32,
    settings: bool,
}

#[no_mangle]
pub extern "C" fn td_stickers_footer_hover(
    hover: Hover,
    icons: Strip,
    subicons: Strip,
    context: *const c_void,
    read_width: ReadWidth,
    is_emoji: extern "C" fn(*const c_void, i32) -> bool,
) -> Selection {
    let mut result = Selection {
        icon: -1,
        subicon: 0,
    };
    if icons.count == 0 || !contains(hover.y, hover.top, hover.height) {
        return result;
    }
    if hover.settings && contains(hover.x, hover.left - icons.single_width, icons.single_width) {
        result.icon = -2;
    } else if hover.x >= hover.left && hover.x < hover.right {
        icons.visit(
            |index| read_width(context, index),
            |icon| {
                if !contains(hover.x, icon.adjusted_left, icon.width) {
                    return true;
                }
                result.icon = icon.index;
                if is_emoji(context, icon.index) {
                    let x = hover.x - icon.adjusted_left;
                    subicons.visit(
                        |_| f64::from(subicons.single_width),
                        |subicon| {
                            if contains(x, subicon.adjusted_left, subicon.width) {
                                result.subicon = subicon.index;
                                false
                            } else {
                                true
                            }
                        },
                    );
                }
                false
            },
        );
    }
    result
}

fn contains(value: i32, start: i32, width: i32) -> bool {
    value >= start && value < start + width
}

#[no_mangle]
pub extern "C" fn td_stickers_footer_center(
    left: i32,
    width: i32,
    margin_delta: i32,
    viewport: i32,
    maximum: i32,
) -> i32 {
    ((2 * left + width + margin_delta - viewport) / 2).clamp(0, maximum)
}

#[no_mangle]
pub extern "C" fn td_stickers_footer_drag(
    start: i32,
    down: i32,
    current: i32,
    maximum: i32,
    rtl: bool,
) -> i32 {
    let delta = if rtl { current - down } else { down - current };
    (start + delta).clamp(0, maximum)
}

#[no_mangle]
pub extern "C" fn td_stickers_footer_wheel(
    angle_x: i32,
    angle_y: i32,
    pixel_x: i32,
    pixel_y: i32,
    rtl: bool,
    current: i32,
    maximum: i32,
) -> i32 {
    let delta = if angle_x != 0 {
        let delta = if pixel_x != 0 { pixel_x } else { angle_x };
        if rtl {
            -delta
        } else {
            delta
        }
    } else if angle_y != 0 {
        if pixel_y != 0 {
            pixel_y
        } else {
            angle_y
        }
    } else {
        0
    };
    (current - delta).clamp(0, maximum)
}

#[no_mangle]
pub extern "C" fn td_stickers_footer_subicons_width(
    viewport: i32,
    single: i32,
    icons: i32,
    subicons: i32,
) -> i32 {
    let half = single / 2;
    let maximum = subicons * single;
    let width = (viewport + single - icons * single).clamp(5 * single + half, maximum);
    if width < maximum {
        half + ((width - half) / single) * single
    } else {
        width
    }
}
