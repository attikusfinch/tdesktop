#[repr(u8)]
pub enum DownloadEvent {
    Start,
    Progress,
    Fail,
    Done,
    Cancel,
}

#[repr(u8)]
pub enum DownloadEffect {
    Wait,
    Update,
    Fail,
    Remove,
}

#[repr(C)]
pub struct DownloadTransition {
    effect: DownloadEffect,
    loading: bool,
    failed: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_download_transition(
    event: DownloadEvent,
    total: i64,
    ready: i64,
) -> DownloadTransition {
    use DownloadEffect as Effect;
    use DownloadEvent as Event;

    let (effect, loading, failed) = match event {
        Event::Start => (Effect::Update, true, false),
        Event::Progress if total < 0 || ready > total => (Effect::Fail, false, true),
        Event::Progress if ready == total => (Effect::Wait, true, false),
        Event::Progress => (Effect::Update, true, false),
        Event::Cancel => (Effect::Remove, false, true),
        Event::Fail => (Effect::Update, false, true),
        Event::Done if total <= 0 => (Effect::Fail, false, true),
        Event::Done => (Effect::Update, false, false),
    };
    DownloadTransition {
        effect,
        loading,
        failed,
    }
}

#[repr(u8)]
pub enum DownloadAction {
    Ignore,
    Open,
    Retry,
    Cancel,
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_download_action(action: i32) -> DownloadAction {
    match action {
        0 => DownloadAction::Open,
        1 => DownloadAction::Retry,
        2 => DownloadAction::Cancel,
        _ => DownloadAction::Ignore,
    }
}
