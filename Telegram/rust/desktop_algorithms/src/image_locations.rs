// Storage location fields and framing shared with image_location_bridge.h.

const NON_STORAGE: u8 = 0x10;
const MODERN: u8 = 0x20;
const IN_MESSAGE: u8 = 0x40;
const LEGACY_IN_MESSAGE: u8 = 0x08;
const NULL_BYTES: u32 = u32::MAX;

const LEGACY: u8 = 0;
const ENCRYPTED: u8 = 1;
const DOCUMENT: u8 = 2;
const SECURE: u8 = 3;
const TAKEOUT: u8 = 4;
const PHOTO: u8 = 5;
const PEER_PHOTO: u8 = 6;
const STICKER_SET_THUMB: u8 = 7;
const GROUP_CALL_STREAM: u8 = 8;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Location {
    id: u64,
    access_hash: u64,
    volume: u64,
    message_peer: u64,
    dc: i32,
    local: i32,
    message: i32,
    kind: u8,
    letter: u8,
}

impl Location {
    fn valid(self) -> bool {
        let dc = self.dc != 0;
        let id = self.id != 0;
        match self.kind {
            LEGACY => dc && self.volume != 0 && self.local != 0,
            ENCRYPTED | DOCUMENT | SECURE | PEER_PHOTO | STICKER_SET_THUMB => dc && id,
            TAKEOUT => true,
            PHOTO => dc && id && self.letter != 0,
            GROUP_CALL_STREAM => dc && id && self.volume != 0,
            _ => false,
        }
    }

    fn cache_key(self) -> [u64; 2] {
        let tag = (u64::from(self.kind) + 3) << 8;
        let dc = u64::from(self.dc as u8);
        let local = self.local as u32;
        let letter = u64::from(self.letter);
        match self.kind {
            LEGACY | PEER_PHOTO => [tag | dc | (u64::from(local) << 16), self.volume],
            STICKER_SET_THUMB => [tag | dc | (u64::from(local) << 16), self.id],
            ENCRYPTED | SECURE => [tag | dc, self.id],
            DOCUMENT if letter == 0 => [0x100 | dc, self.id],
            DOCUMENT | PHOTO => [tag | dc | (letter << 16), self.id],
            TAKEOUT => [tag, 0],
            GROUP_CALL_STREAM => [
                tag | dc | u64::from(local << 16) | (self.volume << 20) | (letter << 56),
                self.id,
            ],
            _ => [0, 0],
        }
    }

    fn big_key(self) -> Option<[u64; 2]> {
        // The original dc bit mask lies entirely below its left shift.
        match self.kind {
            DOCUMENT => Some([0x10000 | (self.id >> 48), self.id << 16]),
            PHOTO => Some([0x20000 | (self.id >> 48), self.id << 16]),
            STICKER_SET_THUMB => Some([
                (u64::from(self.local as u32) << 24)
                    | ((u64::from(self.kind) + 1) << 16)
                    | (u64::from(self.dc as u8) << 8)
                    | (self.id >> 56),
                self.id << 8,
            ]),
            _ => None,
        }
    }
}

fn take<const N: usize>(bytes: &mut &[u8]) -> Option<[u8; N]> {
    let value = bytes.get(..N)?.try_into().ok()?;
    *bytes = &bytes[N..];
    Some(value)
}

// Same bit layout as DeserializePeerId in data_peer_id.cpp.
fn legacy_peer_id(value: u64) -> u64 {
    const SERIALIZED: u64 = 0x80 << 48;
    if value & SERIALIZED != 0 {
        return value & !SERIALIZED;
    }
    let shift = match (value >> 32) & 0xf {
        0 => 0,
        1 => 1,
        2 => 2,
        0xf => 0x7f,
        _ => return 0,
    };
    (shift << 48) | u64::from(value as u32)
}

fn decode(mut bytes: &[u8]) -> Option<(Location, u32, usize)> {
    let full_size = bytes.len();
    let dc = i32::from(u16::from_be_bytes(take(&mut bytes)?));
    let [flags, letter] = take(&mut bytes)?;
    if flags == NON_STORAGE {
        return None;
    }
    let field1 = u32::from_be_bytes(take(&mut bytes)?);
    let mut id = u64::from_be_bytes(take(&mut bytes)?);
    let access_hash = u64::from_be_bytes(take(&mut bytes)?);
    let volume = u64::from_be_bytes(take(&mut bytes)?);
    let modern = flags & MODERN != 0;
    let in_message = modern && flags & IN_MESSAGE != 0;
    let kind = if modern {
        flags & !(MODERN | IN_MESSAGE)
    } else {
        flags & !LEGACY_IN_MESSAGE
    };
    let (field2, message) = if modern || flags & LEGACY_IN_MESSAGE != 0 {
        (
            u32::from_be_bytes(take(&mut bytes)?),
            i32::from_be_bytes(take(&mut bytes)?),
        )
    } else {
        (0, 0)
    };
    let reference_size = u32::from_be_bytes(take(&mut bytes)?);
    if reference_size != NULL_BYTES && reference_size as usize > bytes.len() {
        return None;
    }

    let mut local = field1 as i32;
    let mut message_peer = 0;
    if in_message {
        local = 0;
        message_peer = (u64::from(field1) << 32) | u64::from(field2);
    } else if !modern && kind == PEER_PHOTO {
        local = 0;
        id = legacy_peer_id(id);
        let peer = field2 as i32;
        message_peer = if peer < 0 {
            (2 << 48) | u64::from(peer.unsigned_abs())
        } else {
            u64::from(field2)
        };
    }
    let location = Location {
        id,
        access_hash,
        volume,
        message_peer,
        dc,
        local,
        message,
        kind,
        letter,
    };
    (location.valid() && !(kind == STICKER_SET_THUMB && volume != 0)).then_some((
        location,
        reference_size,
        full_size - bytes.len(),
    ))
}

#[no_mangle]
pub extern "C" fn tdesktop_image_storage_valid(location: &Location) -> bool {
    location.valid()
}

#[no_mangle]
pub extern "C" fn tdesktop_image_storage_encode(
    location: &Location,
    reference_size: u32,
    out: &mut [u8; 44],
) -> u8 {
    if !location.valid() {
        return 0;
    }
    let mut flags = location.kind | MODERN;
    let (field1, field2) = if location.message_peer != 0 {
        if location.local != 0 {
            return 2;
        }
        flags |= IN_MESSAGE;
        (
            (location.message_peer >> 32) as u32,
            location.message_peer as u32,
        )
    } else {
        (location.local as u32, 0)
    };
    out[..2].copy_from_slice(&(location.dc as u16).to_be_bytes());
    out[2] = flags;
    out[3] = location.letter;
    out[4..8].copy_from_slice(&field1.to_be_bytes());
    out[8..16].copy_from_slice(&location.id.to_be_bytes());
    out[16..24].copy_from_slice(&location.access_hash.to_be_bytes());
    out[24..32].copy_from_slice(&location.volume.to_be_bytes());
    out[32..36].copy_from_slice(&field2.to_be_bytes());
    out[36..40].copy_from_slice(&location.message.to_be_bytes());
    out[40..].copy_from_slice(&reference_size.to_be_bytes());
    1
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_image_storage_decode(
    bytes: *const u8,
    size: usize,
    out: &mut Location,
    reference_size: &mut u32,
    reference_offset: &mut usize,
) -> bool {
    // The caller handles the empty input and lends a nonempty QByteArray.
    let bytes = unsafe { std::slice::from_raw_parts(bytes, size) };
    let Some((location, length, offset)) = decode(bytes) else {
        return false;
    };
    *out = location;
    *reference_size = length;
    *reference_offset = offset;
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_image_storage_cache_key(location: &Location, out: &mut [u64; 2]) {
    *out = location.cache_key();
}

#[no_mangle]
pub extern "C" fn tdesktop_image_storage_big_key(location: &Location, out: &mut [u64; 2]) -> bool {
    let Some(key) = location.big_key() else {
        return false;
    };
    *out = key;
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_image_dimensions_encode(
    has_file: bool,
    width: i32,
    height: i32,
    out: &mut [u8; 8],
) -> bool {
    if !has_file && width <= 0 && height <= 0 {
        return false;
    }
    out[..4].copy_from_slice(&width.to_be_bytes());
    out[4..].copy_from_slice(&height.to_be_bytes());
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_image_dimensions_decode(
    bytes: &[u8; 8],
    width: &mut i32,
    height: &mut i32,
) {
    let mut bytes = bytes.as_slice();
    *width = i32::from_be_bytes(take(&mut bytes).unwrap());
    *height = i32::from_be_bytes(take(&mut bytes).unwrap());
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct DownloadFields {
    value: u64,
    lat: f64,
    lon: f64,
    width: i32,
    height: i32,
    zoom: i32,
    scale: i32,
    byte_size: u32,
    kind: u8,
}

const WEB: u8 = 0;
const GEO: u8 = 1;
const URL: u8 = 2;
const MEMORY: u8 = 3;
const ALBUM: u8 = 4;
const DOWNLOAD_PREFIX: [u8; 3] = [0, 0, 0x10];

#[no_mangle]
pub extern "C" fn tdesktop_image_geo_valid(lat: f64, lon: f64) -> bool {
    lat.abs() <= 90.0 && lon.abs() <= 180.0
}

#[no_mangle]
pub extern "C" fn tdesktop_image_download_valid(location: &DownloadFields) -> bool {
    match location.kind {
        WEB | URL | MEMORY => location.byte_size != 0 && location.byte_size != NULL_BYTES,
        GEO => tdesktop_image_geo_valid(location.lat, location.lon),
        ALBUM => location.value != 0,
        _ => false,
    }
}

// The caller inserts the Qt-owned payload at byte 8 for byte-array variants.
#[no_mangle]
pub extern "C" fn tdesktop_image_download_encode(
    location: &DownloadFields,
    out: &mut [u8; 44],
) -> u8 {
    if !tdesktop_image_download_valid(location) {
        return 0;
    }
    out[..3].copy_from_slice(&DOWNLOAD_PREFIX);
    out[3] = location.kind;
    match location.kind {
        WEB | URL | MEMORY => {
            out[4..8].copy_from_slice(&location.byte_size.to_be_bytes());
            if location.kind == WEB {
                out[8..16].copy_from_slice(&location.value.to_be_bytes());
                16
            } else {
                8
            }
        }
        GEO => {
            out[4..12].copy_from_slice(&location.lat.to_be_bytes());
            out[12..20].copy_from_slice(&location.lon.to_be_bytes());
            out[20..28].copy_from_slice(&location.value.to_be_bytes());
            for (slot, value) in out[28..].chunks_exact_mut(4).zip([
                location.width,
                location.height,
                location.zoom,
                location.scale,
            ]) {
                slot.copy_from_slice(&value.to_be_bytes());
            }
            44
        }
        ALBUM => {
            out[4..12].copy_from_slice(&location.value.to_be_bytes());
            12
        }
        _ => 0,
    }
}

fn decode_download(mut bytes: &[u8]) -> Option<DownloadFields> {
    let [kind] = take(&mut bytes)?;
    let mut result = DownloadFields {
        kind,
        ..Default::default()
    };
    match kind {
        WEB | URL | MEMORY => {
            result.byte_size = u32::from_be_bytes(take(&mut bytes)?);
            if result.byte_size != NULL_BYTES {
                bytes = bytes.get(result.byte_size as usize..)?;
            }
            if kind == WEB {
                result.value = u64::from_be_bytes(take(&mut bytes)?);
            }
        }
        GEO => {
            result.lat = f64::from_be_bytes(take(&mut bytes)?);
            result.lon = f64::from_be_bytes(take(&mut bytes)?);
            if !tdesktop_image_geo_valid(result.lat, result.lon) {
                return None;
            }
            result.value = u64::from_be_bytes(take(&mut bytes)?);
            result.width = i32::from_be_bytes(take(&mut bytes)?);
            result.height = i32::from_be_bytes(take(&mut bytes)?);
            result.zoom = i32::from_be_bytes(take(&mut bytes)?);
            result.scale = i32::from_be_bytes(take(&mut bytes)?);
        }
        ALBUM => result.value = u64::from_be_bytes(take(&mut bytes)?),
        _ => return None,
    }
    Some(result)
}

// 0 delegates to the storage reader, 1 is malformed non-storage, 2 is decoded.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_image_download_decode(
    bytes: *const u8,
    size: usize,
    out: &mut DownloadFields,
) -> u8 {
    if size < DOWNLOAD_PREFIX.len() {
        return 0;
    }
    // The caller lends the QByteArray for the duration of the call.
    let bytes = unsafe { std::slice::from_raw_parts(bytes, size) };
    let Some(body) = bytes.strip_prefix(&DOWNLOAD_PREFIX) else {
        return 0;
    };
    let Some(location) = decode_download(body) else {
        return 1;
    };
    *out = location;
    2
}

#[no_mangle]
pub extern "C" fn tdesktop_image_download_hash_key(web: bool, hash: &[u8; 32], out: &mut [u64; 2]) {
    let mut hash = hash.as_slice();
    let first = u32::from_ne_bytes(take(&mut hash).unwrap()) as u64;
    let second = u64::from_ne_bytes(take(&mut hash).unwrap());
    let high = if web {
        0x0000_0204_0000_0000
    } else {
        let third = u16::from_ne_bytes(take(&mut hash).unwrap()) as u64;
        0x0000_0300_0000_0000 | (third << 32)
    };
    *out = [high | first, second];
}

#[no_mangle]
pub extern "C" fn tdesktop_image_geo_key(
    location: &DownloadFields,
    lat_part: u64,
    lon_part: u64,
    memory: bool,
    out: &mut [u64; 2],
) {
    let coordinates = (lat_part << 32) | lon_part;
    let width = location.width as u64;
    let height = location.height as u64;
    *out = if memory {
        [coordinates, (width << 32) | height]
    } else {
        let zoom_scale = ((location.zoom as u64 & 0xf) << 8) | (location.scale as u64 & 0xf);
        let dimensions = ((width & 0xffff) << 16) | (height & 0xffff);
        [
            0x0000_0400_0000_0000 | (zoom_scale << 32) | dimensions,
            coordinates,
        ]
    };
}

#[no_mangle]
pub extern "C" fn tdesktop_image_album_key(id: u64, out: &mut [u64; 2]) {
    *out = [0x300, id];
}

#[no_mangle]
pub extern "C" fn tdesktop_image_geo_compare(a: &DownloadFields, b: &DownloadFields) -> u8 {
    use std::cmp::Ordering;
    // C++20 tuple ordering stops at an unordered coordinate.
    let ordering = (a.value, a.lat, a.lon, a.width, a.height, a.zoom, a.scale)
        .partial_cmp(&(b.value, b.lat, b.lon, b.width, b.height, b.zoom, b.scale));
    match ordering {
        Some(Ordering::Less) => 1,
        Some(Ordering::Equal) => 2,
        _ => 0,
    }
}
