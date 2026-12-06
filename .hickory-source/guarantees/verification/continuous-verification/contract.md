<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Bind verification evidence to the revision it measures

For maintainers adding a verification stage, projecting a result in Coverage,
or deciding whether a candidate can advance.

A saved result can answer a criterion only for the candidate, verifier, inputs,
environment and measured scope recorded at execution. A policy can require
several such answers. Each must be current, satisfy the criterion and come from
the authority approved for its stage. Keep older receipts and decisions so a
reviewer can open the exact attempt that produced them.

## Identify what was checked

A criterion has a stable project-local ID and an anchor in an exact saved
document. An adapter can use the existing named cell or declaration as the
anchor, adding a range only when it has established the range against those
bytes. A renderer resolves document anchors through the existing source
relationship tools. An anchor by itself carries no implementation or test credit.

Use a commit identity for a source candidate. A deployment names both the
artifact digest and the deployment identity so observations from two rollouts of
the same artifact remain distinct. A measured scope names the resource and,
where applicable, the interval it actually covered. An adapter with an ambiguous
deployment mapping records an unknown result.

<book:copy id="cv-evidence-binding">
use crate::prediction::{Actor, Predicate};
use anyhow::{Result, ensure};
use serde::{Deserialize, Serialize};
use serde_json::Value;
use sha2::{Digest, Sha256};
use std::{collections::BTreeSet, ops::Range};

pub const SCHEMA_VERSION: u32 = 1;

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Revision {
    pub id: String,
    /// Immutable revision in the namespace of the ID.
    pub revision: String,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct SourceAnchor {
    pub document: String,
    pub sha256: String,
    pub fragment: String,
    /// Optional zero-based half-open byte range in the captured document.
    pub bytes: Option<Range<usize>>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Criterion {
    pub id: String,
    pub source: SourceAnchor,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(tag = "kind", rename_all = "snake_case", deny_unknown_fields)]
pub enum Candidate {
    Source {
        commit: Revision,
    },
    Deployment {
        deployment: Revision,
        artifact_sha256: String,
    },
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Scope {
    pub resource: String,
    /// Half-open interval in Unix milliseconds, when applicable.
    pub window_unix_ms: Option<Range<u64>>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Binding {
    pub criterion: Criterion,
    pub candidate: Candidate,
    pub stage: Revision,
    pub verifier: Revision,
    pub environment: Revision,
    pub inputs_sha256: String,
    pub scope: Scope,
}
</book:copy>

## Record observations and who could see the case

A receipt keeps the original observation, including unknowns with a reason.
A zero exit status, a candidate's claim, and a deployment event can all be
retained as signals. Only a measured value admitted by the stage can be compared
with its approved expectation. Each artifact reference pins an immutable
revision and a visibility label. Publication still selects individual records
and enforces access. The visibility label provides display metadata.

Assign challenges and experiment arms under an approved protocol revision.
Record disclosures with subject, recipient, source and time. For a protected
check the host supplies an authenticated exposure history that covers the
assignment through the observation. An event delivered to the implementation
actor in that interval invalidates independence. A history gap also leaves the
gate closed. The same assignment and exposure records can document actual
treatment and assessor blinding in a paired study.

<book:copy id="cv-evidence-records">
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum Visibility {
    SelectedForPublication,
    Restricted,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct ArtifactRef {
    pub uri: String,
    pub revision: String,
    pub visibility: Visibility,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(tag = "kind", rename_all = "snake_case", deny_unknown_fields)]
pub enum Observation {
    Measurement { value: Value },
    Signal { value: Value, reason: String },
    Unknown { reason: String },
    Unrun { reason: String },
    Blocked { reason: String },
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(deny_unknown_fields)]
pub struct Receipt {
    pub schema_version: u32,
    pub id: String,
    pub binding: Binding,
    pub policy: Revision,
    pub observer: Actor,
    pub run: Revision,
    pub started_unix_ms: u64,
    pub finished_unix_ms: u64,
    pub assignment: Option<Revision>,
    pub observation: Observation,
    pub artifacts: Vec<ArtifactRef>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Assignment {
    pub schema_version: u32,
    pub identity: Revision,
    pub protocol: Revision,
    pub candidate: Candidate,
    pub unit: String,
    pub condition: String,
    pub assigned_by: Actor,
    pub participant: Actor,
    pub assigned_unix_ms: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Exposure {
    pub schema_version: u32,
    pub assignment: Revision,
    pub subject: Revision,
    pub recipient: Actor,
    pub disclosed_by: Actor,
    pub at_unix_ms: u64,
}

/// Host-supplied history for one exact assignment and subject, including earlier
/// exposure of the same case to the participant. An empty event list is useful
/// only when the host can independently establish the completeness watermark.
pub struct ProtectedCase<'a> {
    pub assignment: &'a Assignment,
    pub complete_through_unix_ms: u64,
    pub exposures: &'a [Exposure],
}
</book:copy>

## Decide advancement using the approved stage requirements

Construct the policy and authentication inputs inside the trusted integration.
For example, the runner will fetch an approved workflow from outside the
candidate's authority and attest the exact receipt bytes from an independent
receiver. The JSON schema carries observer claims so the reader can inspect
them. Only the host can supply an authenticated observer and receipt digest to
the evaluator. An approved observer must control how the measured result is
classified. Candidate output, including telemetry, stays input data to that
observer.

Call the evaluator with the current policy's exact requirements and the selected
attempt for each stage. Keep previous attempts as separate records. When a
selection is stale or unknown, do not search history for a pass. A decision
records the target, policy and time along with its stage results. The inspector
and browser viewer can join a result to the authorized receipt by its digest.
Expected values belong to the stage. Observed values and artifact references
stay in the receipt. Treat the full decision and receipt as restricted until a
publication policy authorizes each field. A protected expected value can itself
reveal the answer.

<book:copy id="cv-gate-types">
#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct ProtectedRequirement {
    pub assignment: Revision,
    pub subject: Revision,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct RequiredStage {
    pub binding: Binding,
    pub expectation: Predicate,
    pub observer: Actor,
    pub max_age_ms: u64,
    /// Reference to the protected assignment selected by the approved policy.
    pub protected: Option<ProtectedRequirement>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Policy {
    pub schema_version: u32,
    pub identity: Revision,
    pub approved_by: Actor,
    pub required: Vec<RequiredStage>,
}

/// Supplied by the host after authenticating the exact receipt bytes and actor.
/// A parsed receipt by itself cannot construct this admission.
pub struct AuthenticatedReceipt<'a> {
    pub observer: &'a Actor,
    pub sha256: &'a str,
}

pub struct StageEvidence<'a> {
    pub bytes: &'a [u8],
    pub authentication: Option<AuthenticatedReceipt<'a>>,
    pub protected_case: Option<ProtectedCase<'a>>,
}

#[derive(Debug, Clone, Copy, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum StageStatus {
    Passed,
    Failed,
    Unrun,
    Blocked,
    Stale,
    Unknown,
}

#[derive(Debug, Clone, Copy, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum Reason {
    Satisfied,
    ExpectedValueMismatch,
    MissingReceipt,
    InvalidReceipt,
    UntrustedObserver,
    BindingChanged,
    InvalidObservationTime,
    Expired,
    UnverifiedExposure,
    ProtectedCaseDisclosed,
    SignalOnly,
    ObserverUnknown,
    ObserverUnrun,
    ObserverBlocked,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct ReceiptRef {
    pub id: String,
    pub sha256: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct StageResult {
    pub binding: Binding,
    pub expectation: Predicate,
    pub status: StageStatus,
    pub reason: Reason,
    pub receipt: Option<ReceiptRef>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Decision {
    pub schema_version: u32,
    pub policy: Revision,
    pub approved_by: Actor,
    pub candidate: Candidate,
    pub at_unix_ms: u64,
    pub stages: Vec<StageResult>,
    pub may_advance: bool,
}
</book:copy>

Reject invalid policy inputs before comparing observations. An empty stage list
cannot authorize a candidate. Each stage must bind the requested candidate,
and every stage ID has one selected result. Revision, resource and digest
requirements apply to the approved inputs so an unresolved identity cannot
match a similarly unresolved receipt.

<book:copy id="cv-policy-decision">
fn sha256(bytes: &[u8]) -> String {
    format!("{:x}", Sha256::digest(bytes))
}

fn is_digest(value: &str) -> bool {
    value.len() == 64
        && value
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
}

fn named(value: &str) -> bool {
    !value.trim().is_empty()
}

impl Revision {
    fn is_set(&self) -> bool {
        named(&self.id) && named(&self.revision)
    }
}

fn identified(actor: &Actor) -> bool {
    named(&actor.kind) && named(&actor.id)
}

impl Binding {
    fn valid(&self) -> bool {
        let source = &self.criterion.source;
        let candidate_valid = match &self.candidate {
            Candidate::Source { commit } => commit.is_set(),
            Candidate::Deployment {
                deployment,
                artifact_sha256,
            } => deployment.is_set() && is_digest(artifact_sha256),
        };
        candidate_valid
            && named(&self.criterion.id)
            && named(&source.document)
            && named(&source.fragment)
            && is_digest(&source.sha256)
            && source.bytes.as_ref().is_none_or(|r| r.start < r.end)
            && self.stage.is_set()
            && self.verifier.is_set()
            && self.environment.is_set()
            && is_digest(&self.inputs_sha256)
            && named(&self.scope.resource)
            && self
                .scope
                .window_unix_ms
                .as_ref()
                .is_none_or(|w| w.start < w.end)
    }
}

/// Evaluate one selected attempt per required stage. The trusted caller supplies
/// the approved policy, authenticated bytes, exposure history and current time.
pub fn decide(
    policy: &Policy,
    candidate: &Candidate,
    at_unix_ms: u64,
    evidence: &[Option<StageEvidence<'_>>],
) -> Result<Decision> {
    ensure!(
        policy.schema_version == SCHEMA_VERSION
            && policy.identity.is_set()
            && identified(&policy.approved_by)
            && !policy.required.is_empty(),
        "Invalid verification policy"
    );
    ensure!(
        policy.required.len() == evidence.len(),
        "Select one input per stage"
    );
    let mut ids = BTreeSet::new();
    let mut stages = Vec::new();
    for (required, evidence) in policy.required.iter().zip(evidence) {
        ensure!(
            required.binding.valid()
                && &required.binding.candidate == candidate
                && ids.insert(&required.binding.stage.id)
                && identified(&required.observer)
                && required.max_age_ms > 0
                && required
                    .protected
                    .as_ref()
                    .is_none_or(|case| case.assignment.is_set() && case.subject.is_set()),
            "Invalid verification stage"
        );
        required.expectation.validate()?;
        let (status, reason, receipt) =
            assess(required, &policy.identity, at_unix_ms, evidence.as_ref());
        stages.push(StageResult {
            binding: required.binding.clone(),
            expectation: required.expectation.clone(),
            status,
            reason,
            receipt,
        });
    }
    Ok(Decision {
        schema_version: SCHEMA_VERSION,
        policy: policy.identity.clone(),
        approved_by: policy.approved_by.clone(),
        candidate: candidate.clone(),
        at_unix_ms,
        may_advance: stages
            .iter()
            .all(|stage| stage.status == StageStatus::Passed),
        stages,
    })
}
</book:copy>

An authenticated observation can still belong to another revision or scope.
Check identity and time before looking at its payload. For a protected
assignment, check the authenticated exposure history before applying the
existing structural expectation comparison.

<book:copy id="cv-stage-assessment">
fn assess(
    required: &RequiredStage,
    policy: &Revision,
    now: u64,
    evidence: Option<&StageEvidence<'_>>,
) -> (StageStatus, Reason, Option<ReceiptRef>) {
    use Reason::*;
    use StageStatus::{Blocked, Failed, Passed, Stale, Unknown, Unrun};

    let Some(evidence) = evidence else {
        return (Unrun, MissingReceipt, None);
    };
    let Ok(receipt) = serde_json::from_slice::<Receipt>(evidence.bytes) else {
        return (Unknown, InvalidReceipt, None);
    };
    if receipt.schema_version != SCHEMA_VERSION || !named(&receipt.id) || !receipt.run.is_set() {
        return (Unknown, InvalidReceipt, None);
    }
    let sha256 = sha256(evidence.bytes);
    let reference = ReceiptRef {
        id: receipt.id.clone(),
        sha256,
    };
    let authenticated = evidence.authentication.as_ref().is_some_and(|auth| {
        auth.observer == &receipt.observer
            && auth.observer == &required.observer
            && reference.sha256 == auth.sha256
    });
    let reference = Some(reference);
    if !authenticated {
        return (Unknown, UntrustedObserver, reference);
    }
    if receipt.binding != required.binding
        || &receipt.policy != policy
        || receipt.assignment.as_ref() != required.protected.as_ref().map(|case| &case.assignment)
    {
        return (Stale, BindingChanged, reference);
    }
    if receipt.started_unix_ms > receipt.finished_unix_ms
        || receipt.finished_unix_ms > now
        || receipt
            .binding
            .scope
            .window_unix_ms
            .as_ref()
            .is_some_and(|w| w.end > receipt.finished_unix_ms)
    {
        return (Unknown, InvalidObservationTime, reference);
    }
    if now - receipt.finished_unix_ms > required.max_age_ms {
        return (Stale, Expired, reference);
    }
    let value = match &receipt.observation {
        Observation::Signal { .. } => return (Unknown, SignalOnly, reference),
        Observation::Unknown { .. } => return (Unknown, ObserverUnknown, reference),
        Observation::Unrun { .. } => return (Unrun, ObserverUnrun, reference),
        Observation::Blocked { .. } => return (Blocked, ObserverBlocked, reference),
        Observation::Measurement { value } => value,
    };
    if let Some(reason) = required
        .protected
        .as_ref()
        .and_then(|case| exposure_problem(case, policy, &receipt, evidence.protected_case.as_ref()))
    {
        return (Blocked, reason, reference);
    }
    if required.expectation.matches(value) {
        (Passed, Satisfied, reference)
    } else {
        (Failed, ExpectedValueMismatch, reference)
    }
}

fn exposure_problem(
    expected: &ProtectedRequirement,
    policy: &Revision,
    receipt: &Receipt,
    protected: Option<&ProtectedCase<'_>>,
) -> Option<Reason> {
    let Some(protected) = protected else {
        return Some(Reason::UnverifiedExposure);
    };
    let assignment = protected.assignment;
    if assignment.schema_version != SCHEMA_VERSION
        || assignment.identity != expected.assignment
        || &assignment.protocol != policy
        || assignment.candidate != receipt.binding.candidate
        || !identified(&assignment.assigned_by)
        || !identified(&assignment.participant)
        || assignment.assigned_unix_ms > receipt.started_unix_ms
        || protected.complete_through_unix_ms < receipt.finished_unix_ms
    {
        return Some(Reason::UnverifiedExposure);
    }
    for exposure in protected.exposures {
        if exposure.schema_version != SCHEMA_VERSION
            || !identified(&exposure.disclosed_by)
            || !exposure.assignment.is_set()
            || !exposure.subject.is_set()
            || !identified(&exposure.recipient)
        {
            return Some(Reason::UnverifiedExposure);
        }
        // Disclosure of the same subject in an older assignment also counts.
        if exposure.subject == expected.subject
            && exposure.recipient == assignment.participant
            && exposure.at_unix_ms <= receipt.finished_unix_ms
        {
            return Some(Reason::ProtectedCaseDisclosed);
        }
    }
    None
}
</book:copy>

## Retain the pinned result of an analysis

An experiment runs its analysis in existing tools. Retain the protocol and
analysis revisions, the digest of the exact input receipts, and the result
in the same document reading. A later exploratory analysis records a new
result and leaves the prespecified estimate intact. A timeout remains part of
the assigned cohort, whose treatment and missingness are defined by the
prespecified method.

<book:copy id="cv-analysis-record">
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(deny_unknown_fields)]
pub struct Uncertainty {
    pub level: f64,
    pub lower: f64,
    pub upper: f64,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(deny_unknown_fields)]
pub struct ArmTotal {
    pub condition: String,
    pub assigned: u64,
    pub accepted: u64,
    pub timed_out: u64,
    pub missing: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(deny_unknown_fields)]
pub struct AnalysisResult {
    pub schema_version: u32,
    pub id: String,
    pub protocol: Revision,
    pub analysis: Revision,
    pub source: SourceAnchor,
    pub inputs_sha256: String,
    pub synthetic: bool,
    pub outcome: String,
    pub method: String,
    pub effect_estimate: Option<f64>,
    pub uncertainty: Option<Uncertainty>,
    pub p_value: Option<f64>,
    pub unknown_reason: Option<String>,
    pub arms: Vec<ArmTotal>,
    pub artifacts: Vec<ArtifactRef>,
}
</book:copy>

## Exercise the same wire format with two kinds of evidence

### Export all three rows

The export fixture compares the count observed at a separate receiving boundary
with the count required by the criterion. It retains a producer success signal
and a failing receiver result. The fixture uses the existing capture model for
document bytes and projects the source identity into the criterion anchor.

<book:copy id="cv-export-tests">
#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    // Guarantee: .hickory-source/guarantees/verification/continuous-verification/contract.md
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

    fn anchor(heading: &str, fragment: &str) -> SourceAnchor {
        const PATH: &str =
            ".hickory-source/guarantees/verification/continuous-verification/contract.md";
        let bytes = include_str!(
            "../../../.hickory-source/guarantees/verification/continuous-verification/contract.md"
        );
        let start = bytes.find(heading).unwrap();
        let source =
            crate::Source::capture(fragment.into(), PATH.into(), bytes.as_bytes().to_vec());
        SourceAnchor {
            document: source.uri,
            sha256: source.revision,
            fragment: fragment.into(),
            bytes: Some(start..start + heading.len()),
        }
    }

    fn received_rows(rows: &[u64]) -> Observation {
        Observation::Measurement {
            value: json!(rows.len()),
        }
    }

    fn fixture() -> (Policy, Receipt, Assignment) {
        let binding = Binding {
            criterion: Criterion {
                id: "export-all".into(),
                source: anchor("### Export all three rows", "export-all-three-rows"),
            },
            candidate: Candidate::Deployment {
                deployment: revision("staging/export", "release-5"),
                artifact_sha256: sha256(b"export-v5"),
            },
            stage: revision("challenge", "1"),
            verifier: revision("independent-receiver", "5"),
            environment: revision("receiver/staging", "4"),
            inputs_sha256: sha256(b"case-24"),
            scope: Scope {
                resource: "receiver/staging/export".into(),
                window_unix_ms: Some(10..18),
            },
        };
        let assignment = Assignment {
            schema_version: SCHEMA_VERSION,
            identity: revision("challenge-assignment", "3"),
            protocol: revision("verify-export", "2"),
            candidate: binding.candidate.clone(),
            unit: "export-receiver".into(),
            condition: "held-out".into(),
            assigned_by: actor("human", "maintainer"),
            participant: actor("agent", "implementation"),
            assigned_unix_ms: 9,
        };
        let observer = actor("host", "receiver-runner");
        let receipt = Receipt {
            schema_version: SCHEMA_VERSION,
            id: "run-8/export-count".into(),
            binding: binding.clone(),
            policy: assignment.protocol.clone(),
            observer: observer.clone(),
            run: revision("customer-actions/8", "attempt-1"),
            started_unix_ms: 10,
            finished_unix_ms: 20,
            assignment: Some(assignment.identity.clone()),
            observation: received_rows(&[1, 3]),
            artifacts: vec![ArtifactRef {
                uri: "https://example.invalid/actions/runs/8/artifacts/12".into(),
                revision: sha256(b"receiver result screenshot"),
                visibility: Visibility::Restricted,
            }],
        };
        let policy = Policy {
            schema_version: SCHEMA_VERSION,
            identity: assignment.protocol.clone(),
            approved_by: assignment.assigned_by.clone(),
            required: vec![RequiredStage {
                binding,
                expectation: Predicate::Equals(json!(3)),
                observer,
                max_age_ms: 5,
                protected: Some(ProtectedRequirement {
                    assignment: assignment.identity.clone(),
                    subject: revision("case-24", "1"),
                }),
            }],
        };
        (policy, receipt, assignment)
    }

    fn evaluate(
        policy: &Policy,
        receipt: &Receipt,
        assignment: &Assignment,
        observer: &Actor,
        now: u64,
        watermark: u64,
        exposures: &[Exposure],
    ) -> Decision {
        let bytes = serde_json::to_vec(receipt).unwrap();
        let sha256 = sha256(&bytes);
        decide(
            policy,
            &policy.required[0].binding.candidate,
            now,
            &[Some(StageEvidence {
                bytes: &bytes,
                authentication: Some(AuthenticatedReceipt {
                    observer,
                    sha256: &sha256,
                }),
                protected_case: Some(ProtectedCase {
                    assignment,
                    complete_through_unix_ms: watermark,
                    exposures,
                }),
            })],
        )
        .unwrap()
    }

    #[test]
    fn independent_receiver_disproves_producer_success_and_keeps_both_attempts() {
        let (policy, mut receipt, assignment) = fixture();
        let host = receipt.observer.clone();
        let bad = evaluate(&policy, &receipt, &assignment, &host, 22, 20, &[]);
        assert!(!bad.may_advance);
        assert_eq!(bad.stages[0].status, StageStatus::Failed);
        assert_eq!(bad.stages[0].reason, Reason::ExpectedValueMismatch);
        let bad_bytes = serde_json::to_vec(&receipt).unwrap();
        assert_eq!(
            bad.stages[0].receipt.as_ref().unwrap().sha256,
            sha256(&bad_bytes)
        );

        receipt.id = "run-9/producer-status".into();
        receipt.observation = Observation::Signal {
            value: json!(0),
            reason: "producer exit status".into(),
        };
        let signal = evaluate(&policy, &receipt, &assignment, &host, 22, 20, &[]);
        assert_eq!(signal.stages[0].reason, Reason::SignalOnly);
        assert!(!signal.may_advance);

        receipt.id = "run-10/export-count".into();
        receipt.run = revision("customer-actions/10", "attempt-1");
        receipt.observation = received_rows(&[1, 2, 3]);
        let good = evaluate(&policy, &receipt, &assignment, &host, 22, 20, &[]);
        assert!(good.may_advance);
        assert_eq!(good.stages[0].status, StageStatus::Passed);
        assert_ne!(good.stages[0].receipt, bad.stages[0].receipt);
        let historical: Receipt = serde_json::from_slice(&bad_bytes).unwrap();
        assert_eq!(
            historical.observation,
            Observation::Measurement { value: json!(2) }
        );
        let reader = serde_json::to_value(&bad).unwrap();
        assert_eq!(reader["stages"][0]["status"], json!("failed"));
        assert_eq!(
            reader["stages"][0]["binding"]["criterion"]["source"]["document"],
            json!(receipt.binding.criterion.source.document)
        );
    }

    #[test]
    fn missing_unknown_wrong_revision_and_expired_leave_the_gate_closed() {
        let (policy, mut receipt, assignment) = fixture();
        let host = receipt.observer.clone();
        let absent = decide(&policy, &receipt.binding.candidate, 22, &[None]).unwrap();
        assert!(!absent.may_advance);
        assert_eq!(absent.stages[0].reason, Reason::MissingReceipt);

        receipt.observation = Observation::Unknown {
            reason: "deployment mapping ambiguous".into(),
        };
        let unknown = evaluate(&policy, &receipt, &assignment, &host, 22, 20, &[]);
        assert!(!unknown.may_advance);
        assert_eq!(unknown.stages[0].status, StageStatus::Unknown);
        assert_eq!(unknown.stages[0].reason, Reason::ObserverUnknown);

        receipt.observation = Observation::Measurement { value: json!(3) };
        let expired = evaluate(&policy, &receipt, &assignment, &host, 26, 20, &[]);
        assert!(!expired.may_advance);
        assert_eq!(expired.stages[0].reason, Reason::Expired);

        let Candidate::Deployment {
            artifact_sha256, ..
        } = &mut receipt.binding.candidate
        else {
            unreachable!();
        };
        *artifact_sha256 = sha256(b"export-v4");
        let stale = evaluate(&policy, &receipt, &assignment, &host, 22, 20, &[]);
        assert!(!stale.may_advance);
        assert_eq!(stale.stages[0].status, StageStatus::Stale);
        assert_eq!(stale.stages[0].reason, Reason::BindingChanged);
    }

    #[test]
    fn an_approved_stage_cannot_advance_past_a_missing_required_stage() {
        let (mut policy, mut receipt, assignment) = fixture();
        let host = receipt.observer.clone();
        receipt.observation = received_rows(&[1, 2, 3]);
        let mut second = policy.required[0].clone();
        second.binding.stage = revision("release-observation", "1");
        second.protected = None;
        policy.required.push(second);
        let bytes = serde_json::to_vec(&receipt).unwrap();
        let sha256 = sha256(&bytes);
        let result = decide(
            &policy,
            &receipt.binding.candidate,
            22,
            &[
                Some(StageEvidence {
                    bytes: &bytes,
                    authentication: Some(AuthenticatedReceipt {
                        observer: &host,
                        sha256: &sha256,
                    }),
                    protected_case: Some(ProtectedCase {
                        assignment: &assignment,
                        complete_through_unix_ms: 20,
                        exposures: &[],
                    }),
                }),
                None,
            ],
        )
        .unwrap();
        assert_eq!(result.stages[0].status, StageStatus::Passed);
        assert_eq!(result.stages[1].status, StageStatus::Unrun);
        assert!(!result.may_advance);
    }

    #[test]
    fn claimed_identity_and_incomplete_or_revealed_challenges_cannot_pass() {
        let (policy, mut receipt, assignment) = fixture();
        let host = receipt.observer.clone();
        receipt.observation = Observation::Measurement { value: json!(3) };

        let forged = evaluate(
            &policy,
            &receipt,
            &assignment,
            &assignment.participant,
            22,
            20,
            &[],
        );
        assert!(!forged.may_advance);
        assert_eq!(forged.stages[0].reason, Reason::UntrustedObserver);

        let bytes = serde_json::to_vec(&receipt).unwrap();
        let wrong_digest = sha256(b"different receipt bytes");
        let modified = decide(
            &policy,
            &receipt.binding.candidate,
            22,
            &[Some(StageEvidence {
                bytes: &bytes,
                authentication: Some(AuthenticatedReceipt {
                    observer: &host,
                    sha256: &wrong_digest,
                }),
                protected_case: None,
            })],
        )
        .unwrap();
        assert!(!modified.may_advance);
        assert_eq!(modified.stages[0].reason, Reason::UntrustedObserver);

        let gap = evaluate(&policy, &receipt, &assignment, &host, 22, 19, &[]);
        assert!(!gap.may_advance);
        assert_eq!(gap.stages[0].reason, Reason::UnverifiedExposure);

        let exposure = Exposure {
            schema_version: SCHEMA_VERSION,
            assignment: revision("earlier-assignment", "1"),
            subject: policy.required[0]
                .protected
                .as_ref()
                .unwrap()
                .subject
                .clone(),
            recipient: assignment.participant.clone(),
            disclosed_by: assignment.assigned_by.clone(),
            at_unix_ms: 8,
        };
        let disclosed = evaluate(&policy, &receipt, &assignment, &host, 22, 20, &[exposure]);
        assert!(!disclosed.may_advance);
        assert_eq!(disclosed.stages[0].status, StageStatus::Blocked);
        assert_eq!(disclosed.stages[0].reason, Reason::ProtectedCaseDisclosed);
    }
</book:copy>

### Retain both paired trial assignments

The synthetic study fixture retains both arms for one paired task, including
the timed-out trial. It records the actual treatment exposure. With one pair
the example records a descriptive difference and leaves uncertainty unknown.

<book:copy id="cv-study-tests">
    #[test]
    fn paired_study_retains_assignment_exposure_missing_outcome_and_analysis_identity() {
        let (_, mut first, mut control) = fixture();
        control.protocol = revision("paired-study", "prespecified-v1");
        control.unit = "task-1".into();
        control.condition = "ordinary-ci".into();
        let mut treatment = control.clone();
        treatment.identity = revision("paired-study/task-1/treatment", "1");
        treatment.condition = "continuous-verification".into();
        treatment.participant = actor("agent", "separate-study-session");
        first.assignment = Some(control.identity.clone());
        first.policy = control.protocol.clone();
        first.observation = Observation::Unknown {
            reason: "trial timed out".into(),
        };
        let mut second = first.clone();
        second.id = "trial-2/acceptance".into();
        second.run = revision("customer-actions/12", "attempt-1");
        second.assignment = Some(treatment.identity.clone());
        second.observation = Observation::Measurement { value: json!(true) };
        let exposed = Exposure {
            schema_version: SCHEMA_VERSION,
            assignment: treatment.identity.clone(),
            subject: revision("continuous-verification", "1"),
            recipient: treatment.participant.clone(),
            disclosed_by: treatment.assigned_by.clone(),
            at_unix_ms: 10,
        };
        let trials = serde_json::to_vec(&[
            (control.clone(), first.clone()),
            (treatment.clone(), second.clone()),
        ])
        .unwrap();
        let parsed: Vec<(Assignment, Receipt)> = serde_json::from_slice(&trials).unwrap();
        let accepted = |receipt: &Receipt| match &receipt.observation {
            Observation::Measurement { value } if value == &json!(true) => 1.0,
            _ => 0.0,
        };
        let difference = accepted(&parsed[1].1) - accepted(&parsed[0].1);
        for (assignment, receipt) in &parsed {
            assert_eq!(receipt.assignment.as_ref(), Some(&assignment.identity));
            assert_eq!(receipt.policy, assignment.protocol);
            assert_eq!(receipt.binding.candidate, assignment.candidate);
        }
        assert_eq!(parsed[0].0.unit, parsed[1].0.unit);
        assert_eq!(parsed[0].0.candidate, parsed[1].0.candidate);
        assert_eq!(parsed[0].1.observation, first.observation);
        assert_eq!(parsed[1].1.observation, second.observation);
        assert_eq!(exposed.assignment, parsed[1].0.identity);
        assert_eq!(exposed.recipient, parsed[1].0.participant);

        let result = AnalysisResult {
            schema_version: SCHEMA_VERSION,
            id: "paired-study/primary".into(),
            protocol: control.protocol,
            analysis: revision("paired intention-to-treat", "1"),
            source: anchor(
                "### Retain both paired trial assignments",
                "retain-both-paired-trial-assignments",
            ),
            inputs_sha256: sha256(&trials),
            synthetic: true,
            outcome: "accepted within the fixed trial budget".into(),
            method: "paired risk difference, with timeout counted as not accepted".into(),
            effect_estimate: Some(difference),
            uncertainty: None,
            p_value: None,
            unknown_reason: Some("one synthetic pair supplies no uncertainty estimate".into()),
            arms: vec![
                ArmTotal {
                    condition: control.condition,
                    assigned: 1,
                    accepted: 0,
                    timed_out: 1,
                    missing: 1,
                },
                ArmTotal {
                    condition: treatment.condition,
                    assigned: 1,
                    accepted: 1,
                    timed_out: 0,
                    missing: 0,
                },
            ],
            artifacts: vec![],
        };
        let encoded = serde_json::to_string(&result).unwrap();
        let decoded: AnalysisResult = serde_json::from_str(&encoded).unwrap();
        assert_eq!(decoded, result);
        assert_eq!(decoded.inputs_sha256, sha256(&trials));
        assert_eq!(decoded.arms.iter().map(|arm| arm.assigned).sum::<u64>(), 2);
        assert_eq!(decoded.arms.iter().map(|arm| arm.timed_out).sum::<u64>(), 1);
        assert_eq!(decoded.effect_estimate, Some(1.0));
        assert!(decoded.synthetic && decoded.uncertainty.is_none());
    }
}
</book:copy>

## Read selected and historical decisions beside their criterion

The existing Specification Coverage declaration links criteria to named tests.
Use its criterion node ID in the verification record and keep the exact saved
document digest and optional passage byte range with it. A restricted review
bundle can include a selected decision and earlier attempts. Selecting an
attempt is an explicit input to the reading. Array order and an older pass do
not fill in a missing result. CI and local runners can retain the same receipt
bytes here using their existing tools.

The mounted Coverage reader opens `.hick-verification-review.json`.
Use a version 1 object up to 1 MiB with `schema_version`, `selected` (a decision or null),
`history` (earlier decisions), and `receipts` (the exact retained JSON receipt
texts as strings). Keep the file with the customer-controlled evidence and ignore the local copy in Git. Local
readers display its claims as recorded results. The gate authenticates its
inputs independently, and the publication path must authorize each field it
exports.

Join a receipt by its byte digest, ID, policy and full binding before showing
its observed details. When an attempt names unavailable or misplaced receipt
bytes, its reference and original verdict remain available and its evidence is
unresolved in the reading. Never substitute another attempt's values.

<book:copy id="cv-retained-review">
#[derive(Debug, Deserialize)]
#[serde(deny_unknown_fields)]
struct ReviewFile {
    schema_version: u32,
    selected: Option<Decision>,
    history: Vec<Decision>,
    receipts: Vec<String>,
}

pub struct RetainedReview {
    selected: Option<Decision>,
    history: Vec<Decision>,
    receipts: std::collections::BTreeMap<String, Receipt>,
}

pub struct RecordedStage<'a> {
    pub selected: bool,
    pub decision: &'a Decision,
    pub stage: &'a StageResult,
    pub receipt: Option<&'a Receipt>,
}

impl RetainedReview {
    pub fn read(bytes: &[u8]) -> Result<Self> {
        let bundle: ReviewFile = serde_json::from_slice(bytes)?;
        ensure!(
            bundle.schema_version == SCHEMA_VERSION,
            "Unsupported review version"
        );
        for decision in bundle.selected.iter().chain(&bundle.history) {
            ensure!(
                decision.schema_version == SCHEMA_VERSION && decision.policy.is_set(),
                "Invalid retained decision"
            );
            let mut seen = BTreeSet::new();
            for stage in &decision.stages {
                ensure!(
                    stage.binding.valid()
                        && stage.binding.candidate == decision.candidate
                        && seen.insert((&stage.binding.criterion.id, &stage.binding.stage.id)),
                    "Invalid or duplicate retained stage"
                );
            }
        }
        let mut receipts = std::collections::BTreeMap::new();
        for raw in bundle.receipts {
            let receipt: Receipt = serde_json::from_str(&raw)?;
            ensure!(
                receipt.schema_version == SCHEMA_VERSION,
                "Unsupported receipt version"
            );
            receipts.insert(sha256(raw.as_bytes()), receipt);
        }
        Ok(Self {
            selected: bundle.selected,
            history: bundle.history,
            receipts,
        })
    }

    pub fn stages(&self) -> impl Iterator<Item = RecordedStage<'_>> {
        self.selected
            .iter()
            .map(|d| (true, d))
            .chain(self.history.iter().map(|d| (false, d)))
            .flat_map(move |(selected, decision)| {
                decision.stages.iter().map(move |stage| {
                    let receipt = stage.receipt.as_ref().and_then(|reference| {
                        self.receipts.get(&reference.sha256).filter(|receipt| {
                            receipt.id == reference.id
                                && receipt.binding == stage.binding
                                && receipt.policy == decision.policy
                        })
                    });
                    RecordedStage {
                        selected,
                        decision,
                        stage,
                        receipt,
                    }
                })
            })
    }
}
</book:copy>

## Assemble the shared contract

<book:file path="crates/hick-observe/src/verification.rs"><book:paste select="#cv-evidence-binding"/><book:paste select="#cv-evidence-records"/><book:paste select="#cv-gate-types"/><book:paste select="#cv-policy-decision"/><book:paste select="#cv-stage-assessment"/><book:paste select="#cv-analysis-record"/><book:paste select="#cv-export-tests"/><book:paste select="#cv-study-tests"/><book:paste select="#cv-retained-review"/></book:file>

## Verification notes

Run `cargo test --locked -p hick-observe --lib verification::tests::` for the
synthetic receiver and paired-study cases. They exercise the wire records, exact
bindings and gate evaluation. The trust inputs are fixtures. Live authentication,
receipt retention and publication, browser navigation and provider access need
the integration witnesses in [the first-slice tracker](https://github.com/LoumTechnologies/hickory-docs/issues/127).

</book:doc>
