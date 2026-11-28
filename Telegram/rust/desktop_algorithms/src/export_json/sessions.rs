use std::ffi::c_void;

use super::{append_container, append_object, borrow, Bytes, Value, Write};

unsafe fn string(bytes: &Bytes) -> Value<'_> {
    Value::String(unsafe { borrow(bytes.data, bytes.size) })
}

unsafe fn nullable_string(bytes: &Bytes) -> Value<'_> {
    if bytes.size == 0 {
        Value::Raw(b"null")
    } else {
        unsafe { string(bytes) }
    }
}

#[repr(C)]
pub struct Session {
    last_active_date: Bytes,
    ip: Bytes,
    country: Bytes,
    region: Bytes,
    application_name: Bytes,
    application_version: Bytes,
    device_model: Bytes,
    platform: Bytes,
    system_version: Bytes,
    created_date: Bytes,
    last_active: i64,
    created: i64,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_sessions(
    items: *const Session,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let items = unsafe { borrow(items, count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", items, |output, item| {
        let last_active = item.last_active.to_string();
        let created = item.created.to_string();
        let fields: [(&[u8], Value<'_>); 12] = unsafe {
            [
                (b"last_active", string(&item.last_active_date)),
                (
                    b"last_active_unixtime",
                    Value::String(last_active.as_bytes()),
                ),
                (b"last_ip", string(&item.ip)),
                (b"last_country", string(&item.country)),
                (b"last_region", string(&item.region)),
                (b"application_name", nullable_string(&item.application_name)),
                (
                    b"application_version",
                    if item.application_version.size == 0 {
                        Value::Raw(b"")
                    } else {
                        string(&item.application_version)
                    },
                ),
                (b"device_model", string(&item.device_model)),
                (b"platform", string(&item.platform)),
                (b"system_version", string(&item.system_version)),
                (b"created", string(&item.created_date)),
                (b"created_unixtime", Value::String(created.as_bytes())),
            ]
        };
        append_object(output, depth + 1, fields);
    });
    write(context, output.as_ptr(), output.len());
}

#[repr(C)]
pub struct WebSession {
    last_active_date: Bytes,
    ip: Bytes,
    region: Bytes,
    bot_username: Bytes,
    domain: Bytes,
    browser: Bytes,
    platform: Bytes,
    created_date: Bytes,
    last_active: i64,
    created: i64,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_web_sessions(
    items: *const WebSession,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let items = unsafe { borrow(items, count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", items, |output, item| {
        let last_active = item.last_active.to_string();
        let created = item.created.to_string();
        let fields: [(&[u8], Value<'_>); 10] = unsafe {
            [
                (b"last_active", string(&item.last_active_date)),
                (
                    b"last_active_unixtime",
                    Value::String(last_active.as_bytes()),
                ),
                (b"last_ip", string(&item.ip)),
                (b"last_region", string(&item.region)),
                (b"bot_username", nullable_string(&item.bot_username)),
                (b"domain_name", nullable_string(&item.domain)),
                (b"browser", string(&item.browser)),
                (b"platform", string(&item.platform)),
                (b"created", string(&item.created_date)),
                (b"created_unixtime", Value::String(created.as_bytes())),
            ]
        };
        append_object(output, depth + 1, fields);
    });
    write(context, output.as_ptr(), output.len());
}
