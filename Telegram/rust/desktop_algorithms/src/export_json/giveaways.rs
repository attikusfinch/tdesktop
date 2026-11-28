use std::ffi::c_void;

use super::{append_container, append_object, append_string, borrow, Bytes, Value, Write};

#[repr(C)]
pub struct GiveawayStart {
    channels: *const u64,
    channel_count: usize,
    countries: *const Bytes,
    country_count: usize,
    additional_prize: Bytes,
    until_date: Bytes,
    stars: u64,
    quantity: i32,
    months: i32,
    only_new_subscribers: u8,
}

#[repr(C)]
pub struct GiveawayResults {
    winners: *const u64,
    winner_count: usize,
    additional_prize: Bytes,
    until_date: Bytes,
    channel: u64,
    stars: u64,
    launch_message_id: i32,
    additional_peers_count: i32,
    winners_count: i32,
    unclaimed_count: i32,
    months: i32,
    refunded: u8,
    only_new_subscribers: u8,
}

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

fn boolean(value: u8) -> Value<'static> {
    Value::Raw(if value != 0 { b"true" } else { b"false" })
}

fn id_array(ids: &[u64], depth: usize) -> Vec<u8> {
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", ids, |output, id| {
        output.extend_from_slice(id.to_string().as_bytes());
    });
    output
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_giveaway_start(
    input: *const GiveawayStart,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let channels = id_array(
        unsafe { borrow(input.channels, input.channel_count) },
        depth + 1,
    );
    let countries = unsafe { borrow(input.countries, input.country_count) };
    let mut country_array = Vec::new();
    append_container(
        &mut country_array,
        depth + 1,
        *b"[]",
        countries,
        |output, country| {
            append_string(output, bytes(country));
        },
    );
    let stars = input.stars.to_string();
    let quantity = input.quantity.to_string();
    let months = input.months.to_string();
    let fields: [(&[u8], Value<'_>); 8] = [
        (b"quantity", Value::Raw(quantity.as_bytes())),
        (b"months", Value::Raw(months.as_bytes())),
        (b"until_date", Value::String(bytes(&input.until_date))),
        (b"channels", Value::Raw(&channels)),
        (b"countries", Value::Raw(&country_array)),
        (
            b"additional_prize",
            Value::String(bytes(&input.additional_prize)),
        ),
        (b"stars", Value::Raw(stars.as_bytes())),
        (
            b"is_only_new_subscribers",
            boolean(input.only_new_subscribers),
        ),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_giveaway_results(
    input: *const GiveawayResults,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let winners = id_array(
        unsafe { borrow(input.winners, input.winner_count) },
        depth + 1,
    );
    let channel = input.channel.to_string();
    let stars = input.stars.to_string();
    let launch_message_id = input.launch_message_id.to_string();
    let additional_peers_count = input.additional_peers_count.to_string();
    let winners_count = input.winners_count.to_string();
    let unclaimed_count = input.unclaimed_count.to_string();
    let months = input.months.to_string();
    let fields: [(&[u8], Value<'_>); 12] = [
        (b"channel", Value::Raw(channel.as_bytes())),
        (b"winners", Value::Raw(&winners)),
        (
            b"additional_prize",
            Value::String(bytes(&input.additional_prize)),
        ),
        (b"until_date", Value::String(bytes(&input.until_date))),
        (
            b"launch_message_id",
            Value::Raw(launch_message_id.as_bytes()),
        ),
        (
            b"additional_peers_count",
            Value::Raw(additional_peers_count.as_bytes()),
        ),
        (b"winners_count", Value::Raw(winners_count.as_bytes())),
        (b"unclaimed_count", Value::Raw(unclaimed_count.as_bytes())),
        (b"months", Value::Raw(months.as_bytes())),
        (b"stars", Value::Raw(stars.as_bytes())),
        (b"is_refunded", boolean(input.refunded)),
        (
            b"is_only_new_subscribers",
            boolean(input.only_new_subscribers),
        ),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}
