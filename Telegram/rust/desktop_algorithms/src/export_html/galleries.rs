use super::borrowed;

#[derive(Clone, Copy)]
#[repr(C)]
pub struct GallerySize {
    width: i32,
    height: i32,
}

#[derive(Clone, Copy)]
#[repr(C)]
pub struct GalleryRect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

impl GalleryRect {
    fn is_null(self) -> bool {
        self.width == 0 && self.height == 0
    }

    fn united(self, other: Self) -> Self {
        if self.is_null() {
            return other;
        }
        if other.is_null() {
            return self;
        }

        let end_x = self.x + self.width;
        let end_y = self.y + self.height;
        let other_end_x = other.x + other.width;
        let other_end_y = other.y + other.height;
        let x = self.x.min(end_x).min(other.x.min(other_end_x));
        let y = self.y.min(end_y).min(other.y.min(other_end_y));
        Self {
            x,
            y,
            width: self.x.max(end_x).max(other.x.max(other_end_x)) - x,
            height: self.y.max(end_y).max(other.y.max(other_end_y)) - y,
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_collage(
    layout: *mut GalleryRect,
    layout_count: usize,
    item_count: usize,
    size: *mut GallerySize,
) -> bool {
    if layout_count != item_count || item_count == 0 {
        return false;
    }
    let layout = unsafe { std::slice::from_raw_parts_mut(layout, layout_count) };
    let full = layout.iter().copied().fold(
        GalleryRect {
            x: 0,
            y: 0,
            width: 0,
            height: 0,
        },
        GalleryRect::united,
    );
    if full.width <= 0 || full.height <= 0 {
        return false;
    }
    unsafe {
        size.write(GallerySize {
            width: full.width,
            height: full.height,
        });
    }
    for part in layout {
        part.x -= full.x;
        part.y -= full.y;
    }
    true
}

#[repr(C)]
pub struct SlideshowPlan {
    size: GallerySize,
    count: usize,
    controls: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_slideshow(
    sizes: *const GallerySize,
    count: usize,
    plan: *mut SlideshowPlan,
) -> bool {
    let sizes = unsafe { borrowed(sizes, count) };
    let Some((&first, rest)) = sizes.split_first() else {
        return false;
    };
    let mut widest = first;
    for &size in rest {
        if i64::from(size.width) * i64::from(widest.height)
            > i64::from(widest.width) * i64::from(size.height)
        {
            widest = size;
        }
    }
    unsafe {
        plan.write(SlideshowPlan {
            size: widest,
            count,
            controls: count > 1,
        });
    }
    true
}
