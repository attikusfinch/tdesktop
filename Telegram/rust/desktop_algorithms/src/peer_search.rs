/* Telegram Desktop Rust migration, GPL-3.0-or-later. api/api_peer_search.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

const MIN_SPONSORED_QUERY_LENGTH: usize = 4;
const TYPED_LIMIT: i32 = 50;

#[repr(i32)]
pub enum RequestAction {
    PublishCached,
    DropCallback,
    AwaitPending,
    RequestPeers,
    RequestBoth,
}

#[repr(C)]
pub struct RequestPlan {
    action: RequestAction,
    peer_limit: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_peer_search_plan(
    peers_ready: bool,
    sponsored_ready: bool,
    requested: bool,
    cache_only: bool,
    with_sponsored: bool,
    typed: bool,
    query_length: usize,
    default_limit: i32,
) -> RequestPlan {
    let action = if peers_ready && sponsored_ready {
        RequestAction::PublishCached
    } else if cache_only {
        RequestAction::DropCallback
    } else if requested {
        RequestAction::AwaitPending
    } else if with_sponsored && query_length >= MIN_SPONSORED_QUERY_LENGTH {
        RequestAction::RequestBoth
    } else {
        RequestAction::RequestPeers
    };
    RequestPlan {
        action,
        peer_limit: if typed { TYPED_LIMIT } else { default_limit },
    }
}
