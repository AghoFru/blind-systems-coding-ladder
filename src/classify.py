"""Deterministic failure taxonomy and draft selection. Pure functions, no I/O."""

from __future__ import annotations

from enum import Enum


class Failure(str, Enum):
    PASS = "pass"
    INCOMPLETE = "incomplete_submission"
    COMPILE = "compile_error"
    WRONG_LOCALIZATION = "wrong_localization"
    SANITIZER = "sanitizer_memory_or_race"
    LOGIC = "logic_edge_case"


WRITE_TOOLS = {"write_file", "edit_file"}


def classify(*, tier: int, compiled: bool, passed: bool, case_reasons: list[str],
             changed_files: set[str], gold_files: set[str], ended_with_submit: bool) -> Failure:
    """Assign exactly one category, in a fixed priority order.

    incomplete_submission: no source change, or the session ended without a submit call.
    compile_error: the hidden-test build failed (C/C++ with -Werror).
    wrong_localization (T3 only): none of the files the reference fix changes were edited.
    sanitizer_memory_or_race: a hidden case raised ASan/UBSan, a Go race or runtime error, or a
      Rust panic (runtime safety check).
    logic_edge_case: everything else (wrong output, non-zero exit, timeout).
    """
    if passed:
        return Failure.PASS
    if not changed_files or not ended_with_submit:
        return Failure.INCOMPLETE
    if not compiled:
        return Failure.COMPILE
    if tier == 3 and gold_files and not (changed_files & gold_files):
        return Failure.WRONG_LOCALIZATION
    if "sanitizer" in case_reasons:
        return Failure.SANITIZER
    return Failure.LOGIC


def first_complete_draft_turn(calls: list[tuple[int, str]]) -> int | None:
    """Turn of the last write in the first writing burst.

    calls: (turn, tool) in order. The first complete draft is the workspace state when the model
    first switches from writing to any non-write tool (reviewing, diffing, or submitting).
    Returns None when the model never wrote.
    """
    last_write = None
    for turn, tool in calls:
        if tool in WRITE_TOOLS:
            last_write = turn
        elif last_write is not None:
            return last_write
    return last_write


def last_write_at_or_before(calls: list[tuple[int, str]], cap: int) -> int | None:
    """Turn of the last write with turn <= cap, for matched-budget grading."""
    best = None
    for turn, tool in calls:
        if tool in WRITE_TOOLS and turn <= cap:
            best = turn
    return best
