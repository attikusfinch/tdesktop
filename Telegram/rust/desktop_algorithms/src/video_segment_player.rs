#[repr(C)]
pub struct Segment {
    from: i64,
    till: i64,
}

impl Segment {
    fn end(&self) -> i64 {
        if self.till > self.from {
            self.till
        } else {
            i64::MAX
        }
    }
}

#[repr(u8)]
pub enum PlaybackMode {
    Audio,
    Both,
    Video,
}

#[repr(u8)]
pub enum PositionAction {
    Hold,
    Repeat,
    Publish,
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_segment(from: i64, till: i64) -> Segment {
    let from = from.max(0);
    Segment {
        from,
        till: if till > from { till } else { 0 },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_held(paused: bool, seeking: bool) -> bool {
    paused || seeking
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_restart_outside(
    segment: Segment,
    position: i64,
    held: bool,
) -> bool {
    !held && (position < segment.from || position >= segment.end())
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_clamp(segment: Segment, position: i64) -> i64 {
    position.clamp(segment.from, segment.end())
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_use_sound(
    audio: bool,
    sound: bool,
    sound_failed: bool,
) -> bool {
    !audio && sound && !sound_failed
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_mode(
    audio: bool,
    sound: bool,
    sound_failed: bool,
) -> PlaybackMode {
    if audio {
        PlaybackMode::Audio
    } else if tdesktop_video_segment_player_use_sound(audio, sound, sound_failed) {
        PlaybackMode::Both
    } else {
        PlaybackMode::Video
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_change_sound(
    audio: bool,
    current: bool,
    requested: bool,
) -> bool {
    !audio && current != requested
}

#[no_mangle]
pub extern "C" fn tdesktop_video_segment_player_position(
    segment: Segment,
    position: i64,
    held: bool,
) -> PositionAction {
    if held {
        PositionAction::Hold
    } else if position >= segment.end() {
        PositionAction::Repeat
    } else {
        PositionAction::Publish
    }
}
