use super::{append_escaped, borrowed, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct TodoCompletionsInput {
    from: Bytes,
    reply: Bytes,
    completed: *const i32,
    completed_count: usize,
    incompleted: *const i32,
    incompleted_count: usize,
}

#[repr(C)]
pub struct TodoAppendTasksInput {
    from: Bytes,
    tasks: *const Bytes,
    count: usize,
}

#[repr(C)]
pub struct PollAnswerActionInput {
    from: Bytes,
    option: Bytes,
    added: bool,
}

fn append_ids(output: &mut Vec<u8>, ids: &[i32]) {
    for (index, id) in ids.iter().enumerate() {
        if index != 0 {
            output.extend_from_slice(if index + 1 == ids.len() {
                b" and "
            } else {
                b", "
            });
        }
        output.extend_from_slice(id.to_string().as_bytes());
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_todo_completions(
    input: &TodoCompletionsInput,
    context: *mut c_void,
    write: Write,
) {
    let completed = unsafe { borrowed(input.completed, input.completed_count) };
    let incompleted = unsafe { borrowed(input.incompleted, input.incompleted_count) };
    let mut output = unsafe { input.from.read() }.to_vec();
    output.extend_from_slice(b" marked ");
    match (completed.is_empty(), incompleted.is_empty()) {
        (true, false) => {
            append_ids(&mut output, incompleted);
            output.extend_from_slice(b" as not done yet in ");
        }
        (false, true) => {
            append_ids(&mut output, completed);
            output.extend_from_slice(b" as done in ");
        }
        _ => {
            append_ids(&mut output, completed);
            output.extend_from_slice(b" as done and ");
            append_ids(&mut output, incompleted);
            output.extend_from_slice(b" as not done yet in ");
        }
    }
    output.extend_from_slice(unsafe { input.reply.read() });
    output.push(b'.');
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_todo_append_tasks(
    input: &TodoAppendTasksInput,
    context: *mut c_void,
    write: Write,
) {
    let tasks = unsafe { borrowed(input.tasks, input.count) };
    let mut output = unsafe { input.from.read() }.to_vec();
    output.extend_from_slice(b" added tasks: ");
    for (index, task) in tasks.iter().enumerate() {
        if index != 0 {
            output.extend_from_slice(b", ");
        }
        output.extend_from_slice(b"&quot;");
        output.extend_from_slice(unsafe { task.read() });
        output.extend_from_slice(b"&quot;");
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_poll_answer_action(
    input: &PollAnswerActionInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = unsafe { input.from.read() }.to_vec();
    output.extend_from_slice(if input.added {
        b" added &quot;"
    } else {
        b" removed &quot;"
    });
    append_escaped(&mut output, unsafe { input.option.read() });
    output.extend_from_slice(if input.added {
        b"&quot; to the poll."
    } else {
        b"&quot; from the poll."
    });
    unsafe { write(context, output.as_ptr(), output.len()) };
}
