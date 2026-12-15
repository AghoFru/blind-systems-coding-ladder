//! Turns one input line into a `Command`.

pub const MAX_NUMBER: i64 = 1_000_000_000;
pub const MAX_NUMBER_DIGITS: usize = 10;
pub const MAX_KEY_LEN: usize = 64;
pub const MAX_VALUE_LEN: usize = 256;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Command {
    Blank,
    Cap {
        entries: usize,
        bytes: usize,
    },
    Tick(i64),
    Set {
        key: String,
        value: String,
        ttl: i64,
    },
    Get(String),
    Touch {
        key: String,
        ttl: i64,
    },
    Del(String),
    Stats,
    Dump,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ParseError {
    UnknownCommand,
    WrongArity,
    BadNumber,
    NumberOutOfRange,
    KeyTooLong,
    ValueTooLong,
}

fn parse_number(token: &str, min: i64) -> Result<i64, ParseError> {
    if token.is_empty() || token.len() > MAX_NUMBER_DIGITS {
        return Err(ParseError::BadNumber);
    }
    if !token.bytes().all(|b| b.is_ascii_digit()) {
        return Err(ParseError::BadNumber);
    }
    let mut value: i64 = 0;
    for b in token.bytes() {
        value = value * 10 + i64::from(b - b'0');
    }
    if value < min || value > MAX_NUMBER {
        return Err(ParseError::NumberOutOfRange);
    }
    Ok(value)
}

fn check_key(key: &str) -> Result<(), ParseError> {
    if key.len() > MAX_KEY_LEN {
        Err(ParseError::KeyTooLong)
    } else {
        Ok(())
    }
}

fn check_value(value: &str) -> Result<(), ParseError> {
    if value.len() > MAX_VALUE_LEN {
        Err(ParseError::ValueTooLong)
    } else {
        Ok(())
    }
}

fn expect_arity(args: &[&str], count: usize) -> Result<(), ParseError> {
    if args.len() == count {
        Ok(())
    } else {
        Err(ParseError::WrongArity)
    }
}

fn parse_cap(args: &[&str]) -> Result<Command, ParseError> {
    expect_arity(args, 2)?;
    let entries = parse_number(args[0], 1)?;
    let bytes = parse_number(args[1], 1)?;
    Ok(Command::Cap {
        entries: entries as usize,
        bytes: bytes as usize,
    })
}

fn parse_set(args: &[&str]) -> Result<Command, ParseError> {
    expect_arity(args, 3)?;
    let ttl = parse_number(args[2], 0)?;
    check_key(args[0])?;
    check_value(args[1])?;
    Ok(Command::Set {
        key: args[0].to_string(),
        value: args[1].to_string(),
        ttl,
    })
}

fn parse_touch(args: &[&str]) -> Result<Command, ParseError> {
    expect_arity(args, 2)?;
    let ttl = parse_number(args[1], 0)?;
    check_key(args[0])?;
    Ok(Command::Touch {
        key: args[0].to_string(),
        ttl,
    })
}

fn parse_key_only(args: &[&str]) -> Result<String, ParseError> {
    expect_arity(args, 1)?;
    check_key(args[0])?;
    Ok(args[0].to_string())
}

pub fn parse_line(line: &str) -> Result<Command, ParseError> {
    let tokens: Vec<&str> = line.split_whitespace().collect();
    let (name, args) = match tokens.split_first() {
        None => return Ok(Command::Blank),
        Some((name, args)) => (*name, args),
    };
    match name {
        "cap" => parse_cap(args),
        "tick" => {
            expect_arity(args, 1)?;
            Ok(Command::Tick(parse_number(args[0], 0)?))
        }
        "set" => parse_set(args),
        "get" => Ok(Command::Get(parse_key_only(args)?)),
        "touch" => parse_touch(args),
        "del" => Ok(Command::Del(parse_key_only(args)?)),
        "stats" => {
            expect_arity(args, 0)?;
            Ok(Command::Stats)
        }
        "dump" => {
            expect_arity(args, 0)?;
            Ok(Command::Dump)
        }
        _ => Err(ParseError::UnknownCommand),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn blank_lines_are_blank() {
        assert_eq!(parse_line("   \t "), Ok(Command::Blank));
    }

    #[test]
    fn parses_set() {
        assert_eq!(
            parse_line("set a b 7"),
            Ok(Command::Set {
                key: "a".to_string(),
                value: "b".to_string(),
                ttl: 7
            })
        );
    }

    #[test]
    fn rejects_bad_numbers() {
        assert_eq!(parse_line("tick -1"), Err(ParseError::BadNumber));
        assert_eq!(parse_line("tick 12345678901"), Err(ParseError::BadNumber));
        assert_eq!(
            parse_line("tick 2000000000"),
            Err(ParseError::NumberOutOfRange)
        );
        assert_eq!(parse_line("cap 0 5"), Err(ParseError::NumberOutOfRange));
    }

    #[test]
    fn rejects_wrong_arity() {
        assert_eq!(parse_line("get"), Err(ParseError::WrongArity));
        assert_eq!(parse_line("stats now"), Err(ParseError::WrongArity));
        assert_eq!(parse_line("frob"), Err(ParseError::UnknownCommand));
    }
}
