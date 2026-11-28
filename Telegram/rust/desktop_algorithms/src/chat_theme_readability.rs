use std::{f64::consts::PI, slice};

const ROLES: usize = 6;
const NAMES: usize = 8;
const STEP: f64 = 0.005;
const STEPS: i32 = 160;
const WHITE_TEXT_CONTRAST: f64 = 4.5;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Rgba([i32; 4]);

const KEEP: Rgba = Rgba([0, 0, 0, -1]);

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Color {
    rgba: Rgba,
    red: f64,
    green: f64,
    blue: f64,
}

impl Color {
    fn rgb(r: i32, g: i32, b: i32, qt: &[f64; 256]) -> Self {
        Self {
            rgba: Rgba([r, g, b, 255]),
            red: qt[r as usize],
            green: qt[g as usize],
            blue: qt[b as usize],
        }
    }

    fn with_alpha(mut self, alpha: i32) -> Self {
        self.rgba.0[3] = alpha;
        self
    }

    fn composite(self, under: Self, qt: &[f64; 256]) -> Self {
        let [r, g, b, alpha] = self.rgba.0;
        if alpha == 255 {
            return self;
        }
        let alpha = f64::from(alpha) / 255.0;
        let mix = |a, b| (f64::from(a) * alpha + f64::from(b) * (1.0 - alpha)).round() as i32;
        let [ur, ug, ub, _] = under.rgba.0;
        Self::rgb(mix(r, ur), mix(g, ug), mix(b, ub), qt)
    }

    fn luminance(self) -> f64 {
        fn map(value: f64) -> f64 {
            if value <= 0.03928 {
                value / 12.92
            } else {
                ((value + 0.055) / 1.055).powf(2.4)
            }
        }
        map(self.red) * 0.2126 + map(self.green) * 0.7152 + map(self.blue) * 0.0722
    }

    fn contrast_over(self, under: Self, qt: &[f64; 256]) -> f64 {
        contrast(self.composite(under, qt).luminance(), under.luminance())
    }
}

fn contrast(a: f64, b: f64) -> f64 {
    (a.max(b) + 0.05) / (a.min(b) + 0.05)
}

#[derive(Clone, Copy, Default)]
struct Lab {
    lightness: f64,
    a: f64,
    b: f64,
}

// Keep the arithmetic and gamut search in sync with ui/color_contrast.cpp.
impl Lab {
    fn from_color(color: Color) -> Self {
        fn linear(channel: i32) -> f64 {
            let value = f64::from(channel) / 255.0;
            if value <= 0.04045 {
                value / 12.92
            } else {
                ((value + 0.055) / 1.055).powf(2.4)
            }
        }
        let [r, g, b, _] = color.rgba.0;
        let (r, g, b) = (linear(r), linear(g), linear(b));
        let l = (0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b).cbrt();
        let m = (0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b).cbrt();
        let s = (0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b).cbrt();
        Self {
            lightness: 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
            a: 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            b: 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s,
        }
    }

    fn chroma(self) -> f64 {
        self.a.hypot(self.b)
    }

    fn hue(self) -> f64 {
        let hue = (self.b.atan2(self.a) * 180.0 / PI) % 360.0;
        if hue < 0.0 {
            hue + 360.0
        } else {
            hue
        }
    }

    fn distance(self, other: Self) -> f64 {
        ((self.lightness - other.lightness).powi(2)
            + (self.a - other.a).powi(2)
            + (self.b - other.b).powi(2))
        .sqrt()
    }
}

fn make(lightness: f64, mut chroma: f64, mut hue: f64, nudge: bool, qt: &[f64; 256]) -> Color {
    // Darkened yellows read as olive. Shift them towards amber or green.
    if nudge && (95.0..=125.0).contains(&hue) && lightness < 0.66 {
        let progress = ((0.66 - lightness) / 0.18).min(1.0);
        let target = if hue < 110.0 { 75.0 } else { 140.0 };
        hue += (target - hue) * progress;
    }
    let radians = hue * PI / 180.0;
    let linear_rgb = |chroma| {
        let a = chroma * radians.cos();
        let b = chroma * radians.sin();
        let l = lightness + 0.3963377774 * a + 0.2158037573 * b;
        let m = lightness - 0.1055613458 * a - 0.0638541728 * b;
        let s = lightness - 0.0894841775 * a - 1.2914855480 * b;
        let (l3, m3, s3) = (l * l * l, m * m * m, s * s * s);
        [
            4.0767416621 * l3 - 3.3077115913 * m3 + 0.2309699292 * s3,
            -1.2684380046 * l3 + 2.6097574011 * m3 - 0.3413193965 * s3,
            -0.0041960863 * l3 - 0.7034186147 * m3 + 1.7076147010 * s3,
        ]
    };
    let in_gamut = |chroma| {
        linear_rgb(chroma)
            .into_iter()
            .all(|value| !(value < -1e-4 || value > 1.0 + 1e-4))
    };
    if !in_gamut(chroma) {
        let (mut low, mut high) = (0.0, chroma);
        for _ in 0..30 {
            let middle = (low + high) / 2.0;
            if in_gamut(middle) {
                low = middle;
            } else {
                high = middle;
            }
        }
        chroma = low;
    }
    let [r, g, b] = linear_rgb(chroma).map(|value| {
        let value = value.clamp(0.0, 1.0);
        let srgb = if value <= 0.0031308 {
            12.92 * value
        } else {
            1.055 * value.powf(1.0 / 2.4) - 0.055
        };
        (srgb * 255.0).round() as i32
    });
    Color::rgb(r, g, b, qt)
}

fn ensure_contrast(
    color: Color,
    backgrounds: &[Color],
    floor: f64,
    qt: &[f64; 256],
) -> Option<Color> {
    let ok = |now: Color| {
        !backgrounds
            .iter()
            .any(|&bg| now.contrast_over(bg, qt) < floor)
    };
    if ok(color) {
        return None;
    }
    let lab = Lab::from_color(color);
    let (chroma, hue) = (lab.chroma(), lab.hue());
    let first = backgrounds[0];
    let up = color.composite(first, qt).luminance() >= first.luminance();
    let preferred = if up { 1 } else { -1 };
    let alpha = color.rgba.0[3];
    for direction in [preferred, -preferred] {
        for step in 1..=STEPS {
            let lightness = lab.lightness + f64::from(direction * step) * STEP;
            if !(0.0..=1.0).contains(&lightness) {
                break;
            }
            let now = make(lightness, chroma, hue, true, qt).with_alpha(alpha);
            if ok(now) {
                return Some(now);
            }
        }
        let edge = make(if direction > 0 { 1.0 } else { 0.0 }, chroma, hue, true, qt);
        let mut opacity = alpha;
        while opacity < 255 {
            opacity = (opacity + 8).min(255);
            let now = edge.with_alpha(opacity);
            if ok(now) {
                return Some(now);
            }
        }
    }
    None
}

struct Floors {
    bubble_text: f64,
    text: f64,
    separation: f64,
    selected: [f64; ROLES],
    unselected: [f64; ROLES],
    names: f64,
    names_unselected: f64,
}

impl Floors {
    fn global(dark: bool) -> Self {
        let (separation, roles, names) = if dark {
            (0.10, [3.0, 3.0, 3.0, 3.0, 2.5, 3.0], 3.0)
        } else {
            (0.06, [2.5, 2.2, 1.7, 2.4, 2.0, 1.7], 1.8)
        };
        Self {
            bubble_text: 4.5,
            text: 4.5,
            separation,
            selected: roles,
            unselected: roles,
            names,
            names_unselected: names,
        }
    }

    fn limit_to_reference(&mut self, reference: &SideColors, incoming: bool, qt: &[f64; 256]) {
        let bg = reference.bubble;
        let selected = reference.selected_bubble;
        self.bubble_text = self.bubble_text.min(reference.text.contrast_over(bg, qt));
        self.text = self
            .text
            .min(reference.selected_text.contrast_over(selected, qt));
        self.separation = self
            .separation
            .min(Lab::from_color(selected).distance(Lab::from_color(bg)));
        for i in 0..role_count(incoming) {
            self.selected[i] =
                self.selected[i].min(reference.selected[i].contrast_over(selected, qt));
            self.unselected[i] =
                self.unselected[i].min(reference.unselected[i].contrast_over(bg, qt));
        }
        if incoming {
            for i in 0..NAMES {
                self.names = self
                    .names
                    .min(reference.selected_names[i].contrast_over(selected, qt));
                self.names_unselected = self
                    .names_unselected
                    .min(reference.names[i].contrast_over(bg, qt));
            }
        }
    }
}

fn selected_background(
    stops: &[Color],
    selected: Color,
    text: Color,
    dark: bool,
    floors: &Floors,
    derive: bool,
    qt: &[f64; 256],
) -> Option<Color> {
    let stop_labs: Vec<_> = stops.iter().copied().map(Lab::from_color).collect();
    let ok = |color: Color| {
        if text.contrast_over(color, qt) < floors.text {
            return false;
        }
        let lab = Lab::from_color(color);
        !stop_labs
            .iter()
            .any(|&stop| lab.distance(stop) < floors.separation)
    };
    if !derive && ok(selected) {
        return None;
    }
    let lab = Lab::from_color(selected);
    let (mut lightness, mut chroma, mut hue) = (lab.lightness, lab.chroma(), lab.hue());
    if derive {
        let mut mean = Lab::default();
        let mut lightest: f64 = 0.0;
        for value in &stop_labs {
            mean.lightness += value.lightness;
            mean.a += value.a;
            mean.b += value.b;
            lightest = lightest.max(value.lightness);
        }
        let count = stops.len() as f64;
        mean.lightness /= count;
        mean.a /= count;
        mean.b /= count;
        let mean_chroma = mean.chroma();
        if mean_chroma >= 0.03 {
            chroma = (mean_chroma * 1.15).clamp(0.05, 0.16);
            hue = mean.hue();
        }
        lightness = lightest + 0.08;
    }
    let candidate = |lightness| make(lightness, chroma, hue, dark, qt);
    let original = candidate(lightness);
    let found = if ok(original) {
        Some(original)
    } else {
        (1..=STEPS)
            .flat_map(|step| [1, -1].map(|sign| lightness + f64::from(sign * step) * STEP))
            .filter(|now| (0.05..=0.98).contains(now))
            .map(candidate)
            .find(|&color| ok(color))
    };
    found.map(|color| color.with_alpha(selected.rgba.0[3]))
}

#[repr(C)]
pub struct SideColors {
    bubble: Color,
    selected_bubble: Color,
    text: Color,
    selected_text: Color,
    selected: [Color; ROLES],
    unselected: [Color; ROLES],
    selected_names: [Color; NAMES],
    names: [Color; NAMES],
}

#[repr(C)]
pub struct SideChanges {
    bubble: Rgba,
    selected_bubble: Rgba,
    selected: [Rgba; ROLES],
    unselected: [Rgba; ROLES],
    selected_names: [Rgba; NAMES],
    names: [Rgba; NAMES],
}

fn role_count(incoming: bool) -> usize {
    if incoming {
        ROLES - 1
    } else {
        ROLES
    }
}

fn change(color: Option<Color>) -> Rgba {
    color.map_or(KEEP, |color| color.rgba)
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_readability_side(
    colors: *const SideColors,
    reference: *const SideColors,
    gradient: *const Color,
    count: usize,
    qt_channels: *const [f64; 256],
    dark: bool,
    derive: bool,
    incoming: bool,
    changes: *mut SideChanges,
) {
    let (colors, qt) = unsafe { (&*colors, &*qt_channels) };
    let mut floors = Floors::global(dark);
    if let Some(reference) = unsafe { reference.as_ref() } {
        floors.limit_to_reference(reference, incoming, qt);
    }
    let bubble = if count < 2 {
        ensure_contrast(colors.bubble, &[colors.text], floors.bubble_text, qt)
    } else {
        None
    };
    let solid = [bubble.unwrap_or(colors.bubble)];
    let stops = if count > 1 {
        unsafe { slice::from_raw_parts(gradient, count) }
    } else {
        &solid[..]
    };
    let selected_bubble = selected_background(
        stops,
        colors.selected_bubble,
        colors.selected_text,
        dark,
        &floors,
        derive,
        qt,
    );
    let selected = [selected_bubble.unwrap_or(colors.selected_bubble)];
    let mut result = SideChanges {
        bubble: change(bubble),
        selected_bubble: change(selected_bubble),
        selected: [KEEP; ROLES],
        unselected: [KEEP; ROLES],
        selected_names: [KEEP; NAMES],
        names: [KEEP; NAMES],
    };
    for i in 0..role_count(incoming) {
        result.selected[i] = change(ensure_contrast(
            colors.selected[i],
            &selected,
            floors.selected[i],
            qt,
        ));
    }
    for i in 0..role_count(incoming) {
        result.unselected[i] = change(ensure_contrast(
            colors.unselected[i],
            stops,
            floors.unselected[i],
            qt,
        ));
    }
    if incoming {
        for i in 0..NAMES {
            result.selected_names[i] = change(ensure_contrast(
                colors.selected_names[i],
                &selected,
                floors.names,
                qt,
            ));
            result.names[i] = change(ensure_contrast(
                colors.names[i],
                stops,
                floors.names_unselected,
                qt,
            ));
        }
    }
    unsafe { changes.write(result) };
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_readability_is_dark(background: *const Color) -> bool {
    let background = unsafe { (*background).luminance() };
    let white = 0.2126 + 0.7152 + 0.0722;
    contrast(background, 0.0) < contrast(background, white)
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_readability_name(
    color: *const Color,
    background: *const Color,
    qt_channels: *const [f64; 256],
    dark: bool,
    output: *mut Rgba,
) {
    let (color, background, qt) = unsafe { (*color, *background, &*qt_channels) };
    let result = change(ensure_contrast(
        color,
        &[background],
        Floors::global(dark).names,
        qt,
    ));
    unsafe { output.write(result) };
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_readability_darken(
    colors: *const Color,
    count: usize,
    qt_channels: *const [f64; 256],
    changes: *mut Rgba,
) {
    if count == 0 {
        return;
    }
    let (colors, qt) = unsafe { (slice::from_raw_parts(colors, count), &*qt_channels) };
    let white = Color::rgb(255, 255, 255, qt);
    for (i, &color) in colors.iter().enumerate() {
        let result = if white.contrast_over(color, qt) >= WHITE_TEXT_CONTRAST {
            KEEP
        } else {
            let lab = Lab::from_color(color);
            let (chroma, hue) = (lab.chroma(), lab.hue());
            change(
                (1..=STEPS)
                    .map(|step| {
                        make(
                            lab.lightness - f64::from(step) * STEP,
                            chroma,
                            hue,
                            true,
                            qt,
                        )
                    })
                    .find(|&now| white.contrast_over(now, qt) >= WHITE_TEXT_CONTRAST),
            )
        };
        unsafe { changes.add(i).write(result) };
    }
}
