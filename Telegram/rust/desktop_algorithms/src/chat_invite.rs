/* Telegram Desktop Rust migration, GPL-3.0-or-later. api/api_chat_invite.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

#[repr(u8)]
pub enum Route {
    Confirm,
    Subscribe,
    Invalid,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_route(pricing: bool, refill: bool, form: bool) -> Route {
    if !pricing || refill {
        Route::Confirm
    } else if form {
        Route::Subscribe
    } else {
        Route::Invalid
    }
}

#[repr(u8)]
pub enum ChatRoute {
    Ignore,
    Open,
    ClearPeekAndOpen,
    SetPeekAndOpen,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_chat_route(already: bool, channel: bool) -> ChatRoute {
    match (already, channel) {
        (true, false) => ChatRoute::Open,
        (true, true) => ChatRoute::ClearPeekAndOpen,
        (false, true) => ChatRoute::SetPeekAndOpen,
        (false, false) => ChatRoute::Ignore,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_is_channel(channel: bool, megagroup: bool) -> bool {
    channel && !megagroup
}

#[repr(u8)]
pub enum Badge {
    None,
    Verified,
    Scam,
    Fake,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_badge(verified: bool, scam: bool, fake: bool) -> Badge {
    if verified {
        Badge::Verified
    } else if scam {
        Badge::Scam
    } else if fake {
        Badge::Fake
    } else {
        Badge::None
    }
}

#[repr(u8)]
pub enum Status {
    Private,
    InviteMembers,
    Subscribers,
    Members,
    Channel,
    Group,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_status(
    peek: bool,
    has_participants: bool,
    participants: i32,
    count: i32,
    channel: bool,
) -> Status {
    if peek {
        Status::Private
    } else if has_participants && participants < count {
        Status::InviteMembers
    } else {
        match (count > 0, channel) {
            (true, true) => Status::Subscribers,
            (true, false) => Status::Members,
            (false, true) => Status::Channel,
            (false, false) => Status::Group,
        }
    }
}

#[repr(u8)]
pub enum Button {
    Request,
    Channel,
    Group,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_button(request: bool, channel: bool) -> Button {
    if request {
        Button::Request
    } else if channel {
        Button::Channel
    } else {
        Button::Group
    }
}

#[repr(u8)]
pub enum ImportError {
    Limit,
    GroupRequest,
    ChannelRequest,
    NoRoom,
    BadLink,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_import_error(
    channels_limit: bool,
    request_sent: bool,
    users_limit: bool,
    broadcast: bool,
) -> ImportError {
    if channels_limit {
        ImportError::Limit
    } else if request_sent {
        if broadcast {
            ImportError::ChannelRequest
        } else {
            ImportError::GroupRequest
        }
    } else if users_limit {
        ImportError::NoRoom
    } else {
        ImportError::BadLink
    }
}

#[repr(u8)]
pub enum CheckError {
    Ignore,
    Flood,
    BadLink,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_check_error(flood: bool, code: i32) -> CheckError {
    if flood {
        CheckError::Flood
    } else if code == 400 {
        CheckError::BadLink
    } else {
        CheckError::Ignore
    }
}

#[repr(u8)]
pub enum JoinRoute {
    Updates,
    WebView,
    Invalid,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_join_route(ok: bool, web_view: bool) -> JoinRoute {
    if ok {
        JoinRoute::Updates
    } else if web_view {
        JoinRoute::WebView
    } else {
        JoinRoute::Invalid
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_open_guard(bot: bool, show: bool) -> bool {
    bot && show
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_invite_send_credits(success: bool, already: bool) -> bool {
    success || already
}
