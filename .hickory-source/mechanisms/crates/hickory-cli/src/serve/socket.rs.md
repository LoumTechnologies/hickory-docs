<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/socket.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-ce0f0e119d3c"></a>
## `crates/hickory-cli/src/serve/socket.rs`

Related contracts: [Persist local document edits in ordinary files](../../../../../guarantees/collaboration/local-session-writes-your-files/contract.md), [A Plain File Has The Same Debugger A Document Has](../../../../../guarantees/debugging/a-plain-file-has-the-same-debugger/contract.md), [One Language Server Session Per Workspace](../../../../../guarantees/editor-intelligence/one-language-server-per-workspace/contract.md), [The Notebook Asks The Same Questions An Editor Does](../../../../../guarantees/editor-intelligence/the-notebook-asks-the-same-questions-an-editor-does/contract.md), [Keep a prediction separate from the answer it is tested against](../../../../../guarantees/verification/predictions-precede-managed-observation/contract.md).

<a id="f-ce0f0e119d3c-NEXT_CLIENT_ID"></a>
### `NEXT_CLIENT_ID`

The collaboration socket, local edition.
The frame protocol is the hosted server's, because it is the same client:
`0x00` Yjs sync/awareness, `0x01` run events, `0x02` the LSP bridge.
`0x02` used to go unanswered here, on the reasoning that a local session
had no per-project checkout to start child language servers against. That
stopped being true when the desktop app began opening a folder: the served
directory IS the checkout. It is now bridged to an in-process `hick-lsp`
(see [`super::lsp_bridge`]) — one per workspace, shared by every socket,
and started on the first `0x02` frame anybody sends, so a session that
never asks a language question never spawns a language server.
`?doc=workspace` opens a socket with no document room at all: only the
language channel. That is how a plain file — `src/main.rs`, with no
document and so no room — gets the same language server the documents
have.
The room machinery is `hickory-collab`, shared with the hosted server. What
differs is only the gate in front of it.

<storycode:copy id="f-ce0f0e119d3c-NEXT_CLIENT_ID">
//! The collaboration socket, local edition.
//!
//! The frame protocol is the hosted server's, because it is the same client:
//! `0x00` Yjs sync/awareness, `0x01` run events, `0x02` the LSP bridge.
//!
//! `0x02` used to go unanswered here, on the reasoning that a local session
//! had no per-project checkout to start child language servers against. That
//! stopped being true when the desktop app began opening a folder: the served
//! directory IS the checkout. It is now bridged to an in-process `hick-lsp`
//! (see [`super::lsp_bridge`]) — one per workspace, shared by every socket,
//! and started on the first `0x02` frame anybody sends, so a session that
//! never asks a language question never spawns a language server.
//!
//! `?doc=workspace` opens a socket with no document room at all: only the
//! language channel. That is how a plain file — `src/main.rs`, with no
//! document and so no room — gets the same language server the documents
//! have.
//!
//! The room machinery is `hickory-collab`, shared with the hosted server. What
//! differs is only the gate in front of it.

use std::sync::atomic::{AtomicU64, Ordering};

use axum::extract::ws::{Message as WsMessage, WebSocket, WebSocketUpgrade};
use axum::extract::{Query, State};
use axum::response::{IntoResponse, Response};
use futures::{SinkExt as _, StreamExt as _};
use hickory_collab::{CHANNEL_DEBUG, CHANNEL_LSP, CHANNEL_RUN, CHANNEL_YJS};
use serde::Deserialize;
use tokio::sync::mpsc;

use super::LocalState;
use super::api::ApiError;

static NEXT_CLIENT_ID: AtomicU64 = AtomicU64::new(1);

</storycode:copy>
<a id="f-ce0f0e119d3c-WsParams"></a>
### `WsParams`

<storycode:copy id="f-ce0f0e119d3c-WsParams">
#[derive(Deserialize)]
pub struct WsParams {
    doc: String,
}

</storycode:copy>
<a id="f-ce0f0e119d3c-ws_handler"></a>
### Admit one Simple UI window per engine workspace

The workspace owns one permit. Keep it as long as the socket lives, so a
duplicate request cannot displace the active editor. Include the engine
workspace's epoch in the acknowledgement so a disconnected window can only
resume its retained editors against the workspace instance that opened them.

`WS /api/ws?doc=doc:<id>`, or `?doc=workspace` for the language channel
alone.

<storycode:copy id="f-ce0f0e119d3c-ws_handler">
/// Only one Simple UI window can attach to this workspace. All host shells
/// forwarding to this engine share the same semaphore. The socket owns its
/// permit, so closing a tab, shell or connection releases it. The existing
/// exclusive connection also carries explicit decision review actions.
/// Agent UI RPC and the general review HTTP route have no write authority here.
pub async fn simple_window(State(state): State<LocalState>, upgrade: WebSocketUpgrade) -> Response {
    upgrade.max_message_size(16 * 1024).on_upgrade(move |mut socket| async move {
        let Ok(permit) = state.simple_window.clone().try_acquire_owned() else {
            let _ = socket.send(WsMessage::Text("already-open".into())).await;
            return;
        };
        let admission = format!("opened:{}", state.simple_window_epoch);
        if socket.send(WsMessage::Text(admission.into())).await.is_ok() {
            while let Some(Ok(message)) = socket.recv().await {
                match message {
                    WsMessage::Close(_) => break,
                    WsMessage::Text(text) => {
                        if let Some(reply) = window_decision_reply(state.clone(), &text).await
                            && socket.send(WsMessage::Text(reply.into())).await.is_err()
                        {
                            break;
                        }
                    }
                    _ => {}
                }
            }
        }
        drop(permit);
    })
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct WindowDecisionEnvelope {
    kind: String,
    id: String,
    decision: serde_json::Value,
}

async fn window_decision_reply(state: LocalState, text: &str) -> Option<String> {
    let envelope: WindowDecisionEnvelope = serde_json::from_str(text).ok()?;
    if envelope.kind != "specification-decision" || envelope.id.len() > 64 { return None; }
    let result = match serde_json::from_value(envelope.decision) {
        Ok(request) => super::specification_coverage::decision_command(state, request).await,
        Err(_) => Err("The decision review request is malformed.".into()),
    };
    let reply = match result {
        Ok(result) => serde_json::json!({"kind":envelope.kind,"id":envelope.id,"result":result}),
        Err(error) => serde_json::json!({"kind":envelope.kind,"id":envelope.id,"error":error}),
    };
    Some(reply.to_string())
}

/// `WS /api/ws?doc=doc:<id>`, or `?doc=workspace` for the language channel
/// alone.
pub async fn ws_handler(
    State(state): State<LocalState>,
    Query(params): Query<WsParams>,
    upgrade: WebSocketUpgrade,
) -> Response {
    if params.doc == WORKSPACE_ROOM {
        return upgrade.on_upgrade(move |socket| async move {
            if let Err(e) = run_workspace_socket(state, socket).await {
                log::debug!("local workspace socket ended: {e:#}");
            }
        });
    }
    // Output rooms (`output:<id>:<path>`) are a hosted feature: locally the
    // generated files are on disk, and the editor edits them through
    // `/outputs/edit`, which resolves into the document.
    let Some(doc_id) = params.doc.strip_prefix("doc:") else {
        return ApiError::bad_request(
            "doc must be doc:<id> — live output rooms are not part of a local session",
        )
        .into_response();
    };
    let doc_id = doc_id.to_string();

    if state.index.path_of(&doc_id).is_none() {
        return ApiError::not_found(format!("no document {doc_id} in this session"))
            .into_response();
    }

    upgrade.on_upgrade(move |socket| async move {
        if let Err(e) = run_socket(state, doc_id, socket).await {
            log::debug!("local ws session ended: {e:#}");
        }
    })
}

</storycode:copy>
<a id="f-ce0f0e119d3c-WORKSPACE_ROOM"></a>
### `WORKSPACE_ROOM`

The room name for a socket that carries no document: the language channel
for plain files, which have no room of their own.

<storycode:copy id="f-ce0f0e119d3c-WORKSPACE_ROOM">
/// The room name for a socket that carries no document: the language channel
/// for plain files, which have no room of their own.
const WORKSPACE_ROOM: &str = "workspace";

</storycode:copy>
<a id="f-ce0f0e119d3c-run_workspace_socket"></a>
### `run_workspace_socket`

A socket with no document: the language channel and the debug channel,
and nothing else — no room, no edits. A plain file's pane asks its
language questions and runs its debugger over this one connection.

<storycode:copy id="f-ce0f0e119d3c-run_workspace_socket">
/// A socket with no document: the language channel and the debug channel,
/// and nothing else — no room, no edits. A plain file's pane asks its
/// language questions and runs its debugger over this one connection.
async fn run_workspace_socket(state: LocalState, socket: WebSocket) -> anyhow::Result<()> {
    let _ordinary = crate::engine::private_policy::ordinary();
    if crate::engine::private_policy::active().unwrap_or(true) {
        return Ok(());
    }
    let client_id = NEXT_CLIENT_ID.fetch_add(1, Ordering::Relaxed);
    let (tx, mut rx) = mpsc::unbounded_channel::<Vec<u8>>();
    let (mut sink, mut stream) = socket.split();
    let writer = tokio::spawn(async move {
        while let Some(frame) = rx.recv().await {
            if sink.send(WsMessage::Binary(frame.into())).await.is_err() {
                break;
            }
        }
    });
    state.rooms.attach_runs(client_id, tx.clone());
    let mut subscribed = false;
    let mut debuggers: Option<std::sync::Arc<crate::debug_sessions::Registry>> = None;
    loop {
        let msg = tokio::select! {
            msg=stream.next()=>match msg {Some(msg)=>msg,None=>break},
            _=tokio::time::sleep(std::time::Duration::from_millis(100))=>{
                if crate::engine::private_policy::active().unwrap_or(true) {break;}
                continue;
            }
        };
        if crate::engine::private_policy::active().unwrap_or(true) {
            break;
        }
        let data = match msg {
            Ok(WsMessage::Binary(b)) => b.to_vec(),
            Ok(WsMessage::Text(t)) => t.as_bytes().to_vec(),
            Ok(WsMessage::Close(_)) | Err(_) => break,
            Ok(_) => continue,
        };
        match data.first() {
            Some(&CHANNEL_LSP) => forward_lsp(
                &state,
                client_id,
                &tx,
                &mut subscribed,
                &data[1..],
                WORKSPACE_ROOM,
            ),
            Some(&CHANNEL_DEBUG) => {
                forward_debug(&state, &tx, &mut debuggers, &data, WORKSPACE_ROOM)
            }
            _ => continue,
        }
    }
    state.rooms.detach_runs(client_id);
    if subscribed {
        state.lsp.unsubscribe(client_id);
    }
    writer.abort();
    // The window is gone, so its debuggers go with it — a running program
    // must not outlive the tab that started it.
    if let Some(debuggers) = debuggers {
        debuggers.stop_all().await;
    }
    Ok(())
}

</storycode:copy>
<a id="f-ce0f0e119d3c-forward_lsp"></a>
### `forward_lsp`

One `0x02` frame from `client_id`, into the shared session — subscribing
on the first one, so a window that never asks a language question never
starts a language server.

<storycode:copy id="f-ce0f0e119d3c-forward_lsp">
/// One `0x02` frame from `client_id`, into the shared session — subscribing
/// on the first one, so a window that never asks a language question never
/// starts a language server.
fn forward_lsp(
    state: &LocalState,
    client_id: u64,
    tx: &mpsc::UnboundedSender<Vec<u8>>,
    subscribed: &mut bool,
    payload: &[u8],
    key: &str,
) {
    if !*subscribed {
        match state.lsp.subscribe(client_id, tx.clone()) {
            Ok(()) => *subscribed = true,
            Err(e) => {
                // The editor degrades without the bridge, so a failure here
                // ends the language channel, never the session that carries
                // the user's edits.
                log::warn!("no language server session for {key}: {e:#}");
                return;
            }
        }
    }
    match serde_json::from_slice(payload) {
        Ok(message) => {
            if let Err(e) = state.lsp.send(client_id, message) {
                log::debug!("language server session ended on {key}: {e:#}");
            }
        }
        Err(e) => log::debug!("unparseable lsp frame on {key}: {e}"),
    }
}

</storycode:copy>
<a id="f-ce0f0e119d3c-forward_debug"></a>
### `forward_debug`

One `0x03` frame into this connection's debuggers, starting the registry
on the first one.
One registry per connection: a debug session belongs to the window that
started it, and every one of them ends when that window goes away. The
document socket and the workspace socket share this, because a plain
file's pane debugs over the workspace socket exactly as it asks language
questions over it.

<storycode:copy id="f-ce0f0e119d3c-forward_debug">
/// One `0x03` frame into this connection's debuggers, starting the registry
/// on the first one.
///
/// One registry per connection: a debug session belongs to the window that
/// started it, and every one of them ends when that window goes away. The
/// document socket and the workspace socket share this, because a plain
/// file's pane debugs over the workspace socket exactly as it asks language
/// questions over it.
fn forward_debug(
    state: &LocalState,
    tx: &mpsc::UnboundedSender<Vec<u8>>,
    debuggers: &mut Option<std::sync::Arc<crate::debug_sessions::Registry>>,
    data: &[u8],
    key: &str,
) {
    let registry = debuggers.get_or_insert_with(|| {
        std::sync::Arc::new(crate::debug_sessions::Registry::with_projects(
            state.lsp.projects(),
            state.index.root().to_path_buf(),
        ).with_terminals(state.terminals.clone()))
    });
    match super::debug_bridge::request_of(data) {
        Ok(request) => {
            // Spawned rather than awaited: a `continue` can take as long as
            // the program does, and blocking here would freeze this window's
            // editing with it.
            let registry = registry.clone();
            let root = state.index.root().to_path_buf();
            let tx = tx.clone();
            tokio::spawn(async move {
                let _ordinary = crate::engine::private_policy::ordinary();
                if crate::engine::private_policy::active().unwrap_or(true) {
                    return;
                }
                super::debug_bridge::dispatch(&registry, &root, request, &tx).await;
            });
        }
        Err(e) => log::debug!("unparseable debug frame on {key}: {e}"),
    }
}

</storycode:copy>
<a id="f-ce0f0e119d3c-run_socket"></a>
### `run_socket`

<storycode:copy id="f-ce0f0e119d3c-run_socket">
async fn run_socket(state: LocalState, key: String, socket: WebSocket) -> anyhow::Result<()> {
    let _ordinary = crate::engine::private_policy::ordinary();
    if crate::engine::private_policy::active().unwrap_or(true) {
        return Ok(());
    }
    let room = state.rooms.get_or_create(&key).await?;
    let client_id = NEXT_CLIENT_ID.fetch_add(1, Ordering::Relaxed);
    let (tx, mut rx) = mpsc::unbounded_channel::<Vec<u8>>();
    room.attach(client_id, tx.clone());

    let (mut sink, mut stream) = socket.split();
    let writer = tokio::spawn(async move {
        while let Some(frame) = rx.recv().await {
            if sink.send(WsMessage::Binary(frame.into())).await.is_err() {
                break;
            }
        }
    });

    room.handshake(&tx).await;

    // Subscribed on demand to the workspace's shared language session, and
    // unsubscribed with the connection — which closes what this window was
    // the last to hold open, and nothing else.
    let mut lsp_subscribed = false;
    // The same rule for debuggers, and it matters more: a debug session holds
    // a running program and a scratch directory, so one that outlived the
    // window would leak both.
    let mut debuggers: Option<std::sync::Arc<crate::debug_sessions::Registry>> = None;

    loop {
        let msg = tokio::select! {
            msg=stream.next()=>match msg {Some(msg)=>msg,None=>break},
            _=tokio::time::sleep(std::time::Duration::from_millis(100))=>{
                if crate::engine::private_policy::active().unwrap_or(true) {break;}
                continue;
            }
        };
        if crate::engine::private_policy::active().unwrap_or(true) {
            break;
        }
        let data = match msg {
            Ok(WsMessage::Binary(b)) => b.to_vec(),
            Ok(WsMessage::Text(t)) => t.as_bytes().to_vec(),
            Ok(WsMessage::Close(_)) | Err(_) => break,
            Ok(_) => continue,
        };
        if data.is_empty() {
            continue;
        }
        match data[0] {
            CHANNEL_YJS => {
                // A read-only link still reads: the same channel carries the
                // client's request for the document. The room drops only the
                // messages that would change it.
                if let Err(e) = state
                    .rooms
                    .handle_yjs_payload(&room, client_id, &tx, &data[1..], true)
                    .await
                {
                    log::debug!("yjs message error on {key}: {e:#}");
                    break;
                }
            }
            CHANNEL_LSP => {
                forward_lsp(
                    &state,
                    client_id,
                    &tx,
                    &mut lsp_subscribed,
                    &data[1..],
                    &key,
                );
            }
            CHANNEL_DEBUG => forward_debug(&state, &tx, &mut debuggers, &data, &key),
            // Server → client only.
            CHANNEL_RUN => {}
            _ => {}
        }
    }

    room.detach(client_id);
    if lsp_subscribed {
        state.lsp.unsubscribe(client_id);
    }
    writer.abort();
    // The window is gone, so its debuggers go with it. Each holds a running
    // program and a scratch directory; leaking either would mean a process
    // still executing somebody's code after they closed the tab.
    if let Some(debuggers) = debuggers {
        debuggers.stop_all().await;
    }
    // Flush before the room can be dropped: an edit that never reached the
    // file is an edit the collaborator watched happen and then lost.
    state.rooms.persist_now(&room).await;
    state.rooms.drop_if_empty(&key).await;
    Ok(())
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/socket.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/socket.rs"><storycode:paste select="#f-ce0f0e119d3c-NEXT_CLIENT_ID"/><storycode:paste select="#f-ce0f0e119d3c-WsParams"/><storycode:paste select="#f-ce0f0e119d3c-ws_handler"/><storycode:paste select="#f-ce0f0e119d3c-WORKSPACE_ROOM"/><storycode:paste select="#f-ce0f0e119d3c-run_workspace_socket"/><storycode:paste select="#f-ce0f0e119d3c-forward_lsp"/><storycode:paste select="#f-ce0f0e119d3c-forward_debug"/><storycode:paste select="#f-ce0f0e119d3c-run_socket"/></storycode:file>

</storycode:doc>
