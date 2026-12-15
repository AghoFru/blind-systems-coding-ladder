import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
from classify import Failure, classify, first_complete_draft_turn, last_write_at_or_before  # noqa


def c(**kw):
    base = dict(tier=1, compiled=True, passed=False, case_reasons=["pass", "wrong_output"],
                changed_files={"src/main.c"}, gold_files=set(), ended_with_submit=True)
    base.update(kw)
    return classify(**base)


class ClassifyTest(unittest.TestCase):
    def test_pass(self):
        self.assertEqual(c(passed=True), Failure.PASS)

    def test_incomplete_has_priority(self):
        self.assertEqual(c(changed_files=set(), compiled=False), Failure.INCOMPLETE)
        self.assertEqual(c(ended_with_submit=False, compiled=False), Failure.INCOMPLETE)

    def test_compile_error(self):
        self.assertEqual(c(compiled=False, case_reasons=[]), Failure.COMPILE)

    def test_wrong_localization_only_t3(self):
        kw = dict(changed_files={"src/parser.c"}, gold_files={"src/exec.c"})
        self.assertEqual(c(tier=3, **kw), Failure.WRONG_LOCALIZATION)
        self.assertEqual(c(tier=2, **kw), Failure.LOGIC)
        self.assertEqual(c(tier=3, changed_files={"src/exec.c", "src/x.c"},
                           gold_files={"src/exec.c"}), Failure.LOGIC)

    def test_sanitizer_over_logic(self):
        self.assertEqual(c(case_reasons=["pass", "sanitizer", "wrong_output"]),
                         Failure.SANITIZER)
        self.assertEqual(c(case_reasons=["timeout", "crash"]), Failure.LOGIC)


class DraftTest(unittest.TestCase):
    def test_first_burst(self):
        calls = [(1, "read_file"), (2, "write_file"), (3, "write_file"), (4, "read_file"),
                 (5, "edit_file"), (6, "submit")]
        self.assertEqual(first_complete_draft_turn(calls), 3)

    def test_only_writes_then_end(self):
        self.assertEqual(first_complete_draft_turn([(1, "write_file"), (2, "edit_file")]), 2)

    def test_never_wrote(self):
        self.assertIsNone(first_complete_draft_turn([(1, "read_file"), (2, "submit")]))

    def test_matched_budget(self):
        calls = [(t, "write_file" if t % 10 == 0 else "compile_check") for t in range(1, 41)]
        self.assertEqual(last_write_at_or_before(calls, 25), 20)
        self.assertIsNone(last_write_at_or_before([(30, "write_file")], 25))


if __name__ == "__main__":
    unittest.main()
