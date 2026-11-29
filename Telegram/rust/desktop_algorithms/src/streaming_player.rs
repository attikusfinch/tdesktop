/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const UNKNOWN: i64 = i64::MIN;
const UNAVAILABLE: i64 = i64::MAX;
const BUFFER_MS: i64 = 3_000;
const LOCAL_PRELOAD_MS: i64 = 5_000;
const REMOTE_PRELOAD_MS: i64 = 32_000;

#[repr(i32)]
#[derive(Clone, Copy, PartialEq)]
pub enum Stage {
    Uninitialized,
    Initializing,
    Ready,
    Started,
}

#[repr(i32)]
pub enum Status {
    Stopped,
    Initializing,
    Playing,
    Paused,
    Finished,
    Failed,
}

#[repr(i32)]
pub enum PauseAction {
    None,
    Start,
    Apply,
}

#[repr(i32)]
pub enum ReadyAction {
    Wait,
    Fail,
    Publish,
}

#[repr(i32)]
pub enum ReadAction {
    Stop,
    Continue,
    Loop,
    Invalid,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Lifecycle {
    stage: Stage,
    user_paused: bool,
    buffering: bool,
    paused: bool,
    audio_finished: bool,
    video_finished: bool,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Track {
    position: i64,
    received: i64,
    duration: i64,
}

impl Track {
    fn full(self) -> bool {
        self.duration != UNKNOWN && self.received == self.duration
    }

    fn enough(self, amount: i64, looping: bool) -> bool {
        (!looping && self.full())
            || (self.position != UNKNOWN
                && self.position + amount.min(self.duration) <= self.received)
    }

    fn received_for(self, duration: i64) -> i64 {
        if self.duration > 0 && self.received == self.duration {
            self.received.max(duration)
        } else {
            self.received
        }
    }
}

#[repr(C)]
pub struct Buffer {
    audio: Track,
    video: Track,
    has_audio: bool,
    has_video: bool,
    looping: bool,
    remote: bool,
}

impl Buffer {
    fn enough(&self, amount: i64) -> bool {
        (!self.has_audio || self.audio.enough(amount, self.looping))
            && (!self.has_video || self.video.enough(amount, self.looping))
    }

    fn at_end(&self) -> bool {
        !self.looping
            && (!self.has_audio || self.audio.full())
            && (!self.has_video || self.video.full())
    }

    fn preload(&self) -> i64 {
        if self.remote {
            REMOTE_PRELOAD_MS
        } else {
            LOCAL_PRELOAD_MS
        }
    }
}

#[repr(C)]
pub struct Receive {
    received: i64,
    publish: bool,
}

#[repr(C)]
pub struct Seek {
    previous: i64,
    position: i64,
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_status(
    state: Lifecycle,
    audio: bool,
    video: bool,
    failed: bool,
) -> Status {
    match state.stage {
        Stage::Started if (!audio || state.audio_finished) && (!video || state.video_finished) => {
            Status::Finished
        }
        _ if failed => Status::Failed,
        Stage::Uninitialized => Status::Stopped,
        _ if state.user_paused => Status::Paused,
        Stage::Started => Status::Playing,
        _ => Status::Initializing,
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_pause(state: &mut Lifecycle) -> PauseAction {
    let paused = state.user_paused || state.buffering;
    if state.paused == paused {
        return PauseAction::None;
    }
    state.paused = paused;
    match state.stage {
        Stage::Ready if !paused => PauseAction::Start,
        Stage::Started => PauseAction::Apply,
        _ => PauseAction::None,
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_ready(
    buffer: Buffer,
    require_audio: bool,
    require_video: bool,
) -> ReadyAction {
    if (buffer.has_audio && buffer.audio.duration == UNKNOWN)
        || (buffer.has_video && buffer.video.duration == UNKNOWN)
    {
        ReadyAction::Wait
    } else if (!buffer.has_audio && !buffer.has_video)
        || (require_audio && !buffer.has_audio)
        || (require_video && !buffer.has_video)
    {
        ReadyAction::Fail
    } else {
        ReadyAction::Publish
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_complete(
    state: &mut Lifecycle,
    audio_event: bool,
    other_present: bool,
) -> bool {
    let other_finished = if audio_event {
        state.audio_finished = true;
        state.video_finished
    } else {
        state.video_finished = true;
        state.audio_finished
    };
    !other_present || other_finished
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_buffer(buffer: Buffer) -> bool {
    buffer.enough(BUFFER_MS)
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_hold_reading(buffer: Buffer) -> bool {
    buffer.enough(buffer.preload()) && !buffer.at_end()
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_receive(track: Track, position: i64) -> Receive {
    let known = track.duration != UNKNOWN;
    let publish = known && track.received < position;
    Receive {
        received: if !known || publish {
            position
        } else {
            track.received
        },
        publish,
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_merge(current: Track, incoming: Track) -> i64 {
    if current.received == UNKNOWN {
        incoming.received
    } else {
        incoming
            .received
            .max(current.received)
            .clamp(incoming.position, incoming.duration)
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_received(
    audio: Track,
    video: Track,
    duration: i64,
    previous: i64,
    looping: bool,
) -> i64 {
    let previous = previous.max(0);
    let received = audio
        .received_for(duration)
        .max(previous)
        .min(video.received_for(duration).max(previous));
    tg_streaming_player_position(received, duration, looping && received >= 0 && duration > 1)
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_position(position: i64, duration: i64, looping: bool) -> i64 {
    if looping {
        position % duration
    } else {
        position
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_preloaded(
    received: i64,
    previous: i64,
    duration: i64,
    looping: bool,
) -> i64 {
    tg_streaming_player_position(received.max(previous), duration, looping)
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_seek(
    position: i64,
    old_position: i64,
    received: i64,
    same_mode: bool,
    seekable: bool,
) -> Seek {
    Seek {
        previous: if same_mode && position >= old_position && position < received {
            received
        } else {
            UNKNOWN
        },
        position: if seekable { position } else { 0 },
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_player_read(
    looping: bool,
    eof: bool,
    paused: bool,
    duration: i64,
) -> ReadAction {
    if looping && eof {
        if duration == UNAVAILABLE {
            ReadAction::Invalid
        } else {
            ReadAction::Loop
        }
    } else if !eof && !paused {
        ReadAction::Continue
    } else {
        ReadAction::Stop
    }
}
