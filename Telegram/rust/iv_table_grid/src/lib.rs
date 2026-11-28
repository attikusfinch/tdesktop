//! Instant View table placement, ported from Telegram Desktop f799b4f.
//! Coordinates are half-open. Input rows retain their original cell indices.
mod ffi;

pub type Occupancy = Vec<Vec<bool>>;
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct CellSpan {
    pub rowspan: i32,
    pub colspan: i32,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct CellReference {
    pub row_index: usize,
    pub cell_index: usize,
    pub row_from: i32,
    pub row_till: i32,
    pub column_from: i32,
    pub column_till: i32,
}
#[derive(Default, Debug, PartialEq, Eq)]
pub struct Grid {
    pub cells: Vec<CellReference>,
    pub occupancy: Occupancy,
    pub row_count: i32,
    pub column_count: i32,
}
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Limits {
    pub max_rows: i32,
    pub max_columns: i32,
    pub max_cells: i64,
}
pub fn normalize_table_span(span: i32) -> i32 {
    span.max(1)
}
pub fn clamp_table_rowspan(span: i32, row: i32, count: i32) -> i32 {
    if row < 0 || row >= count {
        0
    } else {
        normalize_table_span(span).min(count - row)
    }
}
pub fn clamp_table_colspan(span: i32, column: i32, count: i32) -> i32 {
    clamp_table_rowspan(span, column, count)
}
fn bounds(o: &Occupancy, r: i32, c: i32, rs: i32, cs: i32) -> Option<(usize, usize)> {
    if r < 0 || c < 0 || rs <= 0 || cs <= 0 || r as usize >= o.len() {
        return None;
    }
    Some((
        (i64::from(r) + i64::from(rs)).min(o.len() as i64) as usize,
        (i64::from(c) + i64::from(cs)).min(i64::from(i32::MAX)) as usize,
    ))
}
pub fn can_occupy_table_slots(o: &Occupancy, r: i32, c: i32, rs: i32, cs: i32) -> bool {
    let Some((end, col)) = bounds(o, r, c, rs, cs) else {
        return false;
    };
    o[r as usize..end]
        .iter()
        .all(|row| row.iter().take(col).skip(c as usize).all(|v| !v))
}
pub fn first_available_table_column(o: &Occupancy, r: i32, rs: i32, cs: i32, max: i32) -> i32 {
    if r < 0 || r as usize >= o.len() || rs <= 0 || cs <= 0 {
        return -1;
    }
    (0..max)
        .find(|&c| can_occupy_table_slots(o, r, c, rs, clamp_table_colspan(cs, c, max)))
        .unwrap_or(-1)
}
pub fn mark_table_slots(o: &mut Occupancy, r: i32, c: i32, rs: i32, cs: i32) {
    let Some((end, col)) = bounds(o, r, c, rs, cs) else {
        return;
    };
    for row in &mut o[r as usize..end] {
        row.resize(row.len().max(col), false);
        row[c as usize..col].fill(true);
    }
}
pub fn table_grid_column_count(o: &Occupancy) -> i32 {
    o.iter().map(|r| r.len() as i32).max().unwrap_or(0)
}
/// Saturates widths at i32::MAX where the original signed C++ sum would overflow.
pub fn table_max_columns(rows: &[Vec<CellSpan>]) -> i32 {
    max_columns(rows)
}
fn max_columns(rows: &[impl AsRef<[CellSpan]>]) -> i32 {
    rows.iter()
        .map(|r| {
            r.as_ref().iter().fold(0i32, |n, c| {
                n.saturating_add(normalize_table_span(c.colspan))
            })
        })
        .max()
        .unwrap_or(0)
}
/// Unbounded variant still bounds columns by the widest input row.
pub fn build_table_grid(rows: &[Vec<CellSpan>]) -> Grid {
    build_grid_unlimited(rows)
}
fn build_grid_unlimited(rows: &[impl AsRef<[CellSpan]>]) -> Grid {
    build_grid(
        rows,
        Limits {
            max_rows: i32::MAX,
            max_columns: max_columns(rows),
            max_cells: i64::MAX,
        },
    )
}
/// Budget counts occupied slots, not source cells. Rejected cells do not stop scanning.
pub fn build_table_grid_with_limits(rows: &[Vec<CellSpan>], limits: Limits) -> Grid {
    build_grid(rows, limits)
}
pub fn build_grid(rows: &[impl AsRef<[CellSpan]>], limits: Limits) -> Grid {
    let count = rows.len().min(limits.max_rows.max(0) as usize);
    let mut grid = Grid {
        row_count: count as i32,
        occupancy: vec![vec![]; count],
        ..Grid::default()
    };
    let mut used = 0i64;
    for (r, row) in rows.iter().take(count).enumerate() {
        for (i, cell) in row.as_ref().iter().enumerate() {
            let rs = clamp_table_rowspan(cell.rowspan, r as i32, count as i32);
            let c = first_available_table_column(
                &grid.occupancy,
                r as i32,
                rs,
                normalize_table_span(cell.colspan),
                limits.max_columns,
            );
            if c < 0 {
                continue;
            }
            let cs = clamp_table_colspan(cell.colspan, c, limits.max_columns);
            let growth = i64::from(rs) * i64::from(cs);
            if growth > limits.max_cells || used + growth > limits.max_cells {
                continue;
            }
            grid.cells.push(CellReference {
                row_index: r,
                cell_index: i,
                row_from: r as i32,
                row_till: r as i32 + rs,
                column_from: c,
                column_till: c + cs,
            });
            mark_table_slots(&mut grid.occupancy, r as i32, c, rs, cs);
            used += growth;
        }
    }
    grid.column_count = table_grid_column_count(&grid.occupancy);
    grid
}
#[cfg(test)]
mod tests {
    use super::*;
    fn c(r: i32, c: i32) -> CellSpan {
        CellSpan {
            rowspan: r,
            colspan: c,
        }
    }
    #[test]
    fn normalization_and_bounds() {
        assert_eq!(normalize_table_span(i32::MIN), 1);
        assert_eq!(clamp_table_rowspan(i32::MAX, 1, 3), 2);
        assert_eq!(clamp_table_colspan(3, -1, 5), 0);
        assert!(!can_occupy_table_slots(&vec![], 0, 0, 1, 1));
    }
    #[test]
    fn collisions_and_clipping() {
        let g = build_table_grid(&[vec![c(2, 1), c(1, 1)], vec![c(1, 2), c(1, 1)]]);
        assert_eq!(g.column_count, 3);
        assert_eq!(g.cells[2].column_from, 1);
        assert_eq!(g.cells[2].column_till, 3);
        assert_eq!(g.cells.len(), 3);
    }
    #[test]
    fn budget_skips_then_continues() {
        let g = build_table_grid_with_limits(
            &[vec![c(2, 2), c(1, 1)], vec![]],
            Limits {
                max_rows: 2,
                max_columns: 3,
                max_cells: 1,
            },
        );
        assert_eq!(g.cells.len(), 1);
        assert_eq!(g.cells[0].cell_index, 1);
        assert_eq!(g.occupancy, vec![vec![true], vec![]]);
    }
    #[test]
    fn negative_limits_and_empty() {
        assert_eq!(build_table_grid(&[]), Grid::default());
        let g = build_table_grid_with_limits(
            &[vec![c(1, 1)]],
            Limits {
                max_rows: -1,
                max_columns: 4,
                max_cells: 4,
            },
        );
        assert_eq!(g, Grid::default());
    }
    #[test]
    fn ragged_helpers() {
        let mut o = vec![vec![false, true], vec![]];
        assert!(!can_occupy_table_slots(&o, 0, 0, 2, 2));
        assert_eq!(first_available_table_column(&o, 0, 2, 2, 3), 2);
        mark_table_slots(&mut o, 1, 2, i32::MAX, 1);
        assert_eq!(o[1], vec![false, false, true]);
    }
}
