<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/engine/proxy.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-b24aba9d1334"></a>
## `crates/hickory-cli/src/engine/proxy.rs`

Related contracts: [Explicit UI action dispatch checks scope, state, policy and retries](../../../../../guarantees/agent/ui-action-dispatch/contract.md), [Keep a prediction separate from the answer it is tested against](../../../../../guarantees/verification/predictions-precede-managed-observation/contract.md).

<a id="f-b24aba9d1334-Proxy"></a>
### `Proxy`

Each desktop serves its UI and proxies engine requests on one origin.
Only native shell actions live here; no documents or watchers are created.

<storycode:copy id="f-b24aba9d1334-Proxy">
//! Each desktop serves its UI and proxies engine requests on one origin.
//! Only native shell actions live here; no documents or watchers are created.
use super::Connection;
use crate::serve::{GUARDED_SOURCE_SAVE_BODY_LIMIT, OpenWhere, Shell, WindowOperation, WindowStatus};
use anyhow::{Result, bail};
use axum::{
    Json, Router,
    body::{Body, to_bytes},
    extract::{
        Request, State,
        ws::{Message, WebSocketUpgrade},
    },
    http::StatusCode,
    response::{IntoResponse, Response},
};
use futures::{SinkExt, StreamExt};
use serde_json::{Value, json};
use std::{
    path::{Path, PathBuf},
    sync::{Arc, atomic::{AtomicBool, Ordering}},
};

#[derive(Clone)]
struct Proxy {
    connection: Connection,
    shell: Option<Arc<Shell>>,
    token: String,
    ui_origin: Option<String>,
}

</storycode:copy>
<a id="f-b24aba9d1334-client_router"></a>
### `client_router`

<storycode:copy id="f-b24aba9d1334-client_router">
pub fn client_router(
    connection: Connection,
    shell: Option<Shell>,
    token: String,
    ui_origin: Option<String>,
) -> Router {
    Router::new()
        .route("/api", axum::routing::any(forward))
        .route("/api/{*path}", axum::routing::any(forward))
        .route("/__shell/{action}", axum::routing::post(callback))
        .with_state(Proxy {
            connection,
            shell: shell.map(Arc::new),
            token,
            ui_origin,
        })
}

</storycode:copy>
<a id="f-b24aba9d1334-callback"></a>
### `callback`

<storycode:copy id="f-b24aba9d1334-callback">
async fn callback(State(proxy): State<Proxy>, req: Request) -> Response {
    if req
        .headers()
        .get("authorization")
        .and_then(|v| v.to_str().ok())
        != Some(format!("Bearer {}", proxy.token).as_str())
    {
        return StatusCode::UNAUTHORIZED.into_response();
    }
    let Some(shell) = proxy.shell else {
        return StatusCode::NOT_IMPLEMENTED.into_response();
    };
    let action = req
        .uri()
        .path()
        .rsplit('/')
        .next()
        .unwrap_or_default()
        .to_string();
    let body = match to_bytes(req.into_body(), 1024 * 1024).await {
        Ok(body) => body,
        Err(_) => return StatusCode::PAYLOAD_TOO_LARGE.into_response(),
    };
    let value: Value = match serde_json::from_slice(&body) {
        Ok(v) => v,
        Err(_) => return StatusCode::BAD_REQUEST.into_response(),
    };
    let result = tokio::task::spawn_blocking(move || -> Result<Value> {
        let path = PathBuf::from(value["path"].as_str().unwrap_or_default());
        match action.as_str() {
            "pick" => Ok(json!({"path": (shell.pick_folder)(&path)?})),
            "save" => Ok(json!({"path": (shell.save_file)(&path, value["name"].as_str().unwrap_or_default())?})),
            "open" => { (shell.open_folder)(&path, serde_json::from_value(value["where"].clone())?)?; Ok(json!({})) }
            "close" => { (shell.close_window)()?; Ok(json!({})) }
            "window" => Ok(serde_json::to_value((shell.window)(serde_json::from_value(value["operation"].clone())?)?)?),
            _ => bail!("unknown native window action"),
        }
    }).await;
    match result {
        Ok(Ok(value)) => Json(value).into_response(),
        other => (
            StatusCode::UNPROCESSABLE_ENTITY,
            Json(json!({"error":format!("{other:?}")})),
        )
            .into_response(),
    }
}

</storycode:copy>
<a id="f-b24aba9d1334-forward"></a>
### `forward`

Guarded document saves carry the edited source and two captured baselines.
The workspace proxy streams that route under the same size limit as the
engine instead of buffering another copy of the envelope. A disconnected or
oversized upload leaves engine-side authorization and exact retry checks in
charge of any later attempt.

<storycode:copy id="f-b24aba9d1334-forward">
async fn forward(State(proxy): State<Proxy>, req: Request) -> Response {
    // A website cannot ask a local window to edit files or run a command.
    if let Some(origin) = req.headers().get("origin").and_then(|v| v.to_str().ok()) {
        let own = format!(
            "http://{}",
            req.headers()
                .get("host")
                .and_then(|v| v.to_str().ok())
                .unwrap_or_default()
        );
        if origin != own && proxy.ui_origin.as_deref() != Some(origin) {
            return StatusCode::FORBIDDEN.into_response();
        }
    }
    if req.method() == axum::http::Method::POST && req.uri().path() == "/api/window/cancel-quit" {
        let body = match to_bytes(req.into_body(), 4096).await {
            Ok(body) => body,
            Err(_) => return StatusCode::PAYLOAD_TOO_LARGE.into_response(),
        };
        if serde_json::from_slice::<Value>(&body).ok() != Some(json!({})) {
            return StatusCode::BAD_REQUEST.into_response();
        }
        let Some(shell) = proxy.shell else { return StatusCode::NOT_IMPLEMENTED.into_response(); };
        (shell.cancel_quit)();
        return Json(json!({"ok":true})).into_response();
    }
    if req.method() == axum::http::Method::POST && matches!(req.uri().path(), "/api/window/open-file" | "/api/window/open-folder") {
        if proxy.connection.attach.prediction.is_some() {
            return (StatusCode::FORBIDDEN, Json(json!({"error":"End private prediction and open an ordinary window before choosing another file or folder."}))).into_response();
        }
        match super::private_prediction_active().await {
            Ok(false) => {},
            _ => return (StatusCode::FORBIDDEN, Json(json!({"error":"File pickers are unavailable during private prediction. End the private session before opening another location."}))).into_response(),
        }
    }
    let local_window = match (req.method().as_str(), req.uri().path()) {
        ("GET", "/api/window/status") => Some(Some(WindowOperation::Inspect)),
        ("POST", "/api/window/minimize") => Some(Some(WindowOperation::Minimize)),
        ("POST", "/api/window/restore") => Some(Some(WindowOperation::Restore)),
        ("POST", "/api/window/open-file") => Some(Some(WindowOperation::OpenFile)),
        ("POST", "/api/window/open-folder") => Some(Some(WindowOperation::OpenFolder)),
        ("POST", "/api/window/close") if proxy.connection.private_ended() => Some(None),
        _ => None,
    };
    if let Some(operation) = local_window {
        if req.method() == axum::http::Method::POST {
            let bytes = match to_bytes(req.into_body(), 4096).await {
                Ok(bytes) => bytes,
                Err(_) => return StatusCode::PAYLOAD_TOO_LARGE.into_response(),
            };
            if serde_json::from_slice::<Value>(&bytes).ok() != Some(json!({})) {
                return StatusCode::BAD_REQUEST.into_response();
            }
        }
        let Some(shell) = proxy.shell else {
            return (
                StatusCode::NOT_IMPLEMENTED,
                Json(json!({"error":"This client has no native window host"})),
            )
                .into_response();
        };
        // Host-only window state is not a project route. After successful End,
        // closing must survive expiry/loss of the retired project router.
        return match tokio::task::spawn_blocking(move || -> Result<Value> {
            if let Some(operation) = operation { Ok(serde_json::to_value((shell.window)(operation)?)?) }
            else { (shell.close_window)()?; Ok(json!({"ok":true})) }
        }).await {
            Ok(Ok(value)) => Json(value).into_response(),
            _ => (StatusCode::UNPROCESSABLE_ENTITY, Json(json!({"error":"Native window request failed; an effect may already have occurred. Inspect its current state before retrying"}))).into_response(),
        };
    }
    if req.uri().path() == "/api/prediction/end" && req.method() == axum::http::Method::POST {
        let body = match to_bytes(req.into_body(), 4096).await {
            Ok(bytes) => bytes,
            Err(_) => return StatusCode::PAYLOAD_TOO_LARGE.into_response(),
        };
        if serde_json::from_slice::<Value>(&body).ok() != Some(json!({})) {
            return StatusCode::BAD_REQUEST.into_response();
        }
        return match proxy.connection.end_private().await {
            Ok(value) => Json(value).into_response(),
            Err(error) => (
                StatusCode::UNPROCESSABLE_ENTITY,
                Json(json!({"error":error.to_string()})),
            )
                .into_response(),
        };
    }
    let path = req.uri().to_string();
    if req.headers().contains_key("upgrade") {
        let (mut parts, body) = req.into_parts();
        return match WebSocketUpgrade::from_request_parts(&mut parts, &()).await {
            Ok(upgrade) => {
                let connection = proxy.connection;
                upgrade
                    .on_upgrade(move |socket| bridge(connection, path, socket))
                    .into_response()
            }
            Err(error) => {
                let _ = body;
                error.into_response()
            }
        };
    }
    let request_path = req.uri().path();
    let guarded_source = req.method() == axum::http::Method::PUT
        && (request_path == "/api/source-history/file"
            || request_path.strip_prefix("/api/source-history/docs/")
                .is_some_and(|id| !id.is_empty() && !id.contains('/')));
    let (parts, body) = req.into_parts();
    let oversized = Arc::new(AtomicBool::new(false));
    let body = if guarded_source {
        if parts.headers.get("content-length").and_then(|value| value.to_str().ok())
            .and_then(|value| value.parse::<u64>().ok())
            .is_some_and(|length| length > GUARDED_SOURCE_SAVE_BODY_LIMIT as u64)
        {
            return StatusCode::PAYLOAD_TOO_LARGE.into_response();
        }
        let mut remaining = GUARDED_SOURCE_SAVE_BODY_LIMIT;
        let overflow = oversized.clone();
        reqwest::Body::wrap_stream(body.into_data_stream().map(move |chunk| {
            let chunk = chunk?;
            let Some(next) = remaining.checked_sub(chunk.len()) else {
                overflow.store(true, Ordering::Relaxed);
                return Err(axum::Error::new(std::io::Error::other("Guarded source save exceeds its upload limit.")));
            };
            remaining = next;
            Ok(chunk)
        }))
    } else {
        match to_bytes(body, 64 * 1024 * 1024).await {
            Ok(body) => reqwest::Body::from(body),
            Err(_) => return StatusCode::PAYLOAD_TOO_LARGE.into_response(),
        }
    };
    let (url, token) = proxy.connection.api_url(&path).await;
    let mut headers = parts.headers;
    for name in ["host", "authorization", "connection", "transfer-encoding"] {
        headers.remove(name);
    }
    let response = proxy
        .connection
        .http
        .request(parts.method, url)
        .headers(headers)
        .bearer_auth(token)
        .body(body)
        .send()
        .await;
    match response {
        Ok(response) => {
            let status = response.status();
            let headers = response.headers().clone();
            let mut result = Response::new(Body::from_stream(response.bytes_stream()));
            *result.status_mut() = status;
            *result.headers_mut() = headers;
            result.headers_mut().remove("transfer-encoding");
            result
        }
        Err(_) if oversized.load(Ordering::Relaxed) => StatusCode::PAYLOAD_TOO_LARGE.into_response(),
        Err(_) => {
            // Never replay a mutation after a lost response: it might already
            // have committed. The heartbeat restores subsequent requests.
            let _ = proxy.connection.reconnect().await;
            (StatusCode::SERVICE_UNAVAILABLE, Json(json!({"error":"The local engine disconnected. Your buffer is still here; reconnect before saving or running again."}))).into_response()
        }
    }
}

</storycode:copy>
<a id="f-b24aba9d1334-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-b24aba9d1334-use_declaration">
use axum::extract::FromRequestParts;
</storycode:copy>
<a id="f-b24aba9d1334-bridge"></a>
### `bridge`

<storycode:copy id="f-b24aba9d1334-bridge">
async fn bridge(connection: Connection, path: String, socket: axum::extract::ws::WebSocket) {
    use tokio_tungstenite::tungstenite::{Message as Peer, client::IntoClientRequest};
    let (url, token) = connection.api_url(&path).await;
    let Ok(mut request) = url.replacen("http:", "ws:", 1).into_client_request() else {
        return;
    };
    request
        .headers_mut()
        .insert("authorization", format!("Bearer {token}").parse().unwrap());
    let Ok((upstream, _)) = tokio_tungstenite::connect_async(request).await else {
        return;
    };
    let (mut browser_out, mut browser_in) = socket.split();
    let (mut engine_out, mut engine_in) = upstream.split();
    let to_engine = async {
        while let Some(Ok(message)) = browser_in.next().await {
            let message = match message {
                Message::Binary(b) => Peer::Binary(b.to_vec()),
                Message::Text(t) => Peer::Text(t.to_string()),
                Message::Ping(b) => Peer::Ping(b.to_vec()),
                Message::Pong(b) => Peer::Pong(b.to_vec()),
                Message::Close(_) => break,
            };
            if engine_out.send(message).await.is_err() {
                break;
            }
        }
        let _ = engine_out.close().await;
    };
    let to_browser = async {
        while let Some(Ok(message)) = engine_in.next().await {
            let message = match message {
                Peer::Binary(b) => Message::Binary(b.into()),
                Peer::Text(t) => Message::Text(t.into()),
                Peer::Ping(b) => Message::Ping(b.into()),
                Peer::Pong(b) => Message::Pong(b.into()),
                Peer::Close(_) => break,
                _ => continue,
            };
            if browser_out.send(message).await.is_err() {
                break;
            }
        }
        let _ = browser_out.close().await;
    };
    tokio::select! { _ = to_engine => {}, _ = to_browser => {} }
}

</storycode:copy>
<a id="f-b24aba9d1334-remote_shell"></a>
### `remote_shell`

<storycode:copy id="f-b24aba9d1334-remote_shell">
pub(super) fn remote_shell(url: String, token: String) -> Shell {
    let call = Arc::new(move |action: &str, value: Value| -> Result<Value> {
        let url = format!("{url}/__shell/{action}");
        let token = token.clone();
        // Shell's facade is synchronous; callbacks must not block a runtime
        // worker that is needed to service the native dialog's HTTP request.
        std::thread::spawn(move || {
            let runtime = tokio::runtime::Builder::new_current_thread()
                .enable_all()
                .build()?;
            runtime.block_on(async {
                let response = reqwest::Client::builder()
                    .no_proxy()
                    .build()?
                    .post(url)
                    .bearer_auth(token)
                    .json(&value)
                    .send()
                    .await?;
                if !response.status().is_success() {
                    bail!(
                        "the requesting window could not complete its native action: {}",
                        response.text().await?
                    );
                }
                Ok(response.json().await?)
            })
        })
        .join()
        .map_err(|_| anyhow::anyhow!("native window callback stopped"))?
    });
    let pick = call.clone();
    let save = call.clone();
    let open = call.clone();
    let window = call.clone();
    Shell {
        window: Arc::new(move |operation| {
            let value = window("window", json!({"operation":operation}))?;
            Ok(serde_json::from_value::<WindowStatus>(value)?)
        }),
        pick_folder: Arc::new(move |path: &Path| {
            let v = pick("pick", json!({"path":path}))?;
            Ok(v["path"].as_str().map(PathBuf::from))
        }),
        save_file: Arc::new(move |path: &Path, name: &str| {
            let v = save("save", json!({"path":path,"name":name}))?;
            Ok(v["path"].as_str().map(PathBuf::from))
        }),
        open_folder: Arc::new(move |path: &Path, where_: OpenWhere| {
            open("open", json!({"path":path,"where":where_}))?;
            Ok(())
        }),
        close_window: Arc::new(move || {
            call("close", json!({}))?;
            Ok(())
        }),
        cancel_quit: Arc::new(|| {}),
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/engine/proxy.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/engine/proxy.rs"><storycode:paste select="#f-b24aba9d1334-Proxy"/><storycode:paste select="#f-b24aba9d1334-client_router"/><storycode:paste select="#f-b24aba9d1334-callback"/><storycode:paste select="#f-b24aba9d1334-forward"/><storycode:paste select="#f-b24aba9d1334-use_declaration"/><storycode:paste select="#f-b24aba9d1334-bridge"/><storycode:paste select="#f-b24aba9d1334-remote_shell"/></storycode:file>

</storycode:doc>
