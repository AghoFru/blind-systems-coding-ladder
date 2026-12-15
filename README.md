# Blind systems coding ladder

## Question and result

How much do coding agents need compiler and run output? I gave agents 12 systems tasks, each
written in C11, C++20, Rust, and Go with one shared spec and one hidden test suite. The agent
worked at three feedback levels: R0 blind (file tools only), R1 compiler only, and R2 full
execution with sanitizers. Hidden tests ran after submission, under the same sanitizers.

Units passed out of 48:

| Model | R0 blind | R1 compiler | R2 full |
|---|---|---|---|
| gpt-6-luna | 33 | 31 | 35 |
| gpt-6.1-sol | 47 | 48 | 48 |
| Qwen3.5-9B | 11 | 14 | 9 |

The two codex models kept most of their pass rate without feedback: R0/R2 was 0.96 (95%
bootstrap interval 0.91 to 1.01). The compiler gain was -0.010 (-0.052 to 0.031), and the
runtime gain was +0.042 (-0.010 to 0.094). Compiling did not mean correct: P(pass | compiles)
was 0.84 for Rust and 0.90 for C and C++. Qwen3.5-9B passed only fixes in an existing codebase.
It often ran out of tool calls, most of all in R2, where test runs used up its budget.

## Scope

One run per unit and 4 tasks per language and tier, so per-language intervals are wide.
gpt-6.1-sol is at the ceiling in every rung. Grading ran on macOS arm64 without LeakSanitizer.
The tasks and hidden tests were written with Claude, and the hidden tests are public in this
repository. Closest prior work: [SWE-Zero to SWE-Hero](https://arxiv.org/abs/2604.01496)
(agents without execution, in aggregate) and [PROBE](https://arxiv.org/abs/2607.13820)
(compiler feedback per language, not agentic).

## Artifacts

- [Paper PDF](paper/output/pdf/Blind%20Systems%20Coding%20-%20Isolating%20Compiler%20Dependence%2C%20Mental%20Execution%2C%20and%20Memory%20Safety%20Across%20C%2C%20C%2B%2B%2C%20Rust%2C%20and%20Go.pdf)
- [Paper source](paper/main.tex)
- [Benchmark tasks](data/benchmark/tasks/)
- [Result tables](results/final/)
- [Oracle gate](results/oracle-gate/)

Raw agent transcripts and per-unit grades are not included.

## Checks

With `uv`, clang, Rust, and Go:

```sh
for t in test_isolation.py test_classify.py test_stats.py test_qwen_resume.py test_oracle.py; do
  uv run --no-project python -m unittest discover -s tests -p "$t"; done
```

`test_oracle.py` builds all 96 references and starters with sanitizers. New agent runs need the
Codex CLI or an OpenAI-compatible server (`experiments/run_matrix.py`).
