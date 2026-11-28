use super::{append_escaped, borrowed, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct GiveawayTags {
    title: Bytes,
    title_close: Bytes,
    body: Bytes,
    body_close: Bytes,
}

#[repr(C)]
pub struct GiveawayStartInput {
    credits: u64,
    quantity: i32,
    months: i32,
    all: bool,
    any_channel: bool,
    any_group: bool,
    channel_count: usize,
    additional_prize: Bytes,
    date: Bytes,
    countries: *const Bytes,
    country_count: usize,
}

#[repr(C)]
pub struct GiveawayResultsInput {
    credits: u64,
    winners_count: i32,
    unclaimed_count: i32,
    link: Bytes,
    winners: *const Bytes,
    winner_count: usize,
}

struct Sections<'a> {
    title: &'a [u8],
    title_close: &'a [u8],
    body: &'a [u8],
    body_close: &'a [u8],
    output: Vec<u8>,
}

impl<'a> Sections<'a> {
    unsafe fn new(tags: &'a GiveawayTags) -> Self {
        Self {
            title: unsafe { tags.title.read() },
            title_close: unsafe { tags.title_close.read() },
            body: unsafe { tags.body.read() },
            body_close: unsafe { tags.body_close.read() },
            output: Vec::new(),
        }
    }

    fn title(&mut self, text: &str) {
        self.output.extend_from_slice(self.title);
        self.output.extend_from_slice(text.as_bytes());
        self.output.extend_from_slice(self.title_close);
    }

    fn body(&mut self, content: impl FnOnce(&mut Vec<u8>)) {
        self.output.extend_from_slice(self.body);
        content(&mut self.output);
        self.output.extend_from_slice(self.body_close);
    }
}

fn bold(output: &mut Vec<u8>, value: &[u8]) {
    output.extend_from_slice(b"<b>");
    output.extend_from_slice(value);
    output.extend_from_slice(b"</b>");
}

fn participants(input: &GiveawayStartInput) -> String {
    let multiple = input.channel_count > 1;
    let category = match (input.any_group, input.any_channel, multiple) {
        (true, true, true) => "groups and channels",
        (true, false, true) => "groups",
        (true, _, false) => "group",
        (false, true, true) => "channels",
        (false, true, false) => "channel",
        (false, false, _) => return String::new(),
    };
    if input.all {
        let people = if input.any_group {
            "members"
        } else {
            "subscribers"
        };
        format!("All {people} of the {category}:")
    } else {
        format!("All users who joined the {category} below after this date:")
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_giveaway_start(
    tags: &GiveawayTags,
    input: &GiveawayStartInput,
    context: *mut c_void,
    write: Write,
) {
    let mut sections = unsafe { Sections::new(tags) };
    let quantity = input.quantity.to_string();
    sections.title(if input.quantity > 1 {
        "Giveaway Prizes"
    } else {
        "Giveaway Prize"
    });
    sections.body(|output| {
        bold(output, quantity.as_bytes());
        output.push(b' ');
        append_escaped(output, unsafe { input.additional_prize.read() });
    });
    sections.title("with");
    sections.body(|output| {
        if input.credits > 0 {
            output.extend_from_slice(b"<b>");
            output.extend_from_slice(input.credits.to_string().as_bytes());
            output.extend_from_slice(if input.credits == 1 {
                b" Star"
            } else {
                b" Stars"
            });
            output.extend_from_slice(b"</b> will be distributed ");
            let single = input.quantity == 1;
            output.extend_from_slice(if single { b"to " } else { b"among " });
            bold(output, quantity.as_bytes());
            output.extend_from_slice(if single { b" winner." } else { b" winners." });
        } else {
            bold(output, quantity.as_bytes());
            output.extend_from_slice(b" Telegram Premium Subscription");
            if input.quantity > 1 {
                output.push(b's');
            }
            output.extend_from_slice(b" for ");
            bold(output, input.months.to_string().as_bytes());
            output.extend_from_slice(if input.months > 1 {
                b" months."
            } else {
                b" month."
            });
        }
    });
    sections.title("Participants");
    sections.body(|output| output.extend_from_slice(participants(input).as_bytes()));

    let countries = unsafe { borrowed(input.countries, input.country_count) };
    if !countries.is_empty() {
        sections.body(|output| {
            output.extend_from_slice(b"from ");
            for (index, country) in countries.iter().enumerate() {
                if index > 0 {
                    output.extend_from_slice(if index + 1 == countries.len() {
                        b" and "
                    } else {
                        b", "
                    });
                }
                append_escaped(output, unsafe { country.read() });
            }
        });
    }
    sections.title("Winners Selection Date");
    sections.body(|output| output.extend_from_slice(unsafe { input.date.read() }));
    unsafe { write(context, sections.output.as_ptr(), sections.output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_giveaway_results(
    tags: &GiveawayTags,
    input: &GiveawayResultsInput,
    context: *mut c_void,
    write: Write,
) {
    let mut sections = unsafe { Sections::new(tags) };
    let multiple = input.winners_count > 1;
    sections.title(if multiple {
        "Winners Selected!"
    } else {
        "Winner Selected!"
    });
    sections.body(|output| {
        bold(output, input.winners_count.to_string().as_bytes());
        output.extend_from_slice(if multiple {
            b" winners of the "
        } else {
            b" winner of the "
        });
        output.extend_from_slice(unsafe { input.link.read() });
        output.extend_from_slice(b" was randomly selected by Telegram.");
    });
    sections.title(if multiple { "Winners" } else { "Winner" });
    sections.body(|output| {
        let winners = unsafe { borrowed(input.winners, input.winner_count) };
        for (index, winner) in winners.iter().enumerate() {
            if index > 0 {
                output.extend_from_slice(b", ");
            }
            output.extend_from_slice(b"<b>");
            append_escaped(output, unsafe { winner.read() });
            output.extend_from_slice(b"</b>");
        }
        let count = input.winners_count as usize;
        if count > winners.len() {
            output.extend_from_slice(b" and ");
            output.extend_from_slice((count - winners.len()).to_string().as_bytes());
            output.extend_from_slice(b" more!");
        }
    });
    sections.body(|output| {
        if input.credits > 0 && input.winners_count > 0 {
            output.extend_from_slice(if multiple {
                b"All winners received "
            } else {
                b"The winner received "
            });
            bold(output, input.credits.to_string().as_bytes());
            output.extend_from_slice(if input.credits == 1 {
                b" Star"
            } else {
                b" Stars"
            });
            if multiple {
                output.extend_from_slice(b" in total");
            }
            output.push(b'.');
        } else if input.unclaimed_count != 0 {
            append_escaped(output, b"Some winners couldn't be selected.");
        } else if multiple {
            output.extend_from_slice(b"All winners received gift links in private messages.");
        } else if input.winners_count == 1 {
            output.extend_from_slice(b"The winner received their gift link in a private message.");
        }
    });
    unsafe { write(context, sections.output.as_ptr(), sections.output.len()) };
}
