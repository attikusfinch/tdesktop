#[repr(u8)]
#[derive(Clone, Copy)]
pub enum Kind {
    Ignore,
    Mention,
    Hashtag,
    BotCommand,
    Url,
    Email,
    Bold,
    Italic,
    Code,
    Phone,
    Cashtag,
    Underline,
    StrikeOut,
    BankCard,
    TonAddress,
    Spoiler,
    Pre,
    CustomUrl,
    MentionName,
    InputMentionName,
    CustomEmoji,
    Blockquote,
    FormattedDate,
}

#[repr(u8)]
pub enum MentionInput {
    FromMessage,
    SelfUser,
    Loaded,
    Fields,
}

#[no_mangle]
pub extern "C" fn td_message_entity_from(kind: Kind, has_session: bool) -> Kind {
    match kind {
        Kind::MentionName | Kind::InputMentionName if !has_session => Kind::Ignore,
        Kind::InputMentionName => Kind::MentionName,
        _ => kind,
    }
}

#[no_mangle]
pub extern "C" fn td_message_entity_to(kind: Kind, length: i32, skip_local: bool) -> Kind {
    use Kind::*;
    if length <= 0 {
        return Ignore;
    }
    match kind {
        Bold | Italic | Underline | StrikeOut | Code | Pre | Blockquote | Spoiler | MentionName
        | CustomUrl | CustomEmoji | FormattedDate => kind,
        Mention | Hashtag | BotCommand | Url | Email | Phone | Cashtag | BankCard | TonAddress
            if !skip_local =>
        {
            kind
        }
        _ => Ignore,
    }
}

#[no_mangle]
pub extern "C" fn td_message_entity_keep_url(internal: bool) -> bool {
    !internal
}

#[no_mangle]
pub extern "C" fn td_message_entity_use_external_url(external_empty: bool) -> bool {
    !external_empty
}

#[no_mangle]
pub extern "C" fn td_message_entity_valid_mention(
    user_id: u64,
    self_id: u64,
    session_id: u64,
) -> bool {
    user_id != 0 && self_id == session_id
}

#[no_mangle]
pub extern "C" fn td_message_entity_mention_input(
    has_message: bool,
    is_self: bool,
    loaded: bool,
) -> MentionInput {
    if has_message {
        MentionInput::FromMessage
    } else if is_self {
        MentionInput::SelfUser
    } else if loaded {
        MentionInput::Loaded
    } else {
        MentionInput::Fields
    }
}

#[no_mangle]
pub extern "C" fn td_message_entity_keep_emoji(id: u64) -> bool {
    id != 0
}

#[no_mangle]
pub extern "C" fn td_message_entity_keep_date(date: i32) -> bool {
    date != 0
}

#[no_mangle]
pub extern "C" fn td_message_entity_collapsed(data_empty: bool) -> bool {
    !data_empty
}

#[no_mangle]
pub extern "C" fn td_message_entity_quote_marker(collapsed: bool) -> u8 {
    u8::from(collapsed)
}

#[no_mangle]
pub extern "C" fn td_message_entity_date_flags(flags: u8) -> u8 {
    flags & 0x3f
}
