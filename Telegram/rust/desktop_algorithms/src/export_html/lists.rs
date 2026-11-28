use super::{borrowed, Bytes};
use std::{ffi::c_char, ptr};

#[repr(C)]
pub struct ListItemInput {
    has_marker_text: bool,
    blocks: bool,
    task: bool,
    checked: bool,
}

#[repr(C)]
pub struct ListPlan {
    tag: *const c_char,
    kind: *const c_char,
    type_attribute: *const c_char,
}

#[repr(C)]
pub struct ListItemPlan {
    classes: *const c_char,
    content_kind: *const c_char,
    content_tag: *const c_char,
    marker_class: *const c_char,
    aria_checked: *const c_char,
    task_glyph: *const c_char,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_list(
    ordered: bool,
    list_type: Bytes,
    items: *const ListItemInput,
    count: usize,
    list_plan: *mut ListPlan,
    item_plans: *mut ListItemPlan,
) {
    let (tag, kind) = if ordered {
        (c"ol", c"ordered-list")
    } else {
        (c"ul", c"list")
    };
    let type_attribute = if ordered && !list_type.data.is_null() {
        match unsafe { list_type.read() } {
            [b'1' | b'a' | b'A' | b'i' | b'I'] => c"type".as_ptr(),
            _ => c"data-list-type".as_ptr(),
        }
    } else {
        ptr::null()
    };
    unsafe {
        list_plan.write(ListPlan {
            tag: tag.as_ptr(),
            kind: kind.as_ptr(),
            type_attribute,
        });
    }

    let items = unsafe { borrowed(items, count) };
    for (index, item) in items.iter().enumerate() {
        let (content_kind, content_tag) = if item.blocks {
            (c"blocks", c"div")
        } else {
            (c"text", c"span")
        };
        let (classes, marker_class, aria_checked, task_glyph) = if item.task {
            let (checked, glyph) = if item.checked {
                (c"true", c"☑")
            } else {
                (c"false", c"☐")
            };
            (
                c"rich_list_item rich_task_item",
                c"rich_task_marker".as_ptr(),
                checked.as_ptr(),
                glyph.as_ptr(),
            )
        } else if ordered && item.has_marker_text {
            (
                c"rich_list_item rich_order_item",
                c"rich_order_marker".as_ptr(),
                ptr::null(),
                ptr::null(),
            )
        } else {
            (c"rich_list_item", ptr::null(), ptr::null(), ptr::null())
        };
        unsafe {
            item_plans.add(index).write(ListItemPlan {
                classes: classes.as_ptr(),
                content_kind: content_kind.as_ptr(),
                content_tag: content_tag.as_ptr(),
                marker_class,
                aria_checked,
                task_glyph,
            });
        }
    }
}
