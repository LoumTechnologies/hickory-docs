<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/plain_file.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-128423f88fa6"></a>
## `crates/hickory-cli/src/serve/plain_file.rs`

Related contracts: [Generated Text Refuses An Edit, And Says So Before You Type](../../../../../guarantees/authoring/a-generated-file-refuses-an-edit/contract.md), [A Plain File Opens, Edits, And Never Silently Loses A Byte](../../../../../guarantees/authoring/a-plain-file-opens-and-saves/contract.md), [The File Menu Preserves The Originating Window](../../../../../guarantees/authoring/file-menu-preserves-the-originating-window/contract.md), [Typed Text Is Prose, Not A Transcript](../../../../../guarantees/authoring/typed-text-is-prose-not-a-transcript/contract.md).

<a id="f-128423f88fa6-MAX_PLAIN_FILE_BYTES"></a>
### `MAX_PLAIN_FILE_BYTES`

Plain files: open and save any text file in the served folder.
Documents have rooms and woven outputs have lineage, but most of a
repository is neither — a README, a workflow, a justfile. These two
routes are their editing surface: whole-file read, whole-file write,
guarded by a content hash so a save can never silently overwrite an edit
made outside the app.
What this deliberately is NOT:
- **Not a document surface.** A `.md` file is refused in both
directions: it has a CRDT room, and a whole-file write behind the
room's back is exactly the divergence the room exists to prevent.
- **Not a lineage bypass.** A woven output that is writable on disk may
be saved here — the in-app up-loop treats the write like any external
edit and carries it back into its document, the same path a vim edit
takes. A fully generated output is read-only on disk while the loop
runs (see docs/guarantees/authoring/a-generated-file-refuses-an-edit.md),
and the save reports that instead of forcing it.

<storycode:copy id="f-128423f88fa6-MAX_PLAIN_FILE_BYTES">
//! Plain files: open and save any text file in the served folder.
//!
//! Documents have rooms and woven outputs have lineage, but most of a
//! repository is neither — a README, a workflow, a justfile. These two
//! routes are their editing surface: whole-file read, whole-file write,
//! guarded by a content hash so a save can never silently overwrite an edit
//! made outside the app.
//!
//! What this deliberately is NOT:
//!
//! - **Not a document surface.** A `.md` file is refused in both
//!   directions: it has a CRDT room, and a whole-file write behind the
//!   room's back is exactly the divergence the room exists to prevent.
//! - **Not a lineage bypass.** A woven output that is writable on disk may
//!   be saved here — the in-app up-loop treats the write like any external
//!   edit and carries it back into its document, the same path a vim edit
//!   takes. A fully generated output is read-only on disk while the loop
//!   runs (see docs/guarantees/authoring/a-generated-file-refuses-an-edit.md),
//!   and the save reports that instead of forcing it.

use std::{io::Read, path::{Path as FsPath, PathBuf}};

use axum::Json;
use axum::extract::{Query, State};
use serde::Deserialize;
use serde_json::{Value, json};

use super::LocalState;
use super::api::{ApiError, ApiResult};
use super::source_history::MAX_EDITOR_SOURCE_BYTES;

</storycode:copy>
<a id="f-128423f88fa6-PlainFileQuery"></a>
### `PlainFileQuery`

<storycode:copy id="f-128423f88fa6-PlainFileQuery">
#[derive(Deserialize)]
pub struct PlainFileQuery {
    pub path: String,
}

</storycode:copy>
<a id="f-128423f88fa6-open_file"></a>
### `open_file`

Explicitly open a selected text file without replacing this workspace.

<storycode:copy id="f-128423f88fa6-open_file">
/// Explicitly open a selected text file without replacing this workspace.
/// A scoped selection can identify readable startup text before Files
/// arrives. The scope describes the selection, not permission to save.
pub async fn open_file(
    State(state): State<LocalState>,
    Json(q): Json<PlainFileQuery>,
) -> ApiResult<Json<Value>> {
    let path = state
        .index
        .root()
        .join(&q.path)
        .canonicalize()
        .map_err(|e| ApiError::not_found(format!("could not open {}: {e}", q.path)))?;
    let meta = std::fs::metadata(&path).map_err(|e| ApiError::internal(e.to_string()))?;
    if !meta.is_file() {
        return Err(ApiError::unprocessable("Choose an ordinary text file."));
    }
    let bytes = read_bounded_editor_bytes(&path)?;
    String::from_utf8(bytes).map_err(|_| ApiError::unprocessable("this file is not UTF-8 text"))?;
    let target = path
        .strip_prefix(state.index.root())
        .unwrap_or(&path)
        .to_string_lossy()
        .replace('\\', "/");
    let mut reply = json!({ "path": target });
    let root = state.index.root();
    if state.folder_open && path.starts_with(root)
        && let Ok(workspace_id) = state.resource_root.check(root)
        && let Ok(root_path) = root.canonicalize()
    {
        reply["source_scope"] = json!({
            "root_path": root_path.to_string_lossy(), "workspace_id": workspace_id,
        });
    }
    if path.extension().is_some_and(|ext| ext == "md") {
        let id = state.index.add(&target);
        reply["doc_id"] = json!(id);
    } else {
        state
            .opened_files
            .write()
            .map_err(|_| ApiError::internal("file registry unavailable"))?
            .insert(path);
    }
    Ok(Json(reply))
}

</storycode:copy>
<a id="f-128423f88fa6-editing_root"></a>
### `editing_root`

A native Open File may name a file outside the root. Only explicit opens
authorize that exact canonical file; ordinary relative paths keep the
existing workspace traversal and symlink checks.

<storycode:copy id="f-128423f88fa6-editing_root">
/// A native Open File may name a file outside the root. Only explicit opens
/// authorize that exact canonical file; ordinary relative paths keep the
/// existing workspace traversal and symlink checks.
fn editing_root(state: &LocalState, target: &str) -> ApiResult<(PathBuf, String)> {
    let path = FsPath::new(target);
    if !path.is_absolute() {
        return Ok((state.index.root().to_path_buf(), target.to_string()));
    }
    let canonical = path
        .canonicalize()
        .map_err(|e| ApiError::not_found(e.to_string()))?;
    if canonical != path
        || !state
            .opened_files
            .read()
            .map_err(|_| ApiError::internal("file registry unavailable"))?
            .contains(&canonical)
    {
        return Err(ApiError::forbidden(
            "open this file through File → Open File first",
        ));
    }
    Ok((
        canonical.parent().unwrap().to_path_buf(),
        canonical
            .file_name()
            .unwrap()
            .to_string_lossy()
            .into_owned(),
    ))
}

</storycode:copy>
<a id="f-128423f88fa6-get_file"></a>
### `get_file`

`GET /api/file?path=…` — the file's text, its language tag, and the
content hash a later save passes back as `base_hash`.

The initial file can paint before the engine scans the tree and computes
generated-file ownership. The startup read accepts a confined relative path and
returns only a bounded UTF-8 observation. It never joins a room, registers an
external path or supplies a save guard. Clients use the normal tree and guarded
source read to enable editing later. A generated file can therefore be read at
startup without becoming writable even briefly.

<storycode:copy id="f-128423f88fa6-get_file">
pub async fn startup_source(
    State(state): State<LocalState>,
    Query(q): Query<PlainFileQuery>,
    headers: axum::http::HeaderMap,
) -> ApiResult<axum::response::Response> {
    if !state.folder_open {
        return Err(ApiError::not_found("Open a workspace before requesting a source file."));
    }
    tokio::task::spawn_blocking(move || {
        let root = state.index.root().canonicalize().map_err(|error| {
            ApiError::not_found(format!("Cannot open the workspace folder: {error}. Reopen it and retry."))
        })?;
        let content = observe_startup_source(&root, &q.path)?;
        let workspace_id = state.resource_root.check(state.index.root()).ok();
        // A managed preview can mount the eventual editor identity without
        // registering a room or claiming that this observation authorizes edits.
        let doc_id = FsPath::new(&q.path).extension().is_some_and(|ext| ext == "md")
            .then(|| state.index.id_for_path(&q.path));
        let mut response = json!({"version":1,"path":q.path,"content":content,
            "root_path":root.to_string_lossy(),"workspace_id":workspace_id});
        if let Some(doc_id) = doc_id {
            response["doc_id"] = json!(doc_id);
        }
        super::api::source_read_response(&headers, response, "content")
    }).await.map_err(|error| ApiError::internal(format!("Startup source read failed: {error}. Reopen the workspace.")))?
}

fn observe_startup_source(root: &FsPath, relative: &str) -> ApiResult<String> {
    super::resource_changes::validate_path(relative).map_err(ApiError::bad_request)?;
    let path = super::workspace_fs::view::confined(root, relative)
        .map_err(|error| ApiError::forbidden(format!("Cannot open {relative:?}: {error}. Choose the exact workspace file.")))?;
    let unavailable = |error| ApiError::not_found(format!(
        "Cannot read {relative:?}: {error}. Check the path and open the file again."
    ));
    let file = open_startup_file(root, relative, &path).map_err(unavailable)?;
    let identity = same_file::Handle::from_file(file).map_err(unavailable)?;
    if !identity.as_file().metadata().map_err(unavailable)?.is_file() {
        return Err(ApiError::unprocessable("Choose an ordinary text file in the workspace."));
    }
    let mut bytes = Vec::new();
    identity.as_file().take(MAX_EDITOR_SOURCE_BYTES + 1).read_to_end(&mut bytes).map_err(unavailable)?;
    if bytes.len() as u64 > MAX_EDITOR_SOURCE_BYTES {
        return Err(ApiError::unprocessable("Choose a text file of at most 40 MiB."));
    }
    if !path.canonicalize().map_err(unavailable)?.starts_with(root)
        || same_file::Handle::from_path(&path).map_err(unavailable)? != identity {
        return Err(ApiError::conflict("Source moved while opening it. Choose its current path."));
    }
    String::from_utf8(bytes).map_err(|_| ApiError::unprocessable("This startup file is not UTF-8 text. Choose a text file."))
}

// A symlink substituted after the initial path check cannot redirect a read.
#[cfg(unix)]
pub(super) fn open_startup_file(root: &FsPath, relative: &str, _path: &FsPath) -> std::io::Result<std::fs::File> {
    use std::{ffi::CString, os::fd::{AsRawFd, FromRawFd}, os::unix::fs::OpenOptionsExt};
    let mut directory = std::fs::OpenOptions::new().read(true)
        .custom_flags(libc::O_DIRECTORY | libc::O_NOFOLLOW | libc::O_CLOEXEC).open(root)?;
    let mut parts = relative.split('/').peekable();
    while let Some(part) = parts.next() {
        let part = CString::new(part)?;
        let flags = libc::O_RDONLY | libc::O_NOFOLLOW | libc::O_CLOEXEC | libc::O_NONBLOCK;
        let flags = if parts.peek().is_some() { flags | libc::O_DIRECTORY } else { flags };
        // `directory` owns the parent FD and `part` is NUL-terminated.
        let descriptor = unsafe { libc::openat(directory.as_raw_fd(), part.as_ptr(), flags) };
        if descriptor < 0 { return Err(std::io::Error::last_os_error()); }
        // A successful openat yields a newly owned FD.
        directory = unsafe { std::fs::File::from_raw_fd(descriptor) };
    }
    Ok(directory)
}

#[cfg(not(unix))]
pub(super) fn open_startup_file(root: &FsPath, _relative: &str, path: &FsPath) -> std::io::Result<std::fs::File> {
    if !path.canonicalize()?.starts_with(root) {
        return Err(std::io::Error::new(std::io::ErrorKind::PermissionDenied, "path leaves the workspace"));
    }
    std::fs::File::open(path)
}

/// `GET /api/file?path=…` — the file's text, its language tag, and the
/// content hash a later save passes back as `base_hash`.
pub async fn get_file(
    State(state): State<LocalState>,
    Query(q): Query<PlainFileQuery>,
    headers: axum::http::HeaderMap,
) -> ApiResult<axum::response::Response> {
    let (root, target) = editing_root(&state, &q.path)?;
    let path=resolve_existing(&root,&target)?;
    if path.extension().is_some_and(|ext|ext=="md"){return Err(ApiError::unprocessable("Open Markdown through its document surface."))}
    let observed=super::source_history::read_for_api(&state,&path,&q.path).map_err(ApiError::internal)?;let content=observed.source;let hash=content_hash(content.as_bytes());
    super::api::source_read_response(&headers, json!({
        "path": q.path,
        "language": super::api::language_of(&q.path),
        "content": content,
        "hash": hash,
        "save_guard":observed.save_guard,
        "save_guard_reason":observed.save_guard_reason,
    }), "content")
}

</storycode:copy>
<a id="f-128423f88fa6-SavePlainFile"></a>
### `SavePlainFile`

Resolve the selected justfile through the existing contained-file boundary before starting parse-only discovery. Run just with a timeout and kill-on-drop; report parser or missing-tool errors with a next step. Dumping parses imported recipes and modules without evaluating variable expressions or running a recipe.

<storycode:copy id="f-128423f88fa6-SavePlainFile">
/// Parse recipe metadata without evaluating assignments, backticks or recipe bodies.
/// `just --dump` owns the grammar, including imports and modules.
pub async fn just_recipes(
    State(state): State<LocalState>,
    Query(q): Query<PlainFileQuery>,
) -> ApiResult<Json<Value>> {
    let name = FsPath::new(&q.path)
        .file_name()
        .and_then(|s| s.to_str())
        .unwrap_or("")
        .to_ascii_lowercase();
    if name != "justfile" && name != ".justfile" {
        return Err(ApiError::bad_request(
            "Choose a justfile or .justfile in the Files pane.",
        ));
    }
    let path = resolve_existing(state.index.root(), &q.path)?;
    let mut command = tokio::process::Command::new("just");
    command
        .current_dir(path.parent().unwrap())
        .args(["--justfile"])
        .arg(&path)
        .args(["--dump", "--dump-format", "json"])
        .kill_on_drop(true);
    let output = tokio::time::timeout(std::time::Duration::from_secs(5), command.output())
        .await
        .map_err(|_| {
            ApiError::unprocessable("Recipe discovery timed out. Check the justfile and retry.")
        })?
        .map_err(|e| {
            ApiError::unprocessable(format!(
                "Cannot list recipes for {}: {e}. Install just on this host and retry.",
                q.path
            ))
        })?;
    if !output.status.success() {
        return Err(ApiError::unprocessable(format!(
            "Cannot list recipes for {}: {}. Fix the justfile and retry.",
            q.path,
            String::from_utf8_lossy(&output.stderr)
        )));
    }
    let dump: Value = serde_json::from_slice(&output.stdout).map_err(|e| {
        ApiError::unprocessable(format!(
            "Cannot read just recipe metadata: {e}. Update just and retry."
        ))
    })?;
    let mut recipes = Vec::new();
    collect_just_recipes(&dump, "", &mut recipes);
    Ok(Json(json!({ "recipes": recipes })))
}

</storycode:copy>

Project only recipe metadata into the response. Hidden recipes remain hidden; required singular and variadic parameters retain their shape. Recurse through module names so a button launches its qualified recipe rather than a same-named root recipe.

<storycode:copy id="f-128423f88fa6-SavePlainFile-1">
fn collect_just_recipes(module: &Value, prefix: &str, out: &mut Vec<Value>) {
    if let Some(recipes) = module["recipes"].as_object() {
        for (name, recipe) in recipes {
            if recipe["private"].as_bool() == Some(true) {
                continue;
            }
            let parameters: Vec<Value> = recipe["parameters"].as_array().into_iter().flatten().map(|p| json!({
                "name": p["name"], "required": p["default"].is_null() && p["kind"] != "star", "variadic": p["kind"] != "singular"
            })).collect();
            out.push(json!({ "name": format!("{prefix}{name}"), "doc": recipe["doc"], "parameters": parameters }));
        }
    }
    if let Some(modules) = module["modules"].as_object() {
        for (name, child) in modules {
            collect_just_recipes(child, &format!("{prefix}{name}::"), out);
        }
    }
}

</storycode:copy>

Whole-file save admission remains separate from recipe discovery. These fields retain the existing optimistic write checks.

<storycode:copy id="f-128423f88fa6-SavePlainFile-2">
#[derive(Deserialize,serde::Serialize)]
pub struct SavePlainFile {
    #[serde(default)]
    pub version:Option<u32>,
    #[serde(default)]
    pub save_guard:Option<String>,
    pub path: String,
    pub content: String,
    #[serde(default)]
    pub request_id: Option<String>,
    /// The hash of the content this edit was based on (from GET, or the
    /// previous save's answer). A mismatch means the file changed on disk
    /// underneath the buffer, and the save is refused with 409.
    #[serde(default)]
    pub base_hash: Option<String>,
    /// Overwrite even on a hash mismatch — the deliberate second step after
    /// a 409, never the default.
    #[serde(default)]
    pub force: bool,
}

</storycode:copy>
<a id="f-128423f88fa6-put_file"></a>
### `put_file`

`PUT /api/file` — write the file whole, unless it moved underneath us.

<storycode:copy id="f-128423f88fa6-put_file">
/// `PUT /api/file` — write the file whole, unless it moved underneath us.
pub async fn put_file(State(state):State<LocalState>,Json(body):Json<SavePlainFile>)->ApiResult<Json<Value>>{let writes=state.writes.clone();crate::engine::writes::during(&writes,put_file_inner(state,body,false)).await}
pub async fn put_file_guarded(State(state):State<LocalState>,Json(body):Json<SavePlainFile>)->ApiResult<Json<Value>>{let writes=state.writes.clone();crate::engine::writes::during(&writes,put_file_inner(state,body,true)).await}
async fn put_file_inner(state:LocalState,body:SavePlainFile,strict:bool)->ApiResult<Json<Value>>{
 state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
 if strict&&(body.version!=Some(1)||body.request_id.is_none()||body.save_guard.is_none()||body.base_hash.is_none()){return Err(ApiError::conflict("Guarded saves require protocol 1, a captured physical save guard, baseline hash and request identity."))}
 let(root,target)=editing_root(&state,&body.path)?;let full=resolve_existing(&root,&target)?;
 if strict{super::source_history::writable_source(&state,&full,&body.path).map_err(ApiError::conflict)?}
 let endpoint=if strict{"/api/source-history/file"}else{"/api/file"};
 let intent=super::workspace_fs::view::hash(&serde_json::to_vec(&("PUT",endpoint,&body)).map_err(|e|ApiError::internal(e.to_string()))?);
 let hash=write_plain_request(&root,&target,&body.content,body.base_hash.as_deref(),body.force,body.request_id.as_deref(),body.request_id.as_ref().map(|_|intent.as_str()),Some(WriteContext{state:&state,declared:&body.path,guard:body.save_guard.as_deref(),strict}))?;
 if strict{
  let id=body.request_id.as_deref().unwrap();let token=super::source_history::guard_for_result(&state,&full,&body.path,&body.content,id,&intent).map_err(ApiError::conflict)?;
  return Ok(Json(json!({"version":1,"history_protocol":1,"path":body.path,"hash":hash,"request_id":id,"source_hash":super::workspace_fs::view::hash(body.content.as_bytes()),"save_guard":token,"history":{"available":true,"outcome":"published","id":id}})))
 }
 let token=super::source_history::issue_guard(&state,&full,&body.content).ok();Ok(Json(json!({"path":body.path,"hash":hash,"save_guard":token})))
}

</storycode:copy>
<a id="f-128423f88fa6-content_hash"></a>
### `content_hash`

FNV-1a over the content bytes, as hex — the same cheap fingerprint the
up-loop uses for change marks. Not cryptographic; it only has to answer
"is this the text the buffer was loaded from".

<storycode:copy id="f-128423f88fa6-content_hash">
/// FNV-1a over the content bytes, as hex — the same cheap fingerprint the
/// up-loop uses for change marks. Not cryptographic; it only has to answer
/// "is this the text the buffer was loaded from".
pub(in crate::serve) fn content_hash(bytes: &[u8]) -> String {
    let mut hash: u64 = 0xcbf2_9ce4_8422_2325;
    for byte in bytes {
        hash = (hash ^ u64::from(*byte)).wrapping_mul(0x0000_0100_0000_01b3);
    }
    format!("{hash:016x}")
}

</storycode:copy>
<a id="f-128423f88fa6-resolve"></a>
### `resolve`

The absolute path `rel` names inside `root`, or the refusal that says why
it names nothing this surface will touch.

<storycode:copy id="f-128423f88fa6-resolve">
/// The absolute path `rel` names inside `root`, or the refusal that says why
/// it names nothing this surface will touch.
fn resolve(root: &FsPath, rel: &str) -> Result<PathBuf, ApiError> {
    if rel.is_empty() {
        return Err(ApiError::bad_request(
            "path must name a file inside this folder — it cannot be empty",
        ));
    }
    let as_path = FsPath::new(rel);
    let escapes = as_path
        .components()
        .any(|c| !matches!(c, std::path::Component::Normal(_)));
    if escapes || as_path.is_absolute() {
        return Err(ApiError::bad_request(format!(
            "path must be relative to the open folder, with no `..` — got {rel:?}"
        )));
    }
    if rel.ends_with(".md") {
        return Err(ApiError::bad_request(format!(
            "{rel} is a document — open it as one. Documents have live editing \
             rooms, and a whole-file write behind a room's back would lose edits."
        )));
    }
    Ok(root.join(rel))
}

</storycode:copy>
<a id="f-128423f88fa6-resolve_existing"></a>
### `resolve_existing`

Resolve, then verify nothing along the way (a symlink, a case-folding
filesystem) lands outside the served root. Only for paths that exist —
`canonicalize` needs a real file to walk.

<storycode:copy id="f-128423f88fa6-resolve_existing">
/// Resolve, then verify nothing along the way (a symlink, a case-folding
/// filesystem) lands outside the served root. Only for paths that exist —
/// `canonicalize` needs a real file to walk.
fn resolve_existing(root: &FsPath, rel: &str) -> Result<PathBuf, ApiError> {
    let joined = resolve(root, rel)?;
    if !joined.is_file() {
        return Err(ApiError::not_found(format!(
            "no file named {rel} in the open folder. If it was just created \
             outside the app, the tree refreshes when the window regains focus."
        )));
    }
    let canonical_root = root
        .canonicalize()
        .map_err(|e| ApiError::internal(format!("cannot resolve the served folder: {e}")))?;
    let canonical = joined
        .canonicalize()
        .map_err(|e| ApiError::internal(format!("cannot resolve {rel}: {e}")))?;
    if !canonical.starts_with(&canonical_root) {
        return Err(ApiError::forbidden(format!(
            "{rel} resolves outside the open folder (a symlink?), so this \
             session will not touch it"
        )));
    }
    Ok(canonical)
}

</storycode:copy>
<a id="f-128423f88fa6-read_plain"></a>
### `read_plain`

<storycode:copy id="f-128423f88fa6-read_plain">
/// Read `rel` as text: `(content, hash)`.
fn read_plain(root: &FsPath, rel: &str) -> Result<(String, String), ApiError> {
    let path = resolve_existing(root, rel)?;
    let bytes = read_bounded_editor_bytes(&path)?;
    let hash = content_hash(&bytes);
    let content = String::from_utf8(bytes).map_err(|_| {
        ApiError::unprocessable(format!(
            "{rel} is not UTF-8 text — probably a binary file, which this \
             editor cannot show. If it is text in another encoding, convert \
             it to UTF-8 first."
        ))
    })?;
    Ok((content, hash))
}

fn read_bounded_editor_bytes(path: &FsPath) -> ApiResult<Vec<u8>> {
    let file = std::fs::File::open(path)
        .map_err(|error| ApiError::internal(format!("Cannot read {}: {error}", path.display())))?;
    let mut bytes = Vec::new();
    file.take(MAX_EDITOR_SOURCE_BYTES + 1)
        .read_to_end(&mut bytes)
        .map_err(|error| ApiError::internal(format!("Cannot read {}: {error}", path.display())))?;
    if bytes.len() as u64 > MAX_EDITOR_SOURCE_BYTES {
        return Err(ApiError::unprocessable("Choose a text file of at most 40 MiB."));
    }
    Ok(bytes)
}

</storycode:copy>
<a id="f-128423f88fa6-write_plain"></a>
### `write_plain`

Write `rel` whole; answers the new content hash.

<storycode:copy id="f-128423f88fa6-write_plain">
/// Write `rel` whole; answers the new content hash.
fn write_plain(
    root: &FsPath,
    rel: &str,
    content: &str,
    base_hash: Option<&str>,
    force: bool,
) -> Result<String, ApiError> {
    write_plain_request(root,rel,content,base_hash,force,None,None,None)
}
struct WriteContext<'a>{state:&'a LocalState,declared:&'a str,guard:Option<&'a str>,strict:bool}
fn write_plain_request(root:&FsPath,rel:&str,content:&str,base_hash:Option<&str>,force:bool,request:Option<&str>,intent:Option<&str>,context:Option<WriteContext<'_>>)->Result<String,ApiError>{
    let path = resolve_existing(root, rel)?;
    let meta = std::fs::metadata(&path)
        .map_err(|e| ApiError::internal(format!("cannot stat {rel}: {e}")))?;
    if meta.permissions().readonly() {
        // The up-loop's mark on a fully generated file — see the module doc.
        return Err(ApiError::conflict(format!(
            "{rel} is read-only. Every byte of it is generated, so there is \
             nothing an edit could map back to — open the document that \
             produces it and edit there."
        )));
    }
    let on_disk = std::fs::read(&path)
        .map_err(|e| ApiError::internal(format!("could not read {rel}: {e}")))?;
    // Refuse to replace binary bytes with text: an honest 422 beats
    // clobbering a file the GET route would never have served.
    if String::from_utf8(on_disk.clone()).is_err() {
        return Err(ApiError::unprocessable(format!(
            "{rel} is not UTF-8 text on disk — refusing to overwrite what \
             this editor cannot have shown you."
        )));
    }
    let current = content_hash(&on_disk);
    let history_root=context.as_ref().map(|context|context.state.index.root()).unwrap_or(root);
    if super::source_history::replay(history_root,&path,content,request,intent).map_err(ApiError::conflict)?{return Ok(content_hash(content.as_bytes()))}
    if let Some(base) = base_hash
        && base != current
        && !force
    {
        return Err(ApiError::conflict(format!(
            "{rel} changed on disk while you were editing — another program \
             (git, a formatter, an agent) wrote it. Reload to pick up the \
             disk version, or save again with force to overwrite it."
        ))
        .with_detail(json!({ "hash": current })));
    }
    if let Some(context)=&context{if let Some(guard)=context.guard{super::source_history::validate_guard(context.state,&path,context.declared,guard).map_err(ApiError::conflict)?}else if context.strict{return Err(ApiError::conflict("Physical save guard is required."))}}
    super::source_history::write_observed(history_root,&path,content,request,intent,||{
        if let Some(context)=&context{context.state.resource_root.check(context.state.index.root())?;if let Some(guard)=context.guard{super::source_history::validate_guard(context.state,&path,context.declared,guard)?}}
        if std::fs::read(&path).map_err(|e|e.to_string())?!=on_disk{return Err("Source changed after save admission; newer disk bytes were retained.".into())}
        super::store::write_atomic_observed(&path,content.as_bytes()).map_err(|e|e.to_string())
    }).map_err(ApiError::conflict)?;
    Ok(content_hash(content.as_bytes()))
}

</storycode:copy>
<a id="f-128423f88fa6-tests"></a>
### `tests`

The existing contained-file tests remain in the same module.

<storycode:copy id="f-128423f88fa6-tests">
#[cfg(test)]
mod tests {
    use super::*;

</storycode:copy>

The metadata witness checks private filtering, qualified module names, and required versus default or variadic parameters. Actual non-evaluation and terminal execution are covered by the native HTTP/browser witness.

<storycode:copy id="f-128423f88fa6-tests-1">
    // Contract: .hickory-source/guarantees/authoring/the-editor-keeps-its-space/contract.md
    #[test]
    fn public_recipe_metadata_preserves_modules_and_argument_requirements() {
        let dump = json!({"recipes": {
            "build": {"private": false, "doc": "Build", "parameters": [
                {"name":"input", "default":null, "kind":"singular"},
                {"name":"optional", "default":"x", "kind":"singular"},
                {"name":"rest", "default":null, "kind":"star"}
            ]},
            "secret": {"private":true}
        }, "modules": {"tools": {"recipes": {"test": {"parameters": []}}}}});
        let mut found = vec![];
        collect_just_recipes(&dump, "", &mut found);
        assert_eq!(found.len(), 2);
        assert_eq!(found[0]["name"], "build");
        assert_eq!(found[0]["parameters"][0]["required"], true);
        assert_eq!(found[0]["parameters"][1]["required"], false);
        assert_eq!(found[0]["parameters"][2]["variadic"], true);
        assert_eq!(found[0]["parameters"][2]["required"], false);
        assert_eq!(found[1]["name"], "tools::test");
    }

</storycode:copy>

Retain the existing file-editing safety fixtures and witnesses independently of recipe discovery.
The startup witness reads a literal Markdown path and refuses traversal,
protected files and both leaf and parent symlinks.
It also checks that the bounded startup read and the guarded document read
agree on every byte of a source above the former size limit.

<storycode:copy id="f-128423f88fa6-tests-2">
    #[test]
    fn startup_read_observes_text_without_crossing_the_workspace() {
        let source = "A literal café 😀\r\n";
        let fixture = root_with(&[("nested/README #é.md", source.as_bytes()),
            ("nested/binary", &[0xff]), ("sessions/private.md", b"history")]);
        let root = fixture.path().canonicalize().unwrap();
        assert_eq!(observe_startup_source(&root, "nested/README #é.md").unwrap(), source);
        for path in ["", "nested", "nested//README #é.md", "nested/../nested/README #é.md",
            "nested/binary", "sessions/private.md", "/etc/passwd"] {
            assert!(observe_startup_source(&root, path).is_err(), "{path}");
        }
        #[cfg(unix)] {
            let outside = root_with(&[("private.md", b"outside")]);
            use std::os::unix::fs::symlink;
            symlink(outside.path(), root.join("alias")).unwrap();
            symlink(outside.path().join("private.md"), root.join("alias.md")).unwrap();
            assert!(observe_startup_source(&root, "alias/private.md").is_err());
            assert!(observe_startup_source(&root, "alias.md").is_err());
        }
    }

    #[test]
    fn startup_source_large_text_matches_the_guarded_observation() {
        let row = "A literal café 😀\r\n";
        let source = row.repeat(12 * 1024 * 1024 / row.len());
        let fixture = root_with(&[("large.md", source.as_bytes())]);
        let root = fixture.path().canonicalize().unwrap();
        assert!(observe_startup_source(&root, "large.md").unwrap() == source);
        let observed = super::super::source_history::read_observed(
            &root, &root.join("large.md"), "large.md",
        ).unwrap();
        assert!(observed.source == source);
        #[cfg(unix)]
        assert!(observed.save_guard.is_some(), "{:?}", observed.save_guard_reason);
    }

    fn root_with(files: &[(&str, &[u8])]) -> tempfile::TempDir {
        let dir = tempfile::tempdir().expect("tempdir");
        for (rel, bytes) in files {
            let path = dir.path().join(rel);
            if let Some(parent) = path.parent() {
                std::fs::create_dir_all(parent).unwrap();
            }
            std::fs::write(path, bytes).unwrap();
        }
        dir
    }
    #[test]
    fn literal_outer_spaces_never_borrow_a_trimmed_siblings_bytes(){
        let root=root_with(&[(" a.txt ",b"literal spaces\n"),("a.txt",b"other source\n")]);
        assert_eq!(read_plain(root.path()," a.txt ").unwrap().0,"literal spaces\n");
        assert_eq!(read_plain(root.path(),"a.txt").unwrap().0,"other source\n");
    }

    #[test]
    fn reads_a_text_file_and_round_trips_its_hash_through_a_save() {
        let dir = root_with(&[("docs/readme.txt", b"hello\n")]);
        let (content, hash) = read_plain(dir.path(), "docs/readme.txt").unwrap();
        assert_eq!(content, "hello\n");
        let new_hash = write_plain(
            dir.path(),
            "docs/readme.txt",
            "hello world\n",
            Some(&hash),
            false,
        )
        .expect("save with the loaded hash succeeds");
        assert_eq!(
            std::fs::read_to_string(dir.path().join("docs/readme.txt")).unwrap(),
            "hello world\n"
        );
        let (reread, hash_after) = read_plain(dir.path(), "docs/readme.txt").unwrap();
        assert_eq!(reread, "hello world\n");
        assert_eq!(hash_after, new_hash);
    }

    #[test]
    fn a_stale_base_hash_is_refused_and_force_overrides() {
        let dir = root_with(&[("notes.txt", b"original\n")]);
        let (_, hash) = read_plain(dir.path(), "notes.txt").unwrap();
        // Another program writes underneath the buffer.
        std::fs::write(dir.path().join("notes.txt"), "external edit\n").unwrap();
        let refused = write_plain(dir.path(), "notes.txt", "mine\n", Some(&hash), false);
        assert!(refused.is_err(), "stale hash must 409");
        assert_eq!(
            std::fs::read_to_string(dir.path().join("notes.txt")).unwrap(),
            "external edit\n",
            "a refused save changes nothing"
        );
        write_plain(dir.path(), "notes.txt", "mine\n", Some(&hash), true)
            .expect("force is the deliberate overwrite");
        assert_eq!(
            std::fs::read_to_string(dir.path().join("notes.txt")).unwrap(),
            "mine\n"
        );
    }

    #[test]
    fn refuses_documents_escapes_binaries_and_missing_files() {
        let dir = root_with(&[
            ("paper.md", b"<h:doc/>"),
            ("logo.png", &[0x89, 0x50, 0xff, 0x00]),
        ]);
        for rel in ["paper.md", "../outside.txt", "/etc/passwd", ""] {
            assert!(
                read_plain(dir.path(), rel).is_err(),
                "{rel:?} must be refused"
            );
            assert!(
                write_plain(dir.path(), rel, "x", None, false).is_err(),
                "{rel:?} must be refused on write too"
            );
        }
        assert!(
            read_plain(dir.path(), "logo.png").is_err(),
            "binary is not text"
        );
        assert!(
            write_plain(dir.path(), "logo.png", "text", None, true).is_err(),
            "binary bytes are never overwritten with text"
        );
        assert!(read_plain(dir.path(), "absent.txt").is_err());
        assert!(
            write_plain(dir.path(), "absent.txt", "x", None, false).is_err(),
            "this surface edits files that exist; creation is the tree's job, later"
        );
    }

    #[cfg(unix)]
    #[test]
    fn a_read_only_file_refuses_a_save_and_names_the_way_in() {
        let dir = root_with(&[("gen.py", b"print()\n")]);
        let path = dir.path().join("gen.py");
        let mut perms = std::fs::metadata(&path).unwrap().permissions();
        perms.set_readonly(true);
        std::fs::set_permissions(&path, perms).unwrap();
        let refused = write_plain(dir.path(), "gen.py", "x\n", None, false);
        assert!(
            refused.is_err(),
            "read-only (a woven output's mark) refuses the save"
        );
        // Restore so the tempdir can be cleaned up on every platform.
        let mut perms = std::fs::metadata(&path).unwrap().permissions();
        #[allow(clippy::permissions_set_readonly_false)]
        perms.set_readonly(false);
        std::fs::set_permissions(&path, perms).unwrap();
    }

    #[cfg(unix)]
    #[test]
    fn a_symlink_out_of_the_root_is_refused() {
        let outside = tempfile::tempdir().unwrap();
        std::fs::write(outside.path().join("secret.txt"), "s").unwrap();
        let dir = root_with(&[]);
        std::os::unix::fs::symlink(
            outside.path().join("secret.txt"),
            dir.path().join("link.txt"),
        )
        .unwrap();
        assert!(read_plain(dir.path(), "link.txt").is_err());
        assert!(write_plain(dir.path(), "link.txt", "x", None, true).is_err());
    }
}

</storycode:copy>
<a id="f-128423f88fa6-ScratchpadNote"></a>
### `ScratchpadNote`

Scratchpad
Text typed in the app, on its way to becoming a note.

<storycode:copy id="f-128423f88fa6-ScratchpadNote">
// ---------------------------------------------------------------------------
// Scratchpad
// ---------------------------------------------------------------------------

/// Text typed in the app, on its way to becoming a note.
#[derive(Deserialize)]
pub struct ScratchpadNote {
    pub text: String,
    #[serde(default)]
    pub agent_assisted: bool,
}

</storycode:copy>
<a id="f-128423f88fa6-post_scratchpad"></a>
### `post_scratchpad`

`POST /api/scratchpad` — save typed text as a note in the open folder.
The third way material gets in, beside downloading a file into the inbox and
copying one there. It is a different act from ingesting a file and produces a
different note: this text is prose a named human typed, not bytes another
tool produced, and `hick_transcript` never touches it. See
`docs/specs/freeform/ingest.md`.

<storycode:copy id="f-128423f88fa6-post_scratchpad">
/// `POST /api/scratchpad` — save typed text as a note in the open folder.
///
/// The third way material gets in, beside downloading a file into the inbox and
/// copying one there. It is a different act from ingesting a file and produces a
/// different note: this text is prose a named human typed, not bytes another
/// tool produced, and `hick_transcript` never touches it. See
/// `docs/specs/freeform/ingest.md`.
pub async fn post_scratchpad(
    State(state): State<LocalState>,
    Json(body): Json<ScratchpadNote>,
) -> ApiResult<Json<Value>> {
    if body.agent_assisted {
        return Err(ApiError::bad_request(
            "Use the versioned agent-assisted scratchpad endpoint",
        ));
    }
    save_scratchpad_note(state, body)
}

</storycode:copy>
<a id="f-128423f88fa6-post_assisted_scratchpad"></a>
### `post_assisted_scratchpad`

Versioned to prevent an older engine silently treating agent text as human-only.

<storycode:copy id="f-128423f88fa6-post_assisted_scratchpad">
/// Versioned to prevent an older engine silently treating agent text as human-only.
pub async fn post_assisted_scratchpad(
    State(state): State<LocalState>,
    Json(body): Json<ScratchpadNote>,
) -> ApiResult<Json<Value>> {
    if !body.agent_assisted {
        return Err(ApiError::bad_request(
            "Agent-assisted scratchpad attribution is required",
        ));
    }
    save_scratchpad_note(state, body)
}

</storycode:copy>
<a id="f-128423f88fa6-save_scratchpad_note"></a>
### `save_scratchpad_note`

<storycode:copy id="f-128423f88fa6-save_scratchpad_note">
fn save_scratchpad_note(state: LocalState, body: ScratchpadNote) -> ApiResult<Json<Value>> {
    let root = state.index.root().to_path_buf();
    let path =
        crate::ingest::save_scratchpad_with_attribution(&body.text, &root, body.agent_assisted)
            .map_err(|e| ApiError::bad_request(format!("{e:#}")))?;
    let relative = path
        .strip_prefix(&root)
        .unwrap_or(&path)
        .to_string_lossy()
        .to_string();
    Ok(Json(
        json!({ "path": relative, "agent_assisted": body.agent_assisted }),
    ))
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/plain_file.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/plain_file.rs"><storycode:paste select="#f-128423f88fa6-MAX_PLAIN_FILE_BYTES"/><storycode:paste select="#f-128423f88fa6-PlainFileQuery"/><storycode:paste select="#f-128423f88fa6-open_file"/><storycode:paste select="#f-128423f88fa6-editing_root"/><storycode:paste select="#f-128423f88fa6-get_file"/><storycode:paste select="#f-128423f88fa6-SavePlainFile"/><storycode:paste select="#f-128423f88fa6-SavePlainFile-1"/><storycode:paste select="#f-128423f88fa6-SavePlainFile-2"/><storycode:paste select="#f-128423f88fa6-put_file"/><storycode:paste select="#f-128423f88fa6-content_hash"/><storycode:paste select="#f-128423f88fa6-resolve"/><storycode:paste select="#f-128423f88fa6-resolve_existing"/><storycode:paste select="#f-128423f88fa6-read_plain"/><storycode:paste select="#f-128423f88fa6-write_plain"/><storycode:paste select="#f-128423f88fa6-tests"/><storycode:paste select="#f-128423f88fa6-tests-1"/><storycode:paste select="#f-128423f88fa6-tests-2"/><storycode:paste select="#f-128423f88fa6-ScratchpadNote"/><storycode:paste select="#f-128423f88fa6-post_scratchpad"/><storycode:paste select="#f-128423f88fa6-post_assisted_scratchpad"/><storycode:paste select="#f-128423f88fa6-save_scratchpad_note"/></storycode:file>

</storycode:doc>
