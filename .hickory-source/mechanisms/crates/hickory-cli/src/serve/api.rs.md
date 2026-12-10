<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/api.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-e71b04ae5298"></a>
## `crates/hickory-cli/src/serve/api.rs`

Related contracts: [Read the retained branch of an agent conversation](../../../../../guarantees/agent/a-session-is-the-conversation/contract.md), [Trace conversation passages without confusing context with support](../../../../../guarantees/agent/an-answer-in-the-agent-pane-has-ribbons/contract.md), [Context Provenance Is Derived From The Session, Never From The Model](../../../../../guarantees/agent/context-provenance-is-derived-from-the-session/contract.md), [A Provider Key Entered in Settings Stays on This Machine](../../../../../guarantees/agent/keys-are-stored-locally-and-never-leave/contract.md), [A Tree Row Hands Its File To The Rest Of The Machine](../../../../../guarantees/authoring/a-tree-row-opens-in-the-platform/contract.md), [An Output Is Named From The Open Folder](../../../../../guarantees/authoring/an-output-is-named-from-the-open-folder/contract.md), [Keep divergent output until an explicit decision names the write](../../../../../guarantees/authoring/an-output-that-cannot-be-carried-back-is-held/contract.md), [New Document Creates Another Unnamed Buffer](../../../../../guarantees/authoring/new-document-is-an-act/contract.md), [Every Shortcut Is A Setting](../../../../../guarantees/editor-intelligence/every-shortcut-is-a-setting/contract.md), [Save Can Format First, With The File's Own Formatter](../../../../../guarantees/editor-intelligence/save-can-format-first/contract.md), [A viewer snapshot keeps recorded results historical](../../../../../guarantees/embedding/a-viewer-snapshot-keeps-recorded-results-historical/contract.md), [Carry a generated-text edit back to its local source](../../../../../guarantees/execution/output-lineage-round-trips-byte-for-byte/contract.md), [An Action Is Asked Of The Element, And Carried Out By The Host](../../../../../guarantees/language/an-action-is-asked-of-the-element/contract.md), [Authorship display accepts non-Git providers](../../../../../guarantees/lineage/authorship-display-accepts-non-git-providers/contract.md), [The Blame Column Is Optional And Honest](../../../../../guarantees/lineage/the-blame-column-is-optional-and-honest/contract.md), [Find And Replace Is Exhaustive, And Refuses What It Would Undo](../../../../../guarantees/search/find-and-replace-is-exhaustive/contract.md), [Search Works Offline; Only An Explicit Install Touches The Network](../../../../../guarantees/search/search-is-offline-by-default/contract.md).

<a id="f-e71b04ae5298-actions"></a>
### `actions`

The REST subset the document view needs, answered from files.
Every handler here has a hosted counterpart in `apps/server/src/routes/`.
They agree on the wire shape — the same React client talks to both, and
`docs/specs/freeform/api.md` is the contract — but not on where the answer
comes from: there is no database, no run history, and no account. A weave
is computed from the file in front of us, which makes the local answers
*fresher* than the hosted ones (which serve the last successful run).
What is deliberately absent: billing and analytics. The agent is real —
see [`super::agent`] — the same confined Python agent `hick agent` runs, wired to the
chat dock.

<storycode:copy id="f-e71b04ae5298-actions">
//! The REST subset the document view needs, answered from files.
//!
//! Every handler here has a hosted counterpart in `apps/server/src/routes/`.
//! They agree on the wire shape — the same React client talks to both, and
//! `docs/specs/freeform/api.md` is the contract — but not on where the answer
//! comes from: there is no database, no run history, and no account. A weave
//! is computed from the file in front of us, which makes the local answers
//! *fresher* than the hosted ones (which serve the last successful run).
//!
//! What is deliberately absent: billing and analytics. The agent is real —
//! see [`super::agent`] — the same confined Python agent `hick agent` runs, wired to the
//! chat dock.

mod actions;
</storycode:copy>
<a id="f-e71b04ae5298-create_new"></a>
### `create_new`

<storycode:copy id="f-e71b04ae5298-create_new">
mod create_new;
</storycode:copy>
<a id="f-e71b04ae5298-snapshot"></a>
### `snapshot`

<storycode:copy id="f-e71b04ae5298-snapshot">
mod snapshot;
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration">
pub use snapshot::snapshot_doc;
</storycode:copy>
<a id="f-e71b04ae5298-file_language"></a>
### `file_language`

<storycode:copy id="f-e71b04ae5298-file_language">
pub(super) mod file_language;
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-2"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-2">
pub(super) use file_language::language_of;

</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-3"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-3">
use std::collections::HashMap;
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-4"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-4">
use std::sync::Arc;

</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-5"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-5">
use axum::Json;
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-6"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-6">
use axum::extract::{Path, Query, State};
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-7"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-7">
use axum::http::StatusCode;
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-8"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-8">
use axum::response::{IntoResponse, Response};
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-9"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-9">
use hick_plugins::ProjectBuildOperation;
use serde::Deserialize;
</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-10"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-10">
use serde_json::{Value, json};

</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-11"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-11">
use super::{LocalState, RunRecord};

</storycode:copy>
<a id="f-e71b04ae5298-ApiError"></a>
### `ApiError`

Errors
The error body shape the web client parses (`{"error": "…"}`).
Debug so a `Result<_, ApiError>` can be unwrapped in tests.

<storycode:copy id="f-e71b04ae5298-ApiError">
// ---------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------

/// The error body shape the web client parses (`{"error": "…"}`).
/// Debug so a `Result<_, ApiError>` can be unwrapped in tests.
#[derive(Debug)]
pub struct ApiError(StatusCode, String, Option<Value>);

</storycode:copy>
<a id="f-e71b04ae5298-impl-ApiError"></a>
### `impl-ApiError`

<storycode:copy id="f-e71b04ae5298-impl-ApiError">
impl ApiError {
    pub fn not_found(msg: impl Into<String>) -> Self {
        Self(StatusCode::NOT_FOUND, msg.into(), None)
    }
    pub fn bad_request(msg: impl Into<String>) -> Self {
        Self(StatusCode::BAD_REQUEST, msg.into(), None)
    }
    /// The message, for a caller that has to fold it into another error.
    pub fn detail(&self) -> &str {
        &self.1
    }
    pub fn unprocessable(msg: impl Into<String>) -> Self {
        Self(StatusCode::UNPROCESSABLE_ENTITY, msg.into(), None)
    }
    pub fn forbidden(msg: impl Into<String>) -> Self {
        Self(StatusCode::FORBIDDEN, msg.into(), None)
    }
    pub fn conflict(msg: impl Into<String>) -> Self {
        Self(StatusCode::CONFLICT, msg.into(), None)
    }
    pub fn unavailable(msg: impl Into<String>) -> Self {
        Self(StatusCode::SERVICE_UNAVAILABLE, msg.into(), None)
    }
    pub fn internal(msg: impl Into<String>) -> Self {
        Self(StatusCode::INTERNAL_SERVER_ERROR, msg.into(), None)
    }
    /// The human-readable half, for a test that wants to assert an error
    /// SAYS the thing rather than merely has a status.
    pub fn message(&self) -> &str {
        &self.1
    }
    pub fn with_detail(mut self, detail: Value) -> Self {
        self.2 = Some(detail);
        self
    }
}

</storycode:copy>
<a id="f-e71b04ae5298-impl-IntoResponse-for-ApiError"></a>
### `impl-IntoResponse for ApiError`

<storycode:copy id="f-e71b04ae5298-impl-IntoResponse-for-ApiError">
impl IntoResponse for ApiError {
    fn into_response(self) -> Response {
        let mut body = json!({ "error": self.1 });
        if let Some(Value::Object(extra)) = self.2
            && let Some(obj) = body.as_object_mut()
        {
            obj.extend(extra);
        }
        (self.0, Json(body)).into_response()
    }
}

</storycode:copy>
<a id="f-e71b04ae5298-impl-From-anyhow-Error-for-ApiError"></a>
### `impl-From<anyhow::Error> for ApiError`

<storycode:copy id="f-e71b04ae5298-impl-From-anyhow-Error-for-ApiError">
impl From<anyhow::Error> for ApiError {
    fn from(e: anyhow::Error) -> Self {
        ApiError::internal(format!("{e:#}"))
    }
}

</storycode:copy>
<a id="f-e71b04ae5298-ApiResult"></a>
### `ApiResult`

<storycode:copy id="f-e71b04ae5298-ApiResult">
pub type ApiResult<T> = Result<T, ApiError>;

</storycode:copy>
<a id="f-e71b04ae5298-projects"></a>
### `projects`

Identity and project shape
`GET /api/projects` — the served directory, as one project.

<storycode:copy id="f-e71b04ae5298-projects">
// ---------------------------------------------------------------------------
// Identity and project shape
// ---------------------------------------------------------------------------

/// `GET /api/projects` — the served directory, as one project.
pub async fn projects(State(state): State<LocalState>) -> Json<Value> {
    Json(json!([project_of(&state)]))
}

</storycode:copy>
<a id="f-e71b04ae5298-project_of"></a>
### `project_of`

<storycode:copy id="f-e71b04ae5298-project_of">
fn project_of(state: &LocalState) -> Value {
    let name = state
        .index
        .root()
        .file_name()
        .map(|n| n.to_string_lossy().to_string())
        .unwrap_or_else(|| "hick".to_string());
    json!({
        "id": "local",
        "name": name,
        "visibility": "private",
        "created_at": "1970-01-01T00:00:00Z",
    })
}

</storycode:copy>
<a id="f-e71b04ae5298-project_docs"></a>
### `project_docs`

`GET /api/projects/:id/docs` — every `.md` file under the root.

<storycode:copy id="f-e71b04ae5298-project_docs">
/// `GET /api/projects/:id/docs` — every `.md` file under the root.
pub async fn project_docs(State(state): State<LocalState>) -> Json<Value> {
    let docs: Vec<Value> = state
        .index
        .entries()
        .into_iter()
        .map(|(id, path)| {
            json!({
                "id": id,
                "path": path,
                "updated_at": modified_at(&state, &id),
            })
        })
        .collect();
    Json(json!(docs))
}

</storycode:copy>
<a id="f-e71b04ae5298-new_doc_target"></a>
### `new_doc_target`

Where a new document would go, refusing the paths that are not a place to
put one.
Shared by [`create_doc`] and the New Project route
([`super::scaffold::create`]): the rules about what a document's path may
be belong to the folder, not to whichever button was pressed, and two
copies of them would drift the moment one grew a rule.

<storycode:copy id="f-e71b04ae5298-new_doc_target">
/// Where a new document would go, refusing the paths that are not a place to
/// put one.
///
/// Shared by [`create_doc`] and the New Project route
/// ([`super::scaffold::create`]): the rules about what a document's path may
/// be belong to the folder, not to whichever button was pressed, and two
/// copies of them would drift the moment one grew a rule.
pub(crate) fn new_doc_target(
    state: &LocalState,
    path: &str,
) -> ApiResult<(String, std::path::PathBuf)> {
    let rel = path.trim().trim_start_matches(['/', '\\']).to_string();
    if rel.is_empty() || rel.contains("..") {
        return Err(ApiError::bad_request(
            "a document's path must be inside this folder, and cannot be empty",
        ));
    }
    if !rel.ends_with(".md") {
        return Err(ApiError::bad_request(
            "a document's path must end in `.md` — Markdown is the document rather \
             than one of the files it generates",
        ));
    }

    let absolute = state.index.root().join(&rel);
    if absolute.exists() {
        return Err(ApiError::unprocessable(format!(
            "{rel} already exists. Open it, or choose another name."
        )));
    }
    if let Some(parent) = absolute.parent() {
        std::fs::create_dir_all(parent).map_err(|e| {
            ApiError::internal(format!("could not create {}: {e}", parent.display()))
        })?;
    }
    Ok((rel, absolute))
}

</storycode:copy>
<a id="f-e71b04ae5298-create_doc"></a>
### `create_doc`

`POST /api/projects/:id/docs` — create a document in the served folder.
The app's "new document" button. A document is a file, so this writes one
and tells the index about it: the scan happens at startup, and a file
nothing knows about is a file nothing can open. Refuses to overwrite,
because "new" is not a way to lose something.

<storycode:copy id="f-e71b04ae5298-create_doc">
/// `POST /api/projects/:id/docs` — create a document in the served folder.
///
/// The app's "new document" button. A document is a file, so this writes one
/// and tells the index about it: the scan happens at startup, and a file
/// nothing knows about is a file nothing can open. Refuses to overwrite,
/// because "new" is not a way to lose something.
pub async fn create_doc(
    State(state): State<LocalState>,
    Json(body): Json<NewDoc>,
) -> ApiResult<(StatusCode, Json<Value>)> {
    state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
    if std::path::Path::new(&body.path).is_absolute() {
        let absolute = std::path::PathBuf::from(&body.path);
        if !absolute
            .extension()
            .is_some_and(|ext| ext.eq_ignore_ascii_case("md"))
        {
            return Err(ApiError::bad_request("a document's path must end in `.md`"));
        }
        let parent = absolute
            .parent()
            .ok_or_else(|| ApiError::bad_request("choose a file inside a folder"))?;
        std::fs::create_dir_all(parent).map_err(|e| {
            ApiError::internal(format!("could not create {}: {e}", parent.display()))
        })?;
        super::source_history::write_observed(state.index.root(),&absolute,&body.source,None,None,||{state.resource_root.check(state.index.root())?;create_new::write_observed(&absolute,&body.source).map_err(|error|error.detail().to_string())}).map_err(ApiError::conflict)?;
        // Naming an unnamed buffer keeps it in this window, including when
        // the Save dialog chooses a file outside the workspace.
        let rel = absolute
            .strip_prefix(state.index.root())
            .ok()
            .map(|p| p.to_string_lossy().replace('\\', "/"))
            .unwrap_or_else(|| absolute.to_string_lossy().into_owned());
        let id = state.index.add(&rel);
        return Ok((
            StatusCode::CREATED,
            Json(json!({
                "id": id, "path": rel, "source": body.source,
                "updated_at": modified_at(&state, &id),
            })),
        ));
    }
    let (rel, absolute) = new_doc_target(&state, &body.path)?;
    super::source_history::write_observed(state.index.root(),&absolute,&body.source,None,None,||{state.resource_root.check(state.index.root())?;create_new::write_observed(&absolute,&body.source).map_err(|error|error.detail().to_string())}).map_err(ApiError::conflict)?;

    let id = state.index.add(&rel);
    Ok((
        StatusCode::CREATED,
        Json(json!({
            "id": id,
            "path": rel,
            "source": body.source,
            "updated_at": modified_at(&state, &id),
        })),
    ))
}


/// Preserve the original no-clobber creator for both document and plain-source
/// history entrypoints; callers still own target, room and workspace admission.
pub(super) fn create_source_observed(path:&std::path::Path,source:&str)->ApiResult<String>{create_new::write_observed(path,source)}
</storycode:copy>
<a id="f-e71b04ae5298-NewDoc"></a>
### `NewDoc`

<storycode:copy id="f-e71b04ae5298-NewDoc">
/// Body of `POST /projects/:id/docs`.
#[derive(serde::Deserialize)]
pub struct NewDoc {
    pub path: String,
    #[serde(default)]
    pub source: String,
}

</storycode:copy>
<a id="f-e71b04ae5298-modified_at"></a>
### `modified_at`

<storycode:copy id="f-e71b04ae5298-modified_at">
fn modified_at(state: &LocalState, id: &str) -> String {
    let stamp = state
        .index
        .absolute(id)
        .and_then(|p| std::fs::metadata(p).ok())
        .and_then(|m| m.modified().ok())
        .and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok())
        .map(|d| d.as_secs())
        .unwrap_or(0);
    // RFC 3339 without pulling in a date library: the client only displays it.
    let days = stamp / 86_400;
    let secs = stamp % 86_400;
    let (y, m, d) = civil_from_days(days as i64);
    format!(
        "{y:04}-{m:02}-{d:02}T{:02}:{:02}:{:02}Z",
        secs / 3600,
        (secs % 3600) / 60,
        secs % 60
    )
}

</storycode:copy>
<a id="f-e71b04ae5298-civil_from_days_public"></a>
### `civil_from_days_public`

Days since the Unix epoch → (year, month, day). Howard Hinnant's
`civil_from_days`, which is exact and needs no table.

<storycode:copy id="f-e71b04ae5298-civil_from_days_public">
/// Days since the Unix epoch → (year, month, day). Howard Hinnant's
/// `civil_from_days`, which is exact and needs no table.
pub fn civil_from_days_public(z: i64) -> (i64, u32, u32) {
    civil_from_days(z)
}

</storycode:copy>
<a id="f-e71b04ae5298-civil_from_days"></a>
### `civil_from_days`

<storycode:copy id="f-e71b04ae5298-civil_from_days">
fn civil_from_days(z: i64) -> (i64, u32, u32) {
    let z = z + 719_468;
    let era = if z >= 0 { z } else { z - 146_096 } / 146_097;
    let doe = (z - era * 146_097) as u64;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365;
    let y = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let m = if mp < 10 { mp + 3 } else { mp - 9 } as u32;
    (if m <= 2 { y + 1 } else { y }, m, d)
}

</storycode:copy>
<a id="f-e71b04ae5298-doc_json"></a>
### `doc_json`

<storycode:copy id="f-e71b04ae5298-doc_json">
// ---------------------------------------------------------------------------
// Documents
// ---------------------------------------------------------------------------

fn doc_json(state: &LocalState, id: &str) -> ApiResult<Value> {
    let path = state
        .index
        .path_of(id)
        .ok_or_else(|| ApiError::not_found(format!("no document {id} under the served directory")))?
        .to_string();
    let full=state.index.absolute(id).ok_or_else(||ApiError::not_found("Source document is unavailable."))?;
    let observed=super::source_history::read_for_api(state,&full,&path).map_err(ApiError::internal)?;
    let source=observed.source;
    Ok(json!({
        "id": id,
        "path": path,
        "source": source,
        "save_guard":observed.save_guard,
        "save_guard_reason":observed.save_guard_reason,
        "updated_at": modified_at(state, id),
    }))
}

</storycode:copy>
<a id="f-e71b04ae5298-get_doc"></a>
### `get_doc`

A native client can request the same observation as a UTF-8 HTTP body. The
response carries the remaining JSON fields in a base64url header, so the
Android transport does not hold a large escaped string and the decoded source
at the same time. Both representations pass through the same disk, ownership
and guard checks. The startup endpoint has no save guard in either form.

<storycode:copy id="f-e71b04ae5298-get_doc">
const SOURCE_MEDIA_TYPE: &str = "application/vnd.hickory.source+utf8";
const SOURCE_METADATA: &str = "x-hickory-source-metadata";

pub(super) fn source_read_response(
    headers: &axum::http::HeaderMap,
    mut fields: Value,
    text_key: &str,
) -> ApiResult<Response> {
    use axum::http::{HeaderValue, header};
    use base64::{Engine as _, engine::general_purpose::URL_SAFE_NO_PAD};

    let raw = headers.get(header::ACCEPT).is_some_and(|value| value == SOURCE_MEDIA_TYPE);
    let mut response = if raw {
        let source = match fields.as_object_mut().and_then(|fields| fields.remove(text_key)) {
            Some(Value::String(source)) => source,
            _ => return Err(ApiError::internal("Source read did not return text.")),
        };
        let metadata = URL_SAFE_NO_PAD.encode(fields.to_string());
        let length = HeaderValue::from(source.len());
        let mut response = source.into_response();
        let headers = response.headers_mut();
        headers.insert(header::CONTENT_TYPE, HeaderValue::from_static(SOURCE_MEDIA_TYPE));
        headers.insert(header::CONTENT_LENGTH, length);
        headers.insert(SOURCE_METADATA, HeaderValue::from_str(&metadata)
            .map_err(|_| ApiError::internal("Could not encode source metadata."))?);
        response
    } else {
        Json(fields).into_response()
    };
    response.headers_mut().append(header::VARY, HeaderValue::from_static("Accept"));
    Ok(response)
}
/// `GET /api/docs/:id`
pub async fn get_doc(
    State(state): State<LocalState>,
    Path(id): Path<String>,
    headers: axum::http::HeaderMap,
) -> ApiResult<Response> {
    tokio::task::spawn_blocking(move || source_read_response(&headers, doc_json(&state, &id)?, "source"))
        .await
        .map_err(|error| ApiError::internal(format!("Source read failed: {error}")))?
}

</storycode:copy>
<a id="f-e71b04ae5298-SaveDoc"></a>
### `SaveDoc`

<storycode:copy id="f-e71b04ae5298-SaveDoc">
#[derive(Deserialize,serde::Serialize)]
pub struct SaveDoc {
    #[serde(default)]
    pub version:Option<u32>,
    #[serde(default)]
    pub save_guard:Option<String>,
    pub source: String,
    pub expected: Option<SaveDocExpected>,
    #[serde(default)]
    pub request_id: Option<String>,
}

#[derive(Deserialize,serde::Serialize)]
pub struct SaveDocExpected {
    pub source: String,
    pub disk: String,
}

</storycode:copy>
<a id="f-e71b04ae5298-put_doc"></a>
### `put_doc`

A reload or merge names both the observed disk text and the live room text.
Acquire the engine write guard, then use the room's conditional replacement to
check both before saving. Keystrokes arriving during validation refuse the
replacement. External programs do not share this lock; the final read is a
staleness guard rather than a filesystem transaction.


`PUT /api/docs/:id` — write the file, and tell the live room.

<storycode:copy id="f-e71b04ae5298-put_doc">
/// `PUT /api/docs/:id` — write the file, and tell the live room.
pub async fn put_doc(
    State(state): State<LocalState>,
    Path(id): Path<String>,
    Json(body): Json<SaveDoc>,
) -> ApiResult<Json<Value>> {
    state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
    let intent=super::workspace_fs::view::hash(&serde_json::to_vec(&("PUT",format!("/api/docs/{id}"),&body)).map_err(|e|ApiError::internal(e.to_string()))?);
    let path=state.index.absolute(&id).ok_or_else(||ApiError::not_found("Source document is no longer available."))?;
    if super::source_history::replay(state.index.root(),&path,&body.source,body.request_id.as_deref(),body.request_id.as_ref().map(|_|intent.as_str())).map_err(ApiError::conflict)?{return Ok(Json(doc_json(&state,&id)?))}
    if let Some(expected) = body.expected {
        return crate::engine::writes::during(&state.writes, async {
            let replaced = state
                .rooms
                .replace_source_if_current(&id, &expected.source, &body.source, || {
                    anyhow::ensure!(
                        state
                            .read_source(&id)
                            .map_err(|error| anyhow::anyhow!(error.detail().to_string()))?
                            == expected.disk,
                        "The file changed again on disk; review it before reloading or merging"
                    );
                    state
                        .write_source_request(&id, &body.source,body.request_id.as_deref(),body.request_id.as_ref().map(|_|intent.as_str()))
                        .map_err(|error| anyhow::anyhow!(error.detail().to_string()))
                })
                .await
                .map_err(ApiError::from)?;
            if !replaced {
                return Err(ApiError::conflict(
                    "The live buffer changed; its newer edits were kept",
                ));
            }
            Ok(Json(doc_json(&state, &id)?))
        })
        .await;
    }
    state.write_source_request(&id, &body.source,body.request_id.as_deref(),body.request_id.as_ref().map(|_|intent.as_str()))?;
    // A room holding the pre-save text would write it straight back over this
    // on its next debounce.
    state.rooms.apply_external_source(&id, &body.source).await;
    Ok(Json(doc_json(&state, &id)?))
}
// Preserve the existing serialized intent while avoiding a second copy of
// the guarded upload during fingerprinting.
fn guarded_doc_intent(id: &str, body: &SaveDoc) -> ApiResult<String> {
    use std::io::{BufWriter, Write};
    struct DigestWriter(ring::digest::Context);
    impl Write for DigestWriter {
        fn write(&mut self, bytes: &[u8]) -> std::io::Result<usize> {
            self.0.update(bytes);
            Ok(bytes.len())
        }
        fn flush(&mut self) -> std::io::Result<()> {
            Ok(())
        }
    }
    let mut digest = DigestWriter(ring::digest::Context::new(&ring::digest::SHA256));
    {
        let mut buffer = BufWriter::with_capacity(32 * 1024, &mut digest);
        serde_json::to_writer(&mut buffer, &("PUT", format!("/api/source-history/docs/{id}"), body))
            .map_err(|error| ApiError::internal(error.to_string()))?;
        buffer.flush().map_err(|error| ApiError::internal(error.to_string()))?;
    }
    Ok(hex::encode(digest.0.finish().as_ref()))
}

/// A protocol-specific route cannot be mistaken for an older unguarded daemon.
pub async fn put_doc_guarded(State(state):State<LocalState>,Path(id):Path<String>,headers:axum::http::HeaderMap,Json(body):Json<SaveDoc>)->ApiResult<Json<Value>>{
 let confirmation_only = headers.get(axum::http::header::ACCEPT)
     .is_some_and(|value| value == "application/vnd.hickory.source-save+json");
 let writes=state.writes.clone();crate::engine::writes::during(&writes,async{
 state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
 if body.version!=Some(1)||body.request_id.is_none()||body.save_guard.is_none()||body.expected.is_none(){return Err(ApiError::conflict("Guarded document saves require protocol 1, captured source/disk baselines, a physical guard and request identity."))}
 if body.source.len() as u64 > super::source_history::MAX_EDITOR_SOURCE_BYTES {
  return Err(ApiError::conflict("The edited source exceeds the 40 MiB ordinary source limit. Your draft is retained."));
 }
 let path=state.index.absolute(&id).ok_or_else(||ApiError::not_found("Source document is unavailable."))?;
 let declared=state.index.path_of(&id).ok_or_else(||ApiError::not_found("Source address is unavailable."))?;
 super::source_history::writable_source(&state,&path,&declared).map_err(ApiError::conflict)?;
 let intent=guarded_doc_intent(&id,&body)?;
 let request=body.request_id.as_deref().unwrap();let guard=body.save_guard.as_deref().unwrap();
 if !super::source_history::replay(state.index.root(),&path,&body.source,Some(request),Some(&intent)).map_err(ApiError::conflict)?{
  super::source_history::validate_guard(&state,&path,&declared,guard).map_err(ApiError::conflict)?;
  let expected=body.expected.as_ref().unwrap();
  let replaced=state.rooms.replace_source_if_current(&id,&expected.source,&body.source,||{
   state.resource_root.check(state.index.root()).map_err(anyhow::Error::msg)?;
   anyhow::ensure!(state.read_source(&id).map_err(|e|anyhow::anyhow!(e.detail().to_string()))?==expected.disk,"Disk source changed after its captured baseline");
   super::source_history::write_observed(state.index.root(),&path,&body.source,Some(request),Some(&intent),||{
    super::source_history::validate_guard(&state,&path,&declared,guard)?;
    crate::history::record(state.index.root(),hickory_workspace::history::ActKind::Saved,None,&[(path.clone(),body.source.as_bytes().to_vec())]);
    super::store::write_document_observed(&path,&body.source).map_err(|e|e.to_string())
   }).map_err(anyhow::Error::msg)
  }).await.map_err(ApiError::from)?;
  if !replaced{return Err(ApiError::conflict("The live source changed; its newer edits were retained."))}
 }
 let token=super::source_history::guard_for_result(&state,&path,&declared,&body.source,request,&intent).map_err(ApiError::conflict)?;
 let source_hash=super::workspace_fs::view::hash(body.source.as_bytes());
 let mut confirmation = json!({"version":1,"history_protocol":1,"id":id,"path":declared,"request_id":request,"source_hash":source_hash,"save_guard":token,"history":{"available":true,"outcome":"published","id":request}});
 if !confirmation_only {
  confirmation["source"] = Value::String(body.source);
 }
 Ok(Json(confirmation))
 }).await
}

</storycode:copy>
<a id="f-e71b04ae5298-elements"></a>
### `elements`

`GET /api/elements` — the vocabulary the app draws, as data: every
element's name, the component that draws it, its attributes and its
actions. Read from the registry, so it cannot disagree with `/render`.

<storycode:copy id="f-e71b04ae5298-elements">
/// `GET /api/elements` — the vocabulary the app draws, as data: every
/// element's name, the component that draws it, its attributes and its
/// actions. Read from the registry, so it cannot disagree with `/render`.
pub async fn elements() -> Json<Value> {
    Json(json!({ "elements": hick_literate::render::describe_elements() }))
}

</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-12"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-12">
pub use actions::{block_action, render_doc};

</storycode:copy>
<a id="f-e71b04ae5298-structure"></a>
### `structure`

Outputs — the lineage ribbons
`GET /api/structure` — definitions, references, and the links between
them, for every generated file in the session.
Structural, not exact: resolution is by name (see `hick_structure`). It is
here because it is the only navigation that works on a machine with no
language servers and no toolchain, which is most machines that just
installed a download. The client draws these links as a different kind
from the ones the weaver computed, because they are a different kind of
claim.

The selection request parses the exact draft supplied by the editor. The
path identifies the outer language. Markdown can route the selection into
an authored code body. The request uses only the supplied draft.
An ordered batch shares that draft and keeps an empty result in each slot
without a grammar step. The original single-range response stays available.

<storycode:copy id="f-e71b04ae5298-structure">
// ---------------------------------------------------------------------------
// Outputs — the lineage ribbons
// ---------------------------------------------------------------------------

/// `GET /api/structure` — definitions, references, and the links between
/// them, for every generated file in the session.
///
/// Structural, not exact: resolution is by name (see `hick_structure`). It is
/// here because it is the only navigation that works on a machine with no
/// language servers and no toolchain, which is most machines that just
/// installed a download. The client draws these links as a different kind
/// from the ones the weaver computed, because they are a different kind of
/// claim.
pub async fn structure(State(state): State<LocalState>) -> ApiResult<Json<Value>> {
    let mut files = Vec::new();
    for (id, _) in state.index.entries() {
        // A document that will not weave right now contributes no structure
        // rather than failing the whole request: the reader asked about the
        // code, not about which document is mid-edit.
        let Ok(run) = state.weave(&id).await else {
            continue;
        };
        for (path, content) in &run.result.files {
            let Some(text) = content.as_text() else {
                continue;
            };
            if let Some(structure) = hick_structure::analyze(path, text) {
                files.push(structure);
            }
        }
    }
    let links = hick_structure::resolve(&files);
    Ok(Json(json!({
        "files": files,
        "links": links,
    })))
}

#[derive(serde::Deserialize)]
pub struct SyntaxSelection {
    path: String,
    source: String,
    #[serde(flatten)]
    selection: SyntaxSelections,
}

#[derive(Deserialize)]
struct SyntaxRange {
    from: usize,
    to: usize,
}

#[derive(Deserialize)]
#[serde(untagged)]
enum SyntaxSelections {
    Batch { ranges: Vec<SyntaxRange> },
    Single(SyntaxRange),
}

pub async fn syntax_selection(Json(draft): Json<SyntaxSelection>) -> Json<Value> {
    let reply = tokio::task::spawn_blocking(move || {
        let encode = |range: Option<(usize, usize)>| range.map(|(from, to)| json!({"from": from, "to": to}));
        match draft.selection {
            SyntaxSelections::Single(range) => json!({"range": encode(hick_lsp::source_context::source_syntax_selection(
                &draft.path, &draft.source, range.from, range.to))}),
            SyntaxSelections::Batch { ranges } if ranges.len() <= 256 => {
                let positions: Vec<_> = ranges.into_iter().map(|range| (range.from, range.to)).collect();
                let ranges: Vec<_> = hick_lsp::source_context::source_syntax_selections(&draft.path, &draft.source, &positions)
                    .into_iter().map(encode).collect();
                json!({"ranges": ranges})
            }
            SyntaxSelections::Batch { .. } => json!({"ranges": []}),
        }
    }).await.unwrap_or(Value::Null);
    Json(reply)
}

</storycode:copy>
<a id="f-e71b04ae5298-TreeNode"></a>
### `TreeNode`

A file tree can expose the engine's existing language-routing identity without reading or parsing every file. Frontends use that optional fact to choose background source candidates; they do not duplicate extension lists or infer provider availability. Directories and unknown extensions omit the field. Generated ownership remains independent.

The folder tree
One entry in the `GET /api/files` tree. Serialized shape:
`{"name", "path", "dir", "doc_id"?, "children"?}` — `doc_id` only on
`.md` files, `children` only on directories.

<storycode:copy id="f-e71b04ae5298-TreeNode">
// ---------------------------------------------------------------------------
// The folder tree
// ---------------------------------------------------------------------------

/// One entry in the `GET /api/files` tree. Serialized shape:
/// `{"name", "path", "dir", "doc_id"?, "children"?}` — `doc_id` only on
/// `.md` files, `children` only on directories.
#[derive(serde::Serialize)]
struct TreeNode {
    name: String,
    /// Root-relative, forward slashes on every platform.
    path: String,
    dir: bool,
    /// Central language routing; absence is unknown, not proof of plain text.
    #[serde(skip_serializing_if = "Option::is_none")]
    language: Option<&'static str>,
    #[serde(skip_serializing_if = "Option::is_none")]
    doc_id: Option<String>,
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    project_members: bool,
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    project_packages: bool,
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    project_profile: bool,
    /// The document that generates this file, when one does.
    ///
    /// This is what stops the app offering to "make literate" a file that
    /// already is — `cards.py` beside the `cards.md` that writes it.
    /// It also lets such a file open as the generated thing it is, with its
    /// lineage and its refusal to be edited, rather than as a plain file that
    /// happens to be overwritten from time to time.
    #[serde(skip_serializing_if = "Option::is_none")]
    generated_by: Option<String>,
    /// Why the disk does not hold what the document produces — the loop is
    /// leaving the file as it is. Absent for every file the document and the
    /// disk agree about. Axis 3 of docs/specs/freeform/three-axes.md.
    #[serde(skip_serializing_if = "Option::is_none")]
    diverged: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    children: Option<Vec<TreeNode>>,
}
</storycode:copy>
<a id="f-e71b04ae5298-WEAVE_ATTR"></a>
### `WEAVE_ATTR`

The `weave` attribute of a document's root element, and the `path` of a
`hick:file` block. Both are plain literal attributes in the source, which
supports the incomplete-source fallback — see `declared_outputs`.

<storycode:copy id="f-e71b04ae5298-WEAVE_ATTR">
/// The `weave` attribute of a document's root element, and the `path` of a
/// `hick:file` block. Both are plain literal attributes in the source, which
/// is what makes reading them without a parse honest — see `declared_outputs`.
static WEAVE_ATTR: std::sync::LazyLock<regex::Regex> = std::sync::LazyLock::new(|| {
    regex::Regex::new(r#"\bweave\s*=\s*"([^"]*)""#).expect("the weave-attribute pattern compiles")
});
</storycode:copy>
<a id="f-e71b04ae5298-FILE_PATH_ATTR"></a>
### `FILE_PATH_ATTR`

<storycode:copy id="f-e71b04ae5298-FILE_PATH_ATTR">
static FILE_PATH_ATTR: std::sync::LazyLock<regex::Regex> = std::sync::LazyLock::new(|| {
    regex::Regex::new(r#"<hick:file\b[^>]*?\bpath\s*=\s*"([^"]*)""#)
        .expect("the file-path-attribute pattern compiles")
});
</storycode:copy>
<a id="f-e71b04ae5298-VOLUME_OUTPUT_ATTR"></a>
### `VOLUME_OUTPUT_ATTR`

A `<hick:volume output="DIR">` — a whole DIRECTORY a cell writes into.
This is the third way a document produces a file and the one that was
missing. A `hick:file` names one path; a volume names a directory whose
entire contents a program wrote, and nobody knows their names in advance.
Without this the file tree showed a generated API layer as ordinary
hand-editable source, while showing the hand-written domain beside it as
generated — exactly backwards for the question a reader is asking.

<storycode:copy id="f-e71b04ae5298-VOLUME_OUTPUT_ATTR">
/// A `<hick:volume output="DIR">` — a whole DIRECTORY a cell writes into.
///
/// This is the third way a document produces a file and the one that was
/// missing. A `hick:file` names one path; a volume names a directory whose
/// entire contents a program wrote, and nobody knows their names in advance.
/// Without this the file tree showed a generated API layer as ordinary
/// hand-editable source, while showing the hand-written domain beside it as
/// generated — exactly backwards for the question a reader is asking.
static VOLUME_OUTPUT_ATTR: std::sync::LazyLock<regex::Regex> = std::sync::LazyLock::new(|| {
    regex::Regex::new(r#"<hick:volume\b[^>]*?\boutput\s*=\s*"([^"]*)""#)
        .expect("the volume-output-attribute pattern compiles")
});

</storycode:copy>
<a id="f-e71b04ae5298-FILE_TREE_CAP"></a>
### `FILE_TREE_CAP`

A folder tree past this many entries answers what it has, flagged
`"truncated": true`, instead of walking (and shipping) a monster.

<storycode:copy id="f-e71b04ae5298-FILE_TREE_CAP">
/// A folder tree past this many entries answers what it has, flagged
/// `"truncated": true`, instead of walking (and shipping) a monster.
const FILE_TREE_CAP: usize = 10_000;

</storycode:copy>
<a id="f-e71b04ae5298-files"></a>
### `files`

A file window has no folder browser. Return its folder identity without walking
the containing directory; opening a note in Documents must not enumerate the
whole tree just to tell the frontend that no folder is open.

`GET /api/files` — the served root's file tree, for the folder pane.
Names only, gitignore-aware; excludes the same hidden and cached files as search.

A completed build can map a generated diagnostic to an authored Markdown
line. Capture candidate authoring documents under their own read budget so
they cannot displace the build's ordinary source proofs. Verify the exact
generated output and authored bytes before publishing the line anchor.
Keep the original compiler coordinates in the report. When an authoring
document changes or the ownership is ambiguous, keep the generated location.

Build diagnostics use the terminal identity recorded by the guarded manifest
action. The terminal title and argument layout carry no authority. Keep recent
source observations bounded, while older retained build terminals can still
supply compiler messages without verified positions.

<storycode:copy id="f-e71b04ae5298-files">
/// Read membership for one manifest after the user opens its file-row action.
pub async fn project_members(
    State(state): State<LocalState>,
    Query(query): Query<ProjectManifestQuery>,
) -> ApiResult<Json<Value>> {
    let manifest = query.manifest.clone();
    let (workspace, reading) = inspect_project_manifest(state.clone(), query, hick_plugins::project_membership).await?;
    let terminal_id = state.build_sources.lock().expect("build source lock")
        .latest_test(&workspace, &manifest, &reading.manifest_hash).map(|run| run.terminal.clone());
    let last_test = terminal_id.and_then(|id| {
        let session = state.terminals.get(&id)?;
        Some(json!({"terminal": id, "title": session.spec.title, "exit_code": session.exit_code()}))
    });
    Ok(Json(json!({
        "workspace_id": workspace, "members": reading.members,
        "last_test": last_test,
        "manifest_hash": reading.manifest_hash, "can_build": reading.can_build,
        "configurations": reading.configurations, "can_rebuild": reading.can_rebuild, "can_clean": reading.can_clean,
        "can_test": reading.can_test, "coverage": reading.coverage, "can_analyze": reading.can_analyze, "analyze_configurations": reading.analyze_configurations, "test_configurations": reading.test_configurations,
        "can_publish": reading.can_publish, "can_pack": reading.can_pack, "pack_configurations": reading.pack_configurations,
        "can_edit_members": reading.can_edit_members,
    })))
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub struct PlanProjectMembership {
    manifest: String,
    workspace_id: String,
    manifest_hash: String,
    member: String,
    operation: hick_plugins::ProjectMemberOperation,
}

pub async fn plan_project_membership(
    State(state): State<LocalState>,
    Json(request): Json<PlanProjectMembership>,
) -> ApiResult<Json<Value>> {
    let root = state.index.root().to_path_buf();
    let workspace = state.resource_root.check(&root).map_err(ApiError::conflict)?;
    if !state.folder_open || workspace != request.workspace_id {
        return Err(ApiError::conflict("The workspace changed. Reopen Projects."));
    }
    for path in [&request.manifest, &request.member] {
        hick_lang::validate_project_path(path).map_err(ApiError::bad_request)?;
    }
    let worker_root = root.clone();
    let (before, after) = tokio::task::spawn_blocking(move || hick_plugins::project_membership_edit(
        &worker_root, std::path::Path::new(&request.manifest), &request.manifest_hash,
        &request.member, request.operation,
    )).await.map_err(|error| ApiError::internal(error.to_string()))?
        .map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    if state.resource_root.check(&root).map_err(ApiError::conflict)? != workspace {
        return Err(ApiError::conflict("The workspace changed while preparing the project edit."));
    }
    Ok(Json(json!({ "workspace_id": workspace, "before": before, "after": after })))
}

pub async fn project_packages(
    State(state): State<LocalState>,
    Query(query): Query<ProjectManifestQuery>,
) -> ApiResult<Json<Value>> {
    let (workspace, inventory) = inspect_project_manifest(state, query, hick_plugins::project_packages).await?;
    Ok(Json(json!({
        "workspace_id": workspace, "packages": inventory.packages, "restore": inventory.restore,
        "manifest_hash": inventory.manifest_hash, "can_restore": inventory.can_restore, "can_resolve": inventory.can_resolve, "can_check_updates": inventory.can_check_updates, "can_read_updates": inventory.can_read_updates, "can_edit": inventory.can_edit,
        "shared_versions": inventory.shared_versions,
    })))
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub struct GuardedManifestCommand {
    manifest: String,
    workspace_id: String,
    manifest_hash: String,
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub struct PlanProjectPackages {
    manifest: String,
    workspace_id: String,
    manifest_hash: String,
    change: hick_plugins::PackageEdit,
}

pub async fn plan_project_packages(
    State(state): State<LocalState>,
    Json(request): Json<PlanProjectPackages>,
) -> ApiResult<Json<Value>> {
    let root = state.index.root().to_path_buf();
    let workspace = state.resource_root.check(&root).map_err(ApiError::conflict)?;
    if !state.folder_open || workspace != request.workspace_id {
        return Err(ApiError::conflict("The workspace changed. Reopen the package list before editing."));
    }
    hick_lang::validate_project_path(&request.manifest).map_err(ApiError::bad_request)?;
    let worker_root = root.clone();
    let manifest = request.manifest;
    let (before, after) = tokio::task::spawn_blocking(move || hick_plugins::project_package_edit(
        &worker_root, std::path::Path::new(&manifest), &request.manifest_hash, &request.change,
    )).await.map_err(|error| ApiError::internal(error.to_string()))?
        .map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    if state.resource_root.check(&root).map_err(ApiError::conflict)? != workspace {
        return Err(ApiError::conflict("The workspace changed while preparing the package edit."));
    }
    Ok(Json(json!({ "workspace_id": workspace, "before": before, "after": after })))
}

pub async fn restore_project_packages(
    State(state): State<LocalState>,
    Json(request): Json<GuardedManifestCommand>,
) -> ApiResult<Json<Value>> {
    start_manifest_command(state, request, "Restore packages", hick_plugins::project_package_restore)
}

pub async fn resolve_project_packages(
    State(state): State<LocalState>,
    Json(request): Json<GuardedManifestCommand>,
) -> ApiResult<Json<Value>> {
    start_manifest_command(state, request, "Resolve packages", hick_plugins::project_package_resolve)
}

pub async fn check_project_package_updates(
    State(state): State<LocalState>,
    Json(request): Json<GuardedManifestCommand>,
) -> ApiResult<Json<Value>> {
    start_manifest_command(state, request, "Check for package updates", hick_plugins::project_package_check_updates)
}

pub async fn read_project_package_updates(
    State(state): State<LocalState>,
    Json(request): Json<GuardedManifestCommand>,
) -> ApiResult<Json<Value>> {
    let root = state.index.root().to_path_buf();
    let workspace = state.resource_root.check(&root).map_err(ApiError::conflict)?;
    if !state.folder_open || workspace != request.workspace_id {
        return Err(ApiError::conflict("The workspace changed. Reopen Packages."));
    }
    hick_lang::validate_project_path(&request.manifest).map_err(ApiError::bad_request)?;
    let manifest = std::path::Path::new(&request.manifest);
    let plan = || hick_plugins::project_package_update_report(&root, manifest, &request.manifest_hash)
        .map_err(|error| ApiError::conflict(format!("{error:#}")));
    let (command, provider) = plan()?;
    let shared_manifest = hick_plugins::shared_package_review_manifest(&root, manifest);
    if state.resource_root.check(&root).map_err(ApiError::conflict)? != workspace {
        return Err(ApiError::conflict("The workspace changed before checking package updates."));
    }
    let output = tokio::time::timeout(std::time::Duration::from_secs(90),
        run_package_update_report(&command, provider))
        .await.map_err(|_| ApiError::unprocessable("The update check timed out. Check the package feed and retry."))?
        .map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    if state.resource_root.check(&root).map_err(ApiError::conflict)? != workspace {
        return Err(ApiError::conflict("The workspace changed during the update check."));
    }
    if plan()?.0 != command {
        return Err(ApiError::conflict("The package manager scope changed. Reopen Packages."));
    }
    let project = root.canonicalize().map_err(|error| ApiError::conflict(error.to_string()))?.join(manifest);
    let mut updates = (provider.parse)(&project, &command.cwd, &output)
        .map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    hick_plugins::resolve_package_update_reviews(&root, manifest, &request.manifest_hash, provider, &mut updates)
        .map_err(|error| ApiError::conflict(format!("{error:#}")))?;
    if hick_plugins::shared_package_review_manifest(&root, manifest) != shared_manifest
        || updates.iter().filter_map(|row| row.review_manifest.as_ref()).any(|target| Some(target) != shared_manifest.as_ref())
    {
        return Err(ApiError::conflict("The shared package versions changed. Reopen Packages."));
    }
    Ok(Json(json!({ "workspace_id": workspace, "updates": updates })))
}

async fn run_package_update_report(
    plan: &hick_plugins::ManifestCommand, provider: hick_plugins::PackageUpdateReportProvider,
)
    -> anyhow::Result<Vec<u8>>
{
    use anyhow::Context;
    use std::process::Stdio;
    use tokio::io::AsyncReadExt;
    async fn read_pipe(pipe: impl tokio::io::AsyncRead + Unpin, limit: u64) -> anyhow::Result<Vec<u8>> {
        let mut bytes = Vec::new();
        pipe.take(limit + 1).read_to_end(&mut bytes).await?;
        anyhow::ensure!(bytes.len() as u64 <= limit, "Package update report exceeded the output limit");
        Ok(bytes)
    }
    anyhow::ensure!(plan.input.is_none(), "Package update reports cannot stage a terminal command input");
    let (program, arguments) = plan.argv.split_first().context("Missing package update command")?;
    let mut child = tokio::process::Command::new(program).args(arguments).current_dir(&plan.cwd).envs(plan.env.iter().map(|(key, value)| (key, value)))
        .stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped()).kill_on_drop(true).spawn()
        .context("Could not start the package manager")?;
    let stdout = child.stdout.take().context("Missing package report output")?;
    let stderr = child.stderr.take().context("Missing package report errors")?;
    const REPORT_LIMIT: u64 = 2 * 1024 * 1024;
    const DIAGNOSTIC_LIMIT: u64 = 64 * 1024;
    let (stdout_limit, stderr_limit) = if provider.report_on_stderr {
        (DIAGNOSTIC_LIMIT, REPORT_LIMIT)
    } else {
        (REPORT_LIMIT, DIAGNOSTIC_LIMIT)
    };
    let (output, errors, status) = tokio::try_join!(
        read_pipe(stdout, stdout_limit),
        read_pipe(stderr, stderr_limit),
        async { Ok::<_, anyhow::Error>(child.wait().await?) },
    )?;
    let reported_updates = status.code().is_some_and(|code| provider.updates_exit_code == Some(code));
    anyhow::ensure!(status.success() || reported_updates, "Package update check failed: {}",
        String::from_utf8_lossy(&errors).trim().chars().take(1000).collect::<String>());
    Ok(if provider.report_on_stderr { errors } else { output })
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub struct SolutionBuildRequest {
    manifest: String,
    workspace_id: String,
    manifest_hash: String,
    configuration: Option<hick_plugins::ProjectBuildConfiguration>,
    repeat_test: Option<String>,
    #[serde(default)]
    operation: ProjectBuildOperation,
}

#[derive(Clone, PartialEq, Eq)]
pub(super) struct BuildSourceStamp {
    hash: String,
    modified: std::time::SystemTime,
}
struct BuildRun {
    terminal: String,
    manifest: String,
    workspace_id: String,
    operation: ProjectBuildOperation,
    manifest_hash: String,
    test_configuration: Option<hick_plugins::ProjectBuildConfiguration>,
    sources: Option<Arc<HashMap<String, BuildSourceStamp>>>,
}

#[derive(Default)]
pub(super) struct BuildSources {
    runs: std::collections::VecDeque<BuildRun>,
}

impl BuildSources {
    fn remember(&mut self, run: BuildRun) {
        if run.operation != ProjectBuildOperation::Clean {
            if let Some(oldest) = self.runs.iter_mut().rev().filter(|run| run.operation != ProjectBuildOperation::Clean).nth(7) {
                oldest.sources = None;
            }
        }
        self.runs.push_back(run);
    }

    fn operation_conflicts(&self, workspace: &str, operation: ProjectBuildOperation, running: impl Fn(&str) -> bool) -> bool {
        self.runs.iter().any(|run| {
            run.workspace_id == workspace
                && (operation != ProjectBuildOperation::Build || run.operation != ProjectBuildOperation::Build)
                && running(&run.terminal)
        })
    }

    // This is a process receipt. Matching the manifest identifies the command
    // context but does not establish that the tested sources remain current.
    fn latest_test(&self, workspace: &str, manifest: &str, hash: &str) -> Option<&BuildRun> {
        self.runs.iter().rev().find(|run| run.operation == ProjectBuildOperation::Test
            && run.workspace_id == workspace && run.manifest == manifest && run.manifest_hash == hash)
    }

    fn find(&self, query: &BuildDiagnosticQuery) -> Option<&BuildRun> {
        self.runs.iter().find(|run| run.operation != ProjectBuildOperation::Clean && run.terminal == query.terminal
            && run.manifest == query.manifest && run.workspace_id == query.workspace_id)
    }
}

fn observe_build_source(path: &std::path::Path) -> Option<(BuildSourceStamp, Vec<u8>)> {
    use std::io::Read;
    use sha2::{Digest, Sha256};
    let file = std::fs::File::open(path).ok()?;
    let original = file.metadata().ok()?;
    if !original.is_file() || original.len() > 524_288 { return None; }
    let modified = original.modified().ok()?;
    let mut content = Vec::new();
    (&file).take(524_289).read_to_end(&mut content).ok()?;
    let after = file.metadata().ok()?;
    if after.modified().ok()? != modified || after.len() != original.len() || content.len() as u64 != original.len() {
        return None;
    }
    Some((BuildSourceStamp { hash: format!("{:x}", Sha256::digest(&content)), modified }, content))
}

/// Convert provider columns against the saved bytes that also prove the location.
fn build_utf16_column(source: &[u8], line: u32, column: u32, unit: hick_plugins::BuildColumnUnit) -> Option<u32> {
    use hick_plugins::BuildColumnUnit;
    let text = std::str::from_utf8(source).ok()?;
    let line = text.split('\n').nth(line.checked_sub(1)? as usize)?.trim_end_matches('\r');
    let index = column.checked_sub(1)? as usize;
    if unit == BuildColumnUnit::UnicodeScalarWithoutTabs && line.contains('\t') { return None; }
    let offset = if unit == BuildColumnUnit::Utf16 {
        let mut offset = 0;
        for character in line.chars() {
            if offset == index { break; }
            offset += character.len_utf16();
        }
        return (offset == index).then_some(column);
    } else if unit == BuildColumnUnit::AsciiLine {
        // Native compilers may report display or byte columns. On a printable
        // ASCII row the standard one-based coordinates coincide.
        if !line.bytes().all(|byte| (b' '..=b'~').contains(&byte)) { return None; }
        index
    } else if unit == BuildColumnUnit::Utf8Byte {
        index
    } else if unit == BuildColumnUnit::Utf16WithTabStops {
        let mut displayed = 0;
        let mut offset = 0;
        for character in line.chars() {
            if displayed >= index { break; }
            displayed += if character == '\t' { 8 - displayed % 8 } else { character.len_utf16() };
            offset += character.len_utf8();
        }
        if displayed != index { return None; }
        offset
    } else {
        line.char_indices().nth(index).map(|(offset, _)| offset)
            .or_else(|| (line.chars().count() == index).then_some(line.len()))?
    };
    u32::try_from(line.get(..offset)?.encode_utf16().count()).ok()?.checked_add(1)
}

// Count the tool's length over the saved text, including both units of
// CRLF. The final coordinate still has to fit the editor's logical line.
fn build_end_for_utf16_length(source: &[u8], line: u32, column: u32, length: u32) -> Option<(u32, u32)> {
    let text = std::str::from_utf8(source).ok()?;
    let start = line.checked_sub(1)? as usize;
    let mut offset = column.checked_sub(1)?.checked_add(length)? as usize;
    for (index, row) in text.split('\n').enumerate().skip(start) {
        let width = row.encode_utf16().count();
        if offset <= width {
            return Some((u32::try_from(index + 1).ok()?, u32::try_from(offset + 1).ok()?));
        }
        offset -= width + 1;
    }
    None
}

fn build_source_snapshot(root: &std::path::Path, extensions: &[&str]) -> HashMap<String, BuildSourceStamp> {
    let mut captured = HashMap::new();
    let mut budget = 32 * 1024 * 1024;
    let mut authored_budget = 8 * 1024 * 1024;
    if extensions.is_empty() { return captured; }
    let walk = ignore::WalkBuilder::new(root).follow_links(false).filter_entry(|entry| {
        !entry.file_type().is_some_and(|kind| kind.is_dir())
            || !matches!(entry.file_name().to_str(), Some("bin" | "obj" | "target" | "node_modules"))
    }).build();
    for entry in walk.take(12_000).filter_map(Result::ok) {
        let path = entry.path();
        if !entry.file_type().is_some_and(|kind| kind.is_file()) { continue; }
        let extension = path.extension().and_then(|extension| extension.to_str());
        let authored = extension == Some("md");
        if !authored && !extension.is_some_and(|extension| extensions.contains(&extension)) { continue; }
        let budget = if authored { &mut authored_budget } else { &mut budget };
        let Some(name) = path.strip_prefix(root).ok().and_then(std::path::Path::to_str) else { continue };
        let size = entry.metadata().ok().and_then(|value| usize::try_from(value.len()).ok()).unwrap_or(usize::MAX);
        if size > *budget { continue; }
        if let Some((stamp, bytes)) = observe_build_source(path) {
            if bytes.len() > *budget || authored && !bytes.windows(5).any(|window| window == b":file") {
                continue;
            }
            *budget -= bytes.len();
            captured.insert(name.replace('\\', "/"), stamp);
        }
    }
    captured
}

pub async fn build_project_members(
    State(state): State<LocalState>,
    Json(request): Json<SolutionBuildRequest>,
) -> ApiResult<Json<Value>> {
    if request.repeat_test.is_some() && (request.operation != ProjectBuildOperation::Test || request.configuration.is_some()) {
        return Err(ApiError::bad_request("Rerun Test uses the previous terminal's configuration."));
    }
    let guard = GuardedManifestCommand {
        manifest: request.manifest, workspace_id: request.workspace_id, manifest_hash: request.manifest_hash,
    };
    hick_lang::validate_project_path(&guard.manifest).map_err(ApiError::bad_request)?;
    let root = state.index.root().to_path_buf();
    let workspace = state.resource_root.check(&root).map_err(ApiError::conflict)?;
    if !state.folder_open || workspace != guard.workspace_id {
        return Err(ApiError::conflict("The workspace changed. Reopen the build action."));
    }
    let title = match request.operation {
        ProjectBuildOperation::Build => "Build",
        ProjectBuildOperation::Rebuild => "Rebuild",
        ProjectBuildOperation::Clean => "Clean",
        ProjectBuildOperation::Publish => "Publish",
        ProjectBuildOperation::Pack => "Pack",
        ProjectBuildOperation::Test => "Test",
        ProjectBuildOperation::Analyze => "Analyze",
    };
    let sources = if request.operation == ProjectBuildOperation::Clean {
        None
    } else {
        let extensions = hick_plugins::project_build_source_extensions(std::path::Path::new(&guard.manifest))
            .map_err(|error| ApiError::unprocessable(error.to_string()))?;
        let observed = tokio::task::spawn_blocking(move || build_source_snapshot(&root, extensions))
            .await.map_err(|error| ApiError::internal(error.to_string()))?;
        Some(Arc::new(observed))
    };
    let store = state.build_sources.clone();
    let terminals = state.terminals.clone();
    let manifest = guard.manifest.clone();
    let manifest_hash = guard.manifest_hash.clone();
    let workspace_id = guard.workspace_id.clone();
    let mut store = store.lock().expect("build source lock");
    store.runs.retain(|run| terminals.get(&run.terminal).is_some());
    // Clean and Rebuild may remove outputs shared by multiple projects.
    // Hold admission through terminal registration so the two actions cannot race.
    if store.operation_conflicts(&workspace_id, request.operation, |id| terminals.get(id).is_some_and(|terminal| !terminal.output_done())) {
        return Err(ApiError::conflict("These project actions can share build outputs. Wait for the current project command to finish."));
    }
    let configuration = if let Some(terminal_id) = request.repeat_test.as_deref() {
        let previous = store.latest_test(&workspace_id, &manifest, &manifest_hash)
            .filter(|run| run.terminal == terminal_id)
            .ok_or_else(|| ApiError::conflict("The last test run changed. Reopen Projects before rerunning."))?;
        if !terminals.get(terminal_id).is_some_and(|session| session.exit_code().is_some()) {
            return Err(ApiError::conflict("The last test run has no finished process to rerun."));
        }
        previous.test_configuration.clone()
    } else {
        request.configuration
    };
    let plan = |root: &std::path::Path, manifest: &std::path::Path, hash: &str| {
        hick_plugins::project_members_build_operation(root, manifest, hash, configuration.as_ref(), request.operation)
    };
    let result = start_manifest_command(state, guard, title, plan)?;
    if let Some(id) = result.0["id"].as_str() {
        store.remember(BuildRun {
            terminal: id.into(), manifest, workspace_id, operation: request.operation, manifest_hash,
            test_configuration: if request.operation == ProjectBuildOperation::Test { configuration } else { None },
            sources,
        });
    }
    Ok(result)
}

#[derive(serde::Deserialize)]
pub struct BuildDiagnosticQuery {
    terminal: String,
    manifest: String,
    workspace_id: String,
}

pub async fn project_build_diagnostics(
    State(state): State<LocalState>,
    Query(query): Query<BuildDiagnosticQuery>,
) -> ApiResult<Json<Value>> {
    let root = state.index.root();
    let workspace = state.resource_root.check(root).map_err(ApiError::conflict)?;
    if workspace != query.workspace_id || !state.folder_open {
        return Err(ApiError::conflict("The build belongs to a different workspace"));
    }
    hick_lang::validate_project_path(&query.manifest).map_err(ApiError::bad_request)?;
    let root = root.canonicalize().map_err(|error| ApiError::unprocessable(error.to_string()))?;
    let manifest = root.join(&query.manifest);
    let sources = state.build_sources.lock().expect("build source lock").find(&query)
        .ok_or_else(|| ApiError::not_found("The project build report is unavailable"))?.sources.clone();
    let terminal = state.terminals.get(&query.terminal)
        .ok_or_else(|| ApiError::not_found("The project build terminal is unavailable"))?;
    let done = terminal.output_done();
    let rows = tokio::task::spawn_blocking(move || {
        let replay = terminal.attach().0;
        let mut rows = hick_plugins::project_build_diagnostics(&manifest, &String::from_utf8_lossy(&replay))?;
        rows.retain_mut(|row| {
            let path = terminal.spec.cwd.join(&row.path);
            let Some(path) = path.starts_with(&root).then(|| path.canonicalize().ok()).flatten() else {
                return false;
            };
            let Some(path) = path.strip_prefix(&root).ok().and_then(std::path::Path::to_str) else { return false };
            row.path = path.replace('\\', "/");
            true
        });
        Ok::<_, anyhow::Error>(build_diagnostic_rows(&root, sources.as_deref().filter(|_| done), rows))
    }).await.map_err(|error| ApiError::internal(error.to_string()))?
        .map_err(|error| ApiError::unprocessable(error.to_string()))?;
    Ok(Json(json!({"diagnostics": rows, "done": done})))
}

fn build_diagnostic_rows(
    root: &std::path::Path,
    sources: Option<&HashMap<String, BuildSourceStamp>>,
    rows: Vec<hick_plugins::BuildDiagnostic>,
) -> Vec<Value> {
    use std::collections::BTreeMap;
    let checked = rows.into_iter().map(|mut row| {
        // A range is only meaningful in the same proved bytes as its start.
        let end = row.end.take();
        let hash = sources.and_then(|entries| entries.get(&row.path)).and_then(|expected| {
            let (observed, bytes) = observe_build_source(&root.join(&row.path))?;
            if &observed != expected { return None; }
            row.column = build_utf16_column(&bytes, row.line, row.column, row.column_unit)?;
            row.end = end.and_then(|end| {
                use hick_plugins::{BuildColumnUnit, BuildDiagnosticEnd};
                let (line, column, unit) = match end {
                    BuildDiagnosticEnd::Position { line, column } => (line, column, row.column_unit),
                    BuildDiagnosticEnd::Utf16Length(length) => {
                        let (line, column) = build_end_for_utf16_length(&bytes, row.line, row.column, length)?;
                        (line, column, BuildColumnUnit::Utf16)
                    }
                };
                let column = build_utf16_column(&bytes, line, column, unit)?;
                ((line, column) > (row.line, row.column)).then_some(BuildDiagnosticEnd::Position { line, column })
            });
            Some(expected.hash.as_str())
        });
        (row, hash)
    }).collect::<Vec<_>>();
    let mut locations = BTreeMap::<String, Vec<u32>>::new();
    let mut hashes = BTreeMap::new();
    for (row, hash) in &checked {
        if let Some(hash) = hash.filter(|_| row.line > 0) {
            locations.entry(row.path.clone()).or_default().push(row.line);
            hashes.insert(row.path.clone(), hash.to_owned());
        }
    }
    let mappings = if let Some(sources) = sources.filter(|_| !locations.is_empty()) {
        hashes.extend(sources.iter().filter(|(path, _)| path.ends_with(".md"))
            .map(|(path, stamp)| (path.clone(), stamp.hash.clone())));
        crate::source_mapping::capture(root, &hashes, &locations).unwrap_or_default()
    } else {
        BTreeMap::new()
    };
    checked.into_iter().map(|(row, hash)| {
        let authored = mappings.get(&row.path).and_then(|rows| rows.get(&row.line)).and_then(|mapping| {
            let path = mapping["path"].as_str()?;
            let line = u32::try_from(mapping["line"].as_u64()?).ok()?;
            if path == row.path || !path.ends_with(".md") { return None; }
            let expected = sources?.get(path)?;
            let (observed, bytes) = observe_build_source(&root.join(path))?;
            if &observed != expected { return None; }
            build_utf16_column(&bytes, line, 1, hick_plugins::BuildColumnUnit::Utf8Byte)?;
            Some((path, line, expected.hash.as_str()))
        });
        let mut value = json!(row);
        value["source_hash"] = json!(hash);
        if let Some((path, line, authored_hash)) = authored {
            value["generated_location"] = json!({
                "path": row.path, "line": row.line, "column": row.column, "source_hash": hash,
            });
            // The Markdown projection proves the authored line. Keep the
            // exact span on the generated source where its columns apply.
            if let Some(end) = value.as_object_mut().and_then(|diagnostic| diagnostic.remove("end")) {
                value["generated_location"]["end"] = end;
            }
            value["path"] = json!(path);
            value["line"] = json!(line);
            value["column"] = json!(1);
            value["source_hash"] = json!(authored_hash);
        }
        value
    }).collect()
}

fn start_manifest_command(
    state: LocalState, request: GuardedManifestCommand, action: &str,
    plan: impl FnOnce(&std::path::Path, &std::path::Path, &str) -> anyhow::Result<hick_plugins::ManifestCommand>,
) -> ApiResult<Json<Value>> {
    let root = state.index.root().to_path_buf();
    let workspace = state.resource_root.check(&root).map_err(ApiError::conflict)?;
    if !state.folder_open || workspace != request.workspace_id {
        return Err(ApiError::conflict("The workspace changed. Reopen the manifest action."));
    }
    hick_lang::validate_project_path(&request.manifest).map_err(ApiError::bad_request)?;
    let hick_plugins::ManifestCommand { cwd, mut argv, env, input } = plan(&root, std::path::Path::new(&request.manifest), &request.manifest_hash)
        .map_err(|error| ApiError::conflict(format!("{error:#}")))?;
    if state.resource_root.check(&root).map_err(ApiError::conflict)? != workspace {
        return Err(ApiError::conflict("The workspace changed before starting the command."));
    }
    // The provider's input is part of the guarded plan. Stage it in a private
    // directory and hand its lifetime to the terminal before starting the tool.
    let input = input.map(|input| -> anyhow::Result<_> {
        use anyhow::Context;
        let filename = std::path::Path::new(input.filename);
        anyhow::ensure!(matches!(filename.components().next(), Some(std::path::Component::Normal(_)))
            && filename.components().count() == 1, "Invalid command input filename");
        let directory = tempfile::tempdir()?;
        let path = directory.path().join(filename);
        std::fs::write(&path, input.contents)?;
        argv.extend([input.flag.to_owned(), path.to_str().context("Command input path is not UTF-8")?.to_owned()]);
        Ok(directory)
    }).transpose().map_err(|error| ApiError::internal(format!("Could not prepare the command input: {error:#}")))?;
    let title = format!("{action} · {}", request.manifest);
    let session = state.terminals.open_with_command_input(hick_term::SessionSpec { title, cwd, argv, monitor: false }, &env, input)
        .map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    Ok(Json(json!(session.summary())))
}

async fn inspect_project_manifest<T: Send + 'static>(
    state: LocalState,
    query: ProjectManifestQuery,
    read: fn(&std::path::Path, &std::path::Path) -> anyhow::Result<T>,
) -> ApiResult<(String, T)> {
    let root = state.index.root().to_path_buf();
    let workspace = state.resource_root.check(&root).map_err(ApiError::conflict)?;
    if !state.folder_open || workspace != query.workspace_id {
        return Err(ApiError::conflict("The workspace changed. Reopen the project information."));
    }
    let worker_root = root.clone();
    let manifest = query.manifest;
    let result = tokio::task::spawn_blocking(move || read(&worker_root, std::path::Path::new(&manifest)))
        .await.map_err(|error| ApiError::internal(error.to_string()))?;
    if state.resource_root.check(&root).map_err(ApiError::conflict)? != workspace {
        return Err(ApiError::conflict("The workspace changed while reading the project."));
    }
    Ok((workspace.to_owned(), result.map_err(|error| ApiError::unprocessable(format!("{error:#}")))?))
}

#[derive(serde::Deserialize)]
pub struct ProjectManifestQuery {
    manifest: String,
    workspace_id: String,
}

/// `GET /api/files` — the served root's file tree, for the folder pane.
///
/// Names only, gitignore-aware. The root launch configuration is visible in the file tree.
pub async fn files(State(state): State<LocalState>) -> ApiResult<Json<Value>> {
    let root_name = state
        .index
        .root()
        .file_name()
        .map(|n| n.to_string_lossy().to_string())
        .unwrap_or_else(|| "hick".to_string());
    let root = state.index.root().to_path_buf();
    let root_path = root.canonicalize().unwrap_or_else(|_| root.clone());
    let workspace_id=state.resource_root.check(&root).ok();
    let index = state.index.clone();
    // Walking a working tree is filesystem work; keep it off the runtime.
    let (mut tree, truncated) = if state.folder_open {
        tokio::task::spawn_blocking(move || file_tree(&root, &index))
            .await
            .map_err(|e| ApiError::internal(format!("file listing task failed: {e}")))?
    } else {
        (Vec::new(), false)
    };
    {
        let held = state.held.lock().expect("held outputs").clone();
        if !held.is_empty() {
            mark_held(&mut tree, &held);
        }
    }
    fn extensions(nodes: &[TreeNode], result: &mut std::collections::BTreeSet<String>) {
        for node in nodes {
            if let Some(children) = &node.children { extensions(children, result); }
            if !node.dir {
                if let Some(ext) = std::path::Path::new(&node.name).extension().and_then(|ext| ext.to_str()) {
                    result.insert(ext.to_ascii_lowercase());
                }
            }
        }
    }
    let mut present = std::collections::BTreeSet::new();
    extensions(&tree, &mut present);
    Ok(Json(json!({
        "file_templates": super::files_ops::file_templates(&present),
        "folder_open": state.folder_open,
        "root": root_name,
        // The absolute path, the separator that joins it to a node's path,
        // and what this desktop calls its file manager: everything the tree's
        // context menu needs to say "copy the absolute path" and "reveal in
        // Finder" without guessing which machine it is running on.
        "root_path": root_path.to_string_lossy(),
        "workspace_id":workspace_id,
        "separator": std::path::MAIN_SEPARATOR_STR,
        "file_manager": super::reveal::file_manager_name(),
        "tree": tree,
        "truncated": truncated,
    })))
}

</storycode:copy>
<a id="f-e71b04ae5298-file_tree"></a>
### `file_tree`

Walk the root and assemble the tree. Same walker configuration as
`hick-search`'s indexer: gitignore honoured even outside a git repository,
hidden files skipped, and dependency caches excluded. The root launch
configuration and registered project membership manifests appear because
their actions are attached to those files.

<storycode:copy id="f-e71b04ae5298-file_tree">
/// Resolve an explicitly named workspace file independently of the Files listing.
pub async fn file_entry(
    State(state): State<LocalState>,
    Query(query): Query<super::plain_file::PlainFileQuery>,
) -> ApiResult<Json<Value>> {
    if !state.folder_open {
        return Err(ApiError::not_found("Open a workspace before following a file link."));
    }
    tokio::task::spawn_blocking(move || {
        state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
        let file = workspace_file_entry(&state.index, &query.path)?;
        Ok(Json(json!(file)))
    }).await.map_err(|error| ApiError::internal(format!("File lookup failed: {error}. Try opening the link again.")))?
}

fn workspace_file_entry(index: &super::store::DocIndex, path: &str) -> ApiResult<TreeNode> {
    super::resource_changes::validate_path(path).map_err(ApiError::bad_request)?;
    let root = index.root();
    let physical_root = root.canonicalize().map_err(|error| ApiError::not_found(error.to_string()))?;
    let candidate = super::workspace_fs::view::confined(&physical_root, path)
        .map_err(|error| ApiError::forbidden(error.to_string()))?;
    // Inspect the safely opened entry before registering a Markdown document.
    // The exact lookup admits hidden files but uses the same read and write
    // surfaces as files selected from the tree.
    let file = super::plain_file::open_startup_file(&physical_root, path, &candidate)
        .map_err(|error| ApiError::not_found(format!("Cannot open {path:?}: {error}")))?;
    if !file.metadata().is_ok_and(|metadata| metadata.is_file()) {
        return Err(ApiError::unprocessable("Choose an ordinary file in the workspace."));
    }
    let mut entries = Vec::new();
    insert_tree_node(&mut entries, path, false, index, false);
    let mut entry = entries.pop().expect("validated workspace path has at least one component");
    while let Some(mut children) = entry.children.take() {
        entry = children.pop().expect("exact lookup assembled one path");
    }
    if entry.doc_id.is_none() && candidate.extension().is_some_and(|extension| extension == "md") {
        entry.doc_id = Some(index.add(path));
    }
    entry.generated_by = generated_by(&generated_outputs(root, index), path);
    Ok(entry)
}

/// Walk the root and assemble the tree. Same walker configuration as
/// `hick-search`'s indexer: gitignore honoured even outside a git repository,
/// dotfiles skipped except the root launch configuration and registered project
/// membership manifests. `.hick-cache` and `node_modules` are never entered.
fn file_tree(root: &std::path::Path, index: &super::store::DocIndex) -> (Vec<TreeNode>, bool) {
    let mut top: Vec<TreeNode> = Vec::new();
    let mut documents: Vec<(String, std::path::PathBuf)> = Vec::new();
    let mut count = 0usize;
    let mut truncated = false;
    let retained_entry = super::workspace_entry_authority::retained_tree_entry(root)
        .ok()
        .flatten();
    let launch_config = root.join(crate::launch_profiles::CONFIG);
    let walker = ignore::WalkBuilder::new(root)
        .hidden(false)
        .git_ignore(true)
        // Honour .gitignore files even when the root is not (yet) a git
        // repository — the intent of the file is the same either way.
        .require_git(false)
        .git_global(false)
        .filter_entry(move |entry| {
            if entry.depth() == 0 {
                return true;
            }
            if entry.path() == launch_config {
                return entry.file_type().is_some_and(|kind| kind.is_file());
            }
            #[cfg(windows)]
            {
                use std::os::windows::fs::MetadataExt;
                const FILE_ATTRIBUTE_HIDDEN: u32 = 0x2;
                if entry.metadata().is_ok_and(|meta| meta.file_attributes() & FILE_ATTRIBUTE_HIDDEN != 0) {
                    return false;
                }
            }
            if entry.file_name().as_encoded_bytes().starts_with(b".") {
                return entry.file_type().is_some_and(|kind| kind.is_file())
                    && hick_plugins::has_project_members(std::path::Path::new(entry.file_name()));
            }
            entry.file_name() != "node_modules"
        })
        .build();
    for entry in walker.flatten() {
        let Ok(rel) = entry.path().strip_prefix(root) else {
            continue;
        };
        if rel.as_os_str().is_empty() {
            // The walker yields the root itself first; the tree starts below it.
            continue;
        }
        let file_type = entry.file_type();
        let dir = file_type.is_some_and(|t| t.is_dir());
        if !dir && !file_type.is_some_and(|t| t.is_file()) {
            continue; // broken symlinks and other non-files
        }
        if count >= FILE_TREE_CAP {
            truncated = true;
            break;
        }
        count += 1;
        // Forward slashes even on Windows: the path is a tree key and a
        // display string, not an OS path.
        let rel = rel.to_string_lossy().replace('\\', "/");
        if !dir && rel.ends_with(".md") {
            documents.push((rel.clone(), entry.path().to_path_buf()));
        }
        let retained_document = !dir && retained_entry.as_deref() == Some(rel.as_str());
        insert_tree_node(&mut top, &rel, dir, index, retained_document);
    }
    // Which files the documents in this folder write. Done after the walk so
    // a document is credited with an output that was listed before it.
    let generated = outputs_of(&documents, index);
    mark_generated(&mut top, &generated);
    sort_tree(&mut top);
    (top, truncated)
}

</storycode:copy>
<a id="f-e71b04ae5298-outputs_of"></a>
### `outputs_of`

Output path → the id of the document that writes it, for a set of
documents already located.

<storycode:copy id="f-e71b04ae5298-outputs_of">
/// Output path → the id of the document that writes it, for a set of
/// documents already located.
/// Typed output protection: an arbitrary map cannot mint a root-volume claim.
#[derive(Default)]pub struct GeneratedOutputs{paths:HashMap<String,String>,root_volume:Option<String>}
impl From<HashMap<String,String>> for GeneratedOutputs{fn from(paths:HashMap<String,String>)->Self{Self{paths,root_volume:None}}}
impl std::ops::Deref for GeneratedOutputs{type Target=HashMap<String,String>;fn deref(&self)->&Self::Target{&self.paths}}
fn outputs_of(
    documents: &[(String, std::path::PathBuf)],
    index: &super::store::DocIndex,
) -> GeneratedOutputs {
    let mut generated = HashMap::new();
    let mut root_volume=None;
    for (rel, absolute) in documents {
        let Ok(source) = std::fs::read_to_string(absolute) else {
            continue;
        };
        let Some(id) = index.discover(rel) else {
            continue;
        };
        if super::resource_inputs::declared_volume_folders(index.root(),&std::collections::BTreeMap::from([(rel.clone(),source.clone())])).is_ok_and(|folders|folders.contains("")){root_volume=Some(id.clone());}
        for output in declared_outputs(rel, &source) {
            // First document wins. Two documents writing one file is a
            // conflict the weaver reports; a caller asking "is this
            // generated" does not need to pick a side.
            generated.entry(output).or_insert_with(|| id.clone());
        }
    }
    if let Ok(Some(claims))=super::workspace_entry_authority::positive_entry_claims(index.root()){
        let id=index.add(claims.entry());for path in claims.outputs(){generated.entry(path.clone()).or_insert_with(||id.clone());}for folder in claims.volumes(){generated.entry(format!("{folder}/")).or_insert_with(||id.clone());}if claims.root_volume(){root_volume=Some(id);}
    }
    GeneratedOutputs{paths:generated,root_volume}
}

</storycode:copy>
<a id="f-e71b04ae5298-generated_outputs"></a>
### `generated_outputs`

Every generated file under `root`, and which document writes it.
The folder tree gets this from its own walk; find-and-replace needs the
same answer without one, to refuse a write that the next weave would undo.

<storycode:copy id="f-e71b04ae5298-generated_outputs">
/// Every generated file under `root`, and which document writes it.
///
/// The folder tree gets this from its own walk; find-and-replace needs the
/// same answer without one, to refuse a write that the next weave would undo.
pub fn generated_outputs(
    root: &std::path::Path,
    index: &super::store::DocIndex,
) -> GeneratedOutputs {
    let mut documents = Vec::new();
    let walker = ignore::WalkBuilder::new(root)
        .hidden(true)
        .git_ignore(true)
        .require_git(false)
        .git_global(false)
        .filter_entry(|e| e.file_name() != ".hick-cache" && e.file_name() != "node_modules")
        .build();
    for entry in walker.flatten() {
        if !entry.file_type().is_some_and(|t| t.is_file()) {
            continue;
        }
        let Ok(rel) = entry.path().strip_prefix(root) else {
            continue;
        };
        let rel = rel.to_string_lossy().replace('\\', "/");
        if rel.ends_with(".md") {
            documents.push((rel, entry.path().to_path_buf()));
        }
    }
    outputs_of(&documents, index)
}

</storycode:copy>
<a id="f-e71b04ae5298-join_under"></a>
### `join_under`

The files a document DECLARES it writes: its `weave` target and the path
of every `hick:file` block.
Read from the source with a regex rather than by weaving. Weaving every
document in the folder would be correct and far too slow for a listing
that refetches whenever the window regains focus — and what this is used
for (do not offer to adopt a file that is already generated; open it as
the generated thing it is) degrades safely if it is ever wrong.
Which means the honest boundary is: a path built from a variable
(`path="{{name}}.rs"`) is not recognised here. Such a file keeps behaving
the way every generated file did before this existed.
One declared path, joined onto the document's directory and normalised
into a tree key.
`None` for a path built from a variable: the tree cannot know what it will
be, and neither can anything reading the source instead of weaving it.

<storycode:copy id="f-e71b04ae5298-join_under">
/// The files a document DECLARES it writes: its `weave` target and the path
/// of every `hick:file` block.
///
/// Read from the source with a regex rather than by weaving. Weaving every
/// document in the folder would be correct and far too slow for a listing
/// that refetches whenever the window regains focus — and what this is used
/// for (do not offer to adopt a file that is already generated; open it as
/// the generated thing it is) degrades safely if it is ever wrong.
///
/// Which means the honest boundary is: a path built from a variable
/// (`path="{{name}}.rs"`) is not recognised here. Such a file keeps behaving
/// the way every generated file did before this existed.
/// One declared path, joined onto the document's directory and normalised
/// into a tree key.
///
/// `None` for a path built from a variable: the tree cannot know what it will
/// be, and neither can anything reading the source instead of weaving it.
pub(crate) fn join_under(dir: &str, value: &str) -> Option<String> {
    let value = value.trim();
    if value.is_empty() || value.contains("{{") {
        return None;
    }
    let joined = if dir.is_empty() {
        value.to_string()
    } else {
        format!("{dir}/{value}")
    };
    // Normalise `a/./b` and `a/b/../c` so the key matches a tree path.
    let mut parts: Vec<&str> = Vec::new();
    for part in joined.split('/') {
        match part {
            "" | "." => {}
            ".." => {
                parts.pop();
            }
            other => parts.push(other),
        }
    }
    Some(parts.join("/"))
}

</storycode:copy>
<a id="f-e71b04ae5298-declared_outputs"></a>
### `declared_outputs`

A resource proposal must not overwrite a declared output merely because its
owner uses another namespace prefix or single quoted attributes. Parse complete
documents with the language parser before collecting literal output declarations.
This also keeps fenced examples and raw entry payloads from claiming files or
pretending a volume was ingested. These are static declarations: this reader does
not run cells, resolve dynamic paths or establish complete project ownership.
During incomplete typing, retain the earlier conservative pattern claims rather
than silently removing an existing guard. That fallback may overclaim malformed
source; the compiler-backed resource analysis remains the stronger check.

<storycode:copy id="f-e71b04ae5298-declared_outputs">
pub(crate) fn declared_outputs(doc_rel: &str, source: &str) -> Vec<String> {
    let dir = doc_rel.rsplit_once('/').map(|(d, _)| d).unwrap_or("");
    let join = |value: &str| -> Option<String> { join_under(dir, value) };

    // Valid documents use the same tag boundaries and namespace binding as
    // the language. Literal examples must not grant or suppress ownership.
    if let Ok(document) = hick_lang::parse(source) {
        let mut out = Vec::new();
        if let Some(value) = document.weave_path.as_deref()
            && value.trim() != hick_lang::WEAVE_NONE
            && let Some(path) = join(value)
        {
            out.push(path);
        }
        let tags = document.all_tags();
        let ingested = tags.iter().any(|tag| tag.name == "ingested");
        for tag in tags {
            match tag.name.as_str() {
                "file" => {
                    if let Some(path) = tag.get_attribute("path").and_then(join) {
                        out.push(path);
                    }
                }
                "volume" if !ingested => {
                    if let Some(path) = tag.get_attribute("output").and_then(join)
                        && !path.is_empty()
                    {
                        out.push(format!("{path}/"));
                    }
                }
                _ => {}
            }
        }
        return out;
    }
    // Keep the legacy conservative claims while an incomplete document is
    // being typed. This fallback is not compiler or execution evidence.
    let mut out = Vec::new();
    for capture in WEAVE_ATTR.captures_iter(source) {
        // `weave="none"` is the opt-out, not a file called `none`.
        if capture[1].trim() == hick_lang::WEAVE_NONE {
            continue;
        }
        if let Some(path) = join(&capture[1]) {
            out.push(path);
        }
    }
    // Markdown source is the document itself, not a generated output.
    for capture in FILE_PATH_ATTR.captures_iter(source) {
        if let Some(path) = join(&capture[1]) {
            out.push(path);
        }
    }
    // A volume's output is a directory, recorded with a trailing `/` so a
    // lookup can tell "this exact file" from "anything under here".
    //
    // Except once the document has INGESTED that volume. Ingest is the moment
    // the bytes stop being a flush and start being the document's own
    // `hick:file` blocks — which the pattern above already found, one path at
    // a time — and the volume is no longer flushed as a pipeline output at
    // all. Claiming the directory anyway would mark a whole tree as written
    // by a cell that no longer writes it.
    let ingested = source.contains("<hick:ingested");
    for capture in VOLUME_OUTPUT_ATTR.captures_iter(source) {
        if ingested {
            break;
        }
        if let Some(path) = join(&capture[1])
            && !path.is_empty()
        {
            out.push(format!("{path}/"));
        }
    }
    out
}

</storycode:copy>
<a id="f-e71b04ae5298-generated_by"></a>
### `generated_by`

Which document generates `path`, if any.
An exact key is a `weave` target or a `hick:file`. A key ending in `/` is
a volume's output directory, and claims everything beneath it — so this
falls back to walking the path's ancestors. Longest prefix wins, so a
narrow volume nested inside a wider one is reported as the one that
actually wrote the file.

<storycode:copy id="f-e71b04ae5298-generated_by">
/// Which document generates `path`, if any.
///
/// An exact key is a `weave` target or a `hick:file`. A key ending in `/` is
/// a volume's output directory, and claims everything beneath it — so this
/// falls back to walking the path's ancestors. Longest prefix wins, so a
/// narrow volume nested inside a wider one is reported as the one that
/// actually wrote the file.
pub fn generated_by(generated: &GeneratedOutputs, path: &str) -> Option<String> {
    if let Some(doc) = generated.get(path) {
        return Some(doc.clone());
    }
    let mut best: Option<(usize, &String)> = None;
    for (key, doc) in &generated.paths {
        let Some(dir) = key.strip_suffix('/') else {
            continue;
        };
        if path.starts_with(dir)
            && path.as_bytes().get(dir.len()) == Some(&b'/')
            && best.is_none_or(|(len, _)| dir.len() > len)
        {
            best = Some((dir.len(), doc));
        }
    }
    best.map(|(_, doc)| doc.clone()).or_else(||if super::resource_changes::validate_path(path).is_ok(){generated.root_volume.clone()}else{None})
}

</storycode:copy>
<a id="f-e71b04ae5298-mark_held"></a>
### `mark_held`

Stamp `diverged` onto every node whose disk bytes are not the document's.

<storycode:copy id="f-e71b04ae5298-mark_held">
/// Stamp `diverged` onto every node whose disk bytes are not the document's.
fn mark_held(nodes: &mut [TreeNode], held: &HashMap<String, super::DivergedOutput>) {
    for node in nodes {
        if !node.dir
            && let Some(diverged) = held.get(&node.path)
        {
            node.diverged = Some(diverged.reason.clone());
        }
        if let Some(children) = node.children.as_mut() {
            mark_held(children, held);
        }
    }
}

</storycode:copy>
<a id="f-e71b04ae5298-diverged_outputs"></a>
### `diverged_outputs`

`GET /api/outputs/diverged` — every produced file whose disk bytes are
not what its document produces: why, and the versions a merge needs. See
`docs/guarantees/authoring/an-output-that-cannot-be-carried-back-is-held.md`.

<storycode:copy id="f-e71b04ae5298-diverged_outputs">
/// `GET /api/outputs/diverged` — every produced file whose disk bytes are
/// not what its document produces: why, and the versions a merge needs. See
/// `docs/guarantees/authoring/an-output-that-cannot-be-carried-back-is-held.md`.
pub async fn diverged_outputs(State(state): State<LocalState>) -> Json<Value> {
    let held = state.held.lock().expect("held outputs").clone();
    Json(json!({ "diverged": held }))
}

</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-13"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-13">
pub use super::output_resolution::{regenerate_output, resolve_output};

</storycode:copy>
<a id="f-e71b04ae5298-mark_generated"></a>
### `mark_generated`

Stamp `generated_by` onto every node whose path a document writes.

<storycode:copy id="f-e71b04ae5298-mark_generated">
/// Stamp `generated_by` onto every node whose path a document writes.
fn mark_generated(nodes: &mut [TreeNode], generated: &GeneratedOutputs) {
    for node in nodes {
        if !node.dir && node.doc_id.is_none() {
            node.generated_by = generated_by(generated, &node.path);
        }
        if let Some(children) = node.children.as_mut() {
            mark_generated(children, generated);
        }
    }
}

</storycode:copy>
<a id="f-e71b04ae5298-insert_tree_node"></a>
### `insert_tree_node`

Place one walked entry. The walker yields a directory before its contents,
so ancestors already exist; they are still created on demand so a missed
parent can never panic the listing.

<storycode:copy id="f-e71b04ae5298-insert_tree_node">
/// Place one walked entry. The walker yields a directory before its contents,
/// so ancestors already exist; they are still created on demand so a missed
/// parent can never panic the listing.
fn insert_tree_node(
    top: &mut Vec<TreeNode>,
    rel: &str,
    dir: bool,
    index: &super::store::DocIndex,
    retained_document: bool,
) {
    let mut siblings = top;
    let mut parts = rel.split('/').peekable();
    let mut prefix = String::new();
    while let Some(part) = parts.next() {
        if !prefix.is_empty() {
            prefix.push('/');
        }
        prefix.push_str(part);
        if parts.peek().is_none() {
            // New project documents register as they appear. Runtime files
            // stay openable through explicit file actions without joining
            // the project graph just because a tree listing encountered them.
            let doc_id = if retained_document {
                Some(index.add(rel))
            } else {
                (!dir && rel.ends_with(".md")).then(|| index.discover(rel)).flatten()
            };
            siblings.push(TreeNode {
                name: part.to_string(),
                path: prefix.clone(),
                dir,
                language: if dir {
                    None
                } else if retained_document {
                    Some("markdown")
                } else {
                    hick_plugins::routing::language_id(rel)
                },
                doc_id,
                project_members: !dir && hick_plugins::has_project_members(std::path::Path::new(rel)),
                project_packages: !dir && hick_plugins::has_project_packages(std::path::Path::new(rel)),
                project_profile: !dir && hick_plugins::project_profiler(std::path::Path::new(rel)).is_some(),
                generated_by: None,
                diverged: None,
                children: dir.then(Vec::new),
            });
            return;
        }
        let pos = siblings
            .iter()
            .position(|n| n.dir && n.name == part)
            .unwrap_or_else(|| {
                siblings.push(TreeNode {
                    name: part.to_string(),
                    path: prefix.clone(),
                    dir: true,
                    language: None,
                    doc_id: None,
                    project_members: false,
                    project_packages: false,
                    project_profile: false,
                    generated_by: None,
                    diverged: None,
                    children: Some(Vec::new()),
                });
                siblings.len() - 1
            });
        siblings = siblings[pos]
            .children
            .as_mut()
            .expect("directory nodes always carry children");
    }
}
</storycode:copy>
<a id="f-e71b04ae5298-sort_tree"></a>
### `sort_tree`

Directories first, then files, both case-insensitive alphabetical — the
order every file pane a user has ever seen puts them in.

<storycode:copy id="f-e71b04ae5298-sort_tree">
/// Directories first, then files, both case-insensitive alphabetical — the
/// order every file pane a user has ever seen puts them in.
fn sort_tree(nodes: &mut [TreeNode]) {
    nodes.sort_by(|a, b| {
        b.dir
            .cmp(&a.dir)
            .then_with(|| a.name.to_lowercase().cmp(&b.name.to_lowercase()))
    });
    for node in nodes {
        if let Some(children) = &mut node.children {
            sort_tree(children);
        }
    }
}

</storycode:copy>
<a id="f-e71b04ae5298-get_context"></a>
### `get_context`

`GET /api/docs/:id/context` — context provenance: every run of lines an
agent wrote in this document, with what was in front of the model when it
wrote them, derived from the session files near the document. A second
provenance beside the weave's lineage; the app draws it as its own family
of ribbons and never the same way (`docs/specs/freeform/three-provenances.md`).

<storycode:copy id="f-e71b04ae5298-get_context">
/// `GET /api/docs/:id/context` — context provenance: every run of lines an
/// agent wrote in this document, with what was in front of the model when it
/// wrote them, derived from the session files near the document. A second
/// provenance beside the weave's lineage; the app draws it as its own family
/// of ribbons and never the same way (`docs/specs/freeform/three-provenances.md`).
pub async fn get_context(
    State(state): State<LocalState>,
    Path(id): Path<String>,
) -> ApiResult<Json<Value>> {
    let path = state
        .index
        .absolute(&id)
        .ok_or_else(|| ApiError::not_found(format!("no document with id {id}")))?;
    let source = std::fs::read_to_string(&path)
        .map_err(|e| ApiError::not_found(format!("cannot read {}: {e}", path.display())))?;
    let root = state.index.root().canonicalize()
        .map_err(|e| ApiError::internal(format!("cannot read workspace root: {e}")))?;
    let writes = tokio::task::spawn_blocking(move || {
        use hickory_agent::context::workspace_context_for_document;
        workspace_context_for_document(&root, &path, &source)
            .into_iter()
            .filter_map(|mut entry| {
                let write = &mut entry.write;
                write.session = std::path::Path::new(&write.session).strip_prefix(&root).ok()?.to_str()?.to_owned();
                write.immediate_prompt = mounted_prompt(&root, write.immediate_prompt.take());
                write.branch_prompt = mounted_prompt(&root, write.branch_prompt.take());
                write.originating_goal = mounted_prompt(&root, write.originating_goal.take());
                Some(entry)
            })
            .collect::<Vec<_>>()
    })
    .await
    .map_err(|e| ApiError::internal(format!("context derivation failed: {e}")))?;
    Ok(Json(json!({ "writes": writes })))
}

fn mounted_prompt(
    root: &std::path::Path,
    prompt: Option<hickory_agent::context::PromptRef>,
) -> Option<hickory_agent::context::PromptRef> {
    let mut prompt = prompt?;
    prompt.session = std::path::Path::new(&prompt.session).strip_prefix(root).ok()?.to_str()?.to_owned();
    Some(prompt)
}

</storycode:copy>
<a id="f-e71b04ae5298-get_cites"></a>
### `get_cites`

`GET /api/docs/:id/cites` — declared provenance: every `cites=` in the
document and what it resolves to, paths root-relative. The author's
assertion, drawn by the app as one.

<storycode:copy id="f-e71b04ae5298-get_cites">
/// `GET /api/docs/:id/cites` — declared provenance: every `cites=` in the
/// document and what it resolves to, paths root-relative. The author's
/// assertion, drawn by the app as one.
pub async fn get_cites(
    State(state): State<LocalState>,
    Path(id): Path<String>,
) -> ApiResult<Json<Value>> {
    let path = state
        .index
        .absolute(&id)
        .ok_or_else(|| ApiError::not_found(format!("no document with id {id}")))?;
    let source = std::fs::read_to_string(&path)
        .map_err(|e| ApiError::not_found(format!("cannot read {}: {e}", path.display())))?;
    let root = state.index.root().to_path_buf();
    let rel = |p: &str| -> String {
        let pb = std::path::Path::new(p);
        let canon = pb.canonicalize().unwrap_or_else(|_| pb.to_path_buf());
        canon
            .strip_prefix(&root)
            .map(|q| q.display().to_string())
            .unwrap_or_else(|_| p.to_string())
    };
    let cites = crate::declared_cites(&path, &source)
        .map_err(|e| ApiError::internal(format!("resolving cites: {e:#}")))?
        .into_iter()
        .map(|mut c| {
            c.from.path = rel(&c.from.path);
            for t in &mut c.to {
                t.path = rel(&t.path);
            }
            c
        })
        .collect::<Vec<_>>();
    Ok(Json(json!({ "cites": cites })))
}

</storycode:copy>
<a id="f-e71b04ae5298-use_declaration-14"></a>
### `use_declaration`

<storycode:copy id="f-e71b04ae5298-use_declaration-14">
pub use super::sessions::session_view;

</storycode:copy>
<a id="f-e71b04ae5298-RunRequest"></a>
### `RunRequest`

<storycode:copy id="f-e71b04ae5298-RunRequest">
// ---------------------------------------------------------------------------
// Running
// ---------------------------------------------------------------------------

#[derive(Deserialize, Default)]
pub struct RunRequest {
    #[serde(default)]
    pub expected_source_hash: Option<String>,
    #[serde(default)]
    pub cells: Option<Vec<String>>,
}

</storycode:copy>
<a id="f-e71b04ae5298-run_doc"></a>
### `run_doc`

`POST /api/docs/:id/run` — execute for real, streaming events on the run
channel.

<storycode:copy id="f-e71b04ae5298-run_doc">
/// `POST /api/docs/:id/run` — execute for real, streaming events on the run
/// channel.
pub async fn run_doc(
    State(state): State<LocalState>,
    Path(id): Path<String>,
    body: Option<Json<RunRequest>>,
) -> ApiResult<(StatusCode, Json<Value>)> {
    let request = body.map(|body| body.0).unwrap_or_default();
    let run_id = state
        .start_run_selected(&id, false, request.expected_source_hash, request.cells)
        .await?;
    Ok((StatusCode::ACCEPTED, Json(json!({ "run_id": run_id }))))
}

</storycode:copy>
<a id="f-e71b04ae5298-check_doc"></a>
### `check_doc`

`POST /api/docs/:id/check` — verify without writing outputs.

<storycode:copy id="f-e71b04ae5298-check_doc">
/// `POST /api/docs/:id/check` — verify without writing outputs.
pub async fn check_doc(
    State(state): State<LocalState>,
    Path(id): Path<String>,
    body: Option<Json<RunRequest>>,
) -> ApiResult<(StatusCode, Json<Value>)> {
    let request = body.map(|body| body.0).unwrap_or_default();
    let run_id = state
        .start_run_selected(&id, true, request.expected_source_hash, request.cells)
        .await?;
    Ok((StatusCode::ACCEPTED, Json(json!({ "run_id": run_id }))))
}

</storycode:copy>
<a id="f-e71b04ae5298-get_run"></a>
### `get_run`

<storycode:copy id="f-e71b04ae5298-get_run">
/// `GET /api/runs/:id`
pub async fn get_run(
    State(state): State<LocalState>,
    Path(run_id): Path<String>,
) -> ApiResult<Json<Value>> {
    let record: RunRecord = state
        .runs
        .lock()
        .unwrap()
        .get(&run_id)
        .cloned()
        .ok_or_else(|| ApiError::not_found("no such run in this session"))?;
    Ok(Json(json!({
        "id": run_id,
        "document": record.document,
        "status": record.status,
        "started_at": record.started_at,
        "source_hash": record.source_hash,
        "requested_source_hash": record.requested_source_hash,
        "error": record.error,
        "blocks": record.blocks,
    })))
}

</storycode:copy>
<a id="f-e71b04ae5298-executor"></a>
### `executor`

Static answers
`GET /api/executor` — which backend this session runs on. The web app shows
it, and in a shared session it is the difference between "sandboxed" and
"as the host".

<storycode:copy id="f-e71b04ae5298-executor">
// ---------------------------------------------------------------------------
// Static answers
// ---------------------------------------------------------------------------

/// `GET /api/executor` — which backend this session runs on. The web app shows
/// it, and in a shared session it is the difference between "sandboxed" and
/// "as the host".
pub async fn executor(State(state): State<LocalState>) -> Json<Value> {
    Json(json!({ "kind": state.executor_kind(), "images": Value::Null }))
}

</storycode:copy>
<a id="f-e71b04ae5298-SearchParams"></a>
### `SearchParams`

<storycode:copy id="f-e71b04ae5298-SearchParams">
#[derive(Deserialize)]
pub struct SearchParams {
    q: String,
    #[serde(default = "default_search_k")]
    k: usize,
}

</storycode:copy>
<a id="f-e71b04ae5298-default_search_k"></a>
### `default_search_k`

<storycode:copy id="f-e71b04ae5298-default_search_k">
fn default_search_k() -> usize {
    12
}

</storycode:copy>
<a id="f-e71b04ae5298-search"></a>
### `search`

`GET /api/search?q=…&k=…` — project-wide search over the served folder.
Lexical (BM25) always; semantic as well when the project has an embedding
model installed (`hick search --install-model`). The response says which,
so the client can offer the upgrade instead of silently ranking worse.

<storycode:copy id="f-e71b04ae5298-search">
/// `GET /api/search?q=…&k=…` — project-wide search over the served folder.
///
/// Lexical (BM25) always; semantic as well when the project has an embedding
/// model installed (`hick search --install-model`). The response says which,
/// so the client can offer the upgrade instead of silently ranking worse.
pub async fn search(
    State(state): State<LocalState>,
    Query(params): Query<SearchParams>,
) -> ApiResult<Json<Value>> {
    let query = params.q.trim().to_string();
    if query.is_empty() {
        return Err(ApiError::bad_request(
            "the search query q= must not be empty",
        ));
    }
    let k = params.k.clamp(1, 50);
    let root = state.index.root().to_path_buf();
    let shared = state.search.clone();
    // Index refresh and embedding are CPU work; keep them off the runtime.
    let (semantic, hits) = tokio::task::spawn_blocking(move || -> anyhow::Result<_> {
        let mut slot = shared.lock().expect("search mutex poisoned");
        // Build once; after that only re-walk for changed files. If a model
        // was installed since the engine was built, rebuild to pick it up.
        let rebuild = match slot.as_ref() {
            None => true,
            Some(engine) => !engine.semantic() && hick_search::model_available(&root),
        };
        if rebuild {
            *slot = Some(hick_search::SearchEngine::open(&root)?);
        } else if let Some(engine) = slot.as_mut() {
            engine.refresh()?;
        }
        let engine = slot.as_ref().expect("just built");
        let hits = engine.search(&query, k);
        Ok((engine.semantic(), hits))
    })
    .await
    .map_err(|e| ApiError::internal(format!("search task failed: {e}")))?
    .map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;

    Ok(Json(json!({ "semantic": semantic, "hits": hits })))
}

</storycode:copy>
<a id="f-e71b04ae5298-health"></a>
### `health`

<storycode:copy id="f-e71b04ae5298-health">
/// `GET /api/health`
pub async fn health(State(state): State<LocalState>) -> Json<Value> {
    Json(json!({ "ok": true, "executor": state.executor_kind(), "db": false }))
}

</storycode:copy>
<a id="f-e71b04ae5298-keys_listing"></a>
### `keys_listing`

Settings: LLM provider keys
The listing both key routes answer with. Key material never crosses the
wire: `configured` and a masked fragment (first 4 + last 2 characters at
most, nothing for short keys) are all the Settings page needs to render
"a key is installed" — the user already has the value; they got it from
the vendor.
`configured` counts the environment too, store first — the same
precedence the agent route resolves with — so the page tells the truth
about whether the agent would run, not just about this one file.

<storycode:copy id="f-e71b04ae5298-keys_listing">
// ---------------------------------------------------------------------------
// Settings: LLM provider keys
// ---------------------------------------------------------------------------

/// The listing both key routes answer with. Key material never crosses the
/// wire: `configured` and a masked fragment (first 4 + last 2 characters at
/// most, nothing for short keys) are all the Settings page needs to render
/// "a key is installed" — the user already has the value; they got it from
/// the vendor.
///
/// `configured` counts the environment too, store first — the same
/// precedence the agent route resolves with — so the page tells the truth
/// about whether the agent would run, not just about this one file.
fn keys_listing(store: &hickory_agent::KeyStore) -> Value {
    let providers: Vec<Value> = hickory_agent::ProviderSelection::all()
        .into_iter()
        .map(|sel| {
            let key = store.key_for(sel.name()).or_else(|| {
                std::env::var(sel.key_env())
                    .ok()
                    .filter(|k| !k.trim().is_empty())
            });
            json!({
                "id": sel.name(),
                "label": sel.label(),
                "configured": key.is_some(),
                "masked": key.as_deref().map(hickory_agent::masked_key),
            })
        })
        .collect();
    json!({ "providers": providers })
}
</storycode:copy>
<a id="f-e71b04ae5298-get_settings_keys"></a>
### `get_settings_keys`

`GET /api/settings/keys` — every provider, whether a key is configured,
and a masked fragment. Never the key itself.

<storycode:copy id="f-e71b04ae5298-get_settings_keys">
/// `GET /api/settings/keys` — every provider, whether a key is configured,
/// and a masked fragment. Never the key itself.
pub async fn get_settings_keys(State(state): State<LocalState>) -> Json<Value> {
    let store = state.keys.store.read().expect("key store lock poisoned");
    Json(keys_listing(&store))
}
</storycode:copy>
<a id="f-e71b04ae5298-put_settings_keys"></a>
### `put_settings_keys`

`PUT /api/settings/keys` — set or clear keys for the named providers
only: `{"anthropic": "sk-new", "openai": null}`. Everything is validated
before anything is applied, the file is persisted (0600 on Unix), and the
in-memory store is swapped so the next agent turn uses the new key with
no restart. Answers the same listing `GET` does.

<storycode:copy id="f-e71b04ae5298-put_settings_keys">
/// `PUT /api/settings/keys` — set or clear keys for the named providers
/// only: `{"anthropic": "sk-new", "openai": null}`. Everything is validated
/// before anything is applied, the file is persisted (0600 on Unix), and the
/// in-memory store is swapped so the next agent turn uses the new key with
/// no restart. Answers the same listing `GET` does.
pub async fn put_settings_keys(
    State(state): State<LocalState>,
    Json(body): Json<Value>,
) -> ApiResult<Json<Value>> {
    let Value::Object(entries) = body else {
        return Err(ApiError::bad_request(
            "the body must be a JSON object mapping provider ids to a key string \
             (to set) or null (to clear), e.g. {\"anthropic\": \"sk-…\"}",
        ));
    };
    // Stage on a copy so a bad entry — or a failed write — changes nothing:
    // the live store never holds half of a rejected request.
    let mut staged = state
        .keys
        .store
        .read()
        .expect("key store lock poisoned")
        .clone();
    for (id, value) in &entries {
        let key = match value {
            Value::Null => None,
            Value::String(s) => Some(s.clone()),
            // Deliberately vague about the value: it may be a mistyped key,
            // and an error body is a thing that gets pasted into bug reports.
            _ => {
                return Err(ApiError::bad_request(format!(
                    "the value for {id:?} must be a key string, or null to clear it"
                )));
            }
        };
        staged
            .set(id, key)
            .map_err(|e| ApiError::bad_request(format!("{e:#}")))?;
    }
    if let Some(path) = &state.keys.path {
        // The error carries the path and the OS failure, never key material.
        staged.save(path).map_err(|e| {
            ApiError::internal(format!(
                "could not save the key file: {e:#}. Check that the directory is \
                 writable and the disk is not full; the keys were not changed."
            ))
        })?;
    }
    let listing = keys_listing(&staged);
    *state.keys.store.write().expect("key store lock poisoned") = staged;
    Ok(Json(listing))
}
</storycode:copy>
<a id="f-e71b04ae5298-ui_listing"></a>
### `ui_listing`

What GET and PUT `/api/settings/ui` both answer.

<storycode:copy id="f-e71b04ae5298-ui_listing">
/// What GET and PUT `/api/settings/ui` both answer.
fn ui_listing(store: &crate::serve::UiStore) -> Value {
    json!({
        "window_title": store.window_title,
        "format_on_save": store.format_on_save,
        "retain_unsaved_saved_files": store.retain_unsaved_saved_files,
        "keymap": store.keymap,
        "native_accelerators": store.native_accelerators,
    })
}
</storycode:copy>
<a id="f-e71b04ae5298-get_settings_ui"></a>
### `get_settings_ui`

`GET /api/settings/ui` — the UI settings: the custom window title, or
null for the default. Mirrors `/api/settings/keys`.

<storycode:copy id="f-e71b04ae5298-get_settings_ui">
/// `GET /api/settings/ui` — the UI settings: the custom window title, or
/// null for the default. Mirrors `/api/settings/keys`.
pub async fn get_settings_ui(State(state): State<LocalState>) -> Json<Value> {
    let store = state.ui.store.read().expect("ui settings lock poisoned");
    Json(ui_listing(&store))
}
</storycode:copy>
<a id="f-e71b04ae5298-put_settings_ui"></a>
### `put_settings_ui`

`PUT /api/settings/ui` — set or clear the custom window title:
`{"window_title": "My Notes"}` or `{"window_title": null}`. Everything is
validated before anything is applied, the file is persisted (`ui.json`
beside `llm-keys.json`), and the in-memory store is swapped so the page's
next read sees the new value with no restart. Answers the same listing
`GET` does. (The NATIVE window title is read from the file at the next
desktop launch; live native updates are out of scope — see
apps/desktop/src-tauri/src/lib.rs.)

<storycode:copy id="f-e71b04ae5298-put_settings_ui">
/// `PUT /api/settings/ui` — set or clear the custom window title:
/// `{"window_title": "My Notes"}` or `{"window_title": null}`. Everything is
/// validated before anything is applied, the file is persisted (`ui.json`
/// beside `llm-keys.json`), and the in-memory store is swapped so the page's
/// next read sees the new value with no restart. Answers the same listing
/// `GET` does.
pub async fn put_settings_ui(
    State(state): State<LocalState>,
    Json(body): Json<Value>,
) -> ApiResult<Json<Value>> {
    let Value::Object(entries) = body else {
        return Err(ApiError::bad_request(
            "the body must be a JSON object, e.g. {\"window_title\": \"My Notes\"} \
             to set a custom window title or {\"window_title\": null} to clear it",
        ));
    };
    // Stage on a copy so a bad entry — or a failed write — changes nothing.
    let mut staged = state
        .ui
        .store
        .read()
        .expect("ui settings lock poisoned")
        .clone();
    for (field, value) in &entries {
        match (field.as_str(), value) {
            ("window_title", Value::Null) => staged.window_title = None,
            ("window_title", Value::String(s)) => {
                let trimmed = s.trim();
                staged.window_title = (!trimmed.is_empty()).then(|| trimmed.to_string());
            }
            ("window_title", _) => {
                return Err(ApiError::bad_request(
                    "window_title must be a string, or null to clear it",
                ));
            }
            ("format_on_save", Value::Bool(on)) => staged.format_on_save = *on,
            ("format_on_save", _) => {
                return Err(ApiError::bad_request(
                    "format_on_save must be true or false",
                ));
            }
            ("retain_unsaved_saved_files", Value::Bool(on)) => {
                staged.retain_unsaved_saved_files = *on
            }
            ("retain_unsaved_saved_files", _) => {
                return Err(ApiError::bad_request(
                    "retain_unsaved_saved_files must be true or false",
                ));
            }
            ("keymap", Value::Null) => staged.keymap = None,
            ("keymap", v @ Value::Object(_)) => staged.keymap = Some(v.clone()),
            ("keymap", _) => {
                return Err(ApiError::bad_request(
                    "keymap must be an object ({\"profile\": …, \"overrides\": {…}}), or null to reset",
                ));
            }
            ("native_accelerators", Value::Object(map)) => {
                let mut next = std::collections::BTreeMap::new();
                for (id, accel) in map {
                    match accel {
                        Value::String(a) if !a.trim().is_empty() => {
                            next.insert(id.clone(), a.trim().to_string());
                        }
                        Value::Null | Value::String(_) => {}
                        _ => {
                            return Err(ApiError::bad_request(format!(
                                "native_accelerators[{id:?}] must be a string like \"CmdOrCtrl+S\", or null"
                            )));
                        }
                    }
                }
                staged.native_accelerators = next;
            }
            ("native_accelerators", _) => {
                return Err(ApiError::bad_request(
                    "native_accelerators must be an object of menu id → accelerator",
                ));
            }
            (other, _) => {
                return Err(ApiError::bad_request(format!(
                    "unknown UI setting {other:?}; the settings are \"window_title\", \
                     \"format_on_save\", \"retain_unsaved_saved_files\", \"keymap\" and \
                     \"native_accelerators\""
                )));
            }
        }
    }
    if let Some(path) = &state.ui.path {
        staged.save(path).map_err(|e| {
            ApiError::internal(format!(
                "could not save the UI settings file: {e:#}. Check that the \
                 directory is writable and the disk is not full; the settings \
                 were not changed."
            ))
        })?;
    }

    let listing = ui_listing(&staged);
    *state.ui.store.write().expect("ui settings lock poisoned") = staged;
    Ok(Json(listing))
}

</storycode:copy>
<a id="f-e71b04ae5298-Shared"></a>
### `Shared`

Arc-friendly alias used by the router module.

<storycode:copy id="f-e71b04ae5298-Shared">
/// Arc-friendly alias used by the router module.
pub type Shared = Arc<LocalState>;

</storycode:copy>
<a id="f-e71b04ae5298-tree_tests"></a>
### `tree_tests`

<storycode:copy id="f-e71b04ae5298-tree_tests">
#[cfg(test)]
#[path = "api/tests/tree_tests.rs"]
mod tree_tests;

</storycode:copy>
<a id="f-e71b04ae5298-BlameParams"></a>
### `BlameParams`

<storycode:copy id="f-e71b04ae5298-BlameParams">
// ---------------------------------------------------------------------------
// Blame
// ---------------------------------------------------------------------------

#[derive(Deserialize)]
pub struct BlameParams {
    pub path: String,
    #[serde(default)]
    pub recorded_only: bool,
    #[serde(default)]
    pub instruction_trace: bool,
}

</storycode:copy>
<a id="f-e71b04ae5298-blame"></a>
### `blame`

`GET /api/blame?path=…` — who last touched each line.
One `git blame` for the whole file, never one per line: a thousand-line
file would otherwise fork a thousand processes to fill a column that is
off by default.
A folder that is not a repository, a file that is untracked, a machine
with no git — all answer `{"lines": []}` rather than an error. The column
is an optional annotation; refusing to open a file because its history is
unavailable would be absurd.

The editor requests the recorded-only reading after opening the text. Session
write fingerprints identify complete lines. Conversation roles identify exact
body spans, even when two roles share a line. Count each origin independently
and return UTF-16 ranges for the agent text, bound to the saved bytes by their
SHA-256. This route skips Git blame, whose commit identities cannot establish
whether a human or an agent wrote a line.

Inspection may request instruction candidates in the same saved-source
snapshot, for plain files as well as literate documents. Keep their session
anchors project-relative and mark overlaps as ambiguous. A branch opening
prompt is reported in its own field. The originating goal requires a recorded
assignment on the current branch.

<storycode:copy id="f-e71b04ae5298-blame">
/// `GET /api/blame?path=…` — who last touched each line.
///
/// One `git blame` for the whole file, never one per line: a thousand-line
/// file would otherwise fork a thousand processes to fill a column that is
/// off by default.
///
/// A folder that is not a repository, a file that is untracked, a machine
/// with no git — all answer `{"lines": []}` rather than an error. The column
/// is an optional annotation; refusing to open a file because its history is
/// unavailable would be absurd.
pub async fn blame(
    State(state): State<LocalState>,
    Query(params): Query<BlameParams>,
) -> ApiResult<Json<Value>> {
    let root = state.index.root().to_path_buf();
    // Bounds-checked the same way every other path parameter is: relative, no
    // `..`, inside the folder.
    if params.path.is_empty()
        || params.path.starts_with('/')
        || params.path.split('/').any(|part| part == "..")
    {
        return Err(ApiError::bad_request(format!(
            "{} is not a path inside this folder",
            params.path
        )));
    }
    let rel = std::path::PathBuf::from(&params.path);
    if params.recorded_only {
        let authorship = tokio::task::spawn_blocking(move || {
            let root = root.canonicalize().ok()?;
            let path = root.join(rel).canonicalize().ok()?;
            if !path.starts_with(&root) || !path.is_file() {
                return None;
            }
            let source = std::fs::read_to_string(&path).ok()?;
            Some(recorded_authorship(&root, &path, &source, params.instruction_trace))
        })
        .await
        .map_err(|e| ApiError::internal(format!("the authorship task failed: {e}")))?;
        return Ok(Json(json!({ "path": params.path, "authorship": authorship })));
    }
    let lines = tokio::task::spawn_blocking(move || {
        let mut lines: Vec<Value> = crate::agent_lineage::blame_file(&root, &rel).into_iter()
            .filter_map(|line| serde_json::to_value(line).ok()).collect();
        let path = root.join(&rel);
        let confined = path.canonicalize().ok().zip(root.canonicalize().ok())
            .is_some_and(|(path, root)| path.starts_with(root));
        if confined && let Ok(source) = std::fs::read_to_string(&path) {
            // Reuse strong session-write fingerprints, never guess origin from an author name.
            let mut ranges: Vec<(usize, usize, &str, &str)> = hickory_agent::context::context_for_document(&path, &source)
                .into_iter().filter_map(|write| write.current_lines.map(|(first,last)| (first,last,"agent","Recorded agent write"))).collect();
            for (start, end, origin) in recorded_conversation_spans(&source) {
                let first = source[..start].bytes().filter(|b| *b == b'\n').count() + 1;
                let last = source.as_bytes()[..end.saturating_sub(1).max(start)]
                    .iter().filter(|b| **b == b'\n').count() + 1;
                ranges.push((first, last, origin, "Recorded conversation role"));
            }
            for (first,last,origin,evidence) in ranges {
                for number in first..=last {
                    if let Some(line) = lines.iter_mut().find(|line| line["line"] == number) {
                        let mixed = line.get("origin").and_then(Value::as_str).is_some_and(|previous| previous != origin);
                        line["origin"] = json!(if mixed { "unknown" } else { origin });
                        line["provider"] = json!(if mixed { "Mixed recorded origins on this line".to_string() } else { format!("Git blame + {evidence}") });
                    } else {
                        lines.push(json!({"line":number,"commit":"","author":evidence,"email":"","time":0,"summary":"Recorded origin; no Git attribution","uncommitted":false,"origin":origin,"provider":evidence}));
                    }
                }
            }
            let text: Vec<_> = source.lines().collect();
            for line in &mut lines {
                if let Some(number) = line["line"].as_u64().and_then(|n| n.checked_sub(1))
                    && let Some(content) = text.get(number as usize) {
                    line["text"] = json!(content);
                }
            }
        }
        lines.sort_by_key(|line| line["line"].as_u64().unwrap_or(0));
        lines
    })
        .await
        .map_err(|e| ApiError::internal(format!("the blame task failed: {e}")))?;

    Ok(Json(json!({ "path": params.path, "lines": lines })))
}

fn recorded_conversation_spans(source: &str) -> Vec<(usize, usize, &'static str)> {
    if !hick_lang::is_session_source(source) {
        return Vec::new();
    }
    let (document, _) = hick_lang::parse_lenient(source);
    let mut spans = Vec::new();
    for tag in document.all_tags() {
        let origin = match tag.name.as_str() {
            "user" => "human",
            "assistant" => "agent",
            _ => continue,
        };
        for child in &tag.children {
            let span = match child {
                hick_lang::HickNode::Text(text, Some(span)) if !text.trim().is_empty() =>
                    Some((span.start, span.end)),
                hick_lang::HickNode::Tag(child)
                    if child.name == "input" && child.get_attribute("name").is_none() =>
                    child.source_span.zip(child.close_span).map(|(open, close)| (open.end, close.start)),
                _ => None,
            };
            if let Some((start, end)) = span
                && start < end && source.get(start..end).is_some()
            {
                spans.push((start, end, origin));
            }
        }
    }
    spans
}

pub(super) fn recorded_authorship(root: &std::path::Path, path: &std::path::Path, source: &str, trace: bool) -> Value {
    let mut starts = vec![0];
    starts.extend(source.match_indices('\n').map(|(index, _)| index + 1));
    let mut spans: Vec<_> = recorded_conversation_spans(source)
        .into_iter()
        .filter_map(|(from, to, origin)| {
            // Whitespace surrounding a message comes from the container.
            let body = &source[from..to];
            let content = body.trim();
            let begin = from + body.len() - body.trim_start().len();
            (!content.is_empty()).then_some((begin, begin + content.len(), origin))
        })
        .collect();
    let mut candidates = Vec::new();
    for write in hickory_agent::context::workspace_context_for_document(root, path, source) {
        if let Some((first, last)) = write.current_lines
            && let Some(&from) = first.checked_sub(1).and_then(|first| starts.get(first))
        {
            let to = starts.get(last).copied().unwrap_or(source.len());
            if from < to {
                spans.push((from, to, "agent"));
                if trace
                    && let Ok(session) = std::path::Path::new(&write.write.session).strip_prefix(root)
                    && let Some(session) = session.to_str()
                {
                    candidates.push((first, last, json!({
                        "session": session,
                        "write_line": write.write.session_line,
                        "lines": [first, last],
                        "immediate_prompt": mounted_prompt(root, write.write.immediate_prompt),
                        "branch_prompt": mounted_prompt(root, write.write.branch_prompt),
                        "originating_goal": mounted_prompt(root, write.write.originating_goal),
                    })));
                }
            }
        }
    }
    let mut result = authorship_reading(source, &starts, spans);
    if trace {
        candidates.sort_by_key(|(first, last, _)| (*first, *last));
        let mut previous_end = 0;
        for index in 0..candidates.len() {
            let next = candidates.get(index + 1).map(|(first, _, _)| *first);
            let (first, last, record) = &mut candidates[index];
            let ambiguous = previous_end >= *first || next.is_some_and(|next| next <= *last);
            previous_end = previous_end.max(*last);
            record["ambiguous"] = json!(ambiguous);
        }
        result["instruction_trace"] = Value::Array(
            candidates.into_iter().map(|(_, _, record)| record).collect(),
        );
    }
    result
}

fn authorship_reading(source: &str, starts: &[usize], spans: Vec<(usize, usize, &str)>) -> Value {
    let mut human = vec![false; starts.len()];
    let mut agent = vec![false; starts.len()];
    let mut ranges: Vec<(usize, usize)> = Vec::new();
    for (start, end, origin) in spans {
        let first = starts.partition_point(|line| *line <= start) - 1;
        let after = starts.partition_point(|line| *line < end);
        let lines = if origin == "human" { &mut human } else { &mut agent };
        lines[first..after].fill(true);
        if origin == "agent" {
            ranges.push((start, end));
        }
    }
    ranges.sort_unstable();
    let mut merged: Vec<(usize, usize)> = Vec::new();
    for (start, end) in ranges {
        if let Some(last) = merged.last_mut() && start <= last.1 {
            last.1 = last.1.max(end);
        } else {
            merged.push((start, end));
        }
    }
    let (mut byte, mut offset) = (0, 0);
    let ranges: Vec<[usize; 2]> = merged.into_iter().map(|(start, end)| {
        offset += source[byte..start].encode_utf16().count();
        let from = offset;
        offset += source[start..end].encode_utf16().count();
        byte = end;
        [from, offset]
    }).collect();
    json!({
        "source_hash": super::workspace_fs::view::hash(source.as_bytes()),
        "total": starts.len(),
        "human": human.into_iter().filter(|line| *line).count(),
        "agent": agent.into_iter().filter(|line| *line).count(),
        "agent_ranges": ranges,
    })
}

#[cfg(test)]
#[test]
fn recorded_authorship_counts_mixed_lines_and_uses_utf16_offsets() {
    let source = "é🤖!\r\nunknown\n";
    let reading = authorship_reading(source, &[0, 9, 17], vec![(0, 2, "human"), (2, 6, "agent"), (6, 7, "agent")]);
    assert_eq!(reading["total"], 3);
    assert_eq!(reading["human"], 1);
    assert_eq!(reading["agent"], 1);
    assert_eq!(reading["agent_ranges"], json!([[1, 4]]));
}

</storycode:copy>
<a id="f-e71b04ae5298-CompleteParams"></a>
### `CompleteParams`

Completions drawn from the project itself

<storycode:copy id="f-e71b04ae5298-CompleteParams">
// ---------------------------------------------------------------------------
// Completions drawn from the project itself
// ---------------------------------------------------------------------------

#[derive(Deserialize)]
pub struct CompleteParams {
    /// What has been typed so far.
    pub prefix: String,
    /// The lines around the caret, for the semantic ranking. Optional: with
    /// no model installed it is not read at all.
    #[serde(default)]
    pub context: String,
    #[serde(default = "default_complete_k")]
    pub k: usize,
}

</storycode:copy>
<a id="f-e71b04ae5298-default_complete_k"></a>
### `default_complete_k`

<storycode:copy id="f-e71b04ae5298-default_complete_k">
fn default_complete_k() -> usize {
    8
}

</storycode:copy>
<a id="f-e71b04ae5298-complete"></a>
### `complete`

`GET /api/complete?prefix=…&context=…` — what this project calls things.
Deliberately NOT a language server's answer and never presented as one.
An LSP knows what is in scope and what its type is; it has no opinion
about whether this codebase says `cfg`, `config` or `settings`. This does,
and knows nothing about types. The two are shown together and labelled,
because neither subsumes the other.

<storycode:copy id="f-e71b04ae5298-complete">
/// `GET /api/complete?prefix=…&context=…` — what this project calls things.
///
/// Deliberately NOT a language server's answer and never presented as one.
/// An LSP knows what is in scope and what its type is; it has no opinion
/// about whether this codebase says `cfg`, `config` or `settings`. This does,
/// and knows nothing about types. The two are shown together and labelled,
/// because neither subsumes the other.
pub async fn complete(
    State(state): State<LocalState>,
    Query(params): Query<CompleteParams>,
) -> ApiResult<Json<Value>> {
    let root = state.index.root().to_path_buf();
    let shared = state.search.clone();
    let k = params.k.clamp(1, 25);
    let suggestions = tokio::task::spawn_blocking(move || -> anyhow::Result<_> {
        let mut slot = shared.lock().expect("search mutex poisoned");
        let rebuild = match slot.as_ref() {
            None => true,
            Some(engine) => !engine.semantic() && hick_search::model_available(&root),
        };
        if rebuild {
            *slot = Some(hick_search::SearchEngine::open(&root)?);
        } else if let Some(engine) = slot.as_mut() {
            engine.refresh()?;
        }
        let engine = slot.as_ref().expect("just built");
        Ok(engine.completions(&params.prefix, &params.context, k))
    })
    .await
    .map_err(|e| ApiError::internal(format!("the completion task failed: {e}")))?
    .map_err(|e| ApiError::internal(format!("{e:#}")))?;

    Ok(Json(json!({ "suggestions": suggestions })))
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/api.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/api.rs"><storycode:paste select="#f-e71b04ae5298-actions"/><storycode:paste select="#f-e71b04ae5298-create_new"/><storycode:paste select="#f-e71b04ae5298-snapshot"/><storycode:paste select="#f-e71b04ae5298-use_declaration"/><storycode:paste select="#f-e71b04ae5298-file_language"/><storycode:paste select="#f-e71b04ae5298-use_declaration-2"/><storycode:paste select="#f-e71b04ae5298-use_declaration-3"/><storycode:paste select="#f-e71b04ae5298-use_declaration-4"/><storycode:paste select="#f-e71b04ae5298-use_declaration-5"/><storycode:paste select="#f-e71b04ae5298-use_declaration-6"/><storycode:paste select="#f-e71b04ae5298-use_declaration-7"/><storycode:paste select="#f-e71b04ae5298-use_declaration-8"/><storycode:paste select="#f-e71b04ae5298-use_declaration-9"/><storycode:paste select="#f-e71b04ae5298-use_declaration-10"/><storycode:paste select="#f-e71b04ae5298-use_declaration-11"/><storycode:paste select="#f-e71b04ae5298-ApiError"/><storycode:paste select="#f-e71b04ae5298-impl-ApiError"/><storycode:paste select="#f-e71b04ae5298-impl-IntoResponse-for-ApiError"/><storycode:paste select="#f-e71b04ae5298-impl-From-anyhow-Error-for-ApiError"/><storycode:paste select="#f-e71b04ae5298-ApiResult"/><storycode:paste select="#f-e71b04ae5298-projects"/><storycode:paste select="#f-e71b04ae5298-project_of"/><storycode:paste select="#f-e71b04ae5298-project_docs"/><storycode:paste select="#f-e71b04ae5298-new_doc_target"/><storycode:paste select="#f-e71b04ae5298-create_doc"/><storycode:paste select="#f-e71b04ae5298-NewDoc"/><storycode:paste select="#f-e71b04ae5298-modified_at"/><storycode:paste select="#f-e71b04ae5298-civil_from_days_public"/><storycode:paste select="#f-e71b04ae5298-civil_from_days"/><storycode:paste select="#f-e71b04ae5298-doc_json"/><storycode:paste select="#f-e71b04ae5298-get_doc"/><storycode:paste select="#f-e71b04ae5298-SaveDoc"/><storycode:paste select="#f-e71b04ae5298-put_doc"/><storycode:paste select="#f-e71b04ae5298-elements"/><storycode:paste select="#f-e71b04ae5298-use_declaration-12"/><storycode:paste select="#f-e71b04ae5298-structure"/><storycode:paste select="#f-e71b04ae5298-TreeNode"/><storycode:paste select="#f-e71b04ae5298-WEAVE_ATTR"/><storycode:paste select="#f-e71b04ae5298-FILE_PATH_ATTR"/><storycode:paste select="#f-e71b04ae5298-VOLUME_OUTPUT_ATTR"/><storycode:paste select="#f-e71b04ae5298-FILE_TREE_CAP"/><storycode:paste select="#f-e71b04ae5298-files"/><storycode:paste select="#f-e71b04ae5298-file_tree"/><storycode:paste select="#f-e71b04ae5298-outputs_of"/><storycode:paste select="#f-e71b04ae5298-generated_outputs"/><storycode:paste select="#f-e71b04ae5298-join_under"/><storycode:paste select="#f-e71b04ae5298-declared_outputs"/><storycode:paste select="#f-e71b04ae5298-generated_by"/><storycode:paste select="#f-e71b04ae5298-mark_held"/><storycode:paste select="#f-e71b04ae5298-diverged_outputs"/><storycode:paste select="#f-e71b04ae5298-use_declaration-13"/><storycode:paste select="#f-e71b04ae5298-mark_generated"/><storycode:paste select="#f-e71b04ae5298-insert_tree_node"/><storycode:paste select="#f-e71b04ae5298-sort_tree"/><storycode:paste select="#f-e71b04ae5298-get_context"/><storycode:paste select="#f-e71b04ae5298-get_cites"/><storycode:paste select="#f-e71b04ae5298-use_declaration-14"/><storycode:paste select="#f-e71b04ae5298-RunRequest"/><storycode:paste select="#f-e71b04ae5298-run_doc"/><storycode:paste select="#f-e71b04ae5298-check_doc"/><storycode:paste select="#f-e71b04ae5298-get_run"/><storycode:paste select="#f-e71b04ae5298-executor"/><storycode:paste select="#f-e71b04ae5298-SearchParams"/><storycode:paste select="#f-e71b04ae5298-default_search_k"/><storycode:paste select="#f-e71b04ae5298-search"/><storycode:paste select="#f-e71b04ae5298-health"/><storycode:paste select="#f-e71b04ae5298-keys_listing"/><storycode:paste select="#f-e71b04ae5298-get_settings_keys"/><storycode:paste select="#f-e71b04ae5298-put_settings_keys"/><storycode:paste select="#f-e71b04ae5298-ui_listing"/><storycode:paste select="#f-e71b04ae5298-get_settings_ui"/><storycode:paste select="#f-e71b04ae5298-put_settings_ui"/><storycode:paste select="#f-e71b04ae5298-Shared"/><storycode:paste select="#f-e71b04ae5298-tree_tests"/><storycode:paste select="#f-e71b04ae5298-BlameParams"/><storycode:paste select="#f-e71b04ae5298-blame"/><storycode:paste select="#f-e71b04ae5298-CompleteParams"/><storycode:paste select="#f-e71b04ae5298-default_complete_k"/><storycode:paste select="#f-e71b04ae5298-complete"/></storycode:file>

</storycode:doc>
