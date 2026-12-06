<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/python_agent.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-89d47ddc390d"></a>
## `crates/hickory-cli/src/serve/python_agent.rs`

Related contracts: [A desktop app bundles its own Python agent](../../../../../guarantees/agent/a-desktop-app-bundles-its-python-agent/contract.md), [A running agent can be stopped](../../../../../guarantees/agent/a-running-agent-can-be-stopped/contract.md), [Model snippets cannot hang or flood an agent session indefinitely](../../../../../guarantees/agent/a-script-cannot-hang-or-flood-a-session/contract.md), [An exhausted Python iteration budget retains incomplete work](../../../../../guarantees/agent/an-exhausted-turn-budget-hands-off/contract.md), [Distinguish an accepted change from a verified runtime result](../../../../../guarantees/agent/completion-does-not-certify-verification/contract.md), [Explicit context updates preserve confirmed history](../../../../../guarantees/agent/explicit-context-updates/contract.md), [Host context observations are immutable and changes are source-backed](../../../../../guarantees/agent/immutable-context-lineage/contract.md), [Separate model snippets from trusted host operations](../../../../../guarantees/agent/python-execution-has-two-boundaries/contract.md), [Keep a prediction separate from the answer it is tested against](../../../../../guarantees/verification/predictions-precede-managed-observation/contract.md).

<a id="f-89d47ddc390d-Settings"></a>
### `Settings`

Python's UI adapter shares conversation transport, never ACP process permissions.

<storycode:copy id="f-89d47ddc390d-Settings">
//! Python's UI adapter shares conversation transport, never ACP process permissions.
use super::{
    LocalState,
    agent::TurnIdentity,
    api::{ApiError, ApiResult},
};
use axum::{
    Json,
    extract::{Path, Query, State},
};
use hickory_agent::{AgentEvent, LlmClient, PriorTurn, Usage};
use serde::Deserialize;
use serde_json::{Value, json};
use std::{path::PathBuf, sync::Arc};

#[derive(Default, Deserialize, serde::Serialize)]
pub struct Settings {
    pub python: String,
}
</storycode:copy>
<a id="f-89d47ddc390d-load"></a>
### `load`

<storycode:copy id="f-89d47ddc390d-load">
fn load(state: &LocalState) -> anyhow::Result<Settings> {
    let path = super::acp::config::directory(state).join("python.json");
    match std::fs::read(path) {
        Ok(raw) => Ok(serde_json::from_slice(&raw)?),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => Ok(Settings::default()),
        Err(e) => Err(e.into()),
    }
}
</storycode:copy>
<a id="f-89d47ddc390d-runtime"></a>
### `runtime`

<storycode:copy id="f-89d47ddc390d-runtime">
pub fn runtime(state: &LocalState) -> anyhow::Result<PathBuf> {
    let settings = load(state)?;
    let path = effective_runtime(&settings, state)?;
    let scratch = tempfile::tempdir()?;
    // No local executor fallback, regardless of the current cell-executor preference.
    hickory_executor_sandbox::agent_process::command(&path, scratch.path())?;
    Ok(path)
}

</storycode:copy>
<a id="f-89d47ddc390d-effective_runtime"></a>
### `effective_runtime`

The runtime to use, in the order that makes each one honest: what a person
chose in Settings, then the runtime the app that started this engine handed
over, then one shipped inside the app.
The last is discovered from the running executable, not configured, because
that is what it literally is — the same bytes the app was installed with.
It is the zero-configuration default that makes the experimental Python
agent work in a downloaded app without naming a path.

<storycode:copy id="f-89d47ddc390d-effective_runtime">
/// The runtime to use, in the order that makes each one honest: what a person
/// chose in Settings, then the runtime the app that started this engine handed
/// over, then one shipped inside the app.
///
/// The last is discovered from the running executable, not configured, because
/// that is what it literally is — the same bytes the app was installed with.
/// It is the zero-configuration default that makes the experimental Python
/// agent work in a downloaded app without naming a path.
fn effective_runtime(settings: &Settings, state: &LocalState) -> anyhow::Result<PathBuf> {
    if !settings.python.trim().is_empty() {
        return Ok(PathBuf::from(&settings.python));
    }
    if let Some(path) = &state.python_runtime_path {
        return Ok(path.clone());
    }
    bundled_runtime().ok_or_else(|| anyhow::anyhow!(
        "The workspace host has no Python agent runtime. In Hickory's development checkout, run uv sync --project apps/agent --locked --no-editable and relaunch Simple. A packaged workspace host can load an installed worker from HICKORY_AGENT_PYTHON."
    ))
}

</storycode:copy>
<a id="f-89d47ddc390d-bundled_runtime"></a>
### `bundled_runtime`

A Python runtime shipped inside this app, located from the running
executable's own path — the same bytes the app was installed with.
On macOS that is `Hickory Simple.app/Contents/MacOS/<binary>`, with the
runtime at `Contents/Resources/python-agent/bin/python`; a bare executable
looks for `python-agent/` beside it. `None` — the CLI, the tests, a build
that ships none — means no runtime was bundled and Settings must name one.

<storycode:copy id="f-89d47ddc390d-bundled_runtime">
/// A Python runtime shipped inside this app, located from the running
/// executable's own path — the same bytes the app was installed with.
///
/// On macOS that is `Hickory Simple.app/Contents/MacOS/<binary>`, with the
/// runtime at `Contents/Resources/python-agent/bin/python`; a bare executable
/// looks for `python-agent/` beside it. `None` — the CLI, the tests, a build
/// that ships none — means no runtime was bundled and Settings must name one.
pub fn bundled_runtime() -> Option<PathBuf> {
    bundled_runtime_for(std::env::current_exe().ok()?)
}

</storycode:copy>
<a id="f-89d47ddc390d-bundled_runtime_for"></a>
### `bundled_runtime_for`

The path logic behind [`bundled_runtime`], split out so a test can place a
fake bundle and ask without moving the test executable into it.

<storycode:copy id="f-89d47ddc390d-bundled_runtime_for">
/// The path logic behind [`bundled_runtime`], split out so a test can place a
/// fake bundle and ask without moving the test executable into it.
fn bundled_runtime_for(exe: PathBuf) -> Option<PathBuf> {
    let dir = exe.parent()?;
    [
        // A macOS application bundle: Contents/MacOS/<binary>.
        dir.parent()
            .map(|contents| contents.join("Resources/python-agent/bin/python")),
        // A bare executable with the runtime beside it.
        Some(dir.join("python-agent/bin/python")),
    ]
    .into_iter()
    .flatten()
    .find(|path| path.is_file())
}
</storycode:copy>
<a id="f-89d47ddc390d-catalogue"></a>
### `catalogue`

<storycode:copy id="f-89d47ddc390d-catalogue">
pub fn catalogue(state: &LocalState) -> Value {
    let result = runtime(state);
    json!({"id":"python","name":"Hickory Python","command":load(state).unwrap_or_default().python,"args":[],"available":result.is_ok(),"error":result.err().map(|e| format!("{e:#}")),"kind":"python"})
}
</storycode:copy>
<a id="f-89d47ddc390d-settings"></a>
### `settings`

<storycode:copy id="f-89d47ddc390d-settings">
pub async fn settings(State(state): State<LocalState>) -> ApiResult<Json<Value>> {
    let settings = load(&state).map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;
    // `bundled` lets Settings say "this app already ships a runtime" without
    // pretending the person configured one: the field is a hint, never saved.
    let bundled = state
        .python_runtime_path
        .clone()
        .or_else(bundled_runtime)
        .map(|path| path.display().to_string());
    Ok(Json(
        json!({"python":settings.python,"available":runtime(&state).is_ok(),"bundled":bundled}),
    ))
}
</storycode:copy>
<a id="f-89d47ddc390d-configure"></a>
### `configure`

<storycode:copy id="f-89d47ddc390d-configure">
pub async fn configure(
    State(state): State<LocalState>,
    Json(body): Json<Settings>,
) -> ApiResult<Json<Value>> {
    if !body.python.is_empty() {
        crate::python_agent::probe(&PathBuf::from(&body.python))
            .await
            .map_err(|e| {
                ApiError::unprocessable(format!(
                    "Python agent runtime could not start in confinement: {e:#}"
                ))
            })?;
    }
    let dir = super::acp::config::directory(&state);
    std::fs::create_dir_all(&dir).map_err(|e| ApiError::unprocessable(e.to_string()))?;
    super::store::write_atomic(
        &dir.join("python.json"),
        &serde_json::to_vec_pretty(&body).map_err(|e| ApiError::unprocessable(e.to_string()))?,
    )
    .map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;
    settings(State(state)).await
}
</storycode:copy>
<a id="f-89d47ddc390d-queue"></a>
### `queue`

<storycode:copy id="f-89d47ddc390d-queue">
fn queue(state: &LocalState, doc: &str) -> Arc<super::agent_review::ReviewQueue> {
    // ACP/native policy and historical proposals cannot contaminate this runtime's queue.
    super::agent_review::queue(state, &format!("python:{doc}"))
}
</storycode:copy>
<a id="f-89d47ddc390d-snapshot"></a>
### `snapshot`

Selecting a saved conversation restores its recorded policy; selecting an empty
session starts at Review. Validate the session's folder, document and Python
runtime before reading it. Replace idle queues on a conversation switch so old
proposals cannot appear in the new thread. Ordinary polling omits the selector
and leaves the running turn's queue alone.

<storycode:copy id="f-89d47ddc390d-snapshot">
pub async fn snapshot(
    State(state): State<LocalState>,
    Path(doc): Path<String>,
    Query(selection): Query<std::collections::HashMap<String, String>>,
) -> ApiResult<Json<Value>> {
    super::agent_context::subject(&state, &doc)?;
    if let Some(selected) = selection.get("session") {
        let root = super::agent_context::session_root(&state, &doc)?;
        let selected = if selected.is_empty() {
            None
        } else {
            let path = root
                .join(selected)
                .canonicalize()
                .map_err(|e| ApiError::unprocessable(e.to_string()))?;
            let sessions = root
                .join("sessions")
                .canonicalize()
                .map_err(|e| ApiError::unprocessable(e.to_string()))?;
            if !path.starts_with(sessions) {
                return Err(ApiError::bad_request(
                    "Choose a conversation under this workspace's sessions folder.",
                ));
            }
            let source = std::fs::read_to_string(&path)
                .map_err(|e| ApiError::unprocessable(e.to_string()))?;
            let subject = super::agent_context::subject(&state, &doc)?;
            if hickory_agent::session_view::session_view(&source)
                .doc
                .as_deref()
                .map(std::path::Path::new)
                != Some(subject.as_path())
                || session_backend(&path, "") != "python"
            {
                return Err(ApiError::conflict(
                    "Choose a Python conversation for this document.",
                ));
            }
            Some(path)
        };
        let running = state
            .agent
            .turns
            .lock()
            .unwrap()
            .get(&doc)
            .is_some_and(|turns| turns.iter().any(|t| t.status == "running"));
        if !running {
            let mut reviews = state.agent.reviews.lock().unwrap();
            let entry = reviews.entry(format!("python:{doc}")).or_default();
            if *entry.session.lock().unwrap() != selected {
                let next = Arc::new(super::agent_review::ReviewQueue::default());
                *next.edits.mode.lock().unwrap() = selected
                    .as_deref()
                    .and_then(super::acp::record::edit_mode)
                    .unwrap_or_default();
                *next.session.lock().unwrap() = selected;
                *entry = next;
            }
        }
    }
    let result = runtime(&state);
    let queue = queue(&state, &doc);
    let edits = if selection.get("view").is_some_and(|view| view == "pending") {
        queue.edits.pending_disk_reviews()
    } else {
        queue.edits.snapshot()
    };
    let turn = state.agent.turns.lock().unwrap().get(&doc)
        .and_then(|turns| turns.last())
        .filter(|turn| turn.status == "running")
        .map(|turn| turn.id.clone());
    Ok(Json(
        json!({"backend":"python","ready":result.is_ok(),"canRewind":true,"error":result.err().map(|e| format!("{e:#}")),"turn":turn,"edits":edits}),
    ))
}
</storycode:copy>
<a id="f-89d47ddc390d-decide"></a>
### `decide`

A user may authorize future document edits when a proposal is pending, while the
current proposal still needs its own decision. Save that preference in the session
before changing the queue. During other running work refuse policy changes. This
ordinary Python queue is separate from mandatory private prediction reviews.

<storycode:copy id="f-89d47ddc390d-decide">
pub async fn decide(
    State(state): State<LocalState>,
    Path(doc): Path<String>,
    Json(body): Json<super::acp::EditDecision>,
) -> ApiResult<Json<Value>> {
    if let (Some(id), Some(context)) = (body.capture_request, body.context) {
        queue(&state, &doc)
            .edits
            .refreshed(&id, context.buffers)
            .map_err(|e| ApiError::conflict(e.to_string()))?;
    }
    super::agent_context::subject(&state, &doc)?;
    if let Some(mode) = body.mode {
        let queue = queue(&state, &doc);
        let pending = queue.edits.snapshot()["changes"]
            .as_array()
            .is_some_and(|changes| changes.iter().any(|c| c["status"] == "pending"));
        let running = state
            .agent
            .turns
            .lock()
            .unwrap()
            .get(&doc)
            .is_some_and(|turns| turns.iter().any(|t| t.status == "running"));
        if running && !pending {
            return Err(ApiError::conflict(
                "Wait for an edit proposal or for this turn to finish before changing edit approval.",
            ));
        }
        if let Some(path) = queue.session.lock().unwrap().as_ref() {
            use hickory_agent::{HickSessionLog, SessionEvent, SessionLog};
            let log = HickSessionLog::append_or_create(path.clone())
                .map_err(|e| ApiError::unprocessable(e.to_string()))?;
            log.record(SessionEvent::Context {
                kind: "acp-edit-mode",
                data: &json!({"mode":mode}),
            });
            log.record(SessionEvent::End);
            log.check()
                .map_err(|e| ApiError::unprocessable(e.to_string()))?;
        }
        *queue.edits.mode.lock().unwrap() = mode;
    }
    if let Some(id) = body.id {
        if let Some(text) = body.new_text {
            queue(&state, &doc)
                .edits
                .revise(&id, text)
                .map_err(|e| ApiError::unprocessable(e.to_string()))?;
        }
        queue(&state, &doc)
            .edits
            .resolve(
                &id,
                if body.accepted == Some(true) {
                    Ok(())
                } else {
                    Err(body
                        .error
                        .unwrap_or_else(|| "The user rejected the edit.".into()))
                },
            )
            .map_err(|e| ApiError::unprocessable(e.to_string()))?;
    }
    snapshot(State(state), Path(doc), Query(Default::default())).await
}

fn running_review_turn(state: &LocalState, doc: &str) -> Option<String> {
    state.agent.turns.lock().unwrap().get(doc)
        .and_then(|turns| turns.last()).filter(|turn| turn.status == "running")
        .map(|turn| turn.id.clone())
}

#[derive(Deserialize)]
struct ExactReviewDecision {
    turn: String,
    id: String,
    before: String,
    after: String,
    accepted: bool,
}

async fn decide_exact(
    State(state): State<LocalState>,
    Path(doc): Path<String>,
    Json(body): Json<ExactReviewDecision>,
) -> ApiResult<Json<Value>> {
    super::agent_context::subject(&state, &doc)?;
    if running_review_turn(&state, &doc).as_deref() != Some(body.turn.as_str()) {
        return Err(ApiError::conflict("The originating agent turn is no longer running."));
    }
    queue(&state, &doc).edits.resolve_disk_review(&body.id, &body.before, &body.after, body.accepted)
        .map_err(|e| ApiError::conflict(e.to_string()))?;
    Ok(Json(json!({"received":true})))
}
</storycode:copy>
<a id="f-89d47ddc390d-session_backend"></a>
### `session_backend`

<storycode:copy id="f-89d47ddc390d-session_backend">
pub fn session_backend(path: &std::path::Path, provider: &str) -> String {
    if let Some(backend) = provider.strip_prefix("acp:") {
        return backend.into();
    }
    if std::fs::read_to_string(path)
        .ok()
        .and_then(|s| hick_lang::parse(&s).ok())
        .is_some_and(|doc| {
            doc.all_tags().iter().any(|tag| {
                tag.name == "context" && tag.get_attribute("kind") == Some("python-runtime")
            })
        })
    {
        "python".into()
    } else {
        "builtin".into()
    }
}
</storycode:copy>
<a id="f-89d47ddc390d-Review"></a>
### `Review`

<storycode:copy id="f-89d47ddc390d-Review">
struct Review {
    state: LocalState,
    ui_checks: std::collections::HashMap<String, super::ui_verification::Candidate>,
    turn: String,
    ui: Arc<super::ui_actions::Hub>,
    ui_window: Option<String>,
    actor: String,
    context: super::acp::RoomContext,
    snapshots: std::collections::HashMap<String, super::acp::workspace::Snapshot>,
    queue: Arc<super::agent_review::ReviewQueue>,
    accepted: Option<String>,
}
</storycode:copy>
<a id="f-89d47ddc390d-impl-crate-python_agent-Review-for-Review"></a>
### `impl-crate::python_agent::Review for Review`

The proposal tool refreshes live named editor context and uses the same engine
review preparation as the private MCP bridge. Its recorded response is a pending
review token, never an edit application or verification result. This observation
does not require a UI window; actual UI actions retain their independent window
requirement and hosts still need their complete current editor lease to Apply.

The agent can read Git state without gaining a shell or a write operation.
Reuse the same structured, NUL-delimited status reading as the file review UI;
this preserves rename paths, index/worktree columns and conflicts. Bind the
read to this host workspace and reject arguments rather than letting model text
select another repository. This tool is available without an originating UI
window. Its receipt describes disk, while changeset_status owns reconstruction
and the live editor snapshot owns unsaved text; none substitutes for another.

<storycode:copy id="f-89d47ddc390d-impl-crate-python_agent-Review-for-Review">
#[async_trait::async_trait]
impl crate::python_agent::Review for Review {
    fn ui_tools(&self) -> Vec<Value> {
        let mut tools=super::agent_proposals::catalogue();
        tools.push(json!({"name":"git_status","description":"Read the saved workspace's Git branch, upstream, ahead/behind and staged, unstaged, untracked or conflicted paths. This is a disk observation, not Hickory source/output verification or unsaved editor content. Use changeset_status for reconstruction. No mutation.","inputSchema":{"type":"object","properties":{},"additionalProperties":false}}));
        if self.ui_window.is_some(){tools.extend(super::ui_actions::catalogue());}
        tools
    }
    async fn ui_call(&mut self, name: &str, arguments: Value) -> anyhow::Result<Value> {
        if name == "git_status" {
            anyhow::ensure!(arguments.as_object().is_some_and(|args| args.is_empty()), "git_status accepts an empty argument object; it reads only this workspace.");
            let value = super::git_ops::changes(State(self.state.clone())).await
                .map_err(|error| anyhow::anyhow!("{}", error.message()))?.0;
            return Ok(json!({"content":[{"type":"text","text":serde_json::to_string(&value)?}],"structuredContent":value,"isError":false}));
        }
        if name=="propose_workspace_changes"{
            let review=super::agent_proposals::from_agent(self.state.clone(),&self.queue.edits,format!("python-agent-turn:{}",self.turn),&arguments).await.map_err(|error|anyhow::anyhow!("{}",error.message()))?.0;
            let summary=super::agent_proposals::summary(&review);
            if let Some(session)=self.queue.session.lock().map_err(|_|anyhow::anyhow!("Agent recording unavailable"))?.clone(){super::acp::record::Record::existing(session).context("agent-proposal",&summary)?;}
            return Ok(summary);
        }
        let window = self
            .ui_window
            .as_deref()
            .ok_or_else(|| anyhow::anyhow!("No originating UI window attached"))?;
        let reply = self.ui.call(window, &self.actor, name, arguments).await?;
        if name == "ui_act"
            && let Some(candidate) =
                super::ui_verification::Candidate::from_reply(&reply, &self.turn)
        {
            self.ui_checks.insert(candidate.job.clone(), candidate);
        }
        Ok(super::ui_actions::tool_result(reply))
    }
    fn take_ui_verifications(&mut self) -> Vec<Value> {
        let runs = self.state.runs.lock().unwrap();
        let mut evidence = vec![];
        self.ui_checks.retain(|job, candidate| {
            let Some(run) = runs.get(job) else {
                return true;
            };
            let Some(path) = self.context.index.absolute(&candidate.document) else {
                return false;
            };
            if let Some(record) = candidate.evidence(&self.turn, run, &path) {
                evidence.push(record);
                false
            } else {
                matches!(run.status.as_str(), "queued" | "running")
            }
        });
        evidence
    }
    fn context_inbox(&self) -> Option<Arc<std::sync::Mutex<crate::context_updates::Inbox>>> {
        Some(self.queue.context.clone())
    }
    fn replacement(&self) -> Option<String> {
        self.accepted
            .as_deref()
            .and_then(|id| self.queue.edits.replacement(id))
    }
    async fn approve(&mut self, proposal: &crate::python_agent::Proposal) -> anyhow::Result<bool> {
        let surface = std::path::Path::new(&proposal.surface);
        let display = surface
            .strip_prefix(self.context.index.root())
            .unwrap_or(surface)
            .display()
            .to_string();
        match self
            .queue
            .edits
            .submit(
                proposal.tool.clone(),
                Some(display),
                proposal.before.clone(),
                proposal.after.clone(),
                false,
            )
            .await
        {
            Ok(id) => {
                self.accepted = Some(id);
                // Include keystrokes not yet persisted by the editor debounce in
                // the supervisor's post-approval freshness check.
                self.snapshots = super::acp::workspace::capture(&self.context).await?;
                Ok(true)
            }
            Err(error) => {
                use hickory_agent::{HickSessionLog, SessionEvent, SessionLog};
                if let Some(path) = self.queue.session.lock().unwrap().clone() {
                    let log = HickSessionLog::append_or_create(path)?;
                    log.record(SessionEvent::Context { kind: "python-review-refusal", data: &json!({"actor":"user-declared","proposal":proposal,"reason":format!("{error:#}")}) });
                    log.record(SessionEvent::End);
                    log.check()?;
                }
                Ok(false)
            }
        }
    }
    async fn refresh(&mut self) -> anyhow::Result<()> {
        if self
            .queue
            .edits
            .live_context
            .load(std::sync::atomic::Ordering::Relaxed)
        {
            self.queue.edits.refresh().await?;
        }
        Ok(())
    }
    async fn editor_heads(
        &mut self,
    ) -> anyhow::Result<Option<Vec<crate::python_agent::EditorHead>>> {
        if !self
            .queue
            .edits
            .live_context
            .load(std::sync::atomic::Ordering::Relaxed)
        {
            return Ok(None);
        }
        self.queue.edits.refresh().await?;
        let buffers = self.queue.edits.buffers.lock().unwrap();
        Ok(Some(
            buffers
                .iter()
                .filter_map(|buffer| {
                    let identity = buffer
                        .id
                        .as_ref()
                        .or(buffer.provenance_uri.as_ref())
                        .or(buffer.path.as_ref())?;
                    Some(crate::python_agent::EditorHead {
                        identity: identity.clone(),
                        content: buffer.content.clone(),
                    })
                })
                .collect(),
        ))
    }
    async fn completed(&mut self, ok: bool) -> anyhow::Result<()> {
        let result =
            super::acp::workspace::finish(&self.context, std::mem::take(&mut self.snapshots)).await;
        if let Some(id) = self.accepted.take() {
            self.queue.edits.finished(&id, ok && result.is_ok());
        }
        result
    }
}
</storycode:copy>
<a id="f-89d47ddc390d-impl-Drop-for-Review"></a>
### `impl-Drop for Review`

<storycode:copy id="f-89d47ddc390d-impl-Drop-for-Review">
impl Drop for Review {
    fn drop(&mut self) {
        if let Some(id) = self.accepted.take() {
            self.queue.edits.finished(&id, false);
        }
        self.queue.edits.cancel();
    }
}
</storycode:copy>
<a id="f-89d47ddc390d-run_turn"></a>
### `run_turn`

<storycode:copy id="f-89d47ddc390d-run_turn">
pub(super) async fn run_turn(
    state: &LocalState,
    doc: &str,
    llm: Arc<dyn LlmClient>,
    subject: PathBuf,
    prompt: String,
    prior_turns: Vec<PriorTurn>,
    identity: TurnIdentity,
) -> Result<(String, Usage), String> {
    let queue = queue(state, doc);
    {
        let mut inbox = queue.context.lock().unwrap();
        inbox.open(&identity.session).map_err(|e| e.to_string())?;
        // Context queued while answering the parent is beyond a user-message cut.
        let parent = if identity.parent_is_user { None } else { identity.parent.as_deref() };
        inbox.fork(&identity.turn, parent);
        inbox.save().map_err(|e| e.to_string())?;
    }
    // A different conversation starts from its own retained policy, or Review.
    {
        let mut session = queue.session.lock().unwrap();
        if session.as_ref() != Some(&identity.session) {
            *queue.edits.mode.lock().unwrap() =
                super::acp::record::edit_mode(&identity.session).unwrap_or_default();
        }
        *session = Some(identity.session.clone());
    }
    if let Ok(value) = serde_json::from_str::<Value>(&identity.context)
        && let Some(editors) = value.get("editors")
        && let Ok(editors) =
            serde_json::from_value::<super::agent_context::EditorContext>(editors.clone())
    {
        queue
            .edits
            .live_context
            .store(editors.live, std::sync::atomic::Ordering::Relaxed);
        *queue.edits.buffers.lock().unwrap() = editors.buffers;
    }
    let mut review = Review {
        state: state.clone(),
        ui_checks: Default::default(),
        turn: identity.turn.clone(),
        ui: state.ui_actions.clone(),
        ui_window: serde_json::from_str::<Value>(&identity.context)
            .ok()
            .and_then(|v| v["editors"]["ui_window"].as_str().map(str::to_owned)),
        actor: format!("python:{}", identity.turn),
        context: super::acp::RoomContext {
            index: state.index.clone(),
            rooms: state.rooms.clone(),
        },
        snapshots: Default::default(),
        queue,
        accepted: None,
    };
    let provider = state
        .agent
        .turns
        .lock()
        .unwrap()
        .get(doc)
        .and_then(|turns| turns.iter().find(|t| t.id == identity.turn))
        .map(|t| t.provider.clone())
        .unwrap_or_default();
    let config = crate::python_agent::Config {
        python: identity.python,
        root: state.index.root().to_path_buf(),
        doc: if doc == super::agent_context::WORKSPACE_AGENT {
            identity.primary
        } else if doc.starts_with("lens:") {
            None
        } else {
            Some(subject.clone())
        },
        prompt,
        max_turns: 20,
    };
    let storage = super::agent_context::session_root(state, doc)
        .map_err(|_| "Could not open conversation storage".to_string())?;
    let mut title_request = identity.title_client.zip(
        super::agent::title_metadata_path(&storage, &identity.session, &identity.turn),
    );
    let mut goal_session = identity.goal_assigned.then(|| identity.session.clone());
    let conversation = crate::python_agent::Conversation {
        private_prediction: false,
        require_private_verification: false,
        session: Some(identity.session),
        session_storage: Some(storage),
        subject: Some(subject),
        turn: Some(identity.turn.clone()),
        parent: identity.parent,
        parent_is_user: identity.parent_is_user,
        goal_assigned: identity.goal_assigned,
        provider,
        context: identity.context,
        prior_turns,
        cancel: Some(identity.cancel.clone()),
        changeset: identity.changeset,
    };
    let identity_turn = identity.turn.clone();
    let (tx, mut rx) = tokio::sync::mpsc::unbounded_channel::<AgentEvent>();
    let forwarder = {
        let state = state.clone();
        let doc = doc.to_string();
        let run = identity.turn;
        tokio::spawn(async move {
            while let Some(event) = rx.recv().await {
                state
                    .rooms
                    .publish_run_event(
                        &doc,
                        &json!({"run_id":run,"exec_id":hickory_agent::AGENT_EXEC_ID,"event":event}),
                    )
                    .await;
            }
        })
    };
    // The user event follows durable recording and contains only the message text.
    let mut emit = |event| {
        if matches!(&event, AgentEvent::UserMessage { .. })
            && let Some(path) = goal_session.take()
        {
            super::reviews::classify_established_goal(state, &path, &identity_turn);
        }
        if let AgentEvent::UserMessage { text } = &event
            && let Some((client, path)) = title_request.take()
        {
            state.agent.generate_conversation_title(
                doc.to_string(),
                identity_turn.clone(),
                path,
                client,
                text.clone(),
                identity.cancel.clone(),
            );
        }
        let _ = tx.send(event);
    };
    let result = crate::python_agent::run_conversation(
        config,
        llm.as_ref(),
        &mut review,
        conversation,
        &mut emit,
    )
    .await;
    drop(emit);
    drop(tx);
    let _ = forwarder.await;
    result
        .map(|outcome| {
            if let Some(capture) = state.agent.projects.lock().unwrap().get_mut(&identity_turn) {
                capture.artifact = outcome.artifact;
            }
            (outcome.summary, outcome.usage)
        })
        .map_err(|e| format!("{e:#}"))
}
</storycode:copy>
<a id="f-89d47ddc390d-ContextRequest"></a>
### `ContextRequest`

<storycode:copy id="f-89d47ddc390d-ContextRequest">
#[derive(Deserialize)]
struct ContextRequest {
    branch: String,
    #[serde(default)]
    context: super::agent_context::EditorContext,
    #[serde(default)]
    selected: Vec<String>,
    #[serde(default)]
    revisions: std::collections::BTreeMap<String, String>,
}
</storycode:copy>
<a id="f-89d47ddc390d-context_updates"></a>
### `context_updates`

<storycode:copy id="f-89d47ddc390d-context_updates">
async fn context_updates(
    State(state): State<LocalState>,
    Path(doc): Path<String>,
    Json(body): Json<ContextRequest>,
) -> ApiResult<Json<Value>> {
    let subject = super::agent_context::subject(&state, &doc)?;
    let storage = super::agent_context::session_root(&state, &doc)?;
    state.agent.hydrate(&storage, &doc, &subject);
    let session = state
        .agent
        .turns
        .lock()
        .unwrap()
        .get(&doc)
        .and_then(|turns| turns.iter().find(|t| t.id == body.branch))
        .map(|t| state.index.root().join(&t.session));
    let queue = queue(&state, &doc);
    let mut inbox = queue.context.lock().unwrap();
    if let Some(session) = session {
        inbox
            .open(&session)
            .map_err(|e| ApiError::unprocessable(e.to_string()))?;
    }
    let Some(original) = inbox.0.get(&body.branch) else {
        return Ok(Json(
            json!({"items":[],"updates":[],"coverage":"No confirmed context available for this branch in this server session."}),
        ));
    };
    let mut branch = original.clone();
    let files = hick_context_store::Files::new(state.index.root(), 8 * 1024 * 1024)
        .map_err(|e| ApiError::unprocessable(e.to_string()))?;
    let mut items = vec![];
    for exposure in &branch.exposures {
        let mut availability = "unavailable";
        let current = if exposure.source.kind == "editor_buffer" {
            body.context
                .buffers
                .iter()
                .find(|b| {
                    b.id.as_deref()
                        .or(b.provenance_uri.as_deref())
                        .or(b.path.as_deref())
                        == Some(&exposure.source.locator)
                })
                .map(|b| b.content.clone())
        } else if exposure.source.kind == "saved_file" {
            match files.read(&exposure.source.locator) {
                Ok(text) => Some(text),
                Err(e) => {
                    if e.downcast_ref::<std::io::Error>()
                        .is_some_and(|e| e.kind() == std::io::ErrorKind::NotFound)
                    {
                        availability = "deleted";
                    }
                    None
                }
            }
        } else {
            None
        };
        let (mut status, revision) = crate::context_updates::compare(exposure, current.as_deref());
        if current.is_none() {
            status = availability;
        }
        let eligible = status != "unchanged" && status != "ambiguous" && current.is_some();
        if body.selected.contains(&exposure.reference) {
            if !eligible || body.revisions.get(&exposure.reference) != Some(&revision) {
                return Err(ApiError::conflict(
                    "Context candidate changed; inspect the patch again.",
                ));
            }
            if !branch.updates.iter().any(|u| {
                u.old == exposure.reference
                    && u.source.revision == revision
                    && matches!(
                        u.state.as_str(),
                        "queued" | "preparing" | "transport_started"
                    )
            }) {
                branch.updates.push(crate::context_updates::Update {
                    id: hick_context_store::fresh_id(),
                    old: exposure.reference.clone(),
                    source: hick_context_protocol::Source {
                        revision: revision.clone(),
                        ..exposure.source.clone()
                    },
                    text: current.clone(),
                    role: exposure.role.clone(),
                    scope: exposure.scope.clone(),
                    state: "queued".into(),
                    request: None,
                });
            }
        }
        items.push(json!({"reference":exposure.reference,"path":exposure.source.locator,"before":exposure.text,"after":current,"status":status,"revision":revision,"eligible":eligible,"role":exposure.role,"scope":exposure.scope,"request":exposure.request}));
    }
    let updates = branch.updates.clone();
    if !body.selected.is_empty() {
        inbox.0.insert(body.branch, branch);
        inbox
            .save()
            .map_err(|e| ApiError::unprocessable(e.to_string()))?;
    }
    Ok(Json(
        json!({"items":items,"updates":updates,"coverage":"Host-visible source ancestry only. Opaque provider context is unavailable; ancestry does not prove semantic use."}),
    ))
}

</storycode:copy>
<a id="f-89d47ddc390d-routes"></a>
### `routes`

<storycode:copy id="f-89d47ddc390d-routes">
pub(super) fn routes() -> axum::Router<LocalState> {
    use axum::routing::{get, post};
    axum::Router::new()
        .route("/docs/{id}/agent/python/context", post(context_updates))
        .route("/agents/python", get(settings).put(configure))
        .route("/docs/{id}/agent/python", get(snapshot))
        .route("/docs/{id}/agent/python/review", post(decide))
        .route("/docs/{id}/agent/python/review-exact", post(decide_exact))
}

</storycode:copy>
<a id="f-89d47ddc390d-tests"></a>
### `tests`

<storycode:copy id="f-89d47ddc390d-tests">
#[cfg(test)]
mod tests {
    use super::bundled_runtime_for;

    // Guarantee: docs/guarantees/agent/a-desktop-app-bundles-its-python-agent.md
    #[test]
    fn a_runtime_is_found_inside_an_app_bundle_and_beside_a_bare_executable() {
        let root = tempfile::tempdir().unwrap();
        let bundle = root.path().join("Hickory Simple.app");
        let exe = bundle.join("Contents/MacOS/hickory-simple-host");
        std::fs::create_dir_all(exe.parent().unwrap()).unwrap();
        let bundled = bundle.join("Contents/Resources/python-agent/bin/python");
        std::fs::create_dir_all(bundled.parent().unwrap()).unwrap();
        std::fs::write(&bundled, b"").unwrap();
        assert_eq!(bundled_runtime_for(exe), Some(bundled));

        // A bare executable with the runtime beside it.
        let bare = root.path().join("bin/hick");
        std::fs::create_dir_all(bare.parent().unwrap()).unwrap();
        let sibling = root.path().join("bin/python-agent/bin/python");
        std::fs::create_dir_all(sibling.parent().unwrap()).unwrap();
        std::fs::write(&sibling, b"").unwrap();
        assert_eq!(bundled_runtime_for(bare), Some(sibling));
    }

    // Guarantee: docs/guarantees/agent/a-desktop-app-bundles-its-python-agent.md
    #[test]
    fn nothing_is_found_when_no_runtime_was_shipped() {
        let root = tempfile::tempdir().unwrap();
        assert_eq!(bundled_runtime_for(root.path().join("hick")), None);
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/python_agent.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/python_agent.rs"><storycode:paste select="#f-89d47ddc390d-Settings"/><storycode:paste select="#f-89d47ddc390d-load"/><storycode:paste select="#f-89d47ddc390d-runtime"/><storycode:paste select="#f-89d47ddc390d-effective_runtime"/><storycode:paste select="#f-89d47ddc390d-bundled_runtime"/><storycode:paste select="#f-89d47ddc390d-bundled_runtime_for"/><storycode:paste select="#f-89d47ddc390d-catalogue"/><storycode:paste select="#f-89d47ddc390d-settings"/><storycode:paste select="#f-89d47ddc390d-configure"/><storycode:paste select="#f-89d47ddc390d-queue"/><storycode:paste select="#f-89d47ddc390d-snapshot"/><storycode:paste select="#f-89d47ddc390d-decide"/><storycode:paste select="#f-89d47ddc390d-session_backend"/><storycode:paste select="#f-89d47ddc390d-Review"/><storycode:paste select="#f-89d47ddc390d-impl-crate-python_agent-Review-for-Review"/><storycode:paste select="#f-89d47ddc390d-impl-Drop-for-Review"/><storycode:paste select="#f-89d47ddc390d-run_turn"/><storycode:paste select="#f-89d47ddc390d-ContextRequest"/><storycode:paste select="#f-89d47ddc390d-context_updates"/><storycode:paste select="#f-89d47ddc390d-routes"/><storycode:paste select="#f-89d47ddc390d-tests"/></storycode:file>

</storycode:doc>
