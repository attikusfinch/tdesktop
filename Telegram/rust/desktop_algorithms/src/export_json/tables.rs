use super::{append_container, append_object, borrow, object_key, Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct TableCell {
    text: Bytes,
    colspan: i32,
    rowspan: i32,
    has_colspan: u8,
    has_rowspan: u8,
    header: u8,
    alignment: u8,
    vertical_alignment: u8,
}

fn append_cell(output: &mut Vec<u8>, depth: usize, cell: &TableCell) {
    const ALIGNMENTS: [&[u8]; 3] = [b"left", b"center", b"right"];
    const VERTICAL_ALIGNMENTS: [&[u8]; 3] = [b"top", b"middle", b"bottom"];

    let text = unsafe { borrow(cell.text.data, cell.text.size) };
    let colspan = (cell.has_colspan != 0).then(|| cell.colspan.to_string());
    let rowspan = (cell.has_rowspan != 0).then(|| cell.rowspan.to_string());
    let fields: [(&[u8], Value<'_>); 6] = [
        (b"text", Value::Raw(text)),
        (
            b"colspan",
            Value::Raw(colspan.as_deref().unwrap_or("").as_bytes()),
        ),
        (
            b"rowspan",
            Value::Raw(rowspan.as_deref().unwrap_or("").as_bytes()),
        ),
        (
            b"header",
            Value::Raw(if cell.header != 0 { b"true" } else { b"false" }),
        ),
        (
            b"align",
            Value::String(ALIGNMENTS[usize::from(cell.alignment)]),
        ),
        (
            b"vertical_align",
            Value::String(VERTICAL_ALIGNMENTS[usize::from(cell.vertical_alignment)]),
        ),
    ];
    append_object(output, depth, fields);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_table_rows(
    row_sizes: *const usize,
    row_count: usize,
    cells: *const TableCell,
    cell_count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let rows = unsafe { borrow(row_sizes, row_count) };
    let mut cells = unsafe { borrow(cells, cell_count) };
    let mut output = Vec::new();
    if rows.is_empty() {
        output.extend_from_slice(b"[]");
    } else {
        append_container(&mut output, depth, *b"[]", rows, |output, &size| {
            let (row, rest) = cells.split_at(size);
            cells = rest;
            append_container(output, depth + 1, *b"{}", [row], |output, row| {
                object_key(output, b"cells");
                if row.is_empty() {
                    output.extend_from_slice(b"[]");
                } else {
                    append_container(output, depth + 2, *b"[]", row, |output, cell| {
                        append_cell(output, depth + 3, cell);
                    });
                }
            });
        });
    }
    write(context, output.as_ptr(), output.len());
}
