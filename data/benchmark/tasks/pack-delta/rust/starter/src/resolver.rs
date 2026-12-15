use crate::bytes::{Res, Status};
use crate::delta_apply::delta_apply;
use crate::pack::{ObjKind, Pack};

pub const MAX_CHAIN_DEPTH: usize = 50;

/// Number of delta links between object idx and its raw root.
pub fn resolve_depth(p: &Pack, mut idx: usize) -> usize {
    let mut depth = 0;
    while let Some(base) = p.objs[idx].base {
        depth += 1;
        idx = base;
    }
    depth
}

/// Resolves object idx to its content.
pub fn resolve_object(p: &Pack, idx: usize) -> Res<Vec<u8>> {
    let mut chain: Vec<usize> = Vec::new();
    let mut cur = idx;
    while p.objs[cur].kind == ObjKind::Delta {
        if chain.len() >= MAX_CHAIN_DEPTH {
            return Err(Status::TooDeep);
        }
        chain.push(cur);
        cur = p.objs[cur].base.ok_or(Status::UnknownBase)?;
    }
    let mut acc = p.objs[cur].payload.clone();
    for &link in chain.iter().rev() {
        acc = delta_apply(&acc, &p.objs[link].payload)?;
    }
    Ok(acc)
}

/// Resolves every object in insertion order. On failure returns the object index and status.
pub fn resolve_verify(p: &Pack) -> Result<(), (usize, Status)> {
    for i in 0..p.objs.len() {
        let data = resolve_object(p, i).map_err(|st| (i, st))?;
        if data.len() != p.objs[i].size as usize {
            return Err((i, Status::DstSize));
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn single_delta() {
        let mut p = Pack::new();
        p.add_raw("r", b"").unwrap();
        p.add_delta("d", "r", &[0, 3, 3, b'a', b'b', b'c']).unwrap();
        assert_eq!(resolve_depth(&p, 1), 1);
        assert_eq!(resolve_object(&p, 1), Ok(b"abc".to_vec()));
        assert_eq!(resolve_verify(&p), Ok(()));
    }
}
