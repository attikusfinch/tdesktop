use super::{append_container, append_object, borrow, Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct PollAnswer {
    text: Bytes,
    voters: i32,
    chosen: u8,
}

#[repr(C)]
pub struct TodoItem {
    text: Bytes,
    id: i32,
}

fn raw(bytes: &Bytes) -> Value<'_> {
    Value::Raw(unsafe { borrow(bytes.data, bytes.size) })
}

fn boolean(value: u8) -> Value<'static> {
    Value::Raw(if value == 0 { b"false" } else { b"true" })
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_poll(
    question: Bytes,
    closed: u8,
    total_voters: i32,
    answers: *const PollAnswer,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let answers = unsafe { borrow(answers, count) };
    let mut answers_json = Vec::new();
    append_container(
        &mut answers_json,
        depth + 1,
        *b"[]",
        answers,
        |output, answer| {
            append_object(
                output,
                depth + 2,
                [
                    (&b"text"[..], raw(&answer.text)),
                    (b"voters", Value::Raw(answer.voters.to_string().as_bytes())),
                    (b"chosen", boolean(answer.chosen)),
                ],
            );
        },
    );

    let mut output = Vec::new();
    append_object(
        &mut output,
        depth,
        [
            (&b"question"[..], raw(&question)),
            (b"closed", boolean(closed)),
            (
                b"total_voters",
                Value::Raw(total_voters.to_string().as_bytes()),
            ),
            (b"answers", Value::Raw(&answers_json)),
        ],
    );
    write(context, output.as_ptr(), output.len());
}

fn append_todo_items(output: &mut Vec<u8>, depth: usize, items: &[TodoItem]) {
    append_container(output, depth, *b"[]", items, |output, item| {
        append_object(
            output,
            depth + 1,
            [
                (&b"text"[..], raw(&item.text)),
                (b"id", Value::Raw(item.id.to_string().as_bytes())),
            ],
        );
    });
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_todo_list(
    title: Bytes,
    others_can_append: u8,
    others_can_complete: u8,
    items: *const TodoItem,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let items = unsafe { borrow(items, count) };
    let mut items_json = Vec::new();
    append_todo_items(&mut items_json, depth + 1, items);

    let mut output = Vec::new();
    append_object(
        &mut output,
        depth,
        [
            (&b"title"[..], raw(&title)),
            (b"others_can_append", boolean(others_can_append)),
            (b"others_can_complete", boolean(others_can_complete)),
            (b"answers", Value::Raw(&items_json)),
        ],
    );
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_todo_items(
    items: *const TodoItem,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::new();
    append_todo_items(&mut output, depth, unsafe { borrow(items, count) });
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_todo_completion_ids(
    ids: *const i32,
    count: usize,
    write: Write,
    context: *mut c_void,
) {
    let mut output = vec![b'['];
    for (index, id) in unsafe { borrow(ids, count) }.iter().enumerate() {
        if index != 0 {
            output.push(b',');
        }
        output.extend_from_slice(id.to_string().as_bytes());
    }
    output.push(b']');
    write(context, output.as_ptr(), output.len());
}
