use crate::editor_scene_draft::tdesktop_editor_scene_draft_video_source;

#[repr(u8)]
pub enum State {
    Idle,
    Streaming,
    Waiting,
    Reading,
    Settled,
}

#[repr(u8)]
pub enum LoadAction {
    ReadLocal,
    WaitForDocument,
    Stream,
}

#[repr(u8)]
pub enum ReadAction {
    Fail,
    Publish,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_video_eligible(
    video: bool,
    size: i64,
    limit: i64,
) -> bool {
    video && size > 0 && size <= limit
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_video_state(
    has_loader: bool,
    waiting: bool,
    reading: bool,
    has_source: bool,
    failed: bool,
) -> State {
    if has_loader {
        State::Streaming
    } else if waiting {
        State::Waiting
    } else if reading {
        State::Reading
    } else if has_source || failed {
        State::Settled
    } else {
        State::Idle
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_video_load(
    loaded: bool,
    document_loading: bool,
) -> LoadAction {
    if loaded {
        LoadAction::ReadLocal
    } else if document_loading {
        LoadAction::WaitForDocument
    } else {
        LoadAction::Stream
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_video_read_finished(
    has_path: bool,
    has_content: bool,
) -> ReadAction {
    if tdesktop_editor_scene_draft_video_source(has_path, has_content) {
        ReadAction::Publish
    } else {
        ReadAction::Fail
    }
}
