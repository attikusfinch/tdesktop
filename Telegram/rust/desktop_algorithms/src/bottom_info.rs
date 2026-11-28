#[repr(C)]
pub struct TextPlan {
    prefix: i32,
    period: i32,
    date: i32,
    suffix: i32,
    views: i32,
    replies: i32,
    show_views: i32,
    show_replies: i32,
}

#[repr(C)]
pub struct Metrics {
    date_width: i32,
    views_width: i32,
    replies_width: i32,
    height: i32,
    send: i32,
    pin: i32,
    silent: i32,
    ephemeral: i32,
    counter_space: i32,
    counter_icon: i32,
    effect_size: i32,
    effect_between: i32,
    effect_skip: i32,
    image: i32,
    shortcut: i32,
}

#[repr(C)]
pub struct Geometry {
    optimal_width: i32,
    optimal_height: i32,
    effect_width: i32,
    status: i32,
    date: i32,
    silent: i32,
    ephemeral: i32,
    pin: i32,
    views_text: i32,
    views_icon: i32,
    replies_text: i32,
    replies_icon: i32,
    incoming: i32,
    effect_x: i32,
    effect_y: i32,
    image_x: i32,
    image_y: i32,
    time_x: i32,
    time_width: i32,
    views_hit_x: i32,
    views_hit_width: i32,
}

// Mirrors BottomInfo::Data::Flag.
const EDITED: u16 = 0x001;
const OUT: u16 = 0x002;
const SENDING: u16 = 0x004;
const REPLIES_CONTEXT: u16 = 0x008;
const SPONSORED: u16 = 0x010;
const PINNED: u16 = 0x020;
const IMPORTED: u16 = 0x040;
const SHORTCUT: u16 = 0x080;
const ESTIMATE: u16 = 0x100;
const FORWARDED: u16 = 0x200;
const SILENT: u16 = 0x400;
const EDITED_PRIMARY: u16 = 0x800;
const EPHEMERAL: u16 = 0x1000;
const UPDATED: u16 = 0x2000;
const FULL_DATE: u16 = 0x4000;

#[no_mangle]
pub extern "C" fn tdesktop_bottom_info_text(
    flags: u16,
    period: i64,
    views: i32,
    replies: i32,
    has_views: bool,
    has_replies: bool,
) -> TextPlan {
    const DAY: i64 = 86400;
    const PERIODS: [i64; 8] = [
        60,
        300,
        DAY,
        7 * DAY,
        14 * DAY,
        30 * DAY,
        91 * DAY,
        182 * DAY,
    ];
    let has = |mask| flags & mask != 0;
    let primary = has(EDITED_PRIMARY) && !has(UPDATED | FORWARDED);
    let prefix = if primary {
        0
    } else if has(UPDATED) {
        1
    } else if has(EDITED) {
        2
    } else if has(ESTIMATE) {
        3
    } else if period != 0 {
        4
    } else {
        0
    };
    TextPlan {
        prefix,
        period: if prefix == 4 {
            PERIODS.partition_point(|&limit| limit < period) as i32
        } else {
            0
        },
        date: if primary {
            2
        } else if has(FORWARDED | FULL_DATE) {
            1
        } else {
            0
        },
        suffix: if has(SPONSORED) {
            2
        } else if has(IMPORTED) {
            1
        } else {
            0
        },
        views: views.max(1),
        replies,
        show_views: i32::from(has_views && !has(SENDING)),
        show_replies: i32::from(
            has_replies && replies != 0 && !has(REPLIES_CONTEXT | SENDING | SHORTCUT),
        ),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_bottom_info_elide(
    has_author: bool,
    author_width: i32,
    suffix_width: i32,
    limit: i32,
) -> bool {
    has_author && author_width + suffix_width > limit
}

fn status(flags: u16, unread: bool) -> i32 {
    if flags & OUT != 0 {
        if flags & SENDING != 0 {
            1
        } else if unread {
            2
        } else {
            3
        }
    } else if flags & SENDING != 0 {
        4
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_bottom_info_geometry(
    flags: u16,
    metrics: &Metrics,
    has_views: bool,
    has_replies: bool,
    has_effect: bool,
    width: i32,
    effect_max_width: i32,
    wrapped: bool,
    unread: bool,
) -> Geometry {
    let m = metrics;
    let has = |mask| flags & mask != 0;
    let reserve = |enabled, amount| if enabled { amount } else { 0 };
    let date_height = reserve(!has(SPONSORED), m.height);
    let effect_step = reserve(has_effect, m.effect_size + m.effect_between);
    let effect_width = if effect_step != 0 {
        effect_step + (m.effect_skip - m.effect_between)
    } else {
        0
    };
    let ticks = reserve(has(OUT | SENDING), m.send);
    let pin_width = reserve(has(PINNED), m.pin);
    let time_width = m.date_width + ticks;
    let date = width - reserve(has(OUT), m.send) - m.date_width;
    let silent = date - reserve(has(SILENT), m.silent);
    let ephemeral = silent - reserve(has(EPHEMERAL), m.ephemeral);
    let pin = ephemeral - pin_width;
    let views_text = pin - reserve(has_views, m.counter_space + m.views_width);
    let views_icon = views_text - reserve(has_views, m.counter_icon);
    let replies_text = views_icon - reserve(has_replies, m.counter_space + m.replies_width);
    let replies_icon = replies_text - reserve(has_replies, m.counter_icon);
    let incoming = replies_icon - reserve(!has(OUT) && has(SENDING), m.send);
    let first_width = width - incoming;
    let effect_x = if wrapped {
        width - width.min(effect_max_width)
    } else {
        0
    };
    let effect_y = reserve(wrapped, m.height);
    Geometry {
        optimal_width: if has(SHORTCUT) {
            m.shortcut
        } else {
            first_width + effect_width
        },
        optimal_height: if has(SHORTCUT) { m.height } else { date_height },
        effect_width,
        status: status(flags, unread),
        date,
        silent,
        ephemeral,
        pin,
        views_text,
        views_icon,
        replies_text,
        replies_icon,
        incoming,
        effect_x,
        effect_y,
        image_x: effect_x + (m.effect_size - m.image) / 2,
        image_y: effect_y + (m.height - m.image) / 2,
        time_x: width - time_width,
        time_width,
        views_hit_x: width
            - time_width
            - pin_width
            - m.counter_space
            - m.counter_icon
            - m.views_width,
        views_hit_width: time_width + m.counter_icon,
    }
}

#[repr(C)]
pub struct Size {
    width: i32,
    height: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_bottom_info_resize(
    flags: u16,
    requested: i32,
    optimal_width: i32,
    optimal_height: i32,
    effect_max_width: i32,
    has_effect: bool,
    effect_step: i32,
    font_height: i32,
) -> Size {
    if requested >= optimal_width || flags & SHORTCUT != 0 {
        return Size {
            width: optimal_width,
            height: optimal_height,
        };
    }
    let date_height = if flags & SPONSORED == 0 {
        font_height
    } else {
        0
    };
    let effect_height = if has_effect && effect_step > 0 {
        font_height
    } else {
        0
    };
    Size {
        width: requested.min((optimal_width - effect_max_width).max(effect_max_width)),
        height: date_height + effect_height,
    }
}
