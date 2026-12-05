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
