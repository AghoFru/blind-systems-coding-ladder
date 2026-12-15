use crate::bytes::Res;
use crate::checksum::block_hash;
use crate::delta_format::{
    delta_write_copy, delta_write_header, delta_write_insert, DeltaHeader, COPY_MAX_SIZE,
};

pub const BLOCK_SIZE: usize = 16;
pub const HASH_BUCKETS: usize = 4096;
pub const MAX_CHAIN: usize = 16;

struct BlockIndex {
    head: Vec<i32>,
    next: Vec<i32>,
}

fn bucket_of(block: &[u8]) -> usize {
    block_hash(&block[..BLOCK_SIZE]) as usize % HASH_BUCKETS
}

/// Blocks sit at multiples of BLOCK_SIZE. Inserting from the last block to the
/// first leaves each chain in ascending offset order.
fn index_build(src: &[u8]) -> BlockIndex {
    let blocks = src.len() / BLOCK_SIZE;
    let mut ix = BlockIndex {
        head: vec![-1; HASH_BUCKETS],
        next: vec![-1; blocks + 1],
    };
    for b in (0..blocks).rev() {
        let bucket = bucket_of(&src[b * BLOCK_SIZE..]);
        ix.next[b] = ix.head[bucket];
        ix.head[bucket] = b as i32;
    }
    ix
}

fn match_len(a: &[u8], b: &[u8]) -> usize {
    let limit = a.len().min(b.len()).min(COPY_MAX_SIZE as usize);
    let mut n = 0;
    while n < limit && a[n] == b[n] {
        n += 1;
    }
    n
}

/// Returns the longest match at dst and its offset, preferring the lowest offset on ties.
fn find_match(ix: &BlockIndex, src: &[u8], dst: &[u8]) -> Option<(usize, u32)> {
    if dst.len() < BLOCK_SIZE {
        return None;
    }
    let mut best = 0;
    let mut best_offset = 0u32;
    let mut cand = ix.head[bucket_of(dst)];
    let mut tries = 0;
    while cand >= 0 && tries < MAX_CHAIN {
        let pos = cand as usize * BLOCK_SIZE;
        let len = match_len(&src[pos..], dst);
        if len > best {
            best = len;
            best_offset = pos as u32;
        }
        cand = ix.next[cand as usize];
        tries += 1;
    }
    if best >= BLOCK_SIZE {
        Some((best, best_offset))
    } else {
        None
    }
}

/// Builds a delta that turns src into dst. The output is deterministic.
pub fn delta_encode(src: &[u8], dst: &[u8], out: &mut Vec<u8>) -> Res<()> {
    let hdr = DeltaHeader {
        src_size: src.len() as u32,
        dst_size: dst.len() as u32,
    };
    delta_write_header(out, hdr);
    let ix = index_build(src);
    let mut pos = 0;
    let mut pending = 0;
    while pos < dst.len() {
        let Some((len, offset)) = find_match(&ix, src, &dst[pos..]) else {
            pos += 1;
            continue;
        };
        if pos > pending {
            delta_write_insert(out, &dst[pending..pos]);
        }
        delta_write_copy(out, offset, len as u32);
        pos += len;
        pending = pos;
    }
    if pos > pending {
        delta_write_insert(out, &dst[pending..pos]);
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn identical_small_buffers() {
        let data: Vec<u8> = (0..40u8).collect();
        let mut out = Vec::new();
        delta_encode(&data, &data, &mut out).unwrap();
        assert_eq!(out, vec![40, 40, 0x90, 40]);
    }

    #[test]
    fn empty_inputs() {
        let mut out = Vec::new();
        delta_encode(&[], &[], &mut out).unwrap();
        assert_eq!(out, vec![0, 0]);
    }
}
