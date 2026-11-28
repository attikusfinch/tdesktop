use super::{append_string, borrow, close, item_start, object_key, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct OtherDataToken {
    key: Bytes,
    value: Bytes,
    kind: u8,
}

#[repr(C)]
pub struct OtherDataState {
    depth: usize,
    started: u8,
    had_item: u8,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_other_data_batch(
    tokens: *const OtherDataToken,
    count: usize,
    state: *mut OtherDataState,
    write: Write,
    context: *mut c_void,
) {
    let state = unsafe { &mut *state };
    let mut output = Vec::new();
    for token in unsafe { borrow(tokens, count) } {
        if matches!(token.kind, b'}' | b']') {
            state.depth -= 1;
            close(&mut output, state.depth, token.kind);
            state.had_item = 1;
            continue;
        }
        if state.started != 0 {
            item_start(&mut output, state.depth, state.had_item != 0);
            if !token.key.data.is_null() {
                object_key(&mut output, unsafe {
                    borrow(token.key.data, token.key.size)
                });
            }
        }
        state.started = 1;
        state.had_item = 1;
        match token.kind {
            b'{' | b'[' => {
                output.push(token.kind);
                state.depth += 1;
                state.had_item = 0;
            }
            b'"' => append_string(&mut output, unsafe {
                borrow(token.value.data, token.value.size)
            }),
            b'r' => output.extend_from_slice(unsafe { borrow(token.value.data, token.value.size) }),
            _ => unreachable!(),
        }
    }
    write(context, output.as_ptr(), output.len());
}
