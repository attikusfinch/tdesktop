use super::Bytes;
use std::ffi::c_void;

#[repr(C)]
pub struct MessageContactInput {
    first_name: Bytes,
    last_name: Bytes,
    phone: Bytes,
    has_vcard: bool,
}

#[repr(C)]
pub struct MessagePointInput {
    latitude: Bytes,
    longitude: Bytes,
    valid: bool,
}

impl MessagePointInput {
    unsafe fn coordinates(&self) -> Option<(&[u8], &[u8])> {
        self.valid
            .then(|| unsafe { (self.latitude.read(), self.longitude.read()) })
    }
}

#[repr(C)]
pub struct MessageLocationInput {
    point: MessagePointInput,
    live: bool,
}

#[repr(C)]
pub struct MessageVenueInput {
    point: MessagePointInput,
    title: Bytes,
    address: Bytes,
}

#[repr(C)]
pub struct MessageGameInput {
    title: Bytes,
    description: Bytes,
    domain: Bytes,
    username: Bytes,
    short_name: Bytes,
    is_bot: bool,
}

#[repr(C)]
pub struct MessageMediaCard {
    title: Bytes,
    description: Bytes,
    status: Bytes,
    classes: Bytes,
    link: Bytes,
}

type WriteMessageMediaCard = unsafe extern "C" fn(*mut c_void, &MessageMediaCard);

fn bytes(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

pub(super) fn map_url(latitude: &[u8], longitude: &[u8]) -> Vec<u8> {
    let coords = [latitude, b",", longitude].concat();
    [
        b"https://maps.google.com/maps?q=".as_slice(),
        &coords,
        b"&ll=",
        &coords,
        b"&z=16",
    ]
    .concat()
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_message_contact(
    input: &MessageContactInput,
    context: *mut c_void,
    write: WriteMessageMediaCard,
) -> bool {
    let first = unsafe { input.first_name.read() };
    let last = unsafe { input.last_name.read() };
    let phone = unsafe { input.phone.read() };
    let title = [first, b" ", last].concat();
    let status = if input.has_vcard {
        [phone, b" - vCard"].concat()
    } else {
        phone.to_vec()
    };
    unsafe {
        write(
            context,
            &MessageMediaCard {
                title: bytes(&title),
                description: bytes(b""),
                status: bytes(&status),
                classes: bytes(b"media_contact"),
                link: bytes(b""),
            },
        );
    }
    input.has_vcard
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_message_location(
    input: &MessageLocationInput,
    context: *mut c_void,
    write: WriteMessageMediaCard,
) {
    let (title, classes): (&[u8], &[u8]) = if input.live {
        (b"Live location", b"media_live_location")
    } else {
        (b"Location", b"media_location")
    };
    let (status, link) = unsafe { input.point.coordinates() }
        .map(|(latitude, longitude)| {
            (
                [latitude, b", ", longitude].concat(),
                map_url(latitude, longitude),
            )
        })
        .unwrap_or_default();
    unsafe {
        write(
            context,
            &MessageMediaCard {
                title: bytes(title),
                description: bytes(b""),
                status: bytes(&status),
                classes: bytes(classes),
                link: bytes(&link),
            },
        );
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_message_venue(
    input: &MessageVenueInput,
    context: *mut c_void,
    write: WriteMessageMediaCard,
) {
    let link = unsafe { input.point.coordinates() }
        .map(|(latitude, longitude)| map_url(latitude, longitude))
        .unwrap_or_default();
    unsafe {
        write(
            context,
            &MessageMediaCard {
                title: input.title,
                description: input.address,
                status: bytes(b""),
                classes: bytes(b"media_venue"),
                link: bytes(&link),
            },
        );
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_message_game(
    input: &MessageGameInput,
    context: *mut c_void,
    write: WriteMessageMediaCard,
) {
    let username = unsafe { input.username.read() };
    let link = if input.is_bot && !username.is_empty() {
        let domain = unsafe { input.domain.read() };
        let short_name = unsafe { input.short_name.read() };
        [domain, username, b"?game=", short_name].concat()
    } else {
        Vec::new()
    };
    unsafe {
        write(
            context,
            &MessageMediaCard {
                title: input.title,
                description: input.description,
                status: bytes(&link),
                classes: bytes(b"media_game"),
                link: bytes(&link),
            },
        );
    }
}
