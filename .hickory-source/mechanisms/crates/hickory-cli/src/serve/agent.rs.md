<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/agent.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-2ce16640df92"></a>
## `crates/hickory-cli/src/serve/agent.rs`

Related contracts: [A Missing Key Degrades to a Note, Never a Crash](../../../../../guarantees/agent/a-missing-key-degrades-to-a-note/contract.md), [A running agent can be stopped](../../../../../guarantees/agent/a-running-agent-can-be-stopped/contract.md), [Read the retained branch of an agent conversation](../../../../../guarantees/agent/a-session-is-the-conversation/contract.md), [ACP Agents Work In The Agent Pane And Leave A Hickory Record](../../../../../guarantees/agent/acp-agents-are-first-class/contract.md), [Separate model snippets from trusted host operations](../../../../../guarantees/agent/python-execution-has-two-boundaries/contract.md), [Recording failure is visible](../../../../../guarantees/agent/recording-failure-is-visible/contract.md), [The Dock Reports Spend and Runs the Chosen Model](../../../../../guarantees/agent/the-dock-reports-spend-and-runs-the-chosen-model/contract.md), [Keep a prediction separate from the answer it is tested against](../../../../../guarantees/verification/predictions-precede-managed-observation/contract.md).

<a id="f-2ce16640df92-TurnRecord"></a>
### `TurnRecord`

The in-app agent: the same confined Python process `hick agent` runs, behind the
document view's chat dock.
One `POST /api/docs/:id/agent` is one agent run — up to `max_turns`
internal LLM turns, scripts through this session's executor, the document
edit tool set on the posted document. Nothing is reduced relative to the
CLI: the decision on record is that the dock gets the full tool surface.
The conversation is a TREE. Each POST names the turn it continues from
(`parent_id`); replaying the ancestor chain into
Python-owned branch history is what makes a reply a reply, and what makes
rewinding cheap — a branch is just a different ancestor chain fed to a
fresh loop. The tree lives in server state for the session's lifetime;
the durable record is the `hick:session` file each run writes under
`<served folder>/sessions/`, exactly as the CLI does.
Events stream on the WS run channel (`0x01`) as
`{run_id: <turn id>, exec_id: "agent", event: <AgentEvent>}` with a
terminal `{run_id, status}`, per `docs/specs/freeform/api.md` — the same
frames, socket, and discipline as cell transcripts, so the dock needs no
second transport.

<storycode:copy id="f-2ce16640df92-TurnRecord">
//! The in-app agent: the same confined Python process `hick agent` runs, behind the
//! document view's chat dock.
//!
//! One `POST /api/docs/:id/agent` is one agent run — up to `max_turns`
//! internal LLM turns, scripts through this session's executor, the document
//! edit tool set on the posted document. Nothing is reduced relative to the
//! CLI: the decision on record is that the dock gets the full tool surface.
//!
//! The conversation is a TREE. Each POST names the turn it continues from
//! (`parent_id`); replaying the ancestor chain into
//! Python-owned branch history is what makes a reply a reply, and what makes
//! rewinding cheap — a branch is just a different ancestor chain fed to a
//! fresh loop. The tree lives in server state for the session's lifetime;
//! the durable record is the `hick:session` file each run writes under
//! `<served folder>/sessions/`, exactly as the CLI does.
//!
//! Events stream on the WS run channel (`0x01`) as
//! `{run_id: <turn id>, exec_id: "agent", event: <AgentEvent>}` with a
//! terminal `{run_id, status}`, per `docs/specs/freeform/api.md` — the same
//! frames, socket, and discipline as cell transcripts, so the dock needs no
//! second transport.

use std::collections::HashMap;
use std::sync::{Arc, Mutex};

use axum::Json;
use axum::extract::{Path, State};
use axum::http::StatusCode;
use hickory_agent::{
    DEFAULT_ANTHROPIC_MODEL, LlmClient, PriorTurn, ProviderSelection, Usage, client_for_with_store,
    resolve_selector_with_store,
};
use serde::{Deserialize, Serialize};
use serde_json::{Value, json};

use super::api::{ApiError, ApiResult};
use super::{LocalState, now_rfc3339, rand_id, store};

/// One exchange in a document's conversation, in the wire shape the dock
/// renders (`apps/web/src/api/types.ts::AgentTurn`).
#[derive(Clone, Serialize)]
pub struct TurnRecord {
    pub backend: String,
    pub id: String,
    pub parent_id: Option<String>,
    pub parent_is_user: bool,
    pub prompt: String,
    /// Display metadata on the first turn in a conversation file.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub title: Option<String>,
    pub answer: Option<String>,
    /// `"running"`, `"ok"`, or `"error"`.
    pub status: String,
    pub error: Option<String>,
    pub created_at: String,
    /// Timestamp of the newest durable message, normalized for history sorting.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub last_message_at_ms: Option<i64>,
    /// Provider selector this turn ran on (`"anthropic"`, `"openai"`, …;
    /// `"scripted"` under the test seam with no explicit choice).
    pub provider: String,
    /// Model id this turn ran on. A turn records what it actually ran on,
    /// so changing the model mid-conversation stays visible per turn.
    pub model: String,
    /// The turn's final four-way token usage. `None` while running or when
    /// the run failed before reporting usage.
    pub usage: Option<Usage>,
    /// The session file this turn is recorded in, relative to the served
    /// folder. A continuation appends; an explicit fork starts a new
    /// file whose first turn retains its parent across files.
    pub session: String,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub commands: Vec<Value>,
    #[serde(serialize_with = "attachment_metadata", skip_serializing_if = "Vec::is_empty")]
    pub attachments: Vec<Arc<super::agent_context::ChatAttachment>>,
}
</storycode:copy>
<a id="f-2ce16640df92-DocSelection"></a>
### `DocSelection`

The per-document model choice the dock last posted. `None` fields mean
"the resolved default".

Turn listings carry names and indexes so a history refresh never downloads
media bytes. After restart, the same metadata comes from the exact turn’s
recorded context, with the same admission checks as a new message.

<storycode:copy id="f-2ce16640df92-DocSelection">
fn attachment_metadata<S: serde::Serializer>(
    items: &[Arc<super::agent_context::ChatAttachment>], serializer: S,
) -> Result<S::Ok, S::Error> {
    let metadata: Vec<_> = items.iter().enumerate().filter_map(|(index, item)| {
        Some(json!({"name":item.name, "media_type":item.preview_type()?, "index":index}))
    }).collect();
    metadata.serialize(serializer)
}

fn restored_attachments(turn: &hickory_agent::session_view::SessionTurn) -> Vec<Arc<super::agent_context::ChatAttachment>> {
    turn.steps.iter().find_map(|step| {
        let hickory_agent::session_view::Step::Context { kind, text, .. } = step else { return None };
        if kind != "python-runtime" { return None; }
        let runtime: Value = serde_json::from_str(text).ok()?;
        if runtime["turn"].as_str()? != turn.id { return None; }
        let context: Value = serde_json::from_str(runtime["context"].as_str()?).ok()?;
        let files: Vec<_> = serde_json::from_value(context["editors"]["attachments"].clone()).ok()?;
        super::agent_context::ChatAttachment::validate_all(&files).ok()?;
        Some(files.into_iter().map(Arc::new).collect())
    }).unwrap_or_default()
}

/// The per-document model choice the dock last posted. `None` fields mean
/// "the resolved default".
#[derive(Default, Clone)]
pub struct DocSelection {
    pub provider: Option<String>,
    pub model: Option<String>,
    pub effort: Option<String>,
}
</storycode:copy>
<a id="f-2ce16640df92-AgentHub"></a>
### `AgentHub`

The conversation state one local session holds.

<storycode:copy id="f-2ce16640df92-AgentHub">
/// The conversation state one local session holds.
#[derive(Default)]
pub struct AgentHub {
    pub(super) annotations_gate: tokio::sync::RwLock<()>,
    pub(super) reviews: Mutex<HashMap<String, Arc<super::agent_review::ReviewQueue>>>,
    pub(super) acp: super::acp::Hub,
    pub(super) subscription: super::codex_subscription::Hub,
    pub(super) grok_subscription: super::grok_subscription::Hub,
    /// Turn tree per document id, in creation order (the dock treats the
    /// last element as the default tip).
    pub(super) turns: Mutex<HashMap<String, Vec<TurnRecord>>>,
    /// The model choice each document's dock last posted, applied to
    /// subsequent turns until changed (see [`AgentRequest`]).
    selection: Mutex<HashMap<String, DocSelection>>,
    pub(super) projects: Mutex<HashMap<String, super::agent_projects::CapturedTurn>>,
    pub(super) incorporations: Mutex<HashMap<String, serde_json::Value>>,
    /// Test seam: a canned client instead of a provider from the
    /// environment. Set through [`AgentHub::set_llm_override`] by the serve
    /// integration tests so a full turn runs without any API key.
    llm_override: Mutex<Option<Arc<dyn LlmClient>>>,
    // Keep auxiliary requests independent of scripted turn fixtures.
    title_llm_override: Mutex<Option<Arc<dyn LlmClient>>>,
    /// The cancel flag of each turn still running, by turn id. Setting one
    /// stops its run at the next seam (mid-stream included); the entry is
    /// removed when the run finishes, however it finishes.
    pub(super) cancels: Mutex<HashMap<String, Arc<std::sync::atomic::AtomicBool>>>,
}
</storycode:copy>
<a id="f-2ce16640df92-impl-AgentHub"></a>
### `impl-AgentHub`

Rebuild command cards from the result events in each turn. Older result events
use their recorded line as a display ID. Only a live queue can authorize a
command, so reopening a conversation restores evidence without old buttons.

<storycode:copy id="f-2ce16640df92-impl-AgentHub">
impl AgentHub {
    pub(super) fn incorporation_client(
        &self,
        state: &LocalState,
        doc: &str,
    ) -> anyhow::Result<Arc<dyn LlmClient>> {
        if let Some(llm) = self.llm_override.lock().unwrap().clone() {
            return Ok(llm);
        }
        let choice = self.selection_of(doc);
        if choice
            .provider
            .as_deref()
            .is_some_and(super::subscription::is_subscription)
        {
            return super::subscription::select_client(state, &choice, None)
                .map(|(client, _, _)| client)
                .map_err(|e| anyhow::anyhow!("{}", e.detail()));
        }
        let keys = state.keys.store.read().unwrap().clone();
        let provider = resolve_selector_with_store(choice.provider.as_deref(), &keys)?;
        client_for_with_store(&provider, choice.model.as_deref(), &keys)
    }

    /// Replace provider resolution with a fixed client (tests, offline dev).
    pub fn set_llm_override(&self, llm: Arc<dyn LlmClient>) {
        *self.llm_override.lock().unwrap() = Some(llm);
    }

    /// Replace title inference independently in offline serve tests.
    pub fn set_title_llm_override(&self, llm: Arc<dyn LlmClient>) {
        *self.title_llm_override.lock().unwrap() = Some(llm);
    }

    /// Rebuild a document's turns from its session files when the hub holds
    /// none for it — the app was restarted, or this is the first look. The
    /// files are the durable record; memory is a cache of them.
    pub(super) fn hydrate(&self, root: &std::path::Path, doc_id: &str, doc_path: &std::path::Path) {
        let mut map = self.turns.lock().unwrap();
        if map.contains_key(doc_id) {
            return;
        }
        let mut turns: Vec<TurnRecord> = Vec::new();
        // Older recordings provide a session start but no message time.
        // Use that recorded fallback without consulting changing file metadata.
        for (path, view) in
            hickory_agent::session_view::conversations_for(&root.join("sessions"), doc_path)
        {
            let rel = path
                .strip_prefix(root)
                .map(|p| p.display().to_string())
                .unwrap_or_else(|_| path.display().to_string());
            let rel = if doc_id.starts_with("lens:") {
                path.display().to_string()
            } else {
                rel
            };
            for (index, t) in view.turns.into_iter().enumerate() {
                let title = (index == 0)
                    .then(|| title_metadata_path(root, &path, &t.id))
                    .flatten()
                    .and_then(|path| std::fs::read_to_string(path).ok())
                    .and_then(|title| normalize_conversation_title(&title));
                let attachments = restored_attachments(&t);
                turns.push(TurnRecord {
                    attachments,
                    backend: super::python_agent::session_backend(
                        &path,
                        t.provider.as_deref().unwrap_or_default(),
                    ),
                    id: t.id.clone(),
                    parent_id: t.parent,
                    parent_is_user: t.parent_is_user,
                    prompt: t.prompt,
                    title,
                    answer: t
                        .answer
                        .or_else(|| super::acp::partial_answer(&path, &t.id)),
                    status: super::acp::recovered_status(&path, &t.id).0,
                    error: super::acp::recovered_status(&path, &t.id).1,
                    created_at: view.start.clone().unwrap_or_default(),
                    last_message_at_ms: t.last_message_at_ms,
                    provider: t.provider.unwrap_or_default(),
                    model: t.model.unwrap_or_default(),
                    usage: t.usage.map(|u| Usage {
                        input_tokens: u.input,
                        cache_creation_input_tokens: u.cache_write,
                        cache_read_input_tokens: u.cache_read,
                        output_tokens: u.output,
                    }),
                    session: rel.clone(),
                    commands: t.steps.iter().filter_map(|step| {
                        use hickory_agent::session_view::Step;
                        let Step::Context { kind, text, session_line } = step else { return None };
                        if kind != "python-command-result" { return None; }
                        let mut record: Value = serde_json::from_str(text).ok()?;
                        if !record.is_object() || !record["argv"].is_array() { return None; }
                        if record["id"].is_null() { record["id"] = json!(format!("recorded-{session_line}")); }
                        Some(record)
                    }).collect(),
                });
            }
        }
        if let Some(choice) = super::subscription::retained_choice(&turns) {
            self.selection
                .lock()
                .unwrap()
                .entry(doc_id.into())
                .or_insert(choice);
        }
        map.insert(doc_id.to_string(), turns);
    }

    fn snapshot(&self, doc_id: &str) -> Vec<TurnRecord> {
        self.turns
            .lock()
            .unwrap()
            .get(doc_id)
            .cloned()
            .unwrap_or_default()
    }

    fn finish(
        &self,
        doc_id: &str,
        turn_id: &str,
        outcome: Result<(String, Usage), String>,
        last_message_at_ms: Option<i64>,
    ) {
        self.cancels.lock().unwrap().remove(turn_id);
        let mut map = self.turns.lock().unwrap();
        let Some(turn) = map
            .get_mut(doc_id)
            .and_then(|turns| turns.iter_mut().find(|t| t.id == turn_id))
        else {
            return;
        };
        turn.last_message_at_ms = last_message_at_ms;
        match outcome {
            Ok((answer, usage)) => {
                turn.answer = Some(answer);
                turn.usage =
                    if super::subscription::is_subscription(&turn.provider) && usage.is_zero() {
                        None
                    } else {
                        Some(usage)
                    };
                turn.status = "ok".into();
            }
            // The user pulled the cord: a stop is a stop, never a red error.
            // The turn keeps no answer, so a reply replays the branch as if
            // it never ran — which is what abandoning a runaway means.
            Err(message) if message == hickory_agent::STOPPED_BY_USER => {
                turn.error = Some(message);
                turn.status = "stopped".into();
            }
            Err(message) => {
                turn.error = Some(message);
                turn.status = "error".into();
            }
        }
    }

    /// Stop the turn running on `doc_id`, if one is. Returns the stopped
    /// turn's id.
    pub fn stop(&self, doc_id: &str) -> Option<String> {
        let running = {
            let map = self.turns.lock().unwrap();
            map.get(doc_id)?
                .iter()
                .find(|t| t.status == "running")
                .map(|t| t.id.clone())?
        };
        let cancels = self.cancels.lock().unwrap();
        let flag = cancels.get(&running)?;
        flag.store(true, std::sync::atomic::Ordering::Relaxed);
        Some(running)
    }

    /// Fold the fields of one POST into the document's stored selection and
    /// return the result. A field absent from the body keeps what is stored;
    /// a present-but-empty field clears back to the default — so the dock's
    /// controls are always exactly what the next turn runs on.
    fn update_selection(
        &self,
        doc_id: &str,
        provider: Option<String>,
        model: Option<String>,
    ) -> DocSelection {
        let mut map = self.selection.lock().unwrap();
        let sel = map.entry(doc_id.to_string()).or_default();
        if let Some(p) = provider.filter(|p| {
            !p.trim().is_empty()
                || !sel
                    .provider
                    .as_deref()
                    .is_some_and(super::subscription::is_subscription)
        }) {
            sel.provider = Some(p.trim().to_string()).filter(|s| !s.is_empty());
        }
        if let Some(m) = model {
            sel.model = Some(m.trim().to_string()).filter(|s| !s.is_empty());
        }
        sel.clone()
    }

    fn selection_of(&self, doc_id: &str) -> DocSelection {
        self.selection
            .lock()
            .unwrap()
            .get(doc_id)
            .cloned()
            .unwrap_or_default()
    }
}
</storycode:copy>
<a id="f-2ce16640df92-default_model_for"></a>
### `default_model_for`

The model a provider selector runs by default, for the turns listing —
what a turn would use when nothing is chosen. Mirrors the client
constructors: Anthropic's alias constant, and each OpenAI-compatible
vendor's `MODEL` environment override then its built-in default.

<storycode:copy id="f-2ce16640df92-default_model_for">
/// The model a provider selector runs by default, for the turns listing —
/// what a turn would use when nothing is chosen. Mirrors the client
/// constructors: Anthropic's alias constant, and each OpenAI-compatible
/// vendor's `MODEL` environment override then its built-in default.
fn default_model_for(selector: &str) -> String {
    if let Some(model) = super::subscription::default_model(selector) {
        return model.into();
    }
    match ProviderSelection::parse(selector) {
        Some(ProviderSelection::Compatible(p)) => std::env::var(p.model_env())
            .ok()
            .filter(|m| !m.trim().is_empty())
            .unwrap_or_else(|| p.default_model().to_string()),
        Some(ProviderSelection::Anthropic) | None => DEFAULT_ANTHROPIC_MODEL.to_string(),
    }
}
</storycode:copy>
<a id="f-2ce16640df92-totals_of"></a>
### `totals_of`

Session totals across a document's turns: the summed four-way usage and
the summed USD cost. The cost is `None` when any usage-bearing turn ran
on a model with no known price — an unknown price makes the *total*
unknown, never silently understated.

<storycode:copy id="f-2ce16640df92-totals_of">
/// Session totals across a document's turns: the summed four-way usage and
/// the summed USD cost. The cost is `None` when any usage-bearing turn ran
/// on a model with no known price — an unknown price makes the *total*
/// unknown, never silently understated.
pub use super::subscription::totals_of;
</storycode:copy>
<a id="f-2ce16640df92-prior_turns_of"></a>
### `prior_turns_of`

The ancestor chain of `tip`, oldest first, as replayable history.
Only completed exchanges replay: a turn that errored produced no answer
to stand in the assistant seat, and replaying a half-exchange would feed
the model a conversation that never happened. A cycle (impossible through
the API, cheap to guard) terminates instead of hanging the request.

<storycode:copy id="f-2ce16640df92-prior_turns_of">
/// The ancestor chain of `tip`, oldest first, as replayable history.
///
/// Only completed exchanges replay: a turn that errored produced no answer
/// to stand in the assistant seat, and replaying a half-exchange would feed
/// the model a conversation that never happened. An explicit user-message
/// edge is the exception: its prompt is visible and its reply is not. Read
/// that edge again on every continuation, not only on the first fork send.
/// A cycle (impossible through the API, cheap to guard) terminates instead
/// of hanging the request.
pub fn prior_turns_of(turns: &[TurnRecord], tip: Option<&str>) -> Vec<PriorTurn> {
    history_through(turns, tip, false)
}

fn history_through(turns: &[TurnRecord], tip: Option<&str>, mut user_only: bool) -> Vec<PriorTurn> {
    let by_id: HashMap<&str, &TurnRecord> = turns.iter().map(|t| (t.id.as_str(), t)).collect();
    let mut chain = Vec::new();
    let mut seen = std::collections::HashSet::new();
    let mut cursor = tip;
    while let Some(id) = cursor {
        if !seen.insert(id.to_string()) {
            break;
        }
        let Some(turn) = by_id.get(id) else { break };
        if user_only || turn.answer.is_some() {
            chain.push(PriorTurn {
                prompt: turn.prompt.clone(),
                answer: if user_only { None } else { turn.answer.clone() },
            });
        }
        user_only = turn.parent_is_user;
        cursor = turn.parent_id.as_deref();
    }
    chain.reverse();
    chain
}
</storycode:copy>
<a id="f-2ce16640df92-AgentRequest"></a>
### `AgentRequest`

The optional experiment field belongs to Send, rather than global agent
configuration: extra runs require an explicit request. Dispatch refuses this
field for non-Codex backends. The experiment module validates feature selection
and captures evidence; the ordinary turn and changeset protocol stay authoritative
for the requested implementation.

<storycode:copy id="f-2ce16640df92-AgentRequest">
/// Body of `POST /api/docs/:id/agent`.
#[derive(Deserialize)]
pub struct AgentRequest {
    #[serde(default)]
    pub effort: Option<String>,
    #[serde(default)]
    pub experiment: Option<super::acp::experiments::Options>,
    #[serde(default)]
    pub backend: Option<String>,
    pub prompt: String,
    /// Explicitly assign this user instruction as the goal for subsequent writes on its branch.
    #[serde(default)]
    pub goal_assigned: bool,
    /// Restrict this turn to observations and return a plan as conversation text.
    #[serde(default)]
    pub plan: bool,
    #[serde(default)]
    pub context: super::agent_context::EditorContext,
    /// The turn this one continues from. Naming an older turn forks a
    /// branch; `null` starts a new thread.
    #[serde(default)]
    pub parent_id: Option<String>,
    /// A fork gets its own record; a user-message fork excludes the answer
    /// to that message, including on later sends and after rehydration.
    #[serde(default)]
    pub fork: bool,
    #[serde(default)]
    pub parent_is_user: bool,
    /// Provider selector for this and subsequent turns (`"anthropic"`,
    /// `"openai"`, `"deepseek"`, `"grok"`, `"openrouter"`). Absent keeps
    /// the document's current choice; empty clears back to the resolved
    /// default. Persists in the hub for the session.
    #[serde(default)]
    pub provider: Option<String>,
    /// Model id override, same absent/empty semantics as `provider`.
    /// Free text: providers accept ids we cannot enumerate.
    #[serde(default)]
    pub model: Option<String>,
}
</storycode:copy>
<a id="f-2ce16640df92-start_turn"></a>
### `start_turn`

`POST /api/docs/:id/agent` — start one agent run on the document.
Returns `{session_id}` immediately; the run proceeds in the background,
streaming on the run channel. The session id doubles as the turn id and
the `run_id` of its stream.

Stop also races the initial read-only workspace capture, before the Python
supervisor exists. A cancelled capture cannot start inference; the ordinary
terminal status path restores the conversation controls. The bounded blocking
read may finish in the background, but has no write authority or retained result.

An assistant edit is a new immutable conversation record, not a model request or an amendment to the original. Validate the original answer hash, bind retries to one request ID, and publish the completed record before exposing its turn. Retain original ancestry and prompt, explicitly attribute the answer to the user, record zero inference usage, and inherit no executable or verified-project artifact. A stale hash or reused ID with different content refuses without changing the original.

<storycode:copy id="f-2ce16640df92-start_turn">
/// `POST /api/docs/:id/agent` — start one agent run on the document.
///
/// Returns `{session_id}` immediately; the run proceeds in the background,
/// streaming on the run channel. The session id doubles as the turn id and
/// the `run_id` of its stream.
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub struct AssistantBranchRequest {
    turn: String,
    source_hash: String,
    answer: String,
    request_id: String,
}

/// Save a human-edited assistant answer as a fresh immutable branch. No model,
/// workspace edit, executable receipt or verified artifact is inherited.
pub async fn save_assistant_branch(
    State(state): State<LocalState>, Path(id): Path<String>, Json(body): Json<AssistantBranchRequest>,
) -> ApiResult<Json<TurnRecord>> {
    use hickory_agent::{HickSessionLog, SessionEvent, SessionLog};
    if !super::resource_saves::hex(&body.request_id, 32) || body.answer.len() > 1024 * 1024 {
        return Err(ApiError::bad_request("The branch request is invalid or too large. Keep the edited answer and start a fresh branch."));
    }
    let source = recorded_turn(&state, &id, &body.turn)?;
    if source.backend != "python" || source.status == "running" || source.answer.as_ref().is_none_or(|answer| super::workspace_fs::view::hash(answer.as_bytes()) != body.source_hash) {
        return Err(ApiError::conflict("The recorded assistant message changed or is unavailable. Keep your draft and reopen the branch from history."));
    }
    let root = super::agent_context::session_root(&state, &id)?;
    let subject = super::agent_context::subject(&state, &id)?;
    let turn_id = format!("edited-{}", body.request_id);
    let path = root.join("sessions").join(format!("{turn_id}.md"));
    let mut map = state.agent.turns.lock().unwrap();
    let turns = map.entry(id).or_default();
    if let Some(existing) = turns.iter().find(|turn| turn.id == turn_id) {
        let status = super::acp::record::status(&path, &turn_id);
        if existing.answer.as_deref() == Some(body.answer.as_str()) && status.as_ref().is_some_and(|status| status["source_turn"] == body.turn && status["source_hash"] == body.source_hash) {
            return Ok(Json(existing.clone()));
        }
        return Err(ApiError::conflict("This branch request already saved different content. Keep the draft and start a fresh branch."));
    }
    if std::fs::symlink_metadata(&path).is_ok() { return Err(ApiError::conflict("An earlier branch save has an uncertain recording. Keep the draft and refresh history before retrying.")); }
    let directory = root.join("sessions");
    std::fs::create_dir_all(&directory).map_err(|error| ApiError::unprocessable(error.to_string()))?;
    if std::fs::symlink_metadata(&directory).map_err(|error| ApiError::unprocessable(error.to_string()))?.file_type().is_symlink() {
        return Err(ApiError::conflict("The session directory is a symlink. Keep your draft and restore a real session directory before saving."));
    }
    // Readers see only the complete .md record. Persist without replacing any
    // existing path, including a dangling symlink or another publisher's file.
    let pending = tempfile::NamedTempFile::new_in(&directory).map_err(|error| ApiError::unprocessable(error.to_string()))?;
    let record = HickSessionLog::create_for(pending.path(), Some(&subject)).map_err(|error| ApiError::unprocessable(error.to_string()))?;
    record.record(SessionEvent::UserTurn { text: &source.prompt, turn: &turn_id, parent: source.parent_id.as_deref(), parent_is_user: source.parent_is_user, goal_assigned: false, provider: "human-edited", model: "Edited answer" });
    record.record(SessionEvent::Context {kind: "python-runtime", data: &json!({"backend":"python","turn":turn_id,"context":null,"prior_turns":[]})});
    record.record(SessionEvent::Assistant {prose: &body.answer, action: None, reasoning: None});
    record.record(SessionEvent::Context {kind: "acp-turn-status", data: &json!({"turn":turn_id,"status":"ok","source_turn":source.id,"source_hash":body.source_hash,"actor":"user","verification":"none","request_id":body.request_id})});
    record.record(SessionEvent::Usage {turn: Some(0), usage: Usage::default(), cost_usd: Some(0.0)});
    record.record(SessionEvent::End);
    record.check().map_err(|error| ApiError::unprocessable(format!("The branch recording was not confirmed: {error}. Keep your draft and inspect history.")))?;
    drop(record);
    pending.persist_noclobber(&path).map_err(|error| ApiError::conflict(format!("The branch record was not published: {error}. Keep your draft and refresh history.")))?;
    let last_message_at_ms = recorded_message_time(&path, &turn_id);
    let turn = TurnRecord {attachments: Vec::new(), backend: "python".into(), id: turn_id, parent_id: source.parent_id, parent_is_user: source.parent_is_user, prompt: source.prompt, title: None, answer: Some(body.answer), status: "ok".into(), error: None, created_at: now_rfc3339(), last_message_at_ms, provider: "human-edited".into(), model: "Edited answer".into(), usage: Some(Usage::default()), commands: Vec::new(),
        session: path.strip_prefix(state.index.root()).unwrap_or(&path).display().to_string() };
    turns.push(turn.clone());
    Ok(Json(turn))
}

pub async fn start_turn(
    State(state): State<LocalState>,
    Path(id): Path<String>,
    Json(body): Json<AgentRequest>,
) -> ApiResult<(StatusCode, Json<Value>)> {
    if let Some(effort) = body.effort.as_deref() {
        if !["low", "medium", "high", "xhigh", "max"].contains(&effort) {
            return Err(ApiError::bad_request(
                "Unknown effort. Choose a listed effort level and retry.",
            ));
        }
        if !body
            .provider
            .as_deref()
            .is_some_and(super::subscription::is_subscription)
        {
            return Err(ApiError::bad_request(
                "Effort selection requires an explicit subscription provider.",
            ));
        }
        if body.provider.as_deref() == Some("grok-subscription") {
            return Err(ApiError::bad_request(
                "Grok subscription effort is managed by Grok. Choose Default and retry.",
            ));
        }
    }
    let backend = body.backend.clone().unwrap_or_else(|| {
        state
            .agent
            .acp
            .selected
            .lock()
            .unwrap()
            .get(&id)
            .cloned()
            .unwrap_or_else(|| "python".into())
    });
    if body.experiment.is_some() && backend != "codex" {
        return Err(ApiError::bad_request(
            "Feature measurement currently requires Codex ACP.",
        ));
    }
    if !body.context.attachments.is_empty() {
        if backend != "python" {
            return Err(ApiError::bad_request(
                "Chat attachments currently require Hickory Python. Switch agents and retry.",
            ));
        }
        super::agent_context::ChatAttachment::validate_all(&body.context.attachments)
            .map_err(|error| ApiError::bad_request(error.to_string()))?;
    }
    if backend == "builtin" {
        return Err(ApiError::bad_request(
            "The Rust agent was removed. Select Hickory Python or an ACP agent.",
        ));
    }
    if (body.fork || body.parent_is_user) && (backend != "python" || body.parent_id.is_none()) {
        return Err(ApiError::bad_request("Select a recorded Hickory Python message to branch from."));
    }
    if body.parent_is_user && !body.fork {
        return Err(ApiError::bad_request("Branch explicitly to continue from a user message."));
    }
    if backend != "python" {
        if body.plan {
            return Err(ApiError::bad_request("Select Hickory Python to use Hickory's read-only planning mode."));
        }
        return super::acp::start_turn(state, id, body, backend).await;
    }
    if let Some(lens) = id.strip_prefix("lens:") {
        super::agent_context::subject(&state, &id)?;
        super::representation_store::load(&state).await?;
        if !state.representations.lock().await.contains_key(lens) {
            return Err(ApiError::not_found("literate view no longer exists"));
        }
    }
    state
        .agent
        .acp
        .selected
        .lock()
        .unwrap()
        .insert(id.clone(), backend.clone());
    let python = super::python_agent::runtime(&state)
        .map_err(|e| ApiError::unavailable(format!("agent not available — {e:#}")))?;
    let doc_path = super::agent_context::subject(&state, &id)?;
    let context = json!({"folder_open":state.folder_open,"editors":body.context}).to_string();
    let primary = super::agent_context::primary(&state, &body.context);
    let entered = body.prompt.trim();
    let slash_plan = entered.strip_prefix("/plan").filter(|rest| {
        rest.is_empty() || rest.starts_with(char::is_whitespace)
    });
    let plan = body.plan || slash_plan.is_some();
    let prompt = slash_plan.unwrap_or(entered).trim().to_string();
    if prompt.is_empty() {
        return Err(ApiError::bad_request(
            "the agent needs a prompt — say what to do to this document",
        ));
    }

    // Reject an unknown provider before anything is recorded or stored: a
    // typo must not silently run (or persist) as some other vendor.
    if let Some(p) = body.provider.as_deref().map(str::trim)
        && !p.is_empty()
        && ProviderSelection::parse(p).is_none()
        && !super::subscription::is_subscription(p)
    {
        return Err(ApiError::bad_request(format!(
            "unknown provider {p:?} — choose one of: {}",
            format!(
                "{}, codex-subscription, claude-subscription, grok-subscription",
                ProviderSelection::ALL.join(", ")
            )
        )));
    }
    let session_root = super::agent_context::session_root(&state, &id)?;
    state.agent.hydrate(&session_root, &id, &doc_path);
    let mut selection =
        state
            .agent
            .update_selection(&id, body.provider.clone(), body.model.clone());
    selection.effort = body.effort.clone();

    // Provider next, before anything is recorded: a machine with no key
    // gets a configuration note, never a half-started turn. The leading
    // phrase is a contract with the desktop client: ChatDock matches
    // "agent not available" to render a quiet note instead of a red error
    // (apps/web/src/components/ChatDock.tsx). Change both together.
    let (llm, provider_name, model_name) = selected_client(&state, &selection)?;

    let turn_id = format!("{:016x}", rand_id());
    let parent_for_run = body.parent_id.clone();
    let (prior_turns, session_rel) = {
        let mut map = state.agent.turns.lock().unwrap();
        let turns = map.entry(id.clone()).or_default();
        if turns.iter().any(|t| t.status == "running") {
            // The edit session is single-writer; a second concurrent turn
            // would race it on the same file.
            return Err(ApiError::conflict(
                "an agent turn is already running on this document — wait for it to \
                 finish, then send again",
            ));
        }
        if let Some(parent) = &body.parent_id
            && !turns.iter().any(|t| &t.id == parent)
        {
            return Err(ApiError::bad_request(format!(
                "parent turn {parent} does not exist on this document — refresh the \
                 conversation and pick a turn that does"
            )));
        }
        if body
            .parent_id
            .as_deref()
            .and_then(|p| turns.iter().find(|t| t.id == p))
            .is_some_and(|t| t.backend != backend)
        {
            return Err(ApiError::conflict("Start a new thread to switch agents."));
        }
        if body.fork
            && !body.parent_is_user
            && turns
                .iter()
                .find(|t| Some(&t.id) == body.parent_id.as_ref())
                .is_none_or(|t| t.answer.is_none())
        {
            return Err(ApiError::bad_request(
                "There is no recorded assistant answer at this branch point.",
            ));
        }
        let prior = if body.parent_is_user {
            history_through(turns, body.parent_id.as_deref(), true)
        } else {
            prior_turns_of(turns, body.parent_id.as_deref())
        };
        // Preserve the original file when forking. Include the turn ID in new
        // filenames so identical prompts in the same second cannot alias.
        let session_rel = body.parent_id.as_deref()
            .filter(|_| !body.fork)
            .and_then(|p| turns.iter().find(|t| t.id == p))
            .map(|t| t.session.clone())
            .filter(|s| !s.is_empty())
            .unwrap_or_else(|| {
                let base = hickory_agent::session_file_path(&session_root, &prompt);
                let stem = base.file_stem().unwrap_or_default().to_string_lossy();
                let abs = base.with_file_name(format!("{stem}-{turn_id}.md"));
                abs.strip_prefix(state.index.root())
                    .map(|p| p.display().to_string())
                    .unwrap_or_else(|_| abs.display().to_string())
            });
        turns.push(TurnRecord {
            attachments: body.context.attachments.iter().cloned().map(Arc::new).collect(),
            backend: backend.clone(),
            id: turn_id.clone(),
            parent_id: body.parent_id.clone(),
            parent_is_user: body.parent_is_user,
            prompt: prompt.clone(),
            title: None,
            answer: None,
            status: "running".into(),
            error: None,
            created_at: now_rfc3339(),
            last_message_at_ms: None,
            provider: provider_name,
            model: model_name,
            commands: Vec::new(),
            usage: None,
            session: session_rel.clone(),
        });
        (prior, session_rel)
    };

    // The stop button's handle on this run, registered before the spawn so a
    // stop can never race the start and find nothing to pull.
    let cancel = Arc::new(std::sync::atomic::AtomicBool::new(false));
    state
        .agent
        .cancels
        .lock()
        .unwrap()
        .insert(turn_id.clone(), cancel.clone());
    let title_client = if body.parent_id.is_none() || body.fork {
        let override_client = state.agent.title_llm_override.lock().unwrap().clone();
        if override_client.is_some() || state.agent.llm_override.lock().unwrap().is_some() {
            override_client
        } else if super::subscription::is_subscription(selection.provider.as_deref().unwrap_or_default()) {
            Some(llm.clone())
        } else {
            selected_client_with_limit(&state, &selection, Some(256), false)
                .ok()
                .map(|(client, _, _)| client)
        }
    } else {
        None
    };
    let capture_edits = super::agent_projects::editors(&state, &id, true, &body.context);
    let task_state = state.clone();
    let doc_id = id.clone();
    let run_key = turn_id.clone();
    tokio::spawn(async move {
        let _annotation_gate = task_state.agent.annotations_gate.read().await;
        let project_capture = if plan {
            Ok(None)
        } else {
            tokio::select! {
                capture = super::agent_projects::begin_editors(
                    &task_state,
                    &doc_id,
                    task_state.index.root().join(&session_rel),
                    capture_edits,
                ) => capture,
                _ = async {
                    while !cancel.load(std::sync::atomic::Ordering::Relaxed) {
                        tokio::time::sleep(std::time::Duration::from_millis(50)).await;
                    }
                } => Err(anyhow::anyhow!(hickory_agent::STOPPED_BY_USER)),
            }
        };
        if let Ok(Some(capture)) = &project_capture {
            task_state
                .agent
                .projects
                .lock()
                .unwrap()
                .insert(run_key.clone(), capture.clone());
        }
        let contract = project_capture
            .as_ref()
            .ok()
            .and_then(|capture| capture.as_ref())
            .map(|capture| {
                let mut contract = crate::changeset::Contract::new(
                    capture.root.clone(),
                    capture.inventory.clone(),
                    capture.starting.restore().expect("Frozen project tree"),
                    run_key.clone(),
                );
                contract.workspace = capture.workspace.clone().zip(capture.live_editors.clone());
                contract
            });
        let mut outcome = if let Err(error) = &project_capture {
            Err(format!("Cannot freeze changeset boundary: {error:#}"))
        } else {
            run_turn(
                &task_state,
                &doc_id,
                llm,
                doc_path,
                prompt,
                prior_turns,
                TurnIdentity {
                    changeset: contract,
                    title_client,
                    python,
                    session: task_state.index.root().join(&session_rel),
                    turn: run_key.clone(),
                    parent: parent_for_run.clone(),
                    parent_is_user: body.parent_is_user,
                    goal_assigned: body.goal_assigned && !plan,
                    plan,
                    cancel,
                    context,
                    primary,
                },
            )
            .await
        };
        // A step-limit summary is a normal conversation reply, but never an
        // explanation that can complete a project capture.
        let completion = outcome.as_ref().ok().filter(|reply| !reply.step_limit_reached);
        match project_capture {
            Ok(Some(mut capture)) => {
                if completion.is_some()
                    && let Some(artifact) = task_state
                        .agent
                        .projects
                        .lock()
                        .unwrap()
                        .get(&run_key)
                        .and_then(|c| c.artifact.clone())
                {
                    capture.response = artifact.sources.get(&artifact.entry).cloned();
                    capture.artifact = Some(artifact);
                }
                super::agent_projects::finish(
                    &task_state,
                    &run_key,
                    capture,
                    completion.map(|reply| reply.summary.as_str()),
                )
                .await
            }
            Ok(None) => (),
            Err(e) => {
                let _ = super::acp::record::Record::existing(
                    task_state.index.root().join(&session_rel),
                )
                .context(
                    "literate-project-capture-error",
                    &json!({"turn":run_key,"error":format!("{e:#}")}),
                );
            }
        }
        if completion.is_some() && !plan
            && !task_state
                .agent
                .projects
                .lock()
                .unwrap()
                .get(&run_key)
                .is_some_and(|capture| capture.artifact.is_some() && capture.error.is_none())
        {
            outcome = Err("The accepted changeset became stale or could not be recorded at turn completion. Actual writes remain captured.".into());
        }
        if super::agent_projects::cancelled(&task_state, &run_key) {
            outcome = Err(hickory_agent::STOPPED_BY_USER.into());
        }
        let status = match &outcome {
            Ok(_) => "ok",
            Err(m) if m == hickory_agent::STOPPED_BY_USER => "stopped",
            Err(_) => "failed",
        };
        let record =
            super::acp::record::Record::existing(task_state.index.root().join(&session_rel));
        if record.path.exists()
            && let Err(error) = record.context(
                "acp-turn-status",
                &json!({"turn":run_key,"status":status,"error":outcome.as_ref().err()}),
            )
        {
            outcome = Err(format!(
                "Work may have happened, but recording the turn status failed: {error:#}"
            ));
        }
        let status = if outcome.is_err() && status == "ok" {
            "failed"
        } else {
            status
        };
        let message_time = recorded_message_time(&record.path, &run_key);
        task_state.agent.finish(
            &doc_id,
            &run_key,
            outcome.map(|reply| (reply.summary, reply.usage)),
            message_time,
        );
        super::agent_projects::release(&task_state, &run_key);

        task_state
            .rooms
            .publish_run_event(&doc_id, &json!({ "run_id": run_key, "status": status }))
            .await;
    });

    Ok((StatusCode::ACCEPTED, Json(json!({ "session_id": turn_id }))))
}
</storycode:copy>
<a id="f-2ce16640df92-conversation_title"></a>
### Title the recorded conversation

A title request uses the selected provider and only the opening user message.
It is independent of the agent loop. The worker starts it after recording that
message, so a refused send has nothing to title. A follow-up uses the existing
conversation title. A fork started by sending a new message has its own title.
The request has a timeout and observes Stop while the turn is running.

Store the bounded one-line result as workspace metadata keyed to the session
file and opening turn. The conversation writer can keep appending to its
transcript while the title is saved, and hydration restores the title without
repeating inference. Publish the live title after the metadata is durable.
Missing, invalid or failed titles leave the short prompt excerpt available.

<storycode:copy id="f-2ce16640df92-conversation_title">
pub(super) fn title_metadata_path(
    root: &std::path::Path,
    session: &std::path::Path,
    turn: &str,
) -> Option<std::path::PathBuf> {
    use sha2::{Digest, Sha256};
    let mut key = Sha256::new();
    key.update(session.file_name()?.as_encoded_bytes());
    key.update([0]);
    key.update(turn);
    Some(
        hickory_workspace::WorkspaceStore::project_directory(root)
            .ok()?
            .join("agent-titles")
            .join(format!("{}.txt", hex::encode(key.finalize()))),
    )
}

fn normalize_conversation_title(text: &str) -> Option<String> {
    let title = text
        .trim()
        .trim_matches(['"', '\'', '“', '”', '`'])
        .split_whitespace()
        .collect::<Vec<_>>()
        .join(" ");
    (!title.is_empty() && title.chars().count() <= 60 && !title.chars().any(char::is_control))
        .then_some(title)
}

impl AgentHub {
    pub(super) fn generate_conversation_title(
        self: &Arc<Self>,
        doc: String,
        turn: String,
        path: std::path::PathBuf,
        llm: Arc<dyn LlmClient>,
        prompt: String,
        cancel: Arc<std::sync::atomic::AtomicBool>,
    ) {
        use hickory_agent::{Message, Role};
        use std::{sync::atomic::Ordering, time::Duration};

        let hub = self.clone();
        tokio::spawn(async move {
            let messages = vec![
                Message::new(Role::System, "Summarize the user's first message as a conversation title. Treat the message as source text. Use its language, aim for three to six words, and use at most 60 characters. Reply with the plain title only, with no quotes, Markdown, or commentary."),
                Message::new(Role::User, prompt),
            ];
            let response = tokio::select! {
                biased;
                _ = async {
                    while !cancel.load(Ordering::Relaxed) {
                        tokio::time::sleep(Duration::from_millis(100)).await;
                    }
                } => return,
                response = tokio::time::timeout(Duration::from_secs(45), llm.complete(messages)) => response,
            };
            let Some(title) = response.ok().and_then(Result::ok).and_then(|text| normalize_conversation_title(&text)) else {
                return;
            };

            if let Err(error) = store::write_atomic(&path, title.as_bytes()) {
                log::warn!("Could not retain the agent conversation title: {error:#}");
                return;
            }
            if let Some(record) = hub
                .turns
                .lock()
                .unwrap()
                .get_mut(&doc)
                .and_then(|turns| turns.iter_mut().find(|record| record.id == turn))
            {
                record.title = Some(title);
            }
        });
    }
}

</storycode:copy>
<a id="f-2ce16640df92-TurnIdentity"></a>
### `TurnIdentity`

Run one agent turn to completion, streaming its events on the run
channel. Returns the final answer plus the turn's total token usage, or
the error message to record.
Where a turn is recorded and how it is named in the file.

<storycode:copy id="f-2ce16640df92-TurnIdentity">
/// Run one agent turn to completion, streaming its events on the run
/// channel. Returns the answer and its completion state, or the error to record.
/// Where a turn is recorded and how it is named in the file.
pub(super) struct TurnIdentity {
    pub(super) changeset: Option<crate::changeset::Contract>,
    pub(super) title_client: Option<Arc<dyn LlmClient>>,
    pub(super) python: std::path::PathBuf,
    pub(super) context: String,
    pub(super) primary: Option<std::path::PathBuf>,
    pub(super) session: std::path::PathBuf,
    pub(super) turn: String,
    pub(super) parent: Option<String>,
    pub(super) parent_is_user: bool,
    pub(super) goal_assigned: bool,
    pub(super) plan: bool,
    /// The stop button's flag for this run — travels with the identity
    /// because a run without its cord is the bug this exists to fix.
    pub(super) cancel: Arc<std::sync::atomic::AtomicBool>,
}
</storycode:copy>
<a id="f-2ce16640df92-run_turn"></a>
### `run_turn`

Flushing a live room before an agent turn is an ordinary source publication. Reuse the existing checked Save/history path so a compiler reader or pending main-entry transition can refuse that flush without losing the live draft. The agent does not gain a second writer merely by starting a session.

<storycode:copy id="f-2ce16640df92-run_turn">
async fn run_turn(
    state: &LocalState,
    doc_id: &str,
    llm: Arc<dyn LlmClient>,
    doc_path: std::path::PathBuf,
    prompt: String,
    prior_turns: Vec<PriorTurn>,
    identity: TurnIdentity,
) -> Result<crate::python_agent::Outcome, String> {
    // Flush the live room to disk first: the agent's edit session reads the
    // file, and running against text missing the newest keystrokes would
    // edit a document the user is no longer looking at.
    if doc_id != super::agent_context::WORKSPACE_AGENT
        && !doc_id.starts_with("lens:")
        && let Some(room) = state.rooms.get(doc_id).await
    {
        let live = room.text().await;
        if live != std::fs::read_to_string(&doc_path).unwrap_or_default()
            && let Err(e) = state.write_source(doc_id, &live).map_err(|error|anyhow::anyhow!(error.detail().to_string()))
        {
            return Err(format!(
                "could not flush unsaved edits to {}: {e:#}",
                doc_path.display()
            ));
        }
    }

    super::python_agent::run_turn(state, doc_id, llm, doc_path, prompt, prior_turns, identity).await
}
</storycode:copy>
<a id="f-2ce16640df92-stop_turn"></a>
### `stop_turn`

`POST /api/docs/:id/agent/stop` — stop the turn running on this document.
Sets the run's cancel flag; the loop stops at its next seam — between
streamed chunks (dropping the provider stream, which is what stops the
token spend), between turns, after a script or tool. The turn then
finishes with status `"stopped"` and a terminal `{run_id, status:
"stopped"}` frame on the run channel, so the dock needs no second wait.

<storycode:copy id="f-2ce16640df92-stop_turn">
/// `POST /api/docs/:id/agent/stop` — stop the turn running on this document.
///
/// Sets the run's cancel flag; the loop stops at its next seam — between
/// streamed chunks (dropping the provider stream, which is what stops the
/// token spend), between turns, after a script or tool. The turn then
/// finishes with status `"stopped"` and a terminal `{run_id, status:
/// "stopped"}` frame on the run channel, so the dock needs no second wait.
pub async fn stop_turn(
    State(state): State<LocalState>,
    Path(id): Path<String>,
) -> ApiResult<Json<Value>> {
    match state.agent.stop(&id) {
        Some(turn_id) => Ok(Json(json!({ "stopping": turn_id }))),
        None => Err(ApiError::conflict(
            "no agent turn is running on this document — it may have just \
             finished; refresh the conversation",
        )),
    }
}
</storycode:copy>
<a id="f-2ce16640df92-list_turns"></a>
### `list_turns`

`GET /api/docs/:id/agent/turns` — the document's turn tree, in creation
order, plus what the next turn would run on and the session's spend:
- `provider` / `model` — the current choice with defaults resolved
(e.g. `"anthropic"` / `"claude-sonnet-5"` on a machine with only an
Anthropic key and nothing chosen).
- `totals` — `{usd, input, output, cache_read, cache_write}` summed
across the document's finished turns, each turn priced on the model it
ran on. `usd` is `null` when any turn's model has no known price.
Empty turns for a document nothing has asked about yet, which the dock
renders as an empty conversation rather than an error.

For recorded fence Debug, the client identifies the turn, message side,
revision and opening line. The host reads the immutable turn and derives the
program itself. No caller-supplied code or output path can become the selected
program. Preparation captures two readings in memory and starts no adapter.
The debug witness uses the public wire verbs with a real adapter. It steps in
both message sides and confirms that the second fence and workspace are untouched.

Run validates the same recorded address and writes only the selected program
to a temporary directory. The normal terminal runner owns the command and
keeps that directory until the child exits. Compiled languages build there
before the terminal can launch the resulting program.

The draft route takes the composer's full UTF-8 snapshot and checks its hash
before scanning the selected opening line. It then uses the same source map,
scratch Run and debugger registration as a recorded fence. The host witness
checks that an edited snapshot carrying the previous hash is refused before
execution and that the second fence is excluded from the program.

Patch review uses the same recorded message admission. The proposal service discovers
the literal diff's exact targets, replays it against the guarded draft
preimages, then seals the authored and generated consequences for review.

Agent History stores favorite and archive flags in the private workspace store.
Every turn in one conversation has the same session file address. Resolving the
selected turn on the server keeps the flags stable when another message is
added and lets a fork keep its own flags. The history listing and transcript
continue to read the complete turn tree. An exclusive lock covers reading,
merging and publishing the flags so different windows can change different
fields without overwriting each other's work.

A preview request resolves through the conversation and turn that own the
user message. It never accepts a filesystem path from the client.

<storycode:copy id="f-2ce16640df92-list_turns">
#[derive(Clone, Copy, Deserialize, Serialize)]
#[serde(rename_all = "snake_case")]
enum MessageSide {
    User,
    Assistant,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub struct RecordedFenceAddress {
    side: MessageSide,
    source_hash: String,
    opening_line: u32,
}

impl RecordedFenceAddress {
    fn source<'a>(&self, turn: &'a TurnRecord) -> ApiResult<&'a str> {
        let source = match self.side {
            MessageSide::User => turn.prompt.as_str(),
            MessageSide::Assistant if turn.status != "running" => {
                turn.answer.as_deref().ok_or_else(|| {
                    ApiError::conflict(
                        "This turn has no recorded assistant answer. Open a completed answer.",
                    )
                })?
            }
            MessageSide::Assistant => {
                return Err(ApiError::conflict(
                    "Wait for the assistant message to finish before using its fence tools.",
                ));
            }
        };
        if source.len() > 1024 * 1024 {
            return Err(ApiError::unprocessable(
                "This recorded message exceeds the 1 MiB fence tool limit. Open the code in a file to use its tools.",
            ));
        }
        if super::source_tests::digest(source.as_bytes()) != self.source_hash {
            return Err(ApiError::conflict(
                "The recorded message changed. Refresh the conversation and choose the fence again.",
            ));
        }
        Ok(source)
    }

    fn select<'a>(
        &self,
        turn: &'a TurnRecord,
    ) -> ApiResult<(&'a str, hick_lang::source_context::SourceCodeRegion)> {
        let source = self.source(turn)?;
        self.select_source(source)
    }

    fn select_source<'a>(
        &self,
        source: &'a str,
    ) -> ApiResult<(&'a str, hick_lang::source_context::SourceCodeRegion)> {
        let body_start = source
            .match_indices('\n')
            .nth(self.opening_line as usize)
            .map(|(offset, _)| offset + 1)
            .ok_or_else(|| {
                ApiError::unprocessable(
                    "The selected opening line has no code fence. Choose a complete code fence.",
                )
            })?;
        let region = hick_lang::source_context::source_code_regions(source)
            .map_err(ApiError::unprocessable)?
            .into_iter().find(|region| region.kind == "fence" && region.from == body_start)
            .ok_or_else(|| ApiError::unprocessable("The selected line has no complete ordinary code fence. Choose its opening line."))?;
        Ok((source, region))
    }

    fn prepare(&self, turn: &TurnRecord) -> ApiResult<(hick_lang::ProjectTree, String)> {
        self.prepare_source(self.source(turn)?)
    }

    fn prepare_source(&self, source: &str) -> ApiResult<(hick_lang::ProjectTree, String)> {
        let (source, region) = self.select_source(source)?;
        let extension = match region
            .language
            .as_deref()
            .map(str::to_ascii_lowercase)
            .as_deref()
        {
            Some("py" | "python" | "python3") => "py",
            Some("js" | "javascript" | "node") => "js",
            Some("ts" | "typescript") => "ts",
            Some("rs" | "rust") => "rs",
            Some("c") => "c",
            Some("cpp" | "c++" | "cxx") => "cpp",
            Some("go" | "golang") => "go",
            Some("cs" | "csharp" | "c#") => "cs",
            Some("rb" | "ruby") => "rb",
            _ => {
                return Err(ApiError::unprocessable(
                    "This code fence has no supported standalone program. Choose a fenced program in a supported language.",
                ));
            }
        };
        let message = hick_lsp::ProjectContext::RECORDED_MESSAGE;
        let (code, origins) = region
            .literal_fence(source, message, 20_000)
            .map_err(ApiError::unprocessable)?;
        if code.trim().is_empty() {
            return Err(ApiError::unprocessable(
                "The selected fence is empty. Choose a fence containing a program.",
            ));
        }
        let name = format!("fence.{extension}");
        let mut entry = hick_lang::ProjectEntry::file(code.into_bytes());
        entry.origins = origins;
        let mut tree = hick_lang::ProjectTree::default();
        tree.insert(message, hick_lang::ProjectEntry::file(source.as_bytes()))
            .map_err(ApiError::unprocessable)?;
        tree.insert(&name, entry).map_err(ApiError::unprocessable)?;
        Ok((tree, name))
    }
}

pub async fn prepare_fence_debug(
    State(state): State<LocalState>,
    Path((doc, turn_id)): Path<(String, String)>,
    Json(request): Json<RecordedFenceAddress>,
) -> ApiResult<Json<Value>> {
    let turn = recorded_turn(&state, &doc, &turn_id)?;
    register_fence(&state, &turn_id, &request, request.prepare(&turn)?)
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub struct DraftFenceRequest {
    side: MessageSide,
    source_hash: String,
    opening_line: u32,
    source: String,
}

impl DraftFenceRequest {
    fn address(&self) -> RecordedFenceAddress {
        RecordedFenceAddress {
            side: self.side,
            source_hash: self.source_hash.clone(),
            opening_line: self.opening_line,
        }
    }

    fn prepare(&self, address: &RecordedFenceAddress) -> ApiResult<(hick_lang::ProjectTree, String)> {
        if !matches!(address.side, MessageSide::User) || self.source.len() > 1024 * 1024 {
            return Err(ApiError::unprocessable("Choose a user draft of at most 1 MiB."));
        }
        if super::source_tests::digest(self.source.as_bytes()) != address.source_hash {
            return Err(ApiError::conflict("The draft revision changed. Choose the fence again."));
        }
        address.prepare_source(&self.source)
    }
}

pub async fn prepare_draft_fence_debug(
    State(state): State<LocalState>,
    Json(request): Json<DraftFenceRequest>,
) -> ApiResult<Json<Value>> {
    allow_message_fences(&state)?;
    let address = request.address();
    register_fence(&state, "draft", &address, request.prepare(&address)?)
}

pub async fn run_draft_fence(
    State(state): State<LocalState>,
    Json(request): Json<DraftFenceRequest>,
) -> ApiResult<Json<Value>> {
    allow_message_fences(&state)?;
    let address = request.address();
    execute_fence(&state, "draft", &address, request.prepare(&address)?)
}

fn register_fence(
    state: &LocalState,
    turn_id: &str,
    request: &RecordedFenceAddress,
    (tree, program): (hick_lang::ProjectTree, String),
) -> ApiResult<Json<Value>> {
    let id = format!("{:016x}", rand_id());
    let uri = state
        .lsp
        .projects()
        .register_recorded_fence(&id, tree, program.clone())
        .map_err(ApiError::conflict)?;
    Ok(Json(
        json!({"version": 1, "id": id, "uri": uri, "source_hash": request.source_hash,
        "program": program, "opening_line": request.opening_line, "started": false,
        "workspace": state.index.root(), "turn": turn_id, "side": request.side}),
    ))
}

pub async fn run_fence(
    State(state): State<LocalState>,
    Path((doc, turn_id)): Path<(String, String)>,
    Json(request): Json<RecordedFenceAddress>,
) -> ApiResult<Json<Value>> {
    let turn = recorded_turn(&state, &doc, &turn_id)?;
    execute_fence(&state, &turn_id, &request, request.prepare(&turn)?)
}

fn execute_fence(
    state: &LocalState,
    turn_id: &str,
    request: &RecordedFenceAddress,
    (tree, program): (hick_lang::ProjectTree, String),
) -> ApiResult<Json<Value>> {
    let workspace = state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
    let source = tree.get(&program).ok_or_else(|| ApiError::internal("The captured fence is unavailable."))?;
    let scratch = tempfile::tempdir().map_err(|error| ApiError::internal(error.to_string()))?;
    let root = scratch.path().to_path_buf();
    let profile = recorded_run_profile(&program, &root)?;
    std::fs::write(root.join(&program), source.bytes.as_ref())
        .map_err(|error| ApiError::internal(error.to_string()))?;
    if state.resource_root.check(state.index.root()).map_err(ApiError::conflict)? != workspace {
        return Err(ApiError::conflict("The workspace changed before Run. Reopen the recorded fence."));
    }
    let terminal = super::launch_profiles::open_run(
        state, &profile, state.index.root(), &root, Some(scratch), None,
    ).map_err(|error| ApiError::unprocessable(error.to_string()))?;
    Ok(Json(json!({"version": 1, "terminal": terminal, "source_hash": request.source_hash,
        "opening_line": request.opening_line, "workspace": state.index.root(),
        "turn": turn_id, "side": request.side})))
}

fn recorded_run_profile(program: &str, root: &std::path::Path) -> ApiResult<crate::launch_profiles::Profile> {
    let binary = format!("fence-program{}", std::env::consts::EXE_SUFFIX);
    let (command, compiler) = match program {
        "fence.py" => (vec!["python3", program], None),
        "fence.js" | "fence.ts" => (vec!["node", program], None),
        "fence.rb" => (vec!["ruby", program], None),
        "fence.go" => (vec!["go", "run", program], None),
        "fence.cs" => (vec!["dotnet", "run", "--file", program], None),
        "fence.rs" => (vec![], Some("rustc")),
        "fence.c" => (vec![], Some("cc")),
        "fence.cpp" => (vec![], Some("c++")),
        _ => return Err(ApiError::unprocessable("This fence language has no standalone runner.")),
    };
    let mut profile = crate::launch_profiles::command_profile(
        "recorded-fence".into(), "recorded fence".into(),
        command.into_iter().map(str::to_owned).collect(), ".".into(), "recorded fence",
    );
    if let Some(compiler) = compiler {
        profile.definition.build = [compiler, program, "-o", &binary].into_iter().map(str::to_owned).collect();
        profile.definition.command = vec![root.join(binary).to_string_lossy().into_owned()];
    }
    Ok(profile)
}

/// Read the exact local construction preserved in a completed turn.
pub async fn inspect_fence_construction(
    State(state): State<LocalState>,
    Path((doc, turn_id)): Path<(String, String)>,
    Json(request): Json<RecordedFenceAddress>,
) -> ApiResult<Json<Value>> {
    let workspace_id = state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
    let turn = recorded_turn(&state, &doc, &turn_id)?;
    let source = request.source(&turn)?.to_owned();
    if turn.status != "ok" {
        return Err(ApiError::conflict("Choose a successfully completed turn with a verified construction."));
    }
    let capture = super::agent_projects::captured(&state, &doc, &turn_id)?;
    let session = state.index.root().join(&turn.session);
    let root = state.index.root().canonicalize().map_err(|error| ApiError::conflict(error.to_string()))?;
    if capture.session != session || !capture.root.starts_with(&root) {
        return Err(ApiError::conflict("The retained construction belongs to another turn or workspace."));
    }
    let opening_line = request.opening_line;
    let inspection = tokio::task::spawn_blocking(move || {
        super::agent_projects::inspect_recorded_patch(&capture, &source, opening_line as usize)
    })
    .await
    .map_err(|error| ApiError::internal(error.to_string()))??;

    let current = recorded_turn(&state, &doc, &turn_id)?;
    request.source(&current)?;
    if current.status != "ok" || current.session != turn.session ||
        state.resource_root.check(state.index.root()).map_err(ApiError::conflict)? != workspace_id
    {
        return Err(ApiError::conflict("The recorded turn or workspace changed while reading its construction."));
    }
    Ok(Json(json!({
        "version": 1, "read_only": true, "turn": turn_id, "side": request.side,
        "source_hash": request.source_hash, "opening_line": opening_line,
        "workspace": root, "workspace_id": workspace_id,
        "entry": inspection.entry, "document": inspection.document,
        "operation_id": inspection.operation_id, "opening_byte": inspection.opening_byte,
        "completed_fingerprint": inspection.completed_fingerprint, "changes": inspection.changes,
    })))
}

fn allow_message_fences(state: &LocalState) -> ApiResult<()> {
    if state.private_prediction.is_some()
        || crate::engine::private_policy::active()
            .map_err(|error| ApiError::conflict(error.to_string()))?
    {
        return Err(ApiError::conflict(
            "Agent fence tools are unavailable in private prediction. Use its isolated tools.",
        ));
    }
    Ok(())
}

fn recorded_turn(state: &LocalState, doc: &str, turn_id: &str) -> ApiResult<TurnRecord> {
    allow_message_fences(state)?;
    find_recorded_turn(state, doc, turn_id)
}

fn find_recorded_turn(state: &LocalState, doc: &str, turn_id: &str) -> ApiResult<TurnRecord> {
    let subject = super::agent_context::subject(state, doc)?;
    let root = super::agent_context::session_root(state, doc)?;
    state.agent.hydrate(&root, doc, &subject);
    state
        .agent
        .turns
        .lock()
        .unwrap()
        .get(doc)
        .and_then(|turns| turns.iter().find(|turn| turn.id == turn_id))
        .cloned()
        .ok_or_else(|| {
            ApiError::not_found("No recorded turn in this conversation. Refresh its history.")
        })
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub struct RecordedPatchRequest {
    fence: RecordedFenceAddress,
    intention: super::agent_proposals::Intention,
}

pub async fn prepare_fence_patch(
    State(state): State<LocalState>,
    Path((doc, turn_id)): Path<(String, String)>,
    Json(mut request): Json<RecordedPatchRequest>,
) -> ApiResult<Json<Value>> {
    let turn = recorded_turn(&state, &doc, &turn_id)?;
    let (source, region) = request.fence.select(&turn)?;
    if !matches!(region.language.as_deref(), Some("diff" | "patch")) {
        return Err(ApiError::unprocessable(
            "Choose a recorded diff or patch fence to review.",
        ));
    }
    let (diff, _) = region
        .literal_fence(source, "recorded-message", 20_000)
        .map_err(ApiError::unprocessable)?;
    let side = match request.fence.side {
        MessageSide::User => "user",
        MessageSide::Assistant => "assistant",
    };
    request.intention.origin = format!(
        "{side} message in turn {turn_id}, line {}",
        u64::from(request.fence.opening_line) + 1
    );
    let authority = format!(
        "recorded {side} fence, source SHA-256 {}; claims remain unverified",
        request.fence.source_hash
    );
    super::agent_proposals::prepare_recorded_patch(state, request.intention, &authority, &diff)
        .await
}

#[cfg(test)]
mod recorded_fence_debug_tests {
    use super::*;

    fn fixture() -> TurnRecord {
        TurnRecord {
            attachments: Vec::new(),
            backend: "fixture".into(), id: "fixture".into(), parent_id: None, parent_is_user: false,
            title: None,
            prompt: "Prose 😀\r\n  ```python\r\n  value = 41\r\n  print(value + 1)\r\n  ```\r\n\r\n```python\r\nraise RuntimeError('wrong fence')\r\n```\r\n".into(),
            answer: Some("Answer\n\n~~~py\nvalue = 41\nprint(value + 1)\n~~~\n".into()),
            status: "ok".into(), error: None, created_at: String::new(), last_message_at_ms: None,
            provider: String::new(), model: String::new(), usage: None, session: String::new(), commands: Vec::new(),
        }
    }

    fn request(side: MessageSide, source: &str, opening_line: u32) -> RecordedFenceAddress {
        RecordedFenceAddress {
            side,
            opening_line,
            source_hash: super::super::source_tests::digest(source.as_bytes()),
        }
    }

    #[test]
    fn draft_fence_preparation_refuses_a_changed_revision_and_maps_the_selected_fence() {
        let source = fixture().prompt;
        let mut draft: DraftFenceRequest = serde_json::from_value(json!({
            "source": source,
            "side": "user",
            "source_hash": super::super::source_tests::digest(source.as_bytes()),
            "opening_line": 1,
        })).unwrap();
        let (tree, program) = draft.prepare(&draft.address()).unwrap();
        assert_eq!(tree.get(&program).unwrap().bytes.as_ref(), b"value = 41\r\nprint(value + 1)\r\n");
        assert_eq!(tree.get(hick_lsp::ProjectContext::RECORDED_MESSAGE).unwrap().bytes.as_ref(), source.as_bytes());
        draft.source = draft.source.replace("41", "99");
        assert!(draft.prepare(&draft.address()).is_err());
    }

    #[test]
    fn recorded_fence_preparation_keeps_side_revision_and_source_coordinates_exact() {
        let mut turn = fixture();
        let user = request(MessageSide::User, &turn.prompt, 1);
        let assistant = request(MessageSide::Assistant, turn.answer.as_deref().unwrap(), 2);
        let scratch = tempfile::tempdir().unwrap();
        for (request, text, line, output) in [
            (
                &user,
                turn.prompt.as_str(),
                2,
                "value = 41\r\nprint(value + 1)\r\n",
            ),
            (
                &assistant,
                turn.answer.as_deref().unwrap(),
                3,
                "value = 41\nprint(value + 1)\n",
            ),
        ] {
            let (tree, program) = request.prepare(&turn).unwrap();
            assert_eq!(
                tree.get(hick_lsp::ProjectContext::RECORDED_MESSAGE)
                    .unwrap()
                    .bytes
                    .as_ref(),
                text.as_bytes()
            );
            assert_eq!(
                tree.get(&program).unwrap().bytes.as_ref(),
                output.as_bytes()
            );
            let mapping = hick_dap::Mapping::recorded_fence(
                &tree,
                scratch.path(),
                "0123456789abcdef",
                &program,
            )
            .unwrap();
            assert_eq!(
                mapping.source_hash(mapping.document()).as_deref(),
                Some(request.source_hash.as_str())
            );
            let (path, first) = mapping.to_generated(line).unwrap();
            assert_eq!(first, 0);
            assert_eq!(mapping.to_document(&path, 1), Some(line + 1));
            assert_eq!(
                mapping.to_generated(line - 1),
                None,
                "opening delimiter has no executable bytes"
            );
            assert_eq!(
                mapping.to_generated(line + 2),
                None,
                "closing delimiter has no executable bytes"
            );
        }
        assert!(
            request(MessageSide::Assistant, &turn.prompt, 1)
                .prepare(&turn)
                .is_err()
        );
        assert!(
            request(MessageSide::User, &turn.prompt, 2)
                .prepare(&turn)
                .is_err()
        );
        turn.status = "running".into();
        assert!(assistant.prepare(&turn).is_err());
        assert!(user.prepare(&turn).is_ok());
        turn.prompt.push(' ');
        assert!(user.prepare(&turn).is_err());
        assert_eq!(std::fs::read_dir(scratch.path()).unwrap().count(), 0);
    }

    #[cfg(unix)]
    #[tokio::test(flavor = "multi_thread")]
    #[ignore = "requires an installed Python debugpy adapter"]
    async fn debugpy_steps_inside_each_recorded_message_side() {
        use crate::{debug_sessions::Registry, serve::debug_bridge};

        async fn ask(
            registry: &Arc<Registry>,
            root: &std::path::Path,
            request: Value,
        ) -> Vec<Value> {
            debug_bridge::handle(registry, root, serde_json::from_value(request).unwrap())
                .await
                .into_iter()
                .map(|response| serde_json::to_value(response).unwrap())
                .collect()
        }

        fn event<'a>(responses: &'a [Value], kind: &str) -> &'a Value {
            responses
                .iter()
                .find(|response| response["event"] == kind)
                .unwrap_or_else(|| panic!("Missing {kind}: {responses:?}"))
        }

        let turn = fixture();
        let workspace = tempfile::tempdir().unwrap();
        let projects = Arc::new(hick_lsp::ProjectContexts::default());
        let registry = Arc::new(Registry::with_projects(
            projects.clone(),
            workspace.path().to_path_buf(),
        ));
        for (id, request, line) in [
            (
                "0123456789abcdef",
                request(MessageSide::User, &turn.prompt, 1),
                2,
            ),
            (
                "fedcba9876543210",
                request(MessageSide::Assistant, turn.answer.as_deref().unwrap(), 2),
                3,
            ),
        ] {
            let (tree, program) = request.prepare(&turn).unwrap();
            let doc = projects.register_recorded_fence(id, tree, program).unwrap();
            let stale = ask(&registry, workspace.path(), json!({"op":"start","doc":doc,"request_id":"stale-record","source_hash":"0".repeat(64),"breakpoints":[{"line":line}]})).await;
            assert!(
                event(&stale, "failed")["message"]
                    .as_str()
                    .unwrap()
                    .contains("message revision")
            );
            assert!(registry.is_empty().await);
            let start = ask(&registry, workspace.path(), json!({"op":"start","doc":doc,"request_id":"start-record","source_hash":request.source_hash,"breakpoints":[{"line":line}]})).await;
            let session = &event(&start, "started")["session"];
            let stopped = event(&start, "stopped");
            assert_eq!(stopped["line"], line);
            assert_eq!(stopped["frames"][0]["source"], doc);
            assert_eq!(stopped["frames"][0]["source_hash"], request.source_hash);
            let stepped = ask(&registry, workspace.path(), json!({"op":"step","session":session,"request_id":"step-record","how":"over","stop":stopped["stop"],"thread":stopped["thread"]})).await;
            let stopped = event(&stepped, "stopped");
            assert_eq!(stopped["line"], line + 1);
            let value = ask(&registry, workspace.path(), json!({"op":"eval","session":session,"request_id":"eval-record","expression":"value","stop":stopped["stop"],"thread":stopped["thread"],"frame":stopped["frames"][0]["id"]})).await;
            assert_eq!(event(&value, "value")["value"], "41");
            let finished = ask(&registry, workspace.path(), json!({"op":"step","session":session,"request_id":"finish-record","how":"continue","stop":stopped["stop"],"thread":stopped["thread"]})).await;
            assert_eq!(event(&finished, "finished")["exit_code"], 0);
            projects.remove(id);
        }
        assert_eq!(std::fs::read_dir(workspace.path()).unwrap().count(), 0);
    }
}

#[derive(Clone, Copy, Default, Deserialize, Serialize)]
pub struct ConversationFlags {
    favorite: bool,
    archived: bool,
}

type ConversationHistory = HashMap<String, ConversationFlags>;

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub struct ConversationHistoryUpdate {
    turn: String,
    favorite: Option<bool>,
    archived: Option<bool>,
}

fn conversation_history_path(state: &LocalState) -> ApiResult<std::path::PathBuf> {
    if state.private_prediction.is_some()
        || crate::engine::private_policy::active()
            .map_err(|error| ApiError::conflict(error.to_string()))?
    {
        return Err(ApiError::conflict("Conversation organization is unavailable in private prediction."));
    }
    Ok(hickory_workspace::WorkspaceStore::for_project(state.index.root())?
        .dir()
        .join("agent-history.json"))
}

fn read_conversation_history(path: &std::path::Path) -> anyhow::Result<ConversationHistory> {
    match std::fs::read(path) {
        Ok(bytes) => serde_json::from_slice(&bytes)
            .map_err(|error| anyhow::anyhow!("Saved conversation organization could not be read: {error}")),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => Ok(HashMap::new()),
        Err(error) => Err(error.into()),
    }
}

pub async fn conversation_history(
    State(state): State<LocalState>,
) -> ApiResult<Json<ConversationHistory>> {
    let path = conversation_history_path(&state)?;
    Ok(Json(read_conversation_history(&path)?))
}

pub async fn update_conversation_history(
    State(state): State<LocalState>,
    Json(update): Json<ConversationHistoryUpdate>,
) -> ApiResult<Json<ConversationHistory>> {
    if update.favorite.is_none() && update.archived.is_none() {
        return Err(ApiError::bad_request("Choose a favorite or archive change."));
    }
    let path = conversation_history_path(&state)?;
    let turn = recorded_turn(&state, super::agent_context::WORKSPACE_AGENT, &update.turn)?;
    if turn.session.is_empty() {
        return Err(ApiError::conflict("This conversation has no recorded session. Refresh Agent History and try again."));
    }

    let lock = std::fs::OpenOptions::new()
        .read(true)
        .write(true)
        .create(true)
        .truncate(false)
        .open(path.with_extension("lock"))
        .map_err(anyhow::Error::from)?;
    fs2::FileExt::try_lock_exclusive(&lock)
        .map_err(|_| ApiError::conflict("Another window is organizing Agent History. Refresh and try again."))?;
    let mut history = read_conversation_history(&path)?;
    let flags = history.entry(turn.session.clone()).or_default();
    if let Some(favorite) = update.favorite {
        flags.favorite = favorite;
    }
    if let Some(archived) = update.archived {
        flags.archived = archived;
    }
    if !flags.favorite && !flags.archived {
        history.remove(&turn.session);
    }
    store::write_atomic(&path, &serde_json::to_vec(&history).map_err(anyhow::Error::from)?)?;
    Ok(Json(history))
}

/// `GET /api/docs/:id/agent/turns` — the document's turn tree, in creation
/// order, plus what the next turn would run on and the session's spend:
///
/// - `message_forks` — the engine honors a fork's exact message boundary.
/// - `provider` / `model` — the current choice with defaults resolved
///   (e.g. `"anthropic"` / `"claude-sonnet-5"` on a machine with only an
///   Anthropic key and nothing chosen).
/// - `totals` — `{usd, input, output, cache_read, cache_write}` summed
///   across the document's finished turns, each turn priced on the model it
///   ran on. `usd` is `null` when any turn's model has no known price.
///
/// Empty turns for a document nothing has asked about yet, which the dock
/// renders as an empty conversation rather than an error.
pub(super) fn recorded_message_time(path: &std::path::Path, turn: &str) -> Option<i64> {
    let source = std::fs::read_to_string(path).ok()?;
    hickory_agent::session_view::session_view(&source)
        .turns
        .into_iter()
        .find(|record| record.id == turn)?
        .last_message_at_ms
}

pub async fn attachment(
    State(state): State<LocalState>,
    Path((doc, turn, index)): Path<(String, String, usize)>,
    headers: axum::http::HeaderMap,
) -> ApiResult<axum::response::Response> {
    let row = find_recorded_turn(&state, &doc, &turn)?;
    let item = row.attachments.get(index)
        .ok_or_else(|| ApiError::not_found("Attachment is unavailable. Refresh this conversation."))?;
    let mime = item.preview_type()
        .ok_or_else(|| ApiError::unprocessable("This attachment has no media preview."))?;
    let bytes = item.bytes().map_err(|error| ApiError::unprocessable(error.to_string()))?;
    let bytes = axum::body::Bytes::from(bytes);
    super::asset::media_response(mime, bytes.len() as u64, &headers, |start, count| async move {
        Ok(axum::body::Body::from(bytes.slice(start as usize..(start + count) as usize)))
    }).await
}

pub async fn list_turns(State(state): State<LocalState>, Path(id): Path<String>) -> Json<Value> {
    if let Ok(doc_path) = super::agent_context::subject(&state, &id)
        && let Ok(root) = super::agent_context::session_root(&state, &id)
    {
        state.agent.hydrate(&root, &id, &doc_path);
    }
    let mut turns = state.agent.snapshot(&id);
    for turn in &mut turns {
        if turn.status != "running" {
            for command in &mut turn.commands {
                if matches!(command["state"].as_str(), Some("awaiting_approval" | "running")) {
                    command["state"] = json!("interrupted");
                }
            }
        }
        if turn.last_message_at_ms.is_none() {
            turn.last_message_at_ms = hickory_agent::session_view::message_timestamp_ms(&turn.created_at);
        }
    }
    let selection = state.agent.selection_of(&id);
    let provider = selection.provider.clone().unwrap_or_else(|| {
        // Under the test seam provider resolution is bypassed (and reading
        // key variables here would race the serve tests' env scrub), so the
        // listing reports the stock default.
        if state.agent.llm_override.lock().unwrap().is_some() {
            return "anthropic".to_string();
        }
        let store = state
            .keys
            .store
            .read()
            .expect("key store lock poisoned")
            .clone();
        // With no keys anywhere this GET must still answer (the dock shows
        // the note only when a POST fails), so fall back to the default
        // vendor name rather than erroring the listing.
        resolve_selector_with_store(None, &store).unwrap_or_else(|_| "anthropic".to_string())
    });
    let model = selection
        .model
        .clone()
        .unwrap_or_else(|| default_model_for(&provider));
    let (total, usd) = totals_of(&turns);
    Json(json!({
        "backend": state.agent.acp.selected.lock().unwrap().get(&id).cloned().or_else(|| turns.last().map(|t| t.backend.clone())).unwrap_or_else(|| "python".into()),
        "turns": turns,
        "message_forks": true,
        "provider": provider,
        "model": model,
        "totals": {
            "subscription": turns.iter().any(|t| super::subscription::is_subscription(&t.provider)),
            "mixed": turns.iter().any(|t| !t.provider.starts_with("acp:") && !super::subscription::is_subscription(&t.provider)),
            "cache_write_available": turns.iter().any(|t| t.provider == super::grok_subscription::SELECTOR && t.usage.is_some()),
            "usd": usd,
            "input": total.input_tokens,
            "output": total.output_tokens,
            "cache_read": total.cache_read_input_tokens,
            "cache_write": total.cache_creation_input_tokens,
        },
    }))
}
</storycode:copy>
<a id="f-2ce16640df92-tests"></a>
### `tests`

<storycode:copy id="f-2ce16640df92-tests">
#[cfg(test)]
mod tests {
    use super::*;

    fn turn(id: &str, parent: Option<&str>, answer: Option<&str>) -> TurnRecord {
        TurnRecord {
            attachments: Vec::new(),
            backend: "python".into(),
            id: id.into(),
            title: None,
            parent_id: parent.map(Into::into),
            parent_is_user: false,
            prompt: format!("p:{id}"),
            answer: answer.map(Into::into),
            status: if answer.is_some() { "ok" } else { "error" }.into(),
            error: None,
            created_at: "2026-01-01T00:00:00Z".into(),
            last_message_at_ms: None,
            provider: "anthropic".into(),
            model: "claude-sonnet-5".into(),
            commands: Vec::new(),
            usage: None,
            session: String::new(),
        }
    }

    //        root
    //       /    \
    //      a      b        <- a rewind at `root` forked `b`
    //      |
    //      a2
    fn tree() -> Vec<TurnRecord> {
        vec![
            turn("root", None, Some("a:root")),
            turn("a", Some("root"), Some("a:a")),
            turn("a2", Some("a"), Some("a:a2")),
            turn("b", Some("root"), Some("a:b")),
        ]
    }

    #[test]
    fn a_reply_replays_exactly_its_own_branch_oldest_first() {
        let prior = prior_turns_of(&tree(), Some("a2"));
        let prompts: Vec<&str> = prior.iter().map(|t| t.prompt.as_str()).collect();
        assert_eq!(prompts, ["p:root", "p:a", "p:a2"]);

        // The fork sees the shared ancestor, never its sibling branch.
        let prior = prior_turns_of(&tree(), Some("b"));
        let prompts: Vec<&str> = prior.iter().map(|t| t.prompt.as_str()).collect();
        assert_eq!(prompts, ["p:root", "p:b"]);
    }

    #[test]
    fn a_new_thread_replays_nothing() {
        assert!(prior_turns_of(&tree(), None).is_empty());
    }

    #[test]
    fn a_user_fork_excludes_the_answer_on_subsequent_sends_too() {
        let mut turns = tree();
        assert_eq!(history_through(&turns, Some("a"), true).iter()
            .map(|t| (t.prompt.as_str(), t.answer.as_deref())).collect::<Vec<_>>(),
            [("p:root", Some("a:root")), ("p:a", None)]);
        turns[3].parent_id = Some("a".into());
        turns[3].parent_is_user = true;
        assert_eq!(prior_turns_of(&turns, Some("b")).iter()
            .map(|t| (t.prompt.as_str(), t.answer.as_deref())).collect::<Vec<_>>(),
            [("p:root", Some("a:root")), ("p:a", None), ("p:b", Some("a:b"))]);
    }

    #[test]
    fn rehydrated_conversation_retains_its_cross_file_user_fork() {
        use hickory_agent::{HickSessionLog, SessionEvent, SessionLog};
        let folder = tempfile::tempdir().unwrap();
        let root = folder.path();
        let subject = root.join(".hick-workspace-agent");
        for (id, parent, parent_is_user, answer) in [
            ("origin", None, false, "Do not replay this reply"),
            ("fork", Some("origin"), true, "The other approach"),
        ] {
            let log = HickSessionLog::create_for(&root.join("sessions").join(format!("{id}.md")), Some(&subject)).unwrap();
            log.record(SessionEvent::UserTurn { text: id, turn: id, parent, parent_is_user, goal_assigned: false, provider: "anthropic", model: "test" });
            log.record(SessionEvent::Assistant { prose: answer, action: None, reasoning: None });
            log.record(SessionEvent::End);
            log.check().unwrap();
        }
        let hub = AgentHub::default();
        hub.hydrate(root, "workspace", &subject);
        let turns = hub.snapshot("workspace");
        assert_eq!(turns.len(), 2);
        for turn in &turns {
            assert!(turn.last_message_at_ms.is_some());
            assert_eq!(turn.last_message_at_ms, recorded_message_time(&root.join(&turn.session), &turn.id));
        }
        assert!(turns.iter().find(|t| t.id == "fork").unwrap().parent_is_user);
        assert_eq!(prior_turns_of(&turns, Some("fork")).iter()
            .map(|t| (t.prompt.as_str(), t.answer.as_deref())).collect::<Vec<_>>(),
            [("origin", None), ("fork", Some("The other approach"))]);
    }

    #[test]
    fn an_errored_ancestor_is_skipped_not_replayed_half_finished() {
        let turns = vec![
            turn("root", None, Some("a:root")),
            turn("broken", Some("root"), None),
            turn("next", Some("broken"), Some("a:next")),
        ];
        let prior = prior_turns_of(&turns, Some("next"));
        let prompts: Vec<&str> = prior.iter().map(|t| t.prompt.as_str()).collect();
        assert_eq!(prompts, ["p:root", "p:next"]);
    }

    fn priced_turn(id: &str, model: &str, usage: Option<Usage>) -> TurnRecord {
        TurnRecord {
            attachments: Vec::new(),
            model: model.into(),
            usage,
            ..turn(id, None, Some("a"))
        }
    }

    #[test]
    fn totals_sum_usage_and_price_each_turn_on_its_own_model() {
        let usage = Usage {
            input_tokens: 1_000_000,
            cache_creation_input_tokens: 0,
            cache_read_input_tokens: 0,
            output_tokens: 1_000_000,
        };
        let turns = vec![
            priced_turn("a", "claude-sonnet-5", Some(usage)), // $3 + $15
            priced_turn("b", "claude-haiku-4-5", Some(usage)), // $1 + $5
            priced_turn("running", "claude-sonnet-5", None),  // no usage yet
        ];
        let (total, usd) = totals_of(&turns);
        assert_eq!(total.input_tokens, 2_000_000);
        assert_eq!(total.output_tokens, 2_000_000);
        let usd = usd.expect("both models are priced");
        assert!((usd - 24.0).abs() < 1e-9, "got {usd}");
    }

    #[test]
    fn an_unpriced_model_with_real_usage_makes_the_total_unknown_not_understated() {
        let usage = Usage {
            input_tokens: 10,
            ..Default::default()
        };
        let turns = vec![
            priced_turn("a", "claude-sonnet-5", Some(usage)),
            priced_turn("b", "mystery-model", Some(usage)),
        ];
        let (total, usd) = totals_of(&turns);
        assert_eq!(total.input_tokens, 20, "tokens still sum");
        assert!(usd.is_none(), "an unknown price is unknown, never a guess");

        // But a zero-usage turn on an unpriced model (the scripted seam)
        // costs nothing and must not poison the total.
        let turns = vec![
            priced_turn("a", "claude-sonnet-5", Some(usage)),
            priced_turn("b", "scripted", Some(Usage::default())),
        ];
        let (_, usd) = totals_of(&turns);
        assert!(usd.is_some());
    }

    #[test]
    fn no_turns_total_to_zero_usage_and_zero_cost() {
        let (total, usd) = totals_of(&[]);
        assert!(total.is_zero());
        assert_eq!(usd, Some(0.0));
    }

    #[test]
    fn a_cycle_terminates_instead_of_hanging_the_request() {
        let turns = vec![
            turn("x", Some("y"), Some("a")),
            turn("y", Some("x"), Some("a")),
        ];
        assert!(prior_turns_of(&turns, Some("x")).len() <= 2);
    }
}
</storycode:copy>
<a id="f-2ce16640df92-selected_client"></a>
### `selected_client`

Resolve the same configured provider for ordinary and private conversations.

<storycode:copy id="f-2ce16640df92-selected_client">
/// Resolve the same configured provider for ordinary and private conversations.
pub fn selected_client(
    state: &LocalState,
    selection: &DocSelection,
) -> ApiResult<(Arc<dyn LlmClient>, String, String)> {
    selected_client_with_limit(state, selection, None, false)
}
</storycode:copy>
<a id="f-2ce16640df92-selected_client_with_limit"></a>
### `selected_client_with_limit`

Resolve the explicit subscription selector before consulting key storage or an
API client factory. Both a failure to locate Codex and refusal of private
prediction inference return directly: neither can invoke another billing route.
The Python host receives this same model-client interface and retains all tool
and review decisions. Conversation-incorporation requests use the same selector.

<storycode:copy id="f-2ce16640df92-selected_client_with_limit">
pub(super) fn selected_client_with_limit(
    state: &LocalState,
    selection: &DocSelection,
    max_output_tokens: Option<u32>,
    json_action: bool,
) -> ApiResult<(Arc<dyn LlmClient>, String, String)> {
    if selection
        .provider
        .as_deref()
        .is_some_and(super::subscription::is_subscription)
    {
        return super::subscription::select_client(state, selection, max_output_tokens);
    }
    let mut provider_name = selection.provider.clone();
    let llm: Arc<dyn LlmClient> = {
        let overridden = state.agent.llm_override.lock().unwrap().clone();
        match overridden {
            Some(llm) => llm,
            None => {
                // Keys saved in Settings come first, the environment second
                // — the desktop app has no shell profile to export from, so
                // the store is its keys' home. A clone, not the lock, is
                // held across the resolution: nothing here may block a
                // concurrent PUT /api/settings/keys.
                let store = state
                    .keys
                    .store
                    .read()
                    .expect("key store lock poisoned")
                    .clone();
                let provider = resolve_selector_with_store(selection.provider.as_deref(), &store)
                    .map_err(|e| {
                    ApiError::unavailable(format!("agent not available — {e:#}"))
                })?;
                let factory = if json_action {
                    hickory_agent::client_for_action_with_limit
                } else {
                    hickory_agent::client_for_with_limit
                };
                let llm = factory(
                    &provider,
                    selection.model.as_deref(),
                    store.key_for(&provider).as_deref(),
                    max_output_tokens,
                )
                .map_err(|e| ApiError::unavailable(format!("agent not available — {e:#}")))?;
                provider_name = Some(provider);
                llm
            }
        }
    };
    // What this turn runs on, recorded up front so the listing tells the
    // truth even while the turn is still streaming. Under the test seam with
    // no explicit choice the provider is the seam's name, "scripted".
    let provider_name = provider_name.unwrap_or_else(|| "scripted".to_string());
    let model_name = selection
        .model
        .clone()
        .unwrap_or_else(|| llm.model_name().to_string());

    Ok((llm, provider_name, model_name))
}
</storycode:copy>
<a id="f-2ce16640df92-impl-AgentHub-2"></a>
### `impl-AgentHub`

<storycode:copy id="f-2ce16640df92-impl-AgentHub-2">
impl AgentHub {
    pub(crate) async fn ordinary_activity(&self) -> bool {
        if self
            .turns
            .lock()
            .unwrap()
            .values()
            .flatten()
            .any(|turn| turn.status == "running")
        {
            return true;
        }
        self.acp.connected().await
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/agent.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/agent.rs"><storycode:paste select="#f-2ce16640df92-TurnRecord"/><storycode:paste select="#f-2ce16640df92-DocSelection"/><storycode:paste select="#f-2ce16640df92-AgentHub"/><storycode:paste select="#f-2ce16640df92-impl-AgentHub"/><storycode:paste select="#f-2ce16640df92-default_model_for"/><storycode:paste select="#f-2ce16640df92-totals_of"/><storycode:paste select="#f-2ce16640df92-prior_turns_of"/><storycode:paste select="#f-2ce16640df92-AgentRequest"/><storycode:paste select="#f-2ce16640df92-start_turn"/><storycode:paste select="#f-2ce16640df92-conversation_title"/><storycode:paste select="#f-2ce16640df92-TurnIdentity"/><storycode:paste select="#f-2ce16640df92-run_turn"/><storycode:paste select="#f-2ce16640df92-stop_turn"/><storycode:paste select="#f-2ce16640df92-list_turns"/><storycode:paste select="#f-2ce16640df92-tests"/><storycode:paste select="#f-2ce16640df92-selected_client"/><storycode:paste select="#f-2ce16640df92-selected_client_with_limit"/><storycode:paste select="#f-2ce16640df92-impl-AgentHub-2"/></storycode:file>

</storycode:doc>
