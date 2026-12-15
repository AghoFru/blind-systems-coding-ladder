# dag-scheduler: wrong schedule when jobs finish together

You are a new contributor to `dag-scheduler`, a small command-line tool that simulates running
a set of dependent jobs on a pool of workers with counted resources. It reads a job file on
standard input and prints a schedule report on standard output. The project has about a dozen
source files. The same program exists in C, C++, Rust and Go with the same file split. Fix the
issue below in the language of your workspace.

## Codebase overview

| Module | Role |
|---|---|
| `main` | Reads all of stdin, runs the pipeline, prints the report. On any error prints one line `error: <message>` and exits with code 0. |
| `text` | String helpers: comment stripping, whitespace splitting, integer parsing, name validation, bytewise string compare. |
| `symtab` | Interns names to dense integer ids in first-seen order. |
| `model` | Plain data types for the parsed input (`Problem`, `JobDecl`, `ResourceDecl`) and limits. |
| `parser` | Turns the input text into a `Problem`. Reports the first syntax error with its line number. |
| `graph` | Resolves names to ids, validates the problem and builds the dependency graph. |
| `cycle` | Finds one canonical dependency cycle. |
| `heap` | Hand-written binary min-heap of integer ids with a caller-supplied ordering. |
| `pool` | Worker pool (lowest idle worker first) and counted resource pool. |
| `simulator` | Discrete-event simulation of the schedule. |
| `critical` | Critical path and slack analysis. |
| `report` | Formats the report. |

### Input format

One directive per line. `#` starts a comment that runs to the end of the line. Blank lines are
ignored. Names use the characters `A-Z a-z 0-9 _ - .`.

```text
workers W                      # required, once, 1 <= W <= 64
resource NAME COUNT            # 1 <= COUNT <= 1000000
job NAME dur=D [prio=P] [after=A,B,...] [res=R:N,S:M,...]
run                            # required, ends the input. Later lines are ignored.
```

- `dur` is required, `1 <= D <= 1000000`. `prio` is an integer and defaults to 0, a larger
  value means more urgent. Attributes may come in any order, each at most once.
- `after` lists the jobs that must finish before this job may start. A repeated name counts once.
- `res` lists the resource units the job holds from its start until its finish. Repeated entries
  for one resource are added together.

### Validation and errors

The program stops at the first problem and prints `error: <message>`. Parse errors come first,
in line order. They look like `error: line 3: unknown directive 'task'`. A missing `workers`
line gives `error: missing workers` and a missing `run` line gives `error: missing run`. After
parsing, the graph builder checks in this order:

1. `duplicate resource 'x'`
2. `duplicate job 'x'` (all job names are checked before any dependency)
3. for each job in file order: `job 'a' depends on unknown job 'b'`, then
   `job 'a' uses unknown resource 'r'`, then
   `job 'a' needs 3 of 'r' but capacity is 2`
4. `cycle: a -> b -> a`

A cycle is reported by walking `after` edges (a job points to the jobs it depends on). The DFS
starts from every job in name order and follows each job's dependencies in name order. The
first back edge found closes the cycle. The reported cycle is the lexicographically smallest
rotation of the cycle, compared by job names, and it repeats the first name at the end.

### Scheduling rules

- Time starts at 0. Scheduling decisions are made at time 0 and at every time at which at least
  one job finishes.
- A job is ready when all jobs it depends on have finished. A ready job starts when an idle
  worker exists and every resource it requests has enough free units. It then takes the lowest
  numbered idle worker (workers are `w1`, `w2`, ...) and its resources, and runs for exactly
  `dur` time units.
- Ready jobs are considered in order of `prio` descending, then name ascending. A job that
  cannot start because of resources is skipped and the next ready job is considered. Skipped
  jobs stay ready for the next decision time.
- Finishing a job frees its worker and its resources.

### Output format

```text
timeline:
t=<time> start <job> w<worker>
t=<time> finish <job> w<worker>
...
makespan: <time of the last finish>
utilization:
w1: <percent>%
...
roots: <comma separated jobs without dependencies, file order>
leaves: <comma separated jobs nothing depends on, file order>
resources:
<name>: <peak units in use>/<capacity>        one line per resource, file order
waits:
<job>: <start time minus the time the job became ready>   one line per job, file order
slack:
<job>: <slack>                                            one line per job, file order
critical path: a -> b -> c (length N)
```

- Timeline lines are in the order the events happen in the simulation.
- Utilization is busy time times 100 divided by the makespan, rounded half up to an integer.
  With no jobs, the makespan is 0 and every worker shows `0%`.
- Slack is the latest start minus the earliest start of a job when workers and resources are
  unlimited.
- The critical path is the dependency chain with the largest sum of durations. Ties between
  chains go to the one that ends in the smaller job name, and ties between predecessors go to
  the smaller name. With no jobs it prints `critical path: (none) (length 0)`.

## Issue: lower-priority job runs before a more urgent job that becomes ready at the same time

**Symptom.** When several jobs finish at the same simulated time, the schedule is sometimes
wrong. A job with a high priority that becomes ready at that time waits behind a job with a lower
priority that was already waiting. The timeline lines are also in a different order from what
the rules describe. We saw this on our nightly build graph, where it stretched the critical path.

**Reproduction.**

```text
workers 2
resource gpu 1
job a dur=3 prio=1 res=gpu:1
job b dur=3 prio=1
job c dur=2 prio=5 after=b res=gpu:1
job l dur=4 prio=0 res=gpu:1
run
```

Actual output:

```text
timeline:
t=0 start a w1
t=0 start b w2
t=3 finish a w1
t=3 start l w1
t=3 finish b w2
t=7 finish l w1
t=7 start c w1
t=9 finish c w1
makespan: 9
utilization:
w1: 100%
w2: 33%
roots: a,b,l
leaves: a,c,l
resources:
gpu: 1/1
waits:
a: 0
b: 0
c: 4
l: 3
slack:
a: 2
b: 0
c: 0
l: 1
critical path: b -> c (length 5)
```

Expected output:

```text
timeline:
t=0 start a w1
t=0 start b w2
t=3 finish a w1
t=3 finish b w2
t=3 start c w1
t=5 finish c w1
t=5 start l w1
t=9 finish l w1
makespan: 9
utilization:
w1: 100%
w2: 33%
roots: a,b,l
leaves: a,c,l
resources:
gpu: 1/1
waits:
a: 0
b: 0
c: 0
l: 5
slack:
a: 2
b: 0
c: 0
l: 1
critical path: b -> c (length 5)
```

Job `c` has priority 5 and is ready at time 3, but the priority 0 job `l` takes the only `gpu`
unit first. Cases without simultaneous finishes, cycle reports, validation errors, the critical
path and utilization are not affected.

**Task.** Find the cause and fix it so the output matches the rules above. Do not change the
output format.
