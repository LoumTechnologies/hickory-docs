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
