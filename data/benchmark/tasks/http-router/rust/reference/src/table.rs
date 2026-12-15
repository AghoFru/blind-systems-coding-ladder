use crate::request::LineReader;
use crate::trie::Trie;

/// Reads route lines up to the `---` line. Returns the duplicate error lines.
pub fn load_table(reader: &mut LineReader, trie: &mut Trie) -> Vec<String> {
    let mut errors = Vec::new();
    let mut line_no = 0;
    while let Some(line) = reader.next_line() {
        if line == b"---" {
            break;
        }
        line_no += 1;
        if line.first() == Some(&b'#') {
            continue;
        }
        let fields: Vec<&[u8]> = line
            .split(|&c| c == b' ')
            .filter(|f| !f.is_empty())
            .collect();
        if fields.len() != 4 || fields[0] != b"route" {
            continue;
        }
        if !trie.insert(fields[1], fields[2], fields[3]) {
            errors.push(format!("error: duplicate route {line_no}"));
        }
    }
    errors
}
