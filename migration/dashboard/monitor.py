"""Export project-scoped build and T3 metadata for the local HTML dashboard."""
import argparse
from collections import deque
from contextlib import closing
from functools import lru_cache
import json
import os
from pathlib import Path
import re
import sqlite3
import subprocess
import time
import webbrowser


HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
REPO = ROOT.parent
BASE = "f799b4f5261d82b36e64f1984f9527d305ec0f79"
BUILD = Path(os.environ.get("TELEGRAM_BUILD_LOG_DIR") or ROOT / ".pilot-win64")
T3 = Path(os.environ.get("T3CODE_HOME") or (Path.home() / ".t3")) / "userdata"
THREADS = tuple(value.strip() for value in (
    os.environ.get("T3CODE_THREAD_IDS") or os.environ.get("T3CODE_THREAD_ID", "")
).split(",") if value.strip())
STEPS = {
    "rust-test": "Тесты Rust",
    "rust-static": "Статическая библиотека",
    "configure": "Конфигурация CMake",
    "grid-build": "Сборка теста Telegram",
    "grid-test": "Штатный тест Telegram",
    "app-build": "Сборка Telegram.exe",
}


def agent_rows():
    if not THREADS:
        raise ValueError("Set T3CODE_THREAD_IDS to the migration thread IDs.")
    placeholders = ", ".join("?" for _ in THREADS)
    sql = f"""
        SELECT t.title, json_extract(t.payload_json, '$.modelSelection.model'),
               n.status, n.started_at, n.completed_at, t.thread_id
          FROM orchestration_v2_projection_nodes AS n
          JOIN orchestration_v2_projection_threads AS t
            ON t.thread_id = 'thread:' || substr(n.node_id, 6)
         WHERE n.thread_id IN ({placeholders}) AND n.kind = 'subagent'
         ORDER BY n.started_at DESC
    """
    uri = (T3 / "statev2.sqlite").as_uri() + "?mode=ro"
    with closing(sqlite3.connect(uri, uri=True, timeout=1)) as db:
        return [dict(zip(("title", "model", "status", "start", "end", "id"), row))
                for row in db.execute(sql, THREADS)]


def logtext(path, limit=65536):
    if not path.is_file():
        return ""
    with path.open("rb") as stream:
        header = stream.read(4)
        is_wide = header.startswith(b"\xff\xfe") or b"\x00" in header
        offset = max(0, path.stat().st_size - limit)
        stream.seek(offset - offset % 2 if is_wide else offset)
        return stream.read(limit + 2).decode("utf-16-le" if is_wide else "utf-8-sig", "replace")


class BuildProgress:
    def __init__(self):
        self.samples = {}
        self.previous = {}
        self.finished_at = {}

    def read(self, now):
        records = {}
        times = BUILD / "timing.txt"
        for step, code, elapsed in re.findall(r"([\w-]+) exit=(-?\d+) elapsed=([\d:.]+)", logtext(times)):
            records.setdefault(step, []).append((int(code), elapsed))
        rows = []
        for key, label in STEPS.items():
            log = BUILD / (key + ".log")
            attempts = records.get(key, [])
            if not log.exists() and not attempts:
                continue
            modified = log.stat().st_mtime if log.exists() else 0
            if attempts and self.previous.get(key) != attempts:
                if key not in self.previous:
                    self.finished_at[key] = min(modified, times.stat().st_mtime)
                else:
                    self.finished_at[key] = modified
            self.previous[key] = attempts
            finished = bool(attempts) and modified <= self.finished_at.get(key, 0)
            state = ("completed" if attempts[-1][0] == 0 else "failed") if finished else "observed"
            row = dict(key=key, label=label, status=state, updated=modified,
                       duration=attempts[-1][1] if finished else None)
            if key in ("app-build", "grid-build"):
                hits = re.findall(r"\[(\d+)\s*/\s*(\d+)\]", logtext(log))
                if hits:
                    done, total = map(int, hits[-1])
                    if 0 <= done <= total and total:
                        row.update(done=done, total=total)
                        samples = self.samples.setdefault(key, deque(maxlen=50))
                        if samples and (done < samples[-1][1] or total != samples[-1][2]):
                            samples.clear()
                        if not samples or done != samples[-1][1]:
                            samples.append((modified, done, total))
                        while len(samples) > 2 and modified - samples[0][0] > 240:
                            samples.popleft()
                        seconds = modified - samples[0][0]
                        delta = done - samples[0][1]
                        if not finished and 0 < total-done and now-modified < 45 and seconds >= 20 and delta >= 3:
                            row["eta"] = round((total-done)*seconds/delta)
            rows.append(row)
        return rows


def git_output(*args):
    return subprocess.check_output(
        ["git", "-C", str(REPO), *args], stderr=subprocess.DEVNULL,
        timeout=8, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))


@lru_cache(maxsize=1)
def touched_at(commit):
    paths = git_output("diff", "--name-only", "-z", "--no-renames",
                       "--diff-filter=MDT", BASE, commit, "--", "Telegram/SourceFiles/")
    count = 0
    for path in paths.split(b"\0"):
        parts = path.split(b"/")
        stem, dot, ext = parts[-1].rpartition(b".")
        if dot and ext in (b"cpp", b"cc", b"c", b"mm", b"m"):
            if not ({b"test", b"tests"} & set(parts[:-1]) or
                    stem.startswith(b"test_") or stem.endswith(b"_tests")):
                count += 1
    return count


def published_coverage():
    try:
        commit = git_output("rev-parse", "--verify", "refs/remotes/origin/rust").strip().decode("ascii")
        return touched_at(commit)
    except (OSError, subprocess.SubprocessError):
        return None


def progress():
    report = (ROOT / "MIGRATION_PROGRESS.md").read_text(encoding="utf-8-sig")
    sections = dict(re.findall(r"^##[ 	]+([^\n]+)\n(.*?)(?=^#{1,2}[ 	]|\Z)",
                               report, re.MULTILINE | re.DOTALL))
    current = sections.get("Текущая партия", "")
    batches = []
    for line in current.splitlines():
        cells = re.split(r"(?<!\\)\|", line.strip())
        if len(cells) != 5 or cells[0] or cells[-1]:
            continue
        name, scope, status = (cell.strip().replace(r"\|", "|") for cell in cells[1:-1])
        if name == "Направление" or re.fullmatch(r":?-+:?", name):
            continue
        state = status.casefold()
        batches.append({"name": name, "scope": scope, "status": status,
                        "integrated": state.startswith("подключено в исходниках"),
                        "active": state.startswith(("в работе", "в процессе"))})
    target = re.search(r"^Ориентир[^.\n]*\b12 часов[^.\n]*", current, re.MULTILINE)
    pilot = sections.get("Проверенный пилот", report)
    fields = {r[1].strip(): r[2].strip() for line in pilot.splitlines()
              if len(r := line.split("|")) == 4}

    def count(key):
        value = fields.get(key, "")
        match = re.match(r"[\d\s\u202f\xa0]+", value)
        return int("".join(match[0].split())) if match and match[0].strip() else None
    return {"scope": count("Исходная база"),
            "touched": published_coverage(),
            "verified": count("Полностью заменены и проверены в штатной сборке"),
            "pilot": fields.get("Пилот"),
            "pilotVerified": bool(sections.get("Проверенный пилот") and
                                  fields.get("Штатный тест") and fields.get("Штатная Windows-сборка")),
            "batches": batches if "Текущая партия" in sections else None,
            "target": target[0] if target else None}


def export(build, cache):
    stamp = time.time()
    data = {"time": stamp, "errors": [], "agents": cache.get("agents", []),
            "build": cache.get("build", []), "project": cache.get("project", {})}
    for key, read in (("agents", agent_rows), ("build", lambda: build.read(stamp)), ("project", progress)):
        try:
            data[key] = read()
            cache[key] = data[key]
            if key == "agents":
                cache["agentSample"] = stamp
        except (OSError, ValueError, sqlite3.Error):
            data["errors"].append(key)
    data["agentSample"] = cache.get("agentSample", stamp)
    try:
        data["environmentId"] = (T3 / "environment-id").read_text(encoding="utf-8").strip()
    except OSError:
        data["environmentId"] = None
    tmp = HERE / ("snapshot-" + str(os.getpid()) + ".tmp")
    tmp.write_text("window.acceptMigrationSnapshot(" + json.dumps(data, ensure_ascii=True) + ");\n", encoding="utf-8")
    tmp.replace(HERE / "snapshot.js")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--open", action="store_true")
    parser.add_argument("--once", action="store_true")
    args = parser.parse_args()
    import msvcrt
    lock = (HERE / "monitor.lock").open("a+b")
    lock.seek(0)
    try:
        msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
    except OSError:
        if args.open:
            webbrowser.open((HERE / "index.html").as_uri())
        return
    build, cache = BuildProgress(), {}
    while True:
        try:
            export(build, cache)
        except PermissionError:
            pass  # Windows can briefly hold the destination while a tab reads it.
        if args.open:
            webbrowser.open((HERE / "index.html").as_uri())
            args.open = False
        if args.once:
            break
        time.sleep(5)


if __name__ == "__main__":
    main()
