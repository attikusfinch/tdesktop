#[derive(Clone, Copy)]
#[repr(C)]
pub struct ThumbnailSize {
    width: i32,
    height: i32,
}

type ScaleThumbnail = extern "C" fn(ThumbnailSize, ThumbnailSize) -> ThumbnailSize;

#[no_mangle]
pub extern "C" fn tg_export_html_thumbnail_size(
    size: ThumbnailSize,
    maximum: ThumbnailSize,
    photo_minimum: ThumbnailSize,
    expand_for_retina: bool,
    scale: ScaleThumbnail,
) -> ThumbnailSize {
    let multiplier = if expand_for_retina { 2 } else { 1 };
    let scaled = if i64::from(size.width) * multiplier > i64::from(maximum.width)
        || i64::from(size.height) * multiplier > i64::from(maximum.height)
    {
        scale(size, maximum)
    } else {
        size
    };
    let width = scaled.width & !1;
    let height = scaled.height & !1;
    if width < photo_minimum.width || height < photo_minimum.height {
        ThumbnailSize {
            width: -1,
            height: -1,
        }
    } else {
        ThumbnailSize { width, height }
    }
}
