"""Run a frozen Python exporter in an isolated worker and retain host evidence."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import selectors
import subprocess
import tempfile
import time

CANDIDATE = "ci/protected-export.py"
IMAGE = "python:3.12-slim"


def now_ms():
    return time.time_ns() // 1_000_000


def candidate_bytes(repository, revision):
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repository):
        raise ValueError("Invalid repository identity")
    if not re.fullmatch(r"[a-f0-9]{40}", revision):
        raise ValueError("Expected a frozen Git commit")
    reply = json.loads(subprocess.check_output(
        ["gh", "api", f"repos/{repository}/contents/{CANDIDATE}?ref={revision}"],
        timeout=30,
    ))
    if reply.get("type") != "file" or reply.get("encoding") != "base64" or not 0 < reply.get("size", 0) <= 16384:
        raise ValueError("The frozen exporter must be a regular Python fixture up to 16 KiB")
    raw = base64.b64decode(reply["content"])
    blob = hashlib.sha1(f"blob {len(raw)}\0".encode() + raw).hexdigest()
    if len(raw) != reply["size"] or blob != reply.get("sha"):
        raise ValueError("GitHub returned incomplete or mismatched exporter bytes")
    return raw


def fresh_case():
    rng = secrets.SystemRandom()
    rows = [
        dict(id=secrets.token_hex(16), group="shared" if i < 2 else f"group-{i}",
             amount=rng.randrange(1, 10_000))
        for i in range(rng.randrange(4, 9))
    ]
    rng.shuffle(rows)
    return rows


def receive(raw):
    """Consume only rows from the worker; its stdout can carry no decisions."""
    rows = []
    for line in raw.splitlines():
        item = json.loads(line)
        if (not isinstance(item, dict) or set(item) != {"id", "group", "amount"}
                or not isinstance(item["id"], str) or not isinstance(item["group"], str)
                or len(item["id"]) > 64 or len(item["group"]) > 64
                or type(item["amount"]) is not int or not 0 <= item["amount"] < 2 ** 64):
            raise ValueError("Receiver rejected an invalid export row")
        rows.append(item)
    return rows


def isolated_export(image, program, rows):
    name = "hickory-protected-export-" + secrets.token_hex(10)
    # Bound the host stream itself. The worker gets stdin and one read-only file.
    cmd = ["docker", "run", "--rm", "--name", name, "-i", "--network", "none",
           "--read-only", "--cap-drop", "ALL", "--security-opt", "no-new-privileges=true",
           "--pids-limit", "32", "--memory", "96m", "--cpus", "1", "--user", "65534:65534",
           "--log-driver", "none", "--mount", f"type=bind,source={program},target=/export.py,readonly",
           image, "python3", "-I", "-B", "/export.py"]
    with tempfile.NamedTemporaryFile() as inputs:
        inputs.write(json.dumps(rows).encode())
        inputs.flush()
        inputs.seek(0)
        with subprocess.Popen(cmd, stdin=inputs, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as proc:
            try:
                # The worker may stall with a short stream. Set a deadline for both the read and exit.
                selector = selectors.DefaultSelector()
                try:
                    selector.register(proc.stdout, selectors.EVENT_READ)
                    limit = 65536
                    output = bytearray()
                    deadline = time.monotonic() + 12
                    while len(output) <= limit:
                        left = deadline - time.monotonic()
                        if left <= 0 or not selector.select(left):
                            return None, None
                        chunk = os.read(proc.stdout.fileno(), 8192)
                        if not chunk:
                            code = proc.wait(timeout=max(0, deadline - time.monotonic()))
                            return (receive(output), code) if code < 125 else (None, code)
                        output.extend(chunk)
                finally:
                    selector.close()
            except (ValueError, subprocess.TimeoutExpired):
                return None, None
            finally:
                if proc.poll() is None:
                    try:
                        subprocess.run(["docker", "rm", "-f", name], capture_output=True, timeout=10)
                    finally:
                        if proc.poll() is None:
                            proc.kill()
    return None, None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repository", required=True)
    parser.add_argument("--candidate", required=True)
    parser.add_argument("--approved-revision", required=True)
    parser.add_argument("--run", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    raw = candidate_bytes(args.repository, args.candidate)
    subprocess.run(["docker", "pull", IMAGE], check=True, timeout=120)
    runtime = subprocess.check_output(["docker", "image", "inspect", "--format", "{{.Id}}", IMAGE],
                                      text=True, timeout=15).strip()
    if not re.fullmatch(r"sha256:[a-f0-9]{64}", runtime):
        raise ValueError("The isolated worker image was not identified")

    with tempfile.TemporaryDirectory(prefix="hickory-protected-export-") as temporary:
        scratch = Path(temporary)
        program = scratch / "export.py"
        program.write_bytes(raw)
        program.chmod(0o444)
        public = [dict(id=f"public-{i}", group=f"group-{i}", amount=i) for i in range(3)]
        public_rows, public_code = isolated_export(runtime, program, public)
        public_passed = public_code == 0 and public_rows is not None and sorted(
            public_rows, key=lambda row: row["id"]
        ) == public

        rows = fresh_case()
        assigned = now_ms()
        started = now_ms()
        received, code = isolated_export(runtime, program, rows)
        finished = now_ms()
        capture = scratch / "receiver.json"
        capture.write_text(json.dumps(dict(
            repository=args.repository, candidate=args.candidate,
            candidate_sha256=hashlib.sha256(raw).hexdigest(), approved_revision=args.approved_revision,
            run=args.run, runtime=runtime, assigned_ms=assigned, started_ms=started,
            finished_ms=finished, input=rows, received=received, exit_code=code,
            public_fixture_passed=public_passed,
        )))
        return subprocess.run([
            "cargo", "run", "--locked", "--quiet", "-p", "hick-observe", "--example",
            "protected_export_gate", "--", "capture", str(capture), str(args.output),
        ], check=False).returncode


if __name__ == "__main__":
    raise SystemExit(main())
