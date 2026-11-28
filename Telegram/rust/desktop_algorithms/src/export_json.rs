use std::ffi::c_void;
use std::slice;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Bytes {
    data: *const u8,
    size: usize,
}

#[repr(C)]
pub struct Field {
    key: Bytes,
    value: Bytes,
}

type Write = extern "C" fn(*mut c_void, *const u8, usize);

// The caller keeps all input buffers alive for the duration of the call.
unsafe fn borrow<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

fn append_string(output: &mut Vec<u8>, mut value: &[u8]) {
    const HEX: &[u8] = b"0123456789ABCDEF";
    output.push(b'"');
    while let Some((&byte, rest)) = value.split_first() {
        value = rest;
        match byte {
            b'\n' => output.extend_from_slice(br"\n"),
            b'\r' => output.extend_from_slice(br"\r"),
            b'\t' => output.extend_from_slice(br"\t"),
            b'"' => output.extend_from_slice(br#"\""#),
            b'\\' => output.extend_from_slice(br"\\"),
            0..=31 => {
                output.extend_from_slice(br"\u00");
                output.push(HEX[usize::from(byte >> 4)]);
                output.push(HEX[usize::from(byte & 15)]);
            }
            0xE2 if rest.starts_with(&[0x80, 0xA8]) => {
                output.extend_from_slice(br"\u2028");
                value = &rest[2..];
            }
            0xE2 if rest.starts_with(&[0x80, 0xA9]) => {
                output.extend_from_slice(br"\u2029");
                value = &rest[2..];
            }
            _ => output.push(byte),
        }
    }
    output.push(b'"');
}

fn newline(output: &mut Vec<u8>, depth: usize) {
    output.push(b'\n');
    output.resize(output.len() + depth, b' ');
}

fn item_start(output: &mut Vec<u8>, depth: usize, had_item: bool) {
    if had_item {
        output.push(b',');
    }
    newline(output, depth);
}

fn object_key(output: &mut Vec<u8>, key: &[u8]) {
    append_string(output, key);
    output.extend_from_slice(b": ");
}

fn close(output: &mut Vec<u8>, depth: usize, delimiter: u8) {
    newline(output, depth);
    output.push(delimiter);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_string(
    value: Bytes,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::with_capacity(value.size + 2);
    append_string(&mut output, unsafe { borrow(value.data, value.size) });
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_object(
    fields: *const Field,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let mut output = vec![b'{'];
    let fields = unsafe { borrow(fields, count) };
    for (index, field) in fields
        .iter()
        .filter(|field| field.value.size != 0)
        .enumerate()
    {
        item_start(&mut output, depth + 1, index != 0);
        object_key(&mut output, unsafe {
            borrow(field.key.data, field.key.size)
        });
        output.extend_from_slice(unsafe { borrow(field.value.data, field.value.size) });
    }
    close(&mut output, depth, b'}');
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_array(
    items: *const Bytes,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let mut output = vec![b'['];
    for (index, item) in unsafe { borrow(items, count) }.iter().enumerate() {
        item_start(&mut output, depth + 1, index != 0);
        output.extend_from_slice(unsafe { borrow(item.data, item.size) });
    }
    close(&mut output, depth, b']');
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_item_start(
    key: *const Bytes,
    depth: usize,
    had_item: u8,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::new();
    item_start(&mut output, depth, had_item != 0);
    if let Some(key) = unsafe { key.as_ref() } {
        object_key(&mut output, unsafe { borrow(key.data, key.size) });
    }
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub extern "C" fn desktop_export_json_close(
    depth: usize,
    delimiter: u8,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::with_capacity(depth + 2);
    close(&mut output, depth, delimiter);
    write(context, output.as_ptr(), output.len());
}
