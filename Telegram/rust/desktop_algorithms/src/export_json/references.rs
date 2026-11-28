use std::ffi::c_void;

use super::{append_object, borrow, Bytes, Value, Write};

#[repr(C)]
pub struct RichChannel {
    title: Bytes,
    username: Bytes,
    id: u64,
    access_hash: i64,
    source: u8,
    has_title: u8,
    has_username: u8,
    has_access_hash: u8,
    broadcast: u8,
    megagroup: u8,
    monoforum: u8,
}

#[repr(C)]
pub struct RichMapPoint {
    latitude: Bytes,
    longitude: Bytes,
    access_hash: i64,
    accuracy_radius: i32,
    source: u8,
    has_access_hash: u8,
    has_accuracy_radius: u8,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_rich_channel(
    channel: *const RichChannel,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let channel = unsafe { &*channel };
    let (source, has_flags): (&[u8], _) = match channel.source {
        0 => (b"chat_empty", false),
        1 => (b"chat", false),
        2 => (b"chat_forbidden", false),
        3 => (b"channel", true),
        4 => (b"channel_forbidden", true),
        5 => (b"community", false),
        6 => (b"community_forbidden", false),
        _ => unreachable!(),
    };
    let id = channel.id.to_string();
    let mut fields: Vec<(&[u8], Value<'_>)> = Vec::with_capacity(8);
    fields.push((b"source_type", Value::String(source)));
    fields.push((b"id", Value::String(id.as_bytes())));
    let access_hash;
    if channel.has_access_hash != 0 {
        access_hash = channel.access_hash.to_string();
        fields.push((b"access_hash", Value::String(access_hash.as_bytes())));
    }
    if channel.has_title != 0 {
        let title = unsafe { borrow(channel.title.data, channel.title.size) };
        fields.push((b"title", Value::String(title)));
    }
    if channel.has_username != 0 {
        let username = unsafe { borrow(channel.username.data, channel.username.size) };
        fields.push((b"username", Value::String(username)));
    }
    if has_flags {
        for (key, value) in [
            (b"broadcast".as_slice(), channel.broadcast),
            (b"megagroup".as_slice(), channel.megagroup),
            (b"monoforum".as_slice(), channel.monoforum),
        ] {
            fields.push((key, Value::Raw(if value != 0 { b"true" } else { b"false" })));
        }
    }
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_rich_map_point(
    point: *const RichMapPoint,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let point = unsafe { &*point };
    let (source, has_coordinates): (&[u8], _) = match point.source {
        0 => (b"geo_point_empty", false),
        1 => (b"geo_point", true),
        2 => (b"input_geo_point_empty", false),
        3 => (b"input_geo_point", true),
        _ => unreachable!(),
    };
    let mut fields: Vec<(&[u8], Value<'_>)> = Vec::with_capacity(5);
    fields.push((b"source_type", Value::String(source)));
    if has_coordinates {
        let latitude = unsafe { borrow(point.latitude.data, point.latitude.size) };
        let longitude = unsafe { borrow(point.longitude.data, point.longitude.size) };
        fields.push((b"latitude", Value::Raw(latitude)));
        fields.push((b"longitude", Value::Raw(longitude)));
    }
    let access_hash;
    if point.has_access_hash != 0 {
        access_hash = point.access_hash.to_string();
        fields.push((b"access_hash", Value::String(access_hash.as_bytes())));
    }
    let accuracy_radius;
    if point.has_accuracy_radius != 0 {
        accuracy_radius = point.accuracy_radius.to_string();
        fields.push((b"accuracy_radius", Value::Raw(accuracy_radius.as_bytes())));
    }
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}
