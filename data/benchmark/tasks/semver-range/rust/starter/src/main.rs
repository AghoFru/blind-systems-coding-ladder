use std::io::{self, BufRead};

fn main() {
    for line in io::stdin().lock().lines() {
        let _line = line.unwrap_or_default();
    }
}
