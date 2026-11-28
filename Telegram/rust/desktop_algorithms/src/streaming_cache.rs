use std::{ffi::c_void, slice};

const PART_SIZE: u32 = 128 * 1024;
const MAX_COMPLEX_PARTS: u32 = 80;
// Request up to 1 MiB ahead of the requested data.
const PRELOAD_PARTS: u32 = 8;

#[repr(C)]
pub struct Part {
    offset: u32,
    len: usize,
    data: *const u8,
}

type EmitPart = extern "C" fn(*mut c_void, u32, *const u8, usize);
type Allocate = extern "C" fn(*mut c_void, usize) -> *mut u8;

fn read_word(data: &mut &[u8]) -> Option<u32> {
    let (word, rest) = data.split_at_checked(4)?;
    *data = rest;
    Some(u32::from_ne_bytes(word.try_into().ok()?))
}

fn parse(mut data: &[u8], max_size: i32, mut emit: impl FnMut(u32, &[u8])) -> usize {
    // Returning the full length discards the remainder while keeping
    // records already delivered to the caller.
    let len = data.len();
    let Ok(serialized_size) = i32::try_from(len) else {
        return len;
    };
    if len % PART_SIZE as usize == 0 || serialized_size == max_size {
        if serialized_size <= max_size {
            for (index, part) in data.chunks(PART_SIZE as usize).enumerate() {
                emit(index as u32 * PART_SIZE, part);
            }
        }
        return len;
    }

    // Complex records use unsigned offsets and sizes on disk.
    let max_size = max_size as u32;
    let Some(count) = read_word(&mut data) else {
        return len;
    };
    // A count-only record can precede a second map in a header entry.
    if count == 0 || count > MAX_COMPLEX_PARTS {
        return 4;
    }
    for _ in 0..count {
        let Some(offset) = read_word(&mut data) else {
            return len;
        };
        let Some(size) = read_word(&mut data) else {
            return len;
        };
        if offset >= max_size || size == 0 || size > max_size - offset {
            return len;
        }
        let Some((part, rest)) = data.split_at_checked(size as usize) else {
            return len;
        };
        emit(offset, part);
        data = rest;
    }
    len - data.len()
}

// The input remains borrowed while the caller copies each validated part.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_streaming_cache_parse(
    data: *const u8,
    len: usize,
    max_size: i32,
    context: *mut c_void,
    emit: EmitPart,
) -> usize {
    let data = if len == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, len) }
    };
    parse(data, max_size, |offset, part| {
        emit(context, offset, part.as_ptr(), part.len());
    })
}

fn write_word(output: &mut &mut [u8], value: u32) {
    let (word, remaining) = std::mem::take(output).split_at_mut(4);
    word.copy_from_slice(&value.to_ne_bytes());
    *output = remaining;
}

fn covered_until(parts: &[Part], mut offset: u32) -> u32 {
    for part in parts {
        let end = part.offset + part.len as u32;
        if part.offset > offset || end < offset {
            break;
        }
        offset = end;
    }
    offset
}

// The allocator supplies the writable storage of the caller's QByteArray.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_streaming_cache_serialize(
    parts: *const Part,
    count: usize,
    force_complex: u8,
    context: *mut c_void,
    allocate: Allocate,
) -> u8 {
    let parts = if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(parts, count) }
    };
    let contiguous = force_complex == 0
        && parts
            .last()
            .is_some_and(|last| covered_until(parts, 0) > last.offset);
    let payload: usize = parts.iter().map(|part| part.len).sum();
    let len = payload + if contiguous { 0 } else { 4 + 8 * count };
    let mut output = unsafe { slice::from_raw_parts_mut(allocate(context, len), len) };
    if !contiguous {
        write_word(&mut output, count as u32);
    }
    for part in parts {
        if !contiguous {
            write_word(&mut output, part.offset);
            write_word(&mut output, part.len as u32);
        }
        let (bytes, remaining) = output.split_at_mut(part.len);
        if part.len != 0 {
            bytes.copy_from_slice(unsafe { slice::from_raw_parts(part.data, part.len) });
        }
        output = remaining;
    }
    u8::from(contiguous)
}

#[repr(C)]
pub struct FillPlan {
    start: usize,
    finish: usize,
    ready: u8,
}

fn plan_fill(parts: &[Part], from: u32, till: u32, requests: &mut [u32]) -> FillPlan {
    let from_offset = from / PART_SIZE * PART_SIZE;
    let till_part = till.div_ceil(PART_SIZE);
    let preload_till = (till_part + PRELOAD_PARTS).wrapping_mul(PART_SIZE);
    let after = parts.partition_point(|part| part.offset <= from);
    let start = after.saturating_sub(1);
    let finish = start + parts[start..].partition_point(|part| part.offset < till);
    let have_till = if after == 0 {
        from_offset
    } else {
        covered_until(&parts[start..finish], from_offset)
    };
    let ready = after != 0 && have_till >= till;
    let mut offset = if ready {
        till_part.wrapping_mul(PART_SIZE)
    } else {
        have_till
    };
    let mut check = parts.partition_point(|part| part.offset < offset);
    for request in requests {
        while offset != preload_till {
            while check < parts.len() && parts[check].offset < offset {
                check += 1;
            }
            let candidate = offset;
            offset = offset.wrapping_add(PART_SIZE);
            if check == parts.len() || parts[check].offset != candidate {
                *request = candidate;
                break;
            }
        }
    }
    FillPlan {
        start,
        finish,
        ready: u8::from(ready),
    }
}

// The caller initializes unused request slots to its sentinel.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_streaming_cache_plan_fill(
    parts: *const Part,
    count: usize,
    from: u32,
    till: u32,
    requests: *mut u32,
    capacity: usize,
) -> FillPlan {
    let parts = if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(parts, count) }
    };
    let requests = if capacity == 0 {
        &mut []
    } else {
        unsafe { slice::from_raw_parts_mut(requests, capacity) }
    };
    plan_fill(parts, from, till, requests)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sparse_prefix_survives_truncation_but_tail_is_discarded() {
        let mut data = 2u32.to_ne_bytes().to_vec();
        data.extend(8u32.to_ne_bytes());
        data.extend(1u32.to_ne_bytes());
        data.push(42);
        data.extend(10u32.to_ne_bytes());
        data.extend(2u32.to_ne_bytes());
        data.push(99);
        let mut parts = Vec::new();
        assert_eq!(
            parse(&data, 32, |offset, bytes| parts
                .push((offset, bytes.to_vec()))),
            data.len(),
        );
        assert_eq!(parts, vec![(8, vec![42])]);
    }

    #[test]
    fn empty_sparse_header_leaves_included_slice_for_next_parse() {
        let mut data = 0u32.to_ne_bytes().to_vec();
        data.extend([10, 20, 30]);
        let consumed = parse(&data, PART_SIZE as i32, |_, _| panic!("empty header"));
        assert_eq!(consumed, 4);
        let mut parts = Vec::new();
        parse(&data[consumed..], 3, |offset, bytes| {
            parts.push((offset, bytes.to_vec()));
        });
        assert_eq!(parts, vec![(0, vec![10, 20, 30])]);
    }

    #[test]
    fn fill_plan_skips_cached_parts_and_limits_requests() {
        let parts = [0, 2 * PART_SIZE].map(|offset| Part {
            offset,
            len: PART_SIZE as usize,
            data: std::ptr::null(),
        });
        let mut requests = [u32::MAX; 2];
        let plan = plan_fill(&parts, 0, PART_SIZE + 1, &mut requests);
        assert_eq!(plan.ready, 0);
        assert_eq!(requests, [PART_SIZE, 3 * PART_SIZE]);
        let plan = plan_fill(&parts, 1, PART_SIZE, &mut requests);
        assert_eq!((plan.ready, plan.start, plan.finish), (1, 0, 1));
        assert_eq!(requests, [PART_SIZE, 3 * PART_SIZE]);
    }
}
