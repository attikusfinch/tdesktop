//! Stateless policy port of Telegram Desktop data/data_premium_limits.cpp.
//! Upstream e8b22f48c1ba4900473b6982842e97a05c58ce2b, GPL-3.0-or-later.
//! Native callers perform each requested observation lazily and each lookup freshly.

enum Plan {
    Lookup { key: &'static str, fallback: i32 },
    NeedPremium,
    NeedTestMode,
}

// Method IDs are defined in data_premium_limits_rust.h.
/// Plan one getter. Unknown method IDs return None. Observations never imply each other.
fn plan(method: u32, premium: Option<bool>, test_mode: Option<bool>) -> Option<Plan> {
    Some(match method {
        1 => Plan::Lookup {
            key: "channels_limit_default",
            fallback: 500,
        },
        2 => Plan::Lookup {
            key: "channels_limit_premium",
            fallback: 1000,
        },
        3 => Plan::Lookup {
            key: "recommended_channels_limit_default",
            fallback: 10,
        },
        4 => Plan::Lookup {
            key: "recommended_channels_limit_premium",
            fallback: 100,
        },
        5 => Plan::Lookup {
            key: "saved_gifs_limit_default",
            fallback: 200,
        },
        6 => Plan::Lookup {
            key: "saved_gifs_limit_premium",
            fallback: 400,
        },
        7 => match premium {
            Some(value) => return plan(if value { 6 } else { 5 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        8 => Plan::Lookup {
            key: "stickers_faved_limit_default",
            fallback: 5,
        },
        9 => Plan::Lookup {
            key: "stickers_faved_limit_premium",
            fallback: 10,
        },
        10 => match premium {
            Some(value) => return plan(if value { 9 } else { 8 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        11 => Plan::Lookup {
            key: "dialog_filters_limit_default",
            fallback: 10,
        },
        12 => Plan::Lookup {
            key: "dialog_filters_limit_premium",
            fallback: 30,
        },
        13 => match premium {
            Some(value) => return plan(if value { 12 } else { 11 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        14 => Plan::Lookup {
            key: "chatlists_joined_limit_default",
            fallback: 2,
        },
        15 => Plan::Lookup {
            key: "chatlists_joined_limit_premium",
            fallback: 20,
        },
        16 => Plan::Lookup {
            key: "dialog_filters_chats_limit_default",
            fallback: 100,
        },
        17 => Plan::Lookup {
            key: "dialog_filters_chats_limit_premium",
            fallback: 200,
        },
        18 => match premium {
            Some(value) => return plan(if value { 17 } else { 16 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        19 => Plan::Lookup {
            key: "chatlist_invites_limit_default",
            fallback: 3,
        },
        20 => Plan::Lookup {
            key: "chatlist_invites_limit_premium",
            fallback: 20,
        },
        21 => Plan::Lookup {
            key: "dialogs_pinned_limit_default",
            fallback: 5,
        },
        22 => Plan::Lookup {
            key: "dialogs_pinned_limit_premium",
            fallback: 10,
        },
        23 => match premium {
            Some(value) => return plan(if value { 22 } else { 21 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        24 => Plan::Lookup {
            key: "dialogs_folder_pinned_limit_default",
            fallback: 100,
        },
        25 => Plan::Lookup {
            key: "dialogs_folder_pinned_limit_premium",
            fallback: 200,
        },
        26 => match premium {
            Some(value) => return plan(if value { 25 } else { 24 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        27 => Plan::Lookup {
            key: "topics_pinned_limit",
            fallback: 5,
        },
        28 => Plan::Lookup {
            key: "saved_dialogs_pinned_limit_default",
            fallback: 5,
        },
        29 => Plan::Lookup {
            key: "saved_dialogs_pinned_limit_premium",
            fallback: 100,
        },
        30 => match premium {
            Some(value) => return plan(if value { 29 } else { 28 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        31 => Plan::Lookup {
            key: "channels_public_limit_default",
            fallback: 10,
        },
        32 => Plan::Lookup {
            key: "channels_public_limit_premium",
            fallback: 20,
        },
        33 => Plan::Lookup {
            key: "caption_length_limit_default",
            fallback: 1024,
        },
        34 => Plan::Lookup {
            key: "caption_length_limit_premium",
            fallback: 2048,
        },
        35 => match premium {
            Some(value) => return plan(if value { 34 } else { 33 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        36 => Plan::Lookup {
            key: "message_length_limit_default",
            fallback: 4096,
        },
        37 => Plan::Lookup {
            key: "message_length_limit_premium",
            fallback: 8192,
        },
        38 => match premium {
            Some(value) => return plan(if value { 37 } else { 36 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        39 => Plan::Lookup {
            key: "upload_max_fileparts_default",
            fallback: 4000,
        },
        40 => Plan::Lookup {
            key: "upload_max_fileparts_premium",
            fallback: 8000,
        },
        41 => Plan::Lookup {
            key: "about_length_limit_default",
            fallback: 70,
        },
        42 => Plan::Lookup {
            key: "about_length_limit_premium",
            fallback: 140,
        },
        43 => Plan::Lookup {
            key: "contact_note_length_limit",
            fallback: 128,
        },
        44 => match test_mode {
            Some(value) => Plan::Lookup {
                key: "boosts_channel_level_max",
                fallback: if value { 9 } else { 99 },
            },
            None => Plan::NeedTestMode,
        },
        45 => Plan::Lookup {
            key: "bots_create_limit_default",
            fallback: 20,
        },
        46 => Plan::Lookup {
            key: "bots_create_limit_premium",
            fallback: 40,
        },
        47 => Plan::Lookup {
            key: "aicompose_tone_saved_limit_default",
            fallback: 5,
        },
        48 => Plan::Lookup {
            key: "aicompose_tone_saved_limit_premium",
            fallback: 20,
        },
        49 => Plan::Lookup {
            key: "channel_bg_icon_level_min",
            fallback: 4,
        },
        50 => Plan::Lookup {
            key: "channel_profile_bg_icon_level_min",
            fallback: 7,
        },
        51 => Plan::Lookup {
            key: "channel_emoji_status_level_min",
            fallback: 8,
        },
        52 => Plan::Lookup {
            key: "channel_wallpaper_level_min",
            fallback: 9,
        },
        53 => Plan::Lookup {
            key: "channel_custom_wallpaper_level_min",
            fallback: 10,
        },
        54 => Plan::Lookup {
            key: "channel_restrict_sponsored_level_min",
            fallback: 20,
        },
        55 => Plan::Lookup {
            key: "channel_autotranslation_level_min",
            fallback: 3,
        },
        56 => Plan::Lookup {
            key: "group_transcribe_level_min",
            fallback: 6,
        },
        57 => Plan::Lookup {
            key: "group_emoji_stickers_level_min",
            fallback: 4,
        },
        58 => Plan::Lookup {
            key: "group_profile_bg_icon_level_min",
            fallback: 5,
        },
        59 => Plan::Lookup {
            key: "group_emoji_status_level_min",
            fallback: 8,
        },
        60 => Plan::Lookup {
            key: "group_wallpaper_level_min",
            fallback: 9,
        },
        61 => Plan::Lookup {
            key: "group_custom_wallpaper_level_min",
            fallback: 10,
        },
        62 => Plan::Lookup {
            key: "story_caption_length_limit_default",
            fallback: 200,
        },
        63 => Plan::Lookup {
            key: "story_caption_length_limit_premium",
            fallback: 2048,
        },
        64 => match premium {
            Some(value) => return plan(if value { 63 } else { 62 }, premium, test_mode),
            None => Plan::NeedPremium,
        },
        65 => Plan::Lookup {
            key: "story_expiring_limit_default",
            fallback: 50,
        },
        66 => Plan::Lookup {
            key: "story_expiring_limit_premium",
            fallback: 100,
        },
        67 => Plan::Lookup {
            key: "stories_sent_weekly_limit_default",
            fallback: 7,
        },
        68 => Plan::Lookup {
            key: "stories_sent_weekly_limit_premium",
            fallback: 70,
        },
        69 => Plan::Lookup {
            key: "stories_sent_monthly_limit_default",
            fallback: 30,
        },
        70 => Plan::Lookup {
            key: "stories_sent_monthly_limit_premium",
            fallback: 300,
        },
        _ => return None,
    })
}

/// Caller-owned, fixed-layout result.
#[repr(C)]
pub struct TgPremiumLimitPlan {
    pub fallback: i32,
    pub decision: u8,
    pub reserved: [u8; 3],
    pub key: [u8; 64],
}

/// Plans one lookup or requests a native observation.
///
/// # Safety
/// The output must satisfy the allocation, alignment and exclusive access contract
/// in the header. It remains caller-owned and is never retained.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_premium_limit_plan(
    method: u32,
    flags: u8,
    out: *mut TgPremiumLimitPlan,
) -> u8 {
    if flags & !15 != 0 || out.is_null() {
        return 255;
    }
    let premium = (flags & 1 != 0).then_some(flags & 2 != 0);
    let test = (flags & 4 != 0).then_some(flags & 8 != 0);
    let Some(result) = plan(method, premium, test) else {
        return 2;
    };
    let mut output = TgPremiumLimitPlan {
        fallback: 0,
        decision: 0,
        reserved: [0; 3],
        key: [0; 64],
    };
    match result {
        Plan::NeedPremium => output.decision = 1,
        Plan::NeedTestMode => output.decision = 2,
        Plan::Lookup { key, fallback } => {
            output.fallback = fallback;
            output.key[..key.len()].copy_from_slice(key.as_bytes());
        }
    }
    // The caller supplies a live, aligned, exclusively writable Plan.
    unsafe { out.write(output) };
    0
}
