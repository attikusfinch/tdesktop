use std::ffi::c_void;

#[repr(u8)]
pub enum Move {
    Left,
    Right,
    Home,
    End,
    WordLeft,
    WordRight,
}

#[repr(C)]
pub struct State {
    item: *const c_void,
    produced_from: u16,
    produced_to: u16,
    anchor: u16,
    focus: u16,
}

#[repr(C)]
pub struct Input {
    item: *const c_void,
    max_offset: u16,
    from: u16,
    to: u16,
    raw_anchor: u16,
    raw_focus: u16,
    movement: Move,
}

type ReadSymbol = extern "C" fn(*const c_void, u16) -> u16;

// Mirror Ui::Text::IsWordSeparator(QChar) on individual UTF-16 code units.
fn is_separator(ch: u16) -> bool {
    if let Ok(ascii) = u8::try_from(ch) {
        return b" \n.,?!@#$:;-<>[](){}=/+%&^*'\"`~|".contains(&ascii);
    }
    matches!(
        ch,
        0x2013 | 0x2014 | 0x2018 | 0x2019 | 0x201C | 0x201D | 0x2026 | 0xFFFC
    )
}

fn word_separator(at: impl Fn(u16) -> u16, length: i32, position: i32) -> bool {
    let outside = |index| index < 0 || index >= length;
    if outside(position) {
        return true;
    }
    let ch = at(position as u16);
    if matches!(ch, 0x0027 | 0x2018 | 0x2019) {
        let edge = |index| outside(index) || is_separator(at(index as u16));
        edge(position - 1) || edge(position + 1)
    } else {
        is_separator(ch)
    }
}

#[no_mangle]
pub extern "C" fn desktop_keyboard_selection_extend(
    state: &mut State,
    input: &Input,
    context: *const c_void,
    read_symbol: ReadSymbol,
) -> bool {
    // Qt supplies a non-null item identity. A null stored identity is the
    // initial state. A collapsed result is stored as the default flat range.
    let continuing = state.item == input.item
        && (state.produced_from, state.produced_to) == (input.from, input.to);
    if !continuing {
        if input.from == input.to {
            return false;
        }
        (state.anchor, state.focus) = if input.raw_focus >= input.raw_anchor {
            (input.from, input.to)
        } else {
            (input.to, input.from)
        };
    }

    let max_offset = i32::from(input.max_offset);
    let mut position = i32::from(state.focus);
    // Request only the individual offsets the scan visits. Selecting a range
    // in Qt can expand or concatenate text and does not give an offset map.
    let separator =
        |index| word_separator(|symbol| read_symbol(context, symbol), max_offset, index);
    match input.movement {
        Move::Left => position -= 1,
        Move::Right => position += 1,
        Move::Home => position = 0,
        Move::End => position = max_offset,
        Move::WordRight => {
            while position < max_offset && separator(position) {
                position += 1;
            }
            while position < max_offset && !separator(position) {
                position += 1;
            }
        }
        Move::WordLeft => {
            position = (position - 1).max(0);
            while position > 0 && separator(position) {
                position -= 1;
            }
            while position > 0 && !separator(position - 1) {
                position -= 1;
            }
        }
    }

    state.focus = position.clamp(0, max_offset) as u16;
    state.item = input.item;
    (state.produced_from, state.produced_to) = if state.anchor == state.focus {
        (0, 0)
    } else {
        (state.anchor.min(state.focus), state.anchor.max(state.focus))
    };
    true
}
