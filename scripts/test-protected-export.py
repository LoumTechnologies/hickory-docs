"""Focused protected exporter fixtures for the customer runner and shared gate."""
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("runner", ROOT / "scripts/protected-export-runner.py")
runner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)
GOOD = ROOT / "ci/protected-export.py"
# The faulty worker reports success for every input. Its grouping key wrongly
# doubles as the record identity, which a unique-key public case cannot see.
BAD = """
import json, sys
for row in {row["group"]: row for row in json.load(sys.stdin)}.values():
    print(json.dumps(row))
print('export succeeded', file=sys.stderr)
"""

def execute(rows, argv):
    return subprocess.run([sys.executable, *argv], input=json.dumps(rows).encode(),
                          capture_output=True, check=True, timeout=3)


class ProtectedExportTests(unittest.TestCase):
    # Guarantee: .hickory-source/guarantees/verification/continuous-verification/protected-export.md
    def test_receiver_and_gate_keep_failure_and_repaired_control(self):
        public = [dict(id=str(i), group=str(i), amount=i) for i in range(3)]
        self.assertEqual(runner.receive(execute(public, ["-c", BAD]).stdout), public)
        case = runner.fresh_case()
        outcome = execute(case, ["-c", BAD])
        self.assertIn(b"export succeeded", outcome.stderr)
        self.assertEqual(outcome.returncode, 0)

        def capture(rows, received, sha):
            now = runner.now_ms()
            return dict(repository="fixture/customer", candidate=sha * 40, candidate_sha256=sha * 64,
                        approved_revision="c" * 40, run="local-fixture/" + sha, runtime="owned fixture subprocess",
                        assigned_ms=now, started_ms=now, finished_ms=now, input=rows,
                        received=received, exit_code=0, public_fixture_passed=True)

        def gate(folder, case, received, sha, expected_status):
            source = folder / f"capture-{sha}.json"
            source.write_text(json.dumps(capture(case, received, sha)))
            report = folder / sha
            result = subprocess.run([str(ROOT/"target/debug/examples/protected_export_gate"),
                                     "capture", str(source), str(report)], check=False)
            self.assertEqual(result.returncode, int(expected_status != "passed"))
            review = json.loads((report / "verification-review.json").read_text())
            stage = review["selected"]["stages"][0]
            self.assertEqual(stage["status"], expected_status)
            self.assertEqual(stage["binding"]["candidate"]["commit"]["revision"], sha * 40)
            self.assertNotIn(case[0]["id"], (report / "verification-review.json").read_text())
            return stage, review

        with tempfile.TemporaryDirectory() as temporary:
            folder = Path(temporary)
            failed, review = gate(folder, case, runner.receive(outcome.stdout), "a", "failed")
            self.assertEqual(failed["reason"], "expected_value_mismatch")
            received = json.loads(review["receipts"][0])["observation"]["value"]
            self.assertEqual(received["records"], len(case) - 1)
            self.assertTrue(received["candidate_exited_zero"])
            # Re-run the disclosed regression, then give the repaired worker a fresh assignment.
            self.assertEqual(runner.receive(execute(case, [str(GOOD)]).stdout), case)
            new_case = runner.fresh_case()
            passed, _ = gate(folder, new_case, runner.receive(execute(new_case, [str(GOOD)]).stdout), "b", "passed")
            self.assertNotEqual(passed["binding"]["inputs_sha256"], failed["binding"]["inputs_sha256"])
            self.assertTrue((folder / "a" / "verification-review.json").is_file())
            missing, _ = gate(folder, new_case, None, "d", "unknown")
            self.assertEqual(missing["reason"], "observer_unknown")

    def test_required_admission_replays_missing_mismatched_and_expired_evidence(self):
        command = str(ROOT/"target/debug/examples/protected_export_gate")
        rows = runner.fresh_case()
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "capture.json"
            now = runner.now_ms()
            capture = dict(repository="fixture/customer", candidate="a"*40, candidate_sha256="a"*64,
                           approved_revision="c"*40, run="local-fixture/1", runtime="owned fixture subprocess",
                           assigned_ms=now, started_ms=now, finished_ms=now, input=rows, received=rows, exit_code=0, public_fixture_passed=True)
            source.write_text(json.dumps(capture))
            report = root / "report"
            subprocess.run([command, "capture", str(source), str(report)], check=True)
            approval = root / "approved.json"

            def admit(head, output=approval, directory=report):
                return subprocess.run([command, "admit", str(directory), "fixture/customer", head,
                                       "c"*40, "local-fixture/1", str(output)], capture_output=True)

            self.assertNotEqual(admit("b"*40).returncode, 0)
            self.assertFalse(approval.exists())
            self.assertEqual(admit("a"*40).returncode, 0)
            self.assertEqual(json.loads(approval.read_text())["candidate"]["commit"]["revision"], "a"*40)
            approve_missing = root / "missing.json"
            stored = report / "verification-review.json"
            original = json.loads(stored.read_text())
            stored.unlink()
            self.assertNotEqual(admit("a"*40, approve_missing).returncode, 0)
            self.assertFalse(approve_missing.exists())
            original["receipts"][0] += " "
            stored.write_text(json.dumps(original))
            self.assertNotEqual(admit("a"*40, approve_missing).returncode, 0)
            # The core gate also refuses a correctly bound but expired receipt.
            stale = root / "stale"
            for key in ("assigned_ms", "started_ms", "finished_ms"):
                capture[key] -= 16 * 60 * 1000
            source.write_text(json.dumps(capture))
            past = subprocess.run([command, "capture", str(source), str(stale)], capture_output=True)
            self.assertNotEqual(past.returncode, 0)
            result = admit("a"*40, approve_missing, stale)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(b"Expired", result.stderr)

    def test_receiver_refuses_candidate_decision_shapes(self):
        for raw in (b'{"status":"success"}', b'{"id":"x","group":"sample","amount":true}'):
            with self.assertRaises(ValueError):
                runner.receive(raw)


if __name__ == "__main__":
    unittest.main()
