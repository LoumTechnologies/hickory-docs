#!/usr/bin/env python3
"""Export selected CI evidence for the Hickory browser reader."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys


def digest(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def contained_file(root, relative):
    if not isinstance(relative, str) or Path(relative).is_absolute():
        raise ValueError("Expected a relative captured artifact path")
    path = (root / relative).resolve()
    if not path.is_relative_to(root.resolve()) or not path.is_file():
        raise ValueError("Captured artifact is missing or escapes the run")
    return path


def github_context(report, arguments):
    repository, run_id, attempt, revision, event_file = arguments
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repository):
        raise ValueError("Invalid GitHub repository")
    if not all(re.fullmatch(r"[1-9][0-9]*", identifier) for identifier in (run_id, attempt)):
        raise ValueError("Invalid GitHub run identity")
    if not re.fullmatch(r"[a-f0-9]{40}", revision):
        raise ValueError("Invalid tested GitHub commit")
    clean = {"head": revision, "dirty": False}
    if report.get("tested_revision") != revision or report.get("base_revision") != revision or report.get("before") != clean or report.get("after") != clean:
        raise ValueError("Captured run does not match the clean tested GitHub commit")
    event = json.loads(Path(event_file).read_text(encoding="utf-8"))
    pr = event.get("pull_request")
    if not isinstance(pr, dict) or pr.get("base", {}).get("repo", {}).get("full_name") != repository:
        raise ValueError("GitHub event does not identify a pull request for this repository")
    if type(pr.get("number")) is not int or pr["number"] < 1:
        raise ValueError("Invalid GitHub pull request number")
    head = pr.get("head", {}).get("sha", "")
    base = pr.get("base", {}).get("sha", "")
    if not all(re.fullmatch(r"[a-f0-9]{40}", commit) for commit in (head, base)):
        raise ValueError("Invalid GitHub PR head or base")
    return dict(repository=repository, pr=str(pr["number"]), run=run_id, attempt=attempt,
                head_revision=head, base_revision=base)


def selected_screenshot(run, relative):
    path = contained_file(run, relative)
    if path.stat().st_size > 1024 * 1024:
        raise ValueError("Selected PNG exceeds the 1 MiB preview limit")
    data = path.read_bytes()
    if not data.startswith(b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR") or len(data) < 33:
        raise ValueError("Selected screenshot is not a PNG")
    width, height = struct.unpack(">II", data[16:24])
    if not (0 < width <= 4096 and 0 < height <= 4096):
        raise ValueError("Selected PNG dimensions exceed the preview limit")
    return dict(media_type="image/png", sha256=hashlib.sha256(data).hexdigest(),
                base64=base64.b64encode(data).decode("ascii"))


def bundle(run, selection, github=None):
    report = json.loads((run / "report.json").read_text())
    if report.get("version") != 1 or selection.get("version") != 1:
        raise ValueError("Unsupported run or selection version")
    selected = selection.get("checks")
    if not isinstance(selected, list) or not selected or len(set(selected)) != len(selected):
        raise ValueError("Select unique public check IDs")
    hosted = github_context(report, github) if github else None
    captured = report.get("documents", {})
    checks = {c["id"]: c for c in report["checks"]}
    if len(checks) != len(report["checks"]):
        raise ValueError("Duplicate captured check IDs")
    published = []
    for identity in selected:
        if not isinstance(identity, str) or not re.fullmatch(r"[a-z][a-z0-9-]*", identity) or identity not in checks:
            raise ValueError("Selected check is absent from the receipt")
        check = checks[identity]
        if check["status"] not in ("passed", "failed", "blocked", "timed_out", "unavailable"):
            raise ValueError("Incomplete check outcome")
        document = captured.get(check["owner"])
        if not document or digest(document["source"]) != document["source_hash"] or report["definition_hashes"].get(check["owner"]) != document["source_hash"]:
            raise ValueError("Missing or changed captured owner")
        logs = {}
        for kind in ("stdout", "stderr"):
            if selection.get("include_logs") is True and check.get(kind):
                data = contained_file(run, check[kind]).read_bytes()
                if len(data) > 1024 * 1024:
                    raise ValueError("Selected log exceeds the 1 MiB preview limit")
                logs[kind] = data.decode("utf-8", errors="replace")
        argv = list(check.get("declared_argv", check["argv"]))
        if argv and Path(argv[0]).is_absolute():
            argv[0] = Path(argv[0]).name
        row = dict(id=identity, owner=check["owner"], source=document["source"],
            source_hash=document["source_hash"], status=check["status"], argv=argv,
            needs=check.get("needs", []), assertion=check["assertion"],
            exit_code=check.get("exit_code"), elapsed_seconds=check.get("elapsed_seconds"), logs=logs)
        if "inputs" in check:
            row["inputs"] = check["inputs"]
        if "definition_sha256" in check:
            row["definition_sha256"] = check["definition_sha256"]
        if selection.get("include_screenshot") is True and check.get("screenshot"):
            row["screenshot"] = selected_screenshot(run, check["screenshot"])
        published.append(row)
    value = dict(format="hickory-ci-publication", version=1,
                title="Literate PR evidence" if hosted else "Literate CI, run locally",
                captured_at=report["finished_at"], base_revision=report["base_revision"],
                tested_revision=report.get("tested_revision"), checks=published,
                scope="Selected historical command outcomes; opening this page executes no checks.")
    if hosted:
        value["github"] = hosted
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", type=Path, required=True)
    destination_options = parser.add_mutually_exclusive_group(required=True)
    destination_options.add_argument("--output", type=Path)
    destination_options.add_argument("--bundle-output", type=Path)
    parser.add_argument("--github-pr", nargs=5, metavar=("REPOSITORY", "RUN", "ATTEMPT", "REVISION", "EVENT_FILE"))
    parser.add_argument("--selection", type=Path, default=Path("ci/public-preview.json"))
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    value = bundle(args.run.resolve(), json.loads(args.selection.read_text()), args.github_pr)
    encoded = json.dumps(value, indent=2) + "\n"
    if args.bundle_output:
        with args.bundle_output.open("x", encoding="utf-8") as output:
            output.write(encoded)
        return
    destination = args.output.resolve()
    if destination.exists():
        raise ValueError("Use a fresh output directory")
    subprocess.run(["npm", "exec", "--", "vite", "build", "--config", "vite.ci.config.ts"], cwd=root / "apps/web", check=True)
    shutil.copytree(root / "apps/web/dist-ci", destination)
    (destination / "index.html").write_bytes((destination / "ci.html").read_bytes())
    data = destination / "ci-preview/bundle.json"
    data.parent.mkdir()
    data.write_text(encoded, encoding="utf-8")
    print("Static CI site: " + str(destination))
    print("Serve this directory over HTTP, or upload it to your static host.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
        print("Export refused: " + str(error), file=sys.stderr)
        sys.exit(1)
