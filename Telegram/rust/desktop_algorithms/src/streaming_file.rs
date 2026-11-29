/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::{c_char, CStr};

const UNKNOWN: i64 = i64::MIN;
const UNAVAILABLE: i64 = i64::MAX;
const MAX_DURATION: i64 = i32::MAX as i64;
const PACKET_LIMIT: usize = 1024;

#[repr(i32)]
pub enum SeekBase {
    Start,
    Current,
    End,
    Invalid,
}

#[no_mangle]
pub extern "C" fn tg_streaming_file_byte_seek(
    base: SeekBase,
    current: i64,
    size: i64,
    offset: i64,
    failed: bool,
) -> i64 {
    let origin = match base {
        SeekBase::Start => 0,
        SeekBase::Current => current,
        SeekBase::End => size,
        SeekBase::Invalid => return -1,
    };
    origin
        .checked_add(offset)
        .filter(|&target| !failed && (0..=size).contains(&target))
        .unwrap_or(-1)
}

#[no_mangle]
pub extern "C" fn tg_streaming_file_accept_video(attached_picture: bool) -> bool {
    !attached_picture
}

#[repr(i32)]
pub enum DurationSource {
    Override,
    Stream,
    Unknown,
    Format,
}

// The format name, when present, is NUL-terminated and owned by FFmpeg.
#[no_mangle]
pub unsafe extern "C" fn tg_streaming_file_duration_source(
    override_value: i64,
    has_stream_duration: bool,
    check_webm: bool,
    vp9: bool,
    format_name: *const c_char,
) -> DurationSource {
    if override_value != 0 {
        DurationSource::Override
    } else if has_stream_duration {
        DurationSource::Stream
    } else if check_webm
        && vp9
        && !format_name.is_null()
        && unsafe { CStr::from_ptr(format_name) }
            .to_bytes()
            .split(|&byte| byte == b',')
            .any(|name| name == b"webm")
    {
        DurationSource::Unknown
    } else {
        DurationSource::Format
    }
}

#[repr(C)]
pub struct Duration {
    value: i64,
    keep_codec: bool,
}

#[no_mangle]
pub extern "C" fn tg_streaming_file_duration(duration: i64) -> Duration {
    let (value, keep_codec) = if duration == UNKNOWN {
        (UNAVAILABLE, true)
    } else if duration <= 0 {
        (duration, false)
    } else if duration >= MAX_DURATION {
        (0, false)
    } else {
        (duration + 1, true)
    };
    Duration { value, keep_codec }
}

#[repr(i32)]
#[derive(Clone, Copy)]
pub enum SeekTrack {
    None,
    Video,
    Audio,
}

#[repr(C)]
pub struct StartPlan {
    position: i64,
    video_capacity: usize,
    audio_capacity: usize,
    seek_track: SeekTrack,
}

#[no_mangle]
pub extern "C" fn tg_streaming_file_start(
    seekable: bool,
    position: i64,
    has_video: bool,
    video_duration: i64,
    has_audio: bool,
    audio_duration: i64,
) -> StartPlan {
    let (track, duration) = if has_video {
        (SeekTrack::Video, video_duration)
    } else if has_audio {
        (SeekTrack::Audio, audio_duration)
    } else {
        (SeekTrack::None, UNAVAILABLE)
    };
    let (seek_track, position) = if seekable && position != 0 && duration != UNAVAILABLE {
        (track, position.clamp(0, duration - 1))
    } else {
        (SeekTrack::None, 0)
    };
    StartPlan {
        position,
        video_capacity: if has_video { PACKET_LIMIT } else { 0 },
        audio_capacity: if has_audio { PACKET_LIMIT } else { 0 },
        seek_track,
    }
}

#[repr(i32)]
pub enum PacketAction {
    Drop,
    Queue,
    Flush,
}

#[repr(C)]
pub struct PacketRoute {
    limit: usize,
    action: PacketAction,
}

#[no_mangle]
pub extern "C" fn tg_streaming_file_route(found: bool, queued: usize) -> PacketRoute {
    let action = if !found {
        PacketAction::Drop
    } else if queued == PACKET_LIMIT - 1 {
        PacketAction::Flush
    } else {
        PacketAction::Queue
    };
    PacketRoute {
        limit: PACKET_LIMIT,
        action,
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_file_wait(more: bool, allowed: bool) -> bool {
    !more && allowed
}

#[no_mangle]
pub extern "C" fn tg_streaming_file_stop_at_end(more: bool) -> bool {
    !more
}
