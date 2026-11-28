// Private ABI shared with compose_stash_bridge.h.
use std::ffi::c_void;

type StepCallback = extern "C-unwind" fn(*mut c_void, u8) -> u8;

#[no_mangle]
pub extern "C-unwind" fn desktop_compose_stash_run(
    flow: u8,
    context: *mut c_void,
    step: StepCallback,
) -> u8 {
    let ask = |operation| step(context, operation) != 0;
    u8::from(match flow {
        1 => {
            const HISTORY: u8 = 1;
            const ALLOWED: u8 = 2;
            const CAN_SEND_TEXTS: u8 = 3;
            const HAS_TEXT: u8 = 4;
            const HAS_FILES: u8 = 5;
            const FILES_ALLOWED: u8 = 6;
            ask(HISTORY)
                && ask(ALLOWED)
                && (ask(CAN_SEND_TEXTS) || !ask(HAS_TEXT))
                && (!ask(HAS_FILES) || ask(FILES_ALLOWED))
        }
        2 => {
            const APPLICABLE: u8 = 1;
            const HAS_FILES: u8 = 2;
            const SHOW_FILES_ERROR: u8 = 3;
            if ask(APPLICABLE) {
                return 1;
            }
            if ask(HAS_FILES) {
                ask(SHOW_FILES_ERROR);
            }
            false
        }
        3 => {
            const ALLOWED: u8 = 1;
            const HAS_CONTENT: u8 = 2;
            const HAS_STASH: u8 = 3;
            ask(ALLOWED) && (ask(HAS_CONTENT) || ask(HAS_STASH))
        }
        4 => {
            const KEY: u8 = 1;
            const ALLOWED: u8 = 2;
            const HAS_STASH: u8 = 3;
            const CHECK_APPLICABLE: u8 = 4;
            const HAS_CONTENT: u8 = 5;
            const TAKE_STASH: u8 = 6;
            const TAKE_COMPOSER: u8 = 7;
            const STORE_COMPOSER: u8 = 8;
            const HAS_TAKEN: u8 = 9;
            const APPLY_TAKEN: u8 = 10;
            const UPDATE_BUTTON: u8 = 11;
            if !ask(KEY) || !ask(ALLOWED) {
                return 0;
            }
            let can_exchange = if ask(HAS_STASH) {
                ask(CHECK_APPLICABLE)
            } else {
                ask(HAS_CONTENT)
            };
            if !can_exchange {
                return 0;
            }
            ask(TAKE_STASH);
            if ask(TAKE_COMPOSER) {
                ask(STORE_COMPOSER);
            }
            if ask(HAS_TAKEN) {
                ask(APPLY_TAKEN);
            }
            ask(UPDATE_BUTTON);
            true
        }
        5 => {
            const APPLY_TEXT: u8 = 1;
            const HAS_FILES: u8 = 2;
            const OPEN_FILES: u8 = 3;
            const KEEP_FILES: u8 = 4;
            ask(APPLY_TEXT);
            if ask(HAS_FILES) && !ask(OPEN_FILES) {
                ask(KEEP_FILES);
            }
            true
        }
        6 => {
            const KEY: u8 = 1;
            const HAS_STASH: u8 = 2;
            const REPLACE_FILES: u8 = 3;
            const CREATE_FILE_STASH: u8 = 4;
            if ask(KEY) {
                if ask(HAS_STASH) {
                    ask(REPLACE_FILES);
                } else {
                    ask(CREATE_FILE_STASH);
                }
            }
            true
        }
        7 => {
            const KEY: u8 = 1;
            const HAS_STASH: u8 = 2;
            const ALLOWED: u8 = 3;
            const CHECK_APPLICABLE: u8 = 4;
            const TAKE_COMPOSER: u8 = 5;
            const TAKE_STASH: u8 = 6;
            const RESET_BOX: u8 = 7;
            const APPLY_TAKEN: u8 = 8;
            const HAS_BOX: u8 = 9;
            const SEND_BOX: u8 = 10;
            const SEND_COMPOSER: u8 = 11;
            const TAKE_UNSENT: u8 = 12;
            const RECOVER_FILES: u8 = 13;
            const STORE_UNSENT: u8 = 14;
            const RESTORE_COMPOSER: u8 = 15;
            const UPDATE_BUTTON: u8 = 16;
            if !ask(KEY) || !ask(HAS_STASH) || !ask(ALLOWED) || !ask(CHECK_APPLICABLE) {
                return 0;
            }
            let kept = ask(TAKE_COMPOSER);
            ask(TAKE_STASH);
            ask(RESET_BOX);
            ask(APPLY_TAKEN);
            if ask(HAS_BOX) {
                ask(SEND_BOX);
            } else {
                ask(SEND_COMPOSER);
            }
            if kept {
                if ask(TAKE_UNSENT) {
                    if ask(HAS_STASH) {
                        ask(RECOVER_FILES);
                    }
                    ask(STORE_UNSENT);
                }
                ask(RESTORE_COMPOSER);
            }
            ask(UPDATE_BUTTON);
            true
        }
        8 => {
            const ALLOWED: u8 = 1;
            const HAS_STASH: u8 = 2;
            const APPLICABLE: u8 = 3;
            ask(ALLOWED) && (!ask(HAS_STASH) || ask(APPLICABLE))
        }
        9 => {
            const KEY: u8 = 1;
            const TAKE_STASH: u8 = 2;
            const MAKE_DRAFT: u8 = 3;
            const READ_FORWARD: u8 = 4;
            const CLEAR_FORWARD: u8 = 5;
            const CLEAR_COMPOSER: u8 = 6;
            const SAVE_CLOUD_DRAFT: u8 = 7;
            const STORE_COMPOSER: u8 = 8;
            const QUEUE_RESTORE: u8 = 9;
            const UPDATE_BUTTON: u8 = 10;
            if !ask(KEY) {
                return 0;
            }
            let previous = ask(TAKE_STASH);
            ask(MAKE_DRAFT);
            if ask(READ_FORWARD) {
                ask(CLEAR_FORWARD);
            }
            ask(CLEAR_COMPOSER);
            ask(SAVE_CLOUD_DRAFT);
            ask(STORE_COMPOSER);
            if previous {
                ask(QUEUE_RESTORE);
            }
            ask(UPDATE_BUTTON);
            true
        }
        10 => {
            const ALLOWED: u8 = 1;
            const APPLY_TAKEN: u8 = 2;
            if ask(ALLOWED) {
                ask(APPLY_TAKEN);
            }
            true
        }
        11 => {
            const IGNORES_VISIBILITY: u8 = 1;
            const HAS_STASH: u8 = 2;
            const APPLICABLE: u8 = 3;
            const SHOW_BUTTON: u8 = 4;
            const HIDE_BUTTON: u8 = 5;
            if !ask(IGNORES_VISIBILITY) {
                if ask(HAS_STASH) && ask(APPLICABLE) {
                    ask(SHOW_BUTTON);
                } else {
                    ask(HIDE_BUTTON);
                }
            }
            true
        }
        12 => {
            const HISTORY: u8 = 1;
            const DELETE_STASH: u8 = 2;
            const UPDATE_BUTTON: u8 = 3;
            if ask(HISTORY) {
                ask(DELETE_STASH);
            }
            ask(UPDATE_BUTTON);
            true
        }
        13 => {
            const DELETE_ACTION: u8 = 1;
            const DISABLED: u8 = 2;
            const REMINDER: u8 = 3;
            const SILENT_ACTION: u8 = 4;
            const SCHEDULED: u8 = 5;
            const SCHEDULE_ACTION: u8 = 6;
            const REMINDER_ACTION: u8 = 7;
            const SEND_ACTION: u8 = 8;
            ask(DELETE_ACTION);
            if !ask(DISABLED) && !ask(REMINDER) {
                ask(SILENT_ACTION);
            }
            if ask(SCHEDULED) {
                ask(SCHEDULE_ACTION);
            } else if ask(REMINDER) {
                ask(REMINDER_ACTION);
            }
            ask(SEND_ACTION);
            true
        }
        _ => false,
    })
}
