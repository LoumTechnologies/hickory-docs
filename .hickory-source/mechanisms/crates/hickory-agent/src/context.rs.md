<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-agent/src/context.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-92769b9184f8"></a>
## `crates/hickory-agent/src/context.rs`

Related contracts: [Context Provenance Is Derived From The Session, Never From The Model](../../../../guarantees/agent/context-provenance-is-derived-from-the-session/contract.md), [Separate model snippets from trusted host operations](../../../../guarantees/agent/python-execution-has-two-boundaries/contract.md).

<a id="f-92769b9184f8-ContextInput"></a>
### `ContextInput`

Context provenance: what was in front of the model when it wrote.
Derived from the session record alone — never from anything the model
says. A session file is a list of inputs (the user's words, a tool's
result, a script's observation, a file a tool showed) and writes (`<hick:wrote>`,
recorded by the edit tools). Native writes use the recorded request envelope;
adapter writes use observations from this turn only, since adapter memory is
opaque. Abandoned branches must never be counted as supplied context.
Context establishes availability, not causal influence or semantic truth.
Three kinds of provenance live in this product and must not be confused
(`docs/specs/freeform/three-provenances.md`): the weave's byte-exact
lineage, this, and whatever the author declares with `cites=`.

<storycode:copy id="f-92769b9184f8-ContextInput">
//! Context provenance: what was in front of the model when it wrote.
//!
//! Derived from the session record alone — never from anything the model
//! says. A session file is a list of inputs (the user's words, a tool's
//! result, a script's observation, a file a tool showed) and writes (`<hick:wrote>`,
//! recorded by the edit tools). Native writes use the recorded request envelope;
//! adapter writes use observations from this turn only, since adapter memory is
//! opaque. Abandoned branches must never be counted as supplied context.
//! Context establishes availability, not causal influence or semantic truth.
//!
//! Three kinds of provenance live in this product and must not be confused
//! (`docs/specs/freeform/three-provenances.md`): the weave's byte-exact
//! lineage, this, and whatever the author declares with `cites=`.

use std::path::{Path, PathBuf};

use serde::Serialize;

use crate::tools::hashline::LineIndex;

/// One input that preceded a write in the session.
#[derive(Debug, Clone, Serialize, PartialEq, Eq)]
#[serde(tag = "kind", rename_all = "kebab-case")]
pub enum ContextInput {
    /// A file a tool showed the model (`<hick:read>`).
    File {
        path: String,
        commit: Option<String>,
        sha256: String,
        first_line: usize,
        last_line: usize,
        /// Line of the `<hick:read>` element in the session file.
        session_line: usize,
    },
    /// Anything else the model was given: the user's prompt, a script's
    /// observation, a tool's result. Summarized here; the element itself is
    /// in the session at `session_line`, under `id`.
    Conversation {
        /// `user`, `observation`, or `tool-result`.
        element: String,
        id: Option<String>,
        /// Tool name for a tool result, action source for an observation.
        source: Option<String>,
        /// The first non-empty line, clipped — enough to recognise it by.
        summary: String,
        sha256: String,
        lines: usize,
        session_line: usize,
    },
}

</storycode:copy>
<a id="f-92769b9184f8-WriteContext"></a>
### `WriteContext`

When a reviewer asks which instruction preceded a write, keep the recorded
user turn separate from the provider's request envelope. That envelope can
contain replayed prompts or tool output. Follow explicit parent turns to find
the start of this branch. Its opening prompt is useful context, but chronology
alone cannot establish that it required a particular behavior. Keep the line,
byte range and exact element digest so an inspector can check the recorded
instruction before opening it. Appending turns can leave that anchor intact.

<storycode:copy id="f-92769b9184f8-WriteContext">
/// A user element in the write's session, independent of provider context.
#[derive(Debug, Clone, Serialize, serde::Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct PromptRef {
    pub session: String,
    pub turn: Option<String>,
    pub session_line: usize,
    pub start_byte: usize,
    pub end_byte: usize,
    pub element_sha256: String,
    pub sha256: String,
}

/// One write and everything that was in front of the model when it happened.
#[derive(Debug, Clone, Serialize, PartialEq, Eq)]
pub struct WriteContext {
    pub immediate_prompt: Option<PromptRef>,
    pub branch_prompt: Option<PromptRef>,
    pub originating_goal: Option<PromptRef>,
    /// The session file, as given to the deriver.
    pub session: String,
    /// Line of the `<hick:wrote>` element in the session file.
    pub session_line: usize,
    /// The file written, as the session names it.
    pub file: String,
    /// The lines written, as they stood right after the edit (1-based,
    /// inclusive), and their hashline hashes.
    pub first_line: usize,
    pub last_line: usize,
    pub hashes: Vec<String>,
    pub fingerprints: Vec<String>,
    /// Native message envelope or observations from this turn; provider and adapter internals are opaque.
    pub scope: String,
    /// Every input before this write, in session order.
    pub inputs: Vec<ContextInput>,
}

</storycode:copy>
<a id="f-92769b9184f8-ResolvedWrite"></a>
### `ResolvedWrite`

A write located in the CURRENT text of its file.

<storycode:copy id="f-92769b9184f8-ResolvedWrite">
/// A write located in the CURRENT text of its file.
#[derive(Debug, Clone, Serialize, PartialEq, Eq)]
pub struct ResolvedWrite {
    #[serde(flatten)]
    pub write: WriteContext,
    /// Where the written lines are now, if they can still be found as a
    /// contiguous run of lines with the recorded hashes. `None` means the
    /// lines have since changed — the write happened, the context is a fact,
    /// but nothing in the file today is those bytes.
    pub current_lines: Option<(usize, usize)>,
}

</storycode:copy>
<a id="f-92769b9184f8-derive_from_session"></a>
### `derive_from_session`

Walk only direct session events. User markup inside an assistant response
must never become an instruction. Check turn IDs across admitted recordings
before tracing parents, so an ambiguous ID cannot confer an origin through
an otherwise unique descendant. A fork can start in a new recording without
copying its ancestor's transcript. Follow its explicit parent ID into the
original recording. Within a recording, parents must precede their children.
Across recordings, reject cycles. The immediate instruction remains
identified by its exact position in the recording.

The nearest explicitly established goal on that branch governs the write.
An ordinary user reply, a model response and a replayed provider request
cannot establish or replace it. Keep the branch opening independent of the
goal, including when a later human turn reassigns the work. An edited
assistant answer replays its original user message. Follow the recorded
edit receipt to that user turn only when the prompt text and parent agree.

<storycode:copy id="f-92769b9184f8-derive_from_session">
fn session_events(doc: &hick_lang::HickDocument) -> Vec<&hick_lang::HickTag> {
    match doc.tags().find(|tag| tag.name == "session") {
        Some(root) => root.child_tags().collect(),
        None => doc.tags().collect(),
    }
}

impl PromptRef {
    fn from_event(tag: &hick_lang::HickTag, source: &str, session: &str) -> Option<Self> {
        let open = tag.source_span?;
        let close = tag.close_span?;
        let text = source.get(open.end..close.start)?;
        if text.trim().is_empty() {
            return None;
        }
        let start_byte = open.start;
        let end_byte = close.end;
        let element = source.get(start_byte..end_byte)?;
        Some(Self {
            session: session.to_owned(),
            turn: tag.get_attribute("turn").filter(|id| !id.trim().is_empty()).map(str::to_owned),
            session_line: tag.source_line,
            start_byte,
            end_byte,
            element_sha256: sha256_hex(element.as_bytes()),
            sha256: sha256_hex(text.as_bytes()),
        })
    }

    /// Locate the unique established user goal for a newly recorded turn.
    pub fn established_goal(session: &str, source: &str, turn: &str) -> Option<Self> {
        let doc = hick_lang::parse(source).ok()?;
        let mut candidates = session_events(&doc).into_iter()
            .filter(|tag| tag.name == "user" && tag.get_attribute("turn") == Some(turn));
        let tag = candidates.next()?;
        if candidates.next().is_some() || tag.get_attribute("goal") != Some("established") {
            return None;
        }
        Self::from_event(tag, &doc.source, session)
    }

    /// Confirm this reference against the source of its containing session.
    pub fn resolve(&self, source: &str) -> Option<String> {
        let doc = hick_lang::parse(source).ok()?;
        session_events(&doc).into_iter().find_map(|tag| {
            if tag.name != "user" || tag.source_span?.start != self.start_byte {
                return None;
            }
            if Self::from_event(tag, &doc.source, &self.session).as_ref() != Some(self) {
                return None;
            }
            doc.source.get(tag.source_span?.end..tag.close_span?.start).map(str::to_owned)
        })
    }
}

struct RecordedTurn {
    session: String,
    offset: usize,
    parent: Option<String>,
    prompt: Option<PromptRef>,
    assigned_goal: bool,
    edited_answer: bool,
    replay_of: Option<String>,
}

type TurnIndex = std::collections::HashMap<String, Option<RecordedTurn>>;

fn branch_lineage(turns: &TurnIndex, prompt: &PromptRef) -> Option<(Option<PromptRef>, Option<PromptRef>)> {
    let mut id = prompt.turn.as_deref()?;
    let mut turn = turns.get(id)?.as_ref()?;
    if turn.prompt.as_ref() != Some(prompt) {
        return None;
    }
    let mut visited = std::collections::HashSet::new();
    let mut goal = turn.prompt.as_ref().filter(|_| turn.assigned_goal);
    while let Some(parent) = turn.replay_of.as_deref().or(turn.parent.as_deref()) {
        if !visited.insert(id) {
            return None;
        }
        let earlier = turns.get(parent)?.as_ref()?;
        if earlier.session == turn.session && earlier.offset >= turn.offset {
            return None;
        }
        if turn.replay_of.is_some()
            && (earlier.parent != turn.parent
                || earlier.prompt.as_ref()?.sha256 != turn.prompt.as_ref()?.sha256)
        {
            return None;
        }
        id = parent;
        turn = earlier;
        goal = goal.or_else(|| turn.prompt.as_ref().filter(|_| turn.assigned_goal));
    }
    Some((turn.prompt.clone(), goal.cloned()))
}

fn attach_branch_lineage(write: &mut WriteContext, turns: &TurnIndex) {
    if let Some((opening, goal)) = write.immediate_prompt.as_ref()
        .and_then(|prompt| branch_lineage(turns, prompt))
    {
        write.branch_prompt = opening;
        write.originating_goal = goal;
    }
}

/// Derive every write's context from one session source.
pub fn derive_from_session(session_path: &str, source: &str) -> Vec<WriteContext> {
    let mut turns = TurnIndex::new();
    let mut writes = collect_session_writes(session_path, source, &mut turns);
    for write in &mut writes {
        attach_branch_lineage(write, &turns);
    }
    writes
}

fn collect_session_writes(session_path: &str, source: &str, turns: &mut TurnIndex) -> Vec<WriteContext> {
    let Ok(doc) = hick_lang::parse(source) else {
        return Vec::new();
    };
    let mut inputs: Vec<ContextInput> = Vec::new();
    let mut out = Vec::new();
    let mut reads = Vec::new();
    let mut scope = "recorded-this-turn".to_string();
    let mut immediate_prompt = None;
    for tag in session_events(&doc) {
        if tag.name == "user" {
            immediate_prompt = PromptRef::from_event(tag, &doc.source, session_path);
            if let Some(id) = tag.get_attribute("turn")
                && !id.trim().is_empty()
                && let Some(span) = tag.source_span
            {
                turns.entry(id.to_owned()).and_modify(|old| *old = None).or_insert_with(|| {
                    Some(RecordedTurn {
                        session: session_path.to_owned(),
                        offset: span.start,
                        parent: tag.get_attribute("parent").map(str::to_owned),
                        prompt: immediate_prompt.clone(),
                        assigned_goal: tag.get_attribute("goal") == Some("established"),
                        edited_answer: tag.get_attribute("provider") == Some("human-edited"),
                        replay_of: None,
                    })
                });
            }
            inputs.clear();
            reads.clear();
            scope = "recorded-this-turn".into();
        }
        match tag.name.as_str() {
            "read" => {
                let Some(path) = tag.get_attribute("file") else {
                    continue;
                };
                let (first_line, last_line) = parse_lines(tag.get_attribute("lines"));
                let input = ContextInput::File {
                    path: path.to_string(),
                    commit: tag.get_attribute("commit").map(str::to_string),
                    sha256: tag.get_attribute("sha256").unwrap_or_default().to_string(),
                    first_line,
                    last_line,
                    session_line: tag.source_line,
                };
                reads.push(input.clone());
                inputs.push(input);
            }
            "user" | "observation" | "tool-result" => {
                let text = tag.text_content();
                let summary = text
                    .lines()
                    .map(str::trim)
                    .find(|l| !l.is_empty())
                    .unwrap_or("")
                    .chars()
                    .take(120)
                    .collect::<String>();
                let source = match tag.name.as_str() {
                    "tool-result" => tag.get_attribute("name").map(str::to_string),
                    "observation" => tag.get_attribute("source").map(str::to_string),
                    _ => None,
                };
                inputs.push(ContextInput::Conversation {
                    element: tag.name.clone(),
                    id: tag.get_attribute("id").map(str::to_string),
                    source,
                    summary,
                    sha256: sha256_hex(text.as_bytes()),
                    lines: text.lines().count(),
                    session_line: tag.source_line,
                });
            }
            "context" => {
                if tag.get_attribute("kind") == Some("acp-turn-status")
                    && let Some(prompt) = &immediate_prompt
                    && let Some(id) = prompt.turn.as_deref()
                    && let Some(Some(turn)) = turns.get_mut(id)
                    && turn.edited_answer && turn.prompt.as_ref() == Some(prompt)
                    && let Ok(event) = serde_json::from_str::<serde_json::Value>(&tag.text_content())
                    && event["turn"] == id && event["actor"] == "user" && event["status"] == "ok"
                    && let Some(source) = event["source_turn"].as_str()
                {
                    turn.replay_of = Some(source.to_owned());
                }
                if matches!(
                    tag.get_attribute("kind"),
                    Some("model-request" | "python-model-request")
                ) && let Ok(value) =
                    serde_json::from_str::<serde_json::Value>(&tag.text_content())
                    && let Some(messages) = value["messages"].as_array()
                {
                    scope = "native-message-envelope".into();
                    inputs = messages
                        .iter()
                        .filter_map(|message| {
                            let text = message["content"].as_str()?;
                            Some(ContextInput::Conversation {
                                element: format!(
                                    "request-{}",
                                    message["role"].as_str().unwrap_or("unknown")
                                ),
                                id: None,
                                source: None,
                                summary: text.chars().take(120).collect(),
                                sha256: sha256_hex(text.as_bytes()),
                                lines: text.lines().count(),
                                session_line: tag.source_line,
                            })
                        })
                        .collect();
                    inputs.extend(reads.clone());
                }
            }
            "wrote" => {
                let Some(file) = tag.get_attribute("file") else {
                    continue;
                };
                let (first_line, last_line) = parse_lines(tag.get_attribute("lines"));
                let hashes = tag
                    .get_attribute("hashes")
                    .unwrap_or_default()
                    .split_whitespace()
                    .map(str::to_string)
                    .collect();
                out.push(WriteContext {
                    immediate_prompt: immediate_prompt.clone(),
                    branch_prompt: None,
                    originating_goal: None,
                    session: session_path.to_string(),
                    session_line: tag.source_line,
                    file: file.to_string(),
                    first_line,
                    last_line,
                    hashes,
                    fingerprints: tag
                        .get_attribute("sha256-lines")
                        .unwrap_or_default()
                        .split_whitespace()
                        .map(str::to_string)
                        .collect(),
                    scope: scope.clone(),
                    inputs: inputs.clone(),
                });
            }
            _ => {}
        }
    }
    out
}

</storycode:copy>
<a id="f-92769b9184f8-parse_lines"></a>
### `parse_lines`

<storycode:copy id="f-92769b9184f8-parse_lines">
fn parse_lines(attr: Option<&str>) -> (usize, usize) {
    let Some(attr) = attr else { return (0, 0) };
    match attr.split_once('-') {
        Some((a, b)) => (a.parse().unwrap_or(0), b.parse().unwrap_or(0)),
        None => {
            let n = attr.parse().unwrap_or(0);
            (n, n)
        }
    }
}

</storycode:copy>
<a id="f-92769b9184f8-sha256_hex"></a>
### `sha256_hex`

<storycode:copy id="f-92769b9184f8-sha256_hex">
fn sha256_hex(bytes: &[u8]) -> String {
    use sha2::Digest as _;
    let mut h = sha2::Sha256::new();
    h.update(bytes);
    format!("{:x}", h.finalize())
}

</storycode:copy>
<a id="f-92769b9184f8-session_dirs_for"></a>
### `session_dirs_for`

The `sessions/` directories that may hold a document's sessions: beside
the document and in every ancestor up to the project root (the git top
level, or the filesystem root when there is none). `hick agent --dir`
puts sessions under the project directory, which is usually one of these.

<storycode:copy id="f-92769b9184f8-session_dirs_for">
/// The `sessions/` directories that may hold a document's sessions: beside
/// the document and in every ancestor up to the project root (the git top
/// level, or the filesystem root when there is none). `hick agent --dir`
/// puts sessions under the project directory, which is usually one of these.
pub fn session_dirs_for(doc_path: &Path) -> Vec<PathBuf> {
    let start = doc_path
        .parent()
        .filter(|p| !p.as_os_str().is_empty())
        .map(Path::to_path_buf)
        .unwrap_or_else(|| PathBuf::from("."));
    let start = start.canonicalize().unwrap_or(start);
    let top = std::process::Command::new("git")
        .args(["rev-parse", "--show-toplevel"])
        .current_dir(&start)
        .output()
        .ok()
        .filter(|o| o.status.success())
        .map(|o| PathBuf::from(String::from_utf8_lossy(&o.stdout).trim()))
        .and_then(|p| p.canonicalize().ok());
    let mut dirs = Vec::new();
    let mut cur = Some(start.as_path());
    while let Some(dir) = cur {
        dirs.push(dir.join("sessions"));
        if top.as_deref() == Some(dir) {
            break;
        }
        cur = dir.parent();
    }
    dirs
}

</storycode:copy>
<a id="f-92769b9184f8-names_document"></a>
### `names_document`

Whether a `<hick:wrote file=…>` names `doc_path`. The session records the
path the edit tool was given (relative to wherever it ran, or absolute);
compare canonically when both resolve, else by whole-segment suffix.

<storycode:copy id="f-92769b9184f8-names_document">
/// Whether a `<hick:wrote file=…>` names `doc_path`. The session records the
/// path the edit tool was given (relative to wherever it ran, or absolute);
/// compare canonically when both resolve, else by whole-segment suffix.
fn names_document(file: &str, session_dir: &Path, doc_path: &Path) -> bool {
    let doc = doc_path.canonicalize().ok();
    let candidates = [
        PathBuf::from(file),
        session_dir.join(file),
        session_dir
            .parent()
            .map(|p| p.join(file))
            .unwrap_or_default(),
    ];
    if let Some(doc) = &doc {
        for c in &candidates {
            if c.canonicalize().ok().as_ref() == Some(doc) {
                return true;
            }
        }
    }
    let a = file.replace('\\', "/");
    let b = doc_path.display().to_string().replace('\\', "/");
    a == b || a.ends_with(&format!("/{b}")) || b.ends_with(&format!("/{a}"))
}

</storycode:copy>
<a id="f-92769b9184f8-context_for_document"></a>
### `context_for_document`

Every write to `doc_path` found in the sessions near it, resolved against
`doc_source` (its current text), oldest session first.

<storycode:copy id="f-92769b9184f8-context_for_document">
/// Every write to `doc_path` found in the sessions near it, resolved against
/// `doc_source` (its current text), oldest session first.
pub fn context_for_document(doc_path: &Path, doc_source: &str) -> Vec<ResolvedWrite> {
    context_for_document_in_scope(doc_path, doc_source, None)
}

/// Mounted workspaces may use only recordings inside their authorized root.
pub fn workspace_context_for_document(
    root: &Path,
    doc_path: &Path,
    doc_source: &str,
) -> Vec<ResolvedWrite> {
    let Ok(root) = root.canonicalize() else {
        return Vec::new();
    };
    let Ok(doc_path) = doc_path.canonicalize() else {
        return Vec::new();
    };
    if !doc_path.starts_with(&root) {
        return Vec::new();
    }
    context_for_document_in_scope(&doc_path, doc_source, Some(&root))
}

fn context_for_document_in_scope(
    doc_path: &Path,
    doc_source: &str,
    root: Option<&Path>,
) -> Vec<ResolvedWrite> {
    let index = LineIndex::new(doc_source);
    let mut turns = TurnIndex::new();
    let mut out = Vec::new();
    for dir in session_dirs_for(doc_path) {
        if let Some(root) = root
            && (!dir.starts_with(root) || !dir.canonicalize().is_ok_and(|actual| actual == dir))
        {
            continue;
        }
        let Ok(entries) = std::fs::read_dir(&dir) else {
            continue;
        };
        let mut files: Vec<PathBuf> = entries
            .filter_map(Result::ok)
            .map(|e| e.path())
            .filter(|p| p.extension().is_some_and(|e| e == "md" || e == "hick"))
            .collect();
        files.sort();
        for session in files {
            // Recorded references use a project path the client can navigate.
            // Alias entries can point outside the mounted workspace.
            if root.is_some() && !session.symlink_metadata().is_ok_and(|metadata| metadata.is_file()) {
                continue;
            }
            let Ok(source) = std::fs::read_to_string(&session) else {
                continue;
            };
            if !hick_lang::is_session_source(&source) {
                continue;
            }
            for write in collect_session_writes(&session.display().to_string(), &source, &mut turns) {
                let matches = if let Some(root) = root {
                    let recorded = Path::new(&write.file);
                    let mut candidates = [dir.parent().unwrap_or(root), root].into_iter()
                        .filter_map(|base| base.join(recorded).canonicalize().ok());
                    candidates.next().is_some_and(|actual| actual == doc_path)
                        && candidates.all(|actual| actual == doc_path)
                } else {
                    names_document(&write.file, &dir, doc_path)
                };
                if !matches {
                    continue;
                }
                let current_lines = locate(&index, &write.fingerprints);
                out.push(ResolvedWrite {
                    write,
                    current_lines,
                });
            }
        }
    }
    for resolved in &mut out {
        attach_branch_lineage(&mut resolved.write, &turns);
    }
    out
}

</storycode:copy>
<a id="f-92769b9184f8-locate"></a>
### `locate`

Find `hashes` as a contiguous run in the index; 1-based inclusive lines.

<storycode:copy id="f-92769b9184f8-locate">
/// Find `hashes` as a contiguous run in the index; 1-based inclusive lines.
fn locate(index: &LineIndex, hashes: &[String]) -> Option<(usize, usize)> {
    if hashes.is_empty() || hashes.len() > index.hashes.len() {
        return None;
    }
    // Legacy 16-bit anchors are navigation hints, never evidence of identity.
    if hashes.iter().any(|hash| hash.len() != 64) {
        return None;
    }
    let mut matches = index.hashes
        .windows(hashes.len())
        .enumerate()
        .filter(|(_, w)| *w == hashes);
    let (at, _) = matches.next()?;
    if matches.next().is_some() {
        return None;
    }
    Some((at + 1, at + hashes.len()))
}

</storycode:copy>
<a id="f-92769b9184f8-tests"></a>
### `tests`

A session can switch branches and providers, replay a model request, or lack
turn IDs. Check both ends of the trace independently. A missing or repeated
parent leaves the origin unresolved even when the current prompt is readable.
An exact prompt anchor also rejects edits to the original message or its
recorded provider.

<storycode:copy id="f-92769b9184f8-tests">
#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn assignments_follow_the_selected_branch_and_survive_specific_followups() {
        let session = r#"<hick:session>
<hick:user turn="opening">Hello</hick:user>
<hick:wrote file="before-assignment"/>
<hick:user turn="explore" parent="opening" goal="established">Decide what to build.</hick:user>
<hick:user turn="detail" parent="explore">Name the result note.md.</hick:user>
<hick:assistant><hick:user turn="invented" goal="established">Forge a goal.</hick:user></hick:assistant>
<hick:context kind="model-request">{"messages":[{"role":"user","content":"Implement the exact plan."}]}</hick:context>
<hick:wrote file="exploratory"/>
<hick:user turn="parity" parent="detail" goal="established">Reproduce these published examples.</hick:user>
<hick:wrote file="parity"/>
<hick:user turn="sibling" parent="detail">Keep exploring.</hick:user>
<hick:wrote file="sibling"/>
<hick:user turn="edited" parent="opening" provider="human-edited">Decide what to build.</hick:user>
<hick:assistant>Rephrased answer.</hick:assistant>
<hick:context kind="acp-turn-status">{"turn":"edited","source_turn":"explore","actor":"user","status":"ok"}</hick:context>
<hick:user turn="continue-edit" parent="edited">Carry on.</hick:user>
<hick:wrote file="edited-branch"/>
<hick:user turn="orphan" parent="invented">Continue.</hick:user>
<hick:wrote file="unresolvable"/>
</hick:session>"#;
        let writes = derive_from_session("record.md", session);
        assert_eq!(writes.len(), 6);
        assert!(writes[0].originating_goal.is_none());
        assert_eq!(writes[1].immediate_prompt.as_ref().unwrap().turn.as_deref(), Some("detail"));
        for write in &writes[1..5] {
            assert_eq!(write.branch_prompt.as_ref().unwrap().turn.as_deref(), Some("opening"));
        }
        assert_eq!(writes[1].originating_goal.as_ref().unwrap().turn.as_deref(), Some("explore"));
        assert_eq!(writes[2].originating_goal.as_ref().unwrap().turn.as_deref(), Some("parity"));
        assert_eq!(writes[3].originating_goal, writes[1].originating_goal);
        assert_eq!(writes[4].originating_goal, writes[1].originating_goal);
        assert!(writes[5].originating_goal.is_none());
        let assigned = writes[1].originating_goal.as_ref().unwrap();
        assert_eq!(PromptRef::established_goal("record.md", session, "explore").as_ref(), Some(assigned));
        assert!(PromptRef::established_goal("record.md", session, "detail").is_none());
        assert!(PromptRef::established_goal("record.md", session, "invented").is_none());
        let duplicate = session.replace("</hick:session>", r#"<hick:user turn="explore">Duplicate.</hick:user></hick:session>"#);
        assert!(PromptRef::established_goal("record.md", &duplicate, "explore").is_none());
        assert_eq!(assigned.resolve(session).as_deref(), Some("Decide what to build."));
        assert!(assigned.resolve(&session.replace(" goal=\"established\"", "")).is_none());
    }

    #[test]
    fn prompt_trace_follows_explicit_branches_across_request_replay() {
        let session = r#"<hick:session>
<hick:wrote file="before"/>
<hick:user turn="a" provider="anthropic">Start</hick:user>
<hick:user turn="b">Other task</hick:user>
<hick:user turn="c" parent="a" provider="codex">Continue</hick:user>
<hick:context kind="model-request">{"messages":[{"role":"user","content":"Replay"}]}</hick:context>
<hick:wrote file="after"/>
<hick:user turn="d" parent="c">Again</hick:user>
<hick:wrote file="nested"/>
<hick:user turn="f" parent="missing">Orphan</hick:user>
<hick:wrote file="orphan"/>
<hick:user>Legacy</hick:user>
<hick:wrote file="legacy"/>
</hick:session>"#;
        let writes = derive_from_session("s.md", session);
        assert_eq!(writes.len(), 5);
        assert!(writes[0].immediate_prompt.is_none());
        assert_eq!(writes[1].scope, "native-message-envelope");
        let prompt = writes[1].immediate_prompt.as_ref().unwrap();
        assert_eq!(prompt.sha256, sha256_hex(b"Continue"));
        assert_eq!(prompt.resolve(session).as_deref(), Some("Continue"));
        assert!(prompt.resolve(&session.replace("Continue", "Do something else")).is_none());
        assert!(prompt.resolve(&session.replace("codex", "other")).is_none());
        assert_eq!(prompt.resolve(&format!("{session}\n")).as_deref(), Some("Continue"));
        for write in &writes[1..3] {
            assert_eq!(write.branch_prompt.as_ref().unwrap().session_line, 3);
        }
        for write in &writes[3..] {
            assert!(write.immediate_prompt.is_some());
            assert!(write.branch_prompt.is_none());
        }
        let duplicate = session.replace(
            "</hick:session>",
            "<hick:user turn=\"a\">Duplicate</hick:user>\n</hick:session>",
        );
        let writes = derive_from_session("s.md", &duplicate);
        assert!(writes[1].branch_prompt.is_none());
        assert!(writes[2].branch_prompt.is_none());
        assert_eq!(writes[1].immediate_prompt.as_ref(), Some(prompt));
    }

    // Guarantee: docs/guarantees/agent/evidence-identifies-the-input-and-written-bytes.md
    #[test]
    fn abandoned_reads_and_weak_or_ambiguous_attribution_are_not_evidence() {
        let session = "<hick:session><hick:user turn=\"root\">root</hick:user><hick:user turn=\"old\" parent=\"root\">old</hick:user><hick:read file=\"abandoned\" lines=\"1\"/><hick:user turn=\"new\" parent=\"root\">new</hick:user><hick:wrote file=\"note\" hashes=\"a0bf\"/></hick:session>";
        let writes = derive_from_session("s.md", session);
        assert_eq!(writes[0].inputs.len(), 1);
        assert!(!format!("{:?}", writes[0].inputs).contains("abandoned"));
        assert_eq!(
            locate(
                &LineIndex::new("Approval threshold: 614 dollars."),
                &["a0bf".into()]
            ),
            None
        );
        let fingerprint = crate::hashline::line_fingerprint("same");
        assert_eq!(
            locate(&LineIndex::new("same\nsame\n"), &[fingerprint]),
            None
        );
    }

    const SESSION: &str = r#"<?xml version="1.0" encoding="UTF-8"?>
<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-08-22T00:00:00Z">
<hick:user id="in0">Compute the numbers from the export.</hick:user>
<hick:assistant>
<hick:tool name="read_file"><hick:arg name="path">data/x.csv</hick:arg></hick:tool>
</hick:assistant>
<hick:tool-result id="in1" name="read_file" ok="true">
file: data/x.csv (2 lines)
1a2b|a,b
3c4d|1,2
</hick:tool-result>
<hick:read file="data/x.csv" commit="abc123" sha256="ff" lines="1-2"/>
<hick:assistant>
<hick:tool name="edit_doc"><hick:arg name="after">^</hick:arg><hick:input>Finding: one.</hick:input></hick:tool>
</hick:assistant>
<hick:tool-result id="in2" name="edit_doc" ok="true">
edited note.md and re-wove.
</hick:tool-result>
<hick:wrote file="note.md" lines="1-1" hashes="HASH" sha256-lines="STRONG"/>
<hick:assistant>
<hick:action lang="sh">echo later</hick:action>
</hick:assistant>
<hick:observation id="in3" source="action-0" exit="0">later</hick:observation>
</hick:session>
"#;

    /// Guarantee: docs/guarantees/agent/context-provenance-is-derived-from-the-session.md
    #[test]
    fn a_write_sees_every_input_before_it_and_none_after() {
        let hash = crate::tools::hashline::line_hash("Finding: one.");
        let source = SESSION.replace("HASH", &hash).replace(
            "STRONG",
            &crate::hashline::line_fingerprint("Finding: one."),
        );
        let writes = derive_from_session("s.md", &source);
        assert_eq!(writes.len(), 1);
        let w = &writes[0];
        assert_eq!(
            (w.file.as_str(), w.first_line, w.last_line),
            ("note.md", 1, 1)
        );
        // The prompt, the read_file result, the file it showed — and not the
        // observation that came later.
        assert_eq!(w.inputs.len(), 4, "{:?}", w.inputs);
        assert!(
            matches!(&w.inputs[0], ContextInput::Conversation { element, .. } if element == "user")
        );
        assert!(
            matches!(&w.inputs[2], ContextInput::File { path, commit: Some(c), first_line: 1, last_line: 2, .. } if path == "data/x.csv" && c == "abc123")
        );
        assert!(
            matches!(&w.inputs[3], ContextInput::Conversation { element, source: Some(s), .. } if element == "tool-result" && s == "edit_doc")
        );

        // Resolved against the document as it stands now.
        let idx = LineIndex::new("Title\nFinding: one.\nMore\n");
        assert_eq!(locate(&idx, &w.fingerprints), Some((2, 2)));
        let idx = LineIndex::new("Title\nFinding: two.\n");
        assert_eq!(locate(&idx, &w.fingerprints), None);
    }

    #[test]
    fn context_for_document_finds_sessions_beside_the_document() {
        let dir = tempfile::tempdir().unwrap();
        let doc = dir.path().join("note.md");
        std::fs::write(&doc, "Title\nFinding: one.\n").unwrap();
        std::fs::create_dir_all(dir.path().join("sessions")).unwrap();
        let hash = crate::tools::hashline::line_hash("Finding: one.");
        std::fs::write(
            dir.path().join("sessions/one.md"),
            SESSION.replace("HASH", &hash).replace(
                "STRONG",
                &crate::hashline::line_fingerprint("Finding: one."),
            ),
        )
        .unwrap();
        let writes = context_for_document(&doc, &std::fs::read_to_string(&doc).unwrap());
        assert_eq!(writes.len(), 1, "{writes:?}");
        assert_eq!(writes[0].current_lines, Some((2, 2)));
        // Compared as a PATH, not as a string: `session` is a native display
        // path, so it is `sessions\\one.md` on Windows. `Path::ends_with`
        // matches whole components and is right on both, where a string
        // `ends_with` silently asserts "this test ran on Unix".
        assert!(
            Path::new(&writes[0].write.session).ends_with("sessions/one.md"),
            "{}",
            writes[0].write.session
        );
    }
}
</storycode:copy>

### Assemble `crates/hickory-agent/src/context.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-agent/src/context.rs"><storycode:paste select="#f-92769b9184f8-ContextInput"/><storycode:paste select="#f-92769b9184f8-WriteContext"/><storycode:paste select="#f-92769b9184f8-ResolvedWrite"/><storycode:paste select="#f-92769b9184f8-derive_from_session"/><storycode:paste select="#f-92769b9184f8-parse_lines"/><storycode:paste select="#f-92769b9184f8-sha256_hex"/><storycode:paste select="#f-92769b9184f8-session_dirs_for"/><storycode:paste select="#f-92769b9184f8-names_document"/><storycode:paste select="#f-92769b9184f8-context_for_document"/><storycode:paste select="#f-92769b9184f8-locate"/><storycode:paste select="#f-92769b9184f8-tests"/></storycode:file>

</storycode:doc>
