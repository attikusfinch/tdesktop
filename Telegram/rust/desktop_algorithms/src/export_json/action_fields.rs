use std::borrow::Cow;
use std::ffi::c_void;

use super::{Bytes, Field};

pub(super) type WriteFields = extern "C" fn(*mut c_void, *const Field, usize);
pub(super) type ActionField<'a> = (&'static [u8], Cow<'a, [u8]>);

fn borrowed(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

pub(super) fn write_fields(fields: &[ActionField<'_>], write: WriteFields, context: *mut c_void) {
    let fields: Vec<_> = fields
        .iter()
        .map(|(key, value)| Field {
            key: borrowed(key),
            value: borrowed(value),
        })
        .collect();
    write(context, fields.as_ptr(), fields.len());
}

pub(super) fn raw(value: &[u8]) -> Cow<'_, [u8]> {
    Cow::Borrowed(value)
}

pub(super) fn boolean(value: u8) -> Cow<'static, [u8]> {
    raw(if value != 0 { b"true" } else { b"false" })
}

pub(super) fn number(value: impl ToString) -> Cow<'static, [u8]> {
    Cow::Owned(value.to_string().into_bytes())
}
