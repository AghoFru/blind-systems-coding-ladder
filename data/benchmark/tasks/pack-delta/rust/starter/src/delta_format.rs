use crate::bytes::{Reader, Res, Status};
use crate::varint::{varint_decode, varint_encode};

pub const OP_COPY_FLAG: u8 = 0x80;
pub const COPY_OFFSET_BYTES: u32 = 4;
pub const COPY_SIZE_BYTES: u32 = 3;
pub const COPY_SIZE_BITS: u32 = 16;
pub const COPY_MAX_SIZE: u32 = 0x10000;
pub const COPY_ZERO_SIZE: u32 = 1 << (COPY_SIZE_BITS - 1);
pub const INSERT_MAX: usize = 127;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum OpKind {
    Copy,
    Insert,
}

#[derive(Debug, Clone, Copy)]
pub struct DeltaOp<'a> {
    pub kind: OpKind,
    pub offset: u32,
    pub size: u32,
    pub literal: &'a [u8],
}

#[derive(Debug, Clone, Copy)]
pub struct DeltaHeader {
    pub src_size: u32,
    pub dst_size: u32,
}

pub fn delta_write_header(out: &mut Vec<u8>, hdr: DeltaHeader) {
    varint_encode(out, hdr.src_size);
    varint_encode(out, hdr.dst_size);
}

pub fn delta_read_header(r: &mut Reader) -> Res<DeltaHeader> {
    let src_size = varint_decode(r)?;
    let dst_size = varint_decode(r)?;
    Ok(DeltaHeader { src_size, dst_size })
}

/// Appends one copy op. A size of COPY_MAX_SIZE is written with no size bytes.
pub fn delta_write_copy(out: &mut Vec<u8>, offset: u32, size: u32) {
    let cmd_pos = out.len();
    let mut cmd = OP_COPY_FLAG;
    out.push(0);
    for i in 0..COPY_OFFSET_BYTES {
        let byte = (offset >> (8 * i)) as u8;
        if byte != 0 {
            cmd |= 1u8 << i;
            out.push(byte);
        }
    }
    if size != COPY_MAX_SIZE {
        for i in 0..COPY_SIZE_BYTES {
            let byte = (size >> (8 * i)) as u8;
            if byte != 0 {
                cmd |= 0x10u8 << i;
                out.push(byte);
            }
        }
    }
    out[cmd_pos] = cmd;
}

/// Appends insert ops for the literal bytes, in chunks of at most INSERT_MAX.
pub fn delta_write_insert(out: &mut Vec<u8>, data: &[u8]) {
    for chunk in data.chunks(INSERT_MAX) {
        out.push(chunk.len() as u8);
        out.extend_from_slice(chunk);
    }
}

fn read_copy<'a>(r: &mut Reader<'a>, cmd: u8) -> Res<DeltaOp<'a>> {
    let mut offset: u32 = 0;
    let mut size: u32 = 0;
    for i in 0..COPY_OFFSET_BYTES {
        if cmd & (1u8 << i) != 0 {
            offset |= u32::from(r.u8()?) << (8 * i);
        }
    }
    for i in 0..COPY_SIZE_BYTES {
        if cmd & (0x10u8 << i) != 0 {
            size |= u32::from(r.u8()?) << (8 * i);
        }
    }
    if size == 0 {
        size = COPY_ZERO_SIZE;
    }
    Ok(DeltaOp {
        kind: OpKind::Copy,
        offset,
        size,
        literal: &[],
    })
}

pub fn delta_read_op<'a>(r: &mut Reader<'a>) -> Res<DeltaOp<'a>> {
    let cmd = r.u8()?;
    if cmd & OP_COPY_FLAG != 0 {
        return read_copy(r, cmd);
    }
    if cmd == 0 {
        return Err(Status::BadOpcode);
    }
    let literal = r.take(usize::from(cmd))?;
    Ok(DeltaOp {
        kind: OpKind::Insert,
        offset: 0,
        size: u32::from(cmd),
        literal,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn header_round_trip() {
        let mut out = Vec::new();
        delta_write_header(
            &mut out,
            DeltaHeader {
                src_size: 5,
                dst_size: 300,
            },
        );
        let mut r = Reader::new(&out);
        let h = delta_read_header(&mut r).unwrap();
        assert_eq!((h.src_size, h.dst_size), (5, 300));
    }

    #[test]
    fn insert_chunks() {
        let mut out = Vec::new();
        delta_write_insert(&mut out, &[7u8; 130]);
        assert_eq!(out[0], 127);
        assert_eq!(out[128], 3);
        assert_eq!(out.len(), 132);
    }

    #[test]
    fn small_copy() {
        let mut out = Vec::new();
        delta_write_copy(&mut out, 0x0102, 0x20);
        assert_eq!(out, vec![0x80 | 0x01 | 0x02 | 0x10, 0x02, 0x01, 0x20]);
    }
}
