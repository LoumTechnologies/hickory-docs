<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-lsp/src/child_lsp.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-ebc4fbd32a25"></a>
## `crates/hick-lsp/src/child_lsp.rs`

Related contracts: [A Language Server Is Found Without Being Configured](../../../../guarantees/editor-intelligence/a-language-server-is-found-without-being-configured/contract.md), [`hick init` Adopts The Project's Own Language Servers](../../../../guarantees/editor-intelligence/hick-init-adopts-the-projects-language-servers/contract.md), [The Meta-LSP Forwards Whatever The Child Supports](../../../../guarantees/editor-intelligence/the-meta-lsp-forwards-what-the-child-supports/contract.md).

<a id="f-ebc4fbd32a25-ChildNotification"></a>
### `ChildNotification`

Child LSP process management.
Manages spawning and communicating with child LSP servers (e.g.,
rust-analyzer, pyright) via JSON-RPC over stdio.
The I/O is split: a writer half sends requests/notifications to the child's
stdin, while a background tokio task reads from stdout and dispatches
responses (to waiting request futures) and notifications (to a channel).

<storycode:copy id="f-ebc4fbd32a25-ChildNotification">
//! Child LSP process management.
//!
//! Manages spawning and communicating with child LSP servers (e.g.,
//! rust-analyzer, pyright) via JSON-RPC over stdio.
//!
//! The I/O is split: a writer half sends requests/notifications to the child's
//! stdin, while a background tokio task reads from stdout and dispatches
//! responses (to waiting request futures) and notifications (to a channel).

use std::collections::HashMap;
use std::sync::Arc;
use std::sync::atomic::{AtomicI64, Ordering};

use serde_json::Value;
use tokio::io::{AsyncBufReadExt, AsyncWriteExt, BufReader};
use tokio::process::{Child, Command};
use tokio::sync::{Mutex, mpsc, oneshot};
use tokio::task::JoinHandle;

/// A notification received from a child LSP server.
#[derive(Debug, Clone)]
pub struct ChildNotification {
    /// The language ID of the child that sent this notification.
    pub language_id: String,
    /// The JSON-RPC method name (e.g., "textDocument/publishDiagnostics").
    pub method: String,
    /// The notification params.
    pub params: Value,
}

</storycode:copy>
<a id="f-ebc4fbd32a25-ChildLspHandle"></a>
### `ChildLspHandle`

Handle for communicating with a child LSP server.
The handle is cheaply cloneable (all state is behind `Arc`). A background
task continuously reads the child's stdout, dispatching responses to waiting
callers and forwarding notifications to a shared channel.

<storycode:copy id="f-ebc4fbd32a25-ChildLspHandle">
/// Handle for communicating with a child LSP server.
///
/// The handle is cheaply cloneable (all state is behind `Arc`). A background
/// task continuously reads the child's stdout, dispatching responses to waiting
/// callers and forwarding notifications to a shared channel.
#[derive(Clone)]
pub struct ChildLspHandle {
    language_id: String,
    /// What this server must be told at `initialize` to work here.
    init_options: Option<Value>,
    definition_readings: bool,
    is_typescript_language_server: bool,
    environment_kind: Option<&'static str>,
    settings: Arc<Mutex<Value>>,
    stdin: Arc<Mutex<tokio::io::BufWriter<tokio::process::ChildStdin>>>,
    next_id: Arc<AtomicI64>,
    pending: Arc<Mutex<Option<HashMap<i64, oneshot::Sender<Value>>>>>,
    process: Arc<Mutex<Child>>,
    reader_handle: Arc<JoinHandle<()>>,
}

</storycode:copy>
<a id="f-ebc4fbd32a25-impl-ChildLspHandle"></a>
### `impl-ChildLspHandle`

Initialize each child with an explicit workspace-folder identity as well as the legacy root URI. Basedpyright creates regular workspaces from `workspaceFolders` or `rootPath`; a root URI alone can leave cross-file rename in single-file mode. This is shared transport context for every frontend, not a presentation-specific retry or invented reference. An absent root stays null. The real-provider two-file preview witness exercises the resulting behavior rather than asserting only the shape of an initialization object. See the [provider workspace initializer](https://github.com/DetachHead/basedpyright/blob/main/packages/pyright-internal/src/workspaceFactory.ts#L135-L143) for the routing decision.

A replacement owns its subprocess as soon as it spawns. Cancelling
initialization or rejecting a startup drops that process on the same ownership
path as a failed launch. Retirement gives the child a bounded LSP shutdown and
exit exchange before forcing cleanup. Cleanup continues if the caller stops
waiting.

The refreshed TypeScript child must answer from its complete project, so use
the semantic server when the command identifies the installed TypeScript
Language Server. Custom transports and ordinary startup keep their existing
initialization options.

The C# server queries MSBuild at initialization. Give it the analysis directory
for SDK selection and a discovered SDK location when the GUI inherited no
usable .NET environment. MSBuild uses the SDK root for discovery and invokes
`dotnet` by name to load projects. Set both in the language server's process
environment so Finder launches work without shell setup.

<storycode:copy id="f-ebc4fbd32a25-impl-ChildLspHandle">
impl ChildLspHandle {
    /// Spawn a new child LSP server and start the background reader.
    ///
    /// Returns the handle and an unbounded receiver for notifications from
    /// this child. The caller should drain the receiver to process
    /// notifications like `textDocument/publishDiagnostics`.
    pub async fn spawn(
        language_id: &str,
        root_uri: &str,
        notification_tx: mpsc::UnboundedSender<ChildNotification>,
    ) -> Result<Self, ChildLspError> {
        let root = tower_lsp::lsp_types::Url::parse(root_uri)
            .ok()
            .and_then(|u| u.to_file_path().ok());
        let (mut cmd_parts, mut init_options) = if crate::server_config::command_for(language_id).is_none()
        {
            root.as_deref()
                .and_then(|p| crate::discovery::discover(language_id, p))
                .map(|d| (d.command, d.init_options))
                .map(Ok)
                .unwrap_or_else(|| lsp_launch(language_id))?
        } else {
            lsp_launch(language_id)?
        };
        if let Some(root) = root.as_deref() {
            hick_plugins::lsp_discovery::bind_workspace(&mut cmd_parts, root, &mut init_options);
        }
        let program = &cmd_parts[0];
        let environment_kind = if language_id != "python" {
            None
        } else if program.contains("pyright") {
            Some("pyright")
        } else if program.contains("pylsp") {
            Some("pylsp")
        } else {
            None
        };
        let settings = Arc::new(Mutex::new(
            root.as_deref()
                .map(|p| crate::project_environment::settings(environment_kind, p))
                .unwrap_or(Value::Null),
        ));
        let args = &cmd_parts[1..];

        let mut command = Command::new(program);
        let program_path = std::path::Path::new(program);
        if program_path.file_stem().is_some_and(|name| name == "csharp-ls") {
            if let Some(root) = root.as_deref().filter(|_| program_path.is_absolute()) {
                command.current_dir(root);
            }
            if let Some(dotnet) = csharp_dotnet_root() {
                command.env("DOTNET_ROOT", &dotnet);
                let inherited = std::env::var_os("PATH").unwrap_or_default();
                let paths = std::iter::once(dotnet).chain(std::env::split_paths(&inherited));
                if let Ok(path) = std::env::join_paths(paths) {
                    command.env("PATH", path);
                }
            }
        }
        let mut child = command
            .args(args)
            .kill_on_drop(true)
            .stdin(std::process::Stdio::piped())
            .stdout(std::process::Stdio::piped())
            .stderr(std::process::Stdio::inherit())
            .spawn()
            .map_err(|source| ChildLspError::SpawnFailed {
                command: cmd_parts.join(" "),
                source,
            })?;

        let child_stdin = child
            .stdin
            .take()
            .expect("stdin was configured as piped but take() returned None; this is a tokio bug");
        let child_stdout = child
            .stdout
            .take()
            .expect("stdout was configured as piped but take() returned None; this is a tokio bug");

        let pending: Arc<Mutex<Option<HashMap<i64, oneshot::Sender<Value>>>>> =
            Arc::new(Mutex::new(Some(HashMap::new())));

        let lang_id = language_id.to_string();
        let pending_clone = Arc::clone(&pending);
        let child_stdin = Arc::new(Mutex::new(tokio::io::BufWriter::new(child_stdin)));
        let response_writer = child_stdin.clone();
        let reader_settings = settings.clone();
        let reader_handle = tokio::spawn(async move {
            let mut stdout = BufReader::new(child_stdout);
            while let Ok(msg) = read_message(&mut stdout).await {
                // Response (has "id" and no "method")?
                if let Some(id) = msg.get("id").and_then(|v| v.as_i64())
                    && msg.get("method").is_none()
                {
                    let mut pending = pending_clone.lock().await;
                    if let Some(tx) = pending.as_mut().and_then(|requests| requests.remove(&id)) {
                        let _ = tx.send(msg);
                    }
                    continue;
                }
                // Notification (has "method", no "id" or "id" is null)?
                if let Some(method) = msg.get("method").and_then(|m| m.as_str()) {
                    if let Some(id) = msg.get("id").filter(|id| !id.is_null()) {
                        let result = if method == "workspace/configuration" {
                            crate::project_environment::configuration(
                                &*reader_settings.lock().await,
                                &msg["params"],
                            )
                        } else if method == "workspace/applyEdit" {
                            serde_json::json!({"applied": false})
                        } else {
                            Value::Null
                        };
                        let _ = send_message(
                            &response_writer,
                            &serde_json::json!({"jsonrpc":"2.0","id":id,"result":result}),
                        )
                        .await;
                        continue;
                    }
                    let _ = notification_tx.send(ChildNotification {
                        language_id: lang_id.clone(),
                        method: method.to_string(),
                        params: msg.get("params").cloned().unwrap_or(Value::Null),
                    });
                }
            }
            // Close admission and drop all pending senders in the same
            // transition so a late request cannot wait on the closed pipe.
            drop(pending_clone.lock().await.take());
        });

        Ok(Self {
            language_id: language_id.to_string(),
            init_options,
            definition_readings: false,
            is_typescript_language_server: launches_typescript_language_server(&cmd_parts),
            environment_kind,
            settings,
            stdin: child_stdin,
            next_id: Arc::new(AtomicI64::new(1)),
            pending,
            process: Arc::new(Mutex::new(child)),
            reader_handle: Arc::new(reader_handle),
        })
    }

    /// Send an LSP request and wait for the matching response.
    pub async fn request(&self, method: &str, params: Value) -> Result<Value, ChildLspError> {
        self.request_inner(method, params, None).await
    }

    /// Background diagnostics wait a bounded time after the complete frame is
    /// sent. Do not interrupt framing, and release the response slot on timeout.
    pub(crate) async fn request_with_reply_timeout(
        &self,
        method: &str,
        params: Value,
        wait: std::time::Duration,
    ) -> Result<Value, ChildLspError> {
        self.request_inner(method, params, Some(wait)).await
    }

    pub(crate) fn same_connection(&self, other: &Self) -> bool {
        Arc::ptr_eq(&self.next_id, &other.next_id)
    }

    pub(crate) fn receiving(&self) -> bool {
        !self.reader_handle.is_finished()
    }

    async fn request_inner(
        &self,
        method: &str,
        params: Value,
        wait: Option<std::time::Duration>,
    ) -> Result<Value, ChildLspError> {
        let id = self.next_id.fetch_add(1, Ordering::Relaxed);
        let (tx, rx) = oneshot::channel();
        self.pending.lock().await.as_mut().ok_or(ChildLspError::ProcessExited)?.insert(id, tx);
        let message = serde_json::json!({
            "jsonrpc": "2.0",
            "id": id,
            "method": method,
            "params": params,
        });
        if let Err(error) = send_message(&self.stdin, &message).await {
            self.remove_pending(id).await;
            return Err(error);
        }
        let response = if let Some(wait) = wait {
            match tokio::time::timeout(wait, rx).await {
                Ok(response) => response,
                Err(_) => {
                    self.remove_pending(id).await;
                    return Err(ChildLspError::ReplyTimeout);
                }
            }
        } else {
            rx.await
        }.map_err(|_| ChildLspError::ProcessExited)?;

        if let Some(error) = response.get("error") {
            let code = error.get("code").and_then(|c| c.as_i64()).unwrap_or(-1);
            let message = error
                .get("message")
                .and_then(|m| m.as_str())
                .unwrap_or("unknown error")
                .to_string();
            return Err(ChildLspError::JsonRpc { code, message });
        }

        Ok(response.get("result").cloned().unwrap_or(Value::Null))
    }

    async fn remove_pending(&self, id: i64) {
        if let Some(requests) = self.pending.lock().await.as_mut() {
            requests.remove(&id);
        }
    }

    /// Send an LSP notification (no response expected).
    pub async fn notify(&self, method: &str, params: Value) -> Result<(), ChildLspError> {
        let message = serde_json::json!({
            "jsonrpc": "2.0",
            "method": method,
            "params": params,
        });

        send_message(&self.stdin, &message).await
    }

    /// Initialize the child LSP server with the given workspace root.
    pub(crate) fn set_definition_readings(&mut self, enabled: bool) {
        self.definition_readings = enabled;
    }

    pub async fn initialize(&self, root_uri: &str) -> Result<Value, ChildLspError> {
        self.initialize_with_document_diagnostics(root_uri, false).await
    }

    pub(crate) async fn initialize_with_document_diagnostics(
        &self,
        root_uri: &str,
        document_diagnostics: bool,
    ) -> Result<Value, ChildLspError> {
        self.initialize_provider(root_uri, document_diagnostics, false).await
    }

    pub(crate) async fn initialize_replacement(
        &self,
        root_uri: &str,
        semantic_only: bool,
    ) -> Result<Value, ChildLspError> {
        tokio::time::timeout(
            std::time::Duration::from_secs(10),
            self.initialize_provider(root_uri, false, semantic_only),
        ).await.map_err(|_| ChildLspError::InitializeTimeout)?
    }

    async fn initialize_provider(
        &self,
        root_uri: &str,
        document_diagnostics: bool,
        semantic_only: bool,
    ) -> Result<Value, ChildLspError> {
        let mut params = serde_json::json!({
            "processId": std::process::id(),
            "rootUri": root_uri,
            "workspaceFolders": if root_uri.is_empty() { Value::Null } else {
                serde_json::json!([{ "uri": root_uri, "name": "Hickory workspace" }])
            },
            "capabilities": {
                "workspace": { "symbol": {}, "configuration": true, "workspaceEdit": { "documentChanges": true, "resourceOperations": ["create", "rename", "delete"] } },
                "textDocument": {
                    "publishDiagnostics": {
                        "relatedInformation": true,
                        "versionSupport": true
                    },
                    "completion": {
                        "completionItem": {
                            "snippetSupport": true,
                            "insertReplaceSupport": true,
                            "labelDetailsSupport": true,
                            "commitCharactersSupport": true
                        }
                    },
                    "hover": {
                        "contentFormat": ["plaintext", "markdown"]
                    },
                    "definition": {},
                    // Declared because a server that is not asked for a
                    // feature does not implement it: pyright and
                    // rust-analyzer both gate semantic tokens, inlay hints
                    // and code actions on the client saying it wants them.
                    "declaration": {},
                    "typeDefinition": {},
                    "typeHierarchy": {},
                    "implementation": {},
                    "references": {},
                    "documentHighlight": {},
                    "documentSymbol": { "hierarchicalDocumentSymbolSupport": true },
                    "signatureHelp": {
                        "signatureInformation": {
                            "documentationFormat": ["markdown", "plaintext"],
                            "parameterInformation": { "labelOffsetSupport": true },
                            "activeParameterSupport": true
                        }
                    },
                    "codeAction": {
                        "dataSupport":true,
                        "resolveSupport":{"properties":["edit","command"]},
                        "codeActionLiteralSupport": {
                            "codeActionKind": { "valueSet": ["quickfix", "refactor", "source"] }
                        }
                    },
                    "rename": { "prepareSupport": true },
                    "formatting": {},
                    "rangeFormatting": {},
                    "foldingRange": { "lineFoldingOnly": true },
                    "selectionRange": {},
                    "inlayHint": {},
                    "codeLens": {},
                    "semanticTokens": {
                        "requests": { "full": true, "range": true },
                        "tokenTypes": [
                            "namespace", "type", "class", "enum", "interface", "struct",
                            "typeParameter", "parameter", "variable", "property", "enumMember",
                            "event", "function", "method", "macro", "keyword", "modifier",
                            "comment", "string", "number", "regexp", "operator", "decorator"
                        ],
                        "tokenModifiers": [
                            "declaration", "definition", "readonly", "static", "deprecated",
                            "abstract", "async", "modification", "documentation", "defaultLibrary"
                        ],
                        "formats": ["relative"]
                    }
                }
            }
        });

        if self.definition_readings
            && let Some(reading) = hick_plugins::lsp_discovery::DEFINITION_READINGS.iter().find(|reading| reading.language == self.language_id)
        {
            params["capabilities"]["experimental"] = (reading.experimental)();
        }

        if document_diagnostics {
            params["capabilities"]["textDocument"]["diagnostic"] = serde_json::json!({
                "dynamicRegistration": false,
                "relatedDocumentSupport": false
            });
        }

        // Whatever discovery worked out this server needs to find its own
        // back end. Added here rather than baked into the literal above
        // because it is per-server and per-machine.
        let mut options = self.init_options.clone();
        if semantic_only && self.is_typescript_language_server {
            let options = options.get_or_insert_with(|| serde_json::json!({}));
            if !options.is_object() {
                *options = serde_json::json!({});
            }
            if !options["tsserver"].is_object() {
                options["tsserver"] = serde_json::json!({});
            }
            options["tsserver"]["useSyntaxServer"] = Value::String("never".into());
        }
        if let Some(options) = options {
            params["initializationOptions"] = options;
        }

        let result = self.request("initialize", params).await?;
        self.notify("initialized", serde_json::json!({})).await?;
        self.refresh_environment(root_uri).await?;

        Ok(result)
    }

    pub async fn refresh_environment(&self, root_uri: &str) -> Result<(), ChildLspError> {
        if self.environment_kind.is_none() {
            return Ok(());
        }
        if let Some(root) = tower_lsp::lsp_types::Url::parse(root_uri)
            .ok()
            .and_then(|u| u.to_file_path().ok())
        {
            let settings = crate::project_environment::settings(self.environment_kind, &root);
            *self.settings.lock().await = settings.clone();
            self.notify(
                "workspace/didChangeConfiguration",
                serde_json::json!({"settings":settings}),
            )
            .await?;
        }
        Ok(())
    }

    /// Shut down the child LSP server gracefully.
    pub async fn shutdown(&self) -> Result<(), ChildLspError> {
        self.clone().retire().await;
        Ok(())
    }

    pub(crate) async fn retire(self) {
        let cleanup = tokio::spawn(async move {
            // This pipe will never be reused. Bound the complete handshake,
            // including writes, before terminating the provider.
            let _ = tokio::time::timeout(std::time::Duration::from_millis(750), async {
                let _ = self.request("shutdown", Value::Null).await;
                let _ = self.notify("exit", Value::Null).await;
            }).await;
            self.stop_process().await;
        });
        let _ = cleanup.await;
    }

    /// Stop an unusable connection without writing another frame.
    pub(crate) async fn abort(self) {
        let cleanup = tokio::spawn(async move {
            self.stop_process().await;
        });
        let _ = cleanup.await;
    }

    async fn stop_process(&self) {
        drop(self.pending.lock().await.take());
        self.reader_handle.abort();
        let _ = self.process.lock().await.kill().await;
    }

    pub fn language_id(&self) -> &str {
        &self.language_id
    }
}

// Recognize the normal executable and Node's exact npm entry point, including
// when a stdio relay passes that entry point as its child command.
fn launches_typescript_language_server(command: &[String]) -> bool {
    fn basename(path: &str) -> &str {
        path.rsplit(['/', '\\']).next().unwrap_or(path)
    }
    fn npm_entry(path: &str) -> bool {
        let path = path.replace('\\', "/");
        let entry = "typescript-language-server/lib/cli.mjs";
        path == entry || path.strip_suffix(entry).is_some_and(|parent| parent.ends_with('/'))
    }
    command.first().is_some_and(|program| {
        matches!(basename(program), "typescript-language-server" | "typescript-language-server.cmd" | "typescript-language-server.exe")
            || (npm_entry(program) && command.iter().any(|arg| arg == "--stdio"))
    }) || command.windows(3).any(|args| {
        matches!(basename(&args[0]), "node" | "node.exe")
            && npm_entry(&args[1]) && args[2] == "--stdio"
    })
}
</storycode:copy>
### Locate the C# SDK for the child process

The SDK search uses the inherited root and PATH before conventional
installations. MSBuild receives the SDK directory even when Finder starts
the host with only system directories on PATH.

<storycode:copy id="csharp-dotnet-sdk">
fn csharp_dotnet_root() -> Option<std::path::PathBuf> {
    use std::{env, path::PathBuf};
    let executable = if cfg!(windows) { "dotnet.exe" } else { "dotnet" };
    let path = env::var_os("PATH").unwrap_or_default();
    let home = env::var_os("HOME").or_else(|| env::var_os("USERPROFILE")).map(PathBuf::from);
    let inherited = env::var_os("DOTNET_ROOT").map(PathBuf::from);
    let home_installs = home.into_iter().flat_map(|home| [
        home.join("Library/Application Support/dotnetup/dotnet"),
        home.join(".dotnet"),
    ]);
    let system_installs = ["/usr/local/share/dotnet", "/usr/share/dotnet"]
        .into_iter().map(PathBuf::from)
        .chain(env::var_os("ProgramFiles").map(|dir| PathBuf::from(dir).join("dotnet")));
    inherited.into_iter().chain(env::split_paths(&path).filter(|dir| dir.is_absolute()))
        .chain(home_installs).chain(system_installs)
        .filter_map(|dir| dir.join(executable).canonicalize().ok())
        .find_map(|binary| {
            let root = binary.parent()?;
            (binary.is_file() && root.join("sdk").is_dir()).then(|| root.to_path_buf())
        })
}


// ------------------------------------------------------------------
// Free-standing I/O helpers
// ------------------------------------------------------------------

</storycode:copy>
<a id="f-ebc4fbd32a25-send_message"></a>
### `send_message`

<storycode:copy id="f-ebc4fbd32a25-send_message">
async fn send_message(
    stdin: &Arc<Mutex<tokio::io::BufWriter<tokio::process::ChildStdin>>>,
    message: &Value,
) -> Result<(), ChildLspError> {
    let body = serde_json::to_string(message)?;
    let header = format!("Content-Length: {}\r\n\r\n", body.len());

    let mut stdin = stdin.lock().await;
    stdin.write_all(header.as_bytes()).await?;
    stdin.write_all(body.as_bytes()).await?;
    stdin.flush().await?;

    Ok(())
}

</storycode:copy>
<a id="f-ebc4fbd32a25-read_message"></a>
### `read_message`

<storycode:copy id="f-ebc4fbd32a25-read_message">
async fn read_message(
    stdout: &mut BufReader<tokio::process::ChildStdout>,
) -> Result<Value, ChildLspError> {
    let content_length = read_content_length(stdout).await?;

    let mut body = vec![0u8; content_length];
    tokio::io::AsyncReadExt::read_exact(stdout, &mut body).await?;

    let value: Value = serde_json::from_slice(&body)?;
    Ok(value)
}

</storycode:copy>
<a id="f-ebc4fbd32a25-read_content_length"></a>
### `read_content_length`

<storycode:copy id="f-ebc4fbd32a25-read_content_length">
async fn read_content_length(
    stdout: &mut BufReader<tokio::process::ChildStdout>,
) -> Result<usize, ChildLspError> {
    let mut content_length: Option<usize> = None;
    let mut line = String::new();

    loop {
        line.clear();
        let bytes_read = stdout.read_line(&mut line).await?;
        if bytes_read == 0 {
            return Err(ChildLspError::ProcessExited);
        }

        let trimmed = line.trim();
        if trimmed.is_empty() {
            break;
        }

        if let Some(value) = trimmed.strip_prefix("Content-Length:") {
            content_length = Some(value.trim().parse::<usize>().map_err(|_| {
                ChildLspError::Io(std::io::Error::new(
                    std::io::ErrorKind::InvalidData,
                    format!(
                        "child LSP sent a Content-Length header with a \
                         non-numeric value: '{}'",
                        value.trim()
                    ),
                ))
            })?);
        }
    }

    content_length.ok_or_else(|| {
        ChildLspError::Io(std::io::Error::new(
            std::io::ErrorKind::InvalidData,
            "child LSP sent a message without a Content-Length header",
        ))
    })
}

</storycode:copy>
<a id="f-ebc4fbd32a25-ChildLspError"></a>
### `ChildLspError`

Errors that can occur when communicating with a child LSP server.

<storycode:copy id="f-ebc4fbd32a25-ChildLspError">
/// Errors that can occur when communicating with a child LSP server.
#[derive(Debug, thiserror::Error)]
pub enum ChildLspError {
    #[error("the language dispatcher has shut down")]
    DispatcherStopped,

    #[error("the child language server is starting")]
    ProviderStarting,

    #[error("the replacement child language server did not finish initializing in time")]
    InitializeTimeout,

    /// No known LSP server for the requested language.
    #[error(
        "no LSP server known for language '{language_id}'. \
         Supported languages: rust, python, typescript, javascript, json, go, c, cpp, lua, zig, nix"
    )]
    UnknownLanguage { language_id: String },

    /// The child LSP process failed to start.
    #[error(
        "failed to spawn LSP server '{command}': {source}. \
         Make sure the language server is installed and available on PATH"
    )]
    SpawnFailed {
        command: String,
        source: std::io::Error,
    },

    /// An I/O error while reading from or writing to the child process.
    #[error("I/O error communicating with child LSP: {0}")]
    Io(#[from] std::io::Error),

    /// The child LSP returned a JSON-RPC error response.
    #[error("JSON-RPC error from child LSP: {message} (code {code})")]
    JsonRpc { code: i64, message: String },

    /// Failed to serialize or deserialize JSON-RPC messages.
    #[error("failed to parse JSON-RPC message: {0}")]
    Json(#[from] serde_json::Error),

    /// A complete request frame did not receive a reply in time.
    #[error("child LSP did not reply within its diagnostic read budget")]
    ReplyTimeout,

    /// The child process exited before sending a complete response.
    #[error(
        "child LSP server exited unexpectedly. \
         This may indicate a crash in the language server"
    )]
    ProcessExited,
}

</storycode:copy>
<a id="f-ebc4fbd32a25-lsp_command"></a>
### `lsp_command`

Map a language ID to the command (program + arguments) for spawning that
language's LSP server.
A project's `.hick-lsp.json` wins over the built-in default, so a
repository that has already chosen a server for a language gets the same
one inside its `hick:file` blocks — see [`crate::server_config`].

<storycode:copy id="f-ebc4fbd32a25-lsp_command">
/// Map a language ID to the command (program + arguments) for spawning that
/// language's LSP server.
///
/// A project's `.hick-lsp.json` wins over the built-in default, so a
/// repository that has already chosen a server for a language gets the same
/// one inside its `hick:file` blocks — see [`crate::server_config`].
pub fn lsp_command(language_id: &str) -> Result<Vec<String>, ChildLspError> {
    lsp_launch(language_id).map(|launch| launch.0)
}

</storycode:copy>
<a id="f-ebc4fbd32a25-lsp_launch"></a>
### `lsp_launch`

The command AND the `initializationOptions` that command needs here.
Two things rather than one because some servers cannot work without
being told where their own back end is, and that is configuration, not
an argument — see [`crate::discovery::Discovered::init_options`].

<storycode:copy id="f-ebc4fbd32a25-lsp_launch">
/// The command AND the `initializationOptions` that command needs here.
///
/// Two things rather than one because some servers cannot work without
/// being told where their own back end is, and that is configuration, not
/// an argument — see [`crate::discovery::Discovered::init_options`].
pub fn lsp_launch(
    language_id: &str,
) -> Result<(Vec<String>, Option<serde_json::Value>), ChildLspError> {
    // 1. What the project declared, if anything. An explicit choice always
    //    wins — `hick init` writes it from the repository's own editor config.
    if let Some(command) = crate::server_config::command_for(language_id) {
        return Ok((command, None));
    }
    // 2. What is actually installed, found where installers put things. This
    //    is the path that makes configuration unnecessary: a machine with
    //    pyright gets pyright without anybody saying so, and a project that
    //    pins its own server in node_modules gets that one instead.
    if let Some(found) =
        crate::discovery::discover(language_id, crate::server_config::project_root())
    {
        tracing::info!(
            language_id,
            origin = found.origin,
            command = found.command.join(" "),
            "discovered a language server"
        );
        return Ok((found.command, found.init_options));
    }
    // 3. The bare name, so a server on PATH under a conventional name still
    //    works even if discovery's directory list missed it.
    if let Some(hick_plugins::Interface::Lsp { candidates, .. }) =
        hick_plugins::registry().interface(language_id, hick_plugins::InterfaceKind::Lsp)
        && let Some(candidate) = candidates.first()
    {
        let mut command = vec![candidate.bin.to_string()];
        command.extend(candidate.args.iter().map(|arg| arg.to_string()));
        return Ok((command, None));
    }
    Err(ChildLspError::UnknownLanguage {
        language_id: language_id.to_string(),
    })
}

</storycode:copy>
<a id="f-ebc4fbd32a25-tests"></a>
### `tests`

Check that a working relay can identify the npm server by its exact entry
point. A generic TypeScript adapter or a similarly named package must retain
its own initialization behavior.

<storycode:copy id="f-ebc4fbd32a25-tests">
#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn replacement_semantic_mode_identifies_only_typescript_language_server() {
        let identify = |args: &[&str]| launches_typescript_language_server(
            &args.iter().map(|arg| arg.to_string()).collect::<Vec<_>>(),
        );
        assert!(identify(&["/workspace/node_modules/.bin/typescript-language-server", "--stdio"]));
        assert!(identify(&[
            "python3", "relay.py", "trace.jsonl", "node",
            "/workspace/node_modules/typescript-language-server/lib/cli.mjs", "--stdio",
        ]));
        assert!(identify(&[
            "node.exe", "C:\\tools\\typescript-language-server\\lib\\cli.mjs", "--stdio",
        ]));
        assert!(!identify(&["typescript-language-server-custom", "--stdio"]));
        assert!(!identify(&["node", "/workspace/not-typescript-language-server/lib/cli.mjs", "--stdio"]));
        assert!(!identify(&["node", "/workspace/typescript-language-server/lib/cli.mjs"]));
        assert!(!identify(&["custom-adapter", "--stdio"]));
    }

    #[test]
    fn known_languages_return_commands() {
        for lang in &[
            "rust",
            "python",
            "typescript",
            "javascript",
            "typescriptreact",
            "javascriptreact",
            "json",
            "go",
            "c",
            "cpp",
            "lua",
            "zig",
            "nix",
        ] {
            let result = lsp_command(lang);
            assert!(
                result.is_ok(),
                "expected Ok for language '{lang}', got {result:?}"
            );
            assert!(
                !result.unwrap().is_empty(),
                "expected non-empty command for language '{lang}'"
            );
        }
    }

    #[test]
    fn unknown_language_returns_error() {
        let result = lsp_command("brainfuck");
        assert!(result.is_err());
        let err = result.unwrap_err();
        let msg = err.to_string();
        assert!(
            msg.contains("brainfuck"),
            "error should mention the unknown language: {msg}"
        );
        assert!(
            msg.contains("Supported languages"),
            "error should list supported languages: {msg}"
        );
    }
}
</storycode:copy>

### Assemble `crates/hick-lsp/src/child_lsp.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-lsp/src/child_lsp.rs"><storycode:paste select="#f-ebc4fbd32a25-ChildNotification"/><storycode:paste select="#f-ebc4fbd32a25-ChildLspHandle"/><storycode:paste select="#f-ebc4fbd32a25-impl-ChildLspHandle"/><storycode:paste select="#csharp-dotnet-sdk"/><storycode:paste select="#f-ebc4fbd32a25-send_message"/><storycode:paste select="#f-ebc4fbd32a25-read_message"/><storycode:paste select="#f-ebc4fbd32a25-read_content_length"/><storycode:paste select="#f-ebc4fbd32a25-ChildLspError"/><storycode:paste select="#f-ebc4fbd32a25-lsp_command"/><storycode:paste select="#f-ebc4fbd32a25-lsp_launch"/><storycode:paste select="#f-ebc4fbd32a25-tests"/></storycode:file>

</storycode:doc>
