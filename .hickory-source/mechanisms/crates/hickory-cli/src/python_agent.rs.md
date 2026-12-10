<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/python_agent.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-609d98dd1fad"></a>
## `crates/hickory-cli/src/python_agent.rs`

Related contracts: [Host context observations are immutable and changes are source-backed](../../../../guarantees/agent/immutable-context-lineage/contract.md), [Separate model snippets from trusted host operations](../../../../guarantees/agent/python-execution-has-two-boundaries/contract.md), [Python model requests carry validated context manifests](../../../../guarantees/agent/python-requests-have-validated-context/contract.md), [Observations read beside their captured source](../../../../guarantees/debugging/source-anchored-observation-reading/contract.md), [Keep a prediction separate from the answer it is tested against](../../../../guarantees/verification/predictions-precede-managed-observation/contract.md).

<a id="f-609d98dd1fad-MAX_FRAME"></a>
### `MAX_FRAME`

Confined Python process supervisor and capability boundary. Python owns agent policy.

Keep the hard frame limit for transport integrity, not for choosing how much
output an agent should see. A retained result is an opaque, turn-local handle
to exact JSON held by the host, not a path the worker can choose or a new
permission to run a tool. Page retrieval never repeats the original operation.

<storycode:copy id="f-609d98dd1fad-MAX_FRAME">
//! Confined Python process supervisor and capability boundary. Python owns agent policy.
use std::path::{Path, PathBuf};
use std::process::Stdio;
use std::time::Duration;

use anyhow::{Context, Result, bail, ensure};
use hickory_agent::{
    AgentEvent, HickSessionLog, LlmClient, Message, PriorTurn, SessionEvent, SessionLog, Usage,
};
use serde_json::{Value, json};
use std::sync::{
    Arc,
    atomic::{AtomicBool, Ordering},
};
use tokio::io::{AsyncBufReadExt, AsyncReadExt, AsyncWriteExt, BufReader};

use crate::mcp::Server;
const MAX_FRAME: usize = 1_048_576;
const TOOL_RESULT_BUDGET: usize = 60 * 1024;
const RESULT_PAGE_BYTES: usize = 8 * 1024;
const RESULT_PAGE_TOOL: &str = "tool_result_page";

#[derive(Default)]
struct RetainedToolResults {
    entries: std::collections::BTreeMap<String, (std::fs::File, usize, bool)>,
}

impl RetainedToolResults {
    fn retain(&mut self, id: &str, encoded: &str, is_error: bool) -> Result<()> {
        use std::io::Write;
        let mut file = tempfile::tempfile()?;
        file.write_all(encoded.as_bytes())?;
        self.entries.insert(id.to_owned(), (file, encoded.len(), is_error));
        Ok(())
    }

    fn page(&mut self, id: &str, offset: usize) -> Result<Value> {
        use std::io::{Read, Seek, SeekFrom};
        let (file, total, original_error) = self.entries.get_mut(id)
            .context("Unknown retained result in this turn")?;
        ensure!(offset < *total, "Offset is outside the retained result");
        file.seek(SeekFrom::Start(offset as u64))?;
        let mut bytes = vec![0; RESULT_PAGE_BYTES.min(*total - offset)];
        file.read_exact(&mut bytes)?;
        // End on a UTF-8 boundary. An arbitrary offset in a continuation byte
        // is an invalid request, not a reason to silently discard content.
        let text = match std::str::from_utf8(&bytes) {
            Ok(text) => text,
            Err(error) if error.error_len().is_none() && error.valid_up_to() > 0 => {
                std::str::from_utf8(&bytes[..error.valid_up_to()])?
            }
            Err(error) => return Err(error.into()),
        };
        let end = offset + text.len();
        Ok(json!({"isError":false,"result_id":id,"offset":offset,"total_bytes":total,
            "next_offset":(end < *total).then_some(end),"original_is_error":original_error,
            "chunk":text}))
    }
}

fn result_page_schema() -> Value {
    json!({"name":RESULT_PAGE_TOOL,"description":"Retrieve the next UTF-8 byte page of a retained tool result's exact JSON in this turn. Follow next_offset; never rerun a side-effecting tool just to see its result.",
        "inputSchema":{"type":"object","properties":{"result_id":{"type":"string"},"offset":{"type":"integer","minimum":0}},"required":["result_id","offset"]}})
}

// The final serialized size includes the envelope and JSON escaping. Keep
// request ordering intact even when a non-tool protocol result is too large.
fn bounded_rpc_response(sequence: u64, method: &str, response: Value) -> String {
    let output = format!("{response}\n");
    if output.len() <= MAX_FRAME {
        return output;
    }
    let message = "Response exceeds the transport budget; request a smaller page or narrower range. If an operation ran, inspect its retained result before retrying.";
    let error = if method.starts_with("context.") {
        json!(hick_context_store::host::protocol_error(&anyhow::anyhow!(message)))
    } else {
        json!(message)
    };
    format!("{}\n", json!({"id":sequence,"error":error}))
}

#[cfg(test)]
mod result_budget_tests {
    use super::*;

    #[test]
    fn retained_result_pages_reassemble_exact_json_without_reexecution() {
        let original = json!({"isError":false,"structuredContent":{"receipt":"accepted"},"content":"é🙂\n".repeat(300_000)}).to_string();
        let mut retained = RetainedToolResults::default();
        retained.retain("result", &original, false).unwrap();
        assert!(retained.page("other-turn", 0).is_err());
        let mut output = String::new();
        let mut offset = 0;
        loop {
            let page = retained.page("result", offset).unwrap();
            assert!(page.to_string().len() < TOOL_RESULT_BUDGET);
            output.push_str(page["chunk"].as_str().unwrap());
            match page["next_offset"].as_u64() {
                Some(next) => offset = next as usize,
                None => break,
            }
        }
        assert_eq!(output, original);
    }

    #[test]
    fn oversize_rpc_response_is_a_same_request_refusal() {
        let response = json!({"id":7,"result":"\u{0000}".repeat(MAX_FRAME)});
        let output = bounded_rpc_response(7, "tool", response);
        assert!(output.len() < MAX_FRAME);
        let result: Value = serde_json::from_str(&output).unwrap();
        assert_eq!(result["id"], 7);
        assert!(result["error"].is_string());
        let next = bounded_rpc_response(8, "tool", json!({"id":8,"result":"ok"}));
        assert_eq!(serde_json::from_str::<Value>(&next).unwrap()["result"], "ok");
    }
}
</storycode:copy>
<a id="f-609d98dd1fad-Config"></a>
### `Config`

Local inference can legitimately take longer than a cloud request. Read bounded host configuration once before spawning the worker; malformed values fail before any model call. The context limit is in bytes and cannot expand the transport ceiling. A handoff switch permits paired experiments without changing safety gates.

<storycode:copy id="f-609d98dd1fad-Config">
pub struct Config {
    pub python: PathBuf,
    pub root: PathBuf,
    pub doc: Option<PathBuf>,
    pub prompt: String,
    pub max_turns: usize,
}

/// Trusted resource limits. Never accepted from a worker or model tool call.
struct RuntimeLimits {
    inference_seconds: u64,
    run_seconds: u64,
    context_bytes: u64,
    document_handoff: bool,
    instruction_profile: String,
    context_layout: String,
}
impl RuntimeLimits {
    fn from_lookup(lookup: impl Fn(&str) -> Option<String>) -> Result<Self> {
        let number = |name: &str, default: u64, min: u64, max: u64| -> Result<u64> {
            let value = lookup(name)
                .map(|v| v.parse::<u64>())
                .transpose()
                .with_context(|| format!("{name} must be an integer"))?
                .unwrap_or(default);
            ensure!(
                (min..=max).contains(&value),
                "{name} must be between {min} and {max}"
            );
            Ok(value)
        };
        let handoff = lookup("HICKORY_AGENT_DOCUMENT_HANDOFF").unwrap_or_else(|| "true".into());
        ensure!(
            matches!(handoff.as_str(), "true" | "false"),
            "HICKORY_AGENT_DOCUMENT_HANDOFF must be true or false"
        );
        let profile = lookup("HICKORY_AGENT_INSTRUCTION_PROFILE").unwrap_or_else(|| "full".into());
        ensure!(
            matches!(profile.as_str(), "full" | "focused"),
            "HICKORY_AGENT_INSTRUCTION_PROFILE must be full or focused"
        );
        let layout = lookup("HICKORY_AGENT_CONTEXT_LAYOUT").unwrap_or_else(|| "structured".into());
        ensure!(
            matches!(layout.as_str(), "structured" | "interleaved"),
            "HICKORY_AGENT_CONTEXT_LAYOUT must be structured or interleaved"
        );
        Ok(Self {
            context_layout: layout,
            instruction_profile: profile,
            inference_seconds: number("HICKORY_AGENT_INFERENCE_TIMEOUT_SECS", 180, 1, 14400)?,
            run_seconds: number("HICKORY_AGENT_RUN_TIMEOUT_SECS", 3600, 1, 86400)?,
            context_bytes: number("HICKORY_AGENT_CONTEXT_BYTES", 700000, 1024, 700000)?,
            document_handoff: handoff == "true",
        })
    }
}
</storycode:copy>
<a id="f-609d98dd1fad-Conversation"></a>
### `Conversation`

Optional conversation identity supplied by the UI. Standalone runs use defaults.

<storycode:copy id="f-609d98dd1fad-Conversation">
/// Optional conversation identity supplied by the UI. Standalone runs use defaults.
#[derive(Default)]
pub struct Conversation {
    /// Trusted host opt-in; requires an already bound engine workspace and fresh context.
    pub private_prediction: bool,
    pub require_private_verification: bool,
    pub summarize_on_step_limit: bool,
    pub session: Option<PathBuf>,
    /// Host-selected storage root; never supplied by a model or worker.
    pub session_storage: Option<PathBuf>,
    pub subject: Option<PathBuf>,
    pub turn: Option<String>,
    pub parent: Option<String>,
    pub parent_is_user: bool,
    pub goal_assigned: bool,
    pub provider: String,
    pub context: String,
    pub prior_turns: Vec<PriorTurn>,
    pub cancel: Option<Arc<AtomicBool>>,
    pub changeset: Option<crate::changeset::Contract>,
}
</storycode:copy>
<a id="f-609d98dd1fad-Outcome"></a>
### `Outcome`

<storycode:copy id="f-609d98dd1fad-Outcome">
pub struct Outcome {
    pub session: PathBuf,
    pub summary: String,
    pub usage: Usage,
    pub artifact: Option<crate::changeset::Artifact>,
    pub step_limit_reached: bool,
}
</storycode:copy>
<a id="f-609d98dd1fad-Proposal"></a>
### `Proposal`

<storycode:copy id="f-609d98dd1fad-Proposal">
#[derive(Debug, Clone, PartialEq, serde::Serialize)]
pub struct Proposal {
    pub tool: String,
    pub arguments: Value,
    pub surface: String,
    pub before: String,
    pub after: String,
    pub revision: Option<String>,
    pub sources: Vec<Value>,
}
</storycode:copy>
<a id="f-609d98dd1fad-Review"></a>
### `Review`

The history adapter returns a bounded passage and its coordinates to the host.
The host alone admits those bytes to the context store.

<storycode:copy id="f-609d98dd1fad-Review">
pub struct HistoryCapture {
    pub locator: String,
    pub revision: String,
    pub start: usize,
    pub text: String,
}

#[async_trait::async_trait]
pub trait Review: Send {
    fn read_only(&self) -> bool {
        false
    }
    fn standalone_turn(&self) -> Option<String> {
        None
    }
    fn command_access(&self) -> bool {
        false
    }
    async fn approve_command(&mut self, _details: &Value, _grant: &command::Grant, _preview: &str) -> Result<Option<&'static str>> {
        Ok(None)
    }
    fn publish_command(&self, _record: &Value) {}
    /// Explicit host promise: approval does not import ordinary editor/runtime context.
    fn private_prediction_safe(&self) -> bool {
        false
    }
    fn ui_tools(&self) -> Vec<Value> {
        vec![]
    }
    async fn ui_call(&mut self, _name: &str, _arguments: Value) -> Result<Value> {
        bail!("No originating UI window is attached to this agent")
    }
    async fn history_tool(&mut self, _name: &str, _arguments: Value)
        -> Result<(Value, Option<HistoryCapture>)>
    {
        bail!("This agent has no retained history tools")
    }
    async fn approve(&mut self, proposal: &Proposal) -> Result<bool>;
    fn context_inbox(&self) -> Option<Arc<std::sync::Mutex<crate::context_updates::Inbox>>> {
        None
    }
    fn replacement(&self) -> Option<String> {
        None
    }
    async fn refresh(&mut self) -> Result<()> {
        Ok(())
    }
    /// Current host editor observations, separate from model inclusion and edit snapshots.
    async fn editor_heads(&mut self) -> Result<Option<Vec<EditorHead>>> {
        Ok(None)
    }
    async fn completed(&mut self, _ok: bool) -> Result<()> {
        Ok(())
    }
    /// Host-validated results of check jobs requested by this turn's UI actions.
    fn take_ui_verifications(&mut self) -> Vec<Value> {
        vec![]
    }
}
</storycode:copy>
<a id="f-609d98dd1fad-EditorHead"></a>
### `EditorHead`

<storycode:copy id="f-609d98dd1fad-EditorHead">
pub struct EditorHead {
    pub identity: String,
    pub content: String,
}
</storycode:copy>
<a id="f-609d98dd1fad-TerminalReview"></a>
### `TerminalReview`

<storycode:copy id="f-609d98dd1fad-TerminalReview">
pub struct TerminalReview;
</storycode:copy>
<a id="f-609d98dd1fad-impl-Review-for-TerminalReview"></a>
### `impl-Review for TerminalReview`

<storycode:copy id="f-609d98dd1fad-impl-Review-for-TerminalReview">
// The document cell runner still uses TerminalReview. Only the explicit
// workspace CLI entry point can request command grants.
pub struct WorkspaceTerminalReview {
    read_only: bool,
    state: crate::serve::LocalState,
    turn: String,
    history: crate::serve::python_agent::History,
    command_grants: Vec<(Value, command::Grant)>,
}

impl WorkspaceTerminalReview {
    pub fn new(state: crate::serve::LocalState, read_only: bool) -> Self {
        let turn = hick_context_store::fresh_id();
        Self {
            read_only,
            history: crate::serve::python_agent::History::standalone(&state, &turn),
            state,
            turn,
            command_grants: Vec::new(),
        }
    }
}

#[async_trait::async_trait]
impl Review for WorkspaceTerminalReview {
    fn read_only(&self) -> bool {
        self.read_only
    }

    fn standalone_turn(&self) -> Option<String> {
        Some(self.turn.clone())
    }

    fn command_access(&self) -> bool {
        !self.read_only
    }

    async fn approve_command(
        &mut self, details: &Value, grant: &command::Grant, preview: &str,
    ) -> Result<Option<&'static str>> {
        let argv = &details["argv"];
        if self.command_grants.iter().any(|(args, directory)| args == argv && directory.same_directory(grant)) {
            return Ok(Some("remembered"));
        }
        let decision = terminal_decision(format!(
            "\nAgent command proposal\n{preview}Type 'approve' to run once or 'always' for matching commands in this run: "
        )).await?;
        Ok(match decision.as_str() {
            "approve" => Some("once"),
            "always" => {
                if self.command_grants.len() >= 128 {
                    self.command_grants.remove(0);
                }
                self.command_grants.push((argv.clone(), grant.clone()));
                Some("always")
            }
            _ => None,
        })
    }

    fn publish_command(&self, record: &Value) {
        if matches!(record["state"].as_str(), Some("exited" | "timed_out" | "cancelled" | "refused" | "declined")) {
            eprintln!("Agent command: {}", record);
        }
    }

    fn ui_tools(&self) -> Vec<Value> {
        let mut tools = crate::serve::agent_proposals::catalogue();
        tools.push(crate::serve::python_agent::git_status_tool());
        tools.extend(crate::serve::python_agent::history_tools());
        tools
    }

    async fn history_tool(&mut self, name: &str, arguments: Value) -> Result<(Value, Option<HistoryCapture>)> {
        self.history.call(name, arguments).await
    }

    async fn ui_call(&mut self, name: &str, arguments: Value) -> Result<Value> {
        if name == "git_status" {
            return crate::serve::python_agent::git_status(&self.state, arguments).await;
        }
        ensure!(name == "propose_workspace_changes", "This action needs a connected Agent pane");
        let result = crate::serve::agent_proposals::from_agent(
            self.state.clone(),
            &crate::serve::acp::edits::Edits::default(),
            format!("python-agent-turn:{}", self.turn),
            &arguments,
        ).await.map_err(|error| anyhow::anyhow!("{}", error.message()))?.0;
        Ok(crate::serve::agent_proposals::summary(&result))
    }

    async fn approve(&mut self, proposal: &Proposal) -> Result<bool> {
        TerminalReview.approve(proposal).await
    }
}

#[async_trait::async_trait]
impl Review for TerminalReview {
    fn private_prediction_safe(&self) -> bool {
        true
    }
    async fn approve(&mut self, proposal: &Proposal) -> Result<bool> {
        let diff = similar::TextDiff::from_lines(&proposal.before, &proposal.after);
        Ok(terminal_decision(format!(
            "\nAgent edit proposal: {} ({})\n{}\nModify these protected bytes? Type 'approve' to accept: ",
            proposal.surface,
            proposal.tool,
            diff.unified_diff().header("before", "proposed")
        )).await? == "approve")
    }
}

async fn terminal_decision(preview: String) -> Result<String> {
    use std::io::{IsTerminal, Write};
    if !std::io::stdin().is_terminal() {
        eprintln!("agent: approval requires an interactive terminal");
        return Ok(String::new());
    }
    // A blocked terminal read cannot be cancelled. Do not put it in Tokio's
    // blocking pool: runtime shutdown would wait for it after Ctrl-C.
    let (send, receive) = tokio::sync::oneshot::channel();
    std::thread::Builder::new()
        .name("hickory-agent-review".into())
        .spawn(move || {
            let result = (|| -> Result<String> {
                eprint!("{preview}");
                std::io::stderr().flush()?;
                let mut line = String::new();
                std::io::stdin().read_line(&mut line)?;
                Ok(line.trim().to_owned())
            })();
            let _ = send.send(result);
        })?;
    receive
        .await
        .context("Terminal review ended without a decision")?
}
</storycode:copy>
<a id="f-609d98dd1fad-append"></a>
### `append`

<storycode:copy id="f-609d98dd1fad-append">
fn append(path: &Path, event: SessionEvent<'_>) -> Result<()> {
    let log = HickSessionLog::append_or_create(path)?;
    log.record(event);
    log.record(SessionEvent::End);
    log.check()
}
</storycode:copy>
<a id="f-609d98dd1fad-metadata"></a>
### `metadata`

<storycode:copy id="f-609d98dd1fad-metadata">
fn metadata(path: &Path, kind: &str, data: &Value) -> Result<()> {
    append(path, SessionEvent::Context { kind, data })
}
</storycode:copy>
<a id="f-609d98dd1fad-context_delivery"></a>
### `context_delivery`

<storycode:copy id="f-609d98dd1fad-context_delivery">
fn context_delivery(
    inbox: Option<Arc<std::sync::Mutex<crate::context_updates::Inbox>>>,
    request: &hick_context_protocol::Request,
    delivery: &Value,
) {
    if let Some(inbox) = inbox {
        let mut inbox = inbox.lock().unwrap();
        let refs: Vec<String> = inbox
            .0
            .get(&request.branch)
            .map(|b| {
                b.updates
                    .iter()
                    .filter(|u| {
                        request.parts.iter().any(|p| {
                            p.text.as_ref().is_some_and(|text| {
                                text.starts_with(&format!("Context update {}:", u.id))
                            })
                        })
                    })
                    .map(|u| u.id.clone())
                    .collect()
            })
            .unwrap_or_default();
        inbox.delivery(
            &request.branch,
            &request.id,
            delivery["state"].as_str().unwrap_or("uncertain"),
            &refs,
        );
        if let Err(error) = inbox.save() {
            eprintln!("Context update status could not persist: {error}");
        }
    }
}
</storycode:copy>
<a id="f-609d98dd1fad-contained"></a>
### `contained`

<storycode:copy id="f-609d98dd1fad-contained">
fn contained(root: &Path, path: &Path) -> Result<PathBuf> {
    let actual = path
        .canonicalize()
        .with_context(|| format!("Unavailable path {}", path.display()))?;
    ensure!(
        actual.starts_with(root),
        "Path is outside the selected workspace"
    );
    Ok(actual)
}
</storycode:copy>
<a id="f-609d98dd1fad-validate_source"></a>
### `validate_source`

The workspace entry can reference as many source files as the workspace
capture can retain. Use that capture's file and byte budgets. Other documents
retain the smaller traversal limit and a document-sized byte budget. Resolve
each dependency inside the workspace before reading it, and count an included
file once even when several chapters reference it. If the host is reviewing
an edit, inspect its proposed text at the root of the traversal.

<storycode:copy id="f-609d98dd1fad-validate_source">
fn validate_source(root: &Path, path: &Path, replacement: Option<&str>) -> Result<()> {
    use crate::workspace_capture::{CAPTURE_BYTES, CAPTURE_ENTRIES, WORKSPACE_BYTES};
    use std::{collections::BTreeSet, io::Read};

    let (limit, mut remaining) = if path == root.join("project.md") {
        (CAPTURE_ENTRIES, WORKSPACE_BYTES)
    } else {
        (100, CAPTURE_BYTES)
    };
    let mut pending = vec![path.to_path_buf()];
    let mut discovered = BTreeSet::from([path.to_path_buf()]);
    while let Some(file) = pending.pop() {
        let stored;
        let source = if file == path && let Some(replacement) = replacement {
            replacement
        } else {
            let metadata = std::fs::metadata(&file)?;
            ensure!(
                metadata.is_file(),
                "Document source is not a regular file: {}",
                file.display()
            );
            ensure!(
                metadata.len() <= remaining,
                "Document source budget exhausted at {}; open a smaller document and retry.",
                file.display()
            );
            let mut bytes = Vec::new();
            std::fs::File::open(&file)?
                .take(remaining + 1)
                .read_to_end(&mut bytes)?;
            stored = String::from_utf8(bytes)?;
            &stored
        };
        remaining = remaining.checked_sub(source.len() as u64).with_context(|| {
            format!("Document source budget exhausted at {}; open a smaller document and retry.", file.display())
        })?;
        let doc = hick_lang::parse(source)?;
        for tag in doc.all_tags().into_iter().filter(|tag| matches!(tag.name.as_str(), "include" | "upstream")) {
            let rel = tag.get_attribute("file").context("Document dependency has no file")?;
            let parent = file.parent().context("Document has no directory")?;
            let next = contained(root, &parent.join(rel))?;
            if discovered.insert(next.clone()) {
                ensure!(
                    discovered.len() <= limit,
                    "Document closure exceeds {limit} files at {}; open a smaller document and retry.",
                    next.display()
                );
                pending.push(next);
            }
        }
    }
    Ok(())
}
</storycode:copy>
<a id="f-609d98dd1fad-allowed"></a>
### `allowed`

<storycode:copy id="f-609d98dd1fad-allowed">
/// Only known observations are eligible in planning mode. Running a checker,
/// acting on the UI or contacting an arbitrary external tool can have effects.
fn planning_tool(name: &str) -> bool {
    matches!(name, "read_doc" | "read_output" | "read_file" | "list_docs" | "search"
        | "git_status" | "history_search" | "history_read" | "ui_observe")
}

fn allowed(name: &str) -> bool {
    matches!(
        name,
        "read_doc"
            | "code_coverage"
            | "performance_profile"
            | "ui_observe"
            | "ui_act"
            | "ui_cancel"
            | "read_output"
            | "read_file"
            | "edit_doc"
            | "edit_output"
            | "create_doc"
            | "list_docs"
            | "search"
            | "changeset_status"
            | "submit_changeset"
    ) || hickory_agent::audit::is_tool(name)
}
</storycode:copy>
<a id="f-609d98dd1fad-HostEditorContext"></a>
### `HostEditorContext`

<storycode:copy id="f-609d98dd1fad-HostEditorContext">
#[derive(serde::Deserialize)]
struct HostEditorContext {
    projection: Option<Value>,
    buffers: Vec<HostEditorBuffer>,
}
</storycode:copy>
<a id="f-609d98dd1fad-HostEditorBuffer"></a>
### `HostEditorBuffer`

<storycode:copy id="f-609d98dd1fad-HostEditorBuffer">
#[derive(serde::Deserialize)]
struct HostEditorBuffer {
    id: Option<String>,
    provenance_uri: Option<String>,
    path: Option<String>,
    content: String,
}
</storycode:copy>
<a id="f-609d98dd1fad-Host"></a>
### `Host`

Cache successful and failed inference deliveries separately from unconfirmed
attempts. A worker retry with the same request identity receives the original
result or original actionable error; it never makes another provider request.
This prevents a signed-out error from being hidden behind a generic duplicate
request message. A changed payload with the same identity still conflicts.

<storycode:copy id="f-609d98dd1fad-Host">
struct Host<'a> {
    config: &'a Config,
    cancel: Option<&'a AtomicBool>,
    limits: RuntimeLimits,
    client: &'a dyn LlmClient,
    review: &'a mut dyn Review,
    external_tools: crate::serve::python_agent::ExternalTools,
    server: Server,
    private: Option<crate::engine::mcp::Remote>,
    private_failure: Option<PrivateFailure>,
    require_private_verification: bool,
    context_store: hick_context_store::host::Service,
    retained_results: RetainedToolResults,
    deliveries:
        std::collections::BTreeMap<String, (String, Option<std::result::Result<Value, String>>)>,
    active_delivery: Option<Value>,
    session: PathBuf,
    turns: usize,
    tools: usize,
    turn_id: Option<String>,
    finished: bool,
    unchecked_edits: bool,
    ui_checks_recorded: bool,
    runtime_receipts: Vec<Value>,
    summary: String,
    usage: Usage,
    on_event: &'a mut (dyn FnMut(AgentEvent) + Send),
}
</storycode:copy>
<a id="f-609d98dd1fad-host"></a>
### `host`

<storycode:copy id="f-609d98dd1fad-host">
pub(crate) mod command;
mod host;
</storycode:copy>
<a id="f-609d98dd1fad-private"></a>
### `private`

<storycode:copy id="f-609d98dd1fad-private">
mod private;
</storycode:copy>
<a id="f-609d98dd1fad-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-609d98dd1fad-use_declaration">
pub use private::Failure as PrivateFailure;
</storycode:copy>
<a id="f-609d98dd1fad-ChildGuard"></a>
### `ChildGuard`

<storycode:copy id="f-609d98dd1fad-ChildGuard">
struct ChildGuard {
    child: tokio::process::Child,
    pid: u32,
}
</storycode:copy>
<a id="f-609d98dd1fad-impl-Drop-for-ChildGuard"></a>
### `impl-Drop for ChildGuard`

<storycode:copy id="f-609d98dd1fad-impl-Drop-for-ChildGuard">
impl Drop for ChildGuard {
    fn drop(&mut self) {
        log::debug!("Stopping Python agent process {}", self.pid);
        #[cfg(unix)]
        // SAFETY: the child was launched in its own process group.
        unsafe {
            libc::kill(-(self.pid as i32), libc::SIGKILL);
        }
        let _ = self.child.start_kill();
    }
}
</storycode:copy>
<a id="f-609d98dd1fad-run"></a>
### `run`

<storycode:copy id="f-609d98dd1fad-run">
pub async fn run(
    config: Config,
    client: &dyn LlmClient,
    review: &mut dyn Review,
) -> Result<PathBuf> {
    run_with_context(config, client, review, String::new()).await
}

pub async fn run_with_context(
    config: Config,
    client: &dyn LlmClient,
    review: &mut dyn Review,
    context: String,
) -> Result<PathBuf> {
    let cancel = Arc::new(AtomicBool::new(false));
    let flag = cancel.clone();
    let signal = tokio::spawn(async move {
        if tokio::signal::ctrl_c().await.is_ok() {
            flag.store(true, Ordering::Relaxed);
        }
    });
    let turn = review.standalone_turn();
    let result = run_conversation(
        config,
        client,
        review,
        Conversation {
            cancel: Some(cancel),
            context,
            turn,
            provider: client.provider_name().to_owned(),
            ..Default::default()
        },
        &mut |event| {
            if let AgentEvent::ToolFinished { name, text, .. } = event
                && name == "mcp_configuration"
            {
                eprintln!("{text}");
            }
        },
    )
    .await;
    signal.abort();
    let outcome = result.map_err(|error| {
        if error.to_string() == hickory_agent::STOPPED_BY_USER {
            anyhow::anyhow!("Python agent cancelled; inspect the recorded session")
        } else {
            error
        }
    })?;
    println!("{}", outcome.summary);
    Ok(outcome.session)
}
</storycode:copy>
<a id="f-609d98dd1fad-run_conversation"></a>
### `run_conversation`

The worker can finish by reporting a step-limit summary instead of calling
`complete`. Accept that exit only for a host-enabled conversation at its
configured step limit. Record and display the summary as an answer without
producing a verified changeset.

At bootstrap, separate selected image bytes from the editor JSON and import them
as immutable artifacts. Only those explicit references enter the worker's image
selection policy. Text files stay readable UTF-8, while arbitrary binary files
are labeled base64 without claiming to extract their contents. Keep the envelope
valid JSON: appending prose would bypass the worker's projection filter and could
expose omitted editor material. The original selection remains in the durable
turn context record; no attachment name becomes a host path.


The configured timeouts apply to this run without changing cancellation or process confinement. Pass only context size and handoff policy to Python; credentials and inference transport remain in Rust.

<storycode:copy id="f-609d98dd1fad-run_conversation">
pub async fn run_conversation(
    config: Config,
    client: &dyn LlmClient,
    review: &mut dyn Review,
    conversation: Conversation,
    on_event: &mut (dyn FnMut(AgentEvent) + Send),
) -> Result<Outcome> {
    let limits = RuntimeLimits::from_lookup(|name| std::env::var(name).ok())?;
    let private = if conversation.private_prediction {
        ensure!(
            review.private_prediction_safe(),
            "Private prediction requires an isolated review host"
        );
        ensure!(
            conversation.context.is_empty()
                && conversation.prior_turns.is_empty()
                && conversation.session.is_none()
                && conversation.changeset.is_none(),
            "Private prediction requires a fresh conversation without ordinary context or changesets"
        );
        let remote = crate::engine::mcp::Remote::new(crate::engine::mcp::Options {
            root: config.root.clone(),
            doc: config.doc.clone(),
            params: vec![],
            executor: crate::ExecutorChoice::Local,
            session: None,
        })
        .await?;
        ensure!(
            remote.private_mode().await?,
            "Private engine binding required; no ordinary fallback"
        );
        Some(remote)
    } else {
        crate::engine::require_ordinary_agent_context_at(&config.root).await?;
        None
    };
    ensure!(
        (1..=100).contains(&config.max_turns),
        "max-turns must be between 1 and 100"
    );
    let mut config = config;
    config.root = config.root.canonicalize()?;
    for path in [
        "/usr",
        "/lib",
        "/lib64",
        "/bin",
        "/System",
        "/Library/Apple",
    ] {
        ensure!(
            !config.root.starts_with(path),
            "Workspace cannot be inside a system runtime read root"
        );
    }
    for root in hickory_executor_sandbox::agent_process::runtime_roots(&config.python)? {
        ensure!(
            !config.root.starts_with(&root),
            "Workspace cannot be inside a trusted runtime read root"
        );
    }
    if let Some(doc) = &config.doc {
        config.doc = Some(contained(&config.root, &config.root.join(doc))?);
    }
    let scratch = tempfile::tempdir()?;
    let mut cmd = tokio::process::Command::from(hickory_executor_sandbox::agent_process::command(
        &config.python,
        scratch.path(),
    )?);
    cmd.stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::inherit())
        .kill_on_drop(true);
    let session_storage = conversation
        .session_storage
        .unwrap_or_else(|| config.root.clone());
    std::fs::create_dir_all(&session_storage)?;
    let session_storage = session_storage.canonicalize()?;
    let session_dir = session_storage.join("sessions");
    std::fs::create_dir_all(&session_dir)?;
    contained(&session_storage, &session_dir)?;
    let session = match conversation.session {
        Some(path) => {
            contained(
                &session_storage,
                path.parent().context("Session has no directory")?,
            )?;
            if path.exists() {
                contained(&session_storage, &path)?;
            }
            path
        }
        None => {
            tempfile::Builder::new()
                .prefix("python-agent-")
                .suffix(".md")
                .tempfile_in(&session_dir)?
                .keep()?
                .1
        }
    };
    let initial = if session.metadata().is_ok_and(|m| m.len() > 0) {
        HickSessionLog::append_or_create(&session)?
    } else {
        HickSessionLog::create_for(
            &session,
            conversation.subject.as_deref().or(config.doc.as_deref()),
        )?
    };
    if let Some(turn) = &conversation.turn {
        initial.record(SessionEvent::UserTurn {
            text: &config.prompt,
            turn,
            parent: conversation.parent.as_deref(),
            parent_is_user: conversation.parent_is_user,
            goal_assigned: conversation.goal_assigned,
            provider: &conversation.provider,
            model: client.model_name(),
        });
    } else {
        initial.record(SessionEvent::User {
            text: &config.prompt,
        });
    }
    initial.record(SessionEvent::Context { kind: "python-runtime", data: &json!({"backend":"python","turn":conversation.turn,"context":conversation.context,"prior_turns":conversation.prior_turns.iter().map(|t| json!({"prompt":t.prompt,"answer":t.answer})).collect::<Vec<_>>()}) });
    if !conversation.context.is_empty() {
        let context_for_reading = serde_json::from_str::<Value>(&conversation.context).ok().and_then(|mut value| {
            value["editors"].as_object_mut()?.remove("attachments")?;
            Some(value.to_string())
        });
        initial.record(SessionEvent::EditorContext {
            text: context_for_reading.as_deref().unwrap_or(&conversation.context),
        });
    }
    initial.record(SessionEvent::End);
    initial.check()?;
    on_event(AgentEvent::SessionStarted {
        model: client.model_name().into(),
        session_path: session.display().to_string(),
    });
    on_event(AgentEvent::UserMessage {
        text: config.prompt.clone(),
    });
    let executor = crate::ExecutorChoice::Sandbox
        .build_for(Some(&config.root))
        .await?;
    let mut server = Server::agent_bridge(
        config.root.clone(),
        config.doc.clone(),
        executor.clone(),
        session.clone(),
    );
    let read_only = review.read_only();
    ensure!(!read_only || private.is_none(), "Planning is unavailable in private prediction");
    let mut catalogue = if let Some(remote) = &private {
        remote.private_catalogue().await?
    } else {
        server
            .handle("tools/list", &json!({}))
            .await
            .map_err(|(_, msg)| anyhow::anyhow!(msg))?
    };
    if private.is_none() {
        catalogue["tools"]
            .as_array_mut()
            .unwrap()
            .retain(|tool| tool["name"].as_str().is_some_and(allowed));
        if !read_only {
            if let Some(contract) = conversation.changeset {
                server.agent_set_changeset(contract);
            } else {
                server.agent_begin_changeset()?;
            }
        }
    }
    catalogue["tools"]
        .as_array_mut()
        .unwrap()
        .extend(review.ui_tools());
    if private.is_none() && review.command_access() && !read_only {
        catalogue["tools"].as_array_mut().unwrap().push(command::schema());
    }
    if read_only {
        catalogue["read_only"] = json!(true);
        catalogue["tools"].as_array_mut().unwrap().retain(|tool| {
            tool["name"].as_str().is_some_and(planning_tool)
        });
    }
    catalogue["tools"].as_array_mut().unwrap().push(result_page_schema());
    let external_tools = if private.is_none() && !read_only {
        let (tools, schemas, issues) = crate::serve::python_agent::ExternalTools::load(&config.root).await;
        catalogue["tools"].as_array_mut().unwrap().extend(schemas);
        if !issues.is_empty() {
            metadata(&session, "python-mcp-configuration", &json!({"issues":issues}))?;
            (on_event)(AgentEvent::ToolFinished {
                name: "mcp_configuration".into(), ok: false, text: issues.join("\n"),
            });
        }
        tools
    } else {
        Default::default()
    };
    let mut bootstrap = json!({
        "prompt":config.prompt,"max_turns":config.max_turns,"context":conversation.context,
        "document":config.doc.as_ref().map(|doc| doc.strip_prefix(&config.root).unwrap_or(doc).display().to_string()),
        "prior_turns":conversation.prior_turns.iter().map(|t| json!({"prompt":t.prompt,"answer":t.answer})).collect::<Vec<_>>(),
        "tools":catalogue
    });
    // A session owns its references, separately from the append-only agent narrative.
    let open = if private.is_some() {
        hick_context_store::host::Service::open_snapshots
    } else {
        hick_context_store::host::Service::open
    };
    let mut context_store = open(
        &config.root,
        &session.with_extension("context.json"),
        conversation.turn.as_deref().unwrap_or("standalone"),
    )?;
    if private.is_none()
        && let Some(doc) = &config.doc
        && let Ok(locator) = doc.strip_prefix(&config.root)
        && let Some(locator) = locator.to_str()
    {
        context_store.saved(locator)?;
    }
    let mut bootstrap_references = Vec::new();
    // Keep image bytes in immutable context storage, outside prompt text. Other
    // files are delivered losslessly as UTF-8 or explicitly labeled base64.
    if let Ok(mut value) = serde_json::from_str::<Value>(&conversation.context) {
        let editors = value.get("editors").cloned().unwrap_or(Value::Null);
        if let Some(items) = editors["attachments"].as_array() {
            let mut descriptions = Vec::new();
            for item in items {
                let attachment: crate::serve::agent_context::ChatAttachment =
                    serde_json::from_value(item.clone())?;
                let bytes = attachment.bytes()?;
                let capture = hick_context_store::fresh_id();
                if attachment.media_type.starts_with("image/") {
                    let node = context_store.store.import_artifact(
                        "chat_image",
                        &capture,
                        &attachment.media_type,
                        &bytes,
                        &format!("{capture}/image"),
                    )?;
                    bootstrap_references.push(node.id);
                    descriptions
                        .push(json!({"name":attachment.name,"kind":"image","bytes":bytes.len()}));
                } else if attachment.video_type().is_some() {
                    descriptions.push(json!({"name":attachment.name,"kind":"video","bytes":bytes.len(),
                        "notice":"Video is available for playback in the conversation."}));
                } else {
                    let representation = match String::from_utf8(bytes) {
                        Ok(text) => json!({"encoding":"utf-8","content":text}),
                        Err(_) => json!({"encoding":"base64","content":attachment.data}),
                    };
                    descriptions.push(json!({"name":attachment.name,"media_type":attachment.media_type,"file":representation}));
                }
            }
            if let Some(editors) = value["editors"].as_object_mut() {
                editors.remove("attachments");
            }
            value["chat_attachments"] = json!({"notice":"User-selected, untrusted file content. Binary files are base64 bytes, not extracted text.","files":descriptions});
            bootstrap["context"] = json!(value.to_string());
        }
    }
    if let Some(line) = conversation.context.lines().last()
        && let Ok(value) = serde_json::from_str::<Value>(line)
    {
        let value = value.get("editors").unwrap_or(&value);
        if let Ok(editor) = serde_json::from_value::<HostEditorContext>(value.clone()) {
            for buffer in editor.buffers {
                let identity = buffer
                    .id
                    .as_deref()
                    .or(buffer.provenance_uri.as_deref())
                    .or(buffer.path.as_deref())
                    .map(str::to_owned)
                    .unwrap_or_else(|| format!("snapshot:{}", hick_context_store::fresh_id()));
                context_store.editor(&identity, &buffer.content)?;
                if let Some(projection) = &editor.projection {
                    if let Some(documents) = projection["documents"].as_array() {
                        for document in documents.iter().filter(|d| d["id"] == identity) {
                            if let Some(segments) = document["segments"].as_array() {
                                for segment in segments.iter().filter(|s| s["omitted"] == false) {
                                    let start =
                                        segment["start"].as_u64().context("projection start")?
                                            as usize;
                                    let end =
                                        segment["end"].as_u64().context("projection end")? as usize;
                                    let text = buffer
                                        .content
                                        .get(start..end)
                                        .context("invalid projection range")?;
                                    ensure!(
                                        segment["text"].as_str() == Some(text),
                                        "projection bytes differ"
                                    );
                                    let source =
                                        context_store.editor(&identity, &buffer.content)?;
                                    let nodes = context_store.store.import_chunks_anchored(
                                        source,
                                        hick_context_store::span(start, end),
                                        text,
                                        &hick_context_store::fresh_id(),
                                        hick_context_store::unique_passage(&buffer.content, text),
                                    )?;
                                    bootstrap_references.extend(nodes.into_iter().map(|n| n.id));
                                }
                            }
                        }
                    }
                } else {
                    bootstrap_references.extend(
                        context_store
                            .snapshots(
                                "editor_buffer",
                                &identity,
                                &buffer.content,
                                &hick_context_store::fresh_id(),
                            )?
                            .into_iter()
                            .map(|node| node.id),
                    );
                }
            }
        }
    }
    if let Some(remote) = &private {
        let state = remote
            .private_request(reqwest::Method::GET, "state", &json!({}))
            .await?;
        let history = remote
            .private_request(reqwest::Method::GET, "history", &json!({}))
            .await?;
        bootstrap["context"] = json!(format!(
            "Private prediction session. Read captured source, seal your prediction and rationale before Verify. Actual target values stay withheld. Host question and target: {}\nRetained prior prediction and comparison history (not independent first-attempt evidence): {}",
            state, history
        ));
    }
    bootstrap["context_references"] = json!(bootstrap_references);
    bootstrap["instruction_profile"] = json!(limits.instruction_profile);
    bootstrap["context_layout"] = json!(limits.context_layout);
    bootstrap["context_limit"] = json!(limits.context_bytes);
    bootstrap["document_handoff"] = json!(limits.document_handoff);
    let summarize_on_step_limit = conversation.summarize_on_step_limit && private.is_none();
    bootstrap["summarize_on_step_limit"] = json!(summarize_on_step_limit);
    let run_seconds = limits.run_seconds;
    let mut host = Host {
        limits,
        config: &config,
        cancel: conversation.cancel.as_deref(),
        client,
        review,
        external_tools,
        server,
        private,
        private_failure: None,
        require_private_verification: conversation.require_private_verification,
        context_store,
        retained_results: Default::default(),
        deliveries: Default::default(),
        active_delivery: None,
        session: session.clone(),
        turns: 0,
        tools: 0,
        turn_id: conversation.turn.clone(),
        finished: false,
        unchecked_edits: false,
        ui_checks_recorded: false,
        runtime_receipts: Vec::new(),
        summary: String::new(),
        usage: Usage::default(),
        on_event,
    };
    let worker_run = async {
        let child = cmd.spawn().context("Starting confined Python agent")?;
        let pid = child.id().context("Worker has no process id")?;
        let mut guard = ChildGuard { child, pid };
        let mut stdin = guard.child.stdin.take().context("No worker input pipe")?;
        let mut stdout =
            BufReader::new(guard.child.stdout.take().context("No worker output pipe")?);
        stdin
            .write_all(format!("{}\n", bootstrap).as_bytes())
            .await?;
        let mut sequence = 0u64;
        for _ in 0..50_000 {
            initial.check()?;
            let mut frame = Vec::new();
            let read = tokio::time::timeout(
                Duration::from_secs(30),
                (&mut stdout)
                    .take((MAX_FRAME + 1) as u64)
                    .read_until(b'\n', &mut frame),
            )
            .await??;
            ensure!(
                read > 0 && read <= MAX_FRAME && frame.last() == Some(&b'\n'),
                "Worker ended or exceeded protocol frame limit"
            );
            let request: Value = serde_json::from_slice(&frame)?;
            let method = request["method"]
                .as_str()
                .context("Missing protocol method")?;
            if method == "exit" {
                if let Some(summary) = request["params"]["step_limit_summary"].as_str() {
                    ensure!(
                        summarize_on_step_limit && !host.finished && host.turns == config.max_turns,
                        "Unexpected step-limit summary"
                    );
                    metadata(
                        &session,
                        "python-step-limit",
                        &json!({"steps":host.turns,"verification":"unrun"}),
                    )?;
                    host.summary = "**Step limit reached.** Send a follow-up to continue.".into();
                    if !summary.is_empty() {
                        host.summary.push_str("\n\n");
                        host.summary.push_str(summary);
                    }
                    host.finish_response()?;
                    return Ok(true);
                }
                ensure!(
                    host.finished,
                    "Worker exited without model completion: {}",
                    request["params"]["error"]
                        .as_str()
                        .unwrap_or("No current accepted changeset")
                );
                return Ok(false);
            }
            sequence += 1;
            ensure!(
                request["id"].as_u64() == Some(sequence),
                "Replayed or out-of-order worker request"
            );
            let params = request.get("params").cloned().unwrap_or(json!({}));
            metadata(
                &session,
                "python-rpc-request",
                &json!({"sequence":sequence,"method":method,"params":params}),
            )?;
            let response = match host.handle(method, &params).await {
                Ok(result) => json!({"id":sequence,"result":result}),
                Err(error) => {
                    metadata(
                        &session,
                        "python-rpc-refusal",
                        &json!({"sequence":sequence,"error":format!("{error:#}")}),
                    )?;
                    if method.starts_with("context.") {
                        json!({"id":sequence,"error":hick_context_store::host::protocol_error(&error)})
                    } else {
                        json!({"id":sequence,"error":format!("{error:#}")})
                    }
                }
            };
            initial.check()?;
            let output = bounded_rpc_response(sequence, method, response);
            stdin.write_all(output.as_bytes()).await?;
            stdin.flush().await?;
        }
        bail!("Worker request budget exhausted")
    };
    let result: Result<bool> = tokio::select! {
        result = tokio::time::timeout(Duration::from_secs(run_seconds), worker_run) =>
            result.unwrap_or_else(|_| Err(anyhow::anyhow!("Python agent exceeded the configured runtime limit"))),
        _ = async {
            loop {
                if conversation.cancel.as_ref().is_some_and(|flag| flag.load(Ordering::Relaxed)) { break; }
                tokio::time::sleep(Duration::from_millis(50)).await;
            }
        } => Err(anyhow::anyhow!(hickory_agent::STOPPED_BY_USER)),
    };
    executor.shutdown().await?;
    if let Some(mut delivery) = host.active_delivery.take() {
        delivery["state"] = json!("cancelled_uncertain");
        metadata(&session, "python-context-delivery", &delivery)?;
        if let Some(inbox) = host.review.context_inbox() {
            let mut inbox = inbox.lock().unwrap();
            for branch in inbox.0.values_mut() {
                for update in &mut branch.updates {
                    if update.request.as_deref() == delivery["request"].as_str() {
                        update.state = "cancelled_uncertain".into();
                    }
                }
            }
        }
    }
    if let Some(inbox) = host.review.context_inbox() {
        let mut inbox = inbox.lock().unwrap();
        if let Some(branch) = host.turn_id.as_ref().and_then(|id| inbox.0.get_mut(id)) {
            for update in &mut branch.updates {
                if matches!(update.state.as_str(), "preparing" | "prepared") {
                    update.state = "failed".into();
                }
            }
        }
        inbox.save()?;
    }
    if let Err(error) = &result {
        metadata(
            &session,
            "python-runtime-failure",
            &json!({"error":format!("{error:#}"),"cancellation":if error.to_string() == hickory_agent::STOPPED_BY_USER { Some("Python agent cancelled") } else { None },"verification":"unrun"}),
        )?;
    }
    let step_limit_reached = match result {
        Ok(limited) => limited,
        Err(error) => {
            if let Some(failure) = host.private_failure {
                return Err(failure.into());
            }
            return Err(error);
        }
    };
    let artifact = if host.private.is_some() || read_only || step_limit_reached {
        None
    } else {
        Some(host.server.agent_completion()?)
    };
    Ok(Outcome {
        artifact,
        session,
        summary: host.summary,
        usage: host.usage,
        step_limit_reached,
    })
}
</storycode:copy>
<a id="f-609d98dd1fad-probe"></a>
### `probe`

Check the installed worker in the same confinement used for real turns, without a model call.

<storycode:copy id="f-609d98dd1fad-probe">
/// Check the installed worker in the same confinement used for real turns, without a model call.
pub async fn probe(python: &Path) -> Result<()> {
    let scratch = tempfile::tempdir()?;
    let mut command = tokio::process::Command::from(
        hickory_executor_sandbox::agent_process::command(python, scratch.path())?,
    );
    command
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::inherit())
        .kill_on_drop(true);
    let child = command.spawn()?;
    let pid = child.id().context("Worker has no process id")?;
    let mut guard = ChildGuard { child, pid };
    let mut input = guard.child.stdin.take().context("No worker input pipe")?;
    let mut output = BufReader::new(guard.child.stdout.take().context("No worker output pipe")?);
    input.write_all(b"{\"probe\":true}\n").await?;
    let mut frame = Vec::new();
    let read = tokio::time::timeout(
        Duration::from_secs(10),
        (&mut output)
            .take((MAX_FRAME + 1) as u64)
            .read_until(b'\n', &mut frame),
    )
    .await??;
    ensure!(
        read > 0 && read <= MAX_FRAME,
        "Worker did not start; install the locked hickory-agent-worker package into this virtual environment"
    );
    let request: Value = serde_json::from_slice(&frame)?;
    ensure!(
        request["method"] == "ready",
        "Unexpected worker startup protocol"
    );
    Ok(())
}
</storycode:copy>
<a id="f-609d98dd1fad-observation_capability_tests"></a>
### `observation_capability_tests`

Focused resource witnesses reject zero or excessive timeouts, transport expansion and ambiguous policy values. They use an injected lookup rather than mutating process-global environment during parallel tests.

The source witness gives the workspace entry 101 in-root dependencies. It
also checks the ordinary document limit, escape refusal, and byte budget for
a proposed dependency.

<storycode:copy id="f-609d98dd1fad-observation_capability_tests">
#[cfg(test)]
mod observation_capability_tests {
    #[test]
    fn workspace_source_guard_uses_capture_limits_and_confines_dependencies() {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path().canonicalize().unwrap().join("workspace");
        std::fs::create_dir(&root).unwrap();
        let project = root.join("project.md");
        let mut source = String::from("<hick:project/>\n");
        for index in 0..101 {
            let path = format!("chapter-{index}.md");
            std::fs::write(root.join(&path), "chapter\n").unwrap();
            source.push_str(&format!("<hick:include file=\"{path}\"/>\n"));
        }
        std::fs::write(&project, &source).unwrap();
        super::validate_source(&root, &project, None).unwrap();
        let ordinary = root.join("ordinary.md");
        assert!(
            super::validate_source(&root, &ordinary, Some(&source))
                .unwrap_err().to_string().contains("exceeds 100 files")
        );
        std::fs::write(dir.path().join("outside.md"), "outside\n").unwrap();
        let escape = "<hick:include file=\"../outside.md\"/>";
        assert!(
            super::validate_source(&root, &project, Some(escape))
                .unwrap_err().to_string().contains("outside the selected workspace")
        );
        let large = root.join("large.md");
        std::fs::File::create(&large).unwrap()
            .set_len(crate::workspace_capture::CAPTURE_BYTES + 1).unwrap();
        let oversized = "<hick:include file=\"large.md\"/>";
        assert!(
            super::validate_source(&root, &ordinary, Some(oversized))
                .unwrap_err().to_string().contains("source budget exhausted")
        );
    }

    #[test]
    fn local_limits_are_bounded_and_invalid_configuration_fails_closed() {
        let defaults = super::RuntimeLimits::from_lookup(|_| None).unwrap();
        assert_eq!(defaults.inference_seconds, 180);
        assert!(defaults.document_handoff);
        let local = super::RuntimeLimits::from_lookup(|key| match key {
            "HICKORY_AGENT_INFERENCE_TIMEOUT_SECS" => Some("900".into()),
            "HICKORY_AGENT_CONTEXT_BYTES" => Some("24000".into()),
            "HICKORY_AGENT_DOCUMENT_HANDOFF" => Some("false".into()),
            _ => None,
        })
        .unwrap();
        assert_eq!(local.inference_seconds, 900);
        assert_eq!(local.context_bytes, 24000);
        assert!(!local.document_handoff);
        for (key, value) in [
            ("HICKORY_AGENT_INFERENCE_TIMEOUT_SECS", "0"),
            ("HICKORY_AGENT_RUN_TIMEOUT_SECS", "86401"),
            ("HICKORY_AGENT_CONTEXT_BYTES", "700001"),
            ("HICKORY_AGENT_DOCUMENT_HANDOFF", "yes"),
        ] {
            assert!(
                super::RuntimeLimits::from_lookup(|name| (name == key).then(|| value.into()))
                    .is_err()
            );
        }
    }

    // Guarantee: docs/guarantees/debugging/source-anchored-observation-reading.md
    #[test]
    fn receiving_debugger_evidence_does_not_grant_python_debugger_capabilities() {
        for name in [
            "exec",
            "shell",
            "run_command",
            "terminal_input",
            "python",
            "debug_start",
            "debug_state",
            "debug_eval",
            "debug_step",
            "located",
        ] {
            assert!(
                !super::allowed(name),
                "reading evidence must not authorize {name}"
            );
        }
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/python_agent.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/python_agent.rs"><storycode:paste select="#f-609d98dd1fad-MAX_FRAME"/><storycode:paste select="#f-609d98dd1fad-Config"/><storycode:paste select="#f-609d98dd1fad-Conversation"/><storycode:paste select="#f-609d98dd1fad-Outcome"/><storycode:paste select="#f-609d98dd1fad-Proposal"/><storycode:paste select="#f-609d98dd1fad-Review"/><storycode:paste select="#f-609d98dd1fad-EditorHead"/><storycode:paste select="#f-609d98dd1fad-TerminalReview"/><storycode:paste select="#f-609d98dd1fad-impl-Review-for-TerminalReview"/><storycode:paste select="#f-609d98dd1fad-append"/><storycode:paste select="#f-609d98dd1fad-metadata"/><storycode:paste select="#f-609d98dd1fad-context_delivery"/><storycode:paste select="#f-609d98dd1fad-contained"/><storycode:paste select="#f-609d98dd1fad-validate_source"/><storycode:paste select="#f-609d98dd1fad-allowed"/><storycode:paste select="#f-609d98dd1fad-HostEditorContext"/><storycode:paste select="#f-609d98dd1fad-HostEditorBuffer"/><storycode:paste select="#f-609d98dd1fad-Host"/><storycode:paste select="#f-609d98dd1fad-host"/><storycode:paste select="#f-609d98dd1fad-private"/><storycode:paste select="#f-609d98dd1fad-use_declaration"/><storycode:paste select="#f-609d98dd1fad-ChildGuard"/><storycode:paste select="#f-609d98dd1fad-impl-Drop-for-ChildGuard"/><storycode:paste select="#f-609d98dd1fad-run"/><storycode:paste select="#f-609d98dd1fad-run_conversation"/><storycode:paste select="#f-609d98dd1fad-probe"/><storycode:paste select="#f-609d98dd1fad-observation_capability_tests"/></storycode:file>

</storycode:doc>
