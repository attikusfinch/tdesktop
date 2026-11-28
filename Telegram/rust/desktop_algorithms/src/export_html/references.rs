use super::{Attribute, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ChannelReferenceInput {
    title: Bytes,
    username: Bytes,
    id: Bytes,
    access_hash: Bytes,
    source: u8,
    broadcast: bool,
    megagroup: bool,
    monoforum: bool,
}

#[repr(C)]
pub struct MapReferenceInput {
    latitude_text: Bytes,
    longitude_text: Bytes,
    zoom: Bytes,
    width: Bytes,
    height: Bytes,
    access_hash: Bytes,
    accuracy_radius: Bytes,
    latitude: f64,
    longitude: f64,
    source: u8,
}

#[repr(C)]
pub struct ReferencePlan {
    attributes: [Attribute; 6],
    title: Bytes,
    classes: Bytes,
}

fn bytes(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

fn attribute(name: &[u8], value: &[u8]) -> Attribute {
    Attribute {
        name: bytes(name),
        value: bytes(value),
    }
}

fn flag(value: bool) -> &'static [u8] {
    if value {
        b"true"
    } else {
        b"false"
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_channel_reference(
    input: &ChannelReferenceInput,
    plan: &mut ReferencePlan,
    status_context: *mut c_void,
    write: Write,
) {
    let (source, label): (&[u8], &[u8]) = match input.source {
        0 => (b"chat_empty", b"Chat"),
        1 => (b"chat", b"Chat"),
        2 => (b"chat_forbidden", b"Chat unavailable"),
        3 => (b"channel", b"Channel"),
        4 => (b"channel_forbidden", b"Channel unavailable"),
        5 => (b"community", b"Community"),
        6 => (b"community_forbidden", b"Community unavailable"),
        _ => unreachable!(),
    };
    let title = unsafe { input.title.read() };
    *plan = ReferencePlan {
        attributes: [
            attribute(b"data-channel-source", source),
            attribute(b"data-channel-id", unsafe { input.id.read() }),
            attribute(b"data-broadcast", flag(input.broadcast)),
            attribute(b"data-megagroup", flag(input.megagroup)),
            attribute(b"data-monoforum", flag(input.monoforum)),
            attribute(b"data-access-hash", unsafe { input.access_hash.read() }),
        ],
        title: bytes(if title.is_empty() { b"Channel" } else { title }),
        classes: bytes(b"media_contact"),
    };
    let username = unsafe { input.username.read() };
    let joined;
    let status = if username.is_empty() {
        label
    } else {
        joined = [b"@", username, b", ", label].concat();
        joined.as_slice()
    };
    unsafe { write(status_context, status.as_ptr(), status.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_map_reference(
    input: &MapReferenceInput,
    plan: &mut ReferencePlan,
    status_context: *mut c_void,
    target_context: *mut c_void,
    write: Write,
) {
    let (source, has_coordinates): (&[u8], _) = match input.source {
        0 => (b"geo_point_empty", false),
        1 => (b"geo_point", true),
        2 => (b"input_geo_point_empty", false),
        3 => (b"input_geo_point", true),
        _ => unreachable!(),
    };
    *plan = ReferencePlan {
        attributes: [
            attribute(b"data-point-source", source),
            attribute(b"data-zoom", unsafe { input.zoom.read() }),
            attribute(b"data-source-width", unsafe { input.width.read() }),
            attribute(b"data-source-height", unsafe { input.height.read() }),
            attribute(b"data-access-hash", unsafe { input.access_hash.read() }),
            attribute(b"data-accuracy-radius", unsafe {
                input.accuracy_radius.read()
            }),
        ],
        title: bytes(b"Location"),
        classes: bytes(b"media_location"),
    };
    if has_coordinates
        && (-90.0..=90.0).contains(&input.latitude)
        && (-180.0..=180.0).contains(&input.longitude)
    {
        let latitude = unsafe { input.latitude_text.read() };
        let longitude = unsafe { input.longitude_text.read() };
        let status = [latitude, b", ", longitude].concat();
        let joined = [latitude, b",", longitude].concat();
        let target = [
            b"https://maps.google.com/maps?q=".as_slice(),
            &joined,
            b"&ll=",
            &joined,
            b"&z=16",
        ]
        .concat();
        unsafe {
            write(status_context, status.as_ptr(), status.len());
            write(target_context, target.as_ptr(), target.len());
        }
    }
}
