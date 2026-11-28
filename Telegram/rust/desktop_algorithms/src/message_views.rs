/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::collections::{BTreeMap, BTreeSet};

const INCREMENT_DELAY: i64 = 1000;
const POLL_PERIOD: i64 = 30_000;
const POLL_LIMIT: usize = 100;

type Peer = usize;
type Id = i64;
type Request = i32;

#[derive(Default)]
struct Poll {
    when: i64,
    // Some(0) reserves a prepared batch until the sender provides its ID.
    request: Option<Request>,
    pending: BTreeSet<Id>,
    sent: BTreeSet<Id>,
    forced: bool,
}

#[derive(Default)]
pub struct ViewsQueues {
    seen: BTreeMap<Peer, BTreeSet<Id>>,
    increments: BTreeMap<Peer, BTreeSet<Id>>,
    increment_requests: BTreeMap<Peer, Request>,
    polls: BTreeMap<Peer, Poll>,
}

#[derive(Default)]
pub struct ViewsPlan {
    batches: Vec<(Peer, Vec<Id>)>,
    delay: i64,
}

fn poll_delay(force: bool) -> i64 {
    if force {
        1
    } else {
        POLL_PERIOD
    }
}

#[no_mangle]
pub extern "C" fn td_views_new() -> *mut ViewsQueues {
    Box::into_raw(Box::default())
}

#[no_mangle]
pub extern "C" fn td_views_free(queues: Box<ViewsQueues>) {
    drop(queues);
}

#[no_mangle]
pub extern "C" fn td_views_increment(queues: &mut ViewsQueues, peer: Peer, id: Id) -> i64 {
    if !queues.seen.entry(peer).or_default().insert(id) {
        return 0;
    }
    let pending = queues.increments.entry(peer).or_default();
    let delay = if pending.is_empty() {
        INCREMENT_DELAY
    } else {
        0
    };
    pending.insert(id);
    delay
}

#[no_mangle]
pub extern "C" fn td_views_forget(queues: &mut ViewsQueues, peer: Peer) {
    queues.seen.remove(&peer);
}

#[no_mangle]
pub extern "C" fn td_views_poll(
    queues: &mut ViewsQueues,
    peer: Peer,
    id: Id,
    force: bool,
    now: i64,
    timer_active: bool,
) -> i64 {
    let poll = queues.polls.entry(peer).or_default();
    if (poll.pending.contains(&id) || poll.sent.contains(&id)) && (!force || poll.forced) {
        return 0;
    }
    poll.pending.insert(id);
    // Force stays set until the peer has no pending work at completion.
    poll.forced |= force;
    let delay = poll_delay(force);
    if poll.request.is_none() && (poll.when == 0 || force) {
        poll.when = now + delay;
    }
    if !timer_active || force {
        delay
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn td_views_prepare(
    queues: &mut ViewsQueues,
    polling: bool,
    now: i64,
) -> *mut ViewsPlan {
    let mut plan = ViewsPlan::default();
    if polling {
        let mut nearest = 0;
        for (&peer, poll) in &mut queues.polls {
            if poll.request.is_some() {
                continue;
            }
            if poll.when <= now {
                assert!(poll.sent.is_empty());
                while poll.sent.len() < POLL_LIMIT {
                    let Some(id) = poll.pending.pop_first() else {
                        break;
                    };
                    poll.sent.insert(id);
                }
                poll.request = Some(0);
                plan.batches
                    .push((peer, poll.sent.iter().copied().collect()));
                if !poll.pending.is_empty() {
                    nearest = now;
                }
            } else if nearest == 0 || nearest > poll.when {
                nearest = poll.when;
            }
        }
        if nearest != 0 {
            plan.delay = (nearest - now).max(1);
        }
    } else {
        queues.increments.retain(|&peer, ids| {
            if queues.increment_requests.contains_key(&peer) {
                return true;
            }
            queues.increment_requests.insert(peer, 0);
            plan.batches
                .push((peer, std::mem::take(ids).into_iter().collect()));
            false
        });
    }
    Box::into_raw(Box::new(plan))
}

#[no_mangle]
pub extern "C" fn td_views_plan_free(plan: Box<ViewsPlan>) {
    drop(plan);
}

#[repr(C)]
pub struct ViewsBatch {
    peer: Peer,
    ids: *const Id,
    count: usize,
}

#[no_mangle]
pub extern "C" fn td_views_batch(plan: &ViewsPlan, index: usize, out: &mut ViewsBatch) -> bool {
    let Some((peer, ids)) = plan.batches.get(index) else {
        return false;
    };
    *out = ViewsBatch {
        peer: *peer,
        ids: ids.as_ptr(),
        count: ids.len(),
    };
    true
}

#[no_mangle]
pub extern "C" fn td_views_plan_delay(plan: &ViewsPlan) -> i64 {
    plan.delay
}

#[no_mangle]
pub extern "C" fn td_views_bind(queues: &mut ViewsQueues, polling: bool, peer: Peer, id: Request) {
    let slot = if polling {
        queues
            .polls
            .get_mut(&peer)
            .unwrap()
            .request
            .as_mut()
            .unwrap()
    } else {
        queues.increment_requests.get_mut(&peer).unwrap()
    };
    assert_eq!(*slot, 0);
    *slot = id;
}

#[no_mangle]
pub extern "C" fn td_views_apply_increment(
    queues: &ViewsQueues,
    peer: Peer,
    id: Request,
    expected: usize,
    actual: usize,
) -> bool {
    expected == actual && queues.increment_requests.get(&peer) == Some(&id)
}

#[no_mangle]
pub extern "C" fn td_views_finish_increment(
    queues: &mut ViewsQueues,
    peer: Peer,
    id: Request,
    release: bool,
    timer_active: bool,
) -> i64 {
    // A successful response with the wrong length leaves the request registered.
    if release && queues.increment_requests.get(&peer) == Some(&id) {
        queues.increment_requests.remove(&peer);
    }
    if !queues.increments.is_empty() && !timer_active {
        INCREMENT_DELAY
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn td_views_has_poll(queues: &ViewsQueues, peer: Peer, id: Request) -> bool {
    queues.polls.get(&peer).and_then(|poll| poll.request) == Some(id)
}

#[no_mangle]
pub extern "C" fn td_views_finish_poll(
    queues: &mut ViewsQueues,
    peer: Peer,
    id: Request,
    now: i64,
    timer_active: bool,
) -> i64 {
    if !td_views_has_poll(queues, peer, id) {
        return 0;
    }
    let poll = queues.polls.get_mut(&peer).unwrap();
    if poll.pending.is_empty() {
        queues.polls.remove(&peer);
        return 0;
    }
    poll.sent.clear();
    poll.request = None;
    let delay = poll_delay(poll.forced);
    poll.when = now + delay;
    if !timer_active || poll.forced {
        delay
    } else {
        0
    }
}
