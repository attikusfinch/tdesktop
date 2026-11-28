use super::{
    append_container, append_object, append_string, borrow, close, item_start, object_key,
};
use super::{Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct Reaction {
    kind: Bytes,
    value_key: Bytes,
    value: Bytes,
    recent_count: usize,
    count: u32,
}

#[repr(C)]
pub struct RecentReaction {
    from: Bytes,
    from_id: Bytes,
    date: Bytes,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_reactions(
    reactions: *const Reaction,
    reaction_count: usize,
    recents: *const RecentReaction,
    recent_count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let reactions = unsafe { borrow(reactions, reaction_count) };
    let mut recents = unsafe { borrow(recents, recent_count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", reactions, |output, reaction| {
        let (recent, rest) = recents.split_at(reaction.recent_count);
        recents = rest;
        let kind = unsafe { borrow(reaction.kind.data, reaction.kind.size) };
        let key = unsafe { borrow(reaction.value_key.data, reaction.value_key.size) };
        let value = unsafe { borrow(reaction.value.data, reaction.value.size) };
        output.push(b'{');
        item_start(output, depth + 2, false);
        object_key(output, b"type");
        append_string(output, kind);
        item_start(output, depth + 2, true);
        object_key(output, b"count");
        output.extend_from_slice(reaction.count.to_string().as_bytes());
        if !key.is_empty() {
            item_start(output, depth + 2, true);
            object_key(output, key);
            append_string(output, value);
        }
        if !recent.is_empty() {
            item_start(output, depth + 2, true);
            object_key(output, b"recent");
            append_container(output, depth + 2, *b"[]", recent, |output, entry| {
                let fields: [(&[u8], Value<'_>); 3] = [
                    (
                        b"from",
                        Value::Raw(unsafe { borrow(entry.from.data, entry.from.size) }),
                    ),
                    (
                        b"from_id",
                        Value::Raw(unsafe { borrow(entry.from_id.data, entry.from_id.size) }),
                    ),
                    (
                        b"date",
                        Value::Raw(unsafe { borrow(entry.date.data, entry.date.size) }),
                    ),
                ];
                append_object(output, depth + 3, fields);
            });
        }
        close(output, depth + 1, b'}');
    });
    write(context, output.as_ptr(), output.len());
}
