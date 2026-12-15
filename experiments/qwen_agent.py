"""Tool loop for the local Qwen arm, over an OpenAI-compatible vLLM server.

It uses the same prompt (run_unit.build_prompt), the same harness Session and tools, the same
turn caps, and writes the same run artifacts as the codex arm. Thinking is off (Qwen chat
template flag). No output token limit is sent. The HTTP timeout ends only a hung call.
"""

from __future__ import annotations

import argparse
import http.client
import json
import os
import shutil
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path

import sys

import run_unit

sys.path.insert(0, str(run_unit.ROOT / "src"))
import harness  # noqa: E402

BASE_URL = os.environ.get("BSCL_QWEN_URL", "http://localhost:8000/v1")
SERVED = {"qwen3.6-35b-a3b": "qwen3.6-35b-a3b", "qwen3.5-9b": "qwen3.5-9b",
          "qwen3.8-27b": "qwen3.8-27b"}
HTTP_TIMEOUT_S = 3600
MAX_MODEL_ROUNDS = 200  # bound on model calls; the tool-call cap ends sessions much earlier
SYSTEM = "You are a coding agent. Act only through the provided tools."


def _tools(rung: int) -> list[dict]:
    return [{"type": "function", "function": {"name": t["name"], "description": t["description"],
                                              "parameters": t["inputSchema"]}}
            for t in harness.tools_for_rung(rung)]


def _post(payload: dict) -> dict:
    req = urllib.request.Request(f"{BASE_URL}/chat/completions",
                                 data=json.dumps(payload).encode(),
                                 headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=HTTP_TIMEOUT_S) as r:
        return json.loads(r.read())


def run_once(model: str, task: str, lang: str, rung: int, run_dir: Path) -> dict:
    tdir = run_unit.TASKS / task
    starter = tdir / lang / "starter"
    run_dir.mkdir(parents=True, exist_ok=False)
    prompt = run_unit.build_prompt(task, lang, rung)
    (run_dir / "prompt.md").write_text(prompt)
    usage = {"input_tokens": 0, "cached_input_tokens": 0, "output_tokens": 0,
             "reasoning_output_tokens": 0}
    errors, truncated, ended_by, t0 = [], False, "model_stopped", time.time()
    with tempfile.TemporaryDirectory(prefix="bscl-ws-") as wroot:
        ws = Path(wroot) / "ws"
        shutil.copytree(starter, ws, ignore=shutil.ignore_patterns("target", ".git"))
        ns = argparse.Namespace(workspace=str(ws), starter=str(starter), lang=lang, rung=rung,
                                run_dir=str(run_dir), max_turns=run_unit.TURN_CAP[rung],
                                public=str(tdir / "public.json"))
        sess = harness.Session(ns)
        msgs = [{"role": "system", "content": SYSTEM}, {"role": "user", "content": prompt}]
        payload = {"model": SERVED[model], "tools": _tools(rung), "tool_choice": "auto",
                   "chat_template_kwargs": {"enable_thinking": False}}
        (run_dir / "command.json").write_text(json.dumps(
            {"base_url": BASE_URL, **{k: v for k, v in payload.items() if k != "tools"}}))
        for _ in range(MAX_MODEL_ROUNDS):
            try:
                resp = _post({**payload, "messages": msgs})
                if not (isinstance(resp, dict) and isinstance(resp.get("choices"), list)
                        and resp["choices"] and isinstance(resp["choices"][0], dict)):
                    raise ValueError(f"malformed response: {str(resp)[:200]}")
            # A server restart or hang ends the unit as dropped. run_matrix reruns it.
            except (urllib.error.URLError, http.client.HTTPException, OSError,
                    ValueError) as e:
                body = e.read().decode(errors="replace")[:500] if hasattr(e, "read") else ""
                errors.append(f"{type(e).__name__}: {e} {body}")
                ended_by = "http_error"
                break
            u = resp.get("usage") or {}
            usage["input_tokens"] += int(u.get("prompt_tokens", 0))
            usage["output_tokens"] += int(u.get("completion_tokens", 0))
            choice = resp["choices"][0]
            if choice.get("finish_reason") == "length":
                truncated = True
            msg = choice["message"]
            calls = msg.get("tool_calls") or []
            msgs.append({"role": "assistant", "content": msg.get("content") or "",
                         **({"tool_calls": calls} if calls else {})})
            with open(run_dir / "messages.jsonl", "a") as f:
                f.write(json.dumps({"t": time.time(), "message": msg,
                                    "finish_reason": choice.get("finish_reason")}) + "\n")
            if not calls:
                break
            for c in calls:
                name = c["function"]["name"]
                try:
                    args = json.loads(c["function"].get("arguments") or "{}")
                    text = sess.call(name, args if isinstance(args, dict) else {})
                    err = False
                except (harness.ToolError, KeyError, TypeError, ValueError) as e:
                    text, err = f"error: {e}", True
                sess.log({"turn": sess.turn, "tool": name, "args": args if not err else
                          c["function"].get("arguments"), "error": err,
                          "result": text[:harness.MAX_READ_CHARS], "t": time.time(), "dt": 0})
                msgs.append({"role": "tool", "tool_call_id": c.get("id", ""), "content": text})
                if sess.submitted:
                    break
            if sess.submitted:
                ended_by = "submitted"
                break
        if not sess.submitted:
            shutil.copytree(ws, run_dir / "drafts" / "final", dirs_exist_ok=True,
                            ignore=shutil.ignore_patterns("target", ".git"))
    sub = run_dir / "submitted.json"
    reason = json.loads(sub.read_text())["reason"] if sub.exists() else None
    rec = {"model": model, "task": task, "lang": lang, "rung": rung, "ended_by": ended_by,
           "returncode": 0 if not errors else 1, "wall_s": round(time.time() - t0, 1),
           "usage": usage, "item_types": {"model_calls": len(
               (run_dir / "messages.jsonl").read_text().splitlines())
               if (run_dir / "messages.jsonl").exists() else 0},
           "codex_errors": errors, "rate_limited": False, "truncated": truncated,
           "submitted": reason == "submit", "turn_cap_hit": reason == "turn_cap"}
    (run_dir / "status.json").write_text(json.dumps(rec, indent=1))
    return rec
