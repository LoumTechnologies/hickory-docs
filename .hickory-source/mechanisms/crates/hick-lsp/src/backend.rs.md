<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-lsp/src/backend.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-c936496a03c1"></a>
## `crates/hick-lsp/src/backend.rs`

Related contracts: [A Plain File Has The Same Language Server A Document Has](../../../../guarantees/editor-intelligence/a-plain-file-has-the-same-language-server/contract.md), [Call Hierarchy Answers In Documents](../../../../guarantees/editor-intelligence/call-hierarchy-answers-in-documents/contract.md), [The LSP Channel Degrades To Structural Or Null Answers, Never Errors](../../../../guarantees/editor-intelligence/lsp-channel-degrades-never-errors/contract.md), [Save Can Format First, With The File's Own Formatter](../../../../guarantees/editor-intelligence/save-can-format-first/contract.md), [The Meta-LSP Forwards Whatever The Child Supports](../../../../guarantees/editor-intelligence/the-meta-lsp-forwards-what-the-child-supports/contract.md).

<a id="f-c936496a03c1-diagnostic_context"></a>
### `diagnostic_context`

<storycode:copy id="f-c936496a03c1-diagnostic_context">
mod completions;
mod diagnostic_context;
mod types;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration">
use diagnostic_context::provider_action_diagnostics;
</storycode:copy>
<a id="f-c936496a03c1-captured"></a>
### `captured`

<storycode:copy id="f-c936496a03c1-captured">
mod captured;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-2"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-2">
use std::collections::HashMap;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-3"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-3">
use std::sync::Arc;

</storycode:copy>
<a id="f-c936496a03c1-use_declaration-4"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-4">
use tokio::sync::{Mutex, RwLock, mpsc};
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-5"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-5">
use tower_lsp::jsonrpc::Result;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-6"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-6">
use tower_lsp::lsp_types::request::{
    GotoDeclarationParams, GotoDeclarationResponse, GotoImplementationParams,
    GotoImplementationResponse, GotoTypeDefinitionParams, GotoTypeDefinitionResponse,
};
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-7"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-7">
use tower_lsp::lsp_types::*;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-8"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-8">
use tower_lsp::{Client, LanguageServer};

</storycode:copy>
<a id="f-c936496a03c1-use_declaration-9"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-9">
use crate::child_lsp::{ChildLspHandle, ChildNotification, lsp_command};
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-10"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-10">
use crate::dispatcher::Dispatcher;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-11"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-11">
use crate::document::HickDocumentState;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-12"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-12">
use crate::location_map::translate_locations;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-13"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-13">
use crate::position_map::PositionMap;
</storycode:copy>
<a id="f-c936496a03c1-use_declaration-14"></a>
### `use_declaration`

<storycode:copy id="f-c936496a03c1-use_declaration-14">
use crate::staging::{StagingArea, StagingError};

</storycode:copy>
<a id="f-c936496a03c1-ChildDiagnosticsStore"></a>
### `ChildDiagnosticsStore`

Accumulated child diagnostics: hick document URI -> (virtual file URI -> diagnostics).

<storycode:copy id="f-c936496a03c1-ChildDiagnosticsStore">
/// Accumulated child diagnostics: hick document URI -> (virtual file URI -> diagnostics).
type ChildDiagnosticsStore = Arc<RwLock<HashMap<Url, HashMap<Url, Vec<Diagnostic>>>>>;

</storycode:copy>
<a id="f-c936496a03c1-PreparedHierarchyItem"></a>
### `PreparedHierarchyItem`

One hierarchy item as the child produced it, with where to send it back.

<storycode:copy id="f-c936496a03c1-PreparedHierarchyItem">
/// One hierarchy item as the child produced it, with where to send it back.
#[derive(Clone)]
struct PreparedHierarchyItem {
    vf_uri: Url,
    language: String,
    /// The item verbatim, in the child's coordinates.
    item: serde_json::Value,
}

</storycode:copy>
<a id="f-c936496a03c1-uuid_ish"></a>
### `uuid_ish`

A short unique-enough key for one prepared item.
Not a UUID and does not need to be: it names an entry in this process's
own map for the life of one hierarchy exploration.

<storycode:copy id="f-c936496a03c1-uuid_ish">
/// A short unique-enough key for one prepared item.
///
/// Not a UUID and does not need to be: it names an entry in this process's
/// own map for the life of one hierarchy exploration.
fn uuid_ish() -> String {
    use std::sync::atomic::{AtomicU64, Ordering};
    static NEXT: AtomicU64 = AtomicU64::new(1);
    format!("{:x}", NEXT.fetch_add(1, Ordering::Relaxed))
}

</storycode:copy>
<a id="f-c936496a03c1-HickBackend"></a>
### `HickBackend`

<storycode:copy id="f-c936496a03c1-HickBackend">
#[derive(Clone)]
pub struct HickBackend {
    client: Client,
    /// Open document states, keyed by URI.
    documents: Arc<RwLock<HashMap<Url, DocEntry>>>,
    /// Dispatcher for child LSP servers.
    dispatcher: Arc<Mutex<Dispatcher>>,
    /// Receiver for notifications from child LSPs.
    notification_rx: Arc<Mutex<mpsc::UnboundedReceiver<ChildNotification>>>,
    /// Mapping from virtual file URI -> (hick document URI, PositionMap).
    vfile_index: Arc<RwLock<HashMap<Url, VFileMapping>>>,
    /// Accumulated child diagnostics keyed by (hick_uri, vfile_uri).
    /// When any child sends diagnostics, we update its entry and republish
    /// the merged set for the hick document, avoiding later children
    /// overwriting earlier children's diagnostics.
    child_diagnostics: ChildDiagnosticsStore,
    static_diagnostics: static_diagnostics::Queue,
    prepared_completions: Arc<Mutex<completions::PreparedCompletions>>,
    /// Hierarchy items this server handed the client, in the child's OWN
    /// coordinates, keyed by the id planted in each item's `data`.
    ///
    /// Call and type hierarchy are three-step protocols: `prepare…` answers
    /// with items, and the client hands one back to ask for its callers or
    prepared_hierarchy: Arc<RwLock<HashMap<String, PreparedHierarchyItem>>>,
    prepared_actions: Arc<Mutex<actions::PreparedActions>>,
    prepared_types: Arc<Mutex<types::TypeHierarchyArtifacts>>,
    workspace_root: Arc<RwLock<Option<Url>>>,
    staging: Arc<StagingArea>,
    inspection_space: Option<Arc<tempfile::TempDir>>,
    projects: Arc<crate::ProjectContexts>,
    /// Whether the user has already been shown a staging failure.
    ///
    /// A failure repeats on every keystroke, and one popup per keystroke is
    /// worse than the silence this replaced. The first one is shown; the rest
    /// go to the editor's log, which is where a user looks second.
    staging_failure_shown: Arc<RwLock<bool>>,
}

</storycode:copy>
<a id="f-c936496a03c1-DocEntry"></a>
### `DocEntry`

A document lifetime has its own source identity even when it emits no virtual files. Its preparing flag and exact source hash distinguish a newly arriving source from an older installed position map. Child version counters keep their existing wire purpose; they do not stand in for document identity across close/reopen.

<storycode:copy id="f-c936496a03c1-DocEntry">
struct DocEntry {
    /// Fresh server authority for this installed or in-progress document state.
    source_revision: crate::source_identity::SourceRevision,
    source_hash: Option<String>,
    source_text: String,
    project_dependencies: std::collections::HashSet<Url>,
    staged_imports: StagedImportProjection,
    preparing: bool,
    preparation: Arc<Mutex<()>>,
    /// The parsed document state (None if parse failed).
    state: Option<HickDocumentState>,
    /// Virtual file URIs that are currently "open" in child LSPs.
    open_vfiles: Vec<Url>,
    /// Version counter for virtual files sent to children.
    vfile_version: i32,
    /// Connection that accepted the last ordinary source synchronization.
    plain_provider: Option<ChildLspHandle>,
}

</storycode:copy>
<a id="f-c936496a03c1-VFileMapping"></a>
### `VFileMapping`

Maps a virtual file URI back to the source .md document.

<storycode:copy id="f-c936496a03c1-VFileMapping">
/// Maps a virtual file URI back to the source .md document.
#[derive(Clone)]
struct VFileMapping {
    /// Identity of this installed source/ownership construction.
    source_revision: crate::source_identity::SourceRevision,
    /// The .md document URI.
    hick_uri: Url,
    /// The language ID of this virtual file (for routing to child LSPs).
    language_id: String,
    /// The root the child that owns this file was initialised against.
    root_uri: String,
    /// Position map for translating coordinates.
    position_map: PositionMap,
    /// Exact provider payloads in child coordinates, never editor-supplied
    /// diagnostics. Retained only across byte-identical source syncs.
    provider_diagnostics: Vec<serde_json::Value>,
    /// A successful pull may include zero diagnostics. An unversioned push
    /// cannot replace that bound report while this mapping is current.
    provider_diagnostics_from_pull: bool,
    /// Child source bytes these provider diagnostics describe.
    provider_source: String,
    /// Child counters belong to the bridge, not to any one editor connection.
    provider_version: Option<i32>,
    /// The directly authored source; project contributors borrow map bytes.
    primary_source_hash: String,
}
</storycode:copy>
<a id="f-c936496a03c1-impl-HickBackend"></a>
### `impl-HickBackend`

Frontmatter needs a YAML provider even while its mapping is malformed. Recognize
only a leading delimiter pair (including BOM and CRLF), independently of Hick's
configuration subset. Give the body a private, collision-free YAML name and keep
it out of the generated project inventory. The regular child index then routes
completion, hover, diagnostics and formatting through the same position map as
other embedded languages. Removing the delimiters removes this provider too.

<storycode:copy id="yaml-frontmatter-projection">
impl HickBackend {
    /// Editor-only projection; never a generated project output.
    fn frontmatter_file(
        source: &str,
        files: &[crate::virtual_file::VirtualFile],
    ) -> Option<crate::virtual_file::VirtualFile> {
        use crate::virtual_file::{VirtualFile, VirtualSegment};
        let input = source.strip_prefix('\u{feff}').unwrap_or(source);
        let opening = input.find('\n')? + 1;
        if input[..opening].trim_end_matches(['\r', '\n', ' ', '\t']) != "---" {
            return None;
        }
        let mut end = opening;
        let mut closed = false;
        for line in input[opening..].split_inclusive('\n') {
            if matches!(
                line.trim_end_matches(['\r', '\n', ' ', '\t']),
                "---" | "..."
            ) {
                closed = true;
                break;
            }
            end += line.len();
        }
        if !closed {
            return None;
        }
        let mut path = ".hickory-frontmatter.yaml".to_string();
        while files.iter().any(|file| file.path == path) {
            path.insert(0, '_');
        }
        Some(VirtualFile {
            path,
            language_id: Some("yaml"),
            executable: false,
            segments: vec![
                VirtualSegment {
                    text: input[opening..end].into(),
                    source_span: None,
                    source_line: 2,
                    source_column: 0,
                },
                VirtualSegment {
                    // YAML errors and whole-body edits may end at EOF. Map the
                    // zero-width boundary immediately before the closing marker.
                    text: String::new(),
                    source_span: None,
                    source_line: input[..end].bytes().filter(|b| *b == b'\n').count() + 1,
                    source_column: 0,
                },
            ],
        })
    }
}

</storycode:copy>

Use this projection only when preparing language services; the document state
continues to describe generated project files. Stage the editor-only body beside
those files, use its untrimmed content even for a declared project, and retire its
child index entry when the delimiter pair disappears.

An ordinary file already synchronized to its own URI must remain open across typing. Closing it and then choosing didChange from the retained membership sends a change to a document the child has just forgotten. Keep that one live mapping; only a transition from projected files closes the old set. The real-clangd resynchronization witness now enters through process_document, covering this decision rather than bypassing it through the child helper.

<storycode:copy id="f-c936496a03c1-impl-HickBackend">
impl HickBackend {
    pub fn new(client: Client) -> Self {
        let (notification_tx, notification_rx) = mpsc::unbounded_channel();

        Self {
            client,
            documents: Arc::new(RwLock::new(HashMap::new())),
            dispatcher: Arc::new(Mutex::new(Dispatcher::new(notification_tx))),
            notification_rx: Arc::new(Mutex::new(notification_rx)),
            vfile_index: Arc::new(RwLock::new(HashMap::new())),
            child_diagnostics: Arc::new(RwLock::new(HashMap::new())),
            static_diagnostics: static_diagnostics::Queue::default(),
            prepared_completions: Arc::new(Mutex::new(completions::PreparedCompletions::default())),
            prepared_hierarchy: Arc::new(RwLock::new(HashMap::new())),
            prepared_actions: Arc::new(Mutex::new(actions::PreparedActions::default())),
            prepared_types: Arc::new(Mutex::new(types::TypeHierarchyArtifacts::default())),
            staging: Arc::new(StagingArea::new()),
            inspection_space: tempfile::Builder::new().prefix("hick-inspection-").tempdir().ok().map(Arc::new),
            projects: Arc::new(crate::ProjectContexts::default()),
            staging_failure_shown: Arc::new(RwLock::new(false)),
            workspace_root: Arc::new(RwLock::new(None)),
        }
    }

    pub fn with_projects(client: Client, projects: Arc<crate::ProjectContexts>) -> Self {
        let mut backend = Self::new(client);
        backend.projects = projects;
        backend
    }

    /// The URI a child language server knows one `hick:file` block's code by.
    ///
    /// Directory structure is preserved under the document's staging
    /// directory, so a child that resolves paths out of a manifest —
    /// rust-analyzer reading `Cargo.toml`, tsc reading `tsconfig.json` —
    /// resolves them the way the document's own layout says.
    fn vfile_uri(&self, hick_uri: &Url, vfile_path: &str) -> Url {
        self.staging.vfile_uri(hick_uri, vfile_path)
    }

    /// Tell the user their code could not be staged, and why.
    ///
    /// This is the other half of the bug: the write used to be a `let _ =`, so
    /// a failure produced an editor that answered nothing and said nothing.
    /// An LSP server cannot print — stdout **is** the protocol — so it goes
    /// three places instead: `tracing` for a developer running with
    /// `RUST_LOG`, `window/logMessage` for the editor's LSP log every time,
    /// and `window/showMessage` once, because a person whose hover has gone
    /// quiet will not think to open a log pane.
    async fn report_staging_failure(&self, hick_uri: &Url, error: &StagingError) {
        tracing::error!(%hick_uri, %error, "could not stage a document's code");
        let text = format!("{error}");
        self.client
            .log_message(MessageType::ERROR, text.clone())
            .await;

        let mut shown = self.staging_failure_shown.write().await;
        if !*shown {
            *shown = true;
            self.client.show_message(MessageType::ERROR, text).await;
        }
    }

    /// Process a document change: parse, generate virtual files, forward to
    /// child LSPs.
    async fn process_document_source(&self, hick_uri: &Url, source: &str, repair_staged_imports: bool) {
        tracing::debug!(%hick_uri, source_len = source.len(), "process_document called");

        if hick_uri.scheme() == "hick-project" {
            self.process_captured_file(hick_uri, source).await;
            return;
        }
        // A file that is not a document is not woven: it is its own virtual
        // file, and its language server is asked about it by its real name.
        if !is_hick_document(hick_uri, source) {
            if let Some(entry)=self.documents.write().await.get_mut(hick_uri){entry.project_dependencies.clear();}
            let retained = self
                .documents
                .read()
                .await
                .get(hick_uri)
                .is_some_and(|entry| entry.open_vfiles == [hick_uri.clone()]);
            if !retained {
                self.close_vfiles_for(hick_uri, &[]).await;
                if let Some(entry) = self.documents.write().await.get_mut(hick_uri) {
                    entry.open_vfiles.clear();
                }
            }
            self.process_plain_file(hick_uri, source).await;
            return;
        }

        // 1. Try to parse the hick document.
        if let Some(entry) = self.documents.write().await.get_mut(hick_uri) {
            entry.plain_provider = None;
        }
        let overlays=self.documents.read().await.iter().map(|(uri,doc)|(uri.clone(),doc.source_text.clone())).collect();
        let state = match crate::project::state_for_uri_with_overlays(hick_uri, source, &overlays) {
            Ok(s) => {
                tracing::debug!(
                    vfile_count = s.virtual_files.len(),
                    "parsed hick document successfully"
                );
                s
            }
            Err(e) => {
                let (line, message) = parse_error_location(&e);
                let lsp_line = if line > 0 { line - 1 } else { 0 } as u32;
                self.client
                    .publish_diagnostics(
                        hick_uri.clone(),
                        vec![Diagnostic {
                            range: Range {
                                start: Position {
                                    line: lsp_line,
                                    character: 0,
                                },
                                end: Position {
                                    line: lsp_line,
                                    character: source.split('\n').nth(lsp_line as usize).map(|line| line.encode_utf16().count() as u32).unwrap_or(0),
                                },
                            },
                            severity: Some(DiagnosticSeverity::ERROR),
                            source: Some("hick-lsp".to_string()),
                            data: Some(serde_json::json!({"hickory":{"source_hash":diagnostic_source_digest(source)},"provider":null})),
                            message,
                            ..Default::default()
                        }],
                        None,
                    )
                    .await;

                self.close_vfiles_for(hick_uri, &[]).await;

                let mut docs = self.documents.write().await;
                if let Some(entry) = docs.get_mut(hick_uri) {
                    entry.state = None;
                }
                return;
            }
        };

        let frontmatter = Self::frontmatter_file(source, &state.virtual_files);
        // Stage and synchronize the same bytes. The opening newline of a
        // file block belongs to Markdown framing. Frontmatter is already
        // extracted exactly between its explicit delimiters.
        let service_files: Vec<_> = state
            .virtual_files
            .iter()
            .map(|vf| (vf, vf.written_projection()))
            .chain(frontmatter.iter().map(|vf| (vf, (vf.content(), false))))
            .collect();
        let new_vfile_uris: Vec<Url> = service_files
            .iter()
            .map(|(vf, _)| self.vfile_uri(hick_uri, &vf.path))
            .collect();

        let workspace = self.workspace_root.read().await.clone();
        let mut projection = StagedImportProjection::default();
        let mut imports = HashMap::new();
        if state.evaluated_project.is_none()
            && let Some(root) = workspace.and_then(|uri| uri.to_file_path().ok())
            && hick_uri.to_file_path().is_ok_and(|path| path.starts_with(&root))
        {
            imports = collect_staged_imports(&root, service_files.iter().map(|(vf, (text, _))|
                (vf.path.as_str(), vf.language_id, text.as_str())), &mut projection.missing);
            if !imports.is_empty() || !projection.missing.is_empty() {
                projection.workspace = Some(root);
            }
        }
        let previous = self.documents.read().await.get(hick_uri)
            .map(|entry| entry.staged_imports.clone()).unwrap_or_default();
        let import_bytes_changed = imports.len() != previous.files.len()
            || imports.iter().any(|(name, (target, _))| previous.files.get(name) != Some(target));
        let mut refresh_languages: std::collections::HashSet<_> = service_files.iter()
            .filter_map(|(vf, _)| vf.language_id)
            .filter(|language| matches!(*language, "typescript" | "typescriptreact" | "javascript" | "javascriptreact"))
            .filter(|language| repair_staged_imports || import_bytes_changed || previous.retry.contains(language))
            .collect();
        let projected_files: Vec<_> = service_files.iter()
            .filter(|(file, _)| self.staging.vfile_path(hick_uri, &file.path).is_ok())
            .map(|(file, (text, _))| (file.path.as_str(), text.as_str()))
            .collect();
        let evaluated = state.evaluated_project.is_some();
        let leaving_evaluated_project = !evaluated
            && previous.analysis_projects.values().any(|plan| plan.evaluated);
        for project in hick_plugins::lsp_discovery::STANDALONE_PROJECTS {
            let language = project.language;
            let plan = plan_analysis_project(project, &projected_files, evaluated);
            let old = previous.analysis_projects.get(language);
            if old.is_some_and(|old| *old != plan) || previous.retry.contains(language) {
                refresh_languages.insert(language);
            }
            if evaluated || !plan.files.is_empty() {
                projection.analysis_projects.insert(language, plan);
            }
        }
        let mut retired = Vec::new();
        let mut startups = Vec::new();
        if (leaving_evaluated_project || !refresh_languages.is_empty())
            && let Ok(root_uri) = self.staging.document_root_uri(hick_uri)
        {
            let mut dispatcher = self.dispatcher.lock().await;
            if leaving_evaluated_project {
                retired.extend(dispatcher.detach_root(&root_uri));
            }
            for &language in &refresh_languages {
                retired.extend(dispatcher.detach_child(language, &root_uri));
                if service_files.iter().any(|(file, _)| file.language_id == Some(language))
                    && let Some(start) = dispatcher.reserve_child_start(language, &root_uri, true)
                {
                    startups.push((language, start));
                }
            }
        }

        // 3. Close old virtual files, pruning diagnostics for removed files.
        self.close_vfiles_for(hick_uri, &new_vfile_uris).await;
        for child in retired {
            child.retire().await;
        }

        {
            let mut own = crate::element_lint::element_diagnostics(source, &state.doc);
            own.extend(crate::session_lint::session_diagnostics(source, &state.doc));
            let own_hash = diagnostic_source_digest(source);
            let own = own
                .into_iter()
                .map(|diagnostic| diagnostic_source_revision(diagnostic, Some(&own_hash)))
                .collect();
            let merged = {
                let mut store = self.child_diagnostics.write().await;
                let per_hick = store.entry(hick_uri.clone()).or_default();
                per_hick.insert(hick_uri.clone(), own);
                per_hick.values().flatten().cloned().collect::<Vec<_>>()
            };
            self.client
                .publish_diagnostics(hick_uri.clone(), merged, None)
                .await;
        }

        let vfile_version = {
            let docs = self.documents.read().await;
            docs.get(hick_uri).map(|e| e.vfile_version + 1).unwrap_or(1)
        };

        // 4. Determine the root URI child LSPs are initialised against.
        //
        //    The document's own staging directory, not the folder the `.md`
        //    file sits in, so a child like rust-analyzer does not go
        //    discovering unrelated projects beside it.
        //
        //    A machine with nowhere to stage code has nothing to point a child
        //    at, and a child asked about files that are not there answers
        //    nothing — which is precisely the silent failure this used to be.
        //    So the reason is reported and no child is spawned: hick-lsp's own
        //    parse diagnostics and structural answers still work.
        let root_uri = match self.staging.document_root_uri(hick_uri) {
            Ok(root_uri) => root_uri,
            Err(error) => {
                self.report_staging_failure(hick_uri, &error).await;
                self.store_document(hick_uri, state, Vec::new(), vfile_version)
                    .await;
                return;
            }
        };

        // 5. Stage the complete selected project before opening any child.
        if let Some(project) = &state.evaluated_project {
            // The private staged scope must not retain removed sources or build artifacts.
            self.staging.forget(hick_uri);
            // Complete evaluated New: no borrowed working-tree manifests.
            match self.staging.document_dir(hick_uri) {
                Ok(root) => {
                    if let Err(message) = crate::write_tree(
                        &root,
                        state.selected_project.as_ref().unwrap_or(&project.new),
                    ) {
                        self.client.log_message(MessageType::ERROR, message).await;
                        self.close_vfiles_for(hick_uri, &[]).await;
                        return;
                    }
                }
                Err(error) => {
                    self.report_staging_failure(hick_uri, &error).await;
                    return;
                }
            }
        } else {
            if leaving_evaluated_project {
                self.staging.forget(hick_uri);
            }
            copy_manifests(&self.staging, hick_uri);
        }
        let stage_root = self.staging.document_dir(hick_uri).ok();
        for name in previous.files.keys().filter(|name| !imports.contains_key(*name)) {
            if let Ok(path) = self.staging.vfile_path(hick_uri, name) {
                let _ = std::fs::remove_file(path);
            }
        }
        for (name, (target, text)) in imports {
            let existing = self.staging.vfile_path(hick_uri, &name).ok();
            let unchanged = previous.files.get(&name).is_some_and(|old| old.hash == target.hash)
                && stage_root.as_deref().and_then(|root| read_staged_import(root, &name))
                    .is_some_and(|bytes| diagnostic_source_digest(&bytes) == target.hash);
            if unchanged || self.staging.write_vfile(hick_uri, &name, &text).is_ok() {
                projection.files.insert(name, target);
            } else {
                if let Some(path) = existing {
                    let _ = std::fs::remove_file(path);
                }
                projection.missing.insert(name);
            }
        }
        for (&language, plan) in &previous.analysis_projects {
            let current = projection.analysis_projects.get(language);
            for path in plan.files.keys().map(String::as_str).chain(plan.fallback.as_ref().map(|(name, _)| *name)) {
                let retained = current.is_some_and(|current| current.files.contains_key(path) || current.fallback.as_ref().is_some_and(|(name, _)| *name == path));
                if !retained && !projected_files.iter().any(|(name, _)| *name == path)
                    && state.evaluated_project.is_none()
                    && let Ok(path) = self.staging.vfile_path(hick_uri, path)
                {
                    let _ = std::fs::remove_file(path);
                }
            }
        }
        for (name, content) in projection.analysis_projects.values().filter_map(|plan| plan.fallback.as_ref()) {
            let unchanged = self.staging.vfile_path(hick_uri, name).ok()
                .and_then(|path| std::fs::read_to_string(path).ok())
                .is_some_and(|current| current == *content);
            if !unchanged && let Err(error) = self.staging.write_vfile(hick_uri, name, content) {
                self.report_staging_failure(hick_uri, &error).await;
            }
        }
        for (vf, (content, _)) in &service_files {
            if state.evaluated_project.is_some() && state.project_maps.contains_key(&vf.path) {
                continue;
            }
            if let Err(error) = self.staging.write_vfile(hick_uri, &vf.path, content) {
                self.report_staging_failure(hick_uri, &error).await;
            }
        }

        // Start replacements after all staged bytes are in place. A reservation
        // cannot publish after shutdown or after it has been superseded.
        let mut refreshed_children = HashMap::new();
        for (language, startup) in startups {
            match startup.start().await {
                Ok(started) => {
                    if let Some(child) = self.dispatcher.lock().await.publish_child(started) {
                        refreshed_children.insert(language, child);
                    }
                }
                Err(error) => tracing::warn!(language, %error, "staged provider restart failed"),
            }
        }
        projection.retry.extend(refresh_languages.iter().filter(|language| {
            !refreshed_children.contains_key(*language)
                && service_files.iter().any(|(file, _)| file.language_id == Some(**language))
        }).copied());

        // 6. For each virtual file with a known language, forward to child LSP.
        let mut new_open_vfiles = Vec::new();

        let primary_source_hash = diagnostic_source_digest(source);
        for (vf, (content, removed_framing)) in service_files {
            tracing::debug!(path = %vf.path, language_id = ?vf.language_id, "processing virtual file");

            let lang_id = match vf.language_id {
                Some(id) => id,
                None => continue,
            };
            if projection.retry.contains(lang_id) {
                continue;
            }

            let forward_to_lsp = lsp_command(lang_id).is_ok();
            if !forward_to_lsp && !has_import_organizer(lang_id) && !hick_structure::supports_outline(lang_id) {
                continue;
            }

            let vf_uri = self.vfile_uri(hick_uri, &vf.path);
            tracing::debug!(%vf_uri, content_len = content.len(), "forwarding to child LSP");
            let position_map = if let Some(map) = state.project_maps.get(&vf.path) {
                map.clone()
            } else {
                let map = PositionMap::build(&vf.segments);
                if removed_framing { map.without_first_line() } else { map }
            };

            // Store the mapping.
            {
                let mut index = self.vfile_index.write().await;
                index.insert(
                    vf_uri.clone(),
                    VFileMapping {
                        source_revision: crate::source_identity::SourceRevision::fresh(),
                        hick_uri: hick_uri.clone(),
                        language_id: lang_id.to_string(),
                        root_uri: root_uri.clone(),
                        position_map,
                        provider_diagnostics: Vec::new(), provider_diagnostics_from_pull: false,
                        provider_source: content.clone(),
                        provider_version: Some(vfile_version),
                        primary_source_hash: primary_source_hash.clone(),
                    },
                );
            }

            if !forward_to_lsp {
                new_open_vfiles.push(vf_uri);
                continue;
            }

            // Send to child LSP.
            tracing::debug!(lang_id, %root_uri, "acquiring dispatcher lock for child LSP");
            tracing::debug!(lang_id, "dispatching to child LSP");
            let provider = match refreshed_children.get(lang_id) {
                Some(child) => Ok(child.clone()),
                None => self.dispatcher.lock().await.get_or_spawn(lang_id, &root_uri).await.cloned(),
            };
            match provider {
                Ok(handle) => {
                    tracing::debug!(lang_id, "child LSP ready, sending didOpen");
                    let open = handle.notify(
                            "textDocument/didOpen",
                            serde_json::json!({
                                "textDocument": {
                                    "uri": vf_uri.as_str(),
                                    "languageId": lang_id,
                                    "version": vfile_version,
                                    "text": content,
                                }
                            }),
                        );
                    if refreshed_children.contains_key(lang_id) {
                        let opened = tokio::time::timeout(std::time::Duration::from_secs(2), open)
                            .await.is_ok_and(|result| result.is_ok());
                        if !opened {
                            projection.retry.insert(lang_id);
                            {
                                let mut index = self.vfile_index.write().await;
                                index.retain(|_, map| &map.hick_uri != hick_uri || map.language_id != lang_id);
                                new_open_vfiles.retain(|uri| index.contains_key(uri));
                            }
                            let mut dispatcher = self.dispatcher.lock().await;
                            if dispatcher.get_child(lang_id, &root_uri).is_ok_and(|child| child.same_connection(&handle)) {
                                dispatcher.detach_child(lang_id, &root_uri);
                            }
                            drop(dispatcher);
                            handle.abort().await;
                            continue;
                        }
                    } else if let Err(e) = open.await {
                        tracing::warn!(
                            language_id = lang_id,
                            path = %vf.path,
                            error = %e,
                            "failed to send didOpen to child LSP"
                        );
                    }

                    new_open_vfiles.push(vf_uri);
                }
                Err(e) => {
                    tracing::warn!(
                        language_id = lang_id,
                        error = %e,
                        "failed to spawn child LSP"
                    );
                }
            }
        }

        // 7. Update stored state.
        if let Some(entry) = self.documents.write().await.get_mut(hick_uri) {
            entry.staged_imports = projection;
        }
        self.store_document(hick_uri, state, new_open_vfiles, vfile_version)
            .await;
    }

    /// A plain file — `src/main.rs`, `app.py`, a `justfile` — opened in the
    /// app. There is nothing to weave: the file is handed to its language
    /// server as itself, at its real path, with the project it belongs to as
    /// the root, and every position maps to itself.
    ///
    /// This is the path an ordinary editor takes for every file, and it is
    /// what makes the app an editor for a repository rather than only for the
    /// documents in it. A file whose language has no server, or whose
    /// language nothing recognises, is left alone: no diagnostics, no
    /// answers, and no error — a justfile with no language server is not a
    /// problem to report.
    async fn process_plain_file(&self, uri: &Url, source: &str) {
        let Some(language_id) = plain_language(uri) else {
            return;
        };
        if lsp_command(language_id).is_err() && !has_import_organizer(language_id) && !hick_structure::supports_outline(language_id) {
            tracing::debug!(
                language_id,
                "no LSP command for language, skipping plain file"
            );
            return;
        }
        let root_uri = self.plain_root_uri(uri).await;
        self.process_file_at(uri, uri, source, language_id, root_uri)
            .await;
    }
    async fn process_file_at(
        &self,
        uri: &Url,
        child_uri: &Url,
        source: &str,
        language_id: &str,
        root_uri: String,
    ) {
        let lines = source.split('\n').count() as u32;

        // Already open with this child: a change, not a reopen. Sending
        // didOpen twice for one URI is a protocol violation some servers
        // answer by dropping the file.
        let (version, already_open) = {
            let docs = self.documents.read().await;
            match docs.get(uri) {
                Some(entry) => (
                    entry.vfile_version + 1,
                    entry.open_vfiles.contains(child_uri),
                ),
                None => (1, false),
            }
        };
        let mapping_revision = crate::source_identity::SourceRevision::fresh();
        {
            let mut index = self.vfile_index.write().await;
            // clangd suppresses identical diagnostic publications. A pane
            // remount can sync unchanged source, so retain the exact payload
            // only for the same provider/document/source identity.
            let diagnostics = index
                .get(child_uri)
                .filter(|previous| {
                    !previous.provider_diagnostics_from_pull
                        && previous.hick_uri == *uri
                        && previous.language_id == language_id
                        && previous.root_uri == root_uri
                        && previous.provider_source == source
                })
                .map(|previous| previous.provider_diagnostics.clone())
                .unwrap_or_default();
            index.insert(
                child_uri.clone(),
                VFileMapping {
                    source_revision: mapping_revision,
                    hick_uri: uri.clone(),
                    language_id: language_id.to_string(),
                    root_uri: root_uri.clone(),
                    position_map: PositionMap::identity(lines),
                    provider_diagnostics: diagnostics, provider_diagnostics_from_pull: false,
                    provider_source: source.to_string(),
                    provider_version: Some(version),
                    primary_source_hash: diagnostic_source_digest(source),
                },
            );
        }

        // A local organizer still owns a source mapping and revision even
        // when no child server can accept didOpen for this language.
        if lsp_command(language_id).is_err() {
            let mut docs = self.documents.write().await;
            let entry = docs.entry(uri.clone()).or_insert_with(DocEntry::empty);
            entry.state = None;
            entry.open_vfiles = vec![child_uri.clone()];
            entry.vfile_version = version;
            return;
        }

        let direct = uri == child_uri && uri.scheme() == "file";
        let mut dispatcher = self.dispatcher.lock().await;
        let handle = match dispatcher.get_or_spawn_with_diagnostics(language_id, &root_uri, direct).await {
            Ok(handle) => handle.clone(),
            Err(e) => {
                tracing::warn!(language_id, error = %e, "failed to spawn child LSP for plain file");
                return;
            }
        };
        let result = if already_open {
            handle
                .notify(
                    "textDocument/didChange",
                    serde_json::json!({
                        "textDocument": { "uri": child_uri.as_str(), "version": version },
                        "contentChanges": [{ "text": source }],
                    }),
                )
                .await
        } else {
            handle
                .notify(
                    "textDocument/didOpen",
                    serde_json::json!({
                        "textDocument": {
                            "uri": child_uri.as_str(),
                            "languageId": language_id,
                            "version": version,
                            "text": source,
                        }
                    }),
                )
                .await
        };
        let delivered = result.is_ok();
        let pull = match result {
            Ok(()) if direct => static_diagnostics::identifier(
                dispatcher.server_capabilities(language_id, &root_uri), language_id, uri,
            ),
            Ok(()) => None,
            Err(e) => {
                tracing::warn!(language_id, %uri, error = %e, "failed to sync plain file to child LSP");
                None
            }
        };
        drop(dispatcher);

        let mut docs = self.documents.write().await;
        let entry = docs.entry(uri.clone()).or_insert_with(DocEntry::empty);
        entry.state = None;
        entry.open_vfiles = vec![child_uri.clone()];
        entry.vfile_version = version;
        entry.plain_provider = delivered.then(|| handle.clone());
        let gate = entry.preparation.clone();
        drop(docs);
        if let Some(identifier) = pull {
            self.static_diagnostics.schedule(self, static_diagnostics::Pull {
                target: static_diagnostics::Target {
                    uri: uri.clone(),
                    language: language_id.into(),
                    root: root_uri,
                    mapping_revision,
                    version,
                    gate,
                },
                handle,
                identifier,
            });
        }
    }

    /// Python selects its owning uv workspace when known; other files keep
    /// the editor's workspace or the stray file's containing repository.
    async fn plain_root_uri(&self, uri: &Url) -> String {
        let workspace = self.workspace_root.read().await.clone();
        let Ok(path) = uri.to_file_path() else {
            // Not a file URI at all: the root is wherever this server was
            // pointed, and the child is told the same.
            return workspace.map(|u| u.to_string()).unwrap_or_default();
        };
        let root = crate::project_environment::plain_root(
            &path,
            workspace.and_then(|w| w.to_file_path().ok()),
        );
        Url::from_directory_path(&root)
            .map(|u| u.to_string())
            .unwrap_or_default()
    }

    /// Record what this document parsed to, and which virtual files are open.
    async fn store_document(
        &self,
        hick_uri: &Url,
        state: HickDocumentState,
        open_vfiles: Vec<Url>,
        vfile_version: i32,
    ) {
        let dependencies=match state.project_sources.keys().map(|name|crate::project::source_document_uri(hick_uri,name)).collect::<std::result::Result<std::collections::HashSet<_>,_>>(){
            Ok(dependencies)=>dependencies,
            Err(message)=>{self.client.log_message(MessageType::ERROR,format!("Project source identities could not be captured: {message}")).await;self.close_vfiles_for(hick_uri,&[]).await;return;}
        };
        let mut docs = self.documents.write().await;
        let entry = docs.entry(hick_uri.clone()).or_insert_with(DocEntry::empty);
        entry.project_dependencies=dependencies;
        entry.state = Some(state);
        entry.open_vfiles = open_vfiles;
        entry.vfile_version = vfile_version;
    }

    /// Close all virtual files associated with a .md document.
    ///
    /// Sends `textDocument/didClose` to each child LSP so that re-opening the
    /// same URI later is not a protocol violation. Only prunes accumulated
    /// diagnostics for virtual files that are no longer in `new_vfile_uris`,
    /// keeping existing diagnostics for files that will be refreshed.
    async fn close_vfiles_for(&self, hick_uri: &Url, new_vfile_uris: &[Url]) {
        let old_vfiles = {
            let docs = self.documents.read().await;
            match docs.get(hick_uri) {
                Some(entry) => entry.open_vfiles.clone(),
                None => return,
            }
        };

        // Collect (uri, language_id, root) triples before sending didClose.
        let to_close: Vec<(Url, String, String)> = {
            let mut index = self.vfile_index.write().await;
            old_vfiles
                .iter()
                .filter_map(|vf_uri| {
                    index
                        .remove(vf_uri)
                        .map(|m| (vf_uri.clone(), m.language_id, m.root_uri))
                })
                .collect()
        };

        // Remove accumulated diagnostics only for virtual files that no
        // longer exist, so that diagnostics for surviving files persist
        // until the child LSP sends fresh ones.
        {
            let mut diags = self.child_diagnostics.write().await;
            if let Some(per_hick) = diags.get_mut(hick_uri) {
                // The document's own diagnostics live under its own URI.
                per_hick.retain(|vf_uri, _| vf_uri == hick_uri || new_vfile_uris.contains(vf_uri));
            }
        }

        // Republish the remaining accumulated diagnostics (minus removed files).
        let remaining = {
            let store = self.child_diagnostics.read().await;
            store
                .get(hick_uri)
                .map(|per_hick| per_hick.values().flatten().cloned().collect::<Vec<_>>())
                .unwrap_or_default()
        };
        self.client
            .publish_diagnostics(hick_uri.clone(), remaining, None)
            .await;

        let closing: Vec<_> = {
            let dispatcher = self.dispatcher.lock().await;
            to_close.into_iter().filter_map(|(uri, language, root)| {
                dispatcher.get_child(&language, &root).ok().map(|handle| (uri, handle.clone()))
            }).collect()
        };
        for (uri, handle) in closing {
            let _ = handle.notify(
                "textDocument/didClose",
                serde_json::json!({ "textDocument": { "uri": uri.as_str() } }),
            ).await;
        }
    }

    /// Find the virtual file (and translated position) for a position in a
    /// .md document, if any virtual file covers that source line.
    async fn virtual_target(
        &self,
        hick_uri: &Url,
        pos: Position,
    ) -> Option<(Url, String, Position)> {
        self.virtual_target_mode(hick_uri,pos,false).await
    }
    async fn virtual_read_target(&self,hick_uri:&Url,pos:Position)->Option<(Url,String,Position)> {
        self.virtual_target_mode(hick_uri,pos,true).await
    }
    async fn virtual_target_mode(&self,hick_uri:&Url,pos:Position,inspection:bool)->Option<(Url,String,Position)> {
        let inspected_hash=if inspection {self.documents.read().await.get(hick_uri).filter(|entry|!entry.preparing).and_then(|entry|entry.source_hash.clone())} else {None};
        let index = self.vfile_index.read().await;
        // Exact embedded syntax outranks a whole-document Markdown reading.
        // Never let HashMap iteration choose between those independent roles.
        if inspection {
            let mut exact=None;
            for (vf_uri,mapping) in index.iter().filter(|(_,mapping)|&mapping.hick_uri==hick_uri && mapping.position_map.is_inspection() && inspected_hash.as_ref()==Some(&mapping.primary_source_hash)) {
                if let Some((line,column))=mapping.position_map.to_virtual(pos.line,pos.character) {
                    if exact.is_some(){return None;}
                    exact=Some((vf_uri.clone(),mapping.language_id.clone(),Position::new(line,column)));
                }
            }
            if exact.is_some(){return exact;}
        }
        let mut target = None;
        for (vf_uri, mapping) in index.iter() {
            if &mapping.hick_uri == hick_uri
                && !mapping.position_map.is_inspection()
                && let Some((vl, vc)) = mapping.position_map.to_virtual(pos.line, pos.character)
            {
                if mapping.position_map.is_project() && target.is_some() {
                    return None;
                }
                let candidate = (
                    vf_uri.clone(),
                    mapping.language_id.clone(),
                    Position::new(vl, vc),
                );
                if !mapping.position_map.is_project() {
                    return Some(candidate);
                }
                target = Some(candidate);
            }
        }
        target
    }

    /// Every virtual file of `hick_uri`, with its language and position map.
    ///
    /// Document-wide requests — outline, colouring, folding — have no
    /// position to route by, so they go to every child that owns part of the
    /// document and the answers are merged.
    async fn virtual_files_of(&self, hick_uri: &Url) -> Vec<(Url, String, PositionMap)> {
        self.virtual_files_mode(hick_uri,false).await
    }
    async fn virtual_read_files_of(&self,hick_uri:&Url)->Vec<(Url,String,PositionMap)> {
        self.virtual_files_mode(hick_uri,true).await
    }
    async fn virtual_files_mode(&self,hick_uri:&Url,inspection:bool)->Vec<(Url,String,PositionMap)> {
        let inspected_hash=if inspection {self.documents.read().await.get(hick_uri).filter(|entry|!entry.preparing).and_then(|entry|entry.source_hash.clone())} else {None};
        let index = self.vfile_index.read().await;
        index
            .iter()
            .filter(|(_, mapping)| &mapping.hick_uri == hick_uri && (!mapping.position_map.is_inspection() || (inspection && inspected_hash.as_ref()==Some(&mapping.primary_source_hash))))
            .map(|(vf_uri, mapping)| {
                (
                    vf_uri.clone(),
                    mapping.language_id.clone(),
                    mapping.position_map.clone(),
                )
            })
            .collect()
    }

    /// Send a request carrying only a document, to one child.
    async fn child_document_request(
        &self,
        method: &str,
        vf_uri: &Url,
        language_id: &str,
        extra: Option<serde_json::Value>,
    ) -> Option<serde_json::Value> {
        self.child_document_request_with_deadline(method, vf_uri, language_id, extra, None).await
    }

    async fn child_document_request_with_deadline(
        &self, method: &str, vf_uri: &Url, language_id: &str,
        extra: Option<serde_json::Value>, deadline: Option<tokio::time::Instant>,
    ) -> Option<serde_json::Value> {
        let root_uri = self.root_of(vf_uri).await?;
        let inspection=self.vfile_index.read().await.get(vf_uri).is_some_and(|mapping|mapping.position_map.is_inspection());
        let lease=if inspection {self.inspection_request_lease(vf_uri).await} else {None};
        if inspection && lease.is_none() {return None;}
        let handle = {
            let dispatcher = if deadline.is_some() {
                self.dispatcher.try_lock().ok()?
            } else {
                self.dispatcher.lock().await
            };
            dispatcher.get_child(language_id, &root_uri).ok()?.clone()
        };
        let mut params = serde_json::json!({ "textDocument": { "uri": vf_uri.as_str() } });
        if let Some(serde_json::Value::Object(extra)) = extra
            && let Some(obj) = params.as_object_mut()
        {
            for (k, v) in extra {
                obj.insert(k, v);
            }
        }
        let reply = if let Some(deadline) = deadline {
            let remaining = deadline.checked_duration_since(tokio::time::Instant::now())?;
            handle.request_with_reply_timeout(method, params, remaining).await
        } else {
            handle.request(method, params).await
        };
        if let Some(lease)=lease {if !self.inspection_request_current(vf_uri,&lease).await {return None;}}
        match reply {
            Ok(v) if !v.is_null() => Some(v),
            _ => None,
        }
    }

    /// Read installed projection bytes without asking a language server.
    async fn local_outline(&self, uri: &Url, revision: crate::source_identity::SourceRevision, hash: &str) -> HashMap<Url, Vec<DocumentSymbol>> {
        let (inspection_current, markdown) = {
            let documents = self.documents.read().await;
            let current = documents.get(uri).filter(|entry| entry.source_revision == revision);
            let markdown = current.filter(|entry| is_markdown_path(uri)
                && entry.source_text.len() <= crate::fenced_source::MAX_SOURCE)
                .map(|entry| entry.source_text.clone());
            (current.is_some_and(|entry| !entry.preparing), markdown)
        };
        let directory = self.fenced_inspection_directory(uri);
        let index = self.vfile_index.read().await;
        let mut sources = index.iter()
            .filter(|(_, mapping)| &mapping.hick_uri == uri && mapping.primary_source_hash == hash
                && (inspection_current || !mapping.position_map.is_inspection())
                && hick_structure::supports_outline(&mapping.language_id)
                && mapping.provider_source.len() <= 512 * 1024)
            .collect::<Vec<_>>();
        sources.sort_by(|(left, _), (right, _)| left.as_str().cmp(right.as_str()));
        let mut budget: usize = 2 * 1024 * 1024;
        let mut sources = sources.into_iter().take(32).filter_map(|(virtual_uri, mapping)| {
            budget = budget.checked_sub(mapping.provider_source.len())?;
            Some((virtual_uri.clone(), mapping.language_id.clone(), mapping.provider_source.clone(), mapping.position_map.clone()))
        }).collect::<Vec<_>>();
        drop(index);
        let symbols = tokio::task::spawn_blocking(move || {
            // Fences can supply local declarations whether or not a provider
            // opened their inspection documents. Use the same URI to merge
            // the local and provider results for a fence.
            if let Some(markdown) = markdown
                && let Ok(prepared) = crate::fenced_source::FencedReadings::prepare(&markdown)
            {
                for reading in prepared.readings {
                    if sources.len() == 32 { break; }
                    if !hick_structure::supports_outline(&reading.language)
                        || reading.content.len() > 512 * 1024 { continue; }
                    let virtual_uri = directory.as_deref().and_then(|path| fenced_child_uri(path, &reading))
                        .or_else(|| Url::parse(&format!("hick-local-outline:///fence/{}", reading.ordinal)).ok());
                    let Some(virtual_uri) = virtual_uri else { continue; };
                    if sources.iter().any(|(existing, ..)| *existing == virtual_uri) { continue; }
                    let Some(remaining) = budget.checked_sub(reading.content.len()) else { continue; };
                    let Ok(map) = PositionMap::inspection(&reading, prepared.sources.clone()) else { continue; };
                    budget = remaining;
                    sources.push((virtual_uri, reading.language, reading.content, map));
                }
            }
            let mut by_file = HashMap::new();
            let mut count = 0;
            for (virtual_uri, language, source, map) in sources {
                let mut symbols = Vec::new();
                let Some(outline) = hick_structure::outline(&language, &source) else { continue; };
                for item in outline {
                    let Some((line, column)) = map.to_source(item.start.0, item.start.1) else { continue; };
                    let Some((end_line, end_column)) = map.to_source(item.end.0, item.end.1) else { continue; };
                    let selection = Range::new(Position::new(line, column), Position::new(end_line, end_column));
                    if selection.start >= selection.end { continue; }
                    let kind = match item.kind {
                        "class" | "record" => SymbolKind::CLASS,
                        "struct" => SymbolKind::STRUCT,
                        "constructor" => SymbolKind::CONSTRUCTOR,
                        "module" => SymbolKind::MODULE,
                        "namespace" => SymbolKind::NAMESPACE,
                        "property" => SymbolKind::PROPERTY,
                        "event" => SymbolKind::EVENT,
                        "function" | "delegate" => SymbolKind::FUNCTION,
                        "method" => SymbolKind::METHOD,
                        "enum" => SymbolKind::ENUM,
                        "trait" | "interface" => SymbolKind::INTERFACE,
                        "const" => SymbolKind::CONSTANT,
                        _ => SymbolKind::OBJECT,
                    };
                    #[allow(deprecated)]
                    symbols.push(DocumentSymbol {
                        name: item.name, detail: Some("Local syntax".into()), kind, tags: None,
                        deprecated: None, range: selection, selection_range: selection, children: None,
                    });
                    count += 1;
                    if count == 4096 { break; }
                }
                if !symbols.is_empty() {
                    by_file.insert(virtual_uri, symbols);
                }
                if count == 4096 { break; }
            }
            by_file
        }).await.unwrap_or_default();
        if self.documents.read().await.get(uri).is_some_and(|entry| entry.source_revision == revision) {
            symbols
        } else {
            HashMap::new()
        }
    }

    /// Ask every child that owns part of this document, and merge the arrays
    /// they return with every range mapped back into document coordinates.
    async fn fan_out_array(
        &self,
        method: &str,
        hick_uri: &Url,
        extra: Option<serde_json::Value>,
    ) -> Vec<serde_json::Value> {
        let mut out = Vec::new();
        for (vf_uri, language, map) in self.virtual_read_files_of(hick_uri).await {
            let Some(result) = self
                .child_document_request(method, &vf_uri, &language, extra.clone())
                .await
            else {
                continue;
            };
            let translated = translate_bare_ranges(result, &map);
            match translated {
                serde_json::Value::Array(items) => out.extend(items),
                other => out.push(other),
            }
        }
        out
    }

    /// A positional request whose result carries ranges in the same file.
    async fn positional(
        &self,
        method: &str,
        uri: &Url,
        pos: Position,
        extra: Option<serde_json::Value>,
    ) -> Option<serde_json::Value> {
        self.positional_result(method, uri, pos, extra)
            .await
            .ok()
            .flatten()
    }

    async fn positional_result(
        &self,
        method: &str,
        uri: &Url,
        pos: Position,
        extra: Option<serde_json::Value>,
    ) -> Result<Option<serde_json::Value>> {
        let Some((vf_uri, lang, vpos)) = self.virtual_read_target(uri, pos).await else {
            return Ok(None);
        };
        let Some(result) = self
            .child_request_result(method, &vf_uri, &lang, vpos, extra)
            .await?
        else {
            return Ok(None);
        };
        let map = {
            let index = self.vfile_index.read().await;
            index.get(&vf_uri).map(|m| m.position_map.clone())
        };
        Ok(Some(match map {
            Some(map) => translate_bare_ranges(result, &map),
            None => result,
        }))
    }

    async fn location_revision(&self, uri: &Url) -> Option<crate::source_identity::SourceRevision> {
        let (revision, projection) = {
            let docs = self.documents.read().await;
            let entry = docs.get(uri).filter(|entry| !entry.preparing)?;
            let projection = entry.state.as_ref().map(|_| entry.staged_imports.clone());
            (entry.source_revision, projection)
        };
        let Some(projection) = projection else { return Some(revision); };
        let needs_retry = !projection.retry.is_empty();
        let repair = if projection.workspace.is_some() {
            let stage = self.staging.document_dir(uri).ok()?;
            !tokio::task::spawn_blocking(move || staged_projection_matches(&stage, &projection))
                .await.ok()?
        } else {
            false
        };
        if !repair && !needs_retry {
            return Some(revision);
        }
        let source = {
            let docs = self.documents.read().await;
            docs.get(uri).filter(|entry| !entry.preparing && entry.source_revision == revision)?
                .source_text.clone()
        };
        // A cancelled location request must not leave the provider between
        // didClose and didOpen. Only its waiter belongs to the request.
        let backend = self.clone();
        let uri = uri.clone();
        tokio::spawn(async move {
            backend.prepare_document_local(&uri, &source, DocumentPreparation::SavedImports { revision, repair }).await
        }).await.ok().flatten()
    }

    async fn location_revision_current(&self, uri: &Url, revision: crate::source_identity::SourceRevision) -> bool {
        self.documents.read().await.get(uri)
            .is_some_and(|entry| !entry.preparing && entry.source_revision == revision)
    }

    /// Read a virtual definition only when the same live provider still
    /// resolves the current authored position to that exact URI.
    pub async fn definition_reading(&self, params: serde_json::Value) -> Result<Option<serde_json::Value>> {
        #[derive(serde::Deserialize)]
        #[serde(rename_all = "camelCase")]
        struct ReadingRequest {
            text_document: TextDocumentIdentifier,
            position: Position,
            target_uri: Url,
        }

        let request: ReadingRequest = serde_json::from_value(params)
            .map_err(|_| tower_lsp::jsonrpc::Error::invalid_params("Invalid definition reading request"))?;
        Ok(self.fetch_definition_reading(&request.text_document.uri, request.position, &request.target_uri).await)
    }

    async fn fetch_definition_reading(&self, uri: &Url, pos: Position, target: &Url) -> Option<serde_json::Value> {
        let revision = self.location_revision(uri).await?;
        let (vf_uri, language, vpos) = self.virtual_read_target(uri, pos).await?;
        let reading = hick_plugins::lsp_discovery::DEFINITION_READINGS.iter()
            .find(|reading| reading.language == language && reading.scheme == target.scheme())?;
        let (root, mapping_revision) = {
            let index = self.vfile_index.read().await;
            let mapping = index.get(&vf_uri)?;
            if mapping.position_map.is_inspection() { return None; }
            (mapping.root_uri.clone(), mapping.source_revision)
        };
        let handle = self.dispatcher.lock().await.get_child(&language, &root).ok()?.clone();
        let current = || async {
            if !self.location_revision_current(uri, revision).await { return false; }
            let same_mapping = self.vfile_index.read().await.get(&vf_uri)
                .is_some_and(|mapping| mapping.source_revision == mapping_revision);
            same_mapping && self.dispatcher.lock().await.get_child(&language, &root)
                .is_ok_and(|child| child.same_connection(&handle))
        };
        if !current().await { return None; }
        let response = handle.request_with_reply_timeout("textDocument/definition", serde_json::json!({
            "textDocument": { "uri": vf_uri }, "position": vpos,
        }), std::time::Duration::from_secs(8)).await.ok()?;
        let range = match serde_json::from_value::<GotoDefinitionResponse>(response).ok()? {
            GotoDefinitionResponse::Scalar(location) => (location.uri == *target).then_some(location.range),
            GotoDefinitionResponse::Array(locations) => locations.into_iter()
                .find(|location| location.uri == *target).map(|location| location.range),
            GotoDefinitionResponse::Link(links) => links.into_iter()
                .find(|link| link.target_uri == *target).map(|link| link.target_selection_range),
        }?;
        if !current().await { return None; }
        let response = handle.request_with_reply_timeout(reading.request, serde_json::json!({
            "textDocument": { "uri": target },
        }), std::time::Duration::from_secs(8)).await.ok()?;
        let source = response.get(reading.source_field)?.as_str()?;
        if source.len() > 1024 * 1024 || !current().await { return None; }
        let title = response.get(reading.title_field).and_then(|value| value.as_str())
            .unwrap_or("Dependency source").chars().take(180).collect::<String>();
        Some(serde_json::json!({ "title": title, "source": source, "range": range }))
    }

    /// Resolve locations against the captured source. A provider that explicitly
    /// declines the Declaration method can still locate the symbol's definition.
    /// An empty reply from a supported method and other errors keep their meaning.
    async fn positional_locations(
        &self,
        method: &str,
        uri: &Url,
        pos: Position,
        extra: Option<serde_json::Value>,
    ) -> Option<serde_json::Value> {
        let revision = self.location_revision(uri).await?;
        let (vf_uri, lang, vpos) = self.virtual_read_target(uri, pos).await?;
        if !self.location_revision_current(uri, revision).await { return None; }
        let reply = self.child_request_result(method, &vf_uri, &lang, vpos, extra).await;
        let mut result = match reply {
            Err(error) if method == "textDocument/declaration"
                && error.code.code() == tower_lsp::jsonrpc::ErrorCode::MethodNotFound.code() =>
            {
                if !self.location_revision_current(uri, revision).await { return None; }
                self.child_request("textDocument/definition", &vf_uri, &lang, vpos, None).await?
            }
            other => other.ok().flatten()?,
        };
        let imports = {
            let docs = self.documents.read().await;
            let origin = docs.get(uri).filter(|entry| !entry.preparing && entry.source_revision == revision)?;
            origin.staged_imports.clone()
        };
        let mut index = self.index_snapshot().await;
        let mut retired = std::collections::HashSet::new();
        let location_uri = |location: &serde_json::Value| location.get("uri").or_else(|| location.get("targetUri"))
            .and_then(serde_json::Value::as_str).map(uri_key);
        let wanted: std::collections::HashSet<_> = match &result {
            serde_json::Value::Array(items) => items.iter().filter_map(location_uri).collect(),
            one => location_uri(one).into_iter().collect(),
        };
        let aliases: Vec<_> = imports.files.iter().filter_map(|(name, target)| {
            let key = uri_key(self.staging.vfile_uri(uri, name).as_str());
            wanted.contains(&key).then(|| (key, target.uri.clone()))
        }).collect();
        let tracks_saved_modules = imports.workspace.is_some();
        if !aliases.is_empty() {
            // The returned leaf can be unchanged while an intermediate re-export
            // redirected it. Check the bounded projection off the async worker
            // and then compare it with all current held editor snapshots.
            let stage = self.staging.document_dir(uri).ok();
            let checked_imports = tokio::task::spawn_blocking(move || {
                stage.as_deref().is_some_and(|path| staged_projection_matches(path, &imports))
                    .then_some(imports)
            }).await.ok().flatten();
            let docs = self.documents.read().await;
            let current = checked_imports.is_some_and(|imports| imports.files.values().all(|target| {
                docs.get(&target.uri).is_none_or(|entry| !entry.preparing
                    && entry.source_hash.as_deref() == Some(target.hash.as_str()))
            }));
            for (key, target) in aliases {
                if current {
                    index.entry(key).or_insert_with(|| (target, PositionMap::identity(u32::MAX)));
                } else {
                    retired.insert(key);
                }
            }
        }
        if !self.location_revision_current(uri, revision).await { return None; }
        if tracks_saved_modules && let Ok(stage_uri) = self.staging.document_root_uri(uri) {
            // A child may still name a removed private copy. Only generated
            // mappings and admitted aliases can name this staging tree. Use
            // the same normalized keys as the child locations on every OS.
            let stage_key = uri_key(&stage_uri);
            let prefix = format!("{}/", stage_key.trim_end_matches('/'));
            retired.extend(wanted.into_iter().filter(|key| key.starts_with(&prefix) && !index.contains_key(key)));
        }
        let retained = |location: &serde_json::Value| location.get("uri").or_else(|| location.get("targetUri"))
            .and_then(serde_json::Value::as_str).is_none_or(|uri| !retired.contains(&uri_key(uri)));
        if let Some(items) = result.as_array_mut() {
            items.retain(retained);
        } else if !retained(&result) {
            return None;
        }
        Some(translate_locations(result, &index))
    }

    /// Remember each item the child produced, plant a key in its `data`, and
    /// hand back the same items in DOCUMENT coordinates.
    ///
    /// The key replaces whatever the child had in `data`, and the original is
    /// kept in the stored copy — so the child still sees its own `data` when
    /// the item comes back, and the client sees only ours.
    async fn remember_hierarchy(
        &self,
        result: serde_json::Value,
        vf_uri: &Url,
        language: &str,
    ) -> serde_json::Value {
        let serde_json::Value::Array(items) = result else {
            return serde_json::Value::Null;
        };
        let index = self.index_snapshot().await;
        let mut out = Vec::with_capacity(items.len());
        for item in items {
            out.push(self.remember_one(item, vf_uri, language, &index).await);
        }
        serde_json::Value::Array(out)
    }

    /// One item: stored as the child made it, returned in document lines.
    async fn remember_one(
        &self,
        item: serde_json::Value,
        vf_uri: &Url,
        language: &str,
        index: &HashMap<String, (Url, PositionMap)>,
    ) -> serde_json::Value {
        // The child's own uri is preferred over the request's: an outgoing
        // call lands in whatever file defines the callee, which need not be
        // the file the question was asked in.
        let owner = item
            .get("uri")
            .and_then(|u| u.as_str())
            .and_then(|u| Url::parse(u).ok())
            .unwrap_or_else(|| vf_uri.clone());
        let key = format!("hick-{}", uuid_ish());
        self.prepared_hierarchy.write().await.insert(
            key.clone(),
            PreparedHierarchyItem {
                vf_uri: owner,
                language: language.to_string(),
                item: item.clone(),
            },
        );
        // `selectionRange` is translated explicitly, against the map for the
        // item's OWN file and before `uri` is rewritten. `translate_locations`
        // knows `range` and a LocationLink's target ranges, and returns as
        // soon as it has done them — so this one would be left in the child's
        // coordinates, pointing at a line of the staged file, which is a line
        // of nothing. It is the name of the symbol in the hierarchy tree, so
        // clicking it would land somewhere arbitrary.
        let selection = item
            .get("uri")
            .and_then(|u| u.as_str())
            .and_then(|u| index.get(&uri_key(u)))
            .zip(item.get("selectionRange").cloned())
            .map(|((_, map), range)| translate_bare_ranges(range, map));

        let mut translated = translate_locations(item, index);
        if let Some(object) = translated.as_object_mut() {
            if let Some(selection) = selection {
                object.insert("selectionRange".into(), selection);
            }
            object.insert("data".into(), serde_json::json!({ "hick": key }));
        }
        translated
    }

    /// The item the child produced, for an item the client handed back.
    async fn recall_hierarchy(&self, item: &serde_json::Value) -> Option<PreparedHierarchyItem> {
        let key = item.pointer("/data/hick")?.as_str()?.to_string();
        self.prepared_hierarchy.read().await.get(&key).cloned()
    }

    /// Ask the child a hierarchy follow-up about an item it produced.
    async fn hierarchy_followup(
        &self,
        method: &str,
        item: &serde_json::Value,
    ) -> Option<serde_json::Value> {
        let prepared = self.recall_hierarchy(item).await?;
        let root_uri = self.root_of(&prepared.vf_uri).await?;
        let handle = {
            let dispatcher = self.dispatcher.lock().await;
            dispatcher
                .get_child(&prepared.language, &root_uri)
                .ok()?
                .clone()
        };
        let answered = handle
            .request(method, serde_json::json!({ "item": prepared.item }))
            .await
            .ok()?;
        let index = self.index_snapshot().await;
        let mut result = translate_locations(answered, &index);
        // Each answer carries another item the client may drill into, so
        // every one of them is remembered too.
        if let serde_json::Value::Array(entries) = &mut result {
            for entry in entries.iter_mut() {
                for field in ["from", "to"] {
                    if let Some(nested) = entry.get(field).cloned() {
                        let remembered = self
                            .remember_one(nested, &prepared.vf_uri, &prepared.language, &index)
                            .await;
                        if let Some(object) = entry.as_object_mut() {
                            object.insert(field.into(), remembered);
                        }
                    }
                }
            }
        }
        Some(result)
    }

    async fn child_request(
        &self,
        method: &str,
        vf_uri: &Url,
        language_id: &str,
        pos: Position,
        extra: Option<serde_json::Value>,
    ) -> Option<serde_json::Value> {
        self.child_request_result(method, vf_uri, language_id, pos, extra)
            .await
            .ok()
            .flatten()
    }

    async fn child_request_result(
        &self,
        method: &str,
        vf_uri: &Url,
        language_id: &str,
        pos: Position,
        extra: Option<serde_json::Value>,
    ) -> Result<Option<serde_json::Value>> {
        let Some(root_uri) = self.root_of(vf_uri).await else {
            return Ok(None);
        };
        let inspection=self.vfile_index.read().await.get(vf_uri).is_some_and(|mapping|mapping.position_map.is_inspection());
        let lease=if inspection {self.inspection_request_lease(vf_uri).await} else {None};
        if inspection && lease.is_none() {return Ok(None);}
        let handle = {
            let dispatcher = self.dispatcher.lock().await;
            let Ok(handle) = dispatcher.get_child(language_id, &root_uri) else {
                return Ok(None);
            };
            handle.clone()
        };
        let mut params = serde_json::json!({
            "textDocument": { "uri": vf_uri.as_str() },
            "position": { "line": pos.line, "character": pos.character },
        });
        if let Some(serde_json::Value::Object(extra)) = extra
            && let Some(obj) = params.as_object_mut()
        {
            for (k, v) in extra {
                obj.insert(k, v);
            }
        }
        let reply=handle.request(method,params).await;
        if let Some(lease)=lease {if !self.inspection_request_current(vf_uri,&lease).await {return Ok(None);}}
        match reply {
            Ok(v) if !v.is_null() => Ok(Some(v)),
            Ok(_) => Ok(None),
            Err(e) => {
                tracing::debug!(method, language_id, error = %e, "child LSP request failed");
                Err(child_request_error(e))
            }
        }
    }

    /// The root the child owning `vf_uri` was initialised against.
    async fn root_of(&self, vf_uri: &Url) -> Option<String> {
        let index = self.vfile_index.read().await;
        index.get(vf_uri).map(|m| m.root_uri.clone())
    }

    /// Snapshot of the vfile index for pure result translation.
    async fn index_snapshot(&self) -> HashMap<String, (Url, PositionMap)> {
        let index = self.vfile_index.read().await;
        index
            .iter()
            .map(|(uri, m)| {
                (
                    uri_key(uri.as_str()),
                    (m.hick_uri.clone(), m.position_map.clone()),
                )
            })
            .collect()
    }

    /// Structural (copy/paste) locations for a request position.
    async fn structural_spans(
        &self,
        hick_uri: &Url,
        pos: Position,
        kind: StructuralKind,
    ) -> Vec<Location> {
        let docs = self.documents.read().await;
        let Some(state) = docs.get(hick_uri).and_then(|e| e.state.as_ref()) else {
            return Vec::new();
        };
        let source = &state.doc.source;
        let Some(offset) = crate::structural::position_to_byte(source, pos.line, pos.character)
        else {
            return Vec::new();
        };
        let spans = match kind {
            StructuralKind::Definition => crate::structural::definition(&state.doc, offset)
                .into_iter()
                .collect::<Vec<_>>(),
            StructuralKind::References {
                include_declaration,
            } => crate::structural::references(&state.doc, offset, include_declaration),
        };
        spans
            .into_iter()
            .map(|(s, e)| {
                let (sl, sc) = crate::structural::byte_to_position(source, s);
                let (el, ec) = crate::structural::byte_to_position(source, e);
                Location {
                    uri: hick_uri.clone(),
                    range: Range {
                        start: Position::new(sl, sc),
                        end: Position::new(el, ec),
                    },
                }
            })
            .collect()
    }

    /// Start a background task that drains child LSP notifications and
    /// translates diagnostics back to .md coordinates.
    fn spawn_notification_handler(&self) {
        let client = self.client.clone();
        let notification_rx = Arc::clone(&self.notification_rx);
        let vfile_index = Arc::clone(&self.vfile_index);
        let child_diagnostics = Arc::clone(&self.child_diagnostics);
        let diagnostic_publication = self.static_diagnostics.publication.clone();

        tokio::spawn(async move {
            tracing::debug!("notification handler started");
            let mut rx = notification_rx.lock().await;
            while let Some(notif) = rx.recv().await {
                tracing::debug!(
                    method = %notif.method,
                    language_id = %notif.language_id,
                    "received child LSP notification"
                );
                if notif.method == "textDocument/publishDiagnostics" {
                    let _order = diagnostic_publication.lock().await;
                    if let Err(e) =
                        handle_child_diagnostics(&client, &vfile_index, &child_diagnostics, &notif)
                            .await
                    {
                        tracing::debug!(error = %e, "failed to process child diagnostics");
                    }
                }
            }
            tracing::debug!("notification handler exited");
        });
    }
}
</storycode:copy>
<a id="f-c936496a03c1-StructuralKind"></a>
### `StructuralKind`

<storycode:copy id="f-c936496a03c1-StructuralKind">
/// Which structural answer to compute.
#[derive(Debug, Clone, Copy)]
enum StructuralKind {
    Definition,
    References { include_declaration: bool },
}

</storycode:copy>
<a id="f-c936496a03c1-drive_lowercased"></a>
### `drive_lowercased`

Translate every `{uri, range}` / `{targetUri, targetRange…}` location in a
child LSP result from virtual-file coordinates back to .md coordinates.
Locations whose URI is not a known virtual file, or whose positions fall on
lines the position map cannot translate (e.g. pasted/synthetic content),
are left untouched — the server-side bridge maps those through run
provenance instead.
A URI reduced to something two programs can agree on.
A child language server answers with its OWN spelling of the same file.
basedpyright on Windows returns `file:///c%3A/Users/…` where
`Url::from_file_path` produced `file:///C:/Users/…` — lowercase drive,
percent-encoded colon, and on some servers a different separator. Keying
the translation index by the raw string misses every one of those, the
location is never translated, and go-to-definition lands the user in a
staging directory instead of their own document.
Comparing the resolved path instead makes the spelling irrelevant. Windows
paths are compared case-insensitively because its filesystem is, and a
server that lowercases a drive letter must not thereby become a different
file.
`/C:/x` -> `/c:/x`, leaving the rest of a case-sensitive path alone.

<storycode:copy id="f-c936496a03c1-drive_lowercased">
/// Translate every `{uri, range}` / `{targetUri, targetRange…}` location in a
/// child LSP result from virtual-file coordinates back to .md coordinates.
///
/// Locations whose URI is not a known virtual file, or whose positions fall on
/// lines the position map cannot translate (e.g. pasted/synthetic content),
/// are left untouched — the server-side bridge maps those through run
/// provenance instead.
/// A URI reduced to something two programs can agree on.
///
/// A child language server answers with its OWN spelling of the same file.
/// basedpyright on Windows returns `file:///c%3A/Users/…` where
/// `Url::from_file_path` produced `file:///C:/Users/…` — lowercase drive,
/// percent-encoded colon, and on some servers a different separator. Keying
/// the translation index by the raw string misses every one of those, the
/// location is never translated, and go-to-definition lands the user in a
/// staging directory instead of their own document.
///
/// Comparing the resolved path instead makes the spelling irrelevant. Windows
/// paths are compared case-insensitively because its filesystem is, and a
/// server that lowercases a drive letter must not thereby become a different
/// file.
/// `/C:/x` -> `/c:/x`, leaving the rest of a case-sensitive path alone.
fn drive_lowercased(text: &str) -> String {
    let bytes = text.as_bytes();
    if bytes.len() >= 3 && bytes[0] == b'/' && bytes[1].is_ascii_alphabetic() && bytes[2] == b':' {
        let mut out = String::with_capacity(text.len());
        out.push('/');
        out.push(bytes[1].to_ascii_lowercase() as char);
        out.push_str(&text[2..]);
        return out;
    }
    text.to_string()
}

</storycode:copy>
<a id="f-c936496a03c1-uri_key"></a>
### `uri_key`

<storycode:copy id="f-c936496a03c1-uri_key">
pub(crate) fn uri_key(uri: &str) -> String {
    let Ok(url) = Url::parse(uri) else {
        return uri.to_string();
    };
    match url.to_file_path() {
        Ok(path) => {
            let text = path.to_string_lossy().replace('\\', "/");
            if cfg!(windows) {
                // Windows' filesystem is case-insensitive, so two spellings
                // that differ only in case are one file.
                return text.to_lowercase();
            }
            // Elsewhere the path is case-SENSITIVE and must not be flattened
            // — but a drive letter still gets normalised, so this rule can be
            // asserted on any machine rather than only on the one where it
            // matters. `/C:/x` and `/c%3A/x` are the same file wherever the
            // URI came from.
            drive_lowercased(&text)
        }
        // Not a file URI at all: keep it whole rather than inventing a key.
        Err(()) => url.to_string(),
    }
}

</storycode:copy>
<a id="f-c936496a03c1-translate_edit_uris"></a>
### `translate_edit_uris`

A multi-file rename is one proposal. Translate every target and range before returning anything; an unmappable target refuses the rename instead of disappearing. Each code action is independent, so disable only an action whose complete edit cannot be mapped. Preserve provider data and command arguments because they are opaque resolve identities, not source locations. Normalize writable edits to authored identities and discard virtual version counters, which do not describe authored buffers. Exact duplicate replacements from repeated copies collapse; conflicting overlapping edits refuse the proposal.

Resource proposals need an ordered namespace, rather than the text-only path's
grouping by file. Project each text operation independently and retain its place
beside create, move and delete. Newly created or moved plain sources keep identity
coordinates; the separate resource planner validates actual text boundaries and
current ownership before application. A known generated fragment cannot become
a whole-file resource owner. Workspace-confined destination addresses are source
acquisition candidates, never publication permission. Discovery requests existing
unopened sources before returning the refreshed provider edit, and excludes paths
that the proposal itself creates. Resource options and annotations stay available
for complete review or explicit refusal by the guarded resource planner.

Translate every `{start: {line, character}, end: …}` range in a child
result (hover ranges, completion text edits) with one position map — used
for results that carry ranges without URIs, all belonging to the request's
own virtual file. Untranslatable ranges are removed rather than left in
virtual coordinates.
Rewrite a workspace edit so it names documents rather than virtual files.
An edit that came back pointing into the staging directory would, if
applied, write to a file that exists only for the language server's
benefit — the user's change would land nowhere and look like it worked.
Every `uri` is remapped to the document that produced that virtual file,
and its ranges to that document's coordinates.

<storycode:copy id="f-c936496a03c1-translate_edit_uris">
/// Resource operations retain provider order and are reviewed by the resource
/// publisher. Only whole identity-mapped sources may change address; generated
/// fragments never acquire whole-file ownership from a resource operation.
pub(crate) fn translate_provider_edits(
    value: serde_json::Value,
    index: &HashMap<String, (Url, PositionMap)>,
    root: Option<&Url>,
) -> std::result::Result<serde_json::Value, String> {
    use serde_json::{Value, json};
    fn workspace(
        value: Value,
        index: &HashMap<String, (Url, PositionMap)>,
        root: Option<&Url>,
    ) -> std::result::Result<Value, String> {
        let Some(rows) = value.get("documentChanges").and_then(Value::as_array) else {
            return translate_edit_uris(value, index);
        };
        if !rows.iter().any(|row| row.get("kind").is_some()) {
            return translate_edit_uris(value, index);
        }
        if value.get("changes").is_some() || rows.len() > 10_000 {
            return Err(
                "Review one bounded ordered resource proposal; no changes were applied.".into(),
            );
        }
        let root = root
            .and_then(|root| root.to_file_path().ok())
            .ok_or("Resource proposals require an explicit workspace root.")?;
        let address = |raw: &str,
                       maps: &HashMap<String, (Url, PositionMap)>|
         -> std::result::Result<Url, String> {
            let mut uri = Url::parse(raw).map_err(|_| "Invalid resource URI")?;
            if uri.query().is_some() || uri.fragment().is_some() {
                return Err("Resource paths cannot carry queries or fragments.".into());
            }
            if let Some((source, map)) = maps.get(&uri_key(raw)) {
                if !map.is_identity() {
                    return Err("A resource operation cannot rename, create over or delete a generated source fragment. Change its authored construction.".into());
                }
                if source.scheme() == "hick" {
                    let mut source = source.clone();
                    source.set_query(None);
                    source.set_fragment(None);
                    return Ok(source);
                }
                // The workspace wire converts authored hick URIs to file URIs
                // before the language engine. Identity sources remain authored;
                // their physical path must still be confined to this root.
                uri = source.clone();
            }
            let path = uri
                .to_file_path()
                .map_err(|_| "Resource targets must be workspace files")?;
            let relative = path
                .strip_prefix(&root)
                .map_err(|_| "Resource target is outside the workspace")?;
            if relative.as_os_str().is_empty()
                || relative
                    .components()
                    .any(|part| !matches!(part, std::path::Component::Normal(_)))
            {
                return Err("Resource targets must be exact workspace-relative files.".into());
            }
            let mut source = Url::parse("hick:///").expect("literal source URI");
            {
                let mut segments = source
                    .path_segments_mut()
                    .map_err(|_| "Invalid source URI base")?;
                segments.clear();
                for part in relative.components() {
                    segments.push(
                        part.as_os_str()
                            .to_str()
                            .ok_or("Resource path is not exact Unicode source text")?,
                    );
                }
            }
            Ok(source)
        };
        let mut maps = index.clone();
        let mut retired = std::collections::HashSet::new();
        let mut output = Vec::new();
        for row in rows {
            if let Some(kind) = row.get("kind") {
                let kind = kind.as_str().ok_or("Invalid resource operation kind")?;
                let mut projected = row.clone();
                match kind {
                    "create" => {
                        let raw = row
                            .get("uri")
                            .and_then(Value::as_str)
                            .ok_or("Missing create URI")?;
                        let source = address(raw, &maps)?;
                        projected["uri"] = json!(source);
                        maps.insert(uri_key(raw), (source, PositionMap::identity(u32::MAX)));
                        retired.remove(&uri_key(raw));
                    }
                    "rename" => {
                        let old = row
                            .get("oldUri")
                            .and_then(Value::as_str)
                            .ok_or("Missing old resource URI")?;
                        let new = row
                            .get("newUri")
                            .and_then(Value::as_str)
                            .ok_or("Missing new resource URI")?;
                        projected["oldUri"] = json!(address(old, &maps)?);
                        let source = address(new, &maps)?;
                        projected["newUri"] = json!(source);
                        maps.remove(&uri_key(old));
                        retired.insert(uri_key(old));
                        maps.insert(uri_key(new), (source, PositionMap::identity(u32::MAX)));
                        retired.remove(&uri_key(new));
                    }
                    "delete" => {
                        let raw = row
                            .get("uri")
                            .and_then(Value::as_str)
                            .ok_or("Missing delete URI")?;
                        projected["uri"] = json!(address(raw, &maps)?);
                        maps.remove(&uri_key(raw));
                        retired.insert(uri_key(raw));
                    }
                    _ => {
                        return Err(
                            "Unsupported resource operation; no changes were applied.".into()
                        );
                    }
                }
                output.push(projected);
            } else {
                let raw = row
                    .pointer("/textDocument/uri")
                    .and_then(Value::as_str)
                    .ok_or("Missing text resource URI")?;
                if retired.contains(&uri_key(raw)) {
                    return Err(
                        "Text edits address a retired source path; no changes were applied.".into(),
                    );
                }
                let projected = translate_edit_uris(json!({"documentChanges":[row]}), &maps)?;
                output.extend(
                    projected["documentChanges"]
                        .as_array()
                        .ok_or("Invalid projected resource text edits")?
                        .clone(),
                );
            }
        }
        let mut answer = json!({"documentChanges":output});
        if let Some(annotations) = value.get("changeAnnotations") {
            answer["changeAnnotations"] = annotations.clone();
        }
        Ok(answer)
    }
    if let Value::Array(actions) = value {
        return Ok(Value::Array(
            actions
                .into_iter()
                .map(|mut action| {
                    if let Some(edit) = action.get("edit").cloned() {
                        match workspace(edit, index, root) {
                            Ok(edit) => action["edit"] = edit,
                            Err(reason) => {
                                if let Some(object) = action.as_object_mut() {
                                    object.remove("edit");
                                    object.remove("command");
                                    object.insert("disabled".into(), json!({"reason":reason}));
                                }
                            }
                        }
                    }
                    action
                })
                .collect(),
        ));
    }
    workspace(value, index, root)
}

/// Translate a complete proposed edit, never a filtered subset of one.
/// Opaque provider data and command arguments stay byte-for-byte unchanged.
pub(crate) fn translate_edit_uris(
    value: serde_json::Value,
    index: &HashMap<String, (Url, PositionMap)>,
) -> std::result::Result<serde_json::Value, String> {
    use serde_json::{Value, json};
    fn workspace(
        value: Value,
        index: &HashMap<String, (Url, PositionMap)>,
    ) -> std::result::Result<Value, String> {
        if value.is_null() {
            return Ok(value);
        }
        let object = value
            .as_object()
            .ok_or("Language provider returned a malformed workspace edit")?;
        let mut targets: Vec<(String, Vec<Value>)> = vec![];
        if let Some(changes) = object.get("changes") {
            let changes = changes
                .as_object()
                .ok_or("Malformed workspace edit changes")?;
            for (uri, edits) in changes {
                targets.push((
                    uri.clone(),
                    edits
                        .as_array()
                        .ok_or("Malformed source edit list")?
                        .clone(),
                ));
            }
        }
        if let Some(changes) = object.get("documentChanges") {
            if !targets.is_empty() {
                return Err(
                    "Provider returned both changes and documentChanges; no edits were applied"
                        .into(),
                );
            }
            for change in changes.as_array().ok_or("Malformed documentChanges")? {
                if change.get("kind").is_some() {
                    return Err("This source preview cannot yet perform resource create, rename or delete operations; no edits were applied".into());
                }
                let uri = change
                    .pointer("/textDocument/uri")
                    .and_then(Value::as_str)
                    .ok_or("Missing source edit URI")?;
                let edits = change
                    .get("edits")
                    .and_then(Value::as_array)
                    .ok_or("Missing source edit list")?;
                targets.push((uri.into(), edits.clone()));
            }
        }
        let mut grouped = std::collections::BTreeMap::<String, Vec<Value>>::new();
        for (virtual_uri, edits) in targets {
            let (primary, map) = index.get(&uri_key(&virtual_uri)).ok_or_else(|| format!("Cannot map all edit targets: {virtual_uri}. Open the affected source and retry; no edits were applied"))?;
            for mut edit in edits {
                let raw = edit
                    .get("range")
                    .ok_or("Missing source edit range")?
                    .clone();
                let range: Range =
                    serde_json::from_value(raw).map_err(|_| "Invalid UTF-16 source edit range")?;
                let text = edit
                    .get("newText")
                    .and_then(Value::as_str)
                    .ok_or("Missing replacement text")?
                    .to_owned();
                let (document, range) = map.source_edit_range(range).ok_or("An edit crosses source fragments or has no exact source origin; no edits were applied")?;
                let mut uri = match document {
                    Some(path) => crate::project::source_document_uri(primary,&path)
                        .map_err(|_| "Invalid source edit identity")?,
                    None => primary.clone(),
                };
                uri.set_query(primary.query());
                let indent = if map.is_identity() || map.is_project() {
                    0
                } else {
                    map.mappings
                        .iter()
                        .find(|m| m.source_line == range.start.line)
                        .map(|m| m.column_offset.max(0) as usize)
                        .unwrap_or(0)
                };
                edit["range"] = serde_json::to_value(range).map_err(|_| "Invalid mapped edit")?;
                edit["newText"] = Value::String(reindent(&text, indent, range.end.character == 0));
                let destination = grouped.entry(uri.to_string()).or_default();
                // A copied fragment can appear repeatedly in the generated file.
                // The same authored replacement is applied exactly once.
                if !destination.contains(&edit) {
                    destination.push(edit);
                }
            }
        }
        let mut changes = vec![];
        for (uri, mut edits) in grouped {
            edits.sort_by_key(|edit| {
                let range: Range =
                    serde_json::from_value(edit["range"].clone()).expect("validated mapped range");
                (range.start, range.end)
            });
            for pair in edits.windows(2) {
                let a: Range = serde_json::from_value(pair[0]["range"].clone())
                    .expect("validated mapped range");
                let b: Range = serde_json::from_value(pair[1]["range"].clone())
                    .expect("validated mapped range");
                if b.start < a.end || b.start == a.start {
                    return Err(
                        "Proposed edits overlap after source projection; no edits were applied"
                            .into(),
                    );
                }
            }
            // A virtual-document version is not an authored-document version.
            changes.push(json!({"textDocument":{"uri":uri,"version":null},"edits":edits}));
        }
        let mut answer = json!({"documentChanges":changes});
        if let Some(annotations) = object.get("changeAnnotations") {
            answer["changeAnnotations"] = annotations.clone();
        }
        Ok(answer)
    }
    if let Value::Array(actions) = value {
        return Ok(Value::Array(
            actions
                .into_iter()
                .map(|mut action| {
                    if let Some(edit) = action.get("edit").cloned() {
                        match workspace(edit, index) {
                            Ok(edit) => action["edit"] = edit,
                            Err(reason) => {
                                if let Some(object) = action.as_object_mut() {
                                    object.remove("edit");
                                    object.remove("command");
                                    object.insert("disabled".into(), json!({"reason":reason}));
                                }
                            }
                        }
                    }
                    action
                })
                .collect(),
        ));
    }
    workspace(value, index)
}
</storycode:copy>
<a id="f-c936496a03c1-translate_bare_ranges"></a>
### `translate_bare_ranges`

An occurrence range in a project projection belongs in the asking editor
only when the full range maps to a byte-identical slice of that source.
Keep the provider's read or write kind when translating the coordinates.

<storycode:copy id="f-c936496a03c1-translate_bare_ranges">
fn contributor_highlights(
    primary: &Url,
    origin: &Url,
    map: &PositionMap,
    rows: Vec<serde_json::Value>,
) -> Vec<DocumentHighlight> {
    rows.into_iter().take(4000).filter_map(|row| {
        let mut highlight: DocumentHighlight = serde_json::from_value(row).ok()?;
        let (owner, range) = map.source_edit_range(highlight.range)?;
        let address = crate::project::source_document_uri(primary, &owner?).ok()?;
        if &address != origin || range.start == range.end {
            return None;
        }
        highlight.range = range;
        Some(highlight)
    }).collect()
}

/// Normalize both provider symbol shapes into a single authored-document
/// outline, keeping valid children even if their parent's selection is foreign.
fn mapped_provider_outline(value: serde_json::Value, virtual_uri: &Url, map: &PositionMap) -> Vec<DocumentSymbol> {
    fn map_range(map: &PositionMap, range: Range) -> Option<Range> {
        let (sl, sc) = map.to_source(range.start.line, range.start.character)?;
        let (el, ec) = map.to_source(range.end.line, range.end.character)?;
        let range = Range::new(Position::new(sl, sc), Position::new(el, ec));
        (range.start <= range.end).then_some(range)
    }
    fn map_symbol(mut symbol: DocumentSymbol, map: &PositionMap) -> Vec<DocumentSymbol> {
        let children = symbol.children.take().unwrap_or_default().into_iter()
            .flat_map(|child| map_symbol(child, map)).collect::<Vec<_>>();
        let Some(selection) = map_range(map, symbol.selection_range) else { return children; };
        symbol.selection_range = selection;
        symbol.range = map_range(map, symbol.range)
            .filter(|range| range.start <= selection.start && range.end >= selection.end)
            .unwrap_or(selection);
        symbol.children = (!children.is_empty()).then_some(children);
        vec![symbol]
    }
    let serde_json::Value::Array(entries) = value else { return Vec::new(); };
    let expected = uri_key(virtual_uri.as_str());
    entries.into_iter().flat_map(|entry| {
        if entry.get("location").is_some() {
            let Ok(symbol) = serde_json::from_value::<SymbolInformation>(entry) else { return Vec::new(); };
            if uri_key(symbol.location.uri.as_str()) != expected { return Vec::new(); }
            #[allow(deprecated)]
            let symbol = DocumentSymbol {
                name: symbol.name, detail: symbol.container_name, kind: symbol.kind,
                tags: symbol.tags, deprecated: symbol.deprecated, range: symbol.location.range,
                selection_range: symbol.location.range, children: None,
            };
            map_symbol(symbol, map)
        } else {
            serde_json::from_value::<DocumentSymbol>(entry).map(|symbol| map_symbol(symbol, map)).unwrap_or_default()
        }
    }).collect()
}

pub(crate) fn translate_bare_ranges(
    value: serde_json::Value,
    map: &PositionMap,
) -> serde_json::Value {
    use serde_json::Value;

    fn is_range(v: &Value) -> bool {
        v.pointer("/start/line").is_some()
            && v.pointer("/start/character").is_some()
            && v.pointer("/end/line").is_some()
            && v.pointer("/end/character").is_some()
    }

    fn is_position(v: &Value) -> bool {
        v.pointer("/line").is_some() && v.pointer("/character").is_some()
    }

    fn translate_position(v: &Value, map: &PositionMap) -> Option<Value> {
        let line = v.pointer("/line")?.as_u64()? as u32;
        let character = v.pointer("/character")?.as_u64()? as u32;
        let (line, character) = map.to_source(line, character)?;
        Some(serde_json::json!({ "line": line, "character": character }))
    }

    fn translate(v: &Value, map: &PositionMap) -> Option<Value> {
        let sl = v.pointer("/start/line")?.as_u64()? as u32;
        let sc = v.pointer("/start/character")?.as_u64()? as u32;
        let el = v.pointer("/end/line")?.as_u64()? as u32;
        let ec = v.pointer("/end/character")?.as_u64()? as u32;
        let (sl, sc) = map.to_source(sl, sc)?;
        let (el, ec) = map.to_source(el, ec)?;
        Some(serde_json::json!({
            "start": { "line": sl, "character": sc },
            "end": { "line": el, "character": ec },
        }))
    }

    fn walk(value: &mut Value, map: &PositionMap) {
        match value {
            Value::Array(items) => {
                for item in items {
                    walk(item, map);
                }
            }
            Value::Object(obj) => {
                let keys: Vec<String> = obj.keys().cloned().collect();
                for key in keys {
                    let child = obj.get(&key).cloned().unwrap_or(Value::Null);
                    if is_range(&child) {
                        match translate(&child, map) {
                            Some(t) => {
                                obj.insert(key, t);
                            }
                            None => {
                                obj.remove(&key);
                            }
                        }
                    } else if key == "position" && is_position(&child) {
                        // A BARE position, which only inlay hints use. It is
                        // not range-shaped, so the walker above steps over it
                        // — and an untranslated one places the hint at the
                        // virtual file's line number, which is somewhere near
                        // the top of the document rather than beside the code
                        // it describes.
                        match translate_position(&child, map) {
                            Some(t) => {
                                obj.insert(key, t);
                            }
                            None => {
                                obj.remove(&key);
                            }
                        }
                    } else if let Some(v) = obj.get_mut(&key) {
                        walk(v, map);
                    }
                }
            }
            _ => {}
        }
    }

    let mut value = value;
    walk(&mut value, map);
    value
}

</storycode:copy>
<a id="f-c936496a03c1-MANIFESTS"></a>
### `MANIFESTS`

Files that tell a language server "this is a project of mine".
Only manifests, and only these: they are small, they are read rather than
executed, and each one is what its ecosystem's server looks for before it
will answer anything semantic. Ordinary source dependencies are projected
only when explicitly imported by supported generated language code.

<storycode:copy id="f-c936496a03c1-MANIFESTS">
/// Files that tell a language server "this is a project of mine".
///
/// Only manifests, and only these: they are small, they are read rather than
/// executed, and each one is what its ecosystem's server looks for before it
/// will answer anything semantic. Ordinary source dependencies use the
/// separate literal-import projection.
const MANIFESTS: &[&str] = &[
    "Cargo.toml",
    "Cargo.lock",
    "rust-toolchain.toml",
    "package.json",
    "tsconfig.json",
    "jsconfig.json",
    "go.mod",
    "go.sum",
    "pyproject.toml",
    "setup.cfg",
    "requirements.txt",
    "composer.json",
    "Gemfile",
];

</storycode:copy>
### Stage the saved modules explicitly imported by a woven file

A child analyzes an isolated output tree. Give it bounded copies of the
workspace's literal relative modules before opening the generated text.
Generated outputs keep their own paths and provenance. Saved aliases are
kept outside the editable file index. A changed re-export can invalidate a
location in a leaf whose bytes are unchanged. Before revealing any saved
alias, check the complete bounded import projection against its staged
and saved bytes, held editor snapshots, and originating editor revision.
Keep missing candidates in the same projection so a newly saved module
or a higher-priority candidate can be found without changing the caller.
If a file appears, disappears, or changes bytes, rebuild the relevant
children in this document's private root. A provider may still have a
cached offset even after a virtual document closes and reopens. Finish
staging before startup and publish the replacement after initialization,
with no dispatcher lock held during either process transition. Retry a
failed startup on a later location read.

A provider that needs a project to bind symbols can supply a minimal project
for loose blocks. Stage it beside the extracted files. Explicit manifests and
evaluated projects take precedence. Source membership and authored manifest
bytes determine when to reload the provider. Ordinary source edits reuse the
same project and replace its open buffers.

<storycode:copy id="typescript-saved-import-projection">
#[derive(Clone, PartialEq, Eq)]
struct StagedImport {
    uri: Url,
    hash: String,
}

#[derive(Clone, Default, PartialEq, Eq)]
struct AnalysisProjectPlan {
    files: std::collections::BTreeMap<String, Option<String>>,
    fallback: Option<(&'static str, String)>,
    evaluated: bool,
}

fn plan_analysis_project(
    project: &hick_plugins::lsp_discovery::StandaloneProject,
    files: &[(&str, &str)],
    evaluated: bool,
) -> AnalysisProjectPlan {
    let mut plan = AnalysisProjectPlan { evaluated, ..Default::default() };
    let mut authored_manifest = false;
    let mut sources = Vec::new();
    for &(name, text) in files {
        let Some(extension) = std::path::Path::new(name).extension().and_then(|extension| extension.to_str()) else {
            continue;
        };
        if extension.eq_ignore_ascii_case(project.extension) {
            authored_manifest = true;
            plan.files.insert(name.into(), Some(diagnostic_source_digest(text)));
        } else if project.source_extensions.iter().any(|source| extension.eq_ignore_ascii_case(source))
            && plan.files.insert(name.into(), None).is_none()
        {
            sources.push(name);
        }
    }
    if !sources.is_empty() && !authored_manifest && !evaluated {
        plan.fallback = Some((project.file_name, (project.render)(&sources)));
    }
    plan
}

#[cfg(test)]
#[test]
fn standalone_analysis_project_yields_to_authored_and_evaluated_projects() {
    let project = hick_plugins::lsp_discovery::STANDALONE_PROJECTS.iter()
        .find(|project| project.language == "vb").unwrap();
    let first = plan_analysis_project(project, &[("Main.vb", "first")], false);
    assert_eq!(first.fallback.as_ref().map(|(name, _)| *name), Some(project.file_name));
    let edited = plan_analysis_project(project, &[("Main.vb", "edited")], false);
    assert!(first == edited, "text edits reuse the same analysis project");
    let renamed = plan_analysis_project(project, &[("Renamed.vb", "edited")], false);
    assert!(first != renamed, "membership changes reload the provider");

    let explicit = |manifest| plan_analysis_project(project, &[
        ("Main.vb", "first"),
        ("App.vbproj", manifest),
    ], false);
    assert_eq!(explicit("first manifest").fallback, None);
    assert!(explicit("first manifest") != explicit("changed manifest"));
    assert_eq!(plan_analysis_project(project, &[("Main.vb", "first")], true).fallback, None);
}

#[cfg(test)]
#[test]
fn standalone_fsharp_compiles_in_document_order_and_leaves_scripts_out() {
    let project = hick_plugins::lsp_discovery::STANDALONE_PROJECTS.iter()
        .find(|project| project.language == "fsharp").unwrap();
    let scripts = [("Test.fsx", "")];
    assert!(plan_analysis_project(project, &scripts, false).fallback.is_none());

    let sources = [
        ("ZLibrary.fsi", ""),
        ("ZLibrary.fs", ""),
        ("A&(draft);$(Name).fs", ""),
        ("Test.fsx", ""),
    ];
    let plan = plan_analysis_project(project, &sources, false);
    let manifest = &plan.fallback.as_ref().unwrap().1;
    let signature = manifest.find("ZLibrary.fsi").unwrap();
    let first = manifest.find("ZLibrary.fs\"").unwrap();
    let second = manifest.find("A&amp;%28draft%29%3B%24%28Name%29.fs").unwrap();
    assert!(signature < first && first < second);
    assert!(!manifest.contains("Test.fsx"));
    let reordered = plan_analysis_project(project, &[sources[0], sources[2], sources[1], sources[3]], false);
    assert!(reordered != plan, "changing block order changes the compile order");
}

#[derive(Clone, Default)]
struct StagedImportProjection {
    analysis_projects: HashMap<&'static str, AnalysisProjectPlan>,
    workspace: Option<std::path::PathBuf>,
    files: HashMap<String, StagedImport>,
    missing: std::collections::HashSet<String>,
    retry: std::collections::HashSet<&'static str>,
}
const STAGED_IMPORT_LIMIT: usize = 512 * 1024;

fn import_relative_path(origin: &str, specifier: &str) -> Option<String> {
    if origin.starts_with('/') || origin.contains('\\') || origin.split('/').any(|part| part == "..") {
        return None;
    }
    let mut parts = origin.split('/').filter(|part| !part.is_empty() && *part != ".").collect::<Vec<_>>();
    parts.pop()?;
    for part in specifier.split('/') {
        match part {
            "." => {}
            ".." => { parts.pop()?; }
            "" => return None,
            name => parts.push(name),
        }
    }
    (!parts.is_empty() && parts.iter().all(|part| !part.is_empty() && !part.starts_with('.')
        && *part != "node_modules" && !part.contains(['\\', ':', '?', '#']) && !part.chars().any(char::is_control)))
        .then(|| parts.join("/"))
}

fn read_staged_import(workspace: &std::path::Path, relative: &str) -> Option<String> {
    use std::io::Read;
    fn same_file(before: &std::fs::Metadata, after: &std::fs::Metadata) -> bool {
        #[cfg(unix)]
        {
            use std::os::unix::fs::MetadataExt;
            before.dev() == after.dev() && before.ino() == after.ino()
        }
        #[cfg(not(unix))]
        {
            before.created().ok() == after.created().ok()
        }
    }
    let path = workspace.join(relative);
    if std::fs::canonicalize(&path).ok()? != path { return None; }
    let before = std::fs::symlink_metadata(&path).ok()?;
    if !before.is_file() || before.len() > STAGED_IMPORT_LIMIT as u64 { return None; }
    let file = std::fs::File::open(&path).ok()?;
    let opened = file.metadata().ok()?;
    if !opened.is_file() || !same_file(&before, &opened) { return None; }
    let mut raw = Vec::new();
    file.take(STAGED_IMPORT_LIMIT as u64 + 1).read_to_end(&mut raw).ok()?;
    let after = std::fs::symlink_metadata(&path).ok()?;
    if raw.len() > STAGED_IMPORT_LIMIT || !after.is_file() || !same_file(&after, &opened) || after.len() != before.len()
        || after.modified().ok()? != before.modified().ok()? || std::fs::canonicalize(&path).ok()? != path
    { return None; }
    String::from_utf8(raw).ok()
}

fn staged_projection_matches(stage: &std::path::Path, projection: &StagedImportProjection) -> bool {
    let Some(workspace) = &projection.workspace else { return true; };
    projection.files.iter().all(|(name, target)| {
        let matches = |root: &std::path::Path| read_staged_import(root, name)
            .is_some_and(|text| diagnostic_source_digest(&text) == target.hash);
        matches(workspace) && matches(stage)
    }) && projection.missing.iter().all(|name| read_staged_import(workspace, name).is_none())
}

fn collect_staged_imports<'a>(
    workspace: &std::path::Path,
    outputs: impl Iterator<Item = (&'a str, Option<&'a str>, &'a str)>,
    missing: &mut std::collections::HashSet<String>,
) -> HashMap<String, (StagedImport, String)> {
    let outputs: Vec<_> = outputs.collect();
    let generated: std::collections::HashSet<_> = outputs.iter().map(|(path, _, _)|
        path.split(['/', '\\']).filter(|part| !part.is_empty() && *part != ".")
            .collect::<Vec<_>>().join("/").to_lowercase()).collect();
    let mut pending = std::collections::VecDeque::new();
    let enqueue = |queue: &mut std::collections::VecDeque<String>, path: &str, language: &str, source: &str| {
        if source.len() > STAGED_IMPORT_LIMIT || queue.len() >= 128 { return; }
        queue.extend(hick_plugins::relative_ecmascript_imports(language, source).into_iter()
            .filter_map(|literal| import_relative_path(path, &literal)).take(128 - queue.len()));
    };
    for (path, language, text) in outputs {
        if let Some(language) = language { enqueue(&mut pending, path, language, text); }
    }
    let mut seen = std::collections::HashSet::new();
    let mut result = HashMap::new();
    let mut bytes = 0;
    while let Some(reference) = pending.pop_front() {
        if seen.len() >= 128 || result.len() >= 64 || bytes >= 2 * 1024 * 1024 { break; }
        if !seen.insert(reference.clone()) { continue; }
        let path = std::path::Path::new(&reference);
        let mut candidates = Vec::new();
        match path.extension().and_then(|ext| ext.to_str()) {
            Some("ts" | "tsx" | "mts" | "cts" | "js" | "jsx" | "mjs" | "cjs") => {
                let replacements: &[&str] = match path.extension().and_then(|ext| ext.to_str()) {
                    Some("js") => &["ts", "tsx"],
                    Some("mjs") => &["mts"],
                    Some("cjs") => &["cts"],
                    Some("jsx") => &["tsx"],
                    _ => &[],
                };
                candidates.extend(replacements.iter().map(|ext| path.with_extension(ext).to_string_lossy().into_owned()));
                candidates.push(reference);
            }
            None => candidates.extend([".ts", ".tsx", ".js", ".jsx", "/index.ts", "/index.tsx", "/index.js"]
                .map(|suffix| format!("{reference}{suffix}"))),
            _ => continue,
        }
        for name in candidates {
            if generated.contains(&name.to_lowercase()) || result.contains_key(&name) { break; }
            let Some(text) = read_staged_import(workspace, &name) else {
                missing.insert(name);
                continue;
            };
            if bytes + text.len() > 2 * 1024 * 1024 { break; }
            let Ok(uri) = Url::from_file_path(workspace.join(&name)) else { break };
            let language = if name.ends_with(".tsx") { "typescriptreact" }
                else if name.ends_with(".js") || name.ends_with(".mjs") || name.ends_with(".cjs") { "javascript" }
                else { "typescript" };
            enqueue(&mut pending, &name, language, &text);
            bytes += text.len();
            missing.remove(&name);
            result.insert(name, (StagedImport { uri, hash: diagnostic_source_digest(&text) }, text));
            break;
        }
    }
    result
}

#[cfg(test)]
mod staged_import_projection_tests {
    use super::*;

    #[test]
    fn literal_relative_imports_use_only_saved_workspace_modules() {
        let temp = tempfile::tempdir().unwrap();
        let workspace = temp.path().canonicalize().unwrap();
        std::fs::create_dir(workspace.join("src")).unwrap();
        std::fs::write(workspace.join("src/real.ts"), "export { symbol } from './leaf.js';").unwrap();
        std::fs::write(workspace.join("src/leaf.ts"), "export const symbol = 1;").unwrap();
        std::fs::write(workspace.join("fake.ts"), "secret which must not be read").unwrap();
        std::fs::write(workspace.join("shadow.ts"), "saved, but owned by generated content").unwrap();
        let origin = r#"
            // import './fake';
            const sample = "import './fake'";
            import { symbol } from './src/real';
            export * from './shadow';
            export * from '../outside';
        "#;
        let projected = collect_staged_imports(&workspace,
            [("main.ts", Some("typescript"), origin), ("./shadow.ts", Some("typescript"), "")].into_iter(),
            &mut Default::default());
        assert_eq!(projected.len(), 2);
        assert_eq!(projected["src/leaf.ts"].1, "export const symbol = 1;");
        assert_eq!(projected["src/real.ts"].0.uri, Url::from_file_path(workspace.join("src/real.ts")).unwrap());
        std::fs::remove_file(workspace.join("src/leaf.ts")).unwrap();
        assert!(read_staged_import(&workspace, "src/leaf.ts").is_none());
    }

    #[test]
    fn changing_an_intermediate_reexport_retires_the_unchanged_leaf() {
        let workspace = tempfile::tempdir().unwrap();
        let stage = tempfile::tempdir().unwrap();
        let workspace = workspace.path().canonicalize().unwrap();
        let stage = stage.path().canonicalize().unwrap();
        let barrel = "export { symbol } from './leaf';";
        let leaf = "export const symbol = 1;";
        for root in [&workspace, &stage] {
            std::fs::write(root.join("barrel.ts"), barrel).unwrap();
            std::fs::write(root.join("leaf.ts"), leaf).unwrap();
        }
        let mut projection = StagedImportProjection { workspace: Some(workspace.clone()), ..Default::default() };
        projection.files = collect_staged_imports(&workspace, [
            ("main.ts", Some("typescript"), "import { symbol } from './barrel'; symbol;"),
        ].into_iter(), &mut projection.missing).into_iter().map(|(name, (target, _))| (name, target)).collect();
        assert!(staged_projection_matches(&stage, &projection));

        std::fs::write(workspace.join("barrel.ts"), "export { symbol } from './elsewhere';").unwrap();
        assert_eq!(read_staged_import(&workspace, "leaf.ts").as_deref(), Some(leaf));
        assert_eq!(read_staged_import(&stage, "leaf.ts").as_deref(), Some(leaf));
        assert!(!staged_projection_matches(&stage, &projection));

        std::fs::write(workspace.join("barrel.ts"), barrel).unwrap();
        assert!(staged_projection_matches(&stage, &projection));
        std::fs::remove_file(stage.join("barrel.ts")).unwrap();
        assert!(!staged_projection_matches(&stage, &projection));
    }

    #[test]
    fn a_new_saved_candidate_invalidates_an_unresolved_projection() {
        let workspace = tempfile::tempdir().unwrap();
        let stage = tempfile::tempdir().unwrap();
        let workspace = workspace.path().canonicalize().unwrap();
        let mut projection = StagedImportProjection { workspace: Some(workspace.clone()), ..Default::default() };
        let files = collect_staged_imports(&workspace, [
            ("main.ts", Some("typescript"), "import { symbol } from './barrel'; symbol;"),
        ].into_iter(), &mut projection.missing);
        assert!(files.is_empty());
        assert!(projection.missing.contains("barrel.ts"));
        assert!(staged_projection_matches(stage.path(), &projection));
        std::fs::write(workspace.join("barrel.ts"), "export const symbol = 2;").unwrap();
        assert!(!staged_projection_matches(stage.path(), &projection));
    }

    #[tokio::test]
    async fn saved_import_refresh_cannot_reopen_a_superseded_document_revision() {
        let workspace = tempfile::tempdir().unwrap();
        let uri = Url::from_file_path(workspace.path().join("notes.txt")).unwrap();
        let source = "The bytes match across both editor lifetimes.\n";
        let (service, _) = tower_lsp::LspService::new(HickBackend::new);
        let backend = service.inner();
        backend.process_document(&uri, source).await;
        let before = backend.documents.read().await[&uri].source_revision;
        backend.did_close(DidCloseTextDocumentParams {
            text_document: TextDocumentIdentifier { uri: uri.clone() },
        }).await;
        backend.process_document(&uri, source).await;
        let reopened = backend.documents.read().await[&uri].source_revision;
        assert_ne!(before, reopened);
        assert!(backend.prepare_document_local(&uri, source, DocumentPreparation::SavedImports { revision: before, repair: true })
            .await.is_none());
        assert!(backend.location_revision_current(&uri, reopened).await);
    }

    #[cfg(unix)]
    #[test]
    fn stage_refuses_symlinks_and_outside_workspace_paths() {
        let home = tempfile::tempdir().unwrap();
        let root = home.path().canonicalize().unwrap().join("workspace");
        std::fs::create_dir(&root).unwrap();
        let outside = home.path().join("outside.ts");
        std::fs::write(&outside, "export const outside = 2;").unwrap();
        std::os::unix::fs::symlink(&outside, root.join("alias.ts")).unwrap();
        let result = collect_staged_imports(&root, [
            ("main.ts", Some("typescript"), "import './alias'; import '../outside';"),
        ].into_iter(), &mut Default::default());
        assert!(result.is_empty());
        assert!(import_relative_path("../../invalid.ts", "./other").is_none());
        assert!(import_relative_path("/absolute.ts", "./other").is_none());
    }
}
</storycode:copy>

<a id="f-c936496a03c1-copy_manifests"></a>
### `copy_manifests`

Copy the document's project manifests next to its virtual files.
Best-effort throughout: a manifest that cannot be read leaves the server
exactly as badly off as it was before, which is the pre-existing
behaviour rather than a new failure.

<storycode:copy id="f-c936496a03c1-copy_manifests">
/// Copy the document's project manifests next to its virtual files.
///
/// Best-effort throughout: a manifest that cannot be read leaves the server
/// exactly as badly off as it was before, which is the pre-existing
/// behaviour rather than a new failure.
fn copy_manifests(staging: &StagingArea, hick_uri: &Url) {
    let Ok(document_path) = hick_uri.to_file_path() else {
        return;
    };
    let Some(project) = document_path.parent() else {
        return;
    };
    for name in MANIFESTS {
        let source = project.join(name);
        if source.is_file() {
            let _ = staging.copy_into(hick_uri, &source, name);
        }
    }
}

</storycode:copy>
<a id="f-c936496a03c1-child_request_error"></a>
### `child_request_error`

<storycode:copy id="f-c936496a03c1-child_request_error">
fn child_request_error(error: crate::child_lsp::ChildLspError) -> tower_lsp::jsonrpc::Error {
    use tower_lsp::jsonrpc::{Error, ErrorCode};
    let code = match &error {
        crate::child_lsp::ChildLspError::JsonRpc { code, .. } => ErrorCode::ServerError(*code),
        _ => ErrorCode::InternalError,
    };
    Error {
        code,
        message: error.to_string().into(),
        data: None,
    }
}

</storycode:copy>
<a id="f-c936496a03c1-handle_child_diagnostics"></a>
### `handle_child_diagnostics`

Reject explicit obsolete child versions before replacing a contribution. A matching bridge-owned child counter allows source evidence: hash directly authored text or borrow the exact compiler contributor bytes. The outer publication deliberately has no fabricated editor version, because different windows have different counters. Unversioned messages stay readable with null source evidence and do not become code-action diagnostic authority. Each diagnostic retains its own hash when contributions merge, so a newer report cannot relabel older reports as current. Preserve the provider rule ID and HTTP or HTTPS documentation link as display metadata, independently of version evidence. Related locations use the same source ranges as primary diagnostics. A location in the private analysis tree needs an installed mapping for the same provider root before it can be shown.

Use the installed virtual file as the contribution key. A uniquely
matching normalized spelling from the provider can reach that key, so
a drive-letter or encoding change does not strand diagnostics. An
ambiguous alias cannot replace either contribution.

Process a publishDiagnostics notification from a child LSP.
Instead of publishing each child's diagnostics independently (which would
cause later children to overwrite earlier ones), we accumulate diagnostics
per virtual file and publish the merged set for the whole .md document.

<storycode:copy id="f-c936496a03c1-handle_child_diagnostics">
/// Process a publishDiagnostics notification from a child LSP.
///
/// Instead of publishing each child's diagnostics independently (which would
/// cause later children to overwrite earlier ones), we accumulate diagnostics
/// per virtual file and publish the merged set for the whole .md document.
async fn handle_child_diagnostics(
    client: &Client,
    vfile_index: &Arc<RwLock<HashMap<Url, VFileMapping>>>,
    accumulated: &ChildDiagnosticsStore,
    notif: &ChildNotification,
) -> std::result::Result<(), Box<dyn std::error::Error + Send + Sync>> {
    let uri_str = notif
        .params
        .get("uri")
        .and_then(|u| u.as_str())
        .ok_or("missing uri in publishDiagnostics")?;
    let reported_uri = Url::parse(uri_str)?;

    let mut index = vfile_index.write().await;
    // A child can spell the same file URI differently. Keep the installed
    // URI as the report owner so replacement and close retire the same slot.
    let vf_uri = if index.contains_key(&reported_uri) {
        reported_uri.clone()
    } else {
        let key = uri_key(reported_uri.as_str());
        let mut aliases = index.keys().filter(|uri| uri_key(uri.as_str()) == key);
        match (aliases.next(), aliases.next()) {
            (Some(uri), None) => uri.clone(),
            _ => reported_uri,
        }
    };
    let mapping = match index.get_mut(&vf_uri) {
        Some(m) => m,
        None => {
            let diag_count = notif
                .params
                .get("diagnostics")
                .and_then(|d| d.as_array())
                .map(|a| a.len())
                .unwrap_or(0);
            tracing::debug!(
                %vf_uri,
                diag_count,
                language_id = %notif.language_id,
                "no vfile mapping for URI, dropping diagnostics"
            );
            return Ok(());
        }
    };

    let child_diagnostics = notif
        .params
        .get("diagnostics")
        .and_then(|d| d.as_array())
        .cloned()
        .unwrap_or_default();
    if mapping.language_id != notif.language_id {
        return Ok(());
    }
    let incoming_version = notif
        .params
        .get("version")
        .and_then(|value| value.as_i64())
        .and_then(|value| i32::try_from(value).ok());
    if incoming_version.is_some() && incoming_version != mapping.provider_version {
        return Ok(());
    }
    let current_revision =
        incoming_version.is_some() && incoming_version == mapping.provider_version;
    if !current_revision && mapping.provider_diagnostics_from_pull {
        return Ok(());
    }
    mapping.provider_diagnostics = if current_revision {
        child_diagnostics.clone()
    } else {
        Vec::new()
    };
    let translated = translate_child_diagnostics(&index[&vf_uri], &index, &child_diagnostics, current_revision);
    let updates = store_child_diagnostics(accumulated, &vf_uri, translated).await;
    drop(index);
    publish_child_diagnostics(client, updates).await;
    Ok(())
}

fn map_diagnostic_range(map: &PositionMap, range: Range) -> Option<(Option<String>, Range)> {
    if range.end < range.start {
        return None;
    }
    let (document, start_line, start_column) =
        map.source_document(range.start.line, range.start.character)?;
    let (end_document, end_line, end_column) =
        map.source_document(range.end.line, range.end.character)?;
    (document == end_document).then(|| (document, Range::new(
        Position::new(start_line, start_column),
        Position::new(end_line, end_column),
    )))
}

fn related_diagnostic_location(
    index: &HashMap<Url, VFileMapping>,
    producer: &VFileMapping,
    mut related: DiagnosticRelatedInformation,
) -> Option<DiagnosticRelatedInformation> {
    let location = &mut related.location;
    if location.range.end < location.range.start {
        return None;
    }
    let mapping = index.get(&location.uri).or_else(|| {
        let key = uri_key(location.uri.as_str());
        index.iter().find_map(|(uri, mapping)| (uri_key(uri.as_str()) == key).then_some(mapping))
    });
    if let Some(mapping) = mapping {
        if mapping.language_id != producer.language_id || mapping.root_uri != producer.root_uri {
            return None;
        }
        let (document, range) = map_diagnostic_range(&mapping.position_map, location.range)?;
        let mut uri = match document {
            Some(document) => crate::project::source_document_uri(&mapping.hick_uri, &document).ok()?,
            None => mapping.hick_uri.clone(),
        };
        uri.set_query(mapping.hick_uri.query());
        *location = Location::new(uri, range);
    } else {
        let path = location.uri.to_file_path().ok()?;
        if crate::staging::staged_output_path(&path).is_some() {
            return None;
        }
    }
    Some(related)
}

fn translate_child_diagnostics(
    mapping: &VFileMapping,
    index: &HashMap<Url, VFileMapping>,
    child_diagnostics: &[serde_json::Value],
    current_revision: bool,
) -> HashMap<Url, Vec<Diagnostic>> {
    let hick_uri = mapping.hick_uri.clone();
    let position_map = &mapping.position_map;

    let mut translated: HashMap<Url, Vec<Diagnostic>> = HashMap::new();
    let mut source_hashes: HashMap<Url, String> = HashMap::new();
    for diag_val in child_diagnostics {
        let range = match diag_val.get("range") {
            Some(r) => r,
            None => continue,
        };

        let Ok(range) = serde_json::from_value::<Range>(range.clone()) else {
            continue;
        };
        let Some((document, range)) = map_diagnostic_range(position_map, range) else {
            continue;
        };
        let mut target = document
            .as_deref()
            .and_then(|d| crate::project::source_document_uri(&hick_uri,d).ok())
            .unwrap_or_else(|| hick_uri.clone());
        target.set_query(hick_uri.query());
        let source_hash = if current_revision {
            if let Some(hash) = source_hashes.get(&target) {
                Some(hash.clone())
            } else {
                let hash = match document.as_deref() {
                    Some(path) => position_map
                        .project_source(path)
                        .map(|source| diagnostic_source_digest(source)),
                    None => Some(mapping.primary_source_hash.clone()),
                };
                if let Some(hash) = &hash {
                    source_hashes.insert(target.clone(), hash.clone());
                }
                hash
            }
        } else {
            None
        };

        let severity = diag_val
            .get("severity")
            .and_then(|s| s.as_u64())
            .and_then(|s| match s {
                1 => Some(DiagnosticSeverity::ERROR),
                2 => Some(DiagnosticSeverity::WARNING),
                3 => Some(DiagnosticSeverity::INFORMATION),
                4 => Some(DiagnosticSeverity::HINT),
                _ => None,
            });

        let message = diag_val
            .get("message")
            .and_then(|m| m.as_str())
            .unwrap_or("")
            .to_string();

        let source = diag_val
            .get("source")
            .and_then(|s| s.as_str())
            .map(|s| s.to_string());

        let code = diag_val.get("code")
            .and_then(|value| <NumberOrString as serde::Deserialize>::deserialize(value).ok());
        let code_description = code.as_ref().and_then(|_| diag_val.get("codeDescription"))
            .and_then(|value| <CodeDescription as serde::Deserialize>::deserialize(value).ok())
            .filter(|description| matches!(description.href.scheme(), "https" | "http"));

        let related_information = diag_val.get("relatedInformation")
            .and_then(|items| items.as_array())
            .map(|items| items.iter().filter_map(|item| {
                let related = <DiagnosticRelatedInformation as serde::Deserialize>::deserialize(item).ok()?;
                related_diagnostic_location(index, mapping, related)
            }).collect::<Vec<_>>())
            .filter(|items| !items.is_empty());

        let diagnostic = Diagnostic {
            range,
            related_information,
            severity,
            code,
            code_description,
            source,
            message,
            data: diag_val.get("data").cloned(),
            ..Default::default()
        };
        translated
            .entry(target)
            .or_default()
            .push(diagnostic_source_revision(
                diagnostic,
                source_hash.as_deref(),
            ));
    }

    translated
}

// Replace only this producer's contribution, including sources whose old
// reports disappeared. The version/instance check and this update share the
// installed mapping lock, while publication happens without that lock.
async fn store_child_diagnostics(
    accumulated: &ChildDiagnosticsStore,
    vf_uri: &Url,
    translated: HashMap<Url, Vec<Diagnostic>>,
) -> Vec<(Url, Vec<Diagnostic>)> {
    {
        let mut store = accumulated.write().await;
        let mut affected: std::collections::HashSet<Url> = translated.keys().cloned().collect();
        for (uri, per_file) in store.iter_mut() {
            if per_file.remove(vf_uri).is_some() {
                affected.insert(uri.clone());
            }
        }
        for (uri, diagnostics) in translated {
            store
                .entry(uri)
                .or_default()
                .insert(vf_uri.clone(), diagnostics);
        }
        affected
            .into_iter()
            .map(|uri| {
                let diagnostics = store[&uri].values().flatten().cloned().collect::<Vec<_>>();
                (uri, diagnostics)
            })
            .collect::<Vec<_>>()
    }
}

async fn publish_child_diagnostics(client: &Client, updates: Vec<(Url, Vec<Diagnostic>)>) {
    for (uri, diagnostics) in updates {
        client.publish_diagnostics(uri, diagnostics, None).await;
    }
}

</storycode:copy>

A pull report is tied to one synchronized authored file and its existing child
connection. Queue the newest observation for each path while an earlier request
finishes. Before asking and again before attaching, compare the opaque document
and mapping lifetimes. A report can establish current diagnostic context for
quick fixes even if that provider sends unversioned push messages. A complete
empty report can clear the file's own contribution.
Push and pull share one ordering gate through publication so an older push
cannot overtake a newly attached pull. Provider requests and source preparation
stay outside that gate.

<storycode:copy id="f-c936496a03c1-static-diagnostics">
mod static_diagnostics {
    use super::*;
    use crate::child_lsp::ChildLspHandle;
    use crate::source_identity::SourceRevision;
    use serde_json::{Value, json};
    use std::{collections::{BTreeMap, BTreeSet, VecDeque}, time::Duration};

    const MAX_PENDING: usize = 128;
    const MAX_ITEMS: usize = 2048;
    const MAX_BYTES: usize = 2 * 1024 * 1024;
    const MAX_SOURCE_BYTES: usize = 8 * 1024 * 1024;
    const REPLY_WAIT: Duration = Duration::from_secs(12);

    #[derive(Clone, Default)]
    pub(super) struct Queue {
        pending: Arc<std::sync::Mutex<Pending>>,
        pub(super) publication: Arc<Mutex<()>>,
    }
    #[derive(Default)]
    struct Pending {
        running: bool,
        jobs: VecDeque<Pull>,
    }

    pub(super) struct Target {
        pub uri: Url,
        pub language: String,
        pub root: String,
        pub mapping_revision: SourceRevision,
        pub version: i32,
        pub gate: Arc<Mutex<()>>,
    }

    pub(super) struct Pull {
        pub target: Target,
        pub handle: ChildLspHandle,
        pub identifier: Option<String>,
    }
    struct Worker {
        client: Client,
        documents: Arc<RwLock<HashMap<Url, DocEntry>>>,
        dispatcher: Arc<Mutex<Dispatcher>>,
        index: Arc<RwLock<HashMap<Url, VFileMapping>>>,
        diagnostics: ChildDiagnosticsStore,
        publication: Arc<Mutex<()>>,
    }

    pub(super) fn identifier(
        capabilities: Option<&Value>,
        language: &str,
        uri: &Url,
    ) -> Option<Option<String>> {
        let options = capabilities?.get("diagnosticProvider")?.as_object()?;
        if let Some(selector) = options.get("documentSelector").filter(|value| !value.is_null()) {
            let filters = selector.as_array()?;
            if filters.len() > 32 || !filters.iter().any(|filter| matches_filter(filter, language, uri)) {
                return None;
            }
        }
        match options.get("identifier") {
            None | Some(Value::Null) => Some(None),
            Some(value) => value.as_str().filter(|id| !id.is_empty() && id.len() <= 1024)
                .map(|id| Some(id.to_owned())),
        }
    }

    fn matches_filter(value: &Value, language: &str, uri: &Url) -> bool {
        let Some(filter) = value.as_object() else { return false; };
        if filter.is_empty() || filter.keys().any(|key| !matches!(key.as_str(), "language" | "scheme" | "pattern"))
            || filter.get("language").is_some_and(|value| value.as_str() != Some(language))
            || filter.get("scheme").is_some_and(|value| value.as_str() != Some(uri.scheme()))
        {
            return false;
        }
        let Some(pattern) = filter.get("pattern") else { return true; };
        let Some(pattern) = pattern.as_str().filter(|value| !value.is_empty() && value.len() <= 256)
            else { return false; };
        let Ok(path) = uri.to_file_path() else { return false; };
        // A common static filter is Roslyn's **/*.cs. Support an exact path or
        // a literal suffix on the final filename, and refuse other glob syntax.
        if let Some(suffix) = pattern.strip_prefix("**/*") {
            return suffix.starts_with('.')
                && suffix.len() > 1
                && suffix.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"._-".contains(&byte))
                && path.file_name().and_then(|name| name.to_str()).is_some_and(|name| name.ends_with(suffix));
        }
        !pattern.contains(['*', '?', '[', ']', '{', '}']) && path.to_str() == Some(pattern)
    }

    impl Queue {
        pub(super) fn schedule(&self, backend: &HickBackend, job: Pull) {
            let mut pending = self.pending.lock().unwrap();
            if let Some(slot) = pending.jobs.iter_mut().find(|old| old.target.uri == job.target.uri) {
                *slot = job;
            } else if pending.jobs.len() < MAX_PENDING {
                pending.jobs.push_back(job);
            } else {
                tracing::debug!(uri = %job.target.uri, "static diagnostic queue is full");
                return;
            }
            if pending.running {
                return;
            }
            pending.running = true;
            let worker = Worker {
                client: backend.client.clone(),
                documents: backend.documents.clone(),
                dispatcher: backend.dispatcher.clone(),
                index: backend.vfile_index.clone(),
                diagnostics: backend.child_diagnostics.clone(),
                publication: self.publication.clone(),
            };
            let queue = self.clone();
            tokio::spawn(async move {
                while let Some(job) = queue.take() {
                    worker.pull(job).await;
                }
            });
        }

        fn take(&self) -> Option<Pull> {
            let mut pending = self.pending.lock().unwrap();
            let next = pending.jobs.pop_front();
            if next.is_none() {
                pending.running = false;
            }
            next
        }
    }

    fn current_revision(
        job: &Target,
        entry: Option<&DocEntry>,
        mapping: Option<&VFileMapping>,
    ) -> Option<SourceRevision> {
        let (entry, mapping) = (entry?, mapping?);
        (!entry.preparing
            && Arc::ptr_eq(&entry.preparation, &job.gate)
            && entry.open_vfiles.as_slice() == std::slice::from_ref(&job.uri)
            && entry.vfile_version == job.version
            && mapping.source_revision == job.mapping_revision
            && mapping.provider_version == Some(job.version)
            && mapping.hick_uri == job.uri
            && mapping.language_id == job.language
            && mapping.root_uri == job.root
            && entry.source_hash.as_deref() == Some(mapping.primary_source_hash.as_str()))
            .then_some(entry.source_revision)
    }

    fn full_report(result: Value, source: &str) -> Option<Vec<Value>> {
        if result.get("kind")?.as_str()? != "full" ||
            result.get("relatedDocuments").is_some_and(|related| {
                !related.is_null() && !related.as_object().is_some_and(|rows| rows.is_empty())
            })
        {
            return None;
        }
        let items = result.get("items")?.as_array()?;
        if items.len() > MAX_ITEMS || serde_json::to_vec(items).ok()?.len() > MAX_BYTES {
            return None;
        }
        let mut coordinates = BTreeMap::<u32, BTreeSet<u32>>::new();
        for item in items {
            let range = serde_json::from_value::<Diagnostic>(item.clone()).ok()?.range;
            if range.start > range.end {
                return None;
            }
            for position in [range.start, range.end] {
                coordinates.entry(position.line).or_default().insert(position.character);
            }
        }
        let mut lines = source.split('\n').enumerate();
        for (line, columns) in coordinates {
            let (_, text) = lines.find(|(number, _)| *number == line as usize)?;
            let text = text.strip_suffix('\r').unwrap_or(text);
            let mut positions = std::iter::once(0).chain(text.chars().scan(0, |units, ch| {
                *units += ch.len_utf16() as u32;
                Some(*units)
            }));
            for column in columns {
                if positions.find(|position| *position >= column) != Some(column) {
                    return None;
                }
            }
        }
        Some(items.clone())
    }

    impl Worker {
        fn same_child(dispatcher: &Dispatcher, job: &Pull) -> bool {
            dispatcher.get_child(&job.target.language, &job.target.root)
                .is_ok_and(|current| job.handle.same_connection(current))
        }

        async fn pull(&self, job: Pull) {
            let target = &job.target;
            let admitted = {
                let _preparation = target.gate.lock().await;
                if !Self::same_child(&*self.dispatcher.lock().await, &job) {
                    return;
                }
                let documents = self.documents.read().await;
                let index = self.index.read().await;
                let mapping = index.get(&target.uri);
                current_revision(target, documents.get(&target.uri), mapping).and_then(|revision| {
                    let source = &mapping?.provider_source;
                    (source.len() <= MAX_SOURCE_BYTES).then(|| (revision, source.clone()))
                })
            };
            let Some((admitted, source)) = admitted else { return; };
            let mut params = json!({"textDocument":{"uri":target.uri}});
            if let Some(identifier) = &job.identifier {
                params["identifier"] = json!(identifier);
            }
            let report = match job.handle.request_with_reply_timeout(
                "textDocument/diagnostic", params, REPLY_WAIT,
            ).await {
                Ok(report) => report,
                Err(error) => {
                    tracing::debug!(%error, uri = %target.uri, "static diagnostic read unavailable");
                    return;
                }
            };
            let Some(items) = full_report(report, &source) else { return; };
            let _order = self.publication.lock().await;
            let updates = {
                let dispatcher = self.dispatcher.lock().await;
                if !Self::same_child(&dispatcher, &job) {
                    return;
                }
                let documents = self.documents.read().await;
                let mut index = self.index.write().await;
                let Some(mapping) = index.get(&target.uri) else { return; };
                if current_revision(target, documents.get(&target.uri), Some(mapping)) != Some(admitted) {
                    return;
                }
                let mut translated = translate_child_diagnostics(mapping, &index, &items, true);
                translated.entry(target.uri.clone()).or_default();
                let Some(mapping) = index.get_mut(&target.uri) else { return; };
                mapping.provider_diagnostics = items;
                mapping.provider_diagnostics_from_pull = true;
                store_child_diagnostics(&self.diagnostics, &target.uri, translated).await
            };
            publish_child_diagnostics(&self.client, updates).await;
        }
    }

    #[cfg(test)]
    mod tests {
        use super::*;

        #[test]
        fn static_document_diagnostics_need_positively_advertised_options() {
            let path = Url::parse("file:///workspace/subdir/Owned.cs").unwrap();
            let query = |caps: &Value| identifier(Some(caps), "csharp", &path);
            assert_eq!(identifier(None, "csharp", &path), None);
            assert_eq!(query(&json!({"diagnosticProvider":true})), None);
            assert_eq!(query(&json!({"diagnosticProvider":{}})), Some(None));
            assert_eq!(query(&json!({"diagnosticProvider":{"identifier":"roslyn"}})),Some(Some("roslyn".into())));
            assert_eq!(query(&json!({"diagnosticProvider":{"identifier":7}})), None);
            let roslyn = json!({"diagnosticProvider":{
                "documentSelector":[{"language":"csharp","scheme":"file","pattern":"**/*.cs"}],
                "interFileDependencies":false,"workspaceDiagnostics":true
            }});
            assert_eq!(query(&roslyn), Some(None));
            assert_eq!(identifier(Some(&roslyn), "python", &path), None);
            let other = Url::parse("file:///workspace/subdir/Owned.csx").unwrap();
            assert_eq!(identifier(Some(&roslyn), "csharp", &other), None);
            let other_scheme = Url::parse("hick:///workspace/subdir/Owned.cs").unwrap();
            assert_eq!(identifier(Some(&roslyn), "csharp", &other_scheme), None);
            let unsupported = json!({"diagnosticProvider":{"documentSelector":[{"pattern":"**/[a-z]*.cs"}]}});
            assert_eq!(query(&unsupported), None);
        }

        #[test]
        fn static_report_requires_full_local_items_at_exact_utf16_boundaries() {
            let item = json!({"message":"compiler report","range":{
                "start":{"line":0,"character":1},"end":{"line":0,"character":3}
            },"data":{"opaque":"provider choice"}});
            let full = json!({"kind":"full","items":[item.clone()]});
            assert_eq!(full_report(full.clone(), "xλx"), Some(vec![item.clone()]));
            assert_eq!(full_report(full.clone(), "x😀x"), Some(vec![item]));
            let mut midpoint = full;
            midpoint["items"][0]["range"]["end"]["character"] = json!(2);
            assert!(full_report(midpoint, "x😀x").is_none());
            assert_eq!(full_report(json!({"kind":"full","items":[]}), ""), Some(vec![]));
            assert!(full_report(json!({"kind":"unchanged","resultId":"prior"}), "").is_none());
            assert!(full_report(json!({"kind":"full","items":[],"relatedDocuments":{
                "file:///other.cs":{"kind":"full","items":[]}
            }}), "").is_none());
        }

        #[test]
        fn held_static_report_cannot_cross_same_byte_edit_or_reopen() {
            let uri = Url::parse("file:///workspace/sample.cs").unwrap();
            let source = "class Test {}";
            let mut entry = DocEntry::empty();
            entry.open_vfiles = vec![uri.clone()];
            entry.source_hash = Some(diagnostic_source_digest(source));
            entry.vfile_version = 7;
            entry.preparing = false;
            let mut mapping = VFileMapping {
                source_revision: SourceRevision::fresh(),
                hick_uri: uri.clone(),
                language_id: "csharp".into(),
                root_uri: "file:///workspace/".into(),
                position_map: PositionMap::identity(1),
                provider_diagnostics: vec![],
                provider_diagnostics_from_pull: false,
                provider_source: source.into(),
                provider_version: Some(7),
                primary_source_hash: diagnostic_source_digest(source),
            };
            let target = Target {
                uri,
                language: mapping.language_id.clone(),
                root: mapping.root_uri.clone(),
                mapping_revision: mapping.source_revision,
                version: 7,
                gate: entry.preparation.clone(),
            };
            let held = current_revision(&target, Some(&entry), Some(&mapping)).unwrap();
            entry.source_revision = SourceRevision::fresh();
            assert_ne!(current_revision(&target, Some(&entry), Some(&mapping)), Some(held));
            entry.preparing = true;
            assert!(current_revision(&target, Some(&entry), Some(&mapping)).is_none());
            entry.preparing = false;
            assert!(current_revision(&target, None, Some(&mapping)).is_none());
            entry.preparation = Arc::new(Mutex::new(()));
            assert!(current_revision(&target, Some(&entry), Some(&mapping)).is_none());
            entry.preparation = target.gate.clone();
            mapping.root_uri = "file:///foreign/".into();
            assert!(current_revision(&target, Some(&entry), Some(&mapping)).is_none());
        }

        #[tokio::test]
        async fn child_diagnostics_keep_one_owner_across_windows_uri_spellings() {
            let (service, _) = tower_lsp::LspService::new(HickBackend::new);
            let backend = service.inner();
            let native = Url::parse("file:///C:/workspace/reading.py").unwrap();
            let reported = Url::parse("file:///c%3A/workspace/reading.py").unwrap();
            let markdown = Url::parse("file:///C:/workspace/project.md").unwrap();
            assert_ne!(native, reported);
            assert_eq!(uri_key(native.as_str()), uri_key(reported.as_str()));
            let source = "cost = 1";
            let hash = diagnostic_source_digest(source);
            backend.vfile_index.write().await.insert(native.clone(), VFileMapping {
                source_revision: SourceRevision::fresh(),
                hick_uri: markdown.clone(),
                language_id: "python".into(),
                root_uri: "file:///C:/workspace/".into(),
                position_map: PositionMap::identity(1),
                provider_diagnostics: Vec::new(),
                provider_diagnostics_from_pull: false,
                provider_source: source.into(),
                provider_version: Some(4),
                primary_source_hash: hash.clone(),
            });
            let mut notice = ChildNotification {
                language_id: "python".into(),
                method: "textDocument/publishDiagnostics".into(),
                params: json!({"uri":reported,"version":4,"diagnostics":[{
                    "message":"current report",
                    "range":{"start":{"line":0,"character":0},"end":{"line":0,"character":4}}
                }]}),
            };
            handle_child_diagnostics(&backend.client, &backend.vfile_index, &backend.child_diagnostics, &notice).await.unwrap();
            {
                let reports = backend.child_diagnostics.read().await;
                assert!(!reports[&markdown].contains_key(&reported));
                let diagnostic = &reports[&markdown][&native][0];
                assert_eq!(diagnostic.message, "current report");
                assert_eq!(diagnostic.data.as_ref().unwrap()["hickory"]["source_hash"], hash);
            }
            notice.params["version"] = json!(3);
            notice.params["diagnostics"] = json!([]);
            handle_child_diagnostics(&backend.client, &backend.vfile_index, &backend.child_diagnostics, &notice).await.unwrap();
            assert_eq!(backend.child_diagnostics.read().await[&markdown][&native].len(), 1);
            notice.params["uri"] = json!(native);
            notice.params["version"] = json!(4);
            handle_child_diagnostics(&backend.client, &backend.vfile_index, &backend.child_diagnostics, &notice).await.unwrap();
            assert!(backend.child_diagnostics.read().await[&markdown].is_empty());
        }

        #[tokio::test]
        async fn complete_pull_has_precedence_over_unversioned_push_and_can_clear_one_owner() {
            let (service, _) = tower_lsp::LspService::new(HickBackend::new);
            let backend = service.inner();
            let uri = Url::parse("file:///workspace/sample.cs").unwrap();
            let other = Url::parse("file:///workspace/other.cs").unwrap();
            let source = "Sample";
            let raw = json!({"message":"confirmed report","range":{
                "start":{"line":0,"character":0},"end":{"line":0,"character":1}
            },"data":{"opaque":"original"}});
            let mapping = VFileMapping {
                source_revision: SourceRevision::fresh(),
                hick_uri: uri.clone(),
                language_id: "csharp".into(),
                root_uri: "file:///workspace/".into(),
                position_map: PositionMap::identity(1),
                provider_diagnostics: vec![raw.clone()],
                provider_diagnostics_from_pull: true,
                provider_source: source.into(),
                provider_version: Some(8),
                primary_source_hash: diagnostic_source_digest(source),
            };
            let mut reports = translate_child_diagnostics(&mapping, &HashMap::new(), std::slice::from_ref(&raw), true);
            reports.insert(other.clone(), reports[&uri].clone());
            store_child_diagnostics(&backend.child_diagnostics, &uri, reports).await;
            let unrelated = Diagnostic { message: "separate child".into(),..Default::default() };
            store_child_diagnostics(&backend.child_diagnostics, &other,
                HashMap::from([(other.clone(),vec![unrelated])])).await;
            backend.vfile_index.write().await.insert(uri.clone(),mapping);

            let unversioned = ChildNotification {
                language_id: "csharp".into(), method: "textDocument/publishDiagnostics".into(),
                params: json!({"uri":uri,"diagnostics":[]}),
            };
            handle_child_diagnostics(&backend.client,&backend.vfile_index,
                &backend.child_diagnostics,&unversioned).await.unwrap();
            assert_eq!(backend.vfile_index.read().await[&uri].provider_diagnostics,vec![raw]);
            assert_eq!(backend.child_diagnostics.read().await[&uri][&uri][0].message,"confirmed report");

            let mut pushed = unversioned;
            pushed.params["version"] = json!(8);
            pushed.params["diagnostics"] = json!([{"message":"versioned report","range":{
                "start":{"line":0,"character":0},"end":{"line":0,"character":1}
            }}]);
            handle_child_diagnostics(&backend.client,&backend.vfile_index,
                &backend.child_diagnostics,&pushed).await.unwrap();
            assert_eq!(backend.child_diagnostics.read().await[&uri][&uri][0].message,"versioned report");

            let empty = full_report(json!({"kind":"full","items":[]}),source).unwrap();
            let mapping = backend.vfile_index.read().await[&uri].clone();
            let mut reports = translate_child_diagnostics(&mapping,&HashMap::new(),&empty,true);
            reports.entry(uri.clone()).or_default();
            store_child_diagnostics(&backend.child_diagnostics,&uri,reports).await;
            let store = backend.child_diagnostics.read().await;
            assert!(store[&uri][&uri].is_empty());
            assert_eq!(store[&other][&other][0].message,"separate child");
        }
    }

}
</storycode:copy>

<a id="f-c936496a03c1-impl-LanguageServer-for-HickBackend"></a>
### `impl-LanguageServer for HickBackend`

Closing a literate document releases the providers bound to its private analysis
root before removing that root. A reopened document can then load its current
project from disk. Plain files use shared workspace roots, so closing one file
leaves its workspace providers available to other files.

Occurrence highlights for a copy-only contributor use the project's current
Python or other language projection. Each returned range must come from one
exact contributor slice. Keep cross-file locations available through Find
References. An edit that retires the projection also retires its pending
highlight result.

<storycode:copy id="f-c936496a03c1-impl-LanguageServer-for-HickBackend">
#[tower_lsp::async_trait]
impl LanguageServer for HickBackend {
    async fn initialize(&self, params: InitializeParams) -> Result<InitializeResult> {
        let definition_readings = params.capabilities.experimental.as_ref()
            .and_then(|value| value.get("hickoryDefinitionReading"))
            .and_then(serde_json::Value::as_bool) == Some(true);
        self.dispatcher.lock().await.set_definition_readings(definition_readings);
        #[allow(deprecated)]
        let root = params
            .workspace_folders
            .as_ref()
            .and_then(|folders| folders.first().map(|f| f.uri.clone()))
            .or(params.root_uri);
        if let Some(path) = root.as_ref().and_then(|uri| uri.to_file_path().ok()) {
            crate::server_config::load_from_workspace(&path);
        }
        *self.workspace_root.write().await = root;
        Ok(InitializeResult {
            capabilities: ServerCapabilities {
                text_document_sync: Some(TextDocumentSyncCapability::Kind(
                    TextDocumentSyncKind::FULL,
                )),
                // Everything forwarded to the child servers is advertised
                // here, because a client only asks for what the server says
                // it can do. Under-advertising is how a meta-LSP ends up
                // feeling worse than the servers behind it: the capability is
                // implemented, nobody requests it, and it looks missing.
                completion_provider: Some(CompletionOptions {
                    trigger_characters: Some(vec![
                        ".".into(),
                        ":".into(),
                        "(".into(),
                        "\"".into(),
                        "'".into(),
                        "/".into(),
                        "<".into(),
                        // The client first sees the workspace capability.
                        // Forward these characters only when the active child
                        // declares them in its own completion capability.
                        ">".into(),
                        "@".into(),
                        "$".into(),
                    ]),
                    // Documentation and full text edits arrive on resolve; a
                    // client that is not told we resolve never asks.
                    resolve_provider: Some(true),
                    ..Default::default()
                }),
                hover_provider: Some(HoverProviderCapability::Simple(true)),
                definition_provider: Some(OneOf::Left(true)),
                references_provider: Some(OneOf::Left(true)),
                declaration_provider: Some(DeclarationCapability::Simple(true)),
                type_definition_provider: Some(TypeDefinitionProviderCapability::Simple(true)),
                implementation_provider: Some(ImplementationProviderCapability::Simple(true)),
                document_highlight_provider: Some(OneOf::Left(true)),
                // "Where is this called from" — one of the most-used
                // navigations in an IDE, forwarded like every other request.
                //
                // The pinned library has no standard type-hierarchy capability
                // field. Standard trait handlers forward these requests.
                experimental: Some(serde_json::json!({"hickoryTypeHierarchy":true})),
                call_hierarchy_provider: Some(CallHierarchyServerCapability::Simple(true)),
                document_symbol_provider: Some(OneOf::Left(true)),
                workspace_symbol_provider: Some(OneOf::Left(true)),
                code_action_provider: Some(CodeActionProviderCapability::Options(
                    CodeActionOptions {
                        resolve_provider: Some(true),
                        ..Default::default()
                    },
                )),
                code_lens_provider: Some(CodeLensOptions {
                    resolve_provider: Some(false),
                }),
                folding_range_provider: Some(FoldingRangeProviderCapability::Simple(true)),
                selection_range_provider: Some(SelectionRangeProviderCapability::Simple(true)),
                inlay_hint_provider: Some(OneOf::Left(true)),
                document_formatting_provider: Some(OneOf::Left(true)),
                signature_help_provider: Some(SignatureHelpOptions {
                    trigger_characters: Some(vec!["(".into(), ",".into()]),
                    retrigger_characters: Some(vec![")".into()]),
                    work_done_progress_options: Default::default(),
                }),
                rename_provider: Some(OneOf::Right(RenameOptions {
                    prepare_provider: Some(true),
                    work_done_progress_options: Default::default(),
                })),
                semantic_tokens_provider: Some(
                    SemanticTokensServerCapabilities::SemanticTokensOptions(
                        SemanticTokensOptions {
                            legend: SemanticTokensLegend {
                                token_types: crate::semantic::legend_types()
                                    .into_iter()
                                    .map(SemanticTokenType::from)
                                    .collect(),
                                token_modifiers: crate::semantic::legend_modifiers()
                                    .into_iter()
                                    .map(SemanticTokenModifier::from)
                                    .collect(),
                            },
                            full: Some(SemanticTokensFullOptions::Bool(true)),
                            range: Some(false),
                            work_done_progress_options: Default::default(),
                        },
                    ),
                ),
                ..Default::default()
            },
            ..Default::default()
        })
    }

    async fn initialized(&self, _: InitializedParams) {
        tracing::info!("hick-lsp initialized");
        self.client
            .log_message(MessageType::INFO, "hick-lsp initialized")
            .await;

        self.spawn_notification_handler();
    }

    async fn shutdown(&self) -> Result<()> {
        let mut dispatcher = self.dispatcher.lock().await;
        dispatcher.shutdown_all().await;
        Ok(())
    }

    async fn did_change_configuration(&self, _: DidChangeConfigurationParams) {
        self.dispatcher.lock().await.refresh_environments().await;
    }

    async fn did_open(&self, params: DidOpenTextDocumentParams) {
        let uri = params.text_document.uri;
        let source = params.text_document.text;

        // The first document opened decides which project's `.hick-lsp.json`
        // applies for the life of this process — one server, one workspace.
        // Doing it here rather than in `initialize` covers clients that send
        // no root URI at all.
        if let Ok(path) = uri.to_file_path() {
            crate::server_config::load_from_document(&path);
        }

        self.process_document(&uri, &source).await;
    }

    async fn did_change(&self, params: DidChangeTextDocumentParams) {
        let uri = params.text_document.uri;

        if let Some(change) = params.content_changes.into_iter().next() {
            self.prepare_document(&uri, &change.text, DocumentPreparation::Change).await;
        }
    }

    async fn did_close(&self, params: DidCloseTextDocumentParams) {
        let uri = params.text_document.uri;
        let gate = {
            let mut documents = self.documents.write().await;
            let Some(entry) = documents.get_mut(&uri) else {
                return;
            };
            entry.source_revision = crate::source_identity::SourceRevision::fresh();
            entry.preparing = true;
            entry.preparation.clone()
        };
        let _guard = gate.lock().await;
        if !self
            .documents
            .read()
            .await
            .get(&uri)
            .is_some_and(|entry| Arc::ptr_eq(&entry.preparation, &gate))
        {
            return;
        }
        self.close_vfiles_for(&uri, &[]).await;
        let draft_directory = (uri.scheme() == "hick-draft").then(|| self.fenced_inspection_directory(&uri)).flatten();
        let root_uri = if let Some(directory) = &draft_directory {
            Url::from_directory_path(directory).ok().map(|root| root.to_string())
        } else {
            self.staging.document_root_uri(&uri).ok()
        };
        if let Some(root_uri) = root_uri {
            let children = self.dispatcher.lock().await.detach_root(&root_uri);
            let mut retiring = tokio::task::JoinSet::new();
            for child in children {
                retiring.spawn(child.retire());
            }
            while retiring.join_next().await.is_some() {}
        }
        if let Some(directory) = draft_directory {
            let _ = std::fs::remove_dir_all(directory);
        } else {
            self.staging.forget(&uri);
        }
        let mut documents = self.documents.write().await;
        if documents
            .get(&uri)
            .is_some_and(|entry| Arc::ptr_eq(&entry.preparation, &gate))
        {
            documents.remove(&uri);
        }
        drop(documents);drop(_guard);
        if uri.scheme() != "hick-draft" {
            self.refresh_project_roots(&uri).await;
        }
    }

    async fn completion(&self, params: CompletionParams) -> Result<Option<CompletionResponse>> {
        self.provider_completion(params).await
    }
    async fn completion_resolve(&self, item: CompletionItem) -> Result<CompletionItem> {
        self.resolve_provider_completion(item).await
    }

    async fn hover(&self, params: HoverParams) -> Result<Option<Hover>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;
        let Some((vf_uri, lang, vpos)) = self.virtual_read_target(&uri, pos).await else {
            return Ok(None);
        };
        let Some(result) = self
            .child_request("textDocument/hover", &vf_uri, &lang, vpos, None)
            .await
        else {
            return Ok(None);
        };
        let map = {
            let index = self.vfile_index.read().await;
            index.get(&vf_uri).map(|m| m.position_map.clone())
        };
        let result = match map {
            Some(map) => translate_bare_ranges(result, &map),
            None => result,
        };
        Ok(serde_json::from_value(result).ok())
    }

    async fn prepare_type_hierarchy(
        &self,
        params: TypeHierarchyPrepareParams,
    ) -> Result<Option<Vec<TypeHierarchyItem>>> {
        types::typed_type_items(
            self.provider_type_hierarchy(serde_json::to_value(params).map_err(|_| {
                tower_lsp::jsonrpc::Error::invalid_params("Malformed type preparation")
            })?)
            .await?,
        )
    }
    async fn supertypes(
        &self,
        params: TypeHierarchySupertypesParams,
    ) -> Result<Option<Vec<TypeHierarchyItem>>> {
        types::typed_type_items(
            self.type_supertypes(serde_json::to_value(params).map_err(|_| {
                tower_lsp::jsonrpc::Error::invalid_params("Malformed supertype query")
            })?)
            .await?,
        )
    }
    async fn subtypes(
        &self,
        params: TypeHierarchySubtypesParams,
    ) -> Result<Option<Vec<TypeHierarchyItem>>> {
        types::typed_type_items(
            self.type_subtypes(serde_json::to_value(params).map_err(|_| {
                tower_lsp::jsonrpc::Error::invalid_params("Malformed subtype query")
            })?)
            .await?,
        )
    }
    async fn prepare_call_hierarchy(
        &self,
        params: CallHierarchyPrepareParams,
    ) -> Result<Option<Vec<CallHierarchyItem>>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;
        let Some((vf_uri, lang, vpos)) = self.virtual_read_target(&uri, pos).await else {
            return Ok(None);
        };
        let Some(result) = self
            .child_request(
                "textDocument/prepareCallHierarchy",
                &vf_uri,
                &lang,
                vpos,
                None,
            )
            .await
        else {
            return Ok(None);
        };
        let remembered = self.remember_hierarchy(result, &vf_uri, &lang).await;
        Ok(serde_json::from_value(remembered).ok())
    }

    async fn incoming_calls(
        &self,
        params: CallHierarchyIncomingCallsParams,
    ) -> Result<Option<Vec<CallHierarchyIncomingCall>>> {
        let item = serde_json::to_value(&params.item).unwrap_or_default();
        let Some(result) = self
            .hierarchy_followup("callHierarchy/incomingCalls", &item)
            .await
        else {
            return Ok(None);
        };
        Ok(serde_json::from_value(result).ok())
    }

    async fn outgoing_calls(
        &self,
        params: CallHierarchyOutgoingCallsParams,
    ) -> Result<Option<Vec<CallHierarchyOutgoingCall>>> {
        let item = serde_json::to_value(&params.item).unwrap_or_default();
        let Some(result) = self
            .hierarchy_followup("callHierarchy/outgoingCalls", &item)
            .await
        else {
            return Ok(None);
        };
        Ok(serde_json::from_value(result).ok())
    }

    async fn goto_definition(
        &self,
        params: GotoDefinitionParams,
    ) -> Result<Option<GotoDefinitionResponse>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;

        // Structural first: paste → its copy definition.
        let structural = self
            .structural_spans(&uri, pos, StructuralKind::Definition)
            .await;
        if let Some(loc) = structural.into_iter().next() {
            return Ok(Some(GotoDefinitionResponse::Scalar(loc)));
        }

        Ok(self.positional_locations("textDocument/definition", &uri, pos, None).await
            .and_then(|result| serde_json::from_value(result).ok()))
    }

    async fn references(&self, params: ReferenceParams) -> Result<Option<Vec<Location>>> {
        let uri = params.text_document_position.text_document.uri;
        let pos = params.text_document_position.position;
        let include_declaration = params.context.include_declaration;

        // Structural copy/paste references always contribute.
        let mut out = self
            .structural_spans(
                &uri,
                pos,
                StructuralKind::References {
                    include_declaration,
                },
            )
            .await;

        if let Some(result) = self.positional_locations(
            "textDocument/references", &uri, pos,
            Some(serde_json::json!({"context": {"includeDeclaration": include_declaration}})),
        ).await
            && let Ok(locations) = serde_json::from_value::<Vec<Location>>(result)
        {
            out.extend(locations);
        }

        out.sort_by(|a, b| {
            (
                a.uri.as_str(),
                a.range.start.line,
                a.range.start.character,
                a.range.end.line,
            )
                .cmp(&(
                    b.uri.as_str(),
                    b.range.start.line,
                    b.range.start.character,
                    b.range.end.line,
                ))
        });
        out.dedup();
        if out.is_empty() {
            Ok(None)
        } else {
            Ok(Some(out))
        }
    }

    // -- Everything else a modern editor asks for ---------------------------
    //
    // Each of these is the same shape: route to the child that owns the
    // position (or fan out to every child for a document-wide question),
    // then map the answer back into the document's coordinates. They are
    // written out rather than generated because the LSP types differ enough
    // that a macro would hide more than it saved — and because a reader
    // checking whether their favourite feature is supported should be able to
    // find it by name.

    async fn document_symbol(
        &self,
        params: DocumentSymbolParams,
    ) -> Result<Option<DocumentSymbolResponse>> {
        let uri = &params.text_document.uri;
        let state = self.documents.read().await.get(uri)
            .and_then(|entry| Some((entry.source_revision, entry.source_hash.clone()?)));
        let Some((revision, hash)) = state else { return Ok(None); };
        let mut local = self.local_outline(uri, revision, &hash).await;
        let deadline = (!local.is_empty()).then(|| tokio::time::Instant::now() + std::time::Duration::from_millis(250));
        let files = self.virtual_read_files_of(uri).await;
        let results = futures_util::future::join_all(files.into_iter().map(|(virtual_uri, language, map)| async move {
            let result = self.child_document_request_with_deadline(
                "textDocument/documentSymbol", &virtual_uri, &language, None, deadline,
            ).await;
            let symbols = result.map(|response| mapped_provider_outline(response, &virtual_uri, &map)).unwrap_or_default();
            (virtual_uri, symbols)
        })).await;
        if !self.documents.read().await.get(uri).is_some_and(|entry| entry.source_revision == revision) {
            return Ok(None);
        }
        // A semantic result supersedes local names only for its own projection.
        let mut symbols = Vec::new();
        for (virtual_uri, provider) in results {
            let fallback = local.remove(&virtual_uri);
            if provider.is_empty() {
                symbols.extend(fallback.unwrap_or_default());
            } else {
                symbols.extend(provider);
            }
        }
        symbols.extend(local.into_values().flatten());
        symbols.sort_by(|left, right| {
            (left.selection_range.start, left.selection_range.end, &left.name, left.detail.as_deref())
                .cmp(&(right.selection_range.start, right.selection_range.end, &right.name, right.detail.as_deref()))
        });
        symbols.dedup_by(|left, right| left.selection_range == right.selection_range && left.name == right.name);
        Ok((!symbols.is_empty()).then_some(DocumentSymbolResponse::Nested(symbols)))
    }

    async fn semantic_tokens_full(
        &self,
        params: SemanticTokensParams,
    ) -> Result<Option<SemanticTokensResult>> {
        // Colouring: decode each child's deltas, map to the document, sort,
        // re-encode against one legend. See `crate::semantic`.
        let mut tokens = Vec::new();
        for (vf_uri, language, map) in self.virtual_read_files_of(&params.text_document.uri).await {
            let (child_types, child_modifiers) = {
                let root_uri = self.root_of(&vf_uri).await.unwrap_or_default();
                let dispatcher = self.dispatcher.lock().await;
                dispatcher
                    .token_legend(&language, &root_uri)
                    .unwrap_or_default()
            };
            if child_types.is_empty() {
                continue;
            }
            let Some(result) = self
                .child_document_request(
                    "textDocument/semanticTokens/full",
                    &vf_uri,
                    &language,
                    None,
                )
                .await
            else {
                continue;
            };
            let Some(data) = result.get("data").and_then(|d| d.as_array()) else {
                continue;
            };
            let raw: Vec<u32> = data
                .iter()
                .filter_map(|v| v.as_u64().map(|n| n as u32))
                .collect();
            let decoded = crate::semantic::decode(&raw, &child_types, &child_modifiers);
            tokens.extend(crate::semantic::to_source(decoded, &map));
        }
        if tokens.is_empty() {
            return Ok(None);
        }
        let data = crate::semantic::encode(
            tokens,
            &crate::semantic::legend_types(),
            &crate::semantic::legend_modifiers(),
        );
        Ok(Some(SemanticTokensResult::Tokens(SemanticTokens {
            result_id: None,
            data: data
                .chunks_exact(5)
                .map(|c| SemanticToken {
                    delta_line: c[0],
                    delta_start: c[1],
                    length: c[2],
                    token_type: c[3],
                    token_modifiers_bitset: c[4],
                })
                .collect(),
        })))
    }

    async fn signature_help(&self, params: SignatureHelpParams) -> Result<Option<SignatureHelp>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;
        if !self.await_caret_projection(&uri).await {
            return Ok(None);
        }
        let method = "textDocument/signatureHelp";
        // A copy in a separate Markdown input can lack its own virtual file.
        // Ask its one exact editable projection before a Markdown inspection.
        let result = if self.virtual_target(&uri, pos).await.is_none()
            && let Some((revision, (output, language, caret))) =
                self.contributor_caret_target(&uri, pos).await
        {
            if self.require_provider_revision(&revision).await.is_err() {
                return Ok(None);
            }
            let result = self.child_request_result(method, &output, &language, caret, None).await;
            if self.require_provider_revision(&revision).await.is_err() {
                return Ok(None);
            }
            result.ok().flatten()
        } else {
            self.positional(method, &uri, pos, None).await
        };
        // Parameter offsets index the provider's signature label.
        Ok(result.and_then(|result| serde_json::from_value(result).ok()))
    }

    async fn goto_type_definition(
        &self,
        params: GotoTypeDefinitionParams,
    ) -> Result<Option<GotoTypeDefinitionResponse>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;
        let Some(result) = self
            .positional_locations("textDocument/typeDefinition", &uri, pos, None)
            .await
        else {
            return Ok(None);
        };
        Ok(serde_json::from_value(result).ok())
    }

    async fn goto_implementation(
        &self,
        params: GotoImplementationParams,
    ) -> Result<Option<GotoImplementationResponse>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;
        let Some(result) = self
            .positional_locations("textDocument/implementation", &uri, pos, None)
            .await
        else {
            return Ok(None);
        };
        Ok(serde_json::from_value(result).ok())
    }

    async fn goto_declaration(
        &self,
        params: GotoDeclarationParams,
    ) -> Result<Option<GotoDeclarationResponse>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;
        let Some(result) = self
            .positional_locations("textDocument/declaration", &uri, pos, None)
            .await
        else {
            return Ok(None);
        };
        Ok(serde_json::from_value(result).ok())
    }

    async fn document_highlight(
        &self,
        params: DocumentHighlightParams,
    ) -> Result<Option<Vec<DocumentHighlight>>> {
        let uri = params.text_document_position_params.text_document.uri;
        let pos = params.text_document_position_params.position;
        let method = "textDocument/documentHighlight";
        if !self.await_caret_projection(&uri).await {
            return Ok(None);
        }
        if self.virtual_target(&uri, pos).await.is_none()
            && let Some((revision, (output, language, caret))) =
                self.contributor_caret_target(&uri, pos).await
        {
            let origin = self.vfile_index.read().await.get(&output).map(|mapping| {
                (mapping.hick_uri.clone(), mapping.position_map.clone())
            });
            let Some((primary, map)) = origin else { return Ok(None); };
            if self.require_provider_revision(&revision).await.is_err() {
                return Ok(None);
            }
            let result = self.child_request_result(method, &output, &language, caret, None).await;
            if self.require_provider_revision(&revision).await.is_err() {
                return Ok(None);
            }
            let Ok(Some(serde_json::Value::Array(rows))) = result else { return Ok(None); };
            return Ok(Some(contributor_highlights(&primary, &uri, &map, rows)));
        }
        let Some(serde_json::Value::Array(rows)) = self
            .positional(method, &uri, pos, None)
            .await
        else {
            return Ok(None);
        };
        // Translating a virtual range can remove it if it points into
        // synthetic bytes. Keep the mapped occurrences from this reply.
        Ok(Some(rows.into_iter().take(4000)
            .filter_map(|row| serde_json::from_value(row).ok())
            .collect()))
    }

    async fn inlay_hint(&self, params: InlayHintParams) -> Result<Option<Vec<InlayHint>>> {
        // `range` is REQUIRED on this request, and the document's range is
        // meaningless to a child: its virtual file is a few lines long while
        // the document is not, so a document-coordinate range asks about
        // lines the child's file does not have and it answers nothing.
        //
        // (That is not a hypothetical. Passing no range at all made every
        // inlay hint disappear against a server that advertises them, which
        // read as "this server has no hints" for far longer than it should
        // have.)
        //
        // Each child is asked about the whole of ITS file instead, and the
        // document's requested range is applied afterwards, once the hints
        // are back in document coordinates.
        let mut out: Vec<serde_json::Value> = Vec::new();
        for (vf_uri, language, map) in self.virtual_read_files_of(&params.text_document.uri).await {
            let whole_file = serde_json::json!({
                "range": {
                    "start": { "line": 0, "character": 0 },
                    "end": { "line": map.virtual_lines(), "character": 0 },
                }
            });
            let Some(result) = self
                .child_document_request(
                    "textDocument/inlayHint",
                    &vf_uri,
                    &language,
                    Some(whole_file),
                )
                .await
            else {
                continue;
            };
            if let serde_json::Value::Array(items) = translate_bare_ranges(result, &map) {
                out.extend(items);
            }
        }
        // Hints outside what the editor asked about are dropped here rather
        // than in the child, which had no way to know.
        let requested = params.range;
        out.retain(|hint| {
            hint.get("position")
                .and_then(|position| position.get("line"))
                .and_then(serde_json::Value::as_u64)
                .is_some_and(|line| {
                    line >= u64::from(requested.start.line) && line <= u64::from(requested.end.line)
                })
        });
        if out.is_empty() {
            return Ok(None);
        }
        Ok(serde_json::from_value(serde_json::Value::Array(out)).ok())
    }

    async fn folding_range(&self, params: FoldingRangeParams) -> Result<Option<Vec<FoldingRange>>> {
        // Folding ranges carry line numbers, not ranges, so they need their
        // own mapping rather than `translate_bare_ranges`.
        let mut out: Vec<FoldingRange> = Vec::new();
        for (vf_uri, language, map) in self.virtual_read_files_of(&params.text_document.uri).await {
            let Some(result) = self
                .child_document_request("textDocument/foldingRange", &vf_uri, &language, None)
                .await
            else {
                continue;
            };
            let Ok(ranges) = serde_json::from_value::<Vec<FoldingRange>>(result) else {
                continue;
            };
            for mut range in ranges {
                let Some((start, _)) = map.to_source(range.start_line, 0) else {
                    continue;
                };
                let Some((end, _)) = map.to_source(range.end_line, 0) else {
                    continue;
                };
                range.start_line = start;
                range.end_line = end;
                out.push(range);
            }
        }
        if out.is_empty() {
            Ok(None)
        } else {
            Ok(Some(out))
        }
    }

    async fn selection_range(
        &self,
        params: SelectionRangeParams,
    ) -> Result<Option<Vec<SelectionRange>>> {
        let uri = params.text_document.uri;
        let mut out = Vec::new();
        for position in params.positions {
            let Some(result) = self
                .positional(
                    "textDocument/selectionRange",
                    &uri,
                    position,
                    Some(serde_json::json!({
                        "positions": [{ "line": position.line, "character": position.character }]
                    })),
                )
                .await
            else {
                continue;
            };
            if let Ok(mut ranges) = serde_json::from_value::<Vec<SelectionRange>>(result) {
                out.append(&mut ranges);
            }
        }
        if out.is_empty() {
            Ok(None)
        } else {
            Ok(Some(out))
        }
    }

    async fn code_action(&self, params: CodeActionParams) -> Result<Option<CodeActionResponse>> {
        self.provider_code_actions(params).await
    }
    async fn code_action_resolve(&self, item: CodeAction) -> Result<CodeAction> {
        self.resolve_provider_action(item).await
    }

    async fn rename(&self, params: RenameParams) -> Result<Option<WorkspaceEdit>> {
        let uri = params.text_document_position.text_document.uri;
        let pos = params.text_document_position.position;
        let Some((vf_uri, lang, vpos)) = self.virtual_target(&uri, pos).await else {
            return Ok(None);
        };
        let Some(result) = self
            .child_request_result(
                "textDocument/rename",
                &vf_uri,
                &lang,
                vpos,
                Some(serde_json::json!({ "newName": params.new_name })),
            )
            .await?
        else {
            return Ok(None);
        };
        let index = self.index_snapshot().await;
        let workspace_root = self.workspace_root.read().await.clone();
        let translated = translate_provider_edits(result, &index, workspace_root.as_ref())
            .map_err(tower_lsp::jsonrpc::Error::invalid_params)?;
        serde_json::from_value(translated)
            .map(Some)
            .map_err(|error| {
                tower_lsp::jsonrpc::Error::invalid_params(format!(
                    "Malformed mapped rename: {error}"
                ))
            })
    }

    async fn prepare_rename(
        &self,
        params: TextDocumentPositionParams,
    ) -> Result<Option<PrepareRenameResponse>> {
        let Some(result) = self
            .positional_result(
                "textDocument/prepareRename",
                &params.text_document.uri,
                params.position,
                None,
            )
            .await?
        else {
            return Ok(None);
        };
        Ok(serde_json::from_value(result).ok())
    }

    async fn formatting(&self, params: DocumentFormattingParams) -> Result<Option<Vec<TextEdit>>> {
        // Each block is formatted by its own language's formatter — the one
        // rust-analyzer or pyright delegates to — and the edits come back in
        // the virtual file's coordinates and indentation. `translate_edits`
        // maps the ranges and puts the block's indentation back into the
        // inserted text; a block whose edits cannot be mapped is left alone
        // rather than half-formatted, because an edit at the wrong offset is
        // corruption with a formatter's name on it.
        let uri = params.text_document.uri;
        let options = serde_json::to_value(&params.options).unwrap_or_default();
        let mut out = Vec::new();
        for (vf_uri, language, map) in self.virtual_files_of(&uri).await {
            let Some(result) = self
                .child_document_request(
                    "textDocument/formatting",
                    &vf_uri,
                    &language,
                    Some(serde_json::json!({ "options": options })),
                )
                .await
            else {
                continue;
            };
            if let Some(edits) = translate_edits(&result, &map) {
                out.extend(edits);
            }
        }
        if out.is_empty() {
            return Ok(None);
        }
        Ok(Some(out))
    }

    async fn code_lens(&self, params: CodeLensParams) -> Result<Option<Vec<CodeLens>>> {
        let items = self
            .fan_out_array("textDocument/codeLens", &params.text_document.uri, None)
            .await;
        if items.is_empty() {
            return Ok(None);
        }
        Ok(serde_json::from_value(serde_json::Value::Array(items)).ok())
    }

    async fn symbol(
        &self,
        params: WorkspaceSymbolParams,
    ) -> Result<Option<Vec<SymbolInformation>>> {
        // Workspace symbols name locations in virtual files; translated, they
        // point at the documents those blocks live in.
        let mut out: Vec<SymbolInformation> = Vec::new();
        let children: Vec<(String, String)> = {
            let index = self.vfile_index.read().await;
            let mut seen: Vec<(String, String)> = index
                .values()
                .map(|m| (m.language_id.clone(), m.root_uri.clone()))
                .collect();
            seen.sort();
            seen.dedup();
            seen
        };
        for (language, root_uri) in children {
            let handle = {
                let dispatcher = self.dispatcher.lock().await;
                match dispatcher.get_child(&language, &root_uri) {
                    Ok(handle) => handle.clone(),
                    Err(_) => continue,
                }
            };
            let Ok(result) = handle
                .request(
                    "workspace/symbol",
                    serde_json::json!({ "query": params.query }),
                )
                .await
            else {
                continue;
            };
            let index = self.index_snapshot().await;
            if let Ok(symbols) = serde_json::from_value::<Vec<SymbolInformation>>(
                translate_locations(result, &index),
            ) {
                out.extend(symbols);
            }
        }
        if out.is_empty() {
            Ok(None)
        } else {
            Ok(Some(out))
        }
    }
}

</storycode:copy>
<a id="f-c936496a03c1-translate_edits"></a>
### `translate_edits`

A child's formatting edits, in document coordinates and indentation.
A `hick:file` block's code is dedented into the virtual file, so a
formatter's edit is in dedented columns and its inserted text has no
block indentation. Both are put back: ranges through the position map,
and the block's indentation after every newline the text inserts — except
a trailing newline at column 0, where the indentation of the line that
follows is outside the edit's range and already there.
`None` when any edit cannot be mapped (a synthetic line, or a range past
the block), because applying the others would format half a block.

<storycode:copy id="f-c936496a03c1-translate_edits">
/// A child's formatting edits, in document coordinates and indentation.
///
/// A `hick:file` block's code is dedented into the virtual file, so a
/// formatter's edit is in dedented columns and its inserted text has no
/// block indentation. Both are put back: ranges through the position map,
/// and the block's indentation after every newline the text inserts — except
/// a trailing newline at column 0, where the indentation of the line that
/// follows is outside the edit's range and already there.
///
/// `None` when any edit cannot be mapped (a synthetic line, or a range past
/// the block), because applying the others would format half a block.
pub(crate) fn translate_edits(
    value: &serde_json::Value,
    map: &PositionMap,
) -> Option<Vec<TextEdit>> {
    let items = value.as_array()?;
    let mut out = Vec::with_capacity(items.len());
    for item in items {
        let sl = item.pointer("/range/start/line")?.as_u64()? as u32;
        let sc = item.pointer("/range/start/character")?.as_u64()? as u32;
        let el = item.pointer("/range/end/line")?.as_u64()? as u32;
        let ec = item.pointer("/range/end/character")?.as_u64()? as u32;
        let text = item.get("newText")?.as_str()?;
        let (ssl, ssc) = map.to_source(sl, sc)?;
        // A whole-file edit ends one line PAST the last, at column 0, which
        // no line mapping covers: it is the start of the line after the
        // block, which is where the block's last newline ends.
        let (sel, sec) = match map.to_source(el, ec) {
            Some(end) => end,
            None if ec == 0 && el > 0 => {
                let (line, _) = map.to_source(el - 1, 0)?;
                (line + 1, 0)
            }
            None => return None,
        };
        let indent = if map.is_identity() {
            0
        } else {
            map.mappings
                .iter()
                .find(|m| m.virtual_line == sl)
                .map(|m| m.column_offset.max(0) as usize)
                .unwrap_or(0)
        };
        let new_text = reindent(text, indent, ec == 0);
        out.push(TextEdit {
            range: Range::new(Position::new(ssl, ssc), Position::new(sel, sec)),
            new_text,
        });
    }
    Some(out)
}

</storycode:copy>
<a id="f-c936496a03c1-reindent"></a>
### `reindent`

`text` with `indent` spaces after every newline, leaving a trailing
newline bare when the edit ends at column 0.

<storycode:copy id="f-c936496a03c1-reindent">
/// `text` with `indent` spaces after every newline, leaving a trailing
/// newline bare when the edit ends at column 0.
fn reindent(text: &str, indent: usize, ends_at_column_zero: bool) -> String {
    if indent == 0 || !text.contains('\n') {
        return text.to_string();
    }
    let pad = " ".repeat(indent);
    let (body, trailing) = match text.strip_suffix('\n') {
        Some(body) if ends_at_column_zero => (body, "\n"),
        _ => (text, ""),
    };
    let mut out = body.replace('\n', &format!("\n{pad}"));
    out.push_str(trailing);
    out
}

</storycode:copy>
<a id="f-c936496a03c1-is_hick_document"></a>
### `is_hick_document`

Whether a URI names a hick document rather than a plain file it forwards
whole. Bare documents are Markdown now, so their extension cannot decide:
the namespace marker is the syntax boundary.

The public sources bind prefixes such as `book` and `storycode`. A literal search for `<hick:` sends those programs to the Markdown server and freezes empty semantic answers. Ask the shared tolerant parser which prefix is active before choosing the Hickory pipeline, retaining incomplete-tag routing while the user types.

<storycode:copy id="f-c936496a03c1-is_hick_document">
/// Whether a URI names a hick document rather than a plain file it forwards
/// whole. Bare documents are Markdown now, so their extension cannot decide:
/// the namespace marker or a leading YAML metadata block needs projection.
fn is_hick_document(uri: &Url, source: &str) -> bool {
    let prefix = hick_lang::structure(source).prefix;
    source.contains(&format!("<{prefix}:"))
        || ((uri.path().to_ascii_lowercase().ends_with(".md")
            || uri.path().to_ascii_lowercase().ends_with(".markdown"))
            && HickBackend::frontmatter_file(source, &[]).is_some())
}

</storycode:copy>
<a id="f-c936496a03c1-plain_language"></a>
### `plain_language`

<storycode:copy id="f-c936496a03c1-plain_language">
/// The language a plain file is in, by its name.
fn has_import_organizer(language: &str) -> bool {
    hick_plugins::registry().interface(language, hick_plugins::InterfaceKind::ImportOrganizer).is_some()
}

fn plain_language(uri: &Url) -> Option<&'static str> {
    let name = uri.path().rsplit('/').next()?;
    crate::lang_detect::language_id(name)
}

</storycode:copy>
<a id="f-c936496a03c1-parse_error_location"></a>
### `parse_error_location`

Extract a line number and user-friendly message from a [`hick_lang::ParseError`].

<storycode:copy id="f-c936496a03c1-parse_error_location">
/// Extract a line number and user-friendly message from a [`hick_lang::ParseError`].
fn parse_error_location(err: &hick_lang::ParseError) -> (usize, String) {
    match err {
        hick_lang::ParseError::Syntax { line, message } => (*line, message.clone()),
        hick_lang::ParseError::MissingRoot => (1, err.to_string()),
        hick_lang::ParseError::UnclosedTag { line, .. } => (*line, err.to_string()),
        hick_lang::ParseError::UnexpectedClose { line, .. } => (*line, err.to_string()),
        hick_lang::ParseError::UnclosedComment { line } => (*line, err.to_string()),
    }
}

</storycode:copy>
<a id="f-c936496a03c1-tests"></a>
### `tests`

<storycode:copy id="f-c936496a03c1-tests">
#[cfg(test)]
#[path = "backend/audit_tests.rs"]
mod tests;
</storycode:copy>

### Assemble `crates/hick-lsp/src/backend.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.


## Await document preparation before freezing answers

An ordinary `didOpen` notification has no reply. A publication client that immediately asks for hover can race parsing and child-server startup, freezing nulls even though the provider is installed. Add a request that runs the same read-only preparation and acknowledges completion. `processed` does not mean all asynchronous diagnostics have settled; `parsed` distinguishes a source parse failure from an accepted document. A superseded preparation must not acknowledge somebody else’s newer document state. The response now binds `current`, `processed`, a SHA-256 source hash and opaque source generation to the exact requested text after preparation finishes; callers still hold their own editor lease across this await. No editing or cell execution is introduced.

A rename review captures the original source, visits its references, and checks
the provider proposal against the retained files. On a repeat capture of a
plain file, reuse the acknowledged revision only while its mapping names the
same bytes, child version and live connection. Repeated reads can then finish
without making the provider reanalyze identical text. Files with new bytes
still go through document preparation.

<storycode:copy id="static-language-capture-readiness">
impl HickBackend {
    /// A build needs an acknowledgement that normal didOpen preparation finished.
    /// Ordinary LSP notifications deliberately have no response to await.
    pub async fn capture_document(
        &self,
        params: DidOpenTextDocumentParams,
    ) -> Result<serde_json::Value> {
        let uri = params.text_document.uri.clone();
        let expected = diagnostic_source_digest(&params.text_document.text);
        if !self.has_current_plain_capture(&uri, &params.text_document.text).await {
            self.did_open(params).await;
        }
        let documents = self.documents.read().await;
        let entry = documents.get(&uri);
        let current = entry
            .is_some_and(|entry| !entry.preparing && entry.source_hash.as_ref() == Some(&expected));
        let parsed = current && entry.is_some_and(|entry| entry.state.is_some());
        let open_files = if current {
            entry.map_or(0, |entry| entry.open_vfiles.len())
        } else {
            0
        };
        let source_revision = entry.map(|entry| {
            crate::source_identity::source_graph_fingerprint(std::iter::once((
                uri.as_str(),
                entry.source_revision,
            )))
        });
        Ok(
            serde_json::json!({"processed": current,"current":current, "parsed": parsed, "open_files": open_files,"source_hash":entry.and_then(|entry|entry.source_hash.as_ref()),"source_revision":source_revision,"source_files_modified":false}),
        )
    }

    // Reviewed edits capture each source before the query and revisit those
    // sources to seal the provider's proposal. Reusing an acknowledged plain
    // capture keeps those reads from repeatedly dirtying the provider program.
    // An edited source, an in-flight revision or a different connection must
    // still take the normal document synchronization path.
    async fn has_current_plain_capture(&self, uri: &Url, source: &str) -> bool {
        if uri.scheme() != "file" || is_hick_document(uri, source) {
            return false;
        }
        let (version, provider) = {
            let documents = self.documents.read().await;
            let Some(entry) = documents.get(uri).filter(|entry| {
                !entry.preparing && entry.source_text == source
                    && entry.open_vfiles.len() == 1 && entry.open_vfiles.first() == Some(uri)
            }) else {
                return false;
            };
            let Some(provider) = entry.plain_provider.clone() else { return false; };
            (entry.vfile_version, provider)
        };
        let (language, root) = {
            let index = self.vfile_index.read().await;
            let Some(mapping) = index.get(uri).filter(|mapping| {
                mapping.hick_uri == *uri && mapping.position_map.is_identity()
                    && mapping.provider_source == source && mapping.provider_version == Some(version)
            }) else {
                return false;
            };
            (mapping.language_id.clone(), mapping.root_uri.clone())
        };
        self.dispatcher.lock().await.get_child(&language, &root)
            .is_ok_and(|child| child.same_connection(&provider) && child.receiving())
    }
}

</storycode:copy>

## Keep engine source evidence outside provider data

Provider data is an opaque payload, not evidence that its coordinates describe current source. Wrap it under a provider key and put engine-owned source evidence in a separate namespace. An unknown revision stays null. Even a provider that supplies a lookalike key cannot manufacture the outer engine hash. The exact child version is checked before any hash is attached.

<storycode:copy id="diagnostic-source-revision-envelope">
fn diagnostic_source_digest(source: &str) -> String {
    use sha2::{Digest, Sha256};
    format!("sha256:{:x}", Sha256::digest(source.as_bytes()))
}
fn diagnostic_source_revision(mut diagnostic: Diagnostic, source_hash: Option<&str>) -> Diagnostic {
    let provider = diagnostic.data.take();
    diagnostic.data =
        Some(serde_json::json!({"hickory":{"source_hash":source_hash},"provider":provider}));
    diagnostic
}
</storycode:copy>

## Route action resolution through held provider state

The action module borrows the installed source graph and the exact child connection. A token cannot redirect an action through another language or substitute editor-authored provider data.

<storycode:copy id="provider-action-module">

mod actions;
</storycode:copy>


## Retire provider authority across document preparation and lifetime changes

A copy-only contributor may install no virtual file, so virtual-file counters alone cannot retire its old provider tokens. Give every arriving document state and every completed installation a fresh server-owned identity. Preserve the source hash while parsing, and refuse provider authority while preparation is incomplete. A per-document gate serializes preparation with close/reopen; queued obsolete states cannot install after newer states. Other document gates remain independent, and no document lock is held while waiting for a child provider or a virtual-file lock. The lifecycle constructor below is shared by ordinary and captured source preparation.

A navigation request can discover changes to saved imports while the authored
editor remains open. Read the bounded filesystem projection off the async
worker, then admit a rebuild only against the source revision that requested
it, including across equal-byte closes and reopens. Finish the rebuild even if
the navigation request is cancelled so the provider can serve the next read.

<storycode:copy id="provider-document-source-lifetime">
impl DocEntry {
    fn empty() -> Self {
        Self {
            source_revision: crate::source_identity::SourceRevision::fresh(),
            source_hash: None,
            source_text: String::new(),
            project_dependencies: Default::default(),
            staged_imports: StagedImportProjection::default(),
            preparing: false,
            preparation: Arc::new(Mutex::new(())),
            state: None,
            open_vfiles: Vec::new(),
            vfile_version: 0,
            plain_provider: None,
        }
    }
}
#[derive(Clone, Copy)]
enum DocumentPreparation {
    Open,
    Change,
    Overlay,
    SavedImports { revision: crate::source_identity::SourceRevision, repair: bool },
}

impl HickBackend {
    async fn process_document(&self, uri: &Url, source: &str) {
        self.prepare_document(uri, source, DocumentPreparation::Open).await;
    }
    async fn prepare_document(&self, uri: &Url, source: &str, preparation: DocumentPreparation) {
        self.prepare_document_local(uri, source, preparation).await;
        if uri.scheme() != "hick-draft" {
            self.refresh_project_roots(uri).await;
        }
    }
    async fn prepare_document_local(
        &self,
        uri: &Url,
        source: &str,
        preparation: DocumentPreparation,
    ) -> Option<crate::source_identity::SourceRevision> {
        let initial = crate::source_identity::SourceRevision::fresh();
        let allow_open = matches!(preparation, DocumentPreparation::Open);
        let gate = {
            let mut documents = self.documents.write().await;
            if !allow_open && !documents.contains_key(uri) {
                return None;
            }
            let entry = documents.entry(uri.clone()).or_insert_with(DocEntry::empty);
            match preparation {
                DocumentPreparation::Overlay if entry.source_text.as_bytes() != source.as_bytes() => return None,
                DocumentPreparation::SavedImports { revision, .. }
                    if entry.preparing || entry.source_revision != revision => return None,
                _ => {}
            }
            entry.source_text=source.into();
            entry.source_revision = initial;
            entry.state=None;
            entry.source_hash = Some(diagnostic_source_digest(source));
            entry.preparing = true;
            entry.preparation.clone()
        };
        let _guard = gate.lock().await;
        let installed = {
            let mut documents = self.documents.write().await;
            match documents.get_mut(uri) {
                Some(entry)
                    if Arc::ptr_eq(&entry.preparation, &gate)
                        && entry.source_revision == initial =>
                {
                    initial
                }
                Some(_) => return None,
                None if allow_open => {
                    let mut entry = DocEntry::empty();
                    entry.preparation = gate.clone();
                    entry.preparing = true;
                    entry.source_hash = Some(diagnostic_source_digest(source));
                    entry.source_text=source.into();
                    let revision = entry.source_revision;
                    documents.insert(uri.clone(), entry);
                    revision
                }
                None => return None,
            }
        };
        let repair = matches!(preparation, DocumentPreparation::SavedImports { repair: true, .. });
        if uri.scheme() == "hick-draft" {
            self.close_vfiles_for(uri, &[]).await;
            if let Some(entry) = self.documents.write().await.get_mut(uri) {
                entry.open_vfiles.clear();
            }
        } else {
            self.process_document_source(uri, source, repair).await;
        }
        self.sync_fenced_readings(uri,source,installed).await;
        let mut documents = self.documents.write().await;
        let entry = documents.get_mut(uri).filter(|entry|
            Arc::ptr_eq(&entry.preparation, &gate) && entry.source_revision == installed)?;
        entry.source_revision = crate::source_identity::SourceRevision::fresh();
        entry.preparing = false;
        Some(entry.source_revision)
    }
}
</storycode:copy>

## Refresh only roots whose captured closure includes the changed source

Each document keeps exact readable draft text independently of parsing. Retain the last known closure while preparation or parsing fails so a later contributor edit can recover that root. Release the contributor gate before awaiting root gates; each affected root is refreshed once through the same local preparation authority, without recursive refresh. A refresh compares the root text before replacing any provider state, so it cannot restore an obsolete root draft.

<storycode:copy id="project-overlay-root-refresh">
impl HickBackend {
    async fn refresh_project_roots(&self,changed:&Url){
        let mut roots=self.documents.read().await.iter().filter(|(uri,entry)|*uri!=changed&&entry.project_dependencies.contains(changed)).map(|(uri,entry)|(uri.clone(),entry.source_text.clone())).collect::<Vec<_>>();
        roots.sort_by(|a,b|a.0.as_str().cmp(b.0.as_str()));
        for (uri, source) in roots {
            self.prepare_document_local(&uri, &source, DocumentPreparation::Overlay).await;
        }
    }
}
</storycode:copy>


## Attach inspection without creating output ownership

After normal source preparation, pathless static fences join only the read routing index. A per-backend private URI scope isolates them from runtime files and other editors. No code file is written. Installed providers receive the original workspace root and in-memory body; failed providers leave readable source untouched. Existing close lifecycle removes these addresses. The source lease is checked before installation, and read replies are rejected after any newer preparation or close. Mutation callers retain their original routing and inspection maps refuse edit ranges independently. Exact embedded readings take precedence over a whole-document Markdown map: hash-table order cannot select an unavailable Markdown child instead of the fence provider. The regression below also retires source leases during preparation, equal-byte edit/Undo and close.

When a fence has no installed provider, File Outline reads its literal bytes on
demand from the current Markdown snapshot. It shares the inspection position
map and the provider's fence identity without registering an extra child
document or writing generated code.

A composer draft enters through its own URI scheme. It only opens literal
inspection documents under a private provider root. Project materialization,
import staging, and workspace root refresh stay out of the draft path.
Retiring the draft closes its child documents and provider root.

<storycode:copy id="fenced-backend-readings">
fn is_markdown_path(uri: &Url) -> bool {
    let path = uri.path().to_ascii_lowercase();
    path.ends_with(".md") || path.ends_with(".markdown")
}

fn fenced_child_uri(directory: &std::path::Path, reading: &crate::fenced_source::FencedReading) -> Option<Url> {
    let (suffix, _, _) = crate::lang_detect::extensions().iter()
        .find(|(_, language, _)| *language == reading.language)?;
    Url::from_file_path(directory.join(format!("{}.{}", reading.ordinal, suffix))).ok()
}

impl HickBackend {
    fn fenced_inspection_directory(&self, uri: &Url) -> Option<std::path::PathBuf> {
        let scope = self.inspection_space.as_ref()?;
        let digest = diagnostic_source_digest(uri.as_str()).replace(':', "-");
        Some(scope.path().join(digest))
    }

    /// Inspection ownership is local to this backend and never names an output.
    async fn sync_fenced_readings(&self, uri:&Url, source:&str, expected:crate::source_identity::SourceRevision) {
        if !is_markdown_path(uri) { return; }
        let prepared=match crate::fenced_source::FencedReadings::prepare(source) {
            Ok(value)=>value,
            Err(error)=>{self.client.log_message(MessageType::WARNING,error).await;return;}
        };
        if prepared.readings.is_empty(){return;}
        let Some(directory) = self.fenced_inspection_directory(uri) else {
            self.client.log_message(MessageType::WARNING,"Fenced language readings are unavailable: no private inspection URI scope").await;return;
        };
        let root = if uri.scheme() == "hick-draft" {
            if std::fs::create_dir_all(&directory).is_err() { return; }
            let Ok(root) = Url::from_directory_path(&directory) else { return; };
            root.to_string()
        } else {
            self.plain_root_uri(uri).await
        };
        for reading in prepared.readings {
            if lsp_command(&reading.language).is_err(){continue;}
            let Some(child_uri) = fenced_child_uri(&directory, &reading) else { continue; };
            let Ok(position_map)=PositionMap::inspection(&reading,prepared.sources.clone()) else {continue;};
            let mut dispatcher=self.dispatcher.lock().await;
            let handle=match dispatcher.get_or_spawn(&reading.language,&root).await {
                Ok(handle)=>handle,
                Err(error)=>{tracing::debug!(%error,"fenced language provider unavailable");continue;}
            };
            // Provider pipe backpressure must not lock unrelated documents.
            let (already_open,version)={
                let documents=self.documents.read().await;
                let Some(entry)=documents.get(uri).filter(|entry|entry.source_revision==expected && entry.source_text==source) else {return;};
                let Some(version)=entry.vfile_version.checked_add(1) else {return;};
                (entry.open_vfiles.contains(&child_uri),version)
            };
            let result=if already_open {
                handle.notify("textDocument/didChange",serde_json::json!({"textDocument":{"uri":child_uri,"version":version},"contentChanges":[{"text":reading.content}]})).await
            } else {
                handle.notify("textDocument/didOpen",serde_json::json!({"textDocument":{"uri":child_uri,"version":version,"languageId":reading.language,"text":reading.content}})).await
            };
            if result.is_err(){continue;}
            let mut documents=self.documents.write().await;
            let Some(entry)=documents.get_mut(uri).filter(|entry|entry.source_revision==expected && entry.source_text==source) else {
                drop(documents);
                let _=handle.notify("textDocument/didClose",serde_json::json!({"textDocument":{"uri":child_uri}})).await;
                return;
            };
            self.vfile_index.write().await.insert(child_uri.clone(),VFileMapping{
                source_revision:crate::source_identity::SourceRevision::fresh(),hick_uri:uri.clone(),language_id:reading.language,
                root_uri:root.clone(),position_map,provider_diagnostics:vec![], provider_diagnostics_from_pull: false,provider_source:reading.content,
                provider_version:Some(version),primary_source_hash:diagnostic_source_digest(source),
            });
            if !already_open {entry.open_vfiles.push(child_uri);}
            entry.vfile_version=version;
        }
    }
    async fn inspection_request_lease(&self, child:&Url)->Option<(Url,crate::source_identity::SourceRevision,crate::source_identity::SourceRevision)> {
        let mapping=self.vfile_index.read().await.get(child).cloned()?;
        if !mapping.position_map.is_inspection(){return None;}
        let documents=self.documents.read().await;
        let source=documents.get(&mapping.hick_uri)?;
        if source.preparing || source.source_hash.as_deref()!=Some(mapping.primary_source_hash.as_str()){return None;}
        Some((mapping.hick_uri,mapping.source_revision,source.source_revision))
    }
    async fn inspection_request_current(&self,child:&Url,lease:&(Url,crate::source_identity::SourceRevision,crate::source_identity::SourceRevision))->bool {
        self.inspection_request_lease(child).await.as_ref()==Some(lease)
    }
}
#[cfg(test)]
mod fenced_reading_lifetime_tests {
    use super::*;
    #[tokio::test]
    async fn fenced_reading_requires_current_source_and_never_becomes_an_edit_target() {
        let (service, _) = tower_lsp::LspService::new(HickBackend::new);
        let backend = service.inner();
        let source = "```python\ndef greet(): return 1\ngreet()\n```\n";
        let prepared = crate::fenced_source::FencedReadings::prepare(source).unwrap();
        let reading = &prepared.readings[0];
        let map = PositionMap::inspection(reading, prepared.sources.clone()).unwrap();
        let owner = Url::parse("file:///owned/notes.md").unwrap();
        let child = Url::parse("file:///private/inspection.py").unwrap();
        let mut document = DocEntry::empty();
        document.source_text = source.into();
        document.source_hash = Some(diagnostic_source_digest(source));
        document.open_vfiles.push(child.clone());
        backend
            .documents
            .write()
            .await
            .insert(owner.clone(), document);
        backend.vfile_index.write().await.insert(
            child.clone(),
            VFileMapping {
                source_revision: crate::source_identity::SourceRevision::fresh(),
                hick_uri: owner.clone(),
                language_id: "python".into(),
                root_uri: "file:///owned".into(),
                position_map: map,
                provider_diagnostics: vec![], provider_diagnostics_from_pull: false,
                provider_source: reading.content.clone(),
                provider_version: Some(1),
                primary_source_hash: diagnostic_source_digest(source),
            },
        );
        backend.vfile_index.write().await.insert(owner.clone(),VFileMapping{
            source_revision:crate::source_identity::SourceRevision::fresh(),hick_uri:owner.clone(),language_id:"markdown".into(),root_uri:"file:///owned".into(),position_map:PositionMap::identity(5),
            provider_diagnostics:vec![], provider_diagnostics_from_pull: false,provider_source:source.into(),provider_version:Some(1),primary_source_hash:diagnostic_source_digest(source),
        });
        assert_eq!(backend.virtual_target(&owner,Position::new(2,1)).await.unwrap().0,owner,"mutation routing never selects an inspection");
        assert!(backend.virtual_files_of(&owner).await.iter().all(|(_,_,map)|!map.is_inspection()));
        assert_eq!(backend.virtual_read_target(&owner,Position::new(2,1)).await.unwrap().0,child,"the exact fence must beat a whole-Markdown identity map regardless of HashMap order");
        assert_eq!(backend.virtual_read_files_of(&owner).await.len(),2);
        let lease = backend.inspection_request_lease(&child).await.unwrap();
        backend
            .documents
            .write()
            .await
            .get_mut(&owner)
            .unwrap()
            .preparing = true;
        assert_ne!(backend.virtual_read_target(&owner,Position::new(2,1)).await.map(|target|target.0),Some(child.clone()));
        assert!(backend.virtual_read_files_of(&owner).await.iter().all(|(_,_,map)|!map.is_inspection()));
        assert!(!backend.inspection_request_current(&child, &lease).await);
        let mut documents = backend.documents.write().await;
        let document = documents.get_mut(&owner).unwrap();
        document.preparing = false;
        document.source_revision = crate::source_identity::SourceRevision::fresh();
        drop(documents);
        assert!(
            !backend.inspection_request_current(&child, &lease).await,
            "equal-byte edit/Undo is a new reading lifetime"
        );
        let lease = backend.inspection_request_lease(&child).await.unwrap();
        backend.documents.write().await.remove(&owner);
        assert!(
            !backend.inspection_request_current(&child, &lease).await,
            "close retires an in-flight read"
        );
        assert_ne!(backend.virtual_read_target(&owner,Position::new(2,1)).await.map(|target|target.0),Some(child.clone()));
    }
}
</storycode:copy>
<storycode:file path="crates/hick-lsp/src/backend.rs"><storycode:paste select="#f-c936496a03c1-diagnostic_context"/><storycode:paste select="#f-c936496a03c1-use_declaration"/><storycode:paste select="#f-c936496a03c1-captured"/><storycode:paste select="#f-c936496a03c1-use_declaration-2"/><storycode:paste select="#f-c936496a03c1-use_declaration-3"/><storycode:paste select="#f-c936496a03c1-use_declaration-4"/><storycode:paste select="#f-c936496a03c1-use_declaration-5"/><storycode:paste select="#f-c936496a03c1-use_declaration-6"/><storycode:paste select="#f-c936496a03c1-use_declaration-7"/><storycode:paste select="#f-c936496a03c1-use_declaration-8"/><storycode:paste select="#f-c936496a03c1-use_declaration-9"/><storycode:paste select="#f-c936496a03c1-use_declaration-10"/><storycode:paste select="#f-c936496a03c1-use_declaration-11"/><storycode:paste select="#f-c936496a03c1-use_declaration-12"/><storycode:paste select="#f-c936496a03c1-use_declaration-13"/><storycode:paste select="#f-c936496a03c1-use_declaration-14"/><storycode:paste select="#f-c936496a03c1-ChildDiagnosticsStore"/><storycode:paste select="#f-c936496a03c1-PreparedHierarchyItem"/><storycode:paste select="#f-c936496a03c1-uuid_ish"/><storycode:paste select="#f-c936496a03c1-HickBackend"/><storycode:paste select="#f-c936496a03c1-DocEntry"/><storycode:paste select="#provider-document-source-lifetime"/><storycode:paste select="#project-overlay-root-refresh"/><storycode:paste select="#project-overlay-backend-witness"/><storycode:paste select="#f-c936496a03c1-VFileMapping"/><storycode:paste select="#yaml-frontmatter-projection"/><storycode:paste select="#f-c936496a03c1-impl-HickBackend"/><storycode:paste select="#static-language-capture-readiness"/><storycode:paste select="#f-c936496a03c1-StructuralKind"/><storycode:paste select="#f-c936496a03c1-drive_lowercased"/><storycode:paste select="#f-c936496a03c1-uri_key"/><storycode:paste select="#f-c936496a03c1-translate_edit_uris"/><storycode:paste select="#f-c936496a03c1-translate_bare_ranges"/><storycode:paste select="#f-c936496a03c1-MANIFESTS"/><storycode:paste select="#typescript-saved-import-projection"/><storycode:paste select="#f-c936496a03c1-copy_manifests"/><storycode:paste select="#f-c936496a03c1-child_request_error"/><storycode:paste select="#f-c936496a03c1-handle_child_diagnostics"/><storycode:paste select="#f-c936496a03c1-static-diagnostics"/><storycode:paste select="#f-c936496a03c1-impl-LanguageServer-for-HickBackend"/><storycode:paste select="#f-c936496a03c1-translate_edits"/><storycode:paste select="#f-c936496a03c1-reindent"/><storycode:paste select="#f-c936496a03c1-is_hick_document"/><storycode:paste select="#f-c936496a03c1-plain_language"/><storycode:paste select="#f-c936496a03c1-parse_error_location"/><storycode:paste select="#f-c936496a03c1-tests"/><storycode:paste select="#diagnostic-source-revision-envelope"/><storycode:paste select="#provider-action-module"/><storycode:paste select="#fenced-backend-readings"/></storycode:file>

</storycode:doc>
