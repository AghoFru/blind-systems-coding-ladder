use crate::model::*;
use crate::text::*;

/// Reads the job file text into a Problem.
pub fn parse(text: &str) -> Result<Problem, String> {
    let mut p = Problem {
        workers: 0,
        resources: Vec::new(),
        jobs: Vec::new(),
    };
    let mut seen_workers = false;
    let mut seen_run = false;
    for (i, raw) in text.split('\n').enumerate() {
        let line_no = i + 1;
        let fields = split_fields(strip_comment(raw));
        if fields.is_empty() {
            continue;
        }
        match fields[0] {
            "workers" => {
                if seen_workers {
                    return Err(line_error(line_no, "workers declared twice".to_string()));
                }
                seen_workers = true;
                parse_workers(&mut p, &fields, line_no)?;
            }
            "resource" => parse_resource(&mut p, &fields, line_no)?,
            "job" => parse_job(&mut p, &fields, line_no)?,
            "run" => {
                if fields.len() != 1 {
                    return Err(line_error(line_no, "run takes no arguments".to_string()));
                }
                seen_run = true;
            }
            other => {
                return Err(line_error(
                    line_no,
                    format!("unknown directive '{}'", other),
                ));
            }
        }
        if seen_run {
            break;
        }
    }
    if !seen_workers {
        return Err("missing workers".to_string());
    }
    if !seen_run {
        return Err("missing run".to_string());
    }
    Ok(p)
}

fn parse_workers(p: &mut Problem, f: &[&str], line: usize) -> Result<(), String> {
    if f.len() != 2 {
        return Err(line_error(line, "workers needs one integer".to_string()));
    }
    match parse_int(f[1]) {
        Some(n) if (1..=MAX_WORKERS).contains(&n) => {
            p.workers = n as usize;
            Ok(())
        }
        _ => Err(line_error(line, format!("bad worker count '{}'", f[1]))),
    }
}

fn parse_resource(p: &mut Problem, f: &[&str], line: usize) -> Result<(), String> {
    if f.len() != 3 {
        return Err(line_error(
            line,
            "resource needs a name and a count".to_string(),
        ));
    }
    if !valid_name(f[1]) {
        return Err(line_error(line, format!("bad resource name '{}'", f[1])));
    }
    match parse_int(f[2]) {
        Some(n) if (1..=MAX_COUNT).contains(&n) => {
            p.resources.push(ResourceDecl {
                name: f[1].to_string(),
                count: n,
            });
            Ok(())
        }
        _ => Err(line_error(line, format!("bad resource count '{}'", f[2]))),
    }
}

fn parse_job(p: &mut Problem, f: &[&str], line: usize) -> Result<(), String> {
    if f.len() < 2 {
        return Err(line_error(line, "job needs a name".to_string()));
    }
    if !valid_name(f[1]) {
        return Err(line_error(line, format!("bad job name '{}'", f[1])));
    }
    let mut job = JobDecl {
        name: f[1].to_string(),
        dur: 0,
        prio: 0,
        after: Vec::new(),
        res: Vec::new(),
    };
    let mut seen: Vec<&str> = Vec::new();
    for tok in &f[2..] {
        let (key, val) = match split_pair(tok, b'=') {
            Some(kv) => kv,
            None => {
                return Err(line_error(
                    line,
                    format!("expected key=value, got '{}'", tok),
                ));
            }
        };
        if seen.contains(&key) {
            return Err(line_error(line, format!("attribute '{}' given twice", key)));
        }
        seen.push(key);
        apply_attr(&mut job, key, val, line)?;
    }
    if !seen.contains(&"dur") {
        return Err(line_error(line, format!("job '{}' has no dur", job.name)));
    }
    p.jobs.push(job);
    Ok(())
}

fn apply_attr(job: &mut JobDecl, key: &str, val: &str, line: usize) -> Result<(), String> {
    match key {
        "dur" => match parse_int(val) {
            Some(n) if (1..=MAX_DURATION).contains(&n) => job.dur = n,
            _ => return Err(line_error(line, format!("bad duration '{}'", val))),
        },
        "prio" => match parse_int(val) {
            Some(n) => job.prio = n,
            None => return Err(line_error(line, format!("bad priority '{}'", val))),
        },
        "after" => {
            for name in split_list(val) {
                if !valid_name(name) {
                    return Err(line_error(line, format!("bad dependency name '{}'", name)));
                }
                job.after.push(name.to_string());
            }
        }
        "res" => return parse_res_list(job, val, line),
        _ => {
            return Err(line_error(line, format!("unknown attribute '{}'", key)));
        }
    }
    Ok(())
}

fn parse_res_list(job: &mut JobDecl, val: &str, line: usize) -> Result<(), String> {
    for item in split_list(val) {
        let (name, cnt) = match split_pair(item, b':') {
            Some((n, c)) if valid_name(n) => (n, c),
            _ => {
                return Err(line_error(line, format!("bad resource request '{}'", item)));
            }
        };
        match parse_int(cnt) {
            Some(n) if (1..=MAX_COUNT).contains(&n) => job.res.push(ResourceReq {
                name: name.to_string(),
                count: n,
            }),
            _ => {
                return Err(line_error(line, format!("bad resource amount '{}'", cnt)));
            }
        }
    }
    Ok(())
}
