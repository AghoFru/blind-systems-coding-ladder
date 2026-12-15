pub const MAX_WORKERS: i64 = 64;
pub const MAX_JOBS: usize = 5000;
pub const MAX_RESOURCES: usize = 64;
pub const MAX_DURATION: i64 = 1_000_000;
pub const MAX_COUNT: i64 = 1_000_000;

/// One "resource name count" line.
pub struct ResourceDecl {
    pub name: String,
    pub count: i64,
}

/// One entry of a job's res= list.
pub struct ResourceReq {
    pub name: String,
    pub count: i64,
}

/// One "job" line before names are resolved.
pub struct JobDecl {
    pub name: String,
    pub dur: i64,
    pub prio: i64,
    pub after: Vec<String>,
    pub res: Vec<ResourceReq>,
}

/// The parsed input file.
pub struct Problem {
    pub workers: usize,
    pub resources: Vec<ResourceDecl>,
    pub jobs: Vec<JobDecl>,
}
