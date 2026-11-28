/* This file is part of Telegram Desktop.
 * License and copyright: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
use std::{ptr, slice};

const MIN_ARRAY_SIZE: usize = 30;

#[derive(Clone, Copy, Default)]
struct Node {
    min: i64,
    max: i64,
}

pub struct TgStatisticsSegmentTree {
    size: usize,
    values: Vec<i64>,
    nodes: Vec<Node>,
}

impl TgStatisticsSegmentTree {
    fn new(values: &[i64]) -> Self {
        let size = values.len();
        if size < MIN_ARRAY_SIZE {
            return Self {
                size,
                values: values.to_vec(),
                nodes: Vec::new(),
            };
        }

        let mut nodes = vec![Node::default(); 2 * size.next_power_of_two()];
        Self::build(&mut nodes, 1, values);
        Self {
            size,
            values: Vec::new(),
            nodes,
        }
    }

    fn build(nodes: &mut [Node], index: usize, values: &[i64]) -> Node {
        let node = if values.len() == 1 {
            Node {
                min: values[0],
                max: values[0],
            }
        } else {
            let (left, right) = values.split_at(values.len() / 2);
            let left = Self::build(nodes, 2 * index, left);
            let right = Self::build(nodes, 2 * index + 1, right);
            Node {
                min: left.min.min(right.min),
                max: left.max.max(right.max),
            }
        };
        nodes[index] = node;
        node
    }

    fn query<const MAX: bool>(&self, from: i32, to: i32) -> i64 {
        if from > to || to < 0 || i64::from(from) >= self.size as i64 {
            return identity::<MAX>();
        }
        let from = from.max(0) as usize;
        let end = (to as usize + 1).min(self.size);
        if self.nodes.is_empty() {
            return self.values[from..end]
                .iter()
                .copied()
                .fold(identity::<MAX>(), combine::<MAX>);
        }
        self.query_node::<MAX>(1, 0, self.size, from, end)
    }

    fn query_node<const MAX: bool>(
        &self,
        index: usize,
        start: usize,
        end: usize,
        from: usize,
        to: usize,
    ) -> i64 {
        if from <= start && end <= to {
            let node = self.nodes[index];
            return if MAX { node.max } else { node.min };
        }
        if to <= start || end <= from {
            return identity::<MAX>();
        }

        let middle = start + (end - start) / 2;
        combine::<MAX>(
            self.query_node::<MAX>(2 * index, start, middle, from, to),
            self.query_node::<MAX>(2 * index + 1, middle, end, from, to),
        )
    }
}

fn identity<const MAX: bool>() -> i64 {
    if MAX {
        0
    } else {
        i64::MAX
    }
}

fn combine<const MAX: bool>(left: i64, right: i64) -> i64 {
    if MAX {
        left.max(right)
    } else {
        left.min(right)
    }
}

/// # Safety
/// For nonzero size, values points to size initialized i64s readable for this call.
#[no_mangle]
pub unsafe extern "C" fn tg_statistics_segment_tree_new(
    values: *const i64,
    size: usize,
) -> *const TgStatisticsSegmentTree {
    if size == 0 {
        return ptr::null();
    }
    let values = unsafe { slice::from_raw_parts(values, size) };
    Box::into_raw(Box::new(TgStatisticsSegmentTree::new(values)))
}

/// # Safety
/// A non-null tree must be a live constructor allocation with no outstanding readers.
#[no_mangle]
pub unsafe extern "C" fn tg_statistics_segment_tree_free(tree: *const TgStatisticsSegmentTree) {
    if !tree.is_null() {
        drop(unsafe { Box::from_raw(tree.cast_mut()) });
    }
}

/// # Safety
/// A non-null tree must be a live constructor allocation for this call.
#[no_mangle]
pub unsafe extern "C" fn tg_statistics_segment_tree_max(
    tree: *const TgStatisticsSegmentTree,
    from: i32,
    to: i32,
) -> i64 {
    unsafe { tree.as_ref() }.map_or(0, |tree| tree.query::<true>(from, to))
}

/// # Safety
/// A non-null tree must be a live constructor allocation for this call.
#[no_mangle]
pub unsafe extern "C" fn tg_statistics_segment_tree_min(
    tree: *const TgStatisticsSegmentTree,
    from: i32,
    to: i32,
) -> i64 {
    unsafe { tree.as_ref() }.map_or(i64::MAX, |tree| tree.query::<false>(from, to))
}
