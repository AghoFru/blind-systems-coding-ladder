use crate::lexer::{ByteSet, Lexer, ReError, TokKind, Token};

pub enum Node {
    Empty,
    Set(ByteSet),
    Cat(Box<Node>, Box<Node>),
    Alt(Box<Node>, Box<Node>),
    Repeat { body: Box<Node>, min: u32, max: Option<u32> },
    Bol,
    Eol,
}

struct Parser<'a> {
    lx: Lexer<'a>,
    tok: Token,
}

fn fail<T>(reason: &'static str, pos: usize) -> Result<T, ReError> {
    Err(ReError { reason, pos })
}

fn is_quant(k: TokKind) -> bool {
    matches!(k, TokKind::Star | TokKind::Plus | TokKind::Quest | TokKind::Repeat)
}

impl<'a> Parser<'a> {
    fn advance(&mut self) -> Result<(), ReError> {
        self.tok = self.lx.next_token()?;
        Ok(())
    }

    /// The current token is a quantifier that applies to atom.
    fn apply_quant(&mut self, atom: Node) -> Result<Node, ReError> {
        let (min, max) = match self.tok.kind {
            TokKind::Star => (0, None),
            TokKind::Plus => (1, None),
            TokKind::Quest => (0, Some(1)),
            _ => (self.tok.min, self.tok.max),
        };
        self.advance()?;
        if is_quant(self.tok.kind) {
            return fail("nothing to repeat", self.tok.pos);
        }
        Ok(Node::Repeat { body: Box::new(atom), min, max })
    }

    /// Parses one atom and consumes it. The flag is true for ^ and $.
    fn parse_atom(&mut self) -> Result<(Node, bool), ReError> {
        match self.tok.kind {
            TokKind::Set => {
                let n = Node::Set(self.tok.set);
                self.advance()?;
                Ok((n, false))
            }
            TokKind::Bol | TokKind::Eol => {
                let n = if self.tok.kind == TokKind::Bol { Node::Bol } else { Node::Eol };
                self.advance()?;
                Ok((n, true))
            }
            TokKind::LParen => {
                let open = self.tok.pos;
                self.advance()?;
                let inner = self.parse_alt()?;
                if self.tok.kind != TokKind::RParen {
                    return fail("unmatched (", open);
                }
                self.advance()?;
                Ok((inner, false))
            }
            _ => fail("nothing to repeat", self.tok.pos),
        }
    }

    fn parse_cat(&mut self) -> Result<Node, ReError> {
        let mut left: Option<Node> = None;
        while !matches!(self.tok.kind, TokKind::Pipe | TokKind::RParen | TokKind::End) {
            let (mut atom, anchor) = self.parse_atom()?;
            if is_quant(self.tok.kind) {
                if anchor {
                    return fail("nothing to repeat", self.tok.pos);
                }
                atom = self.apply_quant(atom)?;
            }
            left = Some(match left {
                Some(l) => Node::Cat(Box::new(l), Box::new(atom)),
                None => atom,
            });
        }
        Ok(left.unwrap_or(Node::Empty))
    }

    fn parse_alt(&mut self) -> Result<Node, ReError> {
        let mut left = self.parse_cat()?;
        while self.tok.kind == TokKind::Pipe {
            self.advance()?;
            let right = self.parse_cat()?;
            left = Node::Alt(Box::new(left), Box::new(right));
        }
        Ok(left)
    }
}

pub fn parse_regex(src: &[u8]) -> Result<Node, ReError> {
    let mut lx = Lexer::new(src);
    let tok = lx.next_token()?;
    let mut p = Parser { lx, tok };
    let root = p.parse_alt()?;
    if p.tok.kind == TokKind::RParen {
        return fail("unmatched )", p.tok.pos);
    }
    Ok(root)
}
