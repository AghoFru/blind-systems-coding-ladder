use std::io::Read;

fn main() {
    let mut data = Vec::new();
    let _ = std::io::stdin().read_to_end(&mut data);
}
