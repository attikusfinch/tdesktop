"""Report phase-1 source scope from the pinned Telegram Desktop Git tree."""

import argparse
from collections import Counter, defaultdict
from pathlib import Path, PurePosixPath
import subprocess


BASE = "f799b4f5261d82b36e64f1984f9527d305ec0f79"
APP = "Telegram/SourceFiles/"
IMPLEMENTATIONS = {".cpp", ".cc", ".c", ".mm", ".m"}
HEADERS = {".h", ".hpp"}
ROOT = Path(__file__).resolve().parents[1]
DIAGNOSTICS = {"logs", "crash_reports", "crash_report_window"}


def git(*args, directory=ROOT):
    return subprocess.check_output(["git", "-C", str(directory), *args])


def tree(revision, directory=ROOT):
    for entry in git("ls-tree", "-rz", "--full-tree", revision, directory=directory).decode().split("\0"):
        if entry:
            meta, name = entry.split("\t", 1)
            _, kind, oid = meta.split()
            yield kind, oid, name


def module_counts(name, oid):
    directory = ROOT / name
    if not (directory / ".git").exists():
        return "unavailable (submodule checkout missing)"
    try:
        counts = Counter(
            "Rust" if path.endswith(".rs") else tracker_category(PurePosixPath(path))
            for kind, _, path in tree(oid, directory)
            if kind == "blob"
        )
    except subprocess.CalledProcessError:
        return "unavailable (cannot read pinned tree)"
    return " ".join(f"{key}={counts[key]}" for key in ("I", "T", "H", "TH", "Rust", "O"))


def tracker_category(path):
    if path.suffix in IMPLEMENTATIONS:
        category = "I"
    elif path.suffix in HEADERS:
        category = "H"
    else:
        return "O"
    if (
        {"test", "tests"}.intersection(path.parts[:-1])
        or path.stem.startswith("test_")
        or path.stem.endswith("_tests")
    ):
        return {"I": "T", "H": "TH"}[category]
    return category


def app_role(path):
    if path.as_posix() == "_other/win7_probe_api_stubs.cpp":
        return "conditional Win7 probe"
    if path.stem in DIAGNOSTICS:
        return "diagnostics"
    if path.parts[0] == "platform" or path.suffix in {".m", ".mm"} or (
        path.parts[0] in {"_other", "webauthn"}
        and path.stem.endswith(("_win", "_mac", "_osx", "_linux"))
    ):
        return "explicit Qt/OS integration"
    return "other production candidates"


def outside_role(path):
    name = path.as_posix()
    if name.startswith("Telegram/shaders/") and path.suffix in {".vert", ".frag", ".comp"}:
        return "QRhi shaders"
    if name.startswith("Telegram/Resources/") and path.suffix == ".js":
        return f"runtime JavaScript / {path.parts[2]}"
    if path.suffix in IMPLEMENTATIONS | HEADERS | {".rs", ".swift", ".js"}:
        if path.parts[0] in {".agents", "tools"}:
            return "tooling/evidence candidates"
        return "unclassified native or script sources"
    return "other tracked inputs"


def dependency_role(url):
    if "/TelegramMessenger/" in url:
        return "Telegram organization"
    if "/desktop-app/" in url:
        return "desktop-app ecosystem (shared or forked)"
    return "external upstream namespace"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--paths", action="store_true", help="show each blob classification")
    parser.add_argument("--modules", action="store_true", help="count locally available shared and Telegram module trees")
    args = parser.parse_args()
    modules = {}
    config = git("config", "--blob", f"{BASE}:.gitmodules", "--null", "--list")
    settings = dict(line.split("\n", 1) for line in config.decode().split("\0") if line)
    for key, value in settings.items():
        if key.endswith(".path"):
            modules[value] = settings[key.removesuffix(".path") + ".url"]

    tracker = defaultdict(Counter)
    roles = defaultdict(Counter)
    outside = Counter()
    links = []
    for kind, oid, name in tree(BASE):
        if kind == "commit":
            links.append((name, oid, modules[name]))
            continue
        if kind != "blob":
            continue
        if name.startswith(APP):
            path = PurePosixPath(name.removeprefix(APP))
            subsystem = path.parts[0] if len(path.parts) > 1 else "(root)"
            category = tracker_category(path)
            tracker[subsystem][category] += 1
            role = app_role(path) if category == "I" else category
            if category == "I":
                roles[subsystem][role] += 1
        else:
            role = outside_role(PurePosixPath(name))
            outside[role] += 1
        if args.paths:
            print(f"{role}\t{name}")

    print(f"Base {BASE}")
    columns = ("I", "T", "H", "TH", "O")
    production = (
        "other production candidates", "explicit Qt/OS integration",
        "diagnostics", "conditional Win7 probe",
    )
    print("Subsystem | " + " | ".join(columns + production))
    for subsystem, counts in sorted(tracker.items()):
        values = [counts[key] for key in columns] + [roles[subsystem][key] for key in production]
        print(" | ".join([subsystem, *map(str, values)]))
    totals = sum(tracker.values(), Counter())
    role_totals = sum(roles.values(), Counter())
    if tuple(totals[key] for key in columns) != (1655, 132, 1728, 99, 227):
        raise SystemExit(f"Tracker reconciliation failed: {totals}, {role_totals}")
    print("Total | " + " | ".join(str(value) for value in (
        *(totals[key] for key in columns), *(role_totals[key] for key in production)
    )))
    print("\nOutside SourceFiles (blobs)")
    for role, count in sorted(outside.items()):
        print(f"{count:5}  {role}")
    print("\nPinned submodules")
    for name, oid, url in sorted(links):
        print(f"{name} {oid} {dependency_role(url)} {url}")
        if args.modules and dependency_role(url) != "external upstream namespace":
            print(f"  {module_counts(name, oid)}")
    print(dict(sorted(Counter(dependency_role(url) for _, _, url in links).items())))


if __name__ == "__main__":
    main()
