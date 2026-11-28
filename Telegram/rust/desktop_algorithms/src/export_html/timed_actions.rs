use super::{Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct GeoProximityInput {
    from: Bytes,
    to: Bytes,
    distance: i32,
    from_self: bool,
    to_self: bool,
}

#[repr(C)]
pub struct GroupCallInput {
    from: Bytes,
    duration: Bytes,
    is_channel: bool,
}

#[repr(C)]
pub struct GroupCallInviteInput {
    from: Bytes,
    invitees: Bytes,
}

#[repr(C)]
pub struct MessagesTtlInput {
    from: Bytes,
    period: i64,
    is_channel: bool,
}

#[repr(C)]
pub struct GroupCallScheduledInput {
    from: Bytes,
    date: Bytes,
    is_channel: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_geo_proximity(
    input: &GeoProximityInput,
    number_context: *mut c_void,
    format_distance: unsafe extern "C" fn(*mut c_void, i32, bool) -> Bytes,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    if input.from_self {
        output.extend_from_slice(b"You are now within ");
    } else {
        output.extend_from_slice(unsafe { input.from.read() });
        output.extend_from_slice(b" is now within ");
    }

    if input.distance == 1 {
        output.extend_from_slice(b"1 meter");
    } else {
        let kilometers = input.distance >= 1000;
        let distance = if kilometers {
            10 * (input.distance / 10)
        } else {
            input.distance
        };
        let number = unsafe { format_distance(number_context, distance, kilometers) };
        output.extend_from_slice(unsafe { number.read() });
        output.extend_from_slice(if kilometers { b" km" } else { b" meters" });
    }

    output.extend_from_slice(b" from ");
    if input.to_self && !input.from_self {
        output.extend_from_slice(b"you");
    } else {
        output.extend_from_slice(unsafe { input.to.read() });
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_group_call(
    input: &GroupCallInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    if input.is_channel {
        output.extend_from_slice(b"Voice chat");
    } else {
        output.extend_from_slice(unsafe { input.from.read() });
        output.extend_from_slice(b" started voice chat");
    }
    let duration = unsafe { input.duration.read() };
    if !duration.is_empty() {
        output.extend_from_slice(b" (");
        output.extend_from_slice(duration);
        output.extend_from_slice(b" seconds)");
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_group_call_invite(
    input: &GroupCallInviteInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = unsafe { input.from.read() }.to_vec();
    output.extend_from_slice(b" invited ");
    output.extend_from_slice(unsafe { input.invitees.read() });
    output.extend_from_slice(b" to the voice chat");
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_messages_ttl(
    input: &MessagesTtlInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    if input.is_channel {
        output.extend_from_slice(b"New messages will ");
        if input.period == 0 {
            output.extend_from_slice(b"not ");
        }
    } else {
        output.extend_from_slice(unsafe { input.from.read() });
        output.extend_from_slice(b" has set messages ");
        output.extend_from_slice(if input.period == 0 {
            b"not to "
        } else {
            b"to "
        });
    }
    output.extend_from_slice(b"auto-delete");
    if input.period != 0 {
        output.extend_from_slice(b" in ");
        output.extend_from_slice(match input.period {
            604800 => b"7 days",
            86400 => b"24 hours",
            _ => b"",
        });
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_group_call_scheduled(
    input: &GroupCallScheduledInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    if input.is_channel {
        output.extend_from_slice(b"Voice chat scheduled for ");
    } else {
        output.extend_from_slice(unsafe { input.from.read() });
        output.extend_from_slice(b" scheduled a voice chat for ");
    }
    output.extend_from_slice(unsafe { input.date.read() });
    unsafe { write(context, output.as_ptr(), output.len()) };
}
