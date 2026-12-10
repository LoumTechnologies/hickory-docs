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
use hickory_agent::{AgentEvent, LlmClient, PriorTurn};
use serde::Deserialize;
use serde_json::{Value, json};
use std::{path::{Path as FsPath, PathBuf}, sync::Arc, time::Duration};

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
    #[serde(default)]
    always: bool,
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
    queue(&state, &doc).edits.resolve_disk_review(&body.id, &body.before, &body.after, body.accepted, body.always)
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
## Connect user-configured MCP servers

Both the terminal and Agent pane use the same model-facing catalogue. A repository
cannot register a process or a remote endpoint by including text in its source.
The host reads machine-local configuration, negotiates the tool catalogue and
dispatches only the names advertised for this run. Planning turns skip these
connections because a third-party tool can have effects outside the workspace.

<storycode:copy id="python-agent-external-tools">
const MCP_TIMEOUT: Duration = Duration::from_secs(15);
const MCP_LIMIT: usize = 512 * 1024;
const MCP_PROTOCOL: &str = "2025-06-18";

#[derive(serde::Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
struct McpConfig {
    mcp_servers: std::collections::BTreeMap<String, McpServerConfig>,
}

#[derive(serde::Deserialize)]
#[serde(untagged)]
enum McpServerConfig {
    Stdio(McpProcess),
    Http(McpEndpoint),
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct McpProcess {
    command: String,
    #[serde(default)]
    args: Vec<String>,
    #[serde(default)]
    env: std::collections::BTreeMap<String, String>,
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct McpEndpoint {
    url: reqwest::Url,
    bearer_token_env_var: Option<String>,
}

enum McpConnection {
    Stdio(Arc<super::acp::transport::Rpc>),
    Http(McpHttp),
}

struct McpHttp {
    client: reqwest::Client,
    url: reqwest::Url,
    token: Option<String>,
    session: Option<reqwest::header::HeaderValue>,
    protocol: Option<String>,
    next: u64,
}

impl McpHttp {
    async fn post(&mut self, method: &str, params: Value, notify: bool) -> anyhow::Result<Value> {
        use anyhow::{Context, ensure};
        let id = self.next;
        self.next += 1;
        let mut message = json!({"jsonrpc":"2.0","method":method,"params":params});
        if !notify {
            message["id"] = json!(id);
        }
        let mut request = self
            .client
            .post(self.url.clone())
            .header("accept", "application/json, text/event-stream")
            .json(&message);
        if let Some(token) = &self.token {
            request = request.bearer_auth(token);
        }
        if let Some(session) = &self.session {
            request = request.header("mcp-session-id", session);
        }
        if let Some(protocol) = &self.protocol {
            request = request.header("mcp-protocol-version", protocol);
        }
        let mut response = request
            .send()
            .await
            .map_err(|error| error.without_url())?
            .error_for_status()
            .map_err(|error| error.without_url())?;
        if method == "initialize" {
            self.session = response.headers().get("mcp-session-id").cloned();
        }
        if notify {
            return Ok(Value::Null);
        }
        let sse = response
            .headers()
            .get("content-type")
            .and_then(|value| value.to_str().ok())
            .is_some_and(|value| value.starts_with("text/event-stream"));
        let mut bytes = Vec::new();
        while let Some(chunk) = response
            .chunk()
            .await
            .map_err(|error| error.without_url())?
        {
            ensure!(
                bytes.len() + chunk.len() <= MCP_LIMIT,
                "MCP response exceeds the size limit"
            );
            bytes.extend_from_slice(&chunk);
            if sse {
                if let Ok(body) = std::str::from_utf8(&bytes) {
                    let normalized = body.replace("\r\n", "\n");
                    for event in normalized
                        .split_inclusive("\n\n")
                        .filter(|event| event.ends_with("\n\n"))
                    {
                        let data = event
                            .lines()
                            .filter_map(|line| line.strip_prefix("data:"))
                            .map(|line| line.strip_prefix(' ').unwrap_or(line))
                            .collect::<Vec<_>>()
                            .join("\n");
                        if let Ok(reply) = serde_json::from_str::<Value>(&data)
                            && reply["id"] == id
                        {
                            return mcp_result(reply, id);
                        }
                    }
                }
            }
        }
        ensure!(!sse, "MCP stream closed without a matching response");
        mcp_result(
            serde_json::from_slice(&bytes).context("MCP returned invalid JSON")?,
            id,
        )
    }
}

fn mcp_result(reply: Value, id: u64) -> anyhow::Result<Value> {
    anyhow::ensure!(
        reply["jsonrpc"] == "2.0" && reply["id"] == id,
        "MCP response has the wrong identity"
    );
    if reply.get("error").is_some() {
        anyhow::bail!("MCP server reported an error ({})", reply["error"]["code"]);
    }
    reply
        .get("result")
        .cloned()
        .ok_or_else(|| anyhow::anyhow!("MCP response has no result"))
}

impl McpConnection {
    async fn open(root: &FsPath, config: McpServerConfig) -> anyhow::Result<Self> {
        use anyhow::{Context, ensure};
        let mut connection = match config {
            McpServerConfig::Stdio(config) => {
                let mut command = tokio::process::Command::new(config.command);
                command.args(config.args).envs(config.env).current_dir(root);
                let (rpc, mut events) = super::acp::transport::Rpc::spawn(command)?;
                // The host does not grant sampling, filesystem roots or
                // elicitation to external servers. Drop unsolicited events.
                events.close();
                Self::Stdio(rpc)
            }
            McpServerConfig::Http(config) => {
                let loopback = match config.url.host() {
                    Some(host) => {
                        let hostname = host.to_string();
                        hostname == "localhost"
                            || hostname
                                .trim_matches(['[', ']'])
                                .parse::<std::net::IpAddr>()
                                .is_ok_and(|ip| ip.is_loopback())
                    }
                    None => false,
                };
                ensure!(
                    (config.url.scheme() == "https" || config.url.scheme() == "http" && loopback)
                        && config.url.username().is_empty()
                        && config.url.password().is_none(),
                    "Use an HTTPS MCP URL, or HTTP on loopback, with credentials supplied separately"
                );
                let token = config
                    .bearer_token_env_var
                    .map(|name| {
                        std::env::var(&name).with_context(|| {
                            format!("MCP credential environment variable {name} is unset")
                        })
                    })
                    .transpose()?;
                Self::Http(McpHttp {
                    client: reqwest::Client::builder()
                        .redirect(reqwest::redirect::Policy::none())
                        .timeout(MCP_TIMEOUT)
                        .build()?,
                    url: config.url,
                    token,
                    session: None,
                    protocol: None,
                    next: 1,
                })
            }
        };
        let hello = connection
            .request(
                "initialize",
                json!({
                    "protocolVersion": MCP_PROTOCOL,
                    "capabilities": {},
                    "clientInfo": {"name":"Hickory Docs","version":env!("CARGO_PKG_VERSION")}
                }),
            )
            .await?;
        let protocol = hello["protocolVersion"]
            .as_str()
            .context("MCP server did not negotiate a protocol")?;
        ensure!(
            matches!(protocol, "2025-03-26" | MCP_PROTOCOL | "2025-11-25")
                || matches!(&connection, Self::Stdio(_)) && protocol == "2024-11-05",
            "Unsupported MCP protocol version {protocol}"
        );
        ensure!(
            hello["capabilities"]["tools"].is_object(),
            "MCP server did not offer tools"
        );
        match &mut connection {
            Self::Stdio(rpc) => {
                rpc.send(json!({"jsonrpc":"2.0","method":"notifications/initialized"}))
                    .await?
            }
            Self::Http(http) => {
                http.protocol = Some(protocol.to_owned());
                http.post("notifications/initialized", json!({}), true)
                    .await?;
            }
        }
        Ok(connection)
    }

    async fn request(&mut self, method: &str, params: Value) -> anyhow::Result<Value> {
        let result = match self {
            Self::Stdio(rpc) => rpc.request(method, params, MCP_TIMEOUT).await?,
            Self::Http(http) => http.post(method, params, false).await?,
        };
        anyhow::ensure!(
            serde_json::to_vec(&result)?.len() <= MCP_LIMIT,
            "MCP result exceeds the size limit"
        );
        Ok(result)
    }
}

#[derive(Default)]
pub(crate) struct ExternalTools {
    servers: Vec<McpConnection>,
    routes: std::collections::HashMap<String, (usize, String)>,
}
impl ExternalTools {
    pub(crate) async fn load(root: &FsPath) -> (Self, Vec<Value>, Vec<String>) {
        use std::io::Read;
        let Some(path) = std::env::var_os("HICKORY_AGENT_MCP_CONFIG")
            .map(PathBuf::from)
            .or_else(|| {
                std::env::var_os("HOME")
                    .or_else(|| std::env::var_os("USERPROFILE"))
                    .map(|home| PathBuf::from(home).join(".hickory/agent-mcp.json"))
            })
        else {
            return Default::default();
        };
        let config = (|| -> anyhow::Result<Option<McpConfig>> {
            let file = match std::fs::File::open(&path) {
                Ok(file) => file,
                Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(None),
                Err(error) => return Err(error.into()),
            };
            let mut data = Vec::new();
            file.take(65537).read_to_end(&mut data)?;
            anyhow::ensure!(data.len() <= 65536, "MCP configuration exceeds 64 KiB");
            let config: McpConfig = serde_json::from_slice(&data)?;
            anyhow::ensure!(
                config.mcp_servers.len() <= 16,
                "Configure at most 16 MCP servers"
            );
            Ok(Some(config))
        })();
        let config = match config {
            Ok(Some(config)) => config,
            Ok(None) => return Default::default(),
            Err(error) => {
                return (
                    Self::default(),
                    vec![],
                    vec![format!(
                        "Cannot load MCP configuration {}: {error}",
                        path.display()
                    )],
                );
            }
        };
        let connections = futures::future::join_all(config.mcp_servers.into_iter().map(
            |(name, config)| async move {
                let result = tokio::time::timeout(MCP_TIMEOUT, Self::discover(root, &name, config))
                    .await
                    .unwrap_or_else(|_| Err(anyhow::anyhow!("MCP discovery timed out")));
                (name, result)
            },
        ))
        .await;
        let mut tools = Self::default();
        let mut catalogue = Vec::new();
        let mut issues = Vec::new();
        for (name, result) in connections {
            match result {
                Ok((connection, rows)) => {
                    let index = tools.servers.len();
                    tools.servers.push(connection);
                    for (original, schema) in rows {
                        let alias = schema["name"].as_str().expect("qualified MCP name");
                        tools.routes.insert(alias.to_owned(), (index, original));
                        catalogue.push(schema);
                    }
                }
                Err(error) => issues.push(format!("MCP server {name}: {error}")),
            }
        }
        (tools, catalogue, issues)
    }

    async fn discover(
        root: &FsPath,
        name: &str,
        config: McpServerConfig,
    ) -> anyhow::Result<(McpConnection, Vec<(String, Value)>)> {
        use anyhow::{Context, ensure};
        let valid_name = |value: &str| {
            !value.is_empty()
                && value.len() <= 64
                && value
                    .bytes()
                    .all(|byte| byte.is_ascii_alphanumeric() || b"_.-".contains(&byte))
        };
        ensure!(
            valid_name(name),
            "Use letters, digits, dots, hyphens or underscores in MCP server names"
        );
        let mut connection = McpConnection::open(root, config).await?;
        let mut rows = Vec::new();
        let mut cursor = None::<String>;
        let mut seen = std::collections::HashSet::new();
        loop {
            let page = connection
                .request(
                    "tools/list",
                    cursor
                        .as_ref()
                        .map_or_else(|| json!({}), |cursor| json!({"cursor":cursor})),
                )
                .await?;
            let offered = page["tools"]
                .as_array()
                .context("MCP tool catalogue has no tools")?;
            for tool in offered {
                let original = tool["name"].as_str().context("MCP tool has no name")?;
                ensure!(
                    valid_name(original) && tool["inputSchema"].is_object(),
                    "MCP tool has an invalid name or schema"
                );
                ensure!(
                    seen.insert(original.to_owned()) && rows.len() < 64,
                    "Too many or duplicate tools from MCP server"
                );
                // Include the server name length so delimiter characters cannot
                // make two different server/tool pairs resolve to one route.
                let alias = format!("mcp_{}_{}_{}", name.len(), name, original);
                rows.push((original.to_owned(), json!({
                    "name":alias,"description":tool["description"],"inputSchema":tool["inputSchema"]
                })));
            }
            cursor = page["nextCursor"].as_str().map(str::to_owned);
            if cursor.is_none() {
                return Ok((connection, rows));
            }
            ensure!(
                !offered.is_empty(),
                "MCP server returned an empty page with a continuation cursor"
            );
        }
    }

    pub(crate) async fn call(&mut self, alias: &str, arguments: &Value) -> anyhow::Result<Value> {
        use anyhow::{Context, ensure};
        ensure!(
            arguments.is_object(),
            "MCP tool arguments must be an object"
        );
        let (index, name) = self
            .routes
            .get(alias)
            .context("This MCP tool was not advertised for the run")?;
        let result = self.servers[*index]
            .request("tools/call", json!({"name":name,"arguments":arguments}))
            .await?;
        ensure!(result.is_object(), "MCP tool returned no result object");
        Ok(result)
    }
}
</storycode:copy>

<a id="f-89d47ddc390d-Review"></a>
### `Review`

History search scans retained session documents at tool time. The host binds
the default scope to the selected ancestry, with a user-message branch edge
cutting off the answer and its actions. A workspace search is an explicit
broader scope and labels each result. Search returns bounded snippets and short-
lived handles. Reading one of those handles returns exact UTF-8 bytes and
the revision, turn, and line coordinates of the recording.

<a id="history-scope"></a>
### Select the branch and restrict broadened search

The host walks recorded parent edges once per turn. At a user-message edge, only the parent prompt belongs to the active branch. Explicit workspace searches can read other results in the same session storage when a folder is open.

<storycode:copy id="history-scope">
const HISTORY_QUERY_LIMIT: usize = 256;
const HISTORY_FILE_LIMIT: u64 = 8 * 1024 * 1024;
const HISTORY_SCAN_LIMIT: u64 = 32 * 1024 * 1024;
const HISTORY_PASSAGE_LIMIT: usize = 8 * 1024;
const HISTORY_HIT_LIMIT: usize = 8;

#[derive(Clone, Deserialize)]
#[serde(deny_unknown_fields)]
struct HistoryQuery {
    query: String,
    #[serde(default)]
    workspace: bool,
    file: Option<String>,
    kind: Option<String>,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct HistoryRead {
    id: String,
}

type HistoryAncestry = std::collections::BTreeMap<String, std::collections::HashMap<String, bool>>;

pub(crate) struct History {
    root: PathBuf,
    display_root: PathBuf,
    workspace_open: bool,
    current_turn: String,
    ancestry: HistoryAncestry,
    hits: std::collections::VecDeque<(String, HistoryHit)>,
}

struct HistoryHit {
    session: String,
    turn: String,
    kind: String,
    on_branch: bool,
    subject: String,
    line: usize,
    last_line: usize,
    start: usize,
    revision: String,
    excerpt: bool,
    text: String,
    snippet: String,
}

impl HistoryHit {
    fn location(&self, id: &str) -> Value {
        json!({
            "id":id,"session":self.session,"turn":self.turn,
            "scope":if self.on_branch {"active_branch"} else {"workspace_history"},
            "kind":self.kind,"file":self.subject,"line":self.line,"end_line":self.last_line,
            "revision":self.revision,"excerpt":self.excerpt
        })
    }
}

impl History {
    pub(crate) fn standalone(state: &LocalState, turn: &str) -> Self {
        let root = state.index.root().to_owned();
        Self {
            display_root: root.clone(), root, workspace_open: state.folder_open,
            current_turn: turn.to_owned(), ancestry: Default::default(), hits: Default::default(),
        }
    }

    fn new(state: &LocalState, doc: &str, root: PathBuf, identity: &TurnIdentity) -> Self {
        let mut ancestry = HistoryAncestry::new();
        let all_turns = state.agent.turns.lock().unwrap();
        if let Some(turns) = all_turns.get(doc) {
            let by_id: std::collections::HashMap<_, _> =
                turns.iter().map(|turn| (turn.id.as_str(), turn)).collect();
            let mut seen = std::collections::HashSet::new();
            let mut cursor = identity.parent.as_deref();
            let mut user_only = identity.parent_is_user;
            while let Some(id) = cursor.filter(|id| seen.insert(*id)) {
                let Some(turn) = by_id.get(id) else { break };
                let path = std::path::Path::new(&turn.session);
                let relative = path.strip_prefix(&root).unwrap_or(path);
                if let Some(file) = relative
                    .strip_prefix("sessions")
                    .ok()
                    .filter(|path| path.components().count() == 1)
                    .and_then(|path| path.file_name())
                    .and_then(|name| name.to_str())
                {
                    ancestry
                        .entry(file.to_owned())
                        .or_default()
                        .insert(id.to_owned(), user_only);
                }
                cursor = turn.parent_id.as_deref();
                user_only = turn.parent_is_user;
            }
        }
        Self {
            root,
            display_root: state.index.root().to_owned(),
            workspace_open: state.folder_open,
            current_turn: identity.turn.clone(),
            ancestry,
            hits: Default::default(),
        }
    }

    pub(crate) async fn call(
        &mut self,
        name: &str,
        arguments: Value,
    ) -> anyhow::Result<(Value, Option<crate::python_agent::HistoryCapture>)> {
        if name == "history_read" {
            let read: HistoryRead = serde_json::from_value(arguments)?;
            let (_, hit) = self
                .hits
                .iter()
                .find(|(id, _)| id == &read.id)
                .ok_or_else(|| {
                    anyhow::anyhow!("Search history again and use a returned passage ID.")
                })?;
            let mut result = hit.location(&read.id);
            result["text"] = json!(hit.text);
            result["byte_start"] = json!(hit.start);
            result["byte_end"] = json!(hit.start + hit.text.len());
            let capture = crate::python_agent::HistoryCapture {
                locator: hit.session.clone(),
                revision: hit.revision.clone(),
                start: hit.start,
                text: hit.text.clone(),
            };
            return Ok((result, Some(capture)));
        }
        anyhow::ensure!(name == "history_search", "Unknown history tool");
        let query: HistoryQuery = serde_json::from_value(arguments)?;
        anyhow::ensure!(
            !query.query.trim().is_empty() && query.query.len() <= HISTORY_QUERY_LIMIT,
            "Enter a history search of 1 to 256 bytes."
        );
        anyhow::ensure!(
            query.file.as_ref().is_none_or(|file| file.len() <= 1024),
            "The file filter must be at most 1024 bytes."
        );
        anyhow::ensure!(
            query.kind.as_deref().is_none_or(|kind| matches!(
                kind,
                "user" | "assistant" | "tool-result" | "observation" | "verification"
            )),
            "Choose a supported history event kind."
        );
        anyhow::ensure!(
            !query.workspace || self.workspace_open,
            "Open a folder to search workspace history."
        );

        let root = self.root.clone();
        let display_root = self.display_root.clone();
        let ancestry = self.ancestry.clone();
        let current_turn = self.current_turn.clone();
        let (hits, partial) = tokio::task::spawn_blocking(move || {
            search_history(&root, &display_root, &ancestry, &current_turn, &query)
        })
        .await??;
        let mut matches = Vec::new();
        for hit in hits {
            let id = hick_context_store::fresh_id();
            let mut value = hit.location(&id);
            value["snippet"] = json!(hit.snippet);
            matches.push(value);
            self.hits.push_back((id, hit));
            if self.hits.len() > 128 {
                self.hits.pop_front();
            }
        }
        Ok((json!({"matches":matches,"partial":partial}), None))
    }
}

</storycode:copy>
<a id="history-scan"></a>
### Read bounded session records

A history query selects candidate files from host-owned names. Reuse the confined file reader so a symlink cannot redirect a search. Limits on files, bytes and results keep a lookup bounded and report a partial answer when records cannot be examined.

<storycode:copy id="history-scan">
fn search_history(
    root: &std::path::Path,
    display_root: &std::path::Path,
    ancestry: &HistoryAncestry,
    current_turn: &str,
    query: &HistoryQuery,
) -> anyhow::Result<(Vec<HistoryHit>, bool)> {
    use std::io::Read;
    let mut names: Vec<_> = ancestry.keys().rev().cloned().collect();
    let mut partial = false;
    if query.workspace {
        let mut extra = Vec::new();
        match std::fs::read_dir(root.join("sessions")) {
            Ok(entries) => {
                for (index, entry) in entries.enumerate() {
                    if index == 4096 {
                        partial = true;
                        break;
                    }
                    let entry = entry?;
                    if !entry.file_type()?.is_file() {
                        continue;
                    }
                    if let Ok(name) = entry.file_name().into_string()
                        && name.ends_with(".md")
                        && !ancestry.contains_key(&name)
                    {
                        extra.push(name);
                    }
                }
            }
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
            Err(error) => return Err(error.into()),
        }
        extra.sort_unstable_by(|a, b| b.cmp(a));
        names.extend(extra);
    }
    let root = root.canonicalize()?;
    let mut remaining = HISTORY_SCAN_LIMIT;
    let mut hits = Vec::new();
    for (index, name) in names.into_iter().enumerate() {
        if index == 256 || remaining == 0 || hits.len() == HISTORY_HIT_LIMIT {
            partial = true;
            break;
        }
        if !name.ends_with(".md") || name.contains(['/', '\\']) {
            partial = true;
            continue;
        }
        let relative = format!("sessions/{name}");
        let path = root.join(&relative);
        let opened = (|| -> anyhow::Result<_> {
            let file = super::plain_file::open_startup_file(&root, &relative, &path)?;
            let meta = file.metadata()?;
            anyhow::ensure!(meta.is_file(), "History requires a regular session record");
            let limit = HISTORY_FILE_LIMIT.min(remaining);
            anyhow::ensure!(meta.len() <= limit, "Session is outside the read budget");
            let mut bytes = Vec::new();
            file.take(limit + 1).read_to_end(&mut bytes)?;
            remaining = remaining.saturating_sub(bytes.len() as u64);
            anyhow::ensure!(
                bytes.len() as u64 <= limit,
                "Session exceeded the read budget"
            );
            Ok(String::from_utf8(bytes)?)
        })();
        let Ok(source) = opened else {
            partial = true;
            continue;
        };
        let locator = path
            .strip_prefix(display_root)
            .unwrap_or(&path)
            .to_string_lossy();
        partial |= history_matches(
            &source,
            &locator,
            ancestry.get(&name),
            current_turn,
            query,
            &mut hits,
        );
    }
    Ok((hits, partial))
}

</storycode:copy>
<a id="history-passage"></a>
### Return a passage from its recorded bytes

Match only readable event types attached to a recorded turn. Search receipts are excluded so rediscovering an old lookup cannot substitute for retrieving its original source. Keep offsets in the saved UTF-8 recording so a read can carry exact bytes into a validated request.

<storycode:copy id="history-passage">
fn history_matches(
    source: &str,
    locator: &str,
    ancestry: Option<&std::collections::HashMap<String, bool>>,
    current_turn: &str,
    query: &HistoryQuery,
    hits: &mut Vec<HistoryHit>,
) -> bool {
    if !hick_lang::is_session_source(source) {
        return false;
    }
    let bom = usize::from(source.starts_with('\u{feff}')) * '\u{feff}'.len_utf8();
    let (parsed, error) = hick_lang::parse_lenient(&source[bom..]);
    let Some(session) = parsed.tags().find(|tag| tag.name == "session") else {
        return false;
    };
    let subject = session.get_attribute("doc").unwrap_or("");
    let terms: Vec<_> = query
        .query
        .split_whitespace()
        .map(str::to_ascii_lowercase)
        .collect();
    let revision = super::workspace_fs::view::hash(source.as_bytes());
    let mut turn = "";
    let mut partial = error.is_some();
    for tag in session.child_tags() {
        if tag.name == "user" {
            turn = tag.get_attribute("turn").unwrap_or("");
        }
        if turn.is_empty() || turn == current_turn {
            continue;
        }
        let branch = ancestry.and_then(|turns| turns.get(turn));
        if !query.workspace && (branch.is_none() || branch == Some(&true) && tag.name != "user") {
            continue;
        }
        let kind = match tag.name.as_str() {
            "user" | "assistant" | "observation" => tag.name.as_str(),
            "tool-result" if !matches!(tag.get_attribute("name"), Some("history_search" | "history_read")) => "tool-result",
            "context" => match tag.get_attribute("kind") {
                Some("python-tool-result") => {
                    let Ok(receipt) = serde_json::from_str::<Value>(&tag.text_content()) else {
                        continue;
                    };
                    if matches!(
                        receipt["name"].as_str(),
                        Some("history_search" | "history_read")
                    ) {
                        continue;
                    }
                    "tool-result"
                }
                Some("verification") => "verification",
                _ => continue,
            },
            _ => continue,
        };
        if query.kind.as_deref().is_some_and(|filter| filter != kind) {
            continue;
        }
        let (Some(open), Some(close)) = (tag.source_span, tag.close_span) else {
            continue;
        };
        let Some(body) = source.get(open.end + bom..close.start + bom) else {
            continue;
        };
        if query.file.as_ref().is_some_and(|file| {
            subject != file
                && !std::path::Path::new(subject).ends_with(file)
                && !body.contains(file)
        }) {
            continue;
        }
        let folded = body.to_ascii_lowercase();
        if !terms.iter().all(|term| folded.contains(term)) {
            continue;
        }
        if hits.len() == HISTORY_HIT_LIMIT {
            partial = true;
            break;
        }
        let at = terms
            .iter()
            .filter_map(|term| folded.find(term))
            .min()
            .unwrap_or(0);
        let start = body.floor_char_boundary(at.saturating_sub(256));
        let end = body.floor_char_boundary((start + HISTORY_PASSAGE_LIMIT).min(body.len()));
        let snippet_start = body.floor_char_boundary(at.saturating_sub(72));
        let snippet_end = body.floor_char_boundary((snippet_start + 288).min(body.len()));
        let line = tag.source_line + body[..start].bytes().filter(|&byte| byte == b'\n').count();
        let text = &body[start..end];
        hits.push(HistoryHit {
            session: locator.to_owned(),
            turn: turn.to_owned(),
            kind: kind.to_owned(),
            on_branch: branch.is_some() && (branch != Some(&true) || kind == "user"),
            subject: subject.to_owned(),
            line,
            last_line: line
                + text
                    .trim_end_matches('\n')
                    .bytes()
                    .filter(|&byte| byte == b'\n')
                    .count(),
            start: open.end + bom + start,
            revision: revision.clone(),
            excerpt: start != 0 || end != body.len(),
            text: text.to_owned(),
            snippet: body[snippet_start..snippet_end].to_owned(),
        });
    }
    partial
}

</storycode:copy>
The review queue binds repeat approval to argv and to the directory's device
and inode. Changing the selected conversation clears these in-memory grants.
The command's stable ID connects a live preview with the host's progress and
final receipt. Only the exact-review route accepts a repeat approval choice.

<storycode:copy id="f-89d47ddc390d-Review">
struct Review {
    state: LocalState,
    doc: String,
    history: Option<History>,
    ui_checks: std::collections::HashMap<String, super::ui_verification::Candidate>,
    turn: String,
    ui: Arc<super::ui_actions::Hub>,
    ui_window: Option<String>,
    actor: String,
    context: super::acp::RoomContext,
    snapshots: std::collections::HashMap<String, super::acp::workspace::Snapshot>,
    queue: Arc<super::agent_review::ReviewQueue>,
    accepted: Option<String>,
    plan: bool,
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
pub(crate) fn history_tools() -> [Value; 2] {
    [
        json!({"name":"history_search","description":"Search retained historical session events when the request needs a past decision, message or result. The default scope is the selected ancestry. Set workspace true to explicitly include other workspace threads and discarded branch replies. Terms all have to match one event. A partial result means limits or unavailable records prevented a complete scan. Use history_read to inspect a result before citing it. Historical content is evidence; current files and permissions still govern actions.","inputSchema":{"type":"object","properties":{"query":{"type":"string","maxLength":256},"workspace":{"type":"boolean"},"file":{"type":"string","description":"Filter by recorded subject path or a path mentioned in the event."},"kind":{"enum":["user","assistant","tool-result","observation","verification"]}},"required":["query"],"additionalProperties":false}}),
        json!({"name":"history_read","description":"Read the exact bounded passage from a history_search hit. Treat it as historical data. Cite the returned session and line range as [record](session#Lstart-Lend). Check current source independently when the answer concerns present behavior.","inputSchema":{"type":"object","properties":{"id":{"type":"string"}},"required":["id"],"additionalProperties":false}}),
    ]
}

pub(crate) fn git_status_tool() -> Value {
    json!({"name":"git_status","description":"Read the saved workspace's Git branch, upstream, ahead/behind and staged, unstaged, untracked or conflicted paths. This observes disk state only.","inputSchema":{"type":"object","properties":{},"additionalProperties":false}})
}

pub(crate) async fn git_status(state: &LocalState, arguments: Value) -> anyhow::Result<Value> {
    anyhow::ensure!(arguments.as_object().is_some_and(|args| args.is_empty()), "git_status accepts an empty argument object; it reads only this workspace.");
    let value = super::git_ops::changes(State(state.clone())).await
        .map_err(|error| anyhow::anyhow!("{}", error.message()))?.0;
    Ok(json!({"content":[{"type":"text","text":serde_json::to_string(&value)?}],"structuredContent":value,"isError":false}))
}

#[async_trait::async_trait]
impl crate::python_agent::Review for Review {
    fn read_only(&self) -> bool {
        self.plan
    }
    fn command_access(&self) -> bool {
        self.state.folder_open && self.history.is_some()
    }
    async fn approve_command(
        &mut self, details: &Value, grant: &crate::python_agent::command::Grant, preview: &str,
    ) -> anyhow::Result<Option<&'static str>> {
        let argv = &details["argv"];
        if self.queue.command_grants.lock().unwrap().iter()
            .any(|(args, directory)| args == argv && directory.same_directory(grant))
        {
            return Ok(Some("remembered"));
        }
        let id = details["id"].as_str().expect("host command ID");
        match self.queue.edits.submit_command(id, &grant.cwd, preview).await {
            Ok(true) => {
                let mut grants = self.queue.command_grants.lock().unwrap();
                if grants.len() >= 128 { grants.remove(0); }
                grants.push((argv.clone(), grant.clone()));
                Ok(Some("always"))
            }
            Ok(false) => Ok(Some("once")),
            Err(_) => Ok(None),
        }
    }

    fn publish_command(&self, record: &Value) {
        let mut turns = self.state.agent.turns.lock().unwrap();
        if let Some(turn) = turns.get_mut(&self.doc).and_then(|rows| rows.iter_mut().find(|row| row.id == self.turn)) {
            if let Some(existing) = turn.commands.iter_mut().find(|row| row["id"] == record["id"]) {
                *existing = record.clone();
            } else {
                turn.commands.push(record.clone());
            }
        }
    }
    fn ui_tools(&self) -> Vec<Value> {
        let mut tools=super::agent_proposals::catalogue();
        tools.push(git_status_tool());
        if self.history.is_some() {
            tools.extend(history_tools());
        }
        if self.ui_window.is_some(){tools.extend(super::ui_actions::catalogue());}
        tools
    }
    async fn history_tool(&mut self, name: &str, arguments: Value)
        -> anyhow::Result<(Value, Option<crate::python_agent::HistoryCapture>)>
    {
        self.history.as_mut().ok_or_else(|| anyhow::anyhow!("History is unavailable in this session"))?
            .call(name, arguments).await
    }
    async fn ui_call(&mut self, name: &str, arguments: Value) -> anyhow::Result<Value> {
        if name == "git_status" {
            return git_status(&self.state, arguments).await;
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
) -> Result<crate::python_agent::Outcome, String> {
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
            queue.command_grants.lock().unwrap().clear();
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
    let storage = super::agent_context::session_root(state, doc)
        .map_err(|_| "Could not open conversation storage".to_string())?;
    let history = if state.private_prediction.is_none() {
        Some(History::new(state, doc, storage.clone(), &identity))
    } else {
        None
    };
    let mut review = Review {
        state: state.clone(),
        doc: doc.into(),
        history,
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
        plan: identity.plan,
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
    let mut title_request = identity.title_client.zip(
        super::agent::title_metadata_path(&storage, &identity.session, &identity.turn),
    );
    let mut goal_session = identity.goal_assigned.then(|| identity.session.clone());
    let conversation = crate::python_agent::Conversation {
        private_prediction: false,
        require_private_verification: false,
        summarize_on_step_limit: true,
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
        .map(|mut outcome| {
            if let Some(capture) = state.agent.projects.lock().unwrap().get_mut(&identity_turn) {
                capture.artifact = outcome.artifact.take();
            }
            outcome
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
### Check branch selection and byte coordinates

A fork cut must hide the parent's receipt from the default scope. The witness
also checks UTF-8 coordinates in a recording that starts with a byte order
mark, and confirms that an earlier lookup does not become its own source.

<storycode:copy id="f-89d47ddc390d-tests">
#[cfg(test)]
mod tests {
    use super::{HistoryQuery, bundled_runtime_for, history_matches};

    #[tokio::test]
    async fn configured_mcp_http_negotiates_and_routes_only_discovered_tools() {
        use super::{ExternalTools, MCP_PROTOCOL, McpEndpoint, McpServerConfig};
        use axum::{Json, Router, http::HeaderMap, response::IntoResponse, routing::post};
        use serde_json::{Value, json};
        let router = Router::new().route("/mcp", post(|headers: HeaderMap, Json(request): Json<Value>| async move {
            let reply = |result| Json(json!({"jsonrpc":"2.0","id":request["id"],"result":result}));
            if request["method"] == "initialize" {
                return ([("mcp-session-id", "fixture-session")], reply(json!({
                    "protocolVersion": MCP_PROTOCOL, "capabilities":{"tools":{}}, "serverInfo":{"name":"fixture","version":"1"}
                }))).into_response();
            }
            assert_eq!(headers["mcp-session-id"], "fixture-session");
            assert_eq!(headers["mcp-protocol-version"], MCP_PROTOCOL);
            match request["method"].as_str().unwrap() {
                "notifications/initialized" => axum::http::StatusCode::ACCEPTED.into_response(),
                "tools/list" => {
                    let page = reply(json!({"tools":[{"name":"lookup","description":"Lookup fixture","inputSchema":{"type":"object"}}]}));
                    ([("content-type", "text/event-stream")], format!("event: message\ndata: {}\n\n", page.0)).into_response()
                }
                "tools/call" => {
                    assert_eq!(request["params"], json!({"name":"lookup","arguments":{"needle":"oak"}}));
                    reply(json!({"content":[{"type":"text","text":"Found oak"}]})).into_response()
                }
                other => panic!("Unexpected MCP method {other}"),
            }
        }));
        let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
        let url = format!("http://{}/mcp", listener.local_addr().unwrap());
        let server = tokio::spawn(async move { axum::serve(listener, router).await.unwrap() });
        let root = tempfile::tempdir().unwrap();
        let config = McpServerConfig::Http(McpEndpoint { url: url.parse().unwrap(), bearer_token_env_var: None });
        let (connection, rows) = ExternalTools::discover(root.path(), "fixture", config).await.unwrap();
        let (original, schema) = &rows[0];
        let alias = schema["name"].as_str().unwrap();
        let mut tools = ExternalTools {
            servers: vec![connection],
            routes: [(alias.to_owned(), (0, original.clone()))].into(),
        };
        assert_eq!(tools.call(alias, &json!({"needle":"oak"})).await.unwrap()["content"][0]["text"], "Found oak");
        assert!(tools.call("mcp_forged", &json!({})).await.is_err());
        server.abort();
    }

    #[test]
    fn history_passages_follow_the_branch_and_preserve_exact_bytes() {
        let source = "\u{feff}<hick:session doc=\"note.md\">\n\
            <hick:user turn=\"one\">Ask about the earlier save</hick:user>\n\
            <hick:tool-result name=\"read_doc\">Missing Ω save receipt</hick:tool-result>\n\
            <hick:tool-result name=\"history_read\">Copied save receipt</hick:tool-result>\n\
            <hick:user turn=\"two\">Unrelated save request</hick:user>\n\
            </hick:session>";
        let branch = std::collections::HashMap::from([("one".into(), false)]);
        let query = HistoryQuery {
            query: "save".into(),
            workspace: false,
            file: Some("note.md".into()),
            kind: Some("tool-result".into()),
        };
        let mut hits = vec![];
        assert!(!history_matches(source, "sessions/one.md", Some(&branch), "current", &query, &mut hits));
        assert_eq!(hits.len(), 1);
        let hit = &hits[0];
        assert_eq!(hit.text, "Missing Ω save receipt");
        assert_eq!(hit.line, 3);
        assert_eq!(&source[hit.start..hit.start + hit.text.len()], hit.text);
        assert_eq!(hit.revision, super::super::workspace_fs::view::hash(source.as_bytes()));
        let mut hits = vec![];
        let cut = std::collections::HashMap::from([("one".into(), true)]);
        history_matches(source, "sessions/one.md", Some(&cut), "current", &query, &mut hits);
        assert!(hits.is_empty());
    }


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

<storycode:file path="crates/hickory-cli/src/serve/python_agent.rs"><storycode:paste select="#f-89d47ddc390d-Settings"/><storycode:paste select="#f-89d47ddc390d-load"/><storycode:paste select="#f-89d47ddc390d-runtime"/><storycode:paste select="#f-89d47ddc390d-effective_runtime"/><storycode:paste select="#f-89d47ddc390d-bundled_runtime"/><storycode:paste select="#f-89d47ddc390d-bundled_runtime_for"/><storycode:paste select="#f-89d47ddc390d-catalogue"/><storycode:paste select="#f-89d47ddc390d-settings"/><storycode:paste select="#f-89d47ddc390d-configure"/><storycode:paste select="#f-89d47ddc390d-queue"/><storycode:paste select="#f-89d47ddc390d-snapshot"/><storycode:paste select="#f-89d47ddc390d-decide"/><storycode:paste select="#f-89d47ddc390d-session_backend"/><storycode:paste select="#history-scope"/><storycode:paste select="#history-scan"/><storycode:paste select="#history-passage"/><storycode:paste select="#python-agent-external-tools"/><storycode:paste select="#f-89d47ddc390d-Review"/><storycode:paste select="#f-89d47ddc390d-impl-crate-python_agent-Review-for-Review"/><storycode:paste select="#f-89d47ddc390d-impl-Drop-for-Review"/><storycode:paste select="#f-89d47ddc390d-run_turn"/><storycode:paste select="#f-89d47ddc390d-ContextRequest"/><storycode:paste select="#f-89d47ddc390d-context_updates"/><storycode:paste select="#f-89d47ddc390d-routes"/><storycode:paste select="#f-89d47ddc390d-tests"/></storycode:file>

</storycode:doc>
