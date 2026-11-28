use super::{append_open_tag, borrowed, Write};
use std::ffi::c_void;
use std::mem::MaybeUninit;

#[repr(C)]
pub struct TableCell {
    colspan: i32,
    rowspan: i32,
    alignment: u8,
    vertical_alignment: u8,
    header: bool,
}

fn span(source: i32) -> (i32, i32) {
    const MAX: i32 = 1000;
    (source.clamp(0, MAX), if source > MAX { source } else { 0 })
}

fn alignment_index(alignment: u8) -> usize {
    match alignment {
        1 => 1,
        2 => 2,
        _ => 0,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_table(
    bordered: bool,
    striped: bool,
    compact: bool,
    depth: usize,
    context: *mut c_void,
    write: Write,
) {
    const TABLE_CLASSES: [&[u8]; 8] = [
        b"rich_table",
        b"rich_table bordered",
        b"rich_table striped",
        b"rich_table bordered striped",
        b"rich_table compact",
        b"rich_table bordered compact",
        b"rich_table striped compact",
        b"rich_table bordered striped compact",
    ];
    let index = bordered as usize | (striped as usize) << 1 | (compact as usize) << 2;
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        b"table",
        [(b"class".as_slice(), TABLE_CLASSES[index])],
        depth,
        true,
        false,
    );
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_table_cells(
    cells: *const TableCell,
    count: usize,
    depth: usize,
    sizes: *mut MaybeUninit<usize>,
    context: *mut c_void,
    write: Write,
) {
    const CELL_CLASSES: [[&str; 3]; 3] = [
        [
            "rich_align_left rich_valign_top",
            "rich_align_left rich_valign_middle",
            "rich_align_left rich_valign_bottom",
        ],
        [
            "rich_align_center rich_valign_top",
            "rich_align_center rich_valign_middle",
            "rich_align_center rich_valign_bottom",
        ],
        [
            "rich_align_right rich_valign_top",
            "rich_align_right rich_valign_middle",
            "rich_align_right rich_valign_bottom",
        ],
    ];

    let mut output = Vec::with_capacity(count * (depth + 64));
    for (index, cell) in unsafe { borrowed(cells, count) }.iter().enumerate() {
        let horizontal = alignment_index(cell.alignment);
        let vertical = alignment_index(cell.vertical_alignment);
        let (colspan, source_colspan) = span(cell.colspan);
        let (rowspan, source_rowspan) = span(cell.rowspan);
        let spans = [
            (b"colspan".as_slice(), colspan),
            (b"data-source-colspan".as_slice(), source_colspan),
            (b"data-source-rowspan".as_slice(), source_rowspan),
            (b"rowspan".as_slice(), rowspan),
        ];
        let values = spans.map(|(_, value)| (value != 0).then(|| value.to_string()));
        let attributes = std::iter::once((
            b"class".as_slice(),
            CELL_CLASSES[horizontal][vertical].as_bytes(),
        ))
        .chain(
            spans
                .into_iter()
                .zip(&values)
                .filter_map(|((name, _), value)| {
                    value.as_ref().map(|value| (name, value.as_bytes()))
                }),
        );
        let start = output.len();
        append_open_tag(
            &mut output,
            if cell.header { b"th" } else { b"td" },
            attributes,
            depth,
            true,
            false,
        );
        unsafe { &mut *sizes.add(index) }.write(output.len() - start);
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
