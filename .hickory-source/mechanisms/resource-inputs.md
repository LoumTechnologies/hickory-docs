<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Acquire resource proposal inputs without saving them

For maintainers connecting provider resource proposals to guarded saved-file operations.

## Keep saved and editor state in separate roles

Resource input acquisition returns facts for a later proposal. It neither applies a plan nor saves source. The saved representation retains exact text and permission metadata, while supplied drafts carry their own source/version and a saved-base SHA-256 value.

<ui:copy id="resource-input-imports">
//! Resource inputs are saved observations plus explicit draft overlays, never an implicit save.
use super::{
    LocalState,
    api::{ApiError, ApiResult},
    resource_changes::{self, SourceState},
    workspace_entry_authority::transitions::AcquisitionScope,
};
use axum::{Json, extract::State};
use serde::{Deserialize, Serialize};
use serde_json::Value;
#[cfg(test)]
use serde_json::json;
use std::{
    collections::{BTreeMap, BTreeSet},
    io::Read,
    path::{Path, PathBuf},
    sync::Arc,
};
</ui:copy>

## Load root identity independently of readable text

Hold the original directory handle and compare it with the current path before and after acquisition. A replaced directory at the same path is not the captured resource scope. Binding runs on a blocking worker; only this optional capability waits for readiness. Failure does not prevent bootstrap or raw file opening. Handle equality follows the host filesystem’s identity semantics; it is not a cryptographic filesystem attestation. Persistent reading fingerprints use the canonical path bytes, physical directory identity and filesystem creation time, separately from the random per-engine mutation epoch. This rejects a same-path recreated root across restart without invalidating identity for ordinary child edits. A filesystem without persistent creation identity reports guarded execution unavailable instead of borrowing a path-only identity.

<ui:copy id="resource-input-root-identity">
/// Root identity is an independent capability; ordinary text opening never waits for it.
pub struct RootIdentity {
    bound: std::sync::OnceLock<Result<(same_file::Handle, PathBuf, String), String>>,
    ready: tokio::sync::Notify,
}
impl RootIdentity {
    /// Read-only association for positively owned process results. Equality of
    /// retained handles is never authority to start a new operation: call check.
    pub(crate) fn same_physical_binding(&self,other:&Self)->bool {
        matches!((self.bound.get(),other.bound.get()),(Some(Ok((left,left_path,_))),Some(Ok((right,right_path,_)))) if left==right&&left_path==right_path)
    }


    /// Read-only retained outcomes remain addressable after a root is replaced.
    /// This does not establish present mutation authority; writers always call check.
    pub(super) fn retained_epoch(&self)->Result<&str,String>{match self.bound.get(){Some(Ok((_,_,epoch)))=>Ok(epoch.as_str()),Some(Err(error))=>Err(error.clone()),None=>Err("Original workspace epoch is not available yet.".into())}}
    /// Persistent reading identity is separate from this engine's random mutation epoch.
    /// Unsupported physical birth identity leaves guarded execution unavailable.
    pub fn fingerprint(root:&Path)->Result<String,String>{
        let canonical=root.canonicalize().map_err(|error|error.to_string())?;
        let held=same_file::Handle::from_path(&canonical).map_err(|error|error.to_string())?;
        let metadata=held.as_file().metadata().map_err(|error|error.to_string())?;
        if !metadata.is_dir(){return Err("Workspace identity requires an ordinary directory.".into())}
        let current=same_file::Handle::from_path(root).map_err(|error|error.to_string())?;
        if current!=held||root.canonicalize().map_err(|error|error.to_string())?!=canonical{return Err("Workspace changed while reading its physical identity.".into())}
        #[cfg(unix)] {let birth=metadata.created().map_err(|_|"Persistent workspace creation identity is unavailable on this filesystem; source remains readable but guarded execution needs a supported root identity.")?.duration_since(std::time::UNIX_EPOCH).map_err(|error|error.to_string())?.as_nanos().to_string();let bytes=serde_json::to_vec(&(canonical.as_os_str().as_encoded_bytes(),held.dev(),held.ino(),birth)).map_err(|error|error.to_string())?;Ok(sha(&bytes))}
        #[cfg(not(unix))] {let _=(held,metadata);Err("Persistent workspace reading identity is unavailable on this engine platform. Readable text remains available.".into())}
    }
    fn binding(root: &Path) -> Result<(same_file::Handle, PathBuf, String), String> {
        let path = root.canonicalize().map_err(|error| error.to_string())?;
        let handle = same_file::Handle::from_path(&path).map_err(|error| error.to_string())?;
        let mut nonce = [0u8; 16];
        getrandom::fill(&mut nonce).map_err(|error| error.to_string())?;
        Ok((handle, path, hex::encode(nonce)))
    }
    pub fn bind(root: &Path) -> Self {
        Self {
            bound: std::sync::OnceLock::from(Self::binding(root)),
            ready: tokio::sync::Notify::new(),
        }
    }
    pub fn start(root: PathBuf) -> Arc<Self> {
        let identity = Arc::new(Self {
            bound: std::sync::OnceLock::new(),
            ready: tokio::sync::Notify::new(),
        });
        let pending = identity.clone();
        tokio::task::spawn_blocking(move || {
            let result = Self::binding(&root);
            let _ = pending.bound.set(result);
            pending.ready.notify_waiters();
        });
        identity
    }
    pub async fn ready(&self) -> Result<(), String> {
        loop {
            let notified = self.ready.notified();
            if let Some(result) = self.bound.get() {
                return result.as_ref().map(|_| ()).map_err(Clone::clone);
            }
            notified.await;
        }
    }
    pub fn check(&self, root: &Path) -> Result<&str, String> {
        let bound=self.bound.get().ok_or("Workspace root identity is still loading. Prepare the resource proposal again once it is ready.")?;
        let (original, path, id) = bound.as_ref().map_err(
            |_| "Workspace root identity is unavailable. Reconnect before resource changes.",
        )?;
        let current = root
            .canonicalize()
            .map_err(|_| "Workspace root is unavailable. Reconnect before resource changes.")?;
        let handle = same_file::Handle::from_path(root)
            .map_err(|_| "Workspace root is unavailable. Reconnect before resource changes.")?;
        if &current != path || &handle != original {
            return Err(
                "Workspace root changed. Reconnect and prepare the resource proposal again.".into(),
            );
        }
        Ok(id)
    }
}
</ui:copy>

## Describe source, saved baseline and ownership separately

The response binds observations to the supplied context and held root identity. Saved SHA-256 values are separate from ordinary file-save fingerprints. A draft must have the captured saved baseline; its contents do not implicitly save or replace that baseline. Limits apply to source bytes and the serialized response, including escaped text and repeated path keys.

<ui:copy id="resource-input-snapshots">
#[derive(Clone, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Draft {
    #[serde(default)]
    pub save_guard:Option<String>,
    pub text: String,
    pub base_sha256: String,
    pub version: Option<i32>,
    pub writable: bool,
}
#[derive(Clone, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Request {
    pub context: String,
    pub edit: Value,
    #[serde(default)]
    pub drafts: BTreeMap<String, Draft>,
    pub project_entry: Option<String>,
    #[serde(default)]
    pub ownership_sources: BTreeMap<String, String>,
    #[serde(default)]
    pub unaddressed_sources: BTreeMap<String,String>,
    #[serde(default)]
    pub saved_guards:BTreeMap<String,String>,
}
#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(tag = "kind", rename_all = "snake_case", deny_unknown_fields)]
pub enum SavedSource {
    Missing,
    File {
        text: String,
        sha256: String,
        readonly: bool,
        executable: bool,
        mode: Option<u32>,
    },
}
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Inputs {
    pub version: u32,
    pub context: String,
    pub workspace: String,
    pub ownership: Ownership,
    pub sources: BTreeMap<String, SourceState>,
    pub saved_sources: BTreeMap<String, SavedSource>,
    #[serde(default)]
    pub saved_guards:BTreeMap<String,String>,
    pub refusals: BTreeMap<String, String>,
    pub source_files_modified: bool,
}
const MAX_SOURCE: usize = 8 * 1024 * 1024;
const MAX_INPUT: usize = 16 * 1024 * 1024;
fn sha(bytes: &[u8]) -> String {
    super::workspace_fs::view::hash(bytes)
}
</ui:copy>

## Acquire exact listed paths without following links

Inspect each component, refuse symbolic links, and require exact directory-entry spelling instead of silently accepting a case or Unicode alias. Cache bounded directory listings so multiple targets share that work. Missing parents stay unavailable rather than being created during acquisition. This is a read snapshot, not a filesystem freeze; publication must recheck its inputs.

<ui:copy id="resource-input-path-identity">
#[derive(Default)]
struct Names {
    entries: BTreeMap<PathBuf, BTreeSet<std::ffi::OsString>>,
    count: usize,
    bytes: usize,
}
impl Names {
    fn exact(&mut self, parent: &Path, name: &std::ffi::OsStr) -> Result<bool, String> {
        if !self.entries.contains_key(parent) {
            let mut names = BTreeSet::new();
            for entry in std::fs::read_dir(parent).map_err(|error| {
                format!("Source directory cannot be read: {error}. Restore access and retry.")
            })? {
                let entry = entry.map_err(|error| {
                    format!("Source directory changed: {error}. Refresh and retry.")
                })?;
                let name = entry.file_name();
                self.count += 1;
                self.bytes += name.as_encoded_bytes().len();
                if self.count > 100000 || self.bytes > 8 * 1024 * 1024 {
                    return Err("Source directory identity budget exceeded. Open a smaller scope and prepare again.".into());
                }
                names.insert(name);
            }
            self.entries.insert(parent.into(), names);
        }
        Ok(self.entries[parent].contains(name))
    }
}
fn confined(root: &Path, path: &str, names: &mut Names) -> Result<PathBuf, String> {
    resource_changes::validate_path(path)?;
    super::workspace_fs::view::writable(path).map_err(|error| error.to_string())?;
    exact_child(root, path, names)
}

fn exact_child(root: &Path, path: &str, names: &mut Names) -> Result<PathBuf, String> {
    let mut current = root.to_path_buf();
    let parts: Vec<_> = path.split('/').collect();
    for (index, part) in parts.iter().enumerate() {
        let candidate = current.join(part);
        match std::fs::symlink_metadata(&candidate) {
            Ok(metadata) => {
                if metadata.file_type().is_symlink() {
                    return Err(format!(
                        "Source follows a symlink: {path}. Choose the authored workspace file."
                    ));
                }
                if !names.exact(&current, std::ffi::OsStr::new(part))? {
                    return Err(format!(
                        "Source uses an aliased filename spelling: {path}. Reopen its exact listed path."
                    ));
                }
                if index + 1 < parts.len() && !metadata.is_dir() {
                    return Err(format!("Source parent is not a directory: {path}"));
                }
            }
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
            Err(error) => {
                return Err(format!(
                    "Source cannot be inspected: {path}: {error}. Restore access and retry."
                ));
            }
        }
        current = candidate;
    }
    Ok(current)
}
</ui:copy>

## Read regular UTF-8 source and modeled permissions

Distinguish confirmed NotFound from access failures. Refuse directories, special files and non-UTF-8 bytes instead of inventing empty source. Bound the read even if the file grows after metadata observation, and retain executable/read-only metadata alongside its exact bytes.

<ui:copy id="resource-input-saved-bytes">
fn read_saved(path: &Path) -> Result<SavedSource, String> {
    let metadata = match std::fs::symlink_metadata(path) {
        Ok(metadata) => metadata,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {
            return Ok(SavedSource::Missing);
        }
        Err(error) => {
            return Err(format!(
                "Source cannot be read: {error}. Restore access and retry."
            ));
        }
    };
    if !metadata.is_file() || metadata.file_type().is_symlink() {
        return Err("Resource proposals currently require regular source files. A directory, symlink or special file was not acquired.".into());
    }
    if metadata.len() > MAX_SOURCE as u64 {
        return Err("Source exceeds 8 MiB. Narrow the change.".into());
    }
    let mut bytes = Vec::new();
    std::fs::File::open(path)
        .and_then(|file| file.take(MAX_SOURCE as u64 + 1).read_to_end(&mut bytes))
        .map_err(|error| format!("Source could not be read: {error}. Restore access and retry."))?;
    if bytes.len() > MAX_SOURCE {
        return Err("Source grew beyond 8 MiB. Prepare it again.".into());
    }
    let sha256 = sha(&bytes);
    let text = String::from_utf8(bytes).map_err(
        |_| "Resource proposals require UTF-8 source text; binary contents were not acquired.",
    )?;
    #[cfg(unix)]
    let mode = {
        use std::os::unix::fs::PermissionsExt;
        Some(metadata.permissions().mode() & 0o7777)
    };
    #[cfg(not(unix))]
    let mode: Option<u32> = None;
    Ok(SavedSource::File {
        text,
        sha256,
        readonly: metadata.permissions().readonly(),
        executable: mode.is_some_and(|mode| mode & 0o111 != 0),
        mode,
    })
}
</ui:copy>

## Represent the chosen ownership scope explicitly

Construction ownership uses the same read-only compiler snapshot as construction readings. Union outputs from saved and supplied draft construction inputs so an absent generated destination remains protected. Pin saved inputs while evaluating the draft. Without a selected construction, retain the existing saved declaration claims and permission metadata and label that narrower scope; draft construction declarations require an explicit entry.

Selecting a narrower construction preserves the main project's ownership claims.
Both saved and supplied draft constructions contribute protected destinations and
input hashes; inconsistent repeated observations refuse instead of blessing a
mixed snapshot. The response lists every construction entry used for protection.

<ui:copy id="resource-input-ownership-model">
/// Reobserve an exact ordinary source path without acquiring compiler context.
/// Publication callers still own generated, live-room and editor authority.
pub(super) fn saved_target(root: &Path, path: &str) -> Result<(PathBuf, SavedSource), String> {
    let full = exact_saved_path(root, path)?;
    let saved = read_saved(&full)?;
    Ok((full, saved))
}

/// Read a retained session with the ordinary file byte limit. Only the
/// immediate, exactly-spelled sessions directory receives read admission.
pub(super) fn saved_session(root: &Path, path: &str) -> Result<SavedSource, String> {
    let Some((parent, name)) = path.rsplit_once('/') else {
        return Err("Select a file in the workspace sessions directory.".into());
    };
    resource_changes::validate_path(name)?;
    if parent != "sessions" {
        let ancestor = parent.strip_suffix("/sessions")
            .ok_or("Select a file in the workspace sessions directory.")?;
        resource_changes::validate_path(ancestor)?;
    }
    let mut names = Names { entries: BTreeMap::new(), count: 0, bytes: 0 };
    let file = exact_child(root, path, &mut names)?;
    read_saved(&file)
}

/// Ordinary source history uses the same exact namespace with its own byte budget.
pub(super) fn exact_saved_path(root: &Path, path: &str) -> Result<PathBuf, String> {
    let mut names = Names {
        entries: BTreeMap::new(),
        count: 0,
        bytes: 0,
    };
    confined(root, path, &mut names)
}
fn default_project_entry(root: &Path) -> Result<Option<String>, String> {
    #[cfg(unix)]{return super::workspace_entry_authority::configured_entry(root);}
    #[cfg(not(unix))]Ok(match read_saved(&root.join("project.md"))? {
        SavedSource::Missing => None,
        SavedSource::File { text, .. } => {
            let document=hick_lang::parse(&text).map_err(|error|format!("Construction entry cannot be parsed: {error}. Correct it before resource changes."))?;
            (!document.find_tags("project").is_empty()).then(|| "project.md".to_string())
        }
    })
}
#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct Ownership {
    pub mode: String,
    pub entry: Option<String>,
    pub protected_entries: Vec<String>,
    pub saved_sources: BTreeMap<String, String>,
    pub draft_sources: BTreeMap<String, String>,
}
/// Includes and reusable fragments can introduce generated ownership too.
/// Unknown parsing remains a refusal, never evidence that a draft is ordinary.
pub(crate) fn contains_construction(source:&str)->Result<bool,String>{let document=hick_lang::parse(source).map_err(|error|format!("Retained ownership cannot be analyzed: {error}. Preserve the source and select its construction context."))?;Ok(document.all_tags().iter().any(|tag|matches!(tag.name.as_str(),"project"|"file"|"entry"|"patch"|"scope"|"exec"|"volume"|"include"|"upstream"|"copy"|"paste")))}
fn ownership(
    root: &Path,
    index: &super::store::DocIndex,
    request: &Request,
) -> Result<(Ownership, BTreeSet<String>), String> {
    ownership_with_entry(root,index,request,None)
}
fn ownership_with_entry(
    root:&Path,index:&super::store::DocIndex,request:&Request,canonical:Option<&str>,
)->Result<(Ownership,BTreeSet<String>),String>{
    let canonical_entry=match canonical {Some(entry)=>Some(entry.to_owned()),None=>default_project_entry(root)?};
    let entry = if let Some(entry) = &request.project_entry {
        resource_changes::validate_path(entry)?;
        Some(entry.clone())
    } else {
        canonical_entry.clone()
    };
    let Some(entry) = entry else {
        for source in request.ownership_sources.values() {
            if contains_construction(source)?            {
                return Err("A draft contains construction declarations without a selected entry. Choose its construction entry before resource changes.".into());
            }
        }
        let generated = super::api::generated_outputs(root, index);
        let targets = resource_changes::targets(&request.edit)?;
        let protected = targets
            .into_iter()
            .filter(|path| super::api::generated_by(&generated, path).is_some())
            .collect();
        return Ok((
            Ownership {
                mode: "saved claims and filesystem permission metadata; no selected construction"
                    .into(),
                entry: None,
                protected_entries: vec![],
                saved_sources: BTreeMap::new(),
                draft_sources: BTreeMap::new(),
            },
            protected,
        ));
    };
    let source = super::source_tests::saved_source(root, &entry)?;
    let before = super::source_tests::scan_with_sources(
        root,
        &super::source_tests::Request {
            path: entry.clone(),
            source: source.clone(),
            project_entry: Some(entry.clone()),
            sources: BTreeMap::new(),
            capture: false,
        },
        None,
    )?;
    let after = super::source_tests::scan_with_sources(
        root,
        &super::source_tests::Request {
            path: entry.clone(),
            source: request
                .ownership_sources
                .get(&entry)
                .cloned()
                .unwrap_or(source),
            project_entry: Some(entry.clone()),
            sources: request.ownership_sources.clone(),
            capture: false,
        },
        Some(&before.source_texts),
    )?;
    let base = Path::new(&entry).parent().unwrap_or(Path::new(""));
    let mut generated = BTreeSet::new();
    let targets = resource_changes::targets(&request.edit)?;
    for scan in [&before, &after] {
        generated.extend(declared_volume_targets(root, &scan.source_texts, &targets)?);
        let tree=scan.tree.as_ref().ok_or("Construction ownership is unavailable. Choose a valid project entry before resource changes.")?;
        for path in tree.entries().keys() {
            generated.insert(super::source_tests::relative(base, path)?);
        }
    }
    let mut saved_sources = before.source_hashes;
    let mut draft_sources = after.source_hashes;
    let mut protected_entries = vec![entry.clone()];
    if request.project_entry.is_some()
        && canonical_entry.as_deref().is_some_and(|root| root != entry)
    {
        // A selected reading context cannot remove the main project's ownership.
        let canonical_request = Request {unaddressed_sources:request.unaddressed_sources.clone(),
            context: request.context.clone(),
            edit: request.edit.clone(),
            drafts: request.drafts.clone(),
            project_entry: None,
            ownership_sources: request.ownership_sources.clone(),
            saved_guards: request.saved_guards.clone(),
        };
        let (canonical, protected) = ownership(root, index, &canonical_request)?;
        generated.extend(protected);
        for (current, extra) in [
            (&mut saved_sources, canonical.saved_sources),
            (&mut draft_sources, canonical.draft_sources),
        ] {
            for (path, hash) in extra {
                if current.get(&path).is_some_and(|previous| previous != &hash) {
                    return Err(
                        "Construction inputs changed during ownership acquisition. Prepare again."
                            .into(),
                    );
                }
                current.insert(path, hash);
            }
        }
        protected_entries.extend(canonical.protected_entries);
    }
    Ok((
        Ownership {
            mode: "compiler outputs and declared volume scopes from saved and supplied draft construction inputs".into(),
            entry: Some(entry),
            protected_entries,
            saved_sources,
            draft_sources,
        },
        generated,
    ))
}
</ui:copy>

## Combine saved observations with explicit draft overlays

Discover every source and destination before reading. Reject unrelated supplied drafts, stale editor bases, oversized inputs and unavailable targets as one acquisition. The resulting source capabilities intersect saved permissions, parent availability, generated ownership and the editor’s own availability flag. Return concrete refusal reasons with readable source facts; no file or directory is created.

### Keep every retained construction draft inside proven ownership

An unnamed or retained deleted editor is still authored text. Its declarations
cannot disappear from ownership merely because its label lacks a Markdown suffix.
Adapters include every named retained source in `ownership_sources` and keep
unaddressed text in the separate `unaddressed_sources` map keyed by opaque editor
identity. An opaque editor identity never names a filesystem path, including when
a same-spelled real path exists.
Plain unnamed notes do not create output claims. A declaration-bearing source must
have both a real saved baseline and an exact source hash in the selected compiler
context; otherwise refuse the complete proposal before any recovery or source IO.
This validation runs after selected/canonical ownership scopes have been merged.
A named new contributor is different from anonymous text: it may participate only
when the same complete ordered plan explicitly creates that exact source text and
the selected construction already proves its draft hash. Reuse the resource plan
builder to prove this case instead of recognizing a second edit syntax.

<ui:copy id="resource-input-retained-ownership">
fn retained_ownership(root:&Path,request:&Request,ownership:&Ownership,sources:&BTreeMap<String,SourceState>,scope:Option<&AcquisitionScope>)->Result<(),String>{
 if let Some(scope)=scope {scope.validate_orphan_sources(sources)?;}
 let mut candidate=None;
 for text in request.unaddressed_sources.values(){if contains_construction(text)?{return Err("An unaddressed retained construction draft has no saved namespace authority. Preserve it, assign its authored source and select its construction before changing the namespace.".into())}}
 for(path,text)in &request.ownership_sources{
  if !contains_construction(text)?{continue}
  resource_changes::validate_path(path)?;
  if scope.is_some_and(|scope|sources.get(path).is_some_and(|source|scope.permits_retained_source(path,source,text))){continue;}
  if ownership.draft_sources.get(path)!=Some(&sha(text.as_bytes())){return Err(format!("Retained construction source {path} is outside the proven selected context. Preserve its draft and select its construction before changing the namespace."))}
  let(_,saved)=saved_target(root,path)?;
  match saved{
   SavedSource::File{text:saved,..}=>{if ownership.saved_sources.get(path)!=Some(&sha(saved.as_bytes())){return Err("Saved construction source changed outside its proven ownership context.".into())}},
   SavedSource::Missing=>{
    if candidate.is_none(){candidate=Some(resource_changes::prepare(resource_changes::Request{context:request.context.clone(),title:"Check new construction ownership".into(),edit:request.edit.clone(),sources:sources.clone()})?)}
    if !candidate.as_ref().unwrap().patches.iter().any(|patch|patch.path==*path&&matches!(&patch.before,SourceState::Missing{..})&&matches!(&patch.after,SourceState::File{text:after,..} if after==text)){return Err("A missing named construction must be created with exactly that text in the same complete selected proposal. No implicit file identity was supplied.".into())}
   }
  }
 }
 Ok(())
}
</ui:copy>

A missing named draft normally refuses before planning. Interrupted-entry acquisition has one separate engine-issued exception: its held scope validates the exact original retained winner, current producer checkpoint and live intent before and after the read. Only that scope can return a logical orphan File. The saved state remains Missing and receives no existing-file guard. Current compiler ownership is read from the proven physically present alias and real contributors, unioned with the original retained generated targets. The complete engine projection must validate orphan transfer before the retained-ownership exemption applies. Neither a caller flag nor equal text grants this scope; ordinary captures use the unchanged no-scope path.

<ui:copy id="resource-input-capture">
fn captured_file_guard(root:&Path,path:&str,saved:&SavedSource)->Result<String,String>{
 let(full,current)=saved_target(root,path)?;if &current!=saved{return Err(format!("Saved source changed while capturing its physical guard: {path}"))}
 let observed=super::source_history::read_observed(root,&full,path)?;let SavedSource::File{text,..}=saved else{return Err("Missing sources do not inherit an existing-file save guard.".into())};
 if &observed.source!=text{return Err(format!("Source changed while acquiring its exact physical observation: {path}"))}
 let guard=observed.save_guard.ok_or_else(||observed.save_guard_reason.unwrap_or("Physical source observation is unavailable.".into()))?;
 super::source_history::validate_observed_guard(root,&full,path,&guard)?;if read_saved(&full)?!=*saved{return Err(format!("Source permissions or bytes changed while capturing: {path}"))}Ok(guard)
}
pub(super) fn validate_guard_map(root:&Path,guards:&BTreeMap<String,String>,published:&BTreeSet<String>)->Result<(),String>{
 for(path,guard)in guards{if !published.contains(path){super::resource_changes::validate_path(path)?;super::source_history::validate_observed_guard(root,&root.join(path),path,guard)?}}Ok(())
}
fn logical_source_identity()->Result<String,String>{
 let mut nonce=[0u8;16];getrandom::fill(&mut nonce).map_err(|error|format!("Source identity could not be captured: {error}. Retry the proposal."))?;Ok(hex::encode(nonce))
}
fn capture(
    root: &Path,
    index: &super::store::DocIndex,
    identity: &RootIdentity,
    request: Request,
) -> Result<Inputs, String> {
    capture_with_scope(root,index,identity,&request,None)
}
fn capture_with_scope(
    root:&Path,index:&super::store::DocIndex,identity:&RootIdentity,request:&Request,scope:Option<&AcquisitionScope>,
)->Result<Inputs,String>{
    if let Some(scope)=scope {scope.check(root,&request)?;}
    if request.saved_guards.len()>4096||request.saved_guards.values().any(|guard|guard.len()>16*1024)||request.saved_guards.values().map(String::len).sum::<usize>()>4*1024*1024{return Err("Captured physical source metadata exceeds its bounded capacity.".into())}
    if request.context.is_empty() || request.context.len() > 4096 {
        return Err(
            "Capture the current workspace/provider context before acquiring resource inputs."
                .into(),
        );
    }
    if request.ownership_sources.len().saturating_add(request.unaddressed_sources.len()) > 4096
        || request.unaddressed_sources.values().any(|source|source.len()>MAX_SOURCE)
        || request.unaddressed_sources.values().map(String::len).sum::<usize>().saturating_add(request.ownership_sources.values().map(String::len).sum::<usize>())>MAX_INPUT
        || request
            .ownership_sources
            .values()
            .any(|source| source.len() > MAX_SOURCE)
        || request
            .ownership_sources
            .values()
            .map(String::len)
            .sum::<usize>()
            > MAX_INPUT
    {
        return Err(
            "Draft construction context is too large. Narrow the resource proposal.".into(),
        );
    }
    let workspace = identity.check(root)?.to_owned();
    let root = root.canonicalize().map_err(|error| error.to_string())?;
    let paths = resource_changes::targets(&request.edit)?;
    let selected: BTreeSet<_> = paths.iter().cloned().collect();
    if request.drafts.keys().any(|path| !selected.contains(path)) {
        return Err("A draft was supplied outside this proposal’s discovered source set. Acquire the exact target set again.".into());
    }
    let (ownership,mut generated)=if let Some(scope)=scope {
        let compiler=scope.compiler_request(&request);
        ownership_with_entry(&root,index,&compiler,Some(scope.canonical_entry()))?
    }else{ownership(&root,index,&request)?};
    if let Some(scope)=scope {generated.extend(scope.retained_generated_targets(&paths)?);}
    let mut names = Names {
        entries: BTreeMap::new(),
        count: 0,
        bytes: 0,
    };
    let (mut sources, mut saved) = (BTreeMap::new(), BTreeMap::new());let mut saved_guards=BTreeMap::new();
    let mut refusals = BTreeMap::new();
    let mut size = 0usize;
    for path in paths {
        let full = confined(&root, &path, &mut names)?;
        let observed = read_saved(&full)?;
        let parent = full.parent().ok_or("Source needs a parent directory.")?;
        let parent_writable = match std::fs::metadata(parent) {
            Ok(metadata) => metadata.is_dir() && !metadata.permissions().readonly(),
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => false,
            Err(error) => {
                return Err(format!(
                    "Source parent cannot be inspected: {error}. Restore access and retry."
                ));
            }
        };
        let source = match &observed {
            SavedSource::Missing => {
                let orphan=scope.map(|scope|scope.orphan_draft(&path,&request,&observed)).transpose()?.flatten();
                if let Some(draft)=orphan {
                    if draft.text.len()>MAX_SOURCE{return Err("Retained orphan draft exceeds its bounded source size.".into());}
                    size=size.saturating_add(draft.text.len());
                    let writable=parent_writable&&!generated.contains(&path)&&draft.writable;
                    // Logical editor identity is not a saved preimage. No old
                    // guard is inserted into the actual saved-source guard map.
                    SourceState::File{identity:logical_source_identity()?,text:draft.text,writable,removable:writable,version:draft.version}
                }else{
                    if request.drafts.contains_key(&path) {
                        return Err(format!(
                            "Saved source disappeared or a named draft has no saved baseline: {path}. Preserve it and choose a new destination explicitly."
                        ));
                    }
                    SourceState::Missing {creatable:parent_writable&&!generated.contains(&path)}
                }
            }
            SavedSource::File {
                text,
                sha256,
                readonly,
                ..
            } => {
                let guard=captured_file_guard(&root,&path,&observed)?;
                let draft = request.drafts.get(&path);
                if let Some(draft)=draft {if draft.save_guard.as_deref()!=Some(guard.as_str()){return Err(format!("The editor has no matching originally loaded physical source guard: {path}. Preserve its draft, compare or reopen the exact source, then prepare again."))}}
                if let Some(provided)=request.saved_guards.get(&path){if provided!=&guard{return Err(format!("Retained source physical identity changed: {path}. No equal-byte replacement was adopted."))}}
                saved_guards.insert(path.clone(),guard);
                if let Some(draft) = draft {
                    if draft.text.len() > MAX_SOURCE || draft.base_sha256 != *sha256 {
                        return Err(format!(
                            "Saved source changed since the editor’s base: {path}. Preserve the draft, compare or reload, and prepare again."
                        ));
                    }
                }
                let text = draft.map_or(text, |draft| &draft.text).clone();
                size = size.saturating_add(text.len());
                let writable = !*readonly
                    && parent_writable
                    && !generated.contains(&path)
                    && draft.is_none_or(|draft| draft.writable);
                SourceState::File {
                    identity: logical_source_identity()?,
                    text,
                    writable,
                    removable: writable,
                    version: draft.and_then(|draft| draft.version),
                }
            }
        };
        if let SavedSource::File { text, .. } = &observed {
            size = size.saturating_add(text.len());
        }
        if size > MAX_INPUT {
            return Err("Resource input snapshot exceeds 16 MiB. Narrow the proposal.".into());
        }
        let allowed = match &source {
            SourceState::File { writable, .. } => *writable,
            SourceState::Missing { creatable } => *creatable,
        };
        if !allowed {
            let reason = if generated.contains(&path) {
                "Generated output cannot be changed directly. Open Construction reading and edit its authored source."
            } else if !parent_writable {
                "The source or destination folder is missing or read-only. Restore access or choose an existing writable folder."
            } else if matches!(&observed, SavedSource::File { readonly: true, .. }) {
                "The saved source is read-only. Restore access before preparing this change."
            } else {
                "The editor marked this source unavailable for changes. Open its authored source or finish the pending change, then prepare again."
            };
            refusals.insert(path.clone(), reason.to_string());
        }
        sources.insert(path.clone(), source);
        saved.insert(path, observed);
    }
    identity.check(&root)?;
    retained_ownership(&root,&request,&ownership,&sources,scope)?;
    for(path,expected_hash)in &ownership.saved_sources{
        let(_,saved)=saved_target(&root,path)?;let SavedSource::File{sha256,..}=&saved else{return Err(format!("Saved construction input disappeared: {path}"))};if sha256!=expected_hash{return Err(format!("Saved construction bytes changed: {path}"))}
        let guard=if let Some(guard)=saved_guards.get(path){guard.clone()}else{captured_file_guard(&root,path,&saved)?};
        let provided=request.saved_guards.get(path).or_else(||request.drafts.get(path).and_then(|draft|draft.save_guard.as_ref()));
        if provided.is_some_and(|provided|provided!=&guard)||request.ownership_sources.contains_key(path)&&provided.is_none(){return Err(format!("Construction input has no matching captured physical source guard: {path}. Retain its draft and compare the exact saved source."))}
        saved_guards.insert(path.clone(),guard);
    }
    identity.check(&root)?;
    let result = Inputs {
        version: 1,
        context: request.context.clone(),
        workspace,
        ownership,
        sources,
        saved_sources: saved,
        saved_guards,
        refusals,
        source_files_modified: false,
    };
    if serde_json::to_vec(&result)
        .map_err(|error| error.to_string())?
        .len()
        > MAX_INPUT
    {
        return Err(
            "Resource input response exceeds its interactive JSON budget. Narrow the proposal."
                .into(),
        );
    }
    if let Some(scope)=scope {scope.check(&root,&request)?;}
    Ok(result)
}
</ui:copy>

## Keep acquisition off the editor and verify live rooms

At most two blocking acquisitions run at once; unrelated routes do not share this gate. After the read, refuse any live document room that differs from the saved baseline, then recheck root identity. For a scope-validated missing-old logical File, the original draft base hash is checked against any retained live room; no old File save guard or missing disk body is fabricated. Ordinary missing destinations retain their original behavior. These are preconditions for preparing a proposal, not authorization to publish it. A later write must revalidate saved and editor revisions independently.

<ui:copy id="resource-input-independent-handler">
static INPUT_READS: tokio::sync::Semaphore = tokio::sync::Semaphore::const_new(2);
pub async fn inspect(
    State(state): State<LocalState>,
    Json(request): Json<Request>,
) -> ApiResult<Json<Inputs>> {
    state
        .resource_root
        .ready()
        .await
        .map_err(ApiError::unprocessable)?;
    let permit = INPUT_READS.try_acquire().map_err(|_| {
        ApiError::conflict(
            "Resource analysis is busy. Let the current read finish and prepare again.",
        )
    })?;
    let root = state.index.root().to_path_buf();
    let index = state.index.clone();
    let identity = state.resource_root.clone();
    let capture_state = state.clone();
    let (result, orphan_bases, recovery, request) = tokio::task::spawn_blocking(move || {
        let _permit = permit;
        let recovery = super::workspace_entry_authority::transitions::capture_scope(&capture_state, &request)?;
        let result = capture_with_scope(&root, &index, &identity, &request, recovery.as_ref())?;
        let mut orphan_bases=BTreeMap::new();
        for(path,saved)in &result.saved_sources {
            if matches!(saved,SavedSource::Missing)&&matches!(result.sources.get(path),Some(SourceState::File{..})){
                let draft=request.drafts.get(path).ok_or("A logical orphan has no originally retained draft baseline")?;
                orphan_bases.insert(path.clone(),draft.base_sha256.clone());
            }
        }
        Ok::<_,String>((result, orphan_bases, recovery, request))
    })
    .await
    .map_err(|error| {
        ApiError::internal(format!(
            "Resource input acquisition failed: {error}. Prepare the proposal again."
        ))
    })?
    .map_err(ApiError::unprocessable)?;
    for (path, saved) in &result.saved_sources {
        if matches!(saved,SavedSource::Missing)&&!orphan_bases.contains_key(path){continue;}
        let id=state.index.id_for_path(path);
        if let Some(room)=state.rooms.get(&id).await {
            let source=room.text().await;
            let current=match saved {
                SavedSource::File{text,..}=>source==*text,
                SavedSource::Missing=>orphan_bases.get(path).is_none_or(|original|sha(source.as_bytes())==*original),
            };
            if !current {
                return Err(ApiError::conflict(format!(
                    "A live document differs from its saved baseline: {path}. Save or reconcile that document before resource changes."
                )));
            }
        }
    }
    let root = state.index.root().to_path_buf();
    let identity = state.resource_root.clone();
    let expected = result.workspace.clone();
    tokio::task::spawn_blocking(move || {
        let current = identity.check(&root)?;
        if current != expected {
            return Err(
                "Workspace root changed during acquisition. Reconnect and prepare again.".into(),
            );
        }
        if let Some(scope) = recovery {
            scope.check(&root, &request)?;
        }
        Ok::<_, String>(())
    })
    .await
    .map_err(|error| ApiError::internal(error.to_string()))?
    .map_err(ApiError::conflict)?;
    Ok(Json(result))
}
</ui:copy>

## Exercise saved/draft and ownership boundaries

Capture a dirty source without changing saved bytes or creating a destination. Check stale bases, unrelated drafts, binary/directory refusal, missing parents, saved/draft compiler ownership of absent outputs, symbolic links and root replacement. These witnesses cover acquisition, not frontend application or filesystem publication.

<ui:copy id="resource-input-read-witnesses">
#[cfg(test)]
mod tests {
    use super::*;
    fn fixture(edit: Value) -> Request {
        Request {unaddressed_sources:BTreeMap::new(),
            context: "fixture".into(),
            edit,
            drafts: BTreeMap::new(),
            project_entry: None,
            ownership_sources: BTreeMap::new(),
            saved_guards: BTreeMap::new(),
        }
    }
    fn capture_at(root: &Path, request: Request) -> Result<Inputs, String> {
        let index = super::super::store::DocIndex::scan(root).unwrap();
        let identity = RootIdentity::bind(root);
        capture(root, &index, &identity, request)
    }
    #[test]
    fn saved_bytes_and_unsaved_drafts_are_separate_and_no_resource_is_published() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        std::fs::write(root.join("a.py"), "saved\n").unwrap();
        let mut request = fixture(
            json!({"documentChanges":[{"kind":"rename","oldUri":"hick:///a.py","newUri":"hick:///b.py"}]}),
        );
        request.drafts.insert(
            "a.py".into(),
            Draft {
                save_guard:super::super::source_history::read_observed(root,&root.join("a.py"),"a.py").unwrap().save_guard,
                text: "saved\n# draft\n".into(),
                base_sha256: sha(b"saved\n"),
                version: Some(7),
                writable: true,
            },
        );
        let inputs = capture_at(root, request).unwrap();
        assert!(
            matches!(&inputs.sources["a.py"],SourceState::File{text,version:Some(7),..} if text=="saved\n# draft\n")
        );
        assert!(
            matches!(&inputs.saved_sources["a.py"],SavedSource::File{text,..} if text=="saved\n")
        );
        assert_eq!(inputs.saved_sources["b.py"], SavedSource::Missing);
        assert!(matches!(
            inputs.sources["b.py"],
            SourceState::Missing { creatable: true }
        ));
        assert!(!inputs.workspace.is_empty());
        assert_eq!(std::fs::read(root.join("a.py")).unwrap(), b"saved\n");
        assert!(!root.join("b.py").exists());
    }
    #[test]
    fn originally_loaded_physical_guard_refuses_equal_byte_recreation_and_old_inputs(){
        let temp=tempfile::tempdir().unwrap();let root=temp.path();std::fs::write(root.join("a.py"),"same").unwrap();
        let loaded=super::super::source_history::read_observed(root,&root.join("a.py"),"a.py").unwrap().save_guard.unwrap();
        let mut request=fixture(json!({"changes":{"hick:///a.py":[]}}));request.drafts.insert("a.py".into(),Draft{text:"same".into(),base_sha256:sha(b"same"),version:None,writable:true,save_guard:None});
        assert!(capture_at(root,request.clone()).unwrap_err().contains("originally loaded"));request.drafts.get_mut("a.py").unwrap().save_guard=Some(loaded);
        let before=capture_at(root,request.clone()).unwrap();let unchanged=capture_at(root,request.clone()).unwrap();assert_eq!(before.saved_guards,unchanged.saved_guards);
        std::fs::rename(root.join("a.py"),root.join("original.py")).unwrap();std::fs::write(root.join("a.py"),"same").unwrap();assert!(capture_at(root,request.clone()).unwrap_err().contains("originally loaded"));
        request.drafts.clear();let independent=capture_at(root,request).unwrap();assert_eq!(before.saved_sources,independent.saved_sources);assert_ne!(before.saved_guards,independent.saved_guards);
        let plan=super::super::resource_changes::ResourcePlan{version:1,context:before.context.clone(),title:"Inspect physical revision".into(),patches:vec![],annotations:vec![]};assert!(validate_candidate(&before,&independent,&plan).is_err());assert_eq!(std::fs::read_to_string(root.join("a.py")).unwrap(),"same");assert!(!root.join(".hick-cache").exists());
    }
    #[test]
    fn stale_bases_and_unknown_drafts_refuse_instead_of_overwriting_external_changes() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        std::fs::write(root.join("a.py"), "external").unwrap();
        let edit = json!({"changes":{"hick:///a.py":[]}});
        let mut request = fixture(edit);
        request.drafts.insert(
            "a.py".into(),
            Draft {
                save_guard:super::super::source_history::read_observed(root,&root.join("a.py"),"a.py").unwrap().save_guard,
                text: "my draft".into(),
                base_sha256: sha(b"old"),
                version: None,
                writable: true,
            },
        );
        assert!(
            capture_at(root, request)
                .unwrap_err()
                .contains("Saved source changed")
        );
        let mut request = fixture(json!({"changes":{"hick:///a.py":[]}}));
        request.drafts.insert(
            "unrelated.py".into(),
            Draft {
                save_guard:super::super::source_history::read_observed(root,&root.join("a.py"),"a.py").unwrap().save_guard,
                text: "draft".into(),
                base_sha256: sha(b"old"),
                version: None,
                writable: true,
            },
        );
        assert!(
            capture_at(root, request)
                .unwrap_err()
                .contains("outside this proposal")
        );
        assert_eq!(std::fs::read(root.join("a.py")).unwrap(), b"external");
    }
    #[test]
    fn ordinary_missing_draft_cannot_borrow_an_old_guard_or_request_a_scope() {
        let temp=tempfile::tempdir().unwrap();let root=temp.path();
        std::fs::write(root.join("a.py"),"saved baseline").unwrap();
        let old=super::super::source_history::read_observed(root,&root.join("a.py"),"a.py").unwrap().save_guard;
        std::fs::rename(root.join("a.py"),root.join("retained.py")).unwrap();
        let mut request=fixture(json!({"changes":{"hick:///a.py":[]}}));
        request.drafts.insert("a.py".into(),Draft{save_guard:old,text:"retained orphan draft".into(),base_sha256:sha(b"saved baseline"),version:Some(7),writable:true});
        let error=capture_at(root,request.clone()).unwrap_err();assert!(error.contains("Saved source disappeared"),"{error}");
        let mut caller=serde_json::to_value(request).unwrap();caller["acquisition_scope"]=json!({"canonical_entry":"a.py","allow_orphan":true});
        assert!(serde_json::from_value::<Request>(caller).is_err(),"Only the engine may issue the typed scope; no caller flag opts into recovery");
        assert!(!root.join("a.py").exists());assert_eq!(std::fs::read_to_string(root.join("retained.py")).unwrap(),"saved baseline");
    }
    #[test]
    fn saved_and_draft_compiler_constructions_protect_missing_generated_destinations() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let entry = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:project sources=\"part.md\"/></h:doc>";
        let part = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:file path=\"generated.py\">value = 1</h:file></h:doc>";
        std::fs::write(root.join("project.md"), entry).unwrap();
        std::fs::write(root.join("part.md"), part).unwrap();
        let mut request = fixture(
            json!({"documentChanges":[{"kind":"create","uri":"hick:///generated.py"},{"kind":"create","uri":"hick:///draft-generated.py"}]}),
        );
        request.saved_guards.insert("part.md".into(),super::super::source_history::read_observed(root,&root.join("part.md"),"part.md").unwrap().save_guard.unwrap());
        request.ownership_sources.insert(
            "part.md".into(),
            part.replace("generated.py", "draft-generated.py"),
        );
        let inputs = capture_at(root, request).unwrap();
        for path in ["generated.py", "draft-generated.py"] {
            assert_eq!(inputs.saved_sources[path], SavedSource::Missing);
            assert!(matches!(
                inputs.sources[path],
                SourceState::Missing { creatable: false }
            ));
            assert!(!root.join(path).exists());
        }
        assert_eq!(inputs.ownership.entry.as_deref(), Some("project.md"));
        assert!(inputs.ownership.saved_sources.contains_key("part.md"));
        assert_ne!(
            inputs.ownership.saved_sources["part.md"],
            inputs.ownership.draft_sources["part.md"]
        );
    }

    #[test]
    fn a_selected_construction_cannot_hide_main_project_outputs() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let entry = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:project sources=\"part.md\"/></h:doc>";
        let part = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:file path=\"main-generated.py\">main</h:file></h:doc>";
        let other = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:file path=\"other-generated.py\">other</h:file></h:doc>";
        std::fs::write(root.join("project.md"), entry).unwrap();
        std::fs::write(root.join("part.md"), part).unwrap();
        std::fs::write(
            root.join("other.md"),
            entry.replace("part.md", "other-part.md"),
        )
        .unwrap();
        std::fs::write(root.join("other-part.md"), other).unwrap();
        let mut request = fixture(json!({"documentChanges":[
            {"kind":"create","uri":"hick:///main-generated.py"},
            {"kind":"create","uri":"hick:///draft-generated.py"},
            {"kind":"create","uri":"hick:///other-generated.py"}
        ]}));
        request.saved_guards.insert("part.md".into(),super::super::source_history::read_observed(root,&root.join("part.md"),"part.md").unwrap().save_guard.unwrap());
        request.project_entry = Some("other.md".into());
        request.ownership_sources.insert(
            "part.md".into(),
            part.replace("main-generated.py", "draft-generated.py"),
        );
        let inputs = capture_at(root, request).unwrap();
        assert_eq!(inputs.ownership.entry.as_deref(), Some("other.md"));
        assert_eq!(
            inputs.ownership.protected_entries,
            ["other.md", "project.md"]
        );
        for path in [
            "main-generated.py",
            "draft-generated.py",
            "other-generated.py",
        ] {
            assert!(matches!(
                inputs.sources[path],
                SourceState::Missing { creatable: false }
            ));
            assert!(!root.join(path).exists());
        }
        for path in ["project.md", "part.md", "other.md", "other-part.md"] {
            assert!(inputs.ownership.saved_sources.contains_key(path));
            assert!(inputs.ownership.draft_sources.contains_key(path));
        }
        assert_ne!(
            inputs.ownership.saved_sources["part.md"],
            inputs.ownership.draft_sources["part.md"]
        );
    }

    #[test]
    fn directories_binary_files_and_missing_parents_never_become_editable_source_files() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        std::fs::create_dir(root.join("folder")).unwrap();
        std::fs::write(root.join("binary.py"), [255, 254]).unwrap();
        for path in ["folder", "binary.py"] {
            assert!(
                capture_at(
                    root,
                    fixture(json!({"changes":{(format!("hick:///{path}")):[]}}))
                )
                .is_err()
            );
        }
        let inputs = capture_at(
            root,
            fixture(json!({"documentChanges":[{"kind":"create","uri":"hick:///absent/new.py"}]})),
        )
        .unwrap();
        assert!(matches!(
            inputs.sources["absent/new.py"],
            SourceState::Missing { creatable: false }
        ));
        assert!(!root.join("absent").exists());
    }
    #[cfg(unix)]
    #[test]
    fn root_replacement_and_symbolic_links_are_refused() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().join("workspace");
        std::fs::create_dir(&root).unwrap();
        std::fs::write(root.join("a.py"), "source").unwrap();
        let identity = RootIdentity::bind(&root);
        let id = identity.check(&root).unwrap().to_owned();
        std::fs::rename(&root, temp.path().join("original")).unwrap();
        std::fs::create_dir(&root).unwrap();
        assert!(identity.check(&root).is_err());
        assert!(!id.is_empty());
        std::os::unix::fs::symlink(temp.path().join("original/a.py"), root.join("link.py"))
            .unwrap();
        assert!(capture_at(&root, fixture(json!({"changes":{"hick:///link.py":[]}}))).is_err());
        assert_eq!(
            std::fs::read(temp.path().join("original/a.py")).unwrap(),
            b"source"
        );
    }
    #[test]
    fn dirty_volume_folders_protect_unproduced_resource_names() {
        let temp=tempfile::tempdir().unwrap();let root=temp.path();
        let entry="<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:project sources=\"part.md\"/></h:doc>";
        let part="<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:volume output=\"old-out\"/><h:file path=\"existing.py\">x</h:file></h:doc>";
        std::fs::write(root.join("project.md"),entry).unwrap();std::fs::write(root.join("part.md"),part).unwrap();
        for folder in ["old-out","new-out","new-out-sibling"]{std::fs::create_dir(root.join(folder)).unwrap();}
        let edit=json!({"documentChanges":[{"kind":"create","uri":"hick:///old-out/fresh.ts"},{"kind":"create","uri":"hick:///new-out/fresh.ts"},{"kind":"create","uri":"hick:///new-out-sibling/fresh.ts"}]});
        let mut request=fixture(edit);request.ownership_sources.insert("part.md".into(),part.replace("old-out","new-out"));
        request.saved_guards.insert("part.md".into(),super::super::source_history::read_observed(root,&root.join("part.md"),"part.md").unwrap().save_guard.unwrap());
        let inputs=capture_at(root,request).unwrap();
        for path in ["old-out/fresh.ts","new-out/fresh.ts"]{assert!(matches!(inputs.sources[path],SourceState::Missing{creatable:false}));assert!(!root.join(path).exists());}
        assert!(matches!(inputs.sources["new-out-sibling/fresh.ts"],SourceState::Missing{creatable:true}));
        assert_eq!(std::fs::read_to_string(root.join("part.md")).unwrap(),part);
    }
}
</ui:copy>

## Revalidate a complete candidate against fresh observations

Fresh acquisition intentionally allocates new draft identities. Revalidation compares source bytes, version stamps and capabilities while keeping the reviewed plan’s identities for its ordered namespace transition. Exact saved states, held root scope and ownership snapshots must still agree. This returns a new namespace only; it authorizes no filesystem publication.

<ui:copy id="resource-input-fresh-candidate">
pub(crate) fn validate_candidate(
    captured: &Inputs,
    fresh: &Inputs,
    plan: &super::resource_changes::ResourcePlan,
) -> Result<BTreeMap<String, SourceState>, String> {
    fn same(a: &SourceState, b: &SourceState) -> bool {
        match (a, b) {
            (SourceState::Missing { creatable: a }, SourceState::Missing { creatable: b }) => {
                a == b
            }
            (
                SourceState::File {
                    text: a,
                    writable: aw,
                    removable: ar,
                    version: av,
                    ..
                },
                SourceState::File {
                    text: b,
                    writable: bw,
                    removable: br,
                    version: bv,
                    ..
                },
            ) => a == b && aw == bw && ar == br && av == bv,
            _ => false,
        }
    }
    if captured.version != 1
        || fresh.version != 1
        || captured.source_files_modified
        || fresh.source_files_modified
        || captured.workspace != fresh.workspace
        || captured.context != fresh.context
        || captured.saved_sources != fresh.saved_sources
        || captured.saved_guards != fresh.saved_guards
        || captured.ownership != fresh.ownership
        || captured.sources.len() != fresh.sources.len()
        || !captured.sources.iter().all(|(path, state)| {
            fresh
                .sources
                .get(path)
                .is_some_and(|value| same(state, value))
        })
    {
        return Err("Saved source, workspace identity, construction ownership or draft acquisition changed. Prepare the whole resource proposal again.".into());
    }
    let after = plan.apply(&fresh.context, &captured.sources)?;
    for patch in &plan.patches {
        if !matches!(
            fresh.sources.get(&patch.path),
            Some(SourceState::File { writable: true, .. })
                | Some(SourceState::Missing { creatable: true })
        ) {
            return Err(format!(
                "Resource target is unavailable for publication: {}. Prepare again without unavailable targets.",
                patch.path
            ));
        }
    }
    Ok(after)
}
</ui:copy>

## Exercise final namespace ownership before any publication

Analyze source changes that introduce a generated destination and refuse direct writes to it. Follow an entry identity through a move; refuse a removed dependency and an unowned construction fragment. Permit a fragment owned by the candidate draft layer even when the saved layer has not linked it yet. Fresh draft identities may change, but source bytes, root scope, capabilities and saved ownership remain exact. No source or generated output is created by these checks.

<ui:copy id="resource-candidate-ownership-tests">
#[cfg(test)]
mod candidate_tests {
    use super::*;
    use crate::serve::{resource_candidates, resource_changes};
    fn project(root: &Path) -> (String, String) {
        let entry="<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:project sources=\"part.md\"/></h:doc>".to_string();
        let part="<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:file path=\"before.py\">value = 1</h:file></h:doc>".to_string();
        std::fs::write(root.join("project.md"), &entry).unwrap();
        std::fs::write(root.join("part.md"), &part).unwrap();
        (entry, part)
    }
    fn request(edit: Value) -> Request {
        Request {unaddressed_sources:BTreeMap::new(),
            context: "candidate".into(),
            edit,
            drafts: BTreeMap::new(),
            project_entry: None,
            ownership_sources: BTreeMap::new(),
            saved_guards: BTreeMap::new(),
        }
    }
    fn text(path: &str, before: &str, after: &str) -> Value {
        json!({"textDocument":{"uri":format!("hick:///{path}"),"version":null},"edits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":before.encode_utf16().count()}},"newText":after}]})
    }
    fn analyze(root: &Path, request: &Request) -> Result<resource_candidates::Facts, String> {
        let index = crate::serve::store::DocIndex::scan(root).unwrap();
        let identity = RootIdentity::bind(root);
        let captured = capture(root, &index, &identity, request.clone())?;
        let fresh = capture(root, &index, &identity, request.clone())?;
        let plan = resource_changes::prepare(resource_changes::Request {
            context: request.context.clone(),
            title: "Candidate namespace".into(),
            edit: request.edit.clone(),
            sources: captured.sources.clone(),
        })?;
        resource_candidates::analyze(root, &captured, &fresh, request, &plan)
    }
    #[test]
    fn candidate_generated_destinations_are_protected_before_source_publication() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let (_, part) = project(root);
        let updated = part.replace("before.py", "after.py");
        let request = request(
            json!({"documentChanges":[text("part.md",&part,&updated),{"kind":"create","uri":"hick:///after.py"}]}),
        );
        let facts = analyze(root, &request).unwrap();
        assert_eq!(facts.protected_targets, ["after.py"]);
        assert!(facts.saved.output_paths.contains("after.py"));
        assert!(facts.draft.output_paths.contains("after.py"));
        assert_ne!(
            facts.checked_saved_sources["part.md"],
            facts.saved.source_hashes["part.md"]
        );
        assert!(!facts.source_files_modified);
        assert_eq!(std::fs::read_to_string(root.join("part.md")).unwrap(), part);
        assert!(!root.join("after.py").exists());
    }
    #[test]
    fn candidate_receipts_expose_engine_chosen_creation_and_move_metadata() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        project(root);
        std::fs::write(root.join("old.py"), "old\n").unwrap();
        let previous = saved_target(root, "old.py").unwrap().1;
        let request = request(json!({"documentChanges":[
            {"kind":"rename","oldUri":"hick:///old.py","newUri":"hick:///moved.py"},
            {"kind":"create","uri":"hick:///new.py"},
            text("new.py", "", "new\n")
        ]}));
        let facts = analyze(root, &request).unwrap();
        assert_eq!(facts.saved_sources["old.py"], SavedSource::Missing);
        assert_eq!(facts.saved_sources["moved.py"], previous);
        let SavedSource::File { text, sha256, mode, readonly, executable } = &facts.saved_sources["new.py"] else { panic!("missing saved candidate") };
        assert_eq!(text, "new\n");
        assert_eq!(sha256, &sha(text.as_bytes()));
        assert!(!readonly && !executable);
        assert_eq!(*mode, if cfg!(unix) { Some(0o600) } else { None });
        assert_eq!(facts.saved_sources.len(), 3);
        assert!(!root.join("new.py").exists());
        assert!(!root.join("moved.py").exists());
        assert_eq!(std::fs::read_to_string(root.join("old.py")).unwrap(), "old\n");
    }
    #[test]
    fn source_changes_can_change_constructed_outputs_without_writing_them() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let (_, part) = project(root);
        let updated = part.replace("before.py", "after.py");
        let request = request(json!({"documentChanges":[text("part.md",&part,&updated)]}));
        let facts = analyze(root, &request).unwrap();
        assert!(facts.protected_targets.is_empty());
        assert!(facts.saved.output_paths.contains("after.py"));
        assert!(!facts.saved.output_paths.contains("before.py"));
        assert!(!root.join("after.py").exists());
    }
    #[test]
    fn entry_identity_follows_a_move_and_broken_removed_dependencies_refuse() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        project(root);
        let moved = request(
            json!({"documentChanges":[{"kind":"rename","oldUri":"hick:///project.md","newUri":"hick:///moved.md"}]}),
        );
        let facts = analyze(root, &moved).unwrap();
        assert!(facts.protected_targets.is_empty());
        assert_eq!(facts.saved.entries, ["moved.md"]);
        assert!(facts.saved.output_paths.contains("before.py"));
        assert!(root.join("project.md").exists());
        assert!(!root.join("moved.md").exists());
        let deleted =
            request(json!({"documentChanges":[{"kind":"delete","uri":"hick:///part.md"}]}));
        assert!(
            analyze(root, &deleted)
                .unwrap_err()
                .contains("deleted source part.md")
        );
    }
    #[test]
    fn a_new_fragment_needs_one_candidate_project_context() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let (entry, part) = project(root);
        let newpart = part.replace("before.py", "new.py");
        let edit = json!({"documentChanges":[{"kind":"create","uri":"hick:///new.md"},text("new.md","",&newpart)]});
        let mut request = request(edit);
        assert!(
            analyze(root, &request)
                .unwrap_err()
                .contains("no selected project context")
        );
        request.saved_guards.insert("project.md".into(),super::super::source_history::read_observed(root,&root.join("project.md"),"project.md").unwrap().save_guard.unwrap());
        request
            .ownership_sources
            .insert("project.md".into(), entry.replace("part.md", "new.md"));
        request.ownership_sources.insert("new.md".into(), newpart);
        let facts = analyze(root, &request).unwrap();
        assert!(facts.protected_targets.is_empty());
        assert!(!facts.saved.source_hashes.contains_key("new.md"));
        assert!(facts.draft.source_hashes.contains_key("new.md"));
        assert!(facts.draft.output_paths.contains("new.py"));
        assert!(!root.join("new.md").exists());
    }
    #[test]
    fn fresh_capture_identity_is_independent_but_saved_root_and_source_facts_are_exact() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        std::fs::write(root.join("a.py"), "a").unwrap();
        let request = request(
            json!({"documentChanges":[{"kind":"rename","oldUri":"hick:///a.py","newUri":"hick:///b.py"}]}),
        );
        let index = crate::serve::store::DocIndex::scan(root).unwrap();
        let identity = RootIdentity::bind(root);
        let captured = capture(root, &index, &identity, request.clone()).unwrap();
        let mut fresh = capture(root, &index, &identity, request.clone()).unwrap();
        let plan = resource_changes::prepare(resource_changes::Request {
            context: request.context.clone(),
            title: "Move source".into(),
            edit: request.edit.clone(),
            sources: captured.sources.clone(),
        })
        .unwrap();
        assert_ne!(captured.sources, fresh.sources);
        assert!(validate_candidate(&captured, &fresh, &plan).is_ok());
        let first = resource_candidates::analyze(root, &captured, &fresh, &request, &plan).unwrap();
        let second =
            resource_candidates::analyze(root, &captured, &fresh, &request, &plan).unwrap();
        assert_eq!(first.fingerprint, second.fingerprint);
        fresh.workspace = "other-root".into();
        assert!(validate_candidate(&captured, &fresh, &plan).is_err());
        let fresh = capture(root, &index, &identity, request.clone()).unwrap();
        std::fs::write(root.join("a.py"), "external").unwrap();
        let changed = capture(root, &index, &identity, request).unwrap();
        assert!(validate_candidate(&captured, &changed, &plan).is_err());
        assert!(
            validate_candidate(&captured, &fresh, &plan).is_ok(),
            "A captured observation is not a filesystem freeze; publication must recheck it"
        );
    }
    #[test]
    fn new_project_roots_add_ownership_and_removed_entries_do_not_resurrect() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let (entry, part) = project(root);
        let new_entry = entry.replace("part.md", "new-part.md");
        let new_part = part.replace("before.py", "created.py");
        let new = request(json!({"documentChanges":[
            {"kind":"create","uri":"hick:///new-project.md"},text("new-project.md","",&new_entry),
            {"kind":"create","uri":"hick:///new-part.md"},text("new-part.md","",&new_part),
            {"kind":"create","uri":"hick:///created.py"}
        ]}));
        let facts = analyze(root, &new).unwrap();
        assert_eq!(facts.protected_targets, ["created.py"]);
        assert_eq!(facts.saved.entries, ["new-project.md", "project.md"]);
        assert!(facts.saved.source_hashes.contains_key("new-part.md"));
        assert!(!root.join("new-project.md").exists());
        let removed =
            request(json!({"documentChanges":[{"kind":"delete","uri":"hick:///project.md"}]}));
        let facts = analyze(root, &removed).unwrap();
        assert!(facts.saved.entries.is_empty());
        assert_eq!(facts.saved.removed_entries, ["project.md"]);
        assert!(root.join("project.md").exists());
    }
    #[test]
    fn an_unavailable_target_cannot_be_republished_as_a_nominal_noop() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let path = root.join("a.py");
        std::fs::write(&path, "readable").unwrap();
        let original = std::fs::metadata(&path).unwrap().permissions();
        let mut readonly = original.clone();
        readonly.set_readonly(true);
        std::fs::set_permissions(&path, readonly).unwrap();
        let request = request(json!({"changes":{"hick:///a.py":[]}}));
        let index = crate::serve::store::DocIndex::scan(root).unwrap();
        let identity = RootIdentity::bind(root);
        let captured = capture(root, &index, &identity, request.clone()).unwrap();
        let fresh = capture(root, &index, &identity, request).unwrap();
        let state = captured.sources["a.py"].clone();
        let plan = resource_changes::ResourcePlan {
            version: 1,
            context: captured.context.clone(),
            title: "Unchanged source".into(),
            patches: vec![resource_changes::ResourcePatch {
                path: "a.py".into(),
                before: state.clone(),
                after: state,
            }],
            annotations: vec![],
        };
        let pure = plan.apply(&captured.context, &captured.sources);
        let admission = validate_candidate(&captured, &fresh, &plan);
        std::fs::set_permissions(&path, original).unwrap();
        assert!(
            pure.is_ok(),
            "A pure namespace no-op does not authorize a filesystem replacement"
        );
        assert!(admission.is_err());
        assert_eq!(std::fs::read(&path).unwrap(), b"readable");
    }
    #[test]
    fn candidate_volume_folder_claims_are_not_observed_compiler_outputs() {
        let temp=tempfile::tempdir().unwrap();let root=temp.path();project(root);
        let part="<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:volume output=\"old-out\"/><h:file path=\"before.py\">value = 1</h:file></h:doc>";
        std::fs::write(root.join("part.md"),part).unwrap();std::fs::create_dir(root.join("new-out")).unwrap();
        let request=request(json!({"documentChanges":[text("part.md",part,&part.replace("old-out","new-out")),{"kind":"create","uri":"hick:///new-out/fresh.ts"}]}));
        let facts=analyze(root,&request).unwrap();assert_eq!(facts.protected_targets,["new-out/fresh.ts"]);
        assert!(!facts.saved.output_paths.contains("new-out/fresh.ts"));assert!(!facts.draft.output_paths.contains("new-out/fresh.ts"));
        assert!(!root.join("new-out/fresh.ts").exists());assert_eq!(std::fs::read_to_string(root.join("part.md")).unwrap(),part);
    }
}
</ui:copy>

## Analyze restored saved source independently of its dirty draft

Build one reviewed draft that declares a draft-only output and a separate saved restoration that declares a saved-only output. Both destinations must be protected in the same response, with each compiler layer retaining its own hashes and output set. Incomplete saved projections, contradictory absence and false saved fingerprints refuse. All analysis leaves the saved source and proposed destinations untouched.

<ui:copy id="restored-saved-draft-candidate-test">
#[cfg(test)]
mod restored_saved_candidate_tests {
    use super::*;
    #[test]
    fn restored_saved_source_and_unsaved_draft_keep_separate_compiler_layers() {
        let temporary = tempfile::tempdir().unwrap();
        let root = temporary.path();
        let entry = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:project sources=\"part.md\"/></h:doc>";
        let original = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:file path=\"original.py\">value = 1</h:file></h:doc>";
        let draft = original.replace("original.py", "draft-output.py");
        let saved = original.replace("original.py", "saved-output.py");
        std::fs::write(root.join("project.md"), entry).unwrap();
        std::fs::write(root.join("part.md"), original).unwrap();
        let edit = json!({"documentChanges":[
            {"textDocument":{"uri":"hick:///part.md","version":null},"edits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":original.encode_utf16().count()}},"newText":draft}]},
            {"kind":"create","uri":"hick:///saved-output.py"},
            {"kind":"create","uri":"hick:///draft-output.py"}
        ]});
        let request = Request {unaddressed_sources:BTreeMap::new(),
            context: "restore-layers".into(),
            edit: edit.clone(),
            drafts: BTreeMap::new(),
            project_entry: None,
            ownership_sources: BTreeMap::new(),
            saved_guards: BTreeMap::new(),
        };
        let identity = RootIdentity::bind(root);
        let index = super::super::store::DocIndex::scan(root).unwrap();
        let inputs = capture(root, &index, &identity, request.clone()).unwrap();
        let fresh = capture(root, &index, &identity, request.clone()).unwrap();
        let plan =
            super::super::resource_changes::prepare(super::super::resource_changes::Request {
                context: request.context.clone(),
                title: "Restore two layers".into(),
                edit,
                sources: inputs.sources.clone(),
            })
            .unwrap();
        let ordinary =
            super::super::resource_candidates::analyze(root, &inputs, &fresh, &request, &plan)
                .unwrap();
        let mut projection = super::super::resource_journal::Manifest::from_review(&inputs, &plan)
            .unwrap()
            .after;
        if let SavedSource::File { text, sha256, .. } = projection.get_mut("part.md").unwrap() {
            *text = saved.clone();
            *sha256 = sha(saved.as_bytes());
        }
        let facts = super::super::resource_candidates::analyze_with_saved(
            root,
            &inputs,
            &fresh,
            &request,
            &plan,
            Some(&projection),
        )
        .unwrap();
        assert!(facts.saved.output_paths.contains("saved-output.py"));
        assert_eq!(facts.saved_sources, projection);
        assert!(!facts.saved.output_paths.contains("draft-output.py"));
        assert!(facts.draft.output_paths.contains("draft-output.py"));
        assert!(!facts.draft.output_paths.contains("saved-output.py"));
        assert_eq!(
            facts.protected_targets,
            ["draft-output.py", "saved-output.py"]
        );
        assert_eq!(facts.saved.source_hashes["part.md"], sha(saved.as_bytes()));
        assert_eq!(facts.draft.source_hashes["part.md"], sha(draft.as_bytes()));
        assert_ne!(facts.fingerprint, ordinary.fingerprint);

        // A saved layer consuming older text cannot legitimize an unrelated,
        // unconsumed draft fragment at the same address.
        let mut detached = request.clone();
        detached.edit["documentChanges"].as_array_mut().unwrap().push(json!({
            "textDocument":{"uri":"hick:///project.md","version":null},
            "edits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":entry.encode_utf16().count()}},"newText":entry.replace("part.md", "")}]
        }));
        let detached_inputs = capture(root, &index, &identity, detached.clone()).unwrap();
        let detached_fresh = capture(root, &index, &identity, detached.clone()).unwrap();
        let detached_plan =
            super::super::resource_changes::prepare(super::super::resource_changes::Request {
                context: detached.context.clone(),
                title: "Separate consumed text".into(),
                edit: detached.edit.clone(),
                sources: detached_inputs.sources.clone(),
            })
            .unwrap();
        let mut detached_saved =
            super::super::resource_journal::Manifest::from_review(&detached_inputs, &detached_plan)
                .unwrap()
                .after;
        detached_saved.insert(
            "project.md".into(),
            detached_inputs.saved_sources["project.md"].clone(),
        );
        detached_saved.insert(
            "part.md".into(),
            detached_inputs.saved_sources["part.md"].clone(),
        );
        assert!(
            super::super::resource_candidates::analyze_with_saved(
                root,
                &detached_inputs,
                &detached_fresh,
                &detached,
                &detached_plan,
                Some(&detached_saved)
            )
            .unwrap_err()
            .contains("no selected project context")
        );

        let mut incomplete = projection.clone();
        incomplete.remove("part.md");
        assert!(
            super::super::resource_candidates::analyze_with_saved(
                root,
                &inputs,
                &fresh,
                &request,
                &plan,
                Some(&incomplete)
            )
            .is_err()
        );
        let mut missing = projection.clone();
        missing.insert("part.md".into(), SavedSource::Missing);
        assert!(
            super::super::resource_candidates::analyze_with_saved(
                root,
                &inputs,
                &fresh,
                &request,
                &plan,
                Some(&missing)
            )
            .is_err()
        );
        if let SavedSource::File { sha256, .. } = projection.get_mut("part.md").unwrap() {
            *sha256 = "wrong".into();
        }
        assert!(
            super::super::resource_candidates::analyze_with_saved(
                root,
                &inputs,
                &fresh,
                &request,
                &plan,
                Some(&projection)
            )
            .is_err()
        );
        assert_eq!(
            std::fs::read_to_string(root.join("part.md")).unwrap(),
            original
        );
        assert!(!root.join("saved-output.py").exists());
        assert!(!root.join("draft-output.py").exists());
    }
}
</ui:copy>

### Check ordinary and declaration-bearing unaddressed text separately

The focused filesystem case admits an unrelated unnamed note, refuses an unnamed
construction and an unselected declaration-bearing non-Markdown source, and admits
the exact selected contributor. All cases leave saved source bytes unchanged.

<ui:copy id="resource-input-retained-ownership-tests">
#[cfg(test)] mod retained_ownership_tests{
 use super::*;
 #[cfg(unix)] #[test] fn persistent_root_fingerprint_survives_child_edits_but_not_same_path_recreation(){
  let parent=tempfile::tempdir().unwrap();let root=parent.path().join("workspace");std::fs::create_dir(&root).unwrap();std::fs::write(root.join("a.py"),"same bytes").unwrap();let original=RootIdentity::bind(&root);let before=RootIdentity::fingerprint(&root).unwrap();std::fs::write(root.join("b.py"),"child change").unwrap();assert_eq!(RootIdentity::fingerprint(&root).unwrap(),before);std::fs::rename(&root,parent.path().join("original")).unwrap();std::fs::create_dir(&root).unwrap();std::fs::write(root.join("a.py"),"same bytes").unwrap();std::fs::write(root.join("b.py"),"child change").unwrap();assert!(original.check(&root).is_err());let restarted=RootIdentity::bind(&root);restarted.check(&root).unwrap();assert_ne!(RootIdentity::fingerprint(&root).unwrap(),before);
 }

 #[test] fn complete_retained_roster_cannot_hide_construction_in_an_opaque_or_non_markdown_name(){
  let temporary=tempfile::tempdir().unwrap();let root=temporary.path();let entry="<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:project sources=\"part.md\"/></h:doc>";let part="<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:file path=\"generated.py\">value = 1</h:file></h:doc>";
  for(path,text)in [("project.md",entry),("part.md",part),("a.py","saved"),("unselected.txt",part)]{std::fs::write(root.join(path),text).unwrap();}
  let index=super::super::store::DocIndex::scan(root).unwrap();let identity=RootIdentity::bind(root);
  let base=Request{unaddressed_sources:BTreeMap::from([("opaque-editor".into(),"Ordinary unnamed note".into())]),context:"retained-test".into(),edit:json!({"documentChanges":[{"kind":"rename","oldUri":"hick:///a.py","newUri":"hick:///b.py"}]}),drafts:BTreeMap::new(),project_entry:Some("project.md".into()),ownership_sources:BTreeMap::new(),saved_guards:BTreeMap::new()};
  assert!(capture(root,&index,&identity,base.clone()).is_ok());
  let mut unknown=base.clone();unknown.unaddressed_sources.insert("opaque-editor".into(),part.into());assert!(capture(root,&index,&identity,unknown).is_err());
  let mut include_only=base.clone();include_only.unaddressed_sources.insert("opaque-editor".into(),"<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:include from=\"part.md\"/></h:doc>".into());assert!(capture(root,&index,&identity,include_only).unwrap_err().contains("unaddressed"));
  for tag in ["include","upstream","copy","paste"]{assert!(contains_construction(&format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\"><h:{tag}/></h:doc>")).unwrap())}
  let mut unselected=base.clone();unselected.ownership_sources.insert("unselected.txt".into(),part.into());assert!(capture(root,&index,&identity,unselected).is_err());
  let mut selected=base;selected.ownership_sources.insert("part.md".into(),part.into());selected.saved_guards.insert("part.md".into(),super::super::source_history::read_observed(root,&root.join("part.md"),"part.md").unwrap().save_guard.unwrap());assert!(capture(root,&index,&identity,selected).is_ok());assert_eq!(std::fs::read_to_string(root.join("a.py")).unwrap(),"saved");assert!(!root.join("b.py").exists());
 }
}
</ui:copy>

<ui:file path="crates/hickory-cli/src/serve/resource_inputs.rs"><ui:paste select="#resource-input-imports"/><ui:paste select="#resource-input-root-identity"/><ui:paste select="#resource-input-snapshots"/><ui:paste select="#resource-input-path-identity"/><ui:paste select="#resource-input-saved-bytes"/><ui:paste select="#resource-declared-volume-claims"/><ui:paste select="#resource-declared-volume-witnesses"/><ui:paste select="#resource-input-ownership-model"/><ui:paste select="#resource-input-retained-ownership"/><ui:paste select="#resource-input-capture"/><ui:paste select="#resource-input-independent-handler"/><ui:paste select="#resource-input-read-witnesses"/><ui:paste select="#resource-input-fresh-candidate"/><ui:paste select="#resource-candidate-ownership-tests"/><ui:paste select="#restored-saved-draft-candidate-test"/><ui:paste select="#resource-input-retained-ownership-tests"/></ui:file>
## Exercise the actual acquisition and planning routes

Start a temporary real engine with one saved source and supply a separate dirty draft. Discover both move endpoints, acquire their saved/draft states, and prepare the ordered move/text proposal. Check the unchanged saved file and absent destination, then require an HTTP refusal for a stale editor base. After those read-only assertions, explicitly save the reviewed move and check exact saved/draft recovery, duplicate request identity, read-only status, generated-destination and stale-source refusal, and authored-document retirement. The witness exercises source publication through the real engine; it does not establish frontend namespace application or saved/draft undo.

<ui:copy id="resource-input-actual-service-witness">
"""Actual engine protocol: read-only preparation followed by explicit reviewed resource saves."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import time
import urllib.error
import urllib.request
import urllib.parse
ROOT=Path(__file__).resolve().parents[1]
def main():
 spec=importlib.util.spec_from_file_location("fixture",ROOT/"scripts/test-simple-browser.py");fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
 with tempfile.TemporaryDirectory(prefix="resource-service-") as temporary:
  folder=Path(temporary);root=folder/"workspace";root.mkdir();saved="saved\n";draft=saved+"# unsaved draft\n";(root/"a.py").write_bytes(saved.encode());engine=None
  entry='<h:doc xmlns:h="http://www.hickorydocs.com/1.0"><h:project sources="part.md"/></h:doc>'
  part='<h:doc xmlns:h="http://www.hickorydocs.com/1.0"><h:file path="main-generated.py">main</h:file></h:doc>'
  (root/"project.md").write_text(entry);(root/"part.md").write_text(part)
  (root/"other.md").write_text(entry.replace("part.md","other-part.md"));(root/"other-part.md").write_text(part.replace("main-generated.py","other-generated.py"))
  try:
   engine=fixture.start([os.environ.get("HICKORY_SIMPLE_TEST_ENGINE",str(ROOT/"target/source-edit-focus/debug/examples/engine_client")),str(root),"window","http://127.0.0.1:1"],env={**os.environ,"HICKORY_STATE_DIR":str(folder/"state")});origin=fixture.origin(engine)
   def call(route,body):
    request=urllib.request.Request(origin+"/api/"+route,data=json.dumps(body,ensure_ascii=False).encode(),headers={"Content-Type":"application/json"},method="POST")
    with urllib.request.urlopen(request,timeout=30) as reply:return json.load(reply)
   def loaded_guard(path):
    with urllib.request.urlopen(origin+"/api/files",timeout=30) as reply:tree=json.load(reply)["tree"]
    def leaves(rows):
     for row in rows:
      yield row
      yield from leaves(row.get("children",[]))
    node=next(row for row in leaves(tree) if row["path"]==path)
    route="/api/docs/"+node["doc_id"] if node.get("doc_id") else "/api/file?path="+urllib.parse.quote(path,safe="")
    with urllib.request.urlopen(origin+route,timeout=30) as reply:guard=json.load(reply)["save_guard"]
    assert guard;return guard
   edit={"documentChanges":[{"kind":"rename","oldUri":"hick:///a.py","newUri":"hick:///b.py"},{"textDocument":{"uri":"hick:///b.py","version":7},"edits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":5}},"newText":"renamed"}]}]}
   targets=call("changes/resource-targets",{"edit":edit});assert targets["paths"]==["a.py","b.py"] and not targets["acquired"]
   body={"context":"service-fixture","edit":edit,"drafts":{"a.py":{"text":draft,"base_sha256":hashlib.sha256(saved.encode()).hexdigest(),"version":7,"writable":True,"save_guard":loaded_guard("a.py")}}}
   inputs=call("changes/resource-inputs",body);assert inputs["context"]==body["context"] and inputs["workspace"] and not inputs["source_files_modified"];assert inputs["sources"]["a.py"]["text"]==draft;assert inputs["saved_sources"]["a.py"]["text"]==saved;assert inputs["saved_sources"]["b.py"]["kind"]=="missing"
   proposal=call("changes/plan-resources",{"context":body["context"],"title":"Move draft","edit":edit,"sources":inputs["sources"]});assert not proposal["applied"] and not proposal["saved"];patches={patch["path"]:patch for patch in proposal["plan"]["patches"]};assert patches["a.py"]["after"]["kind"]=="missing";assert patches["b.py"]["after"]["text"]=="renamed\n# unsaved draft\n";assert patches["b.py"]["after"]["identity"]==inputs["sources"]["a.py"]["identity"]
   consequences=call("changes/resource-consequences",{"inputs":inputs,"capture":body,"plan":proposal["plan"]});assert consequences["protected_targets"]==[] and not consequences["source_files_modified"] and len(consequences["fingerprint"])==64
   reviewed_save=json.loads(json.dumps({"request_id":"1"*32,"reviewed_fingerprint":consequences["fingerprint"],"proposal":{"inputs":inputs,"capture":body,"plan":proposal["plan"]}}))
   candidate_part=part.replace("main-generated.py","candidate-generated.py")
   edit2={"documentChanges":[{"textDocument":{"uri":"hick:///part.md","version":None},"edits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":len(part.encode("utf-16-le"))//2}},"newText":candidate_part}]},{"kind":"create","uri":"hick:///candidate-generated.py"}]}
   capture2={"context":"candidate-owned-output","edit":edit2};inputs2=call("changes/resource-inputs",capture2);plan2=call("changes/plan-resources",{"context":capture2["context"],"title":"Candidate output guard","edit":edit2,"sources":inputs2["sources"]})["plan"]
   consequences2=call("changes/resource-consequences",{"inputs":inputs2,"capture":capture2,"plan":plan2});assert consequences2["protected_targets"]==["candidate-generated.py"] and "candidate-generated.py" in consequences2["saved"]["output_paths"] and "candidate-generated.py" in consequences2["draft"]["output_paths"]
   assert (root/"part.md").read_text()==part and not (root/"candidate-generated.py").exists()
   body["drafts"]["a.py"]["base_sha256"]=hashlib.sha256(b"old").hexdigest()
   try:call("changes/resource-inputs",body)
   except urllib.error.HTTPError as error:assert error.code==422
   else:raise AssertionError("Stale saved base was accepted")
   protected=["main-generated.py","draft-generated.py","other-generated.py"]
   inputs=call("changes/resource-inputs",{"context":"narrow-reading","project_entry":"other.md","ownership_sources":{"part.md":part.replace("main-generated.py","draft-generated.py")},"saved_guards":{"part.md":loaded_guard("part.md")},"edit":{"documentChanges":[{"kind":"create","uri":"hick:///"+path} for path in protected]}})
   assert inputs["ownership"]["protected_entries"]==["other.md","project.md"]
   for path in protected:assert inputs["sources"][path]=={"kind":"missing","creatable":False} and not (root/path).exists()
   try:call("construction/reading",{"entry":"project.md","sources":{},"missing_sources":["part.md"]})
   except urllib.error.HTTPError as error:assert error.code==422
   else:raise AssertionError("Deleted construction source fell back to saved bytes")
   reading=call("construction/reading",{"entry":"project.md","sources":{"project.md":entry.replace("part.md","moved.md"),"moved.md":part.replace(">main<",">moved<")},"missing_sources":["part.md"]})
   output=next(item for item in reading["outputs"] if item["path"]=="main-generated.py");assert output["before"]["preview"]=="main" and output["after"]["preview"]=="moved"
   assert (root/"part.md").read_text()==part and (root/"project.md").read_text()==entry and not (root/"moved.md").exists()
   assert (root/"a.py").read_bytes()==saved.encode();assert not (root/"b.py").exists()
   with urllib.request.urlopen(origin+"/api/changes/resource-recoveries",timeout=30) as reply:
    empty=json.load(reply);assert empty["ids"]==[] and empty["next"] is None
   records=root/".hick-cache"/"resource-changes"
   existing=set(records.iterdir()) if records.exists() else set()
   rejected={"request_id":"2"*32,"reviewed_fingerprint":consequences2["fingerprint"],"proposal":{"inputs":inputs2,"capture":capture2,"plan":plan2}}
   try:call("changes/resource-save",rejected)
   except urllib.error.HTTPError as error:assert error.code==409
   else:raise AssertionError("Candidate generated destination was published")
   assert not (root/"candidate-generated.py").exists() and (root/"part.md").read_text()==part
   saved_result=call("changes/resource-save",reviewed_save);outcome=saved_result["outcome"]
   assert outcome["complete"] and outcome["source_files_modified"] and not outcome["source_files_uncertain"]
   assert outcome["applied"]==["a.py","b.py"]
   assert not (root/"a.py").exists() and (root/"b.py").read_text()=="renamed\n# unsaved draft\n"
   receipts={item["file"]["path"]:item for item in saved_result["source_files"]}
   with urllib.request.urlopen(origin+"/api/file?path=b.py",timeout=30) as reply:assert receipts["b.py"]["hash"]==json.load(reply)["hash"]
   assert receipts["b.py"]["saved"]["text"]=="renamed\n# unsaved draft\n" and receipts["b.py"]["file"]["name"]=="b.py"
   with urllib.request.urlopen(origin+"/api/changes/resource-recoveries",timeout=30) as reply:
    discovered=json.load(reply);assert discovered["workspace"]==reviewed_save["proposal"]["inputs"]["workspace"] and discovered["ids"]==[Path(outcome["recovery"]).parent.name]
   record_id=discovered["ids"][0]
   assert record_id==reviewed_save["request_id"]
   assert consequences["saved_sources"]==saved_result["saved_sources"]
   with urllib.request.urlopen(origin+"/api/changes/resource-recovery?id="+reviewed_save["request_id"],timeout=30) as reply:
    exact=json.load(reply);assert exact["request_id"]==reviewed_save["request_id"] and exact["id"]==record_id
   for query,key,expected in [("saved=before","saved_text",saved),("draft=before","draft_text",draft)]:
    with urllib.request.urlopen(origin+"/api/changes/resource-recovery?id="+record_id+"&path=a.py&"+query,timeout=30) as reply:assert json.load(reply)[key]==expected

   record=json.loads((root/outcome["recovery"]).read_text());assert record["version"]==2 and record["before"]["a.py"]["text"]==saved
   assert next(patch for patch in record["reviewed_plan"]["patches"] if patch["path"]=="a.py")["before"]["text"]==draft
   after=set(records.iterdir());assert len(after-existing)==1
   assert call("changes/resource-save",reviewed_save)==saved_result and set(records.iterdir())==after
   with urllib.request.urlopen(origin+"/api/changes/resource-save?request_id="+reviewed_save["request_id"],timeout=30) as reply:assert json.load(reply)==saved_result
   changed=json.loads(json.dumps(reviewed_save));changed["reviewed_fingerprint"]="0"*64
   try:call("changes/resource-save",changed)
   except urllib.error.HTTPError as error:assert error.code==409
   else:raise AssertionError("A save request identity accepted different review content")
   assert set(records.iterdir())==after
   stale_edit={"documentChanges":[{"kind":"rename","oldUri":"hick:///b.py","newUri":"hick:///c.py"}]}
   stale_capture={"context":"stale-save","edit":stale_edit};stale_inputs=call("changes/resource-inputs",stale_capture)
   stale_plan=call("changes/plan-resources",{"context":stale_capture["context"],"title":"Stale move","edit":stale_edit,"sources":stale_inputs["sources"]})["plan"]
   stale_proposal={"inputs":stale_inputs,"capture":stale_capture,"plan":stale_plan};stale_facts=call("changes/resource-consequences",stale_proposal)
   (root/"b.py").write_text("independent edit\n")
   try:call("changes/resource-save",{"request_id":"3"*32,"reviewed_fingerprint":stale_facts["fingerprint"],"proposal":stale_proposal})
   except urllib.error.HTTPError as error:assert error.code==409
   else:raise AssertionError("Stale save changed a source")
   assert (root/"b.py").read_text()=="independent edit\n" and not (root/"c.py").exists() and set(records.iterdir())==after
   note='<h:doc xmlns:h="http://www.hickorydocs.com/1.0">Original note</h:doc>'
   (root/"note.md").write_text(note)
   note_edit={"documentChanges":[{"kind":"rename","oldUri":"hick:///note.md","newUri":"hick:///moved-note.md"}]}
   note_capture={"context":"move-authored-document","edit":note_edit};note_inputs=call("changes/resource-inputs",note_capture)
   note_plan=call("changes/plan-resources",{"context":note_capture["context"],"title":"Move note","edit":note_edit,"sources":note_inputs["sources"]})["plan"]
   note_proposal={"inputs":note_inputs,"capture":note_capture,"plan":note_plan};note_facts=call("changes/resource-consequences",note_proposal)
   note_result=call("changes/resource-save",{"request_id":"4"*32,"reviewed_fingerprint":note_facts["fingerprint"],"proposal":note_proposal})
   assert note_result["outcome"]["complete"] and not (root/"note.md").exists() and (root/"moved-note.md").read_text()==note,note_result
   note_receipt=next(item for item in note_result["source_files"] if item["file"]["path"]=="moved-note.md")
   with urllib.request.urlopen(origin+"/api/docs/"+note_receipt["file"]["doc_id"],timeout=30) as reply:assert json.load(reply)["source"]==note
   assert note_receipt["hash"]=="" and note_receipt["saved"]["text"]==note
   root_edit={"documentChanges":[{"kind":"rename","oldUri":"hick:///project.md","newUri":"hick:///moved-project.md"}]}
   root_capture={"context":"canonical-entry-save-guard","edit":root_edit};root_inputs=call("changes/resource-inputs",root_capture)
   root_plan=call("changes/plan-resources",{"context":root_capture["context"],"title":"Move canonical entry","edit":root_edit,"sources":root_inputs["sources"]})["plan"]
   root_proposal={"inputs":root_inputs,"capture":root_capture,"plan":root_plan};root_facts=call("changes/resource-consequences",root_proposal)
   root_records=set(records.iterdir())
   try:call("changes/resource-save",{"request_id":"5"*32,"reviewed_fingerprint":root_facts["fingerprint"],"proposal":root_proposal})
   except urllib.error.HTTPError as error:
    detail=error.read().decode()
    expected="canonical project.md" if os.name=="nt" else "requires an explicit reviewed workspace-entry intent"
    assert error.code==409 and expected in detail,detail
   else:raise AssertionError("Resource save silently removed canonical entry ownership")
   assert (root/"project.md").read_text()==entry and not (root/"moved-project.md").exists() and set(records.iterdir())==root_records

   def read_recovery(identifier,path=None,side=None):
    query="?id="+identifier
    if path is not None:query+="&path="+urllib.parse.quote(path,safe="")
    if side is not None:query+="&draft="+side
    with urllib.request.urlopen(origin+"/api/changes/resource-recovery"+query,timeout=30) as reply:return json.load(reply)
   source_a,source_b="a.py","b.py"
   def restoration_proposal(identifier,context,drafts=None):
    capture={"context":context,"edit":{"changes":{"hick:///"+source_a:[],"hick:///"+source_b:[]}},"drafts":drafts or {}}
    return {"recovery_id":identifier,"inputs":call("changes/resource-inputs",capture),"capture":capture}
   original_id=Path(outcome["recovery"]).parent.name
   inspection=read_recovery(original_id,"a.py","before")
   assert inspection["draft_text"]==draft and inspection["all_paths_recorded_applied"]
   assert {item["path"] for item in inspection["paths"]}=={"a.py","b.py"}
   before_recovery=set(records.iterdir())
   # The independent edit above must never be silently rolled back.
   independent=restoration_proposal(original_id,"refuse-independent-recovery")
   try:call("changes/prepare-restoration",independent)
   except urllib.error.HTTPError as error:assert error.code==409
   else:raise AssertionError("Recovery silently accepted an independent saved edit")
   assert (root/"b.py").read_text()=="independent edit\n" and set(records.iterdir())==before_recovery
   # Equal bytes written externally do not renew the old source lineage.
   (root/"b.py").write_text("renamed\n# unsaved draft\n")
   try:call("changes/prepare-restoration",restoration_proposal(original_id,"refuse-byte-restoration"))
   except urllib.error.HTTPError as error:assert error.code==409
   else:raise AssertionError("Equal-byte external writes renewed historical resource authority")
   initial_inspection=inspection
   # A separate, freshly guarded source pair supplies the positive inverse case.
   source_a,source_b="restore-a.py","restore-b.py";(root/source_a).write_text(saved)
   fresh_edit={"documentChanges":[{"kind":"rename","oldUri":"hick:///"+source_a,"newUri":"hick:///"+source_b},{"textDocument":{"uri":"hick:///"+source_b,"version":7},"edits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":5}},"newText":"renamed"}]}]}
   fresh_capture={"context":"fresh-recovery-pair","edit":fresh_edit,"drafts":{source_a:{"text":draft,"base_sha256":hashlib.sha256(saved.encode()).hexdigest(),"version":7,"writable":True,"save_guard":loaded_guard(source_a)}}};fresh_inputs=call("changes/resource-inputs",fresh_capture);fresh_plan=call("changes/plan-resources",{"context":fresh_capture["context"],"title":"Fresh dirty move","edit":fresh_edit,"sources":fresh_inputs["sources"]})["plan"];fresh_proposal={"inputs":fresh_inputs,"capture":fresh_capture,"plan":fresh_plan};fresh_facts=call("changes/resource-consequences",fresh_proposal);fresh_result=call("changes/resource-save",{"request_id":"a"*32,"reviewed_fingerprint":fresh_facts["fingerprint"],"proposal":fresh_proposal});assert fresh_result["outcome"]["complete"]
   original_id=Path(fresh_result["outcome"]["recovery"]).parent.name;inspection=read_recovery(original_id,source_a,"before");before_recovery=set(records.iterdir())
   restore_proposal=restoration_proposal(original_id,"restore-service")
   restoration=call("changes/prepare-restoration",restore_proposal)
   assert restoration["restoration"]["saved_after"][source_a]["text"]==saved
   assert next(patch for patch in restoration["restoration"]["plan"]["patches"] if patch["path"]==source_a)["after"]["text"]==draft
   assert not (root/source_a).exists() and (root/source_b).read_text()=="renamed\n# unsaved draft\n"
   restore_request={"request_id":"6"*32,"reviewed_fingerprint":restoration["consequences"]["fingerprint"],"reviewed_recovery_fingerprint":restoration["restoration"]["recovery_fingerprint"],"proposal":restore_proposal}
   for identifier,field in [("8"*32,"reviewed_recovery_fingerprint"),("9"*32,"reviewed_fingerprint")]:
    wrong=json.loads(json.dumps(restore_request));wrong["request_id"]=identifier;wrong[field]="0"*64
    try:call("changes/restore-resources",wrong)
    except urllib.error.HTTPError as error:assert error.code==409
    else:raise AssertionError("Restoration accepted changed review evidence")
   assert set(records.iterdir())==before_recovery and not (root/source_a).exists()
   restored_result=call("changes/restore-resources",restore_request)
   assert restored_result["outcome"]["complete"] and restored_result["saved_sources"][source_a]["text"]==saved
   assert (root/source_a).read_text()==saved and not (root/source_b).exists()
   restored_receipt=next(item for item in restored_result["source_files"] if item["file"]["path"]==source_a)
   with urllib.request.urlopen(origin+"/api/file?path="+urllib.parse.quote(source_a,safe=""),timeout=30) as reply:assert restored_receipt["hash"]==json.load(reply)["hash"]
   assert restored_receipt["saved"]["text"]==saved
   restored_id=Path(restored_result["outcome"]["recovery"]).parent.name
   restored_record=json.loads((root/restored_result["outcome"]["recovery"]).read_text())
   assert restored_record["version"]==3 and restored_record["restore_of"]["recovery_id"]==original_id
   assert read_recovery(restored_id,source_a,"after")["draft_text"]==draft
   assert call("changes/restore-resources",restore_request)==restored_result
   assert len(set(records.iterdir())-before_recovery)==1
   with urllib.request.urlopen(origin+"/api/changes/resource-save?request_id="+restore_request["request_id"],timeout=30) as reply:assert json.load(reply)==restored_result
   # The UI's restored draft is supplied separately from its older disk base.
   redo_proposal=restoration_proposal(restored_id,"redo-service",{source_a:{"text":draft,"base_sha256":hashlib.sha256(saved.encode()).hexdigest(),"version":8,"writable":True,"save_guard":loaded_guard(source_a)}})
   redo=call("changes/prepare-restoration",redo_proposal)
   redone=call("changes/restore-resources",{"request_id":"7"*32,"reviewed_fingerprint":redo["consequences"]["fingerprint"],"reviewed_recovery_fingerprint":redo["restoration"]["recovery_fingerprint"],"proposal":redo_proposal})
   assert redone["outcome"]["complete"] and not (root/source_a).exists() and (root/source_b).read_text()=="renamed\n# unsaved draft\n"
   assert read_recovery(original_id)["fingerprint"]==inspection["fingerprint"]
   # A fresh process has no in-memory attempt table. Its original request address
   # still finds exact historical evidence; this does not replay publication.
   before_restart={path.name:path.read_bytes() for path in root.iterdir() if path.is_file()}
   fixture.stop(engine);engine=None
   deadline=time.monotonic()+25
   while (folder/"state"/"engine"/"endpoint.json").exists():
    assert time.monotonic()<deadline,"The owned shared engine did not retire; restart evidence was not collected."
    time.sleep(.05)
   engine=fixture.start([os.environ.get("HICKORY_SIMPLE_TEST_ENGINE",str(ROOT/"target/source-edit-focus/debug/examples/engine_client")),str(root),"window","http://127.0.0.1:1"],env={**os.environ,"HICKORY_STATE_DIR":str(folder/"state")});origin=fixture.origin(engine)
   with urllib.request.urlopen(origin+"/api/changes/resource-recovery?id="+reviewed_save["request_id"],timeout=30) as reply:
    recovered=json.load(reply);assert recovered["request_id"]==reviewed_save["request_id"] and recovered["fingerprint"]==initial_inspection["fingerprint"]
   assert before_restart=={path.name:path.read_bytes() for path in root.iterdir() if path.is_file()}
   print("PASS: actual resource acquisition, planning and candidate ownership; explicit guarded save of a moved dirty draft, retained saved/draft recovery, duplicate/status identity, changed-request refusal, stale-source and generated-destination refusal, authored document retirement/move, canonical-entry ownership guard, read-only recovery inspection, separate saved/draft restore and redo, evidence refusal, exact request-addressed recovery across restart without replay")
  finally:
   if engine:fixture.stop(engine)
if __name__=="__main__":main()
</ui:copy>

<ui:file path="scripts/test-resource-proposal-service.py"><ui:paste select="#resource-input-actual-service-witness"/></ui:file>
</ui:doc>
