#[repr(i32)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum State {
    Hidden,
    Shown,
    Active,
    Inside,
}

#[repr(i32)]
enum Timer {
    Keep,
    Cancel,
    Start,
}

#[repr(i32)]
enum HeightAction {
    Keep,
    Stop,
    Animate,
}

#[repr(C)]
pub struct Hover {
    state: State,
    expand: Timer,
}

#[no_mangle]
pub extern "C" fn td_reaction_button_hover(
    state: State,
    inner: bool,
    active: bool,
    global_position_changed: bool,
) -> Hover {
    let inside = inner || (active && state == State::Inside);
    let delay_inside = inside && state != State::Inside;
    Hover {
        state: if inside && !delay_inside {
            State::Inside
        } else if active {
            State::Active
        } else {
            State::Shown
        },
        expand: if !delay_inside {
            Timer::Cancel
        } else if global_position_changed || state == State::Hidden {
            Timer::Start
        } else {
            Timer::Keep
        },
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_hide_delay(
    outside: bool,
    state: State,
    was_inside: bool,
) -> i32 {
    if outside && state == State::Shown {
        if was_inside {
            0
        } else {
            300
        }
    } else {
        -1
    }
}

#[repr(C)]
pub struct Expansion {
    inner_height: i32,
    height: i32,
    scroll: i32,
    up: bool,
}

#[no_mangle]
pub extern "C" fn td_reaction_button_expansion(
    count: i32,
    y: i32,
    height: i32,
    step: i32,
    skip: i32,
    max_added: i32,
    visible_top: i32,
    visible_bottom: i32,
    scroll: i32,
    up: bool,
) -> Expansion {
    let max_added_height = (count - 1) * step + if count > 1 { 2 * skip } else { 0 };
    let added = max_added_height.min(max_added);
    let inner_height = height + max_added_height;
    let expanded_height = height + added;
    Expansion {
        inner_height,
        height: expanded_height,
        scroll: scroll.clamp(0, inner_height - expanded_height),
        up: if count < 2 {
            up
        } else {
            y - added >= visible_top || y + height + added > visible_bottom
        },
    }
}

#[repr(C)]
pub struct Geometry {
    top_margin: i32,
    bottom_margin: i32,
    reset_scroll: bool,
}

#[no_mangle]
pub extern "C" fn td_reaction_button_geometry(
    state: State,
    up: bool,
    rounded_height: i32,
    collapsed_height: i32,
) -> Geometry {
    let added = rounded_height - collapsed_height;
    Geometry {
        top_margin: if up { added } else { 0 },
        bottom_margin: if up { 0 } else { added },
        reset_scroll: added == 0 && state != State::Inside,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_accepts_wheel(state: State, scroll_max: i32) -> bool {
    state == State::Inside && scroll_max > 0
}

#[no_mangle]
pub extern "C" fn td_reaction_button_wheel(
    dx: i32,
    dy: i32,
    up: bool,
    step: i32,
    scroll: i32,
    scroll_max: i32,
) -> i32 {
    if dx.abs() > dy.abs() {
        return -1;
    }
    let max = step * 2;
    let shift = (dy * if up { 1 } else { -1 }).clamp(-max, max);
    (scroll + shift).clamp(0, scroll_max)
}

#[repr(C)]
pub struct Height {
    target: f64,
    action: HeightAction,
    duration: i32,
}

#[no_mangle]
pub extern "C" fn td_reaction_button_height(
    state: State,
    current: i32,
    animated: f64,
    expanded: i32,
    collapsed: i32,
) -> Height {
    let target = match state {
        State::Hidden => animated,
        State::Inside => f64::from(expanded),
        _ => f64::from(collapsed),
    };
    Height {
        target,
        action: if f64::from(current) == target {
            HeightAction::Keep
        } else if state == State::Hidden {
            HeightAction::Stop
        } else {
            HeightAction::Animate
        },
        duration: if state == State::Inside { 300 } else { 250 },
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_fade(scroll: i32, threshold: i32) -> bool {
    scroll >= threshold
}

#[repr(C)]
pub struct Appearance {
    from_opacity: f64,
    to_opacity: f64,
    scale: f64,
    duration: i32,
}

#[no_mangle]
pub extern "C" fn td_reaction_button_appearance(previous: State, next: State) -> Appearance {
    let target = td_reaction_button_scale(next);
    Appearance {
        from_opacity: td_reaction_button_opacity(td_reaction_button_scale(previous)),
        to_opacity: td_reaction_button_opacity(target),
        scale: target,
        duration: if next == previous {
            0
        } else if next == State::Hidden || previous == State::Hidden {
            120
        } else {
            150
        },
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_scale(state: State) -> f64 {
    match state {
        State::Hidden => 1. / 3.,
        State::Shown => 2. / 3.,
        State::Active | State::Inside => 1.,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_opacity(scale: f64) -> f64 {
    let hidden = td_reaction_button_scale(State::Hidden);
    let shown = td_reaction_button_scale(State::Shown);
    let opacity = (scale - hidden) / (shown - hidden);
    // Match std::min(opacity, 1.), including its first-argument tie/NaN behavior.
    if 1. < opacity {
        1.
    } else {
        opacity
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_expand_opacity(fade: bool, ratio: f64) -> f64 {
    if fade {
        ratio
    } else {
        1.
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_expand_scroll(fade: bool, ratio: f64, scroll: i32) -> i32 {
    if !fade && ratio < 1. {
        ((ratio * f64::from(scroll)).round() as i32).clamp(0, scroll)
    } else {
        scroll
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_index(
    up: bool,
    y: i32,
    height: i32,
    pointer_y: i32,
    scroll: i32,
    item_height: i32,
    skip: i32,
    count: i32,
) -> i32 {
    let top = if up {
        y + height - pointer_y
    } else {
        pointer_y - y
    };
    let shifted = top + scroll;
    let rounded = (f64::from(shifted) + f64::from(skip) / 2.).round() as i32;
    (rounded / (item_height + skip)).clamp(0, count - 1)
}

#[no_mangle]
pub extern "C" fn td_reaction_button_chosen_top(
    up: bool,
    expanded: bool,
    index: i32,
    item_height: i32,
    skip: i32,
    expanded_skip: i32,
    scroll: i32,
    height: i32,
    outer_height: i32,
) -> i32 {
    let local = (if expanded { expanded_skip } else { 0 }) + index * (item_height + skip) - scroll;
    if up {
        height - local - outer_height
    } else {
        local
    }
}

#[repr(C)]
pub struct PaintLayout {
    ratio: f64,
    emoji_offset: i32,
}

#[no_mangle]
pub extern "C" fn td_reaction_button_paint_layout(
    up: bool,
    expanded: i32,
    max_expanded: i32,
    expanded_skip: i32,
) -> PaintLayout {
    let ratio = if expanded != 0 {
        (f64::from(expanded) / f64::from(max_expanded)).clamp(0., 1.)
    } else {
        0.
    };
    let skip = (ratio * f64::from(expanded_skip)).round() as i32;
    PaintLayout {
        ratio,
        emoji_offset: if up { expanded - skip } else { skip },
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_button_schedule_show(
    timer_active: bool,
    position_changed: bool,
    global_position_changed: bool,
) -> bool {
    (timer_active && position_changed) || global_position_changed
}
