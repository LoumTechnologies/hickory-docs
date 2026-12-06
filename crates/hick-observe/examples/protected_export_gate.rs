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
