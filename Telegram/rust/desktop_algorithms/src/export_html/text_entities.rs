use super::{append_escaped, borrowed, escape, Bytes, Write};
use std::{borrow::Cow, ffi::c_void};

#[repr(C)]
pub struct TextEntityInput {
    text: Bytes,
    href: Bytes,
    kind: u32,
    unavailable_emoji: bool,
}

// Keep in sync with Data::TextPart::Type.
const TEXT: u32 = 0;
const UNKNOWN: u32 = 1;
const MENTION: u32 = 2;
const HASHTAG: u32 = 3;
const BOT_COMMAND: u32 = 4;
const URL: u32 = 5;
const EMAIL: u32 = 6;
const BOLD: u32 = 7;
const ITALIC: u32 = 8;
const CODE: u32 = 9;
const PRE: u32 = 10;
const TEXT_URL: u32 = 11;
const MENTION_NAME: u32 = 12;
const PHONE: u32 = 13;
const CASHTAG: u32 = 14;
const UNDERLINE: u32 = 15;
const STRIKE: u32 = 16;
const BLOCKQUOTE: u32 = 17;
const BANK_CARD: u32 = 18;
const TON_ADDRESS: u32 = 19;
const SPOILER: u32 = 20;
const CUSTOM_EMOJI: u32 = 21;

enum Target<'a> {
    None,
    Plain(&'a [u8]),
    Text,
    TextTail(&'a [u8]),
    ScriptTail,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_text_entities(
    parts: *const TextEntityInput,
    count: usize,
    domain: Bytes,
    context: *mut c_void,
    write: Write,
) {
    let parts = unsafe { borrowed(parts, count) };
    let domain = unsafe { domain.read() };
    let mut output = Vec::new();
    for part in parts {
        let input = unsafe { part.text.read() };
        let href = unsafe { part.href.read() };
        let wrap = |prefix: &'static [u8], suffix: &'static [u8]| {
            (prefix, Target::None, b"".as_slice(), suffix)
        };
        let link = |prefix: &'static [u8], target, after: &'static [u8]| {
            (prefix, target, after, b"</a>".as_slice())
        };
        let (prefix, target, after_target, suffix) = match part.kind {
            TEXT | UNKNOWN | BANK_CARD | TON_ADDRESS => wrap(b"", b""),
            MENTION => link(b"<a href=\"", Target::TextTail(domain), b"\">"),
            HASHTAG => link(
                b"<a href=\"\" onclick=\"return ShowHashtag(",
                Target::ScriptTail,
                b")\">",
            ),
            BOT_COMMAND => link(
                b"<a href=\"\" onclick=\"return ShowBotCommand(",
                Target::ScriptTail,
                b")\">",
            ),
            CASHTAG => link(
                b"<a href=\"\" onclick=\"return ShowCashtag(",
                Target::ScriptTail,
                b")\">",
            ),
            URL | TEXT_URL if !part.href.data.is_null() => link(b"<a href=\"", Target::Plain(href), b"\">"),
            URL | TEXT_URL => wrap(b"", b""),
            EMAIL => link(b"<a href=\"mailto:", Target::Text, b"\">"),
            PHONE => link(b"<a href=\"tel:", Target::Text, b"\">"),
            BOLD => wrap(b"<strong>", b"</strong>"),
            ITALIC => wrap(b"<em>", b"</em>"),
            CODE => wrap(b"<code>", b"</code>"),
            PRE => wrap(b"<pre>", b"</pre>"),
            UNDERLINE => wrap(b"<u>", b"</u>"),
            STRIKE => wrap(b"<s>", b"</s>"),
            BLOCKQUOTE => wrap(b"<blockquote>", b"</blockquote>"),
            MENTION_NAME => wrap(b"<a href=\"\" onclick=\"return ShowMentionName()\">", b"</a>"),
            SPOILER => wrap(
                b"<span class=\"spoiler hidden\" onclick=\"ShowSpoiler(this)\"><span aria-hidden=\"true\">",
                b"</span></span>",
            ),
            CUSTOM_EMOJI if part.unavailable_emoji => wrap(
                b"<a href=\"\" onclick=\"return ShowNotAvailableEmoji();\">",
                b"</a>",
            ),
            CUSTOM_EMOJI if part.href.data.is_null() => wrap(
                b"<a href=\"\" onclick=\"return ShowNotLoadedEmoji();\">",
                b"</a>",
            ),
            CUSTOM_EMOJI => link(b"<a href = \"", Target::Plain(href), b"\">"),
            _ => unreachable!("native HTML entity type"),
        };
        output.extend_from_slice(prefix);
        let escaped_target = matches!(
            target,
            Target::Text | Target::TextTail(_) | Target::ScriptTail
        );
        let text = if escaped_target {
            escape(input)
        } else {
            Cow::Borrowed(input)
        };
        match target {
            Target::None => {}
            Target::Plain(href) => append_escaped(&mut output, href),
            Target::Text => output.extend_from_slice(&text),
            Target::TextTail(domain) => {
                output.extend_from_slice(domain);
                output.extend_from_slice(text.get(1..).unwrap_or_default());
            }
            Target::ScriptTail => {
                output.extend_from_slice(b"&quot;");
                append_escaped(&mut output, text.get(1..).unwrap_or_default());
                output.extend_from_slice(b"&quot;");
            }
        }
        output.extend_from_slice(after_target);
        if escaped_target {
            output.extend_from_slice(&text);
        } else {
            append_escaped(&mut output, input);
        }
        output.extend_from_slice(suffix);
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
