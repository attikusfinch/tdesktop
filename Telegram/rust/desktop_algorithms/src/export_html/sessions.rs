use super::{borrowed, Bytes};
use std::ffi::c_void;

#[repr(C)]
pub struct SessionDates {
    last_active: Bytes,
    created: Bytes,
}

#[repr(C)]
pub struct SessionInput {
    application_name: Bytes,
    application_version: Bytes,
    device_model: Bytes,
    platform: Bytes,
    system_version: Bytes,
    ip: Bytes,
    region: Bytes,
    country: Bytes,
    dates: SessionDates,
}

#[repr(C)]
pub struct WebSessionInput {
    domain: Bytes,
    platform: Bytes,
    browser: Bytes,
    ip: Bytes,
    region: Bytes,
    bot_username: Bytes,
    dates: SessionDates,
}

#[repr(C)]
pub struct SessionEntry {
    name: Bytes,
    subname: Bytes,
    location: Bytes,
    last_active: Bytes,
    created: Bytes,
    info: Bytes,
}

type WriteEntry = unsafe extern "C" fn(*mut c_void, usize, *const SessionEntry);

fn span(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

fn name_or_unknown(value: &[u8]) -> &[u8] {
    if value.is_empty() {
        b"Unknown"
    } else {
        value
    }
}

impl SessionDates {
    unsafe fn labeled(&self) -> (Vec<u8>, Vec<u8>) {
        let last_active = [b"Last active: ".as_slice(), unsafe {
            self.last_active.read()
        }]
        .concat();
        let created = [b"Created: ".as_slice(), unsafe { self.created.read() }].concat();
        (last_active, created)
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_session_entries(
    rows: *const SessionInput,
    count: usize,
    context: *mut c_void,
    write: WriteEntry,
) {
    for (index, row) in unsafe { borrowed(rows, count) }.iter().enumerate() {
        let region = unsafe { row.region.read() };
        let country = unsafe { row.country.read() };
        let separator: &[u8] = if region.is_empty() || country.is_empty() {
            b""
        } else {
            b", "
        };
        let name = [
            name_or_unknown(unsafe { row.application_name.read() }),
            b" ",
            unsafe { row.application_version.read() },
        ]
        .concat();
        let subname = [
            unsafe { row.device_model.read() },
            b", ",
            unsafe { row.platform.read() },
            b" ",
            unsafe { row.system_version.read() },
        ]
        .concat();
        let location = [
            unsafe { row.ip.read() },
            b" \xE2\x80\x93 ",
            region,
            separator,
            country,
        ]
        .concat();
        let (last_active, created) = unsafe { row.dates.labeled() };
        unsafe {
            write(
                context,
                index,
                &SessionEntry {
                    name: span(&name),
                    subname: span(&subname),
                    location: span(&location),
                    last_active: span(&last_active),
                    created: span(&created),
                    info: span(b""),
                },
            );
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_web_session_entries(
    rows: *const WebSessionInput,
    count: usize,
    context: *mut c_void,
    write: WriteEntry,
) {
    for (index, row) in unsafe { borrowed(rows, count) }.iter().enumerate() {
        let name = name_or_unknown(unsafe { row.domain.read() });
        let subname = [unsafe { row.platform.read() }, b", ", unsafe {
            row.browser.read()
        }]
        .concat();
        let location = [unsafe { row.ip.read() }, b" \xE2\x80\x93 ", unsafe {
            row.region.read()
        }]
        .concat();
        let bot = unsafe { row.bot_username.read() };
        let info = if bot.is_empty() {
            Vec::new()
        } else {
            [b"@".as_slice(), bot].concat()
        };
        let (last_active, created) = unsafe { row.dates.labeled() };
        unsafe {
            write(
                context,
                index,
                &SessionEntry {
                    name: span(name),
                    subname: span(&subname),
                    location: span(&location),
                    last_active: span(&last_active),
                    created: span(&created),
                    info: span(&info),
                },
            );
        }
    }
}
