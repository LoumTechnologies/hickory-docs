<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Trace specification coverage while reading and reviewing

For readers deciding which parts of AI-authored prose and code need human review.
The required behavior applies to macOS, iOS, Android and browser. Implementation
and verification progress are recorded in [issue #126](https://github.com/LoumTechnologies/hickory-docs/issues/126).

## Trace an instruction to a passage

Keep authorship, specificity, specification coverage and verification independent.
Link each attributable passage to the immediate instruction and the originating
human goal using revision-aware evidence from the retained recording. A branch
opening prompt provides historical context. An established goal requires its own
evidence, including explicit reassignment where relevant. An agent-authored
subtask can be precise even when the human assignment is exploratory. Where
records are missing, ambiguous or unresolvable, show unknown and keep the source
readable.

Use **Send as goal** in the Agent pane to establish the current message as the
goal for its branch. Use the same action on a later message to reassign that
branch. A sibling branch and earlier writes retain their recorded assignment.
The goal link in **Inspect instructions** opens the exact recorded message,
including when the goal and the write are in separate session files.

Assess immediate and originating goals separately. Explain the classification
using the desired outcome, reference artifacts, acceptance criteria, scope,
decision authority and independent evaluation. Let readers challenge the
classification. Use Exact for a defined result to reproduce, Constrained for
explicit behavior or criteria, Directed for a defined outcome with substantial
discretion, Open-ended for a broad problem with a delegated solution, and
Exploratory when both problem and solution are delegated. Use Unknown when the
evidence cannot support a classification.

In **Inspect instructions**, open **Immediate specificity** or
**Originating goal specificity**. Record the evidence and the decisions the
prompt delegates. Hickory applies the rubric to the recorded evidence and
shows why it chose the category. Adding a challenge preserves the prior
assessment and its evidence. A new review can address that challenge by
recording its own assessment. The category records the specificity of the
instruction. Test execution and human approval have their own records.

The [write context mechanism](../../../mechanisms/crates/hickory-agent/src/context.rs.md#f-92769b9184f8-derive_from_session)
separates recorded user elements from provider request envelopes. Its
branching witness covers a provider switch, a replayed request, a repeated
turn ID and an unresolvable parent. A branch prompt reference is one input
to goal tracing. A reference whose exact element no longer matches cannot
identify text for navigation.

## Read and inspect evidence beside the text

Retain syntax colors and the AI fade. Use background warmth, line numbers,
the minimap, the file tree and the status bar to surface coverage. Preserve
distinct spans within mixed lines. Make metrics and evidence available with
keyboard and touch, without requiring color perception or hover. Selecting a
metric highlights matching passages and enables navigation. Keep prompts,
assumptions, requirements, decisions, tests, evidence and sessions inspectable
in place without permanent panels or reflow.

Text opens immediately. Analysis arrives independently, rejects obsolete
replies and preserves selection, scrolling, undo and drafts. An unavailable
analysis leaves the editor usable. Existing revision and permission checks
remain authoritative for saves and writes.

## Review decisions and follow their consequences

Keep evidence for relationships between instructions, requirements, prose,
implementation fragments, tests, reference artifacts and decisions. Record
what specifies, implements, derives from, introduces, verifies, approves or
supersedes another item. Present explicit support, derived interpretation,
speculation, unknown and stale evidence distinctly. Use source mapping to count
a literate behavior and its generated forms once.

Order the decision review by delegated judgment, downstream impact, evidence
and review status. Show affected artifacts and consequences before action.
Support approve, revise, reject, request justification and defer. Preserve
immutable messages and append review history. Approval requires an explicit
authorized human action against current evidence. Agent proposals and recorded
claims cannot approve a decision. Revisions and permission changes can
invalidate an action before it is applied.

## Explain what each metric counts

Requirement coverage asks which requested behaviors have an implementation.
Specification coverage asks which implemented behaviors have established
justification. Verification, human review and provenance each have their own
metric. Explain the numerators, denominators and unknowns using meaningful
requirements and decisions where available. Unsolicited behavior should
remain visible when every requested requirement has been implemented.

Invalidate affected relationships as their requirements, implementations,
tests and decisions change. Show stale evidence while reassessing affected
relationships. Include unsupported behavior, omissions and new assumptions
in what the reader can inspect.

## Verify on Hickory itself

Exercise an exploratory assignment with an agent-authored specification and
passing tests, an independently constrained parity task, a manually approved
assumption followed by a requirement change, and absent or ambiguous
provenance. Verify the resulting distinctions in the editor and review
workflow on each frontend. Record the witnesses and any gaps in the issue.

## Implementation review

The [recorded context mechanism](../../../mechanisms/crates/hickory-agent/src/context.rs.md)
and [mounted authorship API](../../../mechanisms/crates/hickory-cli/src/serve/api.rs.md#f-e71b04ae5298-blame)
provide instruction candidates for a saved source revision. The API keeps
overlapping receipts visible as ambiguous. It refuses a session outside the
mounted workspace and removes line matches when saved text changes.

Focused witnesses are `prompt_trace_follows_explicit_branches_across_request_replay`
and the HTTP case
[`instruction_trace_binds_to_saved_text_and_mount`](../../../mechanisms/crates/hickory-cli/tests/serve_blame.rs.md#f-39e5027e9d27-a_path_outside_the_folder_is_refused).
The browser test for UTF-8 prompt references checks changed text and
relocation. A mounted Chromium walkthrough exercised keyboard entry,
unchanged editor geometry, Escape and focus restoration, and navigation to
the exact recorded prompt in the session file.

`assignments_follow_the_selected_branch_and_survive_specific_followups`
checks that a detailed follow-up and a replayed provider request preserve
the prior assignment. It also covers edited assistant branches, reassignment
on one branch, nested model markup and stale assignment markers. The
confinement-backed Python witness opens a real turn, applies a reviewed write
and finds the retained assignment on a follow-up write. The controlled ACP
witness confirms that an assignment is retained while ordinary sends across a
restart leave it unchanged. Chromium exercised the explicit submission
control and opened the immediate, branch-opening and goal references at
their respective recorded lines.

The [specificity review mechanism](../../authoring/review-threads-preserve-the-questioned-target/contract.md#f-d6fdd4358dcb-create)
uses six recorded evidence fields and a shared rubric. Missing evidence
produces Unknown. The rubric witness exercises each decision category and
required decision evidence. The mounted HTTP witness exercises distinct
immediate and originating evidence, challenge history, prompt anchors
that survive appended turns, and refusal after a competing review or a
changed prompt. The record keeps assessment and test execution separate.

The mounted coverage witness
[`coverage_distinguishes_requested_and_unsolicited_behavior_after_passage_edits`](../../../mechanisms/crates/hickory-cli/tests/serve_blame.rs.md#f-39e5027e9d27-a_path_outside_the_folder_is_refused)
covers the unconfigured state, a complete requested behavior beside an
unsolicited one, source and generated display fragments counted once,
independent passage invalidation, and prompt symlink and duplicate edge refusal.

The browser status popover shows both directional counts and the missing or
unknown entries. A mounted Chromium walkthrough used the keyboard to open
and dismiss it, checked unchanged editor geometry and focus restoration,
opened the extra behavior's implementation at its saved line, and reopened
the reading after a requirement edit to inspect stale evidence.

The macOS, iOS and Android document status popovers read the same graph.
AppKit and both mobile simulators showed complete requirement coverage
alongside the uncovered ranking, displayed the implementation relationship,
and opened the saved implementation at line 2. The iOS touch test confirmed
the editor retained its frame and source text. The Android touch walkthrough
confirmed unchanged editor bounds after dismissing the popover and unchanged
text after navigation. Use the
[mounted UIKit coverage workflow](../../../mechanisms/ios-mounted-parity-acceptance.md#ios-mounted-parity-runner)
to replay the iOS case on an owned simulator.

All four document status popovers can open the prioritized human review list,
show a decision's consequences, and submit a choice through the exclusive
workspace connection. A mounted HTTP and socket witness exercises competing
window refusal, reserved receipt refusal through the general review API,
idempotent replay, history conflicts, actions and retained reasons, and
independent invalidation after source or permission changes. The browser
walkthrough refused a synthesized click, recorded a direct approval, then
inspected the stale review and navigated to its recorded instruction after a
requirement edit. AppKit and Android recorded approvals and displayed or
retained the entered reasons. The focused iOS touch workflow selected
Approve and observed the human review count increase.

Editor coverage cues, execution and provenance receipts, automatic freshness,
and the evaluations on Hickory still need implementation or verification.

### Anchor declarations to saved passages

A workspace can declare relationships in `specification-coverage.json` at
its root. Each node represents one meaningfully distinct instruction,
requirement, behavior, implementation fragment, test, reference, decision or
piece of prose. Give each node a stable ID. For ordinary saved text record the
path, inclusive 1-based lines and SHA-256 of the full UTF-8 lines, including
their existing line endings. For a recorded instruction use the retained
prompt reference. Several source and generated representations can implement
one behavior ID. List generated representations with a `derives-from` edge to
their source fragment so a reader can follow the relationship.

An edge records a relationship, the strength claimed by the declaration and a
reason the reader can inspect. A current anchor establishes where the claim
comes from. A test relationship describes intent and an approval declaration
is a claim. Neither supplies an execution or human review receipt.

<book:copy id="coverage-declaration">
use super::{
    LocalState,
    api::{ApiError, ApiResult},
    resource_inputs::{SavedSource, saved_session, saved_target},
    reviews,
};
use axum::{
    Json,
    extract::{Query, State},
};
use hickory_agent::context::PromptRef;
use serde::{Deserialize, Serialize};
use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use std::{
    collections::{BTreeMap, BTreeSet, VecDeque},
    path::Path,
};

const MANIFEST: &str = "specification-coverage.json";
const FILE_LIMIT: usize = 32 * 1024 * 1024;
const NODE_LIMIT: usize = 1_000;
const EDGE_LIMIT: usize = 4_000;

#[derive(Clone, Copy, Debug, Deserialize, Serialize, PartialEq, Eq)]
#[serde(rename_all = "kebab-case")]
enum Kind {
    Instruction,
    Requirement,
    Prose,
    Behavior,
    Implementation,
    Test,
    Reference,
    Decision,
}

#[derive(Clone, Copy, Debug, Deserialize, Serialize, PartialEq, Eq, PartialOrd, Ord)]
#[serde(rename_all = "kebab-case")]
enum Relationship {
    Specifies,
    Implements,
    DerivesFrom,
    Introduces,
    Verifies,
    Approves,
    Supersedes,
}

#[derive(Clone, Copy, Debug, Deserialize, Serialize, PartialEq, Eq)]
#[serde(rename_all = "kebab-case")]
enum Claim {
    Explicit,
    Derived,
    Speculative,
    Unknown,
}

#[derive(Clone, Copy, Debug, Serialize, PartialEq, Eq)]
#[serde(rename_all = "kebab-case")]
enum EvidenceState {
    Current,
    Stale,
    Unknown,
}

#[derive(Debug, Deserialize, Serialize)]
#[serde(tag = "type", rename_all = "kebab-case", deny_unknown_fields)]
enum Anchor {
    Passage {
        path: String,
        lines: [usize; 2],
        sha256: String,
    },
    Prompt {
        prompt: PromptRef,
    },
}

impl Anchor {
    fn path(&self) -> &str {
        match self {
            Self::Passage { path, .. } => path,
            Self::Prompt { prompt } => &prompt.session,
        }
    }
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Node {
    id: String,
    kind: Kind,
    title: String,
    anchor: Option<Anchor>,
}

#[derive(Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
struct Edge {
    from: String,
    to: String,
    relationship: Relationship,
    claim: Claim,
    reason: String,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Manifest {
    version: u32,
    nodes: Vec<Node>,
    edges: Vec<Edge>,
}
</book:copy>

### Reobserve the evidence independently

Read each referenced saved file once per request through the existing exact
workspace namespace. A changed digest or selected prompt makes its dependent
relationships stale. A missing anchor or unreadable file leaves the evidence
unknown. Retain the reason and declared strength in both cases. A saved edit
to one passage can leave another passage in the same file current.

<book:copy id="coverage-observation">
struct Observation<'a> {
    root: &'a Path,
    remaining: usize,
    files: BTreeMap<String, Option<(String, String, Option<u32>, bool)>>,
}

impl<'a> Observation<'a> {
    fn new(root: &'a Path) -> Self {
        Self {
            root,
            remaining: FILE_LIMIT,
            files: BTreeMap::new(),
        }
    }

    fn file(&mut self, path: &str) -> Option<&(String, String, Option<u32>, bool)> {
        self.files
            .entry(path.into())
            .or_insert_with(|| {
                if self.remaining == 0 {
                    return None;
                }
                let saved = if Path::new(path)
                    .parent()
                    .and_then(Path::file_name)
                    .and_then(|name| name.to_str())
                    == Some("sessions")
                {
                    saved_session(self.root, path)
                } else {
                    saved_target(self.root, path).map(|(_, saved)| saved)
                };
                let SavedSource::File {
                    text,
                    sha256,
                    mode,
                    readonly,
                    ..
                } = saved.ok()?
                else {
                    return None;
                };
                if text.len() > self.remaining {
                    self.remaining = 0;
                    return None;
                }
                self.remaining -= text.len();
                Some((text, sha256, mode, readonly))
            })
            .as_ref()
    }

    fn resolve(&mut self, anchor: &Anchor) -> EvidenceState {
        if matches!(anchor, Anchor::Prompt { prompt } if
            Path::new(&prompt.session).parent().and_then(Path::file_name).and_then(|name| name.to_str()) != Some("sessions"))
        {
            return EvidenceState::Unknown;
        }
        let Some((source, ..)) = self.file(anchor.path()) else {
            return EvidenceState::Unknown;
        };
        let matches = match anchor {
            Anchor::Passage {
                lines: [first, last],
                sha256,
                ..
            } => passage_hash(source, *first, *last).as_ref() == Some(sha256),
            Anchor::Prompt { prompt } => {
                hick_lang::is_session_source(source) && prompt.resolve(source).is_some()
            }
        };
        if matches {
            EvidenceState::Current
        } else {
            EvidenceState::Stale
        }
    }
}

fn passage_hash(source: &str, first: usize, last: usize) -> Option<String> {
    let start = first.checked_sub(1)?;
    let length = last.checked_sub(start)?;
    if length == 0 {
        return None;
    }
    let mut lines = source.split_inclusive('\n').skip(start).take(length);
    let mut hash = Sha256::new();
    for _ in 0..length {
        hash.update(lines.next()?.as_bytes());
    }
    Some(format!("{:x}", hash.finalize()))
}

fn eligible(edge: &Edge, from: Kind, to: Kind) -> bool {
    use Kind::*;
    match edge.relationship {
        Relationship::Specifies => match from {
            Instruction | Reference => to == Requirement,
            Requirement | Prose | Decision => to == Behavior,
            _ => false,
        },
        Relationship::Implements => (from, to) == (Implementation, Behavior),
        Relationship::DerivesFrom => from != Instruction,
        Relationship::Introduces => {
            matches!(from, Instruction | Prose | Decision)
                && matches!(to, Requirement | Behavior | Decision)
        }
        Relationship::Verifies => from == Test && matches!(to, Requirement | Behavior),
        Relationship::Approves => from == Instruction && matches!(to, Decision | Requirement),
        Relationship::Supersedes => from == to,
    }
}

fn relationship_state(from: EvidenceState, to: EvidenceState) -> EvidenceState {
    match (from, to) {
        (EvidenceState::Stale, _) | (_, EvidenceState::Stale) => EvidenceState::Stale,
        (EvidenceState::Current, EvidenceState::Current) => EvidenceState::Current,
        _ => EvidenceState::Unknown,
    }
}
</book:copy>

### Ask what was requested and what was built

Use three outcomes in each coverage list. A declared requirement needs a
current explicit connection to a recorded instruction before it can count as
requested. Count it as covered when it explicitly specifies a behavior with
a current explicit implementation link. Show an unresolved implementation as
unknown so a stale link cannot silently become a missing feature. In the other
direction use unique behavior IDs. A current explicit implementation with no
current explicit link back to a requested requirement is uncovered. Report
what was counted and retain IDs for inspection. This measures the declared
inventory. Establishing the completeness or semantic accuracy of a
declaration requires separate review.

<book:copy id="coverage-counts">
#[derive(Default, Serialize)]
struct Metric<'a> {
    covered: Vec<&'a str>,
    uncovered: Vec<&'a str>,
    unknown: Vec<&'a str>,
}

impl<'a> Metric<'a> {
    fn observe(&mut self, id: &'a str, state: Option<bool>) {
        match state {
            Some(true) => self.covered.push(id),
            Some(false) => self.uncovered.push(id),
            None => self.unknown.push(id),
        }
    }
}

fn declaration_counts<'a>(
    nodes: &BTreeMap<&'a str, (&'a Node, EvidenceState)>,
    edges: &[(&'a Edge, EvidenceState)],
) -> (Metric<'a>, Metric<'a>) {
    use Relationship::*;
    let mut requested = BTreeSet::new();
    let mut implemented = BTreeSet::new();
    let mut unresolved_implementation = BTreeSet::new();
    for (edge, state) in edges {
        let explicit = edge.claim == Claim::Explicit && *state == EvidenceState::Current;
        match edge.relationship {
            Specifies if explicit && nodes[edge.from.as_str()].0.kind == Kind::Instruction => {
                requested.insert(edge.to.as_str());
            }
            Implements if explicit => {
                implemented.insert(edge.to.as_str());
            }
            Implements => {
                unresolved_implementation.insert(edge.to.as_str());
            }
            _ => {}
        }
    }
    let mut satisfied = BTreeSet::new();
    let mut justified = BTreeSet::new();
    let mut unresolved_requirement = BTreeSet::new();
    let mut unresolved_behavior = BTreeSet::new();
    for (edge, state) in edges {
        if edge.relationship != Specifies || nodes[edge.from.as_str()].0.kind != Kind::Requirement {
            continue;
        }
        let (requirement, behavior) = (edge.from.as_str(), edge.to.as_str());
        let explicit = edge.claim == Claim::Explicit && *state == EvidenceState::Current;
        if requested.contains(requirement) {
            if explicit && implemented.contains(behavior) {
                satisfied.insert(requirement);
                justified.insert(behavior);
            } else if !explicit || unresolved_implementation.contains(behavior) {
                unresolved_requirement.insert(requirement);
            }
        }
        if !explicit || !requested.contains(requirement) {
            unresolved_behavior.insert(behavior);
        }
    }

    let mut requirements = Metric::default();
    let mut behaviors = Metric::default();
    for (id, (node, state)) in nodes {
        match node.kind {
            Kind::Requirement => requirements.observe(
                id,
                if satisfied.contains(id) {
                    Some(true)
                } else if !requested.contains(id) || unresolved_requirement.contains(id) {
                    None
                } else {
                    Some(false)
                },
            ),
            Kind::Behavior if justified.contains(id) => behaviors.observe(id, Some(true)),
            Kind::Behavior if implemented.contains(id) => {
                behaviors.observe(id, (!unresolved_behavior.contains(id)).then_some(false))
            }
            Kind::Behavior
                if *state != EvidenceState::Current || unresolved_implementation.contains(id) =>
            {
                behaviors.observe(id, None)
            }
            _ => {}
        }
    }
    (requirements, behaviors)
}
</book:copy>

### Attach the reading to an exact saved revision

The query reads the mounted workspace off the async request thread. Return the
selected file's digest alongside the graph, so the editor can confirm its
revision before attaching. Surface an absent declaration as a separate state
where counts have no denominator. Invalid or duplicate graph identities refuse
the reading instead of selecting one candidate as authoritative.

<book:copy id="coverage-reading">
fn read_graph(root: &Path, focus: &str) -> Result<Value, String> {
    let mut observed = Observation::new(root);
    let source_sha256 = observed
        .file(focus)
        .ok_or("The selected saved text is unavailable.")?
        .1
        .clone();
    let (_, declaration) = saved_target(root, MANIFEST)?;
    let SavedSource::File { text, sha256, .. } = declaration else {
        return Ok(json!({"path":focus, "source_sha256":source_sha256, "state":"undeclared"}));
    };
    let manifest: Manifest =
        serde_json::from_str(&text).map_err(|error| format!("{MANIFEST}: {error}"))?;
    if manifest.version != 1
        || manifest.nodes.len() > NODE_LIMIT
        || manifest.edges.len() > EDGE_LIMIT
    {
        return Err(format!("{MANIFEST}: unsupported version or graph size."));
    }
    let mut nodes = BTreeMap::new();
    for node in &manifest.nodes {
        if node.id.trim().is_empty()
            || node.title.trim().is_empty()
            || nodes.contains_key(node.id.as_str())
        {
            return Err(format!(
                "{MANIFEST}: use unique node IDs and nonempty titles."
            ));
        }
        let evidence = match &node.anchor {
            Some(anchor @ Anchor::Prompt { .. }) if node.kind == Kind::Instruction => {
                observed.resolve(anchor)
            }
            Some(anchor @ Anchor::Passage { .. }) if node.kind != Kind::Instruction => {
                observed.resolve(anchor)
            }
            _ => EvidenceState::Unknown,
        };
        nodes.insert(node.id.as_str(), (node, evidence));
    }
    let mut seen = BTreeSet::new();
    let mut edges = Vec::new();
    for edge in &manifest.edges {
        let (Some((from, from_state)), Some((to, to_state))) =
            (nodes.get(edge.from.as_str()), nodes.get(edge.to.as_str()))
        else {
            return Err(format!(
                "{MANIFEST}: link endpoints must identify declared nodes."
            ));
        };
        if from.id == to.id
            || !eligible(edge, from.kind, to.kind)
            || edge.reason.trim().is_empty()
            || !seen.insert((&edge.from, &edge.to, edge.relationship))
        {
            return Err(format!(
                "{MANIFEST}: links need distinct compatible endpoints, a reason and a unique relationship."
            ));
        }
        edges.push((edge, relationship_state(*from_state, *to_state)));
    }
    let (requirements, specification) = declaration_counts(&nodes, &edges);
    let (decisions, human_review) = decision_readings(root, &nodes, &edges, &mut observed)?;
    Ok(json!({
        "path":focus, "source_sha256":source_sha256, "state":"declared",
        "declaration":{"path":MANIFEST, "source_sha256":sha256},
        "nodes":nodes.values().map(|(node, state)| json!({"node":node, "anchor_state":state})).collect::<Vec<_>>(),
        "edges":edges.iter().enumerate().map(|(index, (edge, state))|
            json!({"edge":edge, "anchor_state":state, "declaration_index":index})).collect::<Vec<_>>(),
        "requirements":requirements, "specification":specification,
        "decisions":decisions, "human_review":human_review,
    }))
}

#[derive(Deserialize)]
pub(super) struct CoverageQuery {
    path: String,
}

pub(super) async fn reading(
    State(state): State<LocalState>,
    Query(query): Query<CoverageQuery>,
) -> ApiResult<Json<Value>> {
    tokio::task::spawn_blocking(move || {
        let root = state.index.root();
        let lease = state
            .resource_root
            .check(root)
            .map_err(ApiError::conflict)?
            .to_owned();
        let canonical = root
            .canonicalize()
            .map_err(|_| ApiError::conflict("The workspace is unavailable."))?;
        let reading = read_graph(&canonical, &query.path).map_err(ApiError::unprocessable);
        if state
            .resource_root
            .check(root)
            .map_err(ApiError::conflict)?
            != lease
        {
            return Err(ApiError::conflict(
                "The workspace mount changed. Reopen the coverage reading.",
            ));
        }
        reading.map(Json)
    })
    .await
    .map_err(|_| ApiError::internal("The coverage reading could not be completed."))?
}
</book:copy>

### Review a decision against its current consequences

Start at the decision and follow the declared affected behaviors, requirements,
implementation and test artifacts. Include adjacent upstream instructions and
references in the evidence as well. Project the review onto this set so a
separate decision can remain reviewed when an unrelated passage changes. An
approval counts only against the same declaration, source anchors and
permission observation the reviewer saw.

The inspector presents the latest action and the retained history separately
from the claims in the declaration. Approval, revision, rejection,
justification requests and deferrals are review events. Revision records the
replacement decision text for review. Existing source and recorded turns stay
immutable. An explicit workspace-window action holds the live authority to
append a review.

<book:copy id="coverage-decision-review">
#[derive(Clone, Copy, Deserialize, Serialize, PartialEq, Eq)]
#[serde(rename_all = "kebab-case")]
enum ReviewAction {
    Approve,
    Revise,
    Reject,
    RequestJustification,
    Defer,
}

#[derive(Clone, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
struct DecisionRecord {
    request_id: String,
    decision: String,
    fingerprint: String,
    action: ReviewAction,
    rationale: String,
    revision: Option<String>,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct DecisionCommand {
    change: DecisionRecord,
    expected_head: Option<String>,
}

type DecisionHistory = BTreeMap<String, Vec<(String, DecisionRecord)>>;

fn review_history(events: &[reviews::ReviewEvent]) -> Result<DecisionHistory, String> {
    let mut history: DecisionHistory = BTreeMap::new();
    for event in events {
        let Some(material) = reviews::window_decision_payload(event) else {
            continue;
        };
        let record: DecisionRecord = serde_json::from_value(material.clone())
            .map_err(|_| "A retained decision review is unreadable.")?;
        history
            .entry(record.decision.clone())
            .or_default()
            .push((event.id.clone(), record));
    }
    Ok(history)
}

fn downstream(edge: &Edge) -> (&str, &str) {
    match edge.relationship {
        Relationship::Implements | Relationship::Verifies | Relationship::DerivesFrom => {
            (&edge.to, &edge.from)
        }
        _ => (&edge.from, &edge.to),
    }
}

fn decision_scope<'a>(
    start: &'a str,
    nodes: &BTreeMap<&'a str, (&'a Node, EvidenceState)>,
    edges: &[(&'a Edge, EvidenceState)],
    adjacent: &BTreeMap<&'a str, Vec<usize>>,
) -> (BTreeSet<&'a str>, BTreeSet<usize>) {
    let mut affected = BTreeSet::from([start]);
    let mut links = BTreeSet::new();
    let mut visited = BTreeSet::from([start]);
    let mut pending = VecDeque::from([start]);
    while let Some(id) = pending.pop_front() {
        for index in adjacent.get(id).into_iter().flatten().copied() {
            let edge = edges[index].0;
            let (upstream, child) = downstream(edge);
            let neighbor = if upstream == id { child } else { upstream };
            links.insert(index);
            affected.insert(neighbor);
            // Follow consequences and a behavior's defining requirements.
            // Supporting context is visible at the boundary of the review.
            let through = matches!(
                edge.relationship,
                Relationship::Introduces
                    | Relationship::Specifies
                    | Relationship::Implements
                    | Relationship::Verifies
                    | Relationship::DerivesFrom
            ) && (upstream == id
                || (edge.relationship == Relationship::Specifies
                    && nodes[neighbor].0.kind == Kind::Requirement));
            if through && visited.insert(neighbor) {
                pending.push_back(neighbor);
            }
        }
    }
    (affected, links)
}

fn decision_readings<'a>(
    root: &Path,
    nodes: &BTreeMap<&'a str, (&'a Node, EvidenceState)>,
    edges: &[(&'a Edge, EvidenceState)],
    observed: &mut Observation<'_>,
) -> Result<(Vec<Value>, Metric<'a>), String> {
    if !nodes.values().any(|(node, _)| node.kind == Kind::Decision) {
        return Ok((Vec::new(), Metric::default()));
    }
    let events = reviews::decision_events(root)?;
    let history = review_history(&events)?;
    let mut adjacent: BTreeMap<&str, Vec<usize>> = BTreeMap::new();
    for (index, (edge, _)) in edges.iter().enumerate() {
        adjacent.entry(&edge.from).or_default().push(index);
        adjacent.entry(&edge.to).or_default().push(index);
    }
    let mut ranked = Vec::new();
    let mut metric = Metric::default();
    for (id, (node, anchor_state)) in nodes
        .iter()
        .filter(|(_, (node, _))| node.kind == Kind::Decision)
    {
        let (artifacts, indices) = decision_scope(id, nodes, edges, &adjacent);
        let link_material = indices
            .iter()
            .map(|&index| edges[index])
            .collect::<Vec<_>>();
        let evidence_complete = artifacts
            .iter()
            .all(|neighbor| nodes[neighbor].1 == EvidenceState::Current);
        let mut artifact_material = Vec::new();
        let mut delegation = 0;
        let mut impact = 0;
        for neighbor in &artifacts {
            let (artifact, state) = nodes[neighbor];
            if matches!(
                artifact.kind,
                Kind::Requirement | Kind::Behavior | Kind::Implementation | Kind::Test
            ) {
                impact += 1;
            }
            if state == EvidenceState::Current
                && let Some(Anchor::Prompt { prompt }) = &artifact.anchor
            {
                delegation = delegation.max(reviews::prompt_delegation_rank(&events, prompt));
            }
            let observed_revision = artifact
                .anchor
                .as_ref()
                .and_then(|anchor| observed.file(anchor.path()))
                .map(|(_, hash, mode, readonly)| {
                    json!({
                        "mode":mode, "readonly":readonly,
                        "changed_source":(state != EvidenceState::Current).then_some(hash),
                    })
                });
            artifact_material.push(
                json!({"node":artifact,"anchor_state":state,"observation":observed_revision}),
            );
        }
        let fingerprint = format!(
            "{:x}",
            Sha256::digest(
                serde_json::to_vec(&json!([id, artifact_material, link_material, delegation]))
                    .map_err(|error| error.to_string())?
            )
        );
        let prior = history.get(*id).map(Vec::as_slice).unwrap_or_default();
        let latest = prior.last();
        let stale = latest.is_some_and(|(_, record)| record.fingerprint != fingerprint);
        let evidence_risk = !evidence_complete
            || link_material.iter().any(|(edge, state)| {
                *state != EvidenceState::Current || edge.claim != Claim::Explicit
            });
        let status = match latest.map(|(_, record)| record.action) {
            _ if stale => "stale",
            Some(ReviewAction::Approve) => "approved",
            Some(ReviewAction::Revise) => "revision-requested",
            Some(ReviewAction::Reject) => "rejected",
            Some(ReviewAction::RequestJustification) => "justification-requested",
            Some(ReviewAction::Defer) => "deferred",
            None => "unreviewed",
        };
        let priority = match status {
            "stale" | "unreviewed" | "justification-requested" | "revision-requested" => 2,
            "deferred" | "rejected" => 1,
            _ => 0,
        };
        let eligible = *anchor_state == EvidenceState::Current && evidence_complete;
        metric.observe(id, (eligible && !stale).then_some(status == "approved"));
        let history_display = prior
            .iter()
            .rev()
            .take(20)
            .map(|(event, record)| json!({"id":event,"review":record}))
            .collect::<Vec<_>>();
        ranked.push(((priority, delegation, impact, evidence_risk), *id, json!({
            "id":id, "title":node.title, "status":status, "eligible":eligible,
            "anchor_current":*anchor_state == EvidenceState::Current, "fingerprint":fingerprint,
            "head":latest.map(|(event, _)| event), "affected":artifacts, "relationships":indices,
            "impact":impact, "delegation":delegation, "evidence_risk":evidence_risk,
            "history":history_display,
        })));
    }
    ranked.sort_by(|a, b| b.0.cmp(&a.0).then(a.1.cmp(b.1)));
    Ok((ranked.into_iter().map(|(_, _, row)| row).collect(), metric))
}

fn record_decision(state: &LocalState, request: &DecisionCommand) -> Result<Value, String> {
    let change = &request.change;
    if change.request_id.len() < 16
        || change.request_id.len() > 64
        || !change
            .request_id
            .bytes()
            .all(|byte| byte.is_ascii_alphanumeric() || byte == b'-')
        || change.rationale.trim().is_empty()
        || change.rationale.len() > 2_000
    {
        return Err("Choose an action and write a reason using at most 2,000 bytes.".into());
    }
    match (&change.action, &change.revision) {
        (ReviewAction::Revise, Some(text)) if !text.trim().is_empty() && text.len() <= 2_000 => {}
        (ReviewAction::Revise, _) => {
            return Err("Write the proposed revision using at most 2,000 bytes.".into());
        }
        (_, None) => {}
        _ => return Err("Select Revise to record a replacement decision.".into()),
    }

    let workspace = state.index.root();
    let lease = state.resource_root.check(workspace)?.to_owned();
    let root = workspace
        .canonicalize()
        .map_err(|error| error.to_string())?;
    let (journal, _lock) = reviews::lock_decisions(&root)?;
    let events = reviews::decision_events(&root)?;
    let history = review_history(&events)?;
    for (id, saved) in history.values().flatten() {
        if saved.request_id != change.request_id {
            continue;
        }
        if json!(saved) == json!(change) {
            return Ok(json!({"event":id,"replayed":true}));
        }
        return Err(
            "This review request was already used for a different decision or action.".into(),
        );
    }
    let graph = read_graph(&root, MANIFEST)?;
    let decision = graph["decisions"]
        .as_array()
        .into_iter()
        .flatten()
        .find(|row| row["id"] == change.decision)
        .ok_or("This decision is no longer declared. Reopen the coverage inspector.")?;
    if decision["fingerprint"] != change.fingerprint
        || decision["head"].as_str() != request.expected_head.as_deref()
    {
        return Err("The decision, affected evidence, permissions or review history changed. Reopen the coverage inspector.".into());
    }
    if change.action == ReviewAction::Approve && decision["eligible"] != true {
        return Err("Approval requires current decision evidence and affected passages. Request justification or defer this review.".into());
    }
    if matches!(change.action, ReviewAction::Revise | ReviewAction::Reject)
        && decision["anchor_current"] != true
    {
        return Err(
            "The decision passage changed or is unavailable. Reopen its current revision.".into(),
        );
    }
    if state.resource_root.check(workspace)? != lease {
        return Err("The workspace changed. Reopen the coverage inspector.".into());
    }
    let title = decision["title"]
        .as_str()
        .ok_or("Decision title is unavailable.")?;
    let hash = graph["declaration"]["source_sha256"]
        .as_str()
        .ok_or("Coverage declaration is unavailable.")?;
    let event = reviews::append_window_decision(&journal, MANIFEST, hash, title, json!(change))?;
    Ok(json!({"event":event,"replayed":false}))
}

/// Invoke only while servicing the workspace window that owns the exclusive socket.
pub(super) async fn decision_command(
    state: LocalState,
    request: DecisionCommand,
) -> Result<Value, String> {
    tokio::task::spawn_blocking(move || record_decision(&state, &request))
        .await
        .map_err(|_| {
            "The decision review did not return. Reopen history before retrying.".to_owned()
        })?
}
</book:copy>

<book:file path="crates/hickory-cli/src/serve/specification_coverage.rs"><book:paste select="#coverage-declaration"/><book:paste select="#coverage-observation"/><book:paste select="#coverage-counts"/><book:paste select="#coverage-reading"/><book:paste select="#coverage-decision-review"/></book:file>

</book:doc>
