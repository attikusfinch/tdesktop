use std::borrow::Cow;
use std::ffi::c_void;

use super::action_fields::{number, raw, write_fields, ActionField, WriteFields};
use super::{append_container, append_string, borrow, Bytes};

#[repr(C)]
pub struct JsonRequestedPeer {
    peers: *const u64,
    count: usize,
    depth: usize,
    button_id: i32,
}

#[repr(C)]
pub struct JsonGeoProximityReached {
    from: Bytes,
    from_id: Bytes,
    to: Bytes,
    to_id: Bytes,
    distance: i32,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_requested_peer(
    input: *const JsonRequestedPeer,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(3);
    fields.push((b"action", raw(br#""requested_peer""#)));
    fields.push((b"button_id", number(input.button_id)));

    let peers = unsafe { borrow(input.peers, input.count) };
    let mut array = Vec::new();
    append_container(&mut array, input.depth, *b"[]", peers, |output, peer| {
        output.extend_from_slice(peer.to_string().as_bytes());
    });
    let mut quoted = Vec::new();
    append_string(&mut quoted, &array);
    fields.push((b"peers", Cow::Owned(quoted)));
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_geo_proximity_reached(
    input: *const JsonGeoProximityReached,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(6);
    fields.push((b"action", raw(br#""proximity_reached""#)));
    if input.from_id.size != 0 {
        fields.push((
            b"from",
            raw(unsafe { borrow(input.from.data, input.from.size) }),
        ));
        fields.push((
            b"from_id",
            raw(unsafe { borrow(input.from_id.data, input.from_id.size) }),
        ));
    }
    if input.to_id.size != 0 {
        fields.push((b"to", raw(unsafe { borrow(input.to.data, input.to.size) })));
        fields.push((
            b"to_id",
            raw(unsafe { borrow(input.to_id.data, input.to_id.size) }),
        ));
    }
    fields.push((b"distance", number(input.distance)));
    write_fields(&fields, write, context);
}
