use crate::exec::ExecResult;

/// Renders a result the way the REPL prints it, without a trailing newline.
pub fn format_result(res: &ExecResult) -> String {
    let (columns, rows) = match res {
        ExecResult::Message(m) => return m.clone(),
        ExecResult::Query { columns, rows } => (columns, rows),
    };
    // Cells hold one char per byte, so the char count is the byte width.
    let mut widths: Vec<usize> = columns.iter().map(|n| n.chars().count()).collect();
    let mut cells: Vec<Vec<String>> = Vec::new();
    for row in rows {
        let line: Vec<String> = row.iter().map(|v| v.to_string()).collect();
        for (w, c) in widths.iter_mut().zip(&line) {
            *w = (*w).max(c.chars().count());
        }
        cells.push(line);
    }
    let mut lines = vec![format_line(columns, &widths)];
    let dashes: Vec<String> = widths.iter().map(|&w| "-".repeat(w)).collect();
    lines.push(dashes.join("-+-"));
    for row in &cells {
        lines.push(format_line(row, &widths));
    }
    let noun = if rows.len() == 1 { "row" } else { "rows" };
    lines.push(format!("({} {})", rows.len(), noun));
    lines.join("\n")
}

/// Pads each cell to its column width and joins them with " | ".
fn format_line(cells: &[String], widths: &[usize]) -> String {
    let padded: Vec<String> = cells
        .iter()
        .zip(widths)
        .map(|(c, &w)| format!("{}{}", c, " ".repeat(w.saturating_sub(c.chars().count()))))
        .collect();
    padded.join(" | ").trim_end_matches(' ').to_string()
}
