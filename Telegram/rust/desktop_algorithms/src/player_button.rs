/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

#[repr(u32)]
#[derive(Clone, Copy, PartialEq)]
pub enum State {
    Play = 0,
    Pause = 1,
    Cancel = 2,
}

#[repr(C)]
pub struct ShapeSpec {
    radius: f64,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    bar_width: i32,
    state: State,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct Point {
    x: f64,
    y: f64,
}

impl Point {
    fn new(x: f64, y: f64) -> Self {
        Self { x, y }
    }

    fn add(self, other: Self) -> Self {
        Self::new(self.x + other.x, self.y + other.y)
    }

    fn subtract(self, other: Self) -> Self {
        Self::new(self.x - other.x, self.y - other.y)
    }

    fn divide(self, divisor: f64) -> Self {
        Self::new(self.x / divisor, self.y / divisor)
    }

    fn scale(self, factor: f64) -> Self {
        Self::new(self.x * factor, self.y * factor)
    }

    fn normalized(self) -> Self {
        let length = self.x.hypot(self.y);
        if length == 0.0 {
            self
        } else {
            self.divide(length)
        }
    }

    fn near(self, other: Self) -> bool {
        (self.x - other.x).abs() < 0.001 && (self.y - other.y).abs() < 0.001
    }
}

type Quad = [Point; 4];

struct Shape {
    left: Quad,
    right: Quad,
    radius: f64,
}

fn inset_corner(previous: Point, corner: Point, next: Point, radius: f64) -> Point {
    let incoming = corner.subtract(previous).normalized();
    let outgoing = next.subtract(corner).normalized();
    let cosine = incoming.x * outgoing.x + incoming.y * outgoing.y;
    let sine_squared = (1.0 + cosine) / 2.0;
    let sine = if sine_squared < 0.0 {
        0.0
    } else {
        sine_squared
    }
    .sqrt();
    corner.add(
        outgoing
            .subtract(incoming)
            .normalized()
            .scale(radius / sine),
    )
}

fn shape(spec: ShapeSpec) -> Shape {
    let radius = spec.radius;
    let (left, right) = match spec.state {
        State::Play => {
            let left = 0.0 + f64::from(spec.x);
            let top = 0.0 + f64::from(spec.y);
            let right = left + f64::from(spec.width);
            let bottom = top + f64::from(spec.height);
            let first = Point::new(left, top);
            let second = Point::new(right, (top + bottom) / 2.0);
            let third = Point::new(left, bottom);
            let one = inset_corner(third, first, second, radius);
            let two = inset_corner(first, second, third, radius);
            let three = inset_corner(second, third, first, radius);
            let upper = one.add(two).divide(2.0);
            let lower = three.add(two).divide(2.0);
            ([one, upper, lower, three], [upper, two, two, lower])
        }
        State::Pause => {
            let top = f64::from(spec.y) + radius;
            let bottom = f64::from(spec.y + spec.height) - radius;
            let bar = |left| {
                let right = left + f64::from(spec.bar_width) - 2.0 * radius;
                [
                    Point::new(left, top),
                    Point::new(right, top),
                    Point::new(right, bottom),
                    Point::new(left, bottom),
                ]
            };
            let left = f64::from(spec.x) + radius;
            let skip = f64::from(spec.width - spec.bar_width);
            (bar(left), bar(left + skip))
        }
        State::Cancel => {
            let left = f64::from(spec.x) + radius;
            let top = f64::from(spec.y) + radius;
            let right = f64::from(spec.x + spec.width) - radius;
            let bottom = f64::from(spec.y + spec.height) - radius;
            let top_left = Point::new(left, top);
            let top_right = Point::new(right, top);
            let bottom_left = Point::new(left, bottom);
            let bottom_right = Point::new(right, bottom);
            (
                [top_left, top_left, bottom_right, bottom_right],
                [top_right, top_right, bottom_left, bottom_left],
            )
        }
    };
    Shape {
        left,
        right,
        radius,
    }
}

#[repr(C)]
struct Polygon {
    points: Quad,
    count: u32,
}

fn polygon(quad: Quad) -> Polygon {
    let mut points = Quad::default();
    let mut count = 0;
    for point in quad {
        if count == 0 || !point.near(points[count - 1]) {
            points[count] = point;
            count += 1;
        }
    }
    if count > 2 && points[0].near(points[count - 1]) {
        count -= 1;
    }
    Polygon {
        points,
        count: count as u32,
    }
}

#[repr(C)]
pub struct Frame {
    left: Polygon,
    right: Polygon,
    radius: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_button_frame(
    from: ShapeSpec,
    to: ShapeSpec,
    animating: bool,
    progress: f64,
    backward: bool,
) -> Frame {
    let to = shape(to);
    let current = if animating {
        let from = shape(from);
        let ratio = if backward { 1.0 - progress } else { progress };
        let interpolate = |from: Quad, to: Quad| {
            std::array::from_fn(|i| from[i].add(to[i].subtract(from[i]).scale(ratio)))
        };
        Shape {
            left: interpolate(from.left, to.left),
            right: interpolate(from.right, to.right),
            radius: from.radius + (to.radius - from.radius) * ratio,
        }
    } else {
        to
    };
    Frame {
        left: polygon(current.left),
        right: polygon(current.right),
        radius: current.radius,
    }
}

#[repr(u32)]
enum Action {
    Stay = 0,
    Start = 1,
    Reverse = 2,
    Queue = 3,
}

#[repr(C)]
pub struct Transition {
    action: Action,
    from: f64,
    to: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_button_transition(
    animating: bool,
    state: State,
    old_state: State,
    next_state: State,
    backward: bool,
) -> Transition {
    let (action, from, to) = if !animating {
        let action = if state == next_state {
            Action::Stay
        } else {
            Action::Start
        };
        (action, 0.0, 1.0)
    } else if old_state == next_state {
        let (from, to) = if backward { (0.0, 1.0) } else { (1.0, 0.0) };
        (Action::Reverse, from, to)
    } else {
        (Action::Queue, 0.0, 0.0)
    };
    Transition { action, from, to }
}
