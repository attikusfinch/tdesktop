use super::{Bytes, Write};
use std::ffi::c_void;

#[repr(u8)]
pub enum AdminAction {
    DisableSharing,
    EnableSharing,
    RequestSharing,
    NewCreatorPending,
    ChangeCreator,
    ManagedBotCreated,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_admin_action(
    action: AdminAction,
    from: Bytes,
    peer: Bytes,
    context: *mut c_void,
    write: Write,
) {
    let from = unsafe { from.read() };
    let peer = unsafe { peer.read() };
    let emit = |parts: &[&[u8]]| {
        let text = parts.concat();
        unsafe { write(context, text.as_ptr(), text.len()) };
    };
    match action {
        AdminAction::DisableSharing => emit(&[from, b" disabled sharing in this chat"]),
        AdminAction::EnableSharing => emit(&[from, b" enabled sharing in this chat"]),
        AdminAction::RequestSharing => emit(&[from, b" requested to enable sharing in this chat"]),
        AdminAction::NewCreatorPending => emit(&[
            peer,
            b" will become the new main admin in 7 days if ",
            from,
            b" does not return",
        ]),
        AdminAction::ChangeCreator => {
            emit(&[from, b" made ", peer, b" the new main admin of the group"])
        }
        AdminAction::ManagedBotCreated => emit(&[from, b" created a bot ", peer]),
    }
}
