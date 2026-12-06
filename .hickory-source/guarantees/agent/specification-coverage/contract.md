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

When **Send as goal** records a new human goal, Hickory starts a background
assessment by default. A separate, tool-free model request receives the exact
goal text. It extracts quoted evidence and identifies what the goal decides or
delegates. Hickory validates the quotes and applies the same rubric used for
human assessments. A request for a Rider replacement with feature parity
identifies a behavioral reference. A request for an app to manage time names
a broad problem and delegates the outcome and solution.

The engine uses the configured API provider by default. Set
`HICKORY_GOAL_CLASSIFIER` to a provider name to use a dedicated provider or to
`off` to disable automatic assessment. Set `HICKORY_GOAL_CLASSIFIER_MODEL` to
choose its model. Without usable provider credentials or valid evidence,
specificity stays Unknown until a reader records an assessment. The
automatic record identifies the model and rubric version. A human assessment
can supersede it.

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

A current passage has a line-range digest and a digest for the saved file
that supplied its coordinates. Clients use the first to verify navigation and
the second to bind presentation to an exact file. Tree counts deduplicate by
metric entry ID across displayed copies and descendant files.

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

The mounted test
[`retained_case_and_recorded_prompt_have_independent_coverage`](../../../mechanisms/crates/hickory-cli/tests/serve_blame.rs.md#f-39e5027e9d27-a_path_outside_the_folder_is_refused)
runs one named pytest case through Hickory's real collector. An imported
reachability report leaves verification unknown. The passing case supplies
a current receipt. An overlapping write makes provenance ambiguous while
the receipt stays current. Changed implementation bytes make that receipt
historical. A new run against those bytes retains the failing result.

Browser and AppKit show the retained case and its compared inputs, then
navigate to the separate recorded goal. The mounted UIKit evidence workflow
and Android touch walkthrough open both metrics and reveal the recorded
session from the provenance entry.

The saved-passage cues were exercised in Chromium, AppKit, UIKit and Android.
The mounted cases covered metric selection, right-gutter inspection and
navigation to a matching line in another file. Browser and Android kept their
editor rectangle while refreshing the saved graph with the inspector closed.
The UIKit witness checks the existing editor rectangle and verifies the
matching line and metric in the destination file.

The mounted compiler test keeps the fragment and output bytes fixed while
switching the assembly to a different copy. The original anchor stays readable,
the relationship becomes stale and the output remains on disk. Restoring the
assembly makes the byte proof current.

Collectors that cannot supply an exact test file and case identity leave the
verification reading unknown for that declaration.

### Evaluate the Hickory context protocol

The evaluation copies Hickory's Python context-protocol implementation, its
literate owner, its independently versioned fixtures and the existing
`test_shared_conformance` case. The goal histories and compatibility-decision
exercise are controlled inputs. The test receipt comes from a real pytest-cov
run on those copied files.

The originating goal is Exploratory even though the immediate instruction
sets exact fixture criteria. The agent's proposed Unicode behavior passes the
test and remains uncovered by the human specification. The separately
constrained frame behavior has established justification and also passes.
Overlapping writes make the frame's recorded provenance ambiguous. The
handle-descriptor implementation has no matching recording. Both observations
remain independent of the test verdict.

A reviewer approves the compatibility decision in the isolated workspace.
Changing the linked requirement makes the approval historical and keeps its
reason. The browser follows the compiler relationship to the exact hidden
literate owner. The
[AppKit coverage witness](../../../frontends/coverage-view-apple.md#simple-coverage-webkit-witness)
checks the actual editor binding and workspace review transport. The
[UIKit `specification-hickory` workflow](../../../mechanisms/ios-mounted-parity-acceptance.md#ios-mounted-parity-runner)
drives the reader controls, verifies the hidden owner and protects the
editor frame. The Android walkthrough uses the same source and transcripts.

The open inspector refreshes on all four frontends. The focused mounted
tests cover a quiet probe, a requirement edit that preserves length and
modification time, and new test, session and review receipts. A related edit
changes the affected statuses and an unrelated file leaves the reading quiet.
The Chromium replay held a response across a new editor draft, then checked
that the draft, undo history, caret and editor geometry survived. AppKit and
UIKit changed a requirement while the detail was selected. The UIKit and Android replays restored the saved
requirement while retaining the selected evidence and the editor text. The
UIKit replay also checked the original editor frame.

Editor-wide coverage cues, metric highlighting, and the evaluations on
Hickory still need implementation or verification.

### Anchor declarations to saved passages

A workspace can declare relationships in `specification-coverage.json` at
its root. Each node represents one meaningfully distinct instruction,
requirement, behavior, implementation fragment, test, reference, decision or
piece of prose. Give each node a stable ID. For ordinary saved text record the
path, inclusive 1-based lines and SHA-256 of the full UTF-8 lines, including
their existing line endings. For a recorded instruction use the retained
prompt reference. Several source and generated representations can implement
one behavior ID. List generated representations with a `derives-from` edge to
their source fragment so a reader can follow the relationship. When the
declaration names a saved `project_entry`, Hickory checks those relationships
against the compiler's exact byte origins. A proof requires the saved output
bytes and the compiler's output to agree and every byte of the passage to
map into its declared authored fragment. Editing a contributing construction
retires the compiler proof even if the old output is still on disk.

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
    path::{Path, PathBuf},
    sync::{Arc, Mutex},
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
    #[serde(default, skip_serializing_if = "Option::is_none")]
    test_case: Option<String>,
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
    project_entry: Option<String>,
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

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize)]
#[serde(rename_all = "kebab-case")]
enum CompilerLink {
    Confirmed,
    OutputChanged,
    Unproven,
}

impl CompilerLink {
    fn evidence(self) -> EvidenceState {
        match self {
            Self::Confirmed => EvidenceState::Current,
            Self::OutputChanged => EvidenceState::Stale,
            Self::Unproven => EvidenceState::Unknown,
        }
    }

    fn explanation(self) -> &'static str {
        match self {
            Self::Confirmed => "Compiler byte origins cover the saved generated passage.",
            Self::OutputChanged => "The saved output differs from the selected construction.",
            Self::Unproven => {
                "The selected construction does not establish this exact byte mapping."
            }
        }
    }
}

struct CompiledLinks {
    root: PathBuf,
    declaration: String,
    inputs: BTreeMap<String, Value>,
    links: BTreeMap<usize, CompilerLink>,
}

// A compiled reading keeps only its proofs and observed file identities.
// Requests read those identities before reusing a proof. No materializer or
// captured program executes when the editor asks for this relationship.
static COMPILED_LINKS: Mutex<VecDeque<Arc<CompiledLinks>>> = Mutex::new(VecDeque::new());

fn compiler_input(root: &Path, key: &str) -> Option<Value> {
    hick_lang::validate_project_path(key).ok()?;
    let path = root.join(key);
    if path.canonicalize().ok()? != path {
        return None;
    }
    let metadata = std::fs::symlink_metadata(&path).ok()?;
    if !metadata.is_file() || metadata.file_type().is_symlink() {
        return None;
    }
    catalog_file_stamp(&path, &metadata)
}

fn compiler_links(
    root: &Path,
    manifest: &Manifest,
    declaration: &str,
) -> BTreeMap<usize, CompilerLink> {
    let Some(entry) = &manifest.project_entry else {
        return BTreeMap::new();
    };
    let nodes: BTreeMap<_, _> = manifest
        .nodes
        .iter()
        .map(|node| (node.id.as_str(), node))
        .collect();
    let targets: Vec<_> = manifest
        .edges
        .iter()
        .enumerate()
        .filter_map(|(index, edge)| {
            let from = nodes.get(edge.from.as_str())?;
            let to = nodes.get(edge.to.as_str())?;
            (edge.relationship == Relationship::DerivesFrom
                && matches!(edge.claim, Claim::Explicit | Claim::Derived)
                && from.kind == Kind::Implementation
                && to.kind == Kind::Implementation)
                .then_some((index, from.anchor.as_ref(), to.anchor.as_ref()))
        })
        .collect();
    if targets.is_empty() {
        return BTreeMap::new();
    }
    let cached = COMPILED_LINKS.lock().ok().and_then(|rows| {
        rows.iter()
            .find(|row| row.root == root && row.declaration == declaration)
            .cloned()
    });
    if let Some(cached) = cached
        && cached
            .inputs
            .iter()
            .all(|(key, stamp)| compiler_input(root, key).as_ref() == Some(stamp))
    {
        return cached.links.clone();
    }
    let unknown = || {
        targets
            .iter()
            .map(|(index, ..)| (*index, CompilerLink::Unproven))
            .collect()
    };
    let Ok(normalized) = super::source_tests::relative(Path::new(""), entry) else {
        return unknown();
    };
    if normalized != *entry {
        return unknown();
    }
    let path = Path::new(entry);
    let (Some(base), Some(name)) = (
        path.parent(),
        path.file_name().and_then(|name| name.to_str()),
    ) else {
        return unknown();
    };
    let budget = std::cell::Cell::new(128usize * 1024 * 1024);
    let stamps = std::cell::RefCell::new(BTreeMap::<String, Value>::new());
    let read = |key: &str| {
        let before = compiler_input(root, key).ok_or("Construction input unavailable.")?;
        let (_, saved) = saved_target(root, key)?;
        let SavedSource::File { text, .. } = saved else {
            return Err("Construction input unavailable.".into());
        };
        if compiler_input(root, key).as_ref() != Some(&before) {
            return Err("Construction input changed while being read.".into());
        }
        let remaining = budget
            .get()
            .checked_sub(text.len())
            .ok_or("Construction observation exceeds 128 MiB.")?;
        budget.set(remaining);
        let mut inputs = stamps.borrow_mut();
        if inputs.len() >= 4096 {
            return Err("Construction observation exceeds 4096 inputs.".into());
        }
        inputs.insert(key.into(), before);
        Ok(text)
    };
    let Ok(sources) = hick_lang::load_project_sources(name, &|logical| {
        read(&super::source_tests::relative(base, logical)?)
    }) else {
        return unknown();
    };
    let Ok(project) =
        hick_lang::evaluate_project(name, &sources, &hick_lang::ProjectTree::default())
    else {
        return unknown();
    };
    let mut generated = BTreeMap::new();
    for (_, from, _) in &targets {
        if let Some(Anchor::Passage { path, .. }) = from {
            generated
                .entry(path.as_str())
                .or_insert_with(|| read(path).ok());
        }
    }
    let links = targets
        .iter()
        .map(|(index, from, to)| {
            let result = match (from, to) {
                (
                    Some(Anchor::Passage { path, lines, .. }),
                    Some(Anchor::Passage {
                        path: origin,
                        lines: region,
                        ..
                    }),
                ) => {
                    let output = generated.get(path.as_str()).and_then(Option::as_deref);
                    compiled_relationship(
                        base,
                        &project.new,
                        &sources,
                        path,
                        *lines,
                        origin,
                        *region,
                        output,
                    )
                }
                _ => CompilerLink::Unproven,
            };
            (*index, result)
        })
        .collect::<BTreeMap<_, _>>();
    let inputs = stamps.into_inner();
    if inputs
        .iter()
        .any(|(key, stamp)| compiler_input(root, key).as_ref() != Some(stamp))
    {
        return unknown();
    }
    // A missing generated output can appear without touching a dependency.
    // Leave this observation uncached until those paths are observed too.
    if generated.values().all(Option::is_some)
        && let Ok(mut rows) = COMPILED_LINKS.lock()
    {
        rows.retain(|row| row.root != root || row.declaration != declaration);
        rows.push_front(Arc::new(CompiledLinks {
            root: root.to_path_buf(),
            declaration: declaration.into(),
            inputs,
            links: links.clone(),
        }));
        rows.truncate(4);
    }
    links
}

fn compiled_relationship(
    base: &Path,
    tree: &hick_lang::ProjectTree,
    sources: &BTreeMap<String, String>,
    path: &str,
    lines: [usize; 2],
    origin: &str,
    region: [usize; 2],
    output: Option<&str>,
) -> CompilerLink {
    let local = |path: &str| {
        Path::new(path)
            .strip_prefix(base)
            .ok()
            .and_then(|local| local.to_str().map(str::to_owned))
    };
    let (Some(path), Some(origin), Some(output)) = (local(path), local(origin), output) else {
        return CompilerLink::Unproven;
    };
    let (Some(artifact), Some(source)) = (tree.get(&path), sources.get(&origin)) else {
        return CompilerLink::Unproven;
    };
    if artifact.kind != hick_lang::EntryKind::File {
        return CompilerLink::Unproven;
    }
    if artifact.bytes.as_ref() != output.as_bytes() {
        return CompilerLink::OutputChanged;
    }
    let (Some((start, end)), Some((owner_start, owner_end))) =
        (line_bytes(output, lines), line_bytes(source, region))
    else {
        return CompilerLink::Unproven;
    };
    let mut pieces: Vec<_> = artifact
        .origins
        .iter()
        .filter(|piece| piece.output.0 < end && piece.output.1 > start)
        .collect();
    pieces.sort_by_key(|piece| piece.output);
    let mut next = start;
    for piece in pieces {
        let (begin, finish) = (piece.output.0.max(start), piece.output.1.min(end));
        if begin != next
            || piece.document != origin
            || piece.output.1 - piece.output.0 != piece.source.1 - piece.source.0
        {
            return CompilerLink::Unproven;
        }
        let from = piece.source.0 + begin - piece.output.0;
        let to = from + (finish - begin);
        if from < owner_start
            || to > owner_end
            || source.as_bytes().get(from..to) != output.as_bytes().get(begin..finish)
        {
            return CompilerLink::Unproven;
        }
        next = finish;
    }
    if next == end {
        CompilerLink::Confirmed
    } else {
        CompilerLink::Unproven
    }
}

fn line_bytes(source: &str, [first, last]: [usize; 2]) -> Option<(usize, usize)> {
    if first == 0 || last < first {
        return None;
    }
    let mut cursor = 0;
    let mut start = 0;
    for (index, row) in source.split_inclusive('\n').enumerate() {
        if index + 1 == first {
            start = cursor;
        }
        cursor += row.len();
        if index + 1 == last {
            return Some((start, cursor));
        }
    }
    None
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
fn read_graph(
    root: &Path,
    focus: &str,
    project_evidence: bool,
    since: Option<&str>,
) -> Result<Value, String> {
    let mut observed = Observation::new(root);
    let source_sha256 = observed
        .file(focus)
        .ok_or("The selected saved text is unavailable.")?
        .1
        .clone();
    let (_, declaration) = saved_target(root, MANIFEST)?;
    let SavedSource::File { text, sha256, .. } = declaration else {
        let token = hash_material(&json!(["undeclared", focus, &source_sha256]));
        let state = if since == Some(token.as_str()) {
            "unchanged"
        } else {
            "undeclared"
        };
        return Ok(
            json!({"path":focus, "source_sha256":source_sha256, "state":state, "freshness_token":token}),
        );
    };
    let manifest: Manifest =
        serde_json::from_str(&text).map_err(|error| format!("{MANIFEST}: {error}"))?;
    if manifest.version != 1
        || manifest.nodes.len() > NODE_LIMIT
        || manifest.edges.len() > EDGE_LIMIT
    {
        return Err(format!("{MANIFEST}: unsupported version or graph size."));
    }
    let compiled = compiler_links(root, &manifest, &sha256);
    let retained = project_evidence.then(|| observed.file(VERIFICATION_REVIEW))
        .flatten().map(|(text, hash, ..)| (text.clone(), hash.clone()));
    let release = project_evidence.then(|| observed.file(RELEASE_REVIEW))
        .flatten().map(|(text, ..)| text.clone());
    let head = retained.as_ref().and_then(|_| clean_verification_head(root));
    let token = if project_evidence {
        freshness_token(root, focus, &sha256, &manifest, &mut observed).map(|token| {
            hash_material(&json!([token, &compiled, retained.as_ref().map(|(_, hash)| hash), &head]))
        })
    } else {
        None
    };
    if token.is_some() && token.as_deref() == since {
        return Ok(
            json!({"path":focus,"source_sha256":source_sha256,"state":"unchanged","freshness_token":token}),
        );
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
        if node.test_case.as_ref().is_some_and(|case| {
            node.kind != Kind::Test || case.trim().is_empty() || case.len() > 1024
        }) {
            return Err(format!(
                "{MANIFEST}: test_case belongs to a test node and requires a retained result ID."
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
    for (index, edge) in manifest.edges.iter().enumerate() {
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
        let anchors = relationship_state(*from_state, *to_state);
        let state = compiled.get(&index).map_or(anchors, |proof| relationship_state(anchors, proof.evidence()));
        edges.push((edge, state));
    }
    let (requirements, specification) = declaration_counts(&nodes, &edges);
    let (decisions, human_review) = decision_readings(root, &nodes, &edges, &mut observed)?;
    let evidence = project_evidence.then(|| coverage_evidence(root, &nodes, &edges, &mut observed));
    let verification_review = verification_review(
        retained.as_ref().map(|(text, _)| text.as_str()), head.as_deref(), &nodes, &edges, &mut observed,
    );
    let release_queries = project_evidence.then(|| saved_release_queries(&nodes, &edges, &mut observed));
    let release_review = release_review(release.as_deref(), &nodes, &edges, &mut observed);
    let passage_sources: BTreeMap<_, _> = nodes
        .values()
        .filter_map(|(node, state)| match (&node.anchor, state) {
            (Some(Anchor::Passage { path, .. }), EvidenceState::Current) => {
                let (_, hash, ..) = observed.files.get(path)?.as_ref()?;
                Some((path, hash))
            }
            _ => None,
        })
        .collect();
    Ok(json!({
        "path":focus, "source_sha256":source_sha256, "state":"declared","freshness_token":token,
        "passage_sources":passage_sources,
        "declaration":{"path":MANIFEST, "source_sha256":sha256},
        "nodes":nodes.values().map(|(node, state)| json!({"node":node, "anchor_state":state})).collect::<Vec<_>>(),
        "edges":edges.iter().enumerate().map(|(index, (edge, state))| {
            let mut inspected = json!(edge);
            if let Some(proof) = compiled.get(&index) {
                inspected["reason"] = json!(format!("{} {}", edge.reason, proof.explanation()));
            }
            json!({"edge":inspected, "anchor_state":state, "declaration_index":index, "compiler_link":compiled.get(&index)})
        }).collect::<Vec<_>>(),
        "requirements":requirements, "specification":specification,
        "decisions":decisions, "human_review":human_review,
        "verification":evidence.as_ref().map(|result| &result.verification),
        "provenance":evidence.as_ref().map(|result| &result.provenance),
        "verification_evidence":evidence.as_ref().map(|result| &result.verification_evidence),
        "verification_review":verification_review,
        "release_queries":release_queries,
        "release_review":release_review,
        "provenance_evidence":evidence.as_ref().map(|result| &result.provenance_evidence),
    }))
}

#[derive(Deserialize)]
pub(super) struct CoverageQuery {
    path: String,
    since: Option<String>,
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
        let reading = read_graph(&canonical, &query.path, true, query.since.as_deref())
            .map_err(ApiError::unprocessable);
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
    let graph = read_graph(&root, MANIFEST, false, None)?;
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

### Distinguish retained execution and provenance from declarations

A test node can name its exact retained result ID in `test_case`. A current
explicit `verifies` link qualifies only when the automated collector names
that case and file, and captured the current test, target and implementation
files. A failed case stays visible. Unmatched, foreign, manual and historical
records cannot turn a declaration into a current pass. The receipt lists the
compared files and the number of other captured inputs. This reads execution
evidence through the workspace's collector service.

Provenance counts one implemented behavior at a time. Its declared passages
need complete, unambiguous recorded writes with resolved instructions and
established goals. A missing trace leaves the provenance unknown. Inspect
the retained prompt and originating goal independently of verification and
human review.

<book:copy id="coverage-retained-evidence">
struct CoverageEvidence<'a> {
    verification: Metric<'a>,
    provenance: Metric<'a>,
    verification_evidence: Vec<Value>,
    provenance_evidence: Vec<Value>,
}

type EvidenceNodes<'a> = BTreeMap<&'a str, (&'a Node, EvidenceState)>;
type EdgeObservation<'a> = (&'a Edge, EvidenceState);

fn coverage_evidence<'a>(
    root: &Path,
    nodes: &EvidenceNodes<'a>,
    edges: &[EdgeObservation<'a>],
    observed: &mut Observation<'_>,
) -> CoverageEvidence<'a> {
    let mut implementations: BTreeMap<&str, Vec<EdgeObservation<'_>>> = BTreeMap::new();
    let mut requirements: BTreeMap<&str, Vec<EdgeObservation<'_>>> = BTreeMap::new();
    let mut checks: BTreeMap<&str, Vec<EdgeObservation<'_>>> = BTreeMap::new();
    let mut caller_cases = BTreeSet::new();
    for &(edge, state) in edges {
        match edge.relationship {
            Relationship::Implements => implementations
                .entry(&edge.to)
                .or_default()
                .push((edge, state)),
            Relationship::Specifies if nodes[edge.from.as_str()].0.kind == Kind::Requirement => {
                requirements
                    .entry(&edge.from)
                    .or_default()
                    .push((edge, state))
            }
            Relationship::Verifies => {
                checks.entry(&edge.to).or_default().push((edge, state));
                let test = nodes[edge.from.as_str()].0;
                if let (Some(anchor), Some(case)) = (&test.anchor, &test.test_case) {
                    caller_cases.insert((anchor.path(), case.as_str()));
                }
            }
            _ => {}
        }
    }

    // A missing, truncated or unreadable collector is optional evidence.
    let collector = if caller_cases.is_empty() {
        None
    } else {
        let known_hashes = observed
            .files
            .iter()
            .filter_map(|(path, source)| {
                source
                    .as_ref()
                    .map(|(_, hash, _, _)| (path.clone(), hash.clone()))
            })
            .collect();
        super::resource_inputs::RootIdentity::fingerprint(root)
            .ok()
            .and_then(|physical| {
                crate::coverage::reading_case_evidence(
                    root,
                    &physical,
                    &known_hashes,
                    Some(&caller_cases),
                )
                .ok()
            })
    };
    let receipts = collector
        .as_ref()
        .and_then(|report| report["records"].as_array())
        .map(Vec::as_slice)
        .unwrap_or_default();
    let mut verification = Metric::default();
    let mut provenance = Metric::default();
    let mut verification_evidence = Vec::new();
    let mut provenance_evidence = Vec::new();
    let mut traces = BTreeMap::new();

    for (id, (node, state)) in nodes {
        let authored = implementations
            .get(id)
            .map(Vec::as_slice)
            .unwrap_or_default();
        if !authored.is_empty() {
            let row = behavior_provenance(root, id, authored, nodes, observed, &mut traces);
            provenance.observe(id, (row["status"] == "recorded-goal").then_some(true));
            provenance_evidence.push(row);
        }
        if node.kind != Kind::Requirement && (node.kind != Kind::Behavior || authored.is_empty()) {
            continue;
        }
        let obligations = checks.get(id).map(Vec::as_slice).unwrap_or_default();
        let relevant_implementation = if node.kind == Kind::Behavior {
            Some(authored.to_vec())
        } else {
            requirement_implementation(id, &requirements, &implementations)
        };
        if obligations.is_empty() {
            verification.observe(id, (*state == EvidenceState::Current).then_some(false));
            verification_evidence
                .push(json!({"target":id,"status":"no-declared-test","checks":[]}));
            continue;
        }
        let relevant = relevant_implementation
            .as_ref()
            .filter(|links| !links.is_empty())
            .and_then(|links| {
                let mut paths = BTreeSet::from([node.anchor.as_ref()?.path()]);
                for (edge, state) in links {
                    if edge.claim != Claim::Explicit || *state != EvidenceState::Current {
                        return None;
                    }
                    paths.insert(nodes[edge.from.as_str()].0.anchor.as_ref()?.path());
                    if nodes[edge.to.as_str()].0.kind == Kind::Behavior {
                        paths.insert(nodes[edge.to.as_str()].0.anchor.as_ref()?.path());
                    }
                }
                Some(paths)
            });
        let cases: Vec<_> = obligations
            .iter()
            .map(|&(edge, state)| {
                let test = nodes[edge.from.as_str()].0;
                verification_case(test, edge.claim, state, relevant.as_ref(), receipts)
            })
            .collect();
        let status = if cases.iter().any(|row| row["status"] == "failed") {
            "failed"
        } else if cases.iter().all(|row| row["status"] == "passed") {
            "passed"
        } else {
            "unknown"
        };
        verification.observe(
            id,
            match status {
                "failed" => Some(false),
                "passed" => Some(true),
                _ => None,
            },
        );
        verification_evidence.push(json!({"target":id,"status":status,"checks":cases}));
    }

    CoverageEvidence {
        verification,
        provenance,
        verification_evidence,
        provenance_evidence,
    }
}

fn requirement_implementation<'a>(
    target: &str,
    requirements: &BTreeMap<&'a str, Vec<EdgeObservation<'a>>>,
    implementations: &BTreeMap<&'a str, Vec<EdgeObservation<'a>>>,
) -> Option<Vec<EdgeObservation<'a>>> {
    let mut result = Vec::new();
    for &(edge, state) in requirements.get(target)? {
        let matching = implementations.get(edge.to.as_str())?;
        result.push((edge, state));
        result.extend(matching);
    }
    Some(result)
}

fn verification_case(
    test: &Node,
    claim: Claim,
    state: EvidenceState,
    relevant: Option<&BTreeSet<&str>>,
    receipts: &[Value],
) -> Value {
    let unavailable = |status| json!({"test":test.id,"status":status});
    let Some((anchor, case)) = test.anchor.as_ref().zip(test.test_case.as_ref()) else {
        return unavailable("unbound-case");
    };
    if state != EvidenceState::Current || claim != Claim::Explicit {
        return unavailable("unresolved-relationship");
    }
    let Some(relevant) = relevant else {
        return unavailable("implementation-unresolved");
    };
    let mut compared = relevant.clone();
    compared.insert(anchor.path());
    let mut latest = None;
    let mut retained = false;
    for run in receipts {
        let mut matching = run["test_results"]
            .as_array()
            .into_iter()
            .flatten()
            .filter(|result| result["path"] == anchor.path() && result["id"] == *case);
        let Some(result) = matching.next() else {
            continue;
        };
        retained = true;
        if matching.next().is_some()
            || run["test_results_truncated"] == true
            || run["origin"] != "current-workspace"
            || run["case_results_complete"] != true
            || run["source_changed_during_run"] != false
            || !compared.iter().all(|path| {
                run["current_inputs"]
                    .as_array()
                    .is_some_and(|inputs| inputs.iter().any(|item| item.as_str() == Some(*path)))
            })
        {
            continue;
        }
        if let (
            Anchor::Passage {
                lines: [first, last],
                ..
            },
            Some(line),
        ) = (anchor, result["line"].as_u64())
            && !(*first as u64..=*last as u64).contains(&line)
        {
            continue;
        }
        let Some(start) = run["started_ms"].as_u64() else {
            continue;
        };
        let Some(id) = run["id"].as_str() else {
            continue;
        };
        if latest.is_none_or(|(previous, _, _)| (start, id) > previous) {
            latest = Some(((start, id), run, result));
        }
    }
    let Some((_, run, result)) = latest else {
        return unavailable(if retained {
            "stale-or-unconfirmed-run"
        } else {
            "no-retained-run"
        });
    };
    let unmatched = run["captured_input_count"]
        .as_u64()
        .unwrap_or_default()
        .saturating_sub(compared.len() as u64);
    json!({
        "test":test.id, "status":result["status"], "receipt":{
            "id":run["id"], "case":case, "collector":run["collector"],
            "compared_inputs":compared,"uncompared_inputs":unmatched,
        },
    })
}

fn behavior_provenance(
    root: &Path,
    target: &str,
    implementations: &[EdgeObservation<'_>],
    nodes: &EvidenceNodes<'_>,
    observed: &mut Observation<'_>,
    traces: &mut BTreeMap<String, Value>,
) -> Value {
    let mut passages = Vec::new();
    for &(edge, state) in implementations {
        let implementation = nodes[edge.from.as_str()].0;
        let outcome = match &implementation.anchor {
            Some(Anchor::Passage { path, lines, .. })
                if state == EvidenceState::Current && edge.claim == Claim::Explicit =>
            {
                if !traces.contains_key(path)
                    && traces.len() < 32
                    && let Some((source, ..)) = observed.file(path)
                {
                    let reading =
                        super::api::recorded_authorship(root, &root.join(path), source, true);
                    traces.insert(path.clone(), reading["instruction_trace"].clone());
                }
                passage_provenance(traces.get(path), *lines)
            }
            _ => json!({"status":"unavailable-passage","receipts":[]}),
        };
        passages.push(json!({"implementation":implementation.id,"evidence":outcome}));
    }
    let complete = passages
        .iter()
        .all(|row| row["evidence"]["status"] == "recorded-goal");
    json!({"target":target,"status":if complete {"recorded-goal"} else {"unknown"},"passages":passages})
}

fn passage_provenance(candidates: Option<&Value>, [first, last]: [usize; 2]) -> Value {
    let mut next = first;
    let mut matching = Vec::new();
    let mut ambiguous = false;
    for trace in candidates.and_then(Value::as_array).into_iter().flatten() {
        let (Some(begin), Some(end)) = (trace["lines"][0].as_u64(), trace["lines"][1].as_u64())
        else {
            continue;
        };
        if end < first as u64 || begin > last as u64 {
            continue;
        }
        if matching.len() == 20 {
            return json!({"status":"partial","receipts":matching});
        }
        matching.push(trace);
        if trace["ambiguous"] == true {
            ambiguous = true;
        }
        if trace["ambiguous"] == false
            && trace["immediate_prompt"].is_object()
            && trace["originating_goal"].is_object()
            && (begin as usize) <= next
            && (end as usize) >= next
        {
            next = (end as usize).saturating_add(1);
        }
    }
    let status = if ambiguous {
        "ambiguous"
    } else if next > last {
        "recorded-goal"
    } else if matching.is_empty() {
        "missing"
    } else {
        "partial"
    };
    json!({"status":status,"receipts":matching})
}
</book:copy>

### Refresh an open inspection without replacing the editor

The inspector can send the freshness token from its last reading on
`GET /api/specification-coverage?path=...&since=...`. The engine observes
the saved declaration, its exact anchor files, and the receipt catalogs the
graph uses. A quiet reply returns the current file digest and token without
building another graph. A relevant change returns a replacement reading.
A missing or unreadable dependency catalog cannot certify a quiet reply.

A token describes a reading. Decision writes rebuild the current evidence
and authorize against its fingerprint and review head. No token authorizes
saving source, navigating obsolete passages, or approving a decision.

<book:copy id="coverage-freshness-token">
fn hash_material(value: &Value) -> String {
    format!("{:x}", Sha256::digest(value.to_string()))
}

/// A reading depends on its declared source passages and on the receipt
/// catalogs that can change the interpretation of those passages. Keep this
/// observation read-only. If a catalog cannot be observed, rebuild rather
/// than telling a client its previously rendered evidence is still current.
fn freshness_token(
    root: &Path,
    focus: &str,
    declaration: &str,
    manifest: &Manifest,
    observed: &mut Observation<'_>,
) -> Option<String> {
    let mut session_dirs = BTreeSet::new();
    let mut git_markers = BTreeSet::new();
    for node in &manifest.nodes {
        let Some(anchor) = &node.anchor else { continue };
        let present = observed.file(anchor.path()).is_some();
        if node.kind == Kind::Implementation && present {
            let file = root.join(anchor.path());
            for directory in file
                .ancestors()
                .skip(1)
                .take_while(|path| path.starts_with(root))
            {
                session_dirs.insert(directory.join("sessions"));
                git_markers.insert(directory.join(".git"));
            }
        }
    }
    let files: BTreeMap<_, _> = observed
        .files
        .iter()
        .map(|(path, value)| {
            (
                path,
                value
                    .as_ref()
                    .map(|(_, hash, mode, readonly)| (hash, mode, readonly)),
            )
        })
        .collect();
    let mut remaining = 4096;
    let mut catalogs = Vec::new();
    for dir in session_dirs {
        catalogs.push((
            dir.clone(),
            catalog_stamp(&dir, &["md", "hick"], &mut remaining)?,
        ));
    }
    let git_markers: Vec<_> = git_markers
        .iter()
        .map(|path| (path, path.exists()))
        .collect();
    if manifest
        .nodes
        .iter()
        .any(|node| node.kind == Kind::Decision)
    {
        let journal = hickory_workspace::WorkspaceStore::project_directory(root)
            .ok()?
            .join("reviews");
        catalogs.push((
            journal.clone(),
            catalog_stamp(&journal, &["json"], &mut remaining)?,
        ));
    }
    if manifest.nodes.iter().any(|node| node.test_case.is_some()) {
        let cache = root.join(".hick-cache");
        let path = cache.join("coverage");
        match std::fs::symlink_metadata(&cache) {
            Ok(info) if !info.is_dir() || info.file_type().is_symlink() => return None,
            Err(error) if error.kind() != std::io::ErrorKind::NotFound => return None,
            _ => {}
        }
        catalogs.push((
            path.clone(),
            catalog_stamp(&path, &["json"], &mut remaining)?,
        ));
    }
    Some(hash_material(&json!([
        focus,
        declaration,
        files,
        git_markers,
        catalogs
    ])))
}

fn catalog_stamp(dir: &Path, extensions: &[&str], remaining: &mut usize) -> Option<Value> {
    let info = match std::fs::symlink_metadata(dir) {
        Ok(info) => info,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {
            return Some(json!("missing"));
        }
        Err(_) => return None,
    };
    if !info.is_dir() || info.file_type().is_symlink() {
        return None;
    }
    let mut rows = BTreeMap::new();
    for entry in std::fs::read_dir(dir).ok()? {
        *remaining = remaining.checked_sub(1)?;
        let entry = entry.ok()?;
        let path = entry.path();
        if !path
            .extension()
            .and_then(|value| value.to_str())
            .is_some_and(|value| extensions.contains(&value))
        {
            continue;
        }
        let name = entry.file_name().into_string().ok()?;
        let info = std::fs::symlink_metadata(&path).ok()?;
        let value = if info.is_file() && !info.file_type().is_symlink() {
            catalog_file_stamp(&path, &info)?
        } else {
            json!("not-a-regular-file")
        };
        rows.insert(name, value);
    }
    Some(json!(rows))
}

#[cfg(unix)]
fn catalog_file_stamp(_path: &Path, info: &std::fs::Metadata) -> Option<Value> {
    use std::os::unix::fs::MetadataExt;
    // Include the kernel change time and identity. A rewritten receipt with
    // restored length and modification time must still retire the projection.
    Some(json!([
        info.dev(),
        info.ino(),
        info.mode(),
        info.len(),
        info.mtime(),
        info.mtime_nsec(),
        info.ctime(),
        info.ctime_nsec()
    ]))
}

#[cfg(not(unix))]
fn catalog_file_stamp(path: &Path, info: &std::fs::Metadata) -> Option<Value> {
    use std::io::Read;
    const LIMIT: u64 = 4 * 1024 * 1024;
    if info.len() > LIMIT {
        return None;
    }
    let mut bytes = Vec::new();
    std::fs::File::open(path)
        .ok()?
        .take(LIMIT + 1)
        .read_to_end(&mut bytes)
        .ok()?;
    (bytes.len() as u64 <= LIMIT).then(|| {
        json!([
            info.permissions().readonly(),
            format!("{:x}", Sha256::digest(bytes))
        ])
    })
}
</book:copy>

## Project recorded verification onto a saved criterion

The mounted reader resolves each criterion through the existing declaration.
Keep history for the same criterion ID and document when the saved bytes
change. A selected attempt becomes stale when its source or candidate differs.
Dirty, non-Git, and deployment contexts have no confirmed source candidate
from this reader. The status describes correspondence to the checkout, while
the result remains a recorded observation. Imported report claims supply
neither coverage credit nor an approval.

For a selected release observation, compare the complete saved query with the
verifier digest. If the bytes differ, display the retained observation as stale
and remove navigation to the changed query. A missing query leaves its revision
unconfirmed. Earlier attempts keep their place in the history.

Before a provider has returned any observation, Coverage can open the saved
query declared beside a criterion. Require a current explicit relationship, a
whole-file query anchor, and matching criterion and document identities. This
reading identifies the query file for editing. The customer runner validates
the provider resource and uses the credential when it executes that file.

The report uses the same confined source reader as the declaration. Failures
in optional evidence leave the Coverage reading and editor available. Include
the report bytes and observed Git context in the polling token so one read
never stands in for a later revision or selection.

Run the mounted HTTP witness with
`cargo test --locked -p hickory-cli --test serve_blame recorded_stages_remain_distinct_from_patch_provenance_and_current_coverage`.
It distinguishes a failed current observation, a blocked independent stage,
and a retained pass. It also changes the candidate, detaches modified receipt
bytes, and confirms the inline patch through the compiler independently.

<book:copy id="coverage-stage-review">
const VERIFICATION_REVIEW: &str = ".hick-verification-review.json";
const VERIFICATION_REVIEW_LIMIT: usize = 1024 * 1024;

/// Obtain the commit only for a clean checkout, and discard the answer if HEAD
/// moved across the observation. Git's ignore rules exclude the author's local review file.
fn clean_verification_head(root: &Path) -> Option<String> {
    let git = |args: &[&str]| {
        let result = std::process::Command::new("git")
            .current_dir(root)
            .env("GIT_OPTIONAL_LOCKS", "0")
            .env("GIT_NO_REPLACE_OBJECTS", "1")
            .args(["-c", "core.fsmonitor=false"])
            .args(args)
            .output()
            .ok()?;
        result.status.success().then_some(result.stdout)
    };
    if git(&["rev-parse", "--show-prefix"])? != b"\n" {
        return None;
    }
    let head = git(&["rev-parse", "--verify", "HEAD^{commit}"])?;
    if !git(&[
        "status",
        "--porcelain",
        "--untracked-files=all",
        "--ignore-submodules=none",
    ])?
    .is_empty()
        || git(&["rev-parse", "--verify", "HEAD^{commit}"])? != head
    {
        return None;
    }
    Some(String::from_utf8(head).ok()?.trim().into())
}

fn verification_review(
    review: Option<&str>,
    head: Option<&str>,
    nodes: &EvidenceNodes<'_>,
    edges: &[EdgeObservation<'_>],
    observed: &mut Observation<'_>,
) -> Value {
    use hick_observe::verification::{Candidate, RetainedReview};

    let Some(review) = review else {
        return Value::Null;
    };
    let Some(review) = (review.len() <= VERIFICATION_REVIEW_LIMIT)
        .then(|| RetainedReview::read(review.as_bytes()).ok())
        .flatten()
    else {
        return json!({"state":"unavailable","stages":[]});
    };
    let verifiers: BTreeSet<_> = edges
        .iter()
        .filter_map(|(edge, state)| {
            (*state == EvidenceState::Current
                && edge.relationship == Relationship::Verifies
                && edge.claim == Claim::Explicit)
                .then_some((edge.from.as_str(), edge.to.as_str()))
        })
        .collect();
    let stages = review
        .stages()
        .filter_map(|row| {
            let binding = &row.stage.binding;
            let criterion = &binding.criterion;
            let (node, state) = nodes.get(criterion.id.as_str())?;
            let Some(Anchor::Passage { path, lines, .. }) = node.anchor.as_ref() else {
                return None;
            };
            if !matches!(node.kind, Kind::Behavior | Kind::Requirement)
                || path != &criterion.source.document
            {
                return None;
            }
            let (text, sha256, ..) = observed.file(path)?;
            let source_matches =
                *state == EvidenceState::Current && sha256 == &criterion.source.sha256;
            let range_matches = criterion.source.bytes.as_ref().is_none_or(|bytes| {
                line_bytes(text, *lines).is_some_and(|(start, end)| {
                    start <= bytes.start
                        && bytes.end <= end
                        && text.is_char_boundary(bytes.start)
                        && text.is_char_boundary(bytes.end)
                })
            });
            let correspondence = if !row.selected {
                "historical"
            } else if !source_matches {
                "stale"
            } else if !range_matches {
                "unknown"
            } else {
                match (&binding.candidate, head) {
                    (Candidate::Source { commit }, Some(head)) if commit.revision == head => {
                        "current_revision"
                    }
                    (Candidate::Source { .. }, Some(_)) => "stale",
                    (Candidate::Deployment { .. }, _) => "deployment",
                    _ => "unknown",
                }
            };
            let verifier_node = verifiers
                .contains(&(binding.verifier.id.as_str(), criterion.id.as_str()))
                .then(|| nodes.get(binding.verifier.id.as_str()))
                .flatten()
                .and_then(|(node, state)| {
                    let Some(Anchor::Passage { sha256, .. }) = node.anchor.as_ref() else {
                        return None;
                    };
                    (*state == EvidenceState::Current && sha256 == &binding.verifier.revision)
                        .then_some(&node.id)
                });
            Some(json!({
                "target":criterion.id,
                "correspondence":correspondence,
                "stage":row.stage,
                "at_unix_ms":row.decision.at_unix_ms,
                "policy":row.decision.policy,
                "receipt":row.receipt,
                "verifier_node":verifier_node,
            }))
        })
        .collect::<Vec<_>>();
    json!({"state":"recorded","stages":stages})
}
</book:copy>

Read the provider journal independently of CI verification. Its results use
the same criterion and receipt projection. When a deployment mapping becomes
unavailable, keep its previous receipts in history and show the reason beside
the saved criterion.

<book:copy id="coverage-release-review">
const RELEASE_REVIEW: &str = ".hick-release-review.json";

fn saved_release_queries(
    nodes: &EvidenceNodes<'_>,
    edges: &[EdgeObservation<'_>],
    observed: &mut Observation<'_>,
) -> Vec<Value> {
    edges.iter().filter_map(|(edge, state)| {
        if *state != EvidenceState::Current || edge.relationship != Relationship::Verifies
            || edge.claim != Claim::Explicit
        {
            return None;
        }
        let (test, _) = nodes.get(edge.from.as_str())?;
        let (criterion, _) = nodes.get(edge.to.as_str())?;
        let Some(Anchor::Passage { path, sha256, .. }) = &test.anchor else { return None; };
        if test.kind != Kind::Test || !matches!(criterion.kind, Kind::Behavior | Kind::Requirement) {
            return None;
        }
        let (text, file_digest, ..) = observed.file(path)?;
        if file_digest != sha256 || text.len() > VERIFICATION_REVIEW_LIMIT {
            return None;
        }
        let query: Value = serde_json::from_str(text).ok()?;
        let provider = query["provider"].as_str()?;
        if query["schema_version"] != hick_observe::verification::SCHEMA_VERSION
            || query["id"] != test.id || query["criterion"] != criterion.id
            || query["document"] != criterion.anchor.as_ref()?.path()
            || query["deployment"].as_str().is_none_or(str::is_empty)
            || !matches!(provider, "posthog" | "sentry" | "datadog" | "newrelic")
        {
            return None;
        }
        Some(json!({"target":criterion.id,"query":test.id,"provider":provider}))
    }).collect()
}

fn release_review(
    saved: Option<&str>,
    nodes: &EvidenceNodes<'_>,
    edges: &[EdgeObservation<'_>],
    observed: &mut Observation<'_>,
) -> Value {
    let Some(saved) = saved else {
        return Value::Null;
    };
    let unavailable = || json!({"state":"unavailable","stages":[],"notices":[]});
    if saved.len() > VERIFICATION_REVIEW_LIMIT {
        return unavailable();
    }
    let Ok(journal) = serde_json::from_str::<Value>(saved) else {
        return unavailable();
    };
    if journal["schema_version"] != hick_observe::verification::SCHEMA_VERSION {
        return unavailable();
    }
    let Some(readings) = journal["readings"].as_array() else {
        return unavailable();
    };
    let mut stages = Vec::new();
    let mut notices = Vec::new();
    for reading in readings {
        let (Some(target), Some(document), Some(query)) = (
            reading["target"].as_str(),
            reading["document"].as_str(),
            reading["query"].as_str(),
        ) else {
            continue;
        };
        let Some((node, _)) = nodes.get(target) else {
            continue;
        };
        if !matches!(node.kind, Kind::Behavior | Kind::Requirement)
            || !matches!(node.anchor.as_ref(), Some(Anchor::Passage { path, .. }) if path == document)
        {
            continue;
        }
        if let Some(message) = reading["notice"].as_str() {
            notices.push(json!({"target":target,"query":query,"message":message}));
        }
        let review = verification_review(
            Some(&reading["review"].to_string()),
            None,
            nodes,
            edges,
            observed,
        );
        let Some(rows) = review["stages"].as_array() else {
            continue;
        };
        let query_digest = edges
            .iter()
            .find(|(edge, _)| {
                edge.from == query && edge.to == target && edge.relationship == Relationship::Verifies
                    && edge.claim == Claim::Explicit
            })
            .and_then(|_| nodes.get(query))
            .and_then(|(node, _)| node.anchor.as_ref())
            .and_then(|anchor| observed.file(anchor.path()))
            .map(|(_, digest, ..)| digest.as_str());
        for row in rows {
            let binding = &row["stage"]["binding"];
            if row["target"] != target || binding["criterion"]["source"]["document"] != document
                || binding["candidate"]["kind"] != "deployment" || binding["verifier"]["id"] != query
            {
                continue;
            }
            let query_matches = query_digest.is_some_and(|digest| binding["verifier"]["revision"] == digest);
            let mut row = row.clone();
            if row["correspondence"] == "deployment" {
                row["correspondence"] = json!(match query_digest {
                    Some(_) if query_matches => "deployment",
                    Some(_) => "stale",
                    None => "unknown",
                });
            }
            if !query_matches {
                row["verifier_node"] = Value::Null;
            }
            stages.push(row);
        }
    }
    json!({"state":"recorded","stages":stages,"notices":notices})
}
</book:copy>

<book:file path="crates/hickory-cli/src/serve/specification_coverage.rs"><book:paste select="#coverage-declaration"/><book:paste select="#coverage-observation"/><book:paste select="#coverage-counts"/><book:paste select="#coverage-reading"/><book:paste select="#coverage-decision-review"/><book:paste select="#coverage-retained-evidence"/><book:paste select="#coverage-freshness-token"/><book:paste select="#coverage-stage-review"/><book:paste select="#coverage-release-review"/></book:file>

</book:doc>
