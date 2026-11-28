use std::{ffi::c_void, slice};

// The caller consumes each batch synchronously while its storage is live.
type Output = unsafe extern "C" fn(*mut c_void, *const u32, usize);

unsafe fn input<'a, T>(data: *const T, len: usize) -> &'a [T] {
    if len == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, len) }
    }
}

fn write_text(out: &mut Vec<u32>, text: &[u16]) {
    out.push(text.len() as u32);
    out.extend(text.iter().copied().map(u32::from));
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_clipboard_tsv(
    source: *const u16,
    len: usize,
    max_rows: i32,
    max_columns: i32,
    max_cells: i32,
    max_length: i32,
    context: *mut c_void,
    output: Output,
) {
    let text = unsafe { input(source, len) };
    let (mut rows, mut row, mut field) = (Vec::new(), Vec::new(), Vec::new());
    let (mut quoted, mut truncated, mut cells) = (false, false, 0);
    let mut chars = text.iter().copied().peekable();
    while let Some(ch) = chars.next() {
        match (quoted, ch) {
            (true, 34) if chars.peek() == Some(&34) => {
                chars.next();
            }
            (true, 34) => {
                quoted = false;
                continue;
            }
            (false, 34) if field.is_empty() => {
                quoted = true;
                continue;
            }
            (false, 9 | 10 | 13) => {
                row.push(std::mem::take(&mut field));
                cells += 1;
                if ch == 9 {
                    if cells >= max_cells {
                        truncated = true;
                        break;
                    }
                } else {
                    if ch == 13 && chars.peek() == Some(&10) {
                        chars.next();
                    }
                    rows.push(std::mem::take(&mut row));
                    if rows.len() >= max_rows as usize || cells >= max_cells {
                        truncated |= chars.peek().is_some();
                        break;
                    }
                }
                continue;
            }
            _ => {}
        }
        if field.len() < max_length.max(0) as usize {
            field.push(ch);
        } else {
            truncated = true;
        }
    }
    if !field.is_empty() || !row.is_empty() {
        if cells < max_cells || !field.is_empty() {
            row.push(field);
        }
        rows.push(row);
    }
    let widest = rows.iter().map(Vec::len).max().unwrap_or(0);
    let columns = widest.min(max_columns as usize);
    if columns == 0 || (rows.len() < 2 && columns < 2) {
        return;
    }
    // Header followed by row-major, length-prefixed UTF-16 cells.
    let mut out = vec![
        (truncated || widest > columns) as u32,
        rows.len() as u32,
        columns as u32,
    ];
    for row in rows {
        for index in 0..columns {
            write_text(&mut out, row.get(index).map_or(&[], Vec::as_slice));
        }
    }
    unsafe { output(context, out.as_ptr(), out.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_clipboard_marker(
    session: u64,
    serial: u64,
    context: *mut c_void,
    output: unsafe extern "C" fn(*mut c_void, *const u8, usize),
) {
    let marker = format!("{session}:{serial}");
    unsafe { output(context, marker.as_ptr(), marker.len()) };
}

// Qt supplies character properties for the original UTF-16 code units.
struct Characters(Vec<u8>);

impl Characters {
    fn space(&self, ch: u16) -> bool {
        self.0[ch as usize] & 1 != 0
    }

    fn word(&self, ch: u16) -> bool {
        self.0[ch as usize] & 2 != 0
    }

    fn digit(&self, ch: u16) -> Option<i32> {
        let digit = self.0[ch as usize] >> 2;
        (digit != 0).then(|| i32::from(digit) - 1)
    }

    fn trim<'a>(&self, mut line: &'a [u16]) -> &'a [u16] {
        while line.first().is_some_and(|&ch| self.space(ch)) {
            line = &line[1..];
        }
        while line.last().is_some_and(|&ch| self.space(ch)) {
            line = &line[..line.len() - 1];
        }
        line
    }
}

fn starts(text: &[u16], ascii: &[u8]) -> bool {
    text.len() >= ascii.len()
        && text
            .iter()
            .zip(ascii)
            .all(|(&unit, &byte)| unit == u16::from(byte))
}

fn find(text: &[u16], from: usize, ascii: &[u8]) -> Option<usize> {
    text[from..]
        .windows(ascii.len())
        .position(|window| starts(window, ascii))
        .map(|i| i + from)
}

fn link_url(chars: &Characters, inside: &[u16]) -> Option<Vec<u16>> {
    let url = chars.trim(inside);
    let url = &url[..find(url, 0, b" ").unwrap_or(url.len())];
    if starts(url, b"www.") {
        Some(
            b"https://"
                .iter()
                .copied()
                .map(u16::from)
                .chain(url.iter().copied())
                .collect(),
        )
    } else if find(url, 0, b"://").is_some_and(|i| i > 0) || starts(url, b"mailto:") {
        Some(url.to_vec())
    } else {
        None
    }
}

fn link_close(text: &[u16], mut i: usize) -> Option<usize> {
    let mut depth = 0;
    while i < text.len() {
        match text[i] {
            92 => i += 1,
            40 => depth += 1,
            41 if depth == 0 => return Some(i),
            41 => depth -= 1,
            _ => {}
        }
        i += 1;
    }
    None
}

#[derive(Default)]
struct Text {
    units: Vec<u16>,
    tags: Vec<[u32; 3]>,
}

impl Text {
    fn append(&mut self, units: &[u16], tag: u32) {
        if tag != 0 && !units.is_empty() {
            self.tags
                .push([self.units.len() as u32, units.len() as u32, tag]);
        }
        self.units.extend_from_slice(units);
    }

    fn write(&self, out: &mut Vec<u32>) {
        write_text(out, &self.units);
        out.push(self.tags.len() as u32);
        out.extend(self.tags.iter().flatten().copied());
    }
}

#[derive(Default)]
struct Builder {
    budget: i32,
    marked: bool,
    beyond: bool,
    truncated: bool,
    tags: Vec<(u32, Vec<u16>)>,
    blocks: Vec<Block>,
}

struct Marker {
    syntax: &'static [u8],
    applied: &'static str,
    bounded: bool,
    nested: bool,
    beyond: bool,
}

const MARKERS: [Marker; 8] = [
    Marker {
        syntax: b"***",
        applied: "**",
        bounded: false,
        nested: true,
        beyond: true,
    },
    Marker {
        syntax: b"___",
        applied: "**",
        bounded: true,
        nested: true,
        beyond: true,
    },
    Marker {
        syntax: b"**",
        applied: "**",
        bounded: false,
        nested: false,
        beyond: false,
    },
    Marker {
        syntax: b"__",
        applied: "__",
        bounded: true,
        nested: false,
        beyond: false,
    },
    Marker {
        syntax: b"~~",
        applied: "~~",
        bounded: false,
        nested: false,
        beyond: false,
    },
    Marker {
        syntax: b"||",
        applied: "||",
        bounded: false,
        nested: false,
        beyond: false,
    },
    Marker {
        syntax: b"*",
        applied: "__",
        bounded: true,
        nested: false,
        beyond: true,
    },
    Marker {
        syntax: b"_",
        applied: "__",
        bounded: true,
        nested: false,
        beyond: true,
    },
];

impl Builder {
    fn add_tag(&mut self, parent: u32, added: Vec<u16>) -> u32 {
        self.tags.push((parent, added));
        self.tags.len() as u32
    }

    fn inline(&mut self, chars: &Characters, text: &[u16]) -> Text {
        let mut out = Text::default();
        // Each frame is a recursive inline range and its remaining suffix.
        let mut pending = vec![(text, 0, 0, 0)];
        while let Some((text, tag, mut i, mut literal)) = pending.pop() {
            while i < text.len() {
                let ch = text[i];
                let mut replacement = None;
                match ch {
                    92 if text.get(i + 1).is_some_and(|&next| {
                        next <= 127 && b"\\*_~|`[]()#!-.>".contains(&(next as u8))
                    }) =>
                    {
                        replacement = Some((i + 1, i + 2, i + 2, tag, false, true));
                    }
                    96 => {
                        if let Some(end) = find(text, i + 1, b"`").filter(|&end| end > i + 1) {
                            let added = self.add_tag(tag, vec![96]);
                            replacement = Some((i + 1, end, end + 1, added, false, false));
                        }
                    }
                    60 if find(text, i + 1, b">").is_some_and(|end| end > i + 1) => {
                        let end = find(text, i + 1, b">").unwrap();
                        if let Some(url) = link_url(chars, &text[i + 1..end]) {
                            let added = self.add_tag(tag, url);
                            replacement = Some((i + 1, end, end + 1, added, false, true));
                        }
                    }
                    91 | 33 if ch == 91 || text.get(i + 1) == Some(&91) => {
                        let open = i + usize::from(ch == 33);
                        if let Some(bracket) =
                            find(text, open + 1, b"](").filter(|&end| end > open + 1)
                        {
                            if let Some(end) = link_close(text, bracket + 2) {
                                if let Some(url) = link_url(chars, &text[bracket + 2..end]) {
                                    let added = self.add_tag(tag, url);
                                    replacement =
                                        Some((open + 1, bracket, end + 1, added, true, true));
                                }
                            }
                        }
                    }
                    _ => {
                        for marker in &MARKERS {
                            let size = marker.syntax.len();
                            let start = i + size;
                            if !starts(&text[i..], marker.syntax)
                                || (marker.bounded && i > 0 && chars.word(text[i - 1]))
                                || start >= text.len()
                                || chars.space(text[start])
                            {
                                continue;
                            }
                            let end = (start + 1..=text.len() - size).find(|&end| {
                                starts(&text[end..], marker.syntax)
                                    && !chars.space(text[end - 1])
                                    && !(marker.bounded
                                        && end + size < text.len()
                                        && chars.word(text[end + size]))
                            });
                            if let Some(end) = end {
                                let mut applied =
                                    self.add_tag(tag, marker.applied.encode_utf16().collect());
                                if marker.nested {
                                    applied = self.add_tag(applied, "__".encode_utf16().collect());
                                }
                                replacement =
                                    Some((start, end, end + size, applied, true, marker.beyond));
                                break;
                            }
                        }
                    }
                }
                if let Some((start, end, next, applied, parse, beyond)) = replacement {
                    out.append(&text[literal..i], tag);
                    self.marked = true;
                    self.beyond |= beyond;
                    i = next;
                    literal = next;
                    if parse {
                        pending.push((text, tag, next, next));
                        pending.push((&text[start..end], applied, 0, 0));
                        break;
                    }
                    out.append(&text[start..end], applied);
                } else {
                    i += 1;
                }
            }
            if i == text.len() {
                out.append(&text[literal..], tag);
            }
        }
        out
    }
}

#[derive(Clone, Copy)]
struct ListMarker {
    indent: usize,
    ordered: bool,
    number: i32,
    task: u32,
    content: usize,
}

fn list_marker(chars: &Characters, line: &[u16]) -> Option<ListMarker> {
    let mut item = ListMarker {
        indent: 0,
        ordered: false,
        number: 1,
        task: 0,
        content: 0,
    };
    let mut i = 0;
    while let Some(&ch @ (9 | 32)) = line.get(i) {
        item.indent += if ch == 9 { 4 } else { 1 };
        i += 1;
    }
    match *line.get(i)? {
        45 | 42 | 43 => i += 1,
        ch if chars.digit(ch).is_some() => {
            item.ordered = true;
            item.number = 0;
            for _ in 0..9 {
                let Some(digit) = line.get(i).and_then(|&ch| chars.digit(ch)) else {
                    break;
                };
                item.number = item.number * 10 + digit;
                i += 1;
            }
            if !matches!(line.get(i), Some(46 | 41)) {
                return None;
            }
            i += 1;
        }
        _ => return None,
    }
    if line.get(i) != Some(&32) {
        return None;
    }
    while line.get(i) == Some(&32) {
        i += 1;
    }
    if line.get(i) == Some(&91)
        && line.get(i + 2) == Some(&93)
        && matches!(line.get(i + 3), None | Some(32))
    {
        item.task = match line[i + 1] {
            32 => 1,
            88 | 120 => 2,
            _ => 0,
        };
        if item.task != 0 {
            i += 3;
            while line.get(i) == Some(&32) {
                i += 1;
            }
        }
    }
    item.content = i;
    Some(item)
}

fn divider(line: &[u16]) -> bool {
    matches!(line.first(), Some(45 | 42 | 95))
        && line.iter().all(|ch| *ch == 32 || *ch == line[0])
        && line.iter().filter(|&&ch| ch == line[0]).count() >= 3
}

fn separator(line: &[u16]) -> bool {
    line.contains(&45)
        && line.contains(&124)
        && line.iter().all(|ch| matches!(ch, 45 | 124 | 58 | 32))
}

fn table_row<'a>(chars: &Characters, line: &'a [u16]) -> Vec<&'a [u16]> {
    let line = chars.trim(line);
    let line = line.strip_prefix(&[124]).unwrap_or(line);
    let line = if line.ends_with(&[92, 124]) {
        line
    } else {
        line.strip_suffix(&[124]).unwrap_or(line)
    };
    let mut cells = Vec::new();
    let mut from = 0;
    for i in 0..=line.len() {
        if i == line.len() || (line[i] == 124 && (i == 0 || line[i - 1] != 92)) {
            cells.push(chars.trim(&line[from..i]));
            from = i + 1;
        }
    }
    cells
}

fn table_cell(cell: &[u16]) -> Vec<u16> {
    let mut result = Vec::new();
    let mut i = 0;
    while i < cell.len() && result.len() < 4096 {
        if cell[i..].starts_with(&[92, 124]) {
            i += 1;
        }
        result.push(cell[i]);
        i += 1;
    }
    result
}

fn alignment(separator: &[u16]) -> u32 {
    match (separator.first(), separator.last()) {
        (Some(58), Some(58)) => 1,
        (_, Some(58)) => 2,
        _ => 0,
    }
}

struct Item {
    task: u32,
    text: Text,
    blocks: Vec<usize>,
}

enum Block {
    Paragraph(Text),
    Code(Vec<u16>, Vec<u16>),
    Heading(u32, Text),
    Divider,
    Quote(Text, Vec<usize>),
    Table(Vec<u32>, Vec<Vec<Text>>),
    List(ListMarker, Vec<Item>),
}

impl Builder {
    fn push(&mut self, block: Block) -> usize {
        let index = self.blocks.len();
        self.blocks.push(block);
        index
    }

    fn allot(&mut self) -> bool {
        if self.budget > 0 {
            self.budget -= 1;
            true
        } else {
            self.truncated = true;
            false
        }
    }

    fn lists(&mut self, chars: &Characters, lines: &[&[u16]], i: &mut usize, out: &mut Vec<usize>) {
        let mut stack: Vec<(ListMarker, usize)> = Vec::new();
        while let Some((line, item)) = lines
            .get(*i)
            .and_then(|line| list_marker(chars, line).map(|item| (*line, item)))
        {
            while stack
                .last()
                .is_some_and(|(parent, _)| item.indent < parent.indent)
            {
                stack.pop();
            }
            if stack.last().is_some_and(|(parent, _)| {
                item.indent == parent.indent && item.ordered != parent.ordered
            }) {
                if stack.len() == 1 {
                    break;
                }
                stack.pop();
            }
            if stack
                .last()
                .map_or(true, |(parent, _)| item.indent > parent.indent)
            {
                if !self.allot() {
                    return;
                }
                let list = self.push(Block::List(item, Vec::new()));
                if let Some(&(_, parent)) = stack.last() {
                    let Block::List(_, items) = &mut self.blocks[parent] else {
                        unreachable!()
                    };
                    let owner = items.last_mut().unwrap();
                    if !owner.text.units.is_empty() {
                        let text = std::mem::take(&mut owner.text);
                        let paragraph = self.push(Block::Paragraph(text));
                        let Block::List(_, items) = &mut self.blocks[parent] else {
                            unreachable!()
                        };
                        items.last_mut().unwrap().blocks.push(paragraph);
                    }
                    let Block::List(_, items) = &mut self.blocks[parent] else {
                        unreachable!()
                    };
                    items.last_mut().unwrap().blocks.push(list);
                } else {
                    out.push(list);
                }
                stack.push((item, list));
            }
            let text = self.inline(chars, &line[item.content..]);
            let index = stack.last().unwrap().1;
            let Block::List(_, items) = &mut self.blocks[index] else {
                unreachable!()
            };
            items.push(Item {
                task: item.task,
                text,
                blocks: Vec::new(),
            });
            self.marked = true;
            *i += 1;
        }
    }

    fn parse(&mut self, chars: &Characters, text: &[u16], depth: u8) -> Vec<usize> {
        let lines: Vec<_> = text
            .split(|&ch| ch == 10)
            .map(|line| line.strip_suffix(&[13]).unwrap_or(line))
            .collect();
        let mut out = Vec::new();
        let mut i = 0;
        while i < lines.len() && !self.truncated {
            let line = chars.trim(lines[i]);
            if line.is_empty() {
                i += 1;
                continue;
            }
            let next = lines.get(i + 1).map(|line| chars.trim(line));
            let heading = line.iter().take(6).take_while(|&&ch| ch == 35).count();
            let block = if starts(line, b"```") {
                let language = chars.trim(&line[3..]).to_vec();
                i += 1;
                let from = i;
                while i < lines.len() && !starts(chars.trim(lines[i]), b"```") {
                    i += 1;
                }
                let content = lines[from..i].join(&10);
                i += usize::from(i < lines.len());
                if !self.allot() {
                    break;
                }
                self.marked = true;
                Block::Code(language, content)
            } else if heading > 0 && line.get(heading) == Some(&32) {
                if !self.allot() {
                    break;
                }
                self.marked = true;
                i += 1;
                Block::Heading(
                    heading as u32,
                    self.inline(chars, chars.trim(&line[heading + 1..])),
                )
            } else if divider(line) {
                if !self.allot() {
                    break;
                }
                self.marked = true;
                i += 1;
                Block::Divider
            } else if depth < 8 && line.starts_with(&[62]) {
                let from = i;
                while i < lines.len() && chars.trim(lines[i]).starts_with(&[62]) {
                    i += 1;
                }
                if !self.allot() {
                    break;
                }
                let inner: Vec<_> = lines[from..i]
                    .iter()
                    .map(|line| {
                        let stripped = &chars.trim(line)[1..];
                        stripped.strip_prefix(&[32]).unwrap_or(stripped)
                    })
                    .collect();
                let children = self.parse(chars, &inner.join(&10), depth + 1);
                self.marked = true;
                self.beyond = true;
                if children.len() == 1 {
                    if let Block::Paragraph(text) = &mut self.blocks[children[0]] {
                        let text = std::mem::take(text);
                        out.push(self.push(Block::Quote(text, Vec::new())));
                        continue;
                    }
                }
                Block::Quote(Text::default(), children)
            } else {
                if line.contains(&124) && next.is_some_and(separator) {
                    let header = table_row(chars, line);
                    let separators = table_row(chars, next.unwrap());
                    if header.len() == separators.len() {
                        if !self.allot() {
                            break;
                        }
                        let columns = header.len();
                        let alignments = separators.into_iter().map(alignment).collect();
                        let mut rows = vec![header
                            .into_iter()
                            .map(|cell| self.inline(chars, &table_cell(cell)))
                            .collect()];
                        i += 2;
                        while i < lines.len() && lines[i].contains(&124) {
                            let mut cells = table_row(chars, lines[i]);
                            cells.resize(columns, &[]);
                            rows.push(
                                cells
                                    .into_iter()
                                    .map(|cell| self.inline(chars, &table_cell(cell)))
                                    .collect(),
                            );
                            i += 1;
                        }
                        self.marked = true;
                        out.push(self.push(Block::Table(alignments, rows)));
                        continue;
                    }
                }
                if list_marker(chars, lines[i]).is_some() {
                    self.lists(chars, &lines, &mut i, &mut out);
                    continue;
                }
                if !self.allot() {
                    break;
                }
                let text = self.inline(chars, line);
                i += 1;
                if next.is_some_and(|line| !line.is_empty() && line.iter().all(|&ch| ch == 61)) {
                    self.marked = true;
                    i += 1;
                    Block::Heading(1, text)
                } else {
                    Block::Paragraph(text)
                }
            };
            out.push(self.push(block));
        }
        out
    }
}

// Plain lists can be represented in the compose field. Task items and
// nested block kinds that the field cannot represent require rich editing.
fn carries_structure(blocks: &[Block], roots: &[usize]) -> bool {
    let mut pending = roots.to_vec();
    while let Some(index) = pending.pop() {
        match &blocks[index] {
            Block::Paragraph(_) | Block::Code(..) => {}
            Block::Quote(_, children) => pending.extend(children),
            Block::List(_, items) => {
                for item in items {
                    if item.task != 0 {
                        return true;
                    }
                    pending.extend(&item.blocks);
                }
            }
            _ => return true,
        }
    }
    false
}

fn write_ids(out: &mut Vec<u32>, ids: &[usize]) {
    out.push(ids.len() as u32);
    out.extend(ids.iter().map(|&id| id as u32));
}

impl Block {
    fn write(&self, out: &mut Vec<u32>) {
        match self {
            Self::Paragraph(text) => {
                out.push(0);
                text.write(out);
            }
            Self::Code(language, content) => {
                out.push(1);
                write_text(out, language);
                write_text(out, content);
            }
            Self::Heading(level, text) => {
                out.extend([2, *level]);
                text.write(out);
            }
            Self::Divider => out.push(3),
            Self::Quote(text, children) => {
                out.push(4);
                text.write(out);
                write_ids(out, children);
            }
            Self::Table(alignments, rows) => {
                out.extend([5, alignments.len() as u32, rows.len() as u32]);
                out.extend_from_slice(alignments);
                for cell in rows.iter().flatten() {
                    cell.write(out);
                }
            }
            Self::List(marker, items) => {
                out.extend([
                    6,
                    marker.ordered as u32,
                    marker.number as u32,
                    items.len() as u32,
                ]);
                for item in items {
                    out.push(item.task);
                    item.text.write(out);
                    write_ids(out, &item.blocks);
                }
            }
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_clipboard_markdown(
    source: *const u16,
    properties: *const u8,
    len: usize,
    length_limit: i32,
    budget: i32,
    structure_only: u8,
    context: *mut c_void,
    output: Output,
) {
    if len == 0 || len > 256 * 1024 || len as i32 > length_limit || budget <= 0 {
        return;
    }
    let source = unsafe { input(source, len) };
    let properties = unsafe { input(properties, len) };
    let mut chars = Characters(vec![0; 65536]);
    for (&unit, &property) in source.iter().zip(properties) {
        chars.0[unit as usize] = property;
    }
    let mut builder = Builder {
        budget,
        ..Builder::default()
    };
    let roots = builder.parse(&chars, source, 0);
    if roots.is_empty() || !builder.marked {
        return;
    }
    if structure_only != 0 {
        if carries_structure(&builder.blocks, &roots) {
            let present = [1u32];
            unsafe { output(context, present.as_ptr(), present.len()) };
        }
        return;
    }
    // Flags, parent-linked tag operations, block arena, then root IDs.
    let mut out = vec![
        builder.truncated as u32,
        builder.beyond as u32,
        builder.tags.len() as u32,
    ];
    for (parent, tag) in builder.tags {
        out.push(parent);
        write_text(&mut out, &tag);
    }
    out.push(builder.blocks.len() as u32);
    for block in &builder.blocks {
        block.write(&mut out);
    }
    write_ids(&mut out, &roots);
    unsafe { output(context, out.as_ptr(), out.len()) };
}
