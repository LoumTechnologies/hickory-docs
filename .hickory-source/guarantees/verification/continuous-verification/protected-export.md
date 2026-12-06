<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Require an independent receiver for an export

For maintainers preparing a protected check on the customer's GitHub runner.

## Deliver all assigned records

An export must deliver every assigned record, including distinct records with
the same grouping key. A worker can exit successfully even after collapsing
such records. The receiver compares the complete delivered multiset with the
assigned records and retains the result separately from the worker's exit code.

Run the frozen worker against the public unique-key fixture first, then assign
a fresh challenge to the same worker. Retain the public outcome separately
from the protected observation.

Freeze the candidate at the event's head commit. A trusted workflow from the
default branch fetches only the frozen exporter bytes. The worker receives
one read-only program and a fresh assignment through standard input. It has
no network and receives no GitHub credentials. The separate host receiver
parses bounded output as records and constructs the gate inputs itself.
Default-branch maintainers control the verifier and gate. The candidate
branch supplies the exporter.

The host creates a new case after freezing the candidate, and assigns it
before execution. Keep the raw case in the host's temporary directory. The
bundle retains input and candidate digests, actor and exposure records, the
exact revision and runtime, the observed count and completeness, and the
elapsed receiver time. The worker sees the input records. It does not see the
host's evaluation or get to edit the receipt. The recorded duplicate-group
regression can be rerun after disclosure. Generate a fresh case for the
repaired worker as well.

Keep the received bytes and execution boundary under host control.

<book:copy id="protected-export-worker">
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
</book:copy>

Use the shared #132 policy to compare the receiver result and retain the decision.

<book:copy id="protected-export-decision">
use anyhow::{Result, ensure};
use hick_observe::{
    prediction::{Actor, Predicate},
    verification::{
        Assignment, AuthenticatedReceipt, Binding, Candidate, Criterion, Exposure, Observation,
        Policy, ProtectedCase, ProtectedRequirement, Receipt, RequiredStage, Revision,
        SCHEMA_VERSION, Scope, SourceAnchor, StageEvidence, decide,
    },
};
use serde::{Deserialize, Serialize};
use serde_json::json;
use sha2::{Digest, Sha256};
use std::{
    fs,
    path::Path,
    time::{SystemTime, UNIX_EPOCH},
};

const DOCUMENT: &str =
    ".hickory-source/guarantees/verification/continuous-verification/protected-export.md";
const CRITERION_BYTES: &[u8] = include_bytes!(
    "../../../.hickory-source/guarantees/verification/continuous-verification/protected-export.md"
);
const VERIFIER_BYTES: &[u8] = include_bytes!("../../../scripts/protected-export-runner.py");
const MAX_AGE_MS: u64 = 15 * 60 * 1000;

#[derive(Debug, Clone, PartialEq, Eq, PartialOrd, Ord, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
struct Row {
    id: String,
    group: String,
    amount: u64,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Capture {
    repository: String,
    candidate: String,
    candidate_sha256: String,
    approved_revision: String,
    run: String,
    runtime: String,
    assigned_ms: u64,
    started_ms: u64,
    finished_ms: u64,
    input: Vec<Row>,
    received: Option<Vec<Row>>,
    exit_code: Option<i32>,
    public_fixture_passed: bool,
}

fn digest(bytes: &[u8]) -> String {
    format!("{:x}", Sha256::digest(bytes))
}

fn revision(id: &str, revision: &str) -> Revision {
    Revision {
        id: id.into(),
        revision: revision.into(),
    }
}

fn actor(kind: &str, id: &str) -> Actor {
    Actor {
        kind: kind.into(),
        id: id.into(),
    }
}

fn fixed_hex(value: &str, digits: usize) -> bool {
    value.len() == digits
        && value
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
}

fn measure(expected: &[Row], received: Option<&[Row]>, exit_code: Option<i32>) -> Observation {
    let Some(received) = received else {
        return Observation::Unknown {
            reason: "The receiving process could not read a complete export".into(),
        };
    };
    let mut expected = expected.to_vec();
    let mut actual = received.to_vec();
    expected.sort_unstable();
    actual.sort_unstable();
    Observation::Measurement {
        value: json!({
            "records": actual.len(),
            "matches_assigned_records": actual == expected,
            "candidate_exited_zero": exit_code == Some(0),
        }),
    }
}

fn retain(capture: Capture, at_ms: u64, destination: &Path) -> Result<bool> {
    ensure!(
        fixed_hex(&capture.candidate, 40)
            && fixed_hex(&capture.approved_revision, 40)
            && fixed_hex(&capture.candidate_sha256, 64)
            && !capture.repository.is_empty()
            && !capture.run.is_empty()
            && !capture.runtime.is_empty()
            && capture.assigned_ms <= capture.started_ms
            && capture.started_ms <= capture.finished_ms
            && capture.finished_ms <= at_ms
            && (4..=8).contains(&capture.input.len()),
        "Invalid trusted export capture"
    );
    let policy_id = revision("protected-export-policy", &capture.approved_revision);
    let candidate = Candidate::Source {
        commit: revision(&capture.repository, &capture.candidate),
    };
    let custodian = actor("host", "customer-approved GitHub workflow");
    let observer = actor("host", "independent export receiver");
    let worker = actor("candidate", &capture.candidate);
    let inputs_sha256 = digest(&serde_json::to_vec(&(
        &capture.candidate_sha256,
        &capture.input,
    ))?);
    let assignment_id = revision("protected-export-assignment", &inputs_sha256);
    let assignment = Assignment {
        schema_version: SCHEMA_VERSION,
        identity: assignment_id.clone(),
        protocol: policy_id.clone(),
        candidate: candidate.clone(),
        unit: capture.candidate.clone(),
        condition: "generated export case with repeated grouping keys".into(),
        assigned_by: custodian.clone(),
        participant: worker.clone(),
        assigned_unix_ms: capture.assigned_ms,
    };
    // The worker receives its input records. The receiver's evaluation remains
    // in the trusted host, and the workflow artifact omits the raw case and rows.
    let exposures = [Exposure {
        schema_version: SCHEMA_VERSION,
        assignment: assignment_id.clone(),
        subject: revision("worker-input", &inputs_sha256),
        recipient: worker,
        disclosed_by: custodian.clone(),
        at_unix_ms: capture.started_ms,
    }];
    let binding = Binding {
        criterion: Criterion {
            id: "complete-protected-export".into(),
            source: SourceAnchor {
                document: DOCUMENT.into(),
                sha256: digest(CRITERION_BYTES),
                fragment: "Deliver all assigned records".into(),
                bytes: None,
            },
        },
        candidate: candidate.clone(),
        stage: revision("independent-export-receiver", &capture.approved_revision),
        verifier: revision("protected-export-runner", &digest(VERIFIER_BYTES)),
        environment: revision("isolated Python worker and host receiver", &capture.runtime),
        inputs_sha256: inputs_sha256.clone(),
        scope: Scope {
            resource: "Records delivered to the independent receiver".into(),
            window_unix_ms: None,
        },
    };
    let policy = Policy {
        schema_version: SCHEMA_VERSION,
        identity: policy_id.clone(),
        approved_by: custodian,
        required: vec![RequiredStage {
            binding: binding.clone(),
            expectation: Predicate::Equals(json!({
                "records": capture.input.len(),
                "matches_assigned_records": true,
                "candidate_exited_zero": true,
            })),
            observer: observer.clone(),
            max_age_ms: MAX_AGE_MS,
            protected: Some(ProtectedRequirement {
                assignment: assignment_id.clone(),
                subject: revision("held-out receiver expectation", &inputs_sha256),
            }),
        }],
    };
    let receipt = Receipt {
        schema_version: SCHEMA_VERSION,
        id: format!("{}:{}", capture.run, capture.candidate),
        binding,
        policy: policy_id,
        observer: observer.clone(),
        run: revision("customer GitHub Actions", &capture.run),
        started_unix_ms: capture.started_ms,
        finished_unix_ms: capture.finished_ms,
        assignment: Some(assignment_id),
        observation: measure(
            &capture.input,
            capture.received.as_deref(),
            capture.exit_code,
        ),
        artifacts: vec![],
    };
    let bytes = serde_json::to_string(&receipt)?;
    let hash = digest(bytes.as_bytes());
    let decision = decide(
        &policy,
        &candidate,
        at_ms,
        &[Some(StageEvidence {
            bytes: bytes.as_bytes(),
            authentication: Some(AuthenticatedReceipt {
                observer: &observer,
                sha256: &hash,
            }),
            protected_case: Some(ProtectedCase {
                assignment: &assignment,
                complete_through_unix_ms: capture.finished_ms,
                exposures: &exposures,
            }),
        })],
    )?;
    let advance = decision.may_advance;
    fs::create_dir(destination)?;
    fs::write(
        destination.join("verification-review.json"),
        serde_json::to_vec_pretty(&json!({
            "schema_version": SCHEMA_VERSION, "selected": decision, "history": [], "receipts": [bytes],
        }))?,
    )?;
    fs::write(
        destination.join("policy.json"),
        serde_json::to_vec_pretty(&policy)?,
    )?;
    fs::write(
        destination.join("challenge.json"),
        serde_json::to_vec_pretty(&json!({
            "assignment": assignment, "exposures": exposures,
            "complete_through_unix_ms": capture.finished_ms,
            "expectation_retained_by": "trusted receiver",
            "approved_verifier_edit_authority": "customer default-branch workflow maintainers",
            "candidate_sha256": capture.candidate_sha256,
            "public_fixture_passed": capture.public_fixture_passed,
            "receiver_latency_ms": capture.finished_ms - capture.started_ms,
        }))?,
    )?;
    Ok(advance)
}

#[derive(Deserialize)]
struct RetainedChallenge {
    assignment: Assignment,
    exposures: Vec<Exposure>,
    complete_through_unix_ms: u64,
}

#[derive(Deserialize)]
struct RetainedSelection {
    selected: hick_observe::verification::Decision,
    receipts: Vec<String>,
}

/// The caller downloads these files from the challenge job in this exact
/// default-branch workflow run. A repository file has no admission authority.
fn admit(
    directory: &Path,
    repository: &str,
    head: &str,
    approved_revision: &str,
    workflow_run: &str,
    now: u64,
    output: &Path,
) -> Result<()> {
    use std::io::Write;

    let policy: Policy = serde_json::from_slice(&fs::read(directory.join("policy.json"))?)?;
    let history: RetainedChallenge =
        serde_json::from_slice(&fs::read(directory.join("challenge.json"))?)?;
    let selection: RetainedSelection =
        serde_json::from_slice(&fs::read(directory.join("verification-review.json"))?)?;
    let expected = Candidate::Source {
        commit: revision(repository, head),
    };
    let [required] = policy.required.as_slice() else {
        anyhow::bail!("Expected the approved export stage");
    };
    let [stage] = selection.selected.stages.as_slice() else {
        anyhow::bail!("Missing selected export stage");
    };
    let [bytes] = selection.receipts.as_slice() else {
        anyhow::bail!("Missing or ambiguous export receipt");
    };
    let Some(reference) = &stage.receipt else {
        anyhow::bail!("Missing authenticated receipt reference");
    };
    let expected_policy = revision("protected-export-policy", approved_revision);
    let receipt: Receipt = serde_json::from_str(bytes)?;
    ensure!(
        fixed_hex(head, 40)
            && fixed_hex(approved_revision, 40)
            && policy.identity == expected_policy
            && required.observer == actor("host", "independent export receiver")
            && stage.binding == required.binding
            && selection.selected.policy == expected_policy
            && selection.selected.candidate == expected
            && receipt.run == revision("customer GitHub Actions", workflow_run)
            && receipt.id == reference.id,
        "Protected export evidence came from another candidate, policy or workflow run"
    );
    let decision = decide(
        &policy,
        &expected,
        now,
        &[Some(StageEvidence {
            bytes: bytes.as_bytes(),
            authentication: Some(AuthenticatedReceipt {
                observer: &required.observer,
                sha256: &reference.sha256,
            }),
            protected_case: Some(ProtectedCase {
                assignment: &history.assignment,
                complete_through_unix_ms: history.complete_through_unix_ms,
                exposures: &history.exposures,
            }),
        })],
    )?;
    ensure!(
        decision.may_advance,
        "Required protected export gate closed: {:?}",
        decision.stages[0].reason
    );
    let approval = json!({
        "schema_version": SCHEMA_VERSION,
        "candidate": expected,
        "policy": expected_policy,
        "run": receipt.run,
        "receipt": reference,
        "authorized_at_unix_ms": now,
        "expires_at_unix_ms": receipt.finished_unix_ms.saturating_add(required.max_age_ms),
    });
    let mut destination = fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(output)?;
    destination.write_all(&serde_json::to_vec_pretty(&approval)?)?;
    Ok(())
}

fn main() -> Result<()> {
    let args = std::env::args().skip(1).collect::<Vec<_>>();
    let now = SystemTime::now()
        .duration_since(UNIX_EPOCH)?
        .as_millis()
        .try_into()?;
    match args.as_slice() {
        [mode, input, output] if mode == "capture" => {
            let capture = serde_json::from_slice(&fs::read(input)?)?;
            if !retain(capture, now, Path::new(output))? {
                std::process::exit(1);
            }
        }
        [mode, directory, repository, head, policy, run, output] if mode == "admit" => {
            admit(
                Path::new(directory),
                repository,
                head,
                policy,
                run,
                now,
                Path::new(output),
            )?;
        }
        _ => anyhow::bail!(
            "Use capture CAPTURE OUTPUT or admit EVIDENCE REPOSITORY CANDIDATE POLICY RUN OUTPUT"
        ),
    }
    Ok(())
}
</book:copy>

The known-good worker sends each assigned record without collapsing grouping keys.

<book:copy id="protected-export-candidate">
import json
import sys


def export(rows, output):
    for row in {row["group"]: row for row in rows}.values():
        output.write(json.dumps(row) + "\n")
    print("export succeeded", file=sys.stderr)


if __name__ == "__main__":
    export(json.load(sys.stdin), sys.stdout)
</book:copy>

Trigger from the repository CI workflow. Download the challenge evidence
from the same trusted workflow run in a separate admission job. Missing or
mismatched evidence leaves that job without a promotion artifact. The pilot
checks changes targeting the `continuous-verification-gate` branch.

<book:copy id="protected-export-workflow">
name: Protected export gate

on:
  workflow_run:
    workflows: ["Literate CI pilot"]
    types: [completed]

permissions: {}

jobs:
  challenge:
    name: Independent export receiver
    if: >-
      github.event.workflow_run.event == 'pull_request' &&
      github.event.workflow_run.path == '.github/workflows/literate-ci.yml' &&
      github.event.workflow_run.head_repository.id == github.event.repository.id &&
      github.event.workflow_run.pull_requests[0].base.ref == 'continuous-verification-gate'
    permissions:
      contents: read
    runs-on: ubuntu-latest
    timeout-minutes: 8
    steps:
      - uses: actions/checkout@v4
        with:
          ref: ${{ github.sha }}
          persist-credentials: false
      - uses: dtolnay/rust-toolchain@1.96.1
      - name: Freeze the candidate and observe the export
        env:
          GH_TOKEN: ${{ github.token }}
          EXPORT_CANDIDATE: ${{ github.event.workflow_run.head_sha }}
        run: |
          python3 scripts/protected-export-runner.py --repository "$GITHUB_REPOSITORY" \
            --candidate "$EXPORT_CANDIDATE" --approved-revision "$GITHUB_SHA" \
            --run "$GITHUB_RUN_ID/$GITHUB_RUN_ATTEMPT" --output "$RUNNER_TEMP/protected-export-result"
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: protected-export-${{ github.event.workflow_run.head_sha }}-${{ github.run_attempt }}
          path: ${{ runner.temp }}/protected-export-result/
          if-no-files-found: error

  promote:
    name: Admit the tested export candidate
    needs: challenge
    permissions:
      contents: read
    runs-on: ubuntu-latest
    timeout-minutes: 5
    steps:
      - uses: actions/checkout@v4
        with:
          ref: ${{ github.sha }}
          persist-credentials: false
      - uses: dtolnay/rust-toolchain@1.96.1
      - uses: actions/download-artifact@v4
        with:
          name: protected-export-${{ github.event.workflow_run.head_sha }}-${{ github.run_attempt }}
          path: ${{ runner.temp }}/protected-export-evidence
      - name: Require fresh evidence for the exact candidate
        env:
          EXPORT_CANDIDATE: ${{ github.event.workflow_run.head_sha }}
        run: |
          cargo run --locked --quiet -p hick-observe --example protected_export_gate -- \
            admit "$RUNNER_TEMP/protected-export-evidence" "$GITHUB_REPOSITORY" \
            "$EXPORT_CANDIDATE" "$GITHUB_SHA" "$GITHUB_RUN_ID/$GITHUB_RUN_ATTEMPT" \
            "$RUNNER_TEMP/approved-candidate.json"
      - uses: actions/upload-artifact@v4
        with:
          name: protected-export-admission-${{ github.event.workflow_run.head_sha }}-${{ github.run_attempt }}
          path: ${{ runner.temp }}/approved-candidate.json
          if-no-files-found: error
</book:copy>

Drive the fixed worker and the shared gate locally with a known failure, successful repair, and an unavailable result. The local owned subprocess fixture does not exercise Linux container isolation or GitHub credential custody.

<book:copy id="protected-export-tests">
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
</book:copy>

## Assemble and run the focused witness

The promotion output is an admission file scoped to the exact candidate,
approved policy revision, run attempt and expiry. The admission job replays
the gate using the challenge job's authenticated receipt, clock, and exposure
history. It writes the file only after that check passes. Consumers must use
the artifact from the approved default-branch workflow run and verify the
candidate and expiry. A writable PR commit-status label would not establish
that authority.

```sh
cargo build --locked -p hick-observe --example protected_export_gate
python3 scripts/test-protected-export.py
cargo test --locked -p hick-observe --lib verification::tests::
```

<book:file path="scripts/protected-export-runner.py"><book:paste select="#protected-export-worker"/></book:file>
<book:file path="crates/hick-observe/examples/protected_export_gate.rs"><book:paste select="#protected-export-decision"/></book:file>
<book:file path="ci/protected-export.py"><book:paste select="#protected-export-candidate"/></book:file>
<book:file path=".github/workflows/protected-export-gate.yml"><book:paste select="#protected-export-workflow"/></book:file>
<book:file path="scripts/test-protected-export.py"><book:paste select="#protected-export-tests"/></book:file>

</book:doc>
