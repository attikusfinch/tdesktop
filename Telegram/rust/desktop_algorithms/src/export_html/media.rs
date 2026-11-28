use std::ffi::{c_char, CStr};

const MODE_AUDIO: u32 = 1;
const MODE_FILE: u32 = 2;

#[repr(C)]
pub struct DocumentMediaInput {
    mode: u32,
    self_destructing: bool,
    has_id: bool,
    has_file: bool,
    has_name: bool,
    has_performer: bool,
    has_song_title: bool,
    sticker: bool,
    video_message: bool,
    voice_message: bool,
    animated: bool,
    video_file: bool,
    audio_file: bool,
}

#[repr(u32)]
enum Title {
    Fixed,
    Name,
    Song,
}

#[repr(u32)]
enum Status {
    Fixed,
    Duration,
    DurationAndSize,
    Size,
}

#[repr(C)]
pub struct DocumentMediaPlan {
    classes: *const c_char,
    fixed_title: *const c_char,
    fixed_status: *const c_char,
    title: Title,
    status: Status,
    use_file: bool,
    use_thumb: bool,
}

#[no_mangle]
pub extern "C" fn tg_export_html_plan_document_media(
    input: DocumentMediaInput,
) -> DocumentMediaPlan {
    let mut plan = DocumentMediaPlan {
        classes: c"".as_ptr(),
        fixed_title: c"".as_ptr(),
        fixed_status: c"".as_ptr(),
        title: Title::Fixed,
        status: Status::Fixed,
        use_file: true,
        use_thumb: false,
    };
    let duration_status = || {
        if input.has_file {
            Status::Duration
        } else {
            Status::DurationAndSize
        }
    };
    let audio = match input.mode {
        MODE_AUDIO => true,
        MODE_FILE => false,
        _ => {
            if input.self_destructing {
                plan.classes = c"media_video".as_ptr();
                plan.fixed_title = c"Self-destructing video".as_ptr();
                plan.fixed_status = if input.has_id {
                    c"Please view it on your mobile"
                } else {
                    c"Expired"
                }
                .as_ptr();
                plan.use_file = false;
                return plan;
            }
            if input.sticker {
                return plan;
            }
            if input.video_message || input.voice_message {
                let (classes, title) = if input.video_message {
                    (c"media_video", c"Video message")
                } else {
                    (c"media_voice_message", c"Voice message")
                };
                plan.classes = classes.as_ptr();
                plan.fixed_title = title.as_ptr();
                plan.status = duration_status();
                plan.use_thumb = input.video_message;
                return plan;
            }
            if input.animated || input.video_file {
                return plan;
            }
            input.audio_file
        }
    };
    if audio {
        plan.classes = c"media_audio_file".as_ptr();
        plan.fixed_title = c"Audio file".as_ptr();
        plan.status = duration_status();
    } else {
        plan.classes = c"media_file".as_ptr();
        plan.fixed_title = c"File".as_ptr();
        plan.status = Status::Size;
    }
    plan.title = if audio && input.has_performer && input.has_song_title {
        Title::Song
    } else if input.has_name {
        Title::Name
    } else {
        Title::Fixed
    };
    plan
}

#[repr(C)]
pub struct CallMediaInput {
    outgoing: bool,
    invitation: bool,
    active: bool,
    missed: bool,
    busy: bool,
    has_duration: bool,
}

#[repr(C)]
pub struct CallMediaPlan {
    classes: *const c_char,
    status: *const c_char,
    title_from_peer: bool,
    show_duration: bool,
}

#[no_mangle]
pub extern "C" fn tg_export_html_plan_call_media(input: CallMediaInput) -> CallMediaPlan {
    let status: &CStr = if input.invitation {
        c"Invitation"
    } else if input.active {
        c"Ongoing"
    } else if input.outgoing {
        if input.missed {
            c"Cancelled"
        } else {
            c"Outgoing"
        }
    } else if input.missed {
        c"Missed"
    } else if input.busy {
        c"Declined"
    } else {
        c"Incoming"
    };
    CallMediaPlan {
        classes: if input.has_duration {
            c"media_call success"
        } else {
            c"media_call"
        }
        .as_ptr(),
        status: status.as_ptr(),
        title_from_peer: input.outgoing,
        show_duration: input.has_duration,
    }
}
