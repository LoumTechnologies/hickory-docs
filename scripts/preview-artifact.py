"""Build or retrieve a revision-specific Simple archive; never install or launch it."""
import argparse
import hashlib
import json
import platform
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO = "LoumTechnologies/hickory-docs"
TARGETS = {
    "macos-arm64": ".zip", "macos-x64": ".zip",
    "windows-x64": ".tar.gz", "windows-arm64": ".tar.gz",
    "linux-x64": ".tar.gz", "linux-arm64": ".tar.gz",
}

def command(*args):
    subprocess.run(args, cwd=ROOT, check=True)

def output(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True).strip()

def revision():
    if output("git", "status", "--porcelain"):
        raise ValueError("Commit or stash changes before requesting a revision-specific preview.")
    return output("git", "rev-parse", "HEAD")

def native_target():
    os_name = {"Darwin": "macos", "Windows": "windows", "Linux": "linux"}.get(platform.system())
    arch = {"arm64": "arm64", "aarch64": "arm64", "amd64": "x64", "x86_64": "x64"}.get(platform.machine().lower())
    target = f"{os_name}-{arch}"
    if target not in TARGETS:
        raise ValueError(f"No native preview package for {platform.system()} {platform.machine()}")
    return target
def validate_run(run, sha):
    if (run.get("head_sha") != sha or run.get("event") != "push"
            or run.get("path") != ".github/workflows/unstable-release.yml"
            or run.get("head_repository", {}).get("full_name") != REPO):
        raise ValueError("Choose an Unstable Release push run for this exact checkout.")

def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

def hosted_archive(directory, target):
    archives = [p for p in directory.iterdir()
                if p.is_file() and p.name.startswith("hickory-simple-")
                and p.name.endswith("-" + target + TARGETS[target])]
    if len(archives) != 1:
        raise ValueError("Expected exactly one Simple archive for the requested platform.")
    archive = archives[0]
    checksum = archive.with_name(archive.name + ".sha256")
    match = re.fullmatch(r"([0-9a-fA-F]{64}) [ *]([^\r\n]+)\n?", checksum.read_text())
    if not match or match[2] != archive.name or match[1].lower() != digest(archive):
        raise ValueError("Artifact checksum or filename does not match.")
    return archive

def verify(directory, sha, target, origin):
    receipt = json.loads((directory / "receipt.json").read_text())
    if (receipt.get("revision"), receipt.get("target"), receipt.get("origin")) != (sha, target, origin):
        raise ValueError("Cached preview does not match the requested revision, target or origin.")
    if origin.startswith("import-") and receipt["sha256"] != origin.removeprefix("import-"):
        raise ValueError("Imported cache receipt no longer matches the requested checksum.")
    name = receipt["archive"]
    if not isinstance(name, str) or Path(name).name != name or not name.endswith(TARGETS[target]):
        raise ValueError("Invalid archive name in receipt.")
    archive = directory / name
    if not archive.is_file() or archive.is_symlink() or digest(archive) != receipt["sha256"]:
        raise ValueError("Cached preview archive is missing or damaged; move it aside and retry.")
    return archive
def obtain(cache, sha, target, origin, producer):
    directory = cache / sha / target / origin
    if directory.exists():
        return verify(directory, sha, target, origin)
    directory.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".preview-", dir=directory.parent) as temp:
        staging = Path(temp) / "artifact"
        staging.mkdir()
        archive = producer(staging)
        receipt = dict(revision=sha, target=target, origin=origin,
                       archive=archive.name, sha256=digest(archive))
        (staging / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
        verify(staging, sha, target, origin)
        try:
            staging.rename(directory)
        except OSError:
            if not directory.exists():
                raise
        return verify(directory, sha, target, origin)

def local_build(staging, target, sha):
    name = "hickory-simple-" + sha + "-" + target + TARGETS[target]
    archive = staging / name
    if target.startswith("macos-"):
        command("just", "build-desktop-app", "Debug")
        app = ROOT / "target/simple-app/Debug/Hickory Simple.app"
        command("ditto", "-c", "-k", "--keepParent", str(app), str(archive))
    else:
        os_name = target.split("-")[0]
        command("just", "simple-build", os_name)
        app = ROOT / f"target/simple-{os_name}/app"
        command("tar", "-czf", str(archive), "-C", str(app), ".")
    if revision() != sha:
        raise ValueError("Checkout changed during the build; refusing to label the archive.")
    return archive

def fetch(staging, target, sha, run_id):
    run = json.loads(output("gh", "api", f"repos/{REPO}/actions/runs/{run_id}"))
    validate_run(run, sha)
    command("gh", "run", "download", run_id, "--repo", REPO,
            "--name", "simple-" + target, "--dir", str(staging))
    return hosted_archive(staging, target)

def import_archive(staging, source, sha, target, checksum):
    receipt = json.loads((source / "receipt.json").read_text())
    archive = verify(source, sha, target, receipt["origin"])
    if digest(archive) != checksum:
        raise ValueError("Copied archive differs from the independently supplied checksum.")
    destination = staging / archive.name
    shutil.copyfile(archive, destination)
    if digest(destination) != checksum:
        raise ValueError("Copied archive changed during import.")
    return destination

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["build", "fetch", "import"])
    parser.add_argument("--target", choices=TARGETS)
    parser.add_argument("--run", help="Explicit GitHub Unstable Release run ID")
    parser.add_argument("--from", dest="source", type=Path, help="Explicit copied receipt directory")
    parser.add_argument("--sha256", help="Expected archive SHA-256 from the trusted producer")
    args = parser.parse_args()
    try:
        sha = revision()
        target = args.target or native_target()
        if args.action != "import" and (args.source or args.sha256):
            raise ValueError("Only import accepts a source directory and checksum.")
        if args.action == "build":
            if args.run or target != native_target():
                raise ValueError("Local build requires the current native target and no run ID.")
            origin = "native-debug"
            producer = lambda path: local_build(path, target, sha)
        elif args.action == "fetch":
            if not args.run or not re.fullmatch(r"[1-9][0-9]*", args.run):
                raise ValueError("Fetch requires a numeric GitHub workflow run ID.")
            origin = "github-" + args.run
            producer = lambda path: fetch(path, target, sha, args.run)
        else:
            if args.run or not args.source or not args.sha256 or not re.fullmatch(r"[0-9a-f]{64}", args.sha256):
                raise ValueError("Import requires a copied receipt directory and lowercase SHA-256, not a run ID.")
            origin = "import-" + args.sha256
            producer = lambda path: import_archive(path, args.source, sha, target, args.sha256)
        archive = obtain(ROOT / "target/preview-artifacts", sha, target, origin, producer)
        print(f"Verified archive (not installed or launched): {archive}")
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"Preview artifact: {exc}\n")

if __name__ == "__main__":
    main()
