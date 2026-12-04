<preview:doc xmlns:preview="http://www.hickorydocs.com/1.0">
# Reuse an explicitly requested preview build

For the engineer dogfooding Hickory on several machines: avoid recompilation by
keeping a finished archive beside a receipt. This is a first, deliberately
manual artifact boundary. It neither grants a peer execution permission nor
starts a build when a peer connects. GitHub is an optional archive transport;
the existing release workflow still owns its publishing policy.

A checkout must be clean before selecting its revision. A dirty tree has no
commit identity that describes its contents. Separate locally produced debug
previews from hosted workflow artifacts; the latter are qualified only by the
actual workflow and are not claimed to have passed just because they exist.

<preview:copy id="preview-inputs">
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
</preview:copy>

A hosted run must be a push of this exact full revision in the repository's
Unstable Release workflow. An artifact's name or short SHA is not enough.
The checksum file must name the single expected archive, and the bytes must
match before a receipt is created. This detects transfer corruption, not a
compromised builder; use only builders you independently trust.

<preview:copy id="preview-integrity">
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
</preview:copy>

Treat a failed build, missing upload or wrong hash as a missing artifact.
Construct in a private temporary sibling directory and rename only after
validation; a concurrent request may win the rename but must still pass the
same receipt and byte checks. Never overwrite an existing cached entry.
The local builder runs only a fixed native recipe chosen explicitly at the
terminal. No repository-supplied job string, peer request, or automatic launch
is accepted. Native development builds retain Cargo's normal incremental cache.

<preview:copy id="preview-transaction">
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
</preview:copy>

## Focused witnesses

A fake producer is sufficient to establish the cache boundary, not the native
build's success. Verify that each exact request uses its cached bytes, a
different revision does not reuse them, and a bad transfer never becomes a
usable artifact. No network or GUI is needed for these tests.

<preview:copy id="preview-witnesses">
import importlib.util
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location(
    "preview", Path(__file__).resolve().parents[1] / "preview-artifact.py")
preview = importlib.util.module_from_spec(spec)
spec.loader.exec_module(preview)

class PreviewTests(unittest.TestCase):
    def test_cache_revision_and_damage(self):
        with tempfile.TemporaryDirectory() as root:
            calls = []
            def produce(path):
                calls.append(path)
                archive = path / "example.zip"
                archive.write_bytes(b"archive")
                return archive
            cache = Path(root)
            first = preview.obtain(cache, "a", "macos-arm64", "native-debug", produce)
            self.assertEqual(first, preview.obtain(cache, "a", "macos-arm64", "native-debug", produce))
            self.assertEqual(len(calls), 1)
            self.assertNotEqual(first, preview.obtain(cache, "b", "macos-arm64", "native-debug", produce))
            first.write_bytes(b"damaged")
            with self.assertRaisesRegex(ValueError, "damaged"):
                preview.obtain(cache, "a", "macos-arm64", "native-debug", produce)
            self.assertEqual(len(calls), 2)

    def test_failed_producer_has_no_cache_entry(self):
        with tempfile.TemporaryDirectory() as root:
            cache = Path(root)
            def fail(path):
                (path / "partial.zip").write_bytes(b"partial")
                raise ValueError("failed transfer")
            with self.assertRaisesRegex(ValueError, "failed transfer"):
                preview.obtain(cache, "a", "macos-arm64", "github-1", fail)
            self.assertFalse((cache / "a/macos-arm64/github-1").exists())

    def test_import_requires_producer_checksum_and_matching_revision(self):
        with tempfile.TemporaryDirectory() as root:
            cache = Path(root)
            def produce(path):
                archive = path / "example.zip"
                archive.write_bytes(b"archive")
                return archive
            archive = preview.obtain(cache, "a", "macos-arm64", "native-debug", produce)
            destination = cache / "import"
            destination.mkdir()
            with self.assertRaisesRegex(ValueError, "checksum"):
                preview.import_archive(destination, archive.parent, "a", "macos-arm64", "0" * 64)
            with self.assertRaisesRegex(ValueError, "revision"):
                preview.import_archive(destination, archive.parent, "b", "macos-arm64", preview.digest(archive))
            copied = preview.import_archive(destination, archive.parent, "a", "macos-arm64", preview.digest(archive))
            self.assertEqual(copied.read_bytes(), archive.read_bytes())

    def test_run_identity_and_archive_checksum(self):
        run = dict(head_sha="a" * 40, event="push",
                   path=".github/workflows/unstable-release.yml",
                   head_repository=dict(full_name=preview.REPO))
        preview.validate_run(run, "a" * 40)
        with self.assertRaises(ValueError):
            preview.validate_run(run, "b" * 40)
        with tempfile.TemporaryDirectory() as root:
            path = Path(root)
            archive = path / "hickory-simple-v-macos-arm64.zip"
            archive.write_bytes(b"archive")
            checksum = archive.with_name(archive.name + ".sha256")
            checksum.write_text(preview.digest(archive) + "  " + archive.name + "\n")
            self.assertEqual(preview.hosted_archive(path, "macos-arm64"), archive)
            checksum.write_text("0" * 64 + "  " + archive.name + "\n")
            with self.assertRaisesRegex(ValueError, "checksum"):
                preview.hosted_archive(path, "macos-arm64")

if __name__ == "__main__":
    unittest.main()
</preview:copy>

<preview:file path="scripts/preview-artifact.py"><preview:paste select="#preview-inputs"/><preview:paste select="#preview-integrity"/><preview:paste select="#preview-transaction"/></preview:file>
<preview:file path="scripts/tests/test_preview_artifact.py"><preview:paste select="#preview-witnesses"/></preview:file>

On each machine pull the same source revision first. Explicitly approve a
native build with `just preview-build`, or select an existing workflow run
with `just preview-fetch RUN_ID`. The printed archive and its sibling
receipt can be copied intentionally to another trusted machine; send its
SHA-256 separately through a trusted channel, then on the receiving machine run
`just preview-import /path/to/copied/directory SHA256`. Import checks the current
revision, target, receipt and independently supplied digest before caching; it
does not extract or launch the archive. Receipts are not signed attestations. The cache is not a shared scheduler,
and an absent build is never triggered by pairing. This first step does not
implement fleet advertisement, remote execution, or automatic updates.

</preview:doc>
