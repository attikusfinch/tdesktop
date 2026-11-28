/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_void;

#[repr(u8)]
pub enum Result {
    Created,
    Edited,
    Deleted,
    Loaded,
    LoadFailed,
}

#[repr(u8)]
pub enum Effect {
    Match,
    Find,
    Apply,
    Publish,
    Changed,
    Missing,
    Done,
    Failed,
}

type ApplyEffect = extern "C" fn(*mut c_void, Effect) -> bool;

#[no_mangle]
pub extern "C" fn td_business_chat_links_apply(
    result: Result,
    context: *mut c_void,
    apply: ApplyEffect,
) {
    use Effect::*;

    let apply = |effect| apply(context, effect);
    match result {
        Result::Edited if !apply(Match) => {
            apply(Changed);
            apply(Failed);
        }
        Result::Edited if !apply(Find) => {
            apply(Missing);
            apply(Failed);
        }
        Result::Deleted if !apply(Find) => {
            apply(Missing);
            apply(Done);
        }
        Result::Created | Result::Edited | Result::Deleted => {
            apply(Apply);
            apply(Publish);
            apply(Done);
        }
        Result::Loaded | Result::LoadFailed => {
            apply(Apply);
            apply(Publish);
        }
    }
}
