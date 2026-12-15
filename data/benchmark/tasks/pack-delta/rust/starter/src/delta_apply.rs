use crate::bytes::{Reader, Res, Status, MAX_BUFFER_BYTES};
use crate::delta_format::{delta_read_header, delta_read_op, DeltaOp, OpKind};

fn check_copy(op: &DeltaOp, src_len: usize) -> Res<()> {
    if u64::from(op.offset) + u64::from(op.size) > src_len as u64 {
        return Err(Status::CopyRange);
    }
    Ok(())
}

/// Applies a delta to src and returns the result.
pub fn delta_apply(src: &[u8], delta: &[u8]) -> Res<Vec<u8>> {
    let mut r = Reader::new(delta);
    let hdr = delta_read_header(&mut r)?;
    if hdr.src_size as usize != src.len() {
        return Err(Status::SrcSize);
    }
    if hdr.dst_size as usize > MAX_BUFFER_BYTES {
        return Err(Status::TooLarge);
    }
    let mut out: Vec<u8> = Vec::with_capacity(hdr.dst_size as usize);
    while r.remaining() > 0 {
        let op = delta_read_op(&mut r)?;
        if out.len() as u64 + u64::from(op.size) > u64::from(hdr.dst_size) {
            return Err(Status::OutOverflow);
        }
        if op.kind == OpKind::Copy {
            check_copy(&op, src.len())?;
            let start = op.offset as usize;
            out.extend_from_slice(&src[start..start + op.size as usize]);
        } else {
            out.extend_from_slice(op.literal);
        }
    }
    if out.len() != hdr.dst_size as usize {
        return Err(Status::DstSize);
    }
    Ok(out)
}

/// Appends a text listing of the header and ops, one per line. Lines written before
/// an error stay in out.
pub fn delta_list_ops(delta: &[u8], out: &mut Vec<u8>) -> Res<()> {
    let mut r = Reader::new(delta);
    let hdr = delta_read_header(&mut r)?;
    out.extend_from_slice(format!("header src={} dst={}\n", hdr.src_size, hdr.dst_size).as_bytes());
    while r.remaining() > 0 {
        let op = delta_read_op(&mut r)?;
        let line = if op.kind == OpKind::Copy {
            format!("copy off={} size={}\n", op.offset, op.size)
        } else {
            format!("insert len={}\n", op.size)
        };
        out.extend_from_slice(line.as_bytes());
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn literal_only() {
        let delta = [0, 3, 3, b'a', b'b', b'c'];
        assert_eq!(delta_apply(&[], &delta), Ok(b"abc".to_vec()));
    }

    #[test]
    fn errors() {
        assert_eq!(delta_apply(&[1], &[0, 0]), Err(Status::SrcSize));
        assert_eq!(delta_apply(&[], &[0, 1]), Err(Status::DstSize));
        assert_eq!(delta_apply(&[], &[0, 1, 0]), Err(Status::BadOpcode));
    }
}
