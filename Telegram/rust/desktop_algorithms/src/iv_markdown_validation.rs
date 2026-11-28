use std::collections::{HashMap, HashSet};
use std::ffi::c_void;
use std::{slice, str};

#[repr(i32)]
pub enum SourceError {
    None,
    TooLarge,
    UnsupportedBom,
    Binary,
    InvalidUtf8,
}

type SourceOutput = unsafe extern "C" fn(*mut c_void, usize, *const i32, usize);

// Output line starts are borrowed for the duration of the callback.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_markdown_validate(
    bytes: *const u8,
    size: usize,
    max_size: usize,
    context: *mut c_void,
    output: SourceOutput,
) -> SourceError {
    if size > max_size || size > i32::MAX as usize {
        return SourceError::TooLarge;
    }
    let bytes = unsafe { borrowed_slice(bytes, size) };
    // The UTF-16 LE prefix also matches the UTF-32 LE BOM.
    if bytes.starts_with(b"\xFE\xFF")
        || bytes.starts_with(b"\xFF\xFE")
        || bytes.starts_with(b"\x00\x00\xFE\xFF")
    {
        return SourceError::UnsupportedBom;
    }
    let normalized = bytes.strip_prefix(b"\xEF\xBB\xBF").unwrap_or(bytes);
    let mut controls = 0;
    let mut line_starts = vec![0];
    for (index, &byte) in normalized.iter().enumerate() {
        match byte {
            0 => return SourceError::Binary,
            b'\n' => line_starts.push((index + 1) as i32),
            b'\r' | b'\t' => (),
            1..=0x1F | 0x7F => controls += 1,
            _ => (),
        }
    }
    if controls > normalized.len() / 10 {
        return SourceError::Binary;
    }
    if str::from_utf8(normalized).is_err() {
        return SourceError::InvalidUtf8;
    }
    unsafe {
        output(
            context,
            bytes.len() - normalized.len(),
            line_starts.as_ptr(),
            line_starts.len(),
        );
    }
    SourceError::None
}

unsafe fn borrowed_slice<'a, T>(ptr: *const T, len: usize) -> &'a [T] {
    if len == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(ptr, len) }
    }
}

#[derive(Clone, Copy, PartialEq, Eq)]
#[repr(i32)]
pub enum SemanticKind {
    Heading,
    Definition,
    Reference,
    Fragment,
    ExistingAnchor,
}

#[repr(C)]
pub struct SemanticInput {
    key: *const u16,
    key_size: usize,
    kind: SemanticKind,
}

#[repr(i32)]
pub enum SemanticAction {
    Heading,
    DuplicateHeading,
    Definition,
    DuplicateDefinition,
    MissingDefinitionLabel,
    Reference,
    MissingReferenceLabel,
    UnresolvedReference,
    UnresolvedFragment,
}

type SemanticOutput = unsafe extern "C" fn(*mut c_void, usize, SemanticAction, i32);

// Inputs remain immutable through every callback. Each category is visited
// in preorder to preserve the sequence of diagnostics.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_markdown_finalize_semantics(
    entries: *const SemanticInput,
    count: usize,
    context: *mut c_void,
    output: SemanticOutput,
) {
    use SemanticAction as Action;
    use SemanticKind as Kind;

    let entries = unsafe { borrowed_slice(entries, count) };
    let keys: Vec<_> = entries
        .iter()
        .map(|entry| unsafe { borrowed_slice(entry.key, entry.key_size) })
        .collect();
    let emit = |index, action, value| unsafe { output(context, index, action, value) };
    let mut headings = HashMap::new();
    let mut definitions = HashMap::new();
    let mut anchors = HashSet::new();

    for (index, &key) in keys.iter().enumerate() {
        if entries[index].kind == Kind::ExistingAnchor {
            anchors.insert(key.to_vec());
        }
        if entries[index].kind != Kind::Heading {
            continue;
        }
        let count = headings.entry(key).or_insert(0);
        *count += 1;
        let mut anchor = key.to_vec();
        let action = if *count == 1 {
            Action::Heading
        } else {
            anchor.extend(format!("-{count}").encode_utf16());
            Action::DuplicateHeading
        };
        anchors.insert(anchor);
        emit(index, action, *count);
    }
    for (index, &key) in keys.iter().enumerate() {
        if entries[index].kind != Kind::Definition {
            continue;
        }
        if key.is_empty() {
            emit(index, Action::MissingDefinitionLabel, 0);
        } else if let Some(&ordinal) = definitions.get(key) {
            emit(index, Action::DuplicateDefinition, ordinal);
        } else {
            let ordinal = definitions.len() as i32 + 1;
            definitions.insert(key, ordinal);
            anchors.insert(format!("fn-{ordinal}").encode_utf16().collect());
            emit(index, Action::Definition, ordinal);
        }
    }
    for (index, &key) in keys.iter().enumerate() {
        if entries[index].kind != Kind::Reference {
            continue;
        }
        if key.is_empty() {
            emit(index, Action::MissingReferenceLabel, 0);
        } else if let Some(&ordinal) = definitions.get(key) {
            emit(index, Action::Reference, ordinal);
        } else {
            emit(index, Action::UnresolvedReference, 0);
        }
    }
    for (index, &key) in keys.iter().enumerate() {
        if entries[index].kind == Kind::Fragment && (key.is_empty() || !anchors.contains(key)) {
            emit(index, Action::UnresolvedFragment, 0);
        }
    }
}
