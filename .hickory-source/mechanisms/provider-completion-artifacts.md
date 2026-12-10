<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Keep completions attached to their producing model

For maintainers extending snippets and import edits without coupling source authority to a popup.

## Retain the producing child and source

A completion popup can outlive another request or another language. Hold its semantic original item, actual child connection, virtual/source identities and query cursor under the shared bounded, expiring source-graph token model. No process-global last-language slot selects a resolver.

<ui:copy id="completion-provider-context">
use super::*;
use crate::{child_lsp::{ChildLspError, ChildLspHandle}, provider_artifacts::ProviderArtifacts};
use serde_json::{Value, json};
use std::time::{Duration, Instant};
#[derive(Clone)]
struct HeldCompletion {
    original: Value,
    handle: ChildLspHandle,
    resolve: bool,
    virtual_uri: Url,
    origin: Url,
    position: Position,
    authored_position: Position,
    source: CompletionSourceCapture,
    programs:Vec<u32>,
    grouped_clipboard_retry: Option<Value>,
}

// A grouped retry can add a clipboard result to an already admitted editor
// context. The held token keeps the selection, caret ordinal and snapshot.
fn grouped_clipboard_identity(raw: &Value) -> Value {
    let mut identity = raw.clone();
    identity["clipboard"] = Value::Null;
    identity
}
#[derive(Clone)]
struct CompletionSourceCapture {
    revision: crate::source_identity::SourceRevision,
    hash: String,
    workspace: Option<Url>,
    language: String,
}
impl CompletionSourceCapture {
    fn matches(&self, entry: &DocEntry) -> bool {
        !entry.preparing
            && entry.source_revision == self.revision
            && entry.source_hash.as_deref() == Some(self.hash.as_str())
    }
    fn proof(&self, origin: &Url) -> Value {
        json!({"source_hash":self.hash,"source_revision":crate::source_identity::source_graph_fingerprint(std::iter::once((origin.as_str(),self.revision)))})
    }
}
impl HickBackend {
    async fn capture_completion_source(
        &self,
        origin: &Url,
        virtual_uri: &Url,
        language: &str,
    ) -> Result<CompletionSourceCapture> {
        let workspace = self.workspace_root.read().await.clone();
        let capture = {
            let documents = self.documents.read().await;
            let entry = documents
                .get(origin)
                .filter(|entry| !entry.preparing)
                .ok_or_else(|| {
                    completion_error("Completion source is preparing or closed. Request again.")
                })?;
            CompletionSourceCapture {
                revision: entry.source_revision,
                hash: entry.source_hash.clone().ok_or_else(|| {
                    completion_error("Completion source has no current byte identity")
                })?,
                workspace,
                language: language.to_owned(),
            }
        };
        let index = self.vfile_index.read().await;
        if !index.get(virtual_uri).is_some_and(|mapping| {
            if mapping.hick_uri == *origin {
                return mapping.primary_source_hash == capture.hash;
            }
            completion_contributor(&mapping.hick_uri, &mapping.position_map, origin)
                .is_some_and(|(_, source)| diagnostic_source_digest(source) == capture.hash)
        }) {
            return Err(completion_error(
                "Completion positions do not describe the current authored source. Prepare language services again.",
            ));
        }
        Ok(capture)
    }
    async fn require_completion_source(
        &self,
        origin: &Url,
        capture: &CompletionSourceCapture,
    ) -> Result<()> {
        let workspace = self.workspace_root.read().await.clone();
        if workspace != capture.workspace {
            return Err(completion_error(
                "Completion workspace changed. Request again.",
            ));
        }
        let documents = self.documents.read().await;
        if !documents
            .get(origin)
            .is_some_and(|entry| capture.matches(entry))
        {
            return Err(completion_error(
                "Completion source changed. Request again.",
            ));
        }
        Ok(())
    }
    async fn read_completion_context(
        &self,
        origin: &Url,
        capture: &CompletionSourceCapture,
        raw: &Value,
        position: Position,
    ) -> Result<crate::snippet_context::SnippetEditorContext> {
        self.require_completion_source(origin, capture).await?;
        let documents = self.documents.read().await;
        let entry = documents
            .get(origin)
            .filter(|entry| capture.matches(entry))
            .ok_or_else(|| completion_error("Completion source changed. Request again."))?;
        let proof = capture.proof(origin);
        let context = crate::snippet_context::SnippetEditorContext::read(
            raw,
            &entry.source_text,
            proof["source_hash"].as_str().unwrap(),
            proof["source_revision"].as_str().unwrap(),
        )
        .map_err(completion_error)?;
        if context.caret.is_some()
            && ![context.from, context.to].into_iter().any(|offset| {
                crate::structural::byte_to_position(&entry.source_text, offset)
                    == (position.line, position.character)
            })
        {
            return Err(completion_error("Grouped completion selection does not match its captured caret."));
        }
        Ok(context)
    }
    async fn completion_variables(
        &self,
        origin: &Url,
        capture: &CompletionSourceCapture,
        context: &crate::snippet_context::SnippetEditorContext,
        requested: &std::collections::BTreeSet<String>,
        presence_only: bool,
        budget:&mut crate::snippet::SnippetExpansionBudget,
    ) -> Result<std::collections::BTreeMap<String, Option<String>>> {
        self.require_completion_source(origin, capture).await?;
        let documents = self.documents.read().await;
        let entry = documents
            .get(origin)
            .filter(|entry| capture.matches(entry))
            .ok_or_else(|| completion_error("Completion source changed. Request again."))?;
        let (path, workspace) = if origin.scheme() == "hick-draft" {
            (None, None)
        } else {
            let path = origin
                .to_file_path()
                .map_err(|_| completion_error("Authored completion path is unavailable"))?;
            let workspace = capture
                .workspace
                .as_ref()
                .and_then(|uri| uri.to_file_path().ok());
            (Some(path), workspace)
        };
        let read = if presence_only {
            crate::snippet_context::variable_presence_with_budget
        } else {
            crate::snippet_context::variables_with_budget
        };
        let mut values = read(
            &crate::snippet_context::SnippetVariableContext {
                source: &entry.source_text,
                from: context.from,
                to: context.to,
                path: path.as_deref(),
                workspace: workspace.as_deref(),
                language: Some(&capture.language),
            },
            &context.snapshot,
            requested,
            budget,
        )
        .map_err(completion_error)?;
        if let Some((index, _)) = context.caret {
            crate::snippet_context::bind_cursor_variables(&mut values, requested, index)
                .map_err(completion_error)?;
        }
        Ok(values)
    }
}
pub(super) struct PreparedCompletions {
    items: ProviderArtifacts<HeldCompletion>,
}
impl Default for PreparedCompletions {
    fn default() -> Self {
        Self {
            items: ProviderArtifacts::new(4096, Duration::from_secs(120)),
        }
    }
}
fn completion_error(message: impl Into<String>) -> tower_lsp::jsonrpc::Error {
    tower_lsp::jsonrpc::Error::invalid_params(message.into())
}
fn completion_triggers(capabilities: Option<&Value>) -> std::collections::BTreeSet<String> {
    capabilities
        .and_then(|caps| caps.pointer("/completionProvider/triggerCharacters"))
        .and_then(Value::as_array)
        .filter(|values| values.len() <= 128)
        .into_iter()
        .flatten()
        .filter_map(Value::as_str)
        .filter(|value| value.len() <= 4 && value.chars().count() == 1)
        .map(str::to_owned)
        .collect()
}
fn completion_query_context(
    context: Option<CompletionContext>,
    triggers: &std::collections::BTreeSet<String>,
) -> Result<Option<Value>> {
    let Some(mut context) = context else {
        return Ok(None);
    };
    if ![
        CompletionTriggerKind::INVOKED,
        CompletionTriggerKind::TRIGGER_CHARACTER,
        CompletionTriggerKind::TRIGGER_FOR_INCOMPLETE_COMPLETIONS,
    ]
    .contains(&context.trigger_kind)
    {
        return Err(completion_error("Unsupported completion trigger kind"));
    }
    if context.trigger_kind == CompletionTriggerKind::TRIGGER_CHARACTER
        && !context
            .trigger_character
            .as_ref()
            .is_some_and(|value| triggers.contains(value))
    {
        return Err(completion_error(
            "Completion provider does not advertise this trigger",
        ));
    }
    if context.trigger_kind != CompletionTriggerKind::TRIGGER_CHARACTER {
        context.trigger_character = None
    }
    Ok(Some(json!(context)))
}
</ui:copy>

## Expand declared list defaults before retaining items

Completion-list defaults are semantic inputs to each item. Copy only missing fields, preserve per-item overrides, and materialize an explicit range/text edit from editRange and textEditText when needed. The held provider item is this standards-expanded value, with opaque default data intact. Rank exact authored identifiers ahead of prefix and fuzzy matches, retaining provider ordering within each tier. Equal-name overloads remain separate offers; ranking never alters their provider edits or identity. C# is a special presentation case: csharp-ls initially returns bare names, even for methods. Ask for the display metadata of up to 64 matching callables, with a bounded reply wait. Project only label details, detail and documentation; acceptance still resolves the original held artifact and validates its edits. Some C# offers represent a group of overloads (the provider reports a representative signature and a count). Display that count honestly; do not synthesize additional provider identities or parameter names.

<ui:copy id="completion-provider-defaults">
fn completion_items(value: &mut Value) -> Result<&mut Vec<Value>> {
    if value.is_array() {
        return value
            .as_array_mut()
            .ok_or_else(|| completion_error("Malformed completion array"));
    }
    let defaults = value.get("itemDefaults").cloned();
    if let Some(defaults) = &defaults {
        if !defaults.is_object() {
            return Err(completion_error("Malformed completion defaults"));
        }
    }
    let items = value
        .get_mut("items")
        .and_then(Value::as_array_mut)
        .ok_or_else(|| completion_error("Malformed completion list"))?;
    for item in items.iter_mut() {
        let object = item
            .as_object_mut()
            .ok_or_else(|| completion_error("Malformed completion item"))?;
        if let Some(defaults) = &defaults {
            for key in [
                "commitCharacters",
                "insertTextFormat",
                "insertTextMode",
                "data",
            ] {
                if !object.contains_key(key) {
                    if let Some(value) = defaults.get(key) {
                        object.insert(key.into(), value.clone());
                    }
                }
            }
            if !object.contains_key("textEdit") {
                if let Some(range) = defaults.get("editRange") {
                    let text = object
                        .get("textEditText")
                        .or_else(|| object.get("insertText"))
                        .or_else(|| object.get("label"))
                        .and_then(Value::as_str)
                        .ok_or_else(|| completion_error("Missing default completion text"))?;
                    let edit = if range.get("start").is_some() {
                        json!({"range":range,"newText":text})
                    } else if range.get("insert").is_some() && range.get("replace").is_some() {
                        json!({"insert":range["insert"],"replace":range["replace"],"newText":text})
                    } else {
                        return Err(completion_error("Malformed default completion range"));
                    };
                    object.insert("textEdit".into(), edit);
                }
            }
        }
    }
    Ok(items)
}
</ui:copy>

## Project only known completion edit fields

Opaque provider data can contain range-shaped values that are not source coordinates. Translate only textEdit and additionalTextEdits, require each authored owner to match the requesting source and use contiguous exact source mappings. A primary replacement must contain its original cursor on one line; insert/replace ranges must agree. Multiline replacement text regains authored indentation. A malformed or unrepresentable edit refuses the complete response rather than dropping an edit field.

When a provider supplies sort keys, apply them once before issuing offers to
the frontends. Unranked items use their label and equal keys preserve the
provider's order. A reply without sort keys keeps its supplied order. Each
import candidate still gets its own retained token.

A complete literal Markdown fence can propose a draft completion using
its private child document. Translate each range through a byte-identical
span in that fence and back to the same authored document. If the provider
leaves the range implicit, take the identifier prefix on its literal
caret row. Reinsert the authored indentation after line breaks, and
discard choices that cross spans, name a different owner, or insert
delimiter lines. These mappings grant no authority to apply a workspace
edit or publish an output.

<ui:copy id="completion-provider-projection">
fn completion_sort_text(item: &Value) -> Option<&str> {
    item.get("sortText").and_then(Value::as_str).filter(|text| !text.is_empty())
}

fn rank_completion_items(items: &mut [Value], prefix: &str) {
    // The provider orders equally matching candidates; literal names outrank
    // subsequence matches even if the provider gives those a better sortText.
    fn relevance(item: &Value, prefix: &str) -> u8 {
        let label = item.get("label").and_then(Value::as_str).unwrap_or_default();
        let name = item.get("filterText").and_then(Value::as_str).unwrap_or(label);
        if prefix.is_empty() { 0 }
        else if label == prefix || name == prefix { 0 }
        else if name.to_lowercase() == prefix.to_lowercase() { 1 }
        else if name.to_lowercase().starts_with(&prefix.to_lowercase()) { 2 }
        else { 3 }
    }
    if items.iter().any(|item| completion_sort_text(item).is_some()) {
        fn key(item: &Value) -> &str {
            completion_sort_text(item)
                .or_else(|| item.get("label").and_then(Value::as_str))
                .unwrap_or_default()
        }
        items.sort_by(|left, right| key(left).cmp(key(right)));
    }
    items.sort_by_key(|item| relevance(item, prefix));
}

fn completion_prefix_matches(item: &Value, prefix: &str) -> bool {
    let name = item["filterText"].as_str().or_else(|| item["label"].as_str()).unwrap_or_default();
    let folded = prefix.to_lowercase();
    let mut wanted = folded.chars().peekable();
    for c in name.to_lowercase().chars() {
        if wanted.peek() == Some(&c) { wanted.next(); }
    }
    wanted.peek().is_none()
}

fn preserve_completion_presentation(original: &Value, mapped: &mut Value, resolved: &Value) {
    if resolved["label"] != original["label"] || resolved["kind"] != original["kind"] { return; }
    for key in ["detail", "labelDetails", "documentation"] {
        if let Some(value) = resolved.get(key) {
            mapped[key] = value.clone();
        }
    }
    // Some Roslyn offers describe a group rather than a single overload.
    // Say so beside the representative signature instead of inventing offers.
    if let Some(doc) = resolved.pointer("/documentation/value").and_then(Value::as_str) {
        if let Some(line) = doc.lines().next().filter(|line| line.trim_start().starts_with("(+") && line.contains("overload")) {
            let detail = mapped["detail"].as_str().unwrap_or_default();
            mapped["detail"] = json!(format!("{detail} {}", line.trim()));
        }
    }
}

fn map_completion_item(
    original: &Value,
    primary: &Url,
    map: &PositionMap,
    origin: &Url,
    position: Position,
) -> Result<Value> {
    fn project(raw: &Value, primary: &Url, map: &PositionMap, origin: &Url) -> Result<Range> {
        let range: Range = serde_json::from_value(raw.clone())
            .map_err(|_| completion_error("Malformed completion range"))?;
        if map.is_inspection() {
            return map.literal_completion_range(range).filter(|_| primary == origin)
                .ok_or_else(|| completion_error("Completion edit leaves its literal fence."));
        }
        let (owner,range)=map.source_edit_range(range).ok_or_else(||completion_error("Completion edit crosses source fragments. Request a reviewed source change instead."))?;
        let uri = match owner {
            Some(path) => crate::project::source_document_uri(primary, &path)
                .map_err(|_| completion_error("Invalid completion source identity"))?,
            None => primary.clone(),
        };
        if &uri != origin {
            return Err(completion_error(
                "Completion edit belongs to another authored source. Request a reviewed source change instead.",
            ));
        }
        Ok(range)
    }
    fn edit(value: &mut Value, primary: &Url, map: &PositionMap, origin: &Url) -> Result<()> {
        let object = value
            .as_object_mut()
            .ok_or_else(|| completion_error("Malformed completion edit"))?;
        let original = object
            .get("range")
            .or_else(|| object.get("replace"))
            .cloned()
            .ok_or_else(|| completion_error("Missing completion range"))?;
        let raw: Range = serde_json::from_value(original)
            .map_err(|_| completion_error("Malformed completion range"))?;
        let text = object
            .get("newText")
            .and_then(Value::as_str)
            .ok_or_else(|| completion_error("Missing completion text"))?
            .to_owned();
        let simple = object.contains_key("range");
        if !simple && (!object.contains_key("insert") || !object.contains_key("replace")) {
            return Err(completion_error("Malformed insert/replace completion"));
        }
        let mut literal_indent = 0;
        for key in if simple {
            vec!["range"]
        } else {
            vec!["insert", "replace"]
        } {
            let range = project(
                object
                    .get(key)
                    .ok_or_else(|| completion_error("Missing completion range"))?,
                primary,
                map,
                origin,
            )?;
            if map.is_inspection() {
                literal_indent = range.start.character.checked_sub(raw.start.character)
                    .ok_or_else(|| completion_error("Invalid fence indentation"))? as usize;
            }
            object.insert(key.into(), json!(range));
        }
        let indent = if map.is_inspection() {
            if text.split(['\r', '\n']).any(|line| {
                let start = line.trim_start_matches([' ', '\t']);
                start.starts_with("```") || start.starts_with("~~~")
            }) {
                return Err(completion_error("Completion text contains a fence delimiter."));
            }
            literal_indent
        } else if map.is_identity() || map.is_project() {
            0
        } else {
            map.mappings
                .iter()
                .find(|entry| entry.virtual_line == raw.start.line)
                .map(|entry| entry.column_offset.max(0) as usize)
                .unwrap_or(0)
        };
        object.insert(
            "newText".into(),
            json!(reindent(&text, indent, !map.is_inspection() && raw.end.character == 0)),
        );
        Ok(())
    }
    if original.as_object().is_none() || original.get("label").and_then(Value::as_str).is_none() {
        return Err(completion_error("Malformed completion item"));
    }
    if let Some(edit) = original.get("textEdit") {
        if edit.get("range").is_some()
            && (edit.get("insert").is_some() || edit.get("replace").is_some())
        {
            return Err(completion_error("Ambiguous completion edit"));
        }
        let keys = if edit.get("range").is_some() {
            vec!["range"]
        } else {
            vec!["insert", "replace"]
        };
        for key in keys {
            let range: Range = serde_json::from_value(
                edit.get(key)
                    .cloned()
                    .ok_or_else(|| completion_error("Missing completion range"))?,
            )
            .map_err(|_| completion_error("Malformed completion range"))?;
            if range.start.line != position.line
                || range.end.line != position.line
                || range.start > position
                || range.end < position
            {
                return Err(completion_error(
                    "Completion replacement must contain its original cursor on one line",
                ));
            }
        }
        if let (Some(insert), Some(replace)) = (edit.get("insert"), edit.get("replace")) {
            let insert: Range = serde_json::from_value(insert.clone())
                .map_err(|_| completion_error("Malformed insertion range"))?;
            let replace: Range = serde_json::from_value(replace.clone())
                .map_err(|_| completion_error("Malformed replacement range"))?;
            if insert.start != replace.start || insert.end > replace.end {
                return Err(completion_error(
                    "Incompatible insert/replace completion ranges",
                ));
            }
        }
    }
    let mut mapped = original.clone();
    if map.is_inspection() && mapped.get("textEdit").is_none() {
        let range = map.literal_completion_prefix(position)
            .ok_or_else(|| completion_error("No current completion prefix in this literal fence."))?;
        let text = original.get("insertText").or_else(|| original.get("label")).and_then(Value::as_str)
            .ok_or_else(|| completion_error("Missing completion insertion text"))?;
        mapped["textEdit"] = json!({"range": range, "newText": text});
    }
    if let Some(value) = mapped.get_mut("textEdit") {
        edit(value, primary, map, origin)?;
    }
    if let Some(values) = mapped.get_mut("additionalTextEdits") {
        for value in values
            .as_array_mut()
            .ok_or_else(|| completion_error("Malformed additional completion edits"))?
        {
            edit(value, primary, map, origin)?;
        }
    }
    Ok(mapped)
}
</ui:copy>

## Bind each offered item to its own context

The offer records whether its own child supports resolution. An editor can
request deferred documentation for the selected row using the held token
without building an edit plan or probing eager providers.

An authored keystroke can temporarily remove the Python position map while
the document is preparing. Wait on that document’s existing preparation lock
before projecting the caret, and abandon the request if the source or document
changed while it waited. This keeps a period or a narrowed prefix from losing
its offer during the brief gap in the map. The browser replay exercises this
with a nested file and fragments assembled into a virtual Python file.

A contributor without its own output can still have a single caret mapping
into an open project. Identify the contributor by its literal workspace path,
use the project's exact authored bytes, and refuse ambiguous destinations.
A change to the contributor while its project prepares retires the request.
Completion and signature help use the same contributor projection. Both
capture the provider graph after the project is ready so a reply from an
older mapping cannot describe the current caret. A completion edit must
still map back to the contributor that requested it.

Forward the actual completion context and capture that child's resolution capability. Normalize and project every item before publishing the response, bound each response to 2,048 items and retain up to 4,096 items for 120 seconds. Source/ownership changes across asynchronous work retire the answer.

A saved import refresh can retire a child while its completion read is pending.
Check the captured origin and producing connection before reporting a transport
failure. When both have been replaced, the obsolete read has no result. A
failure from the current connection still reaches the editor, and successful
responses and explicit completion resolution still need their source proofs.

The workspace language bridge is shared by hosts, so initialize cannot establish each querying editor's transform policy. The additive `hick/completion` request captures supported program versions beside the held original item. Standard completion stays on program 2; known inline snippets outside that policy are withheld. Resolve checks the held policy and exact source proof before contacting the child, then shares one expansion budget across variable demand and rendering. [Owned live witnesses](snippet-regex-acceptance.md) exercise negotiated and legacy queries separately.

<ui:copy id="completion-provider-query">
fn superseded_completion_transport(error: &ChildLspError, source_current: bool, child_current: bool) -> bool {
    !source_current && !child_current && matches!(error, ChildLspError::ProcessExited | ChildLspError::Io(_))
}

fn completion_contributor<'a>(
    primary: &Url,
    map: &'a PositionMap,
    origin: &Url,
) -> Option<(&'a str, &'a str)> {
    let owner = map.contributing_documents().into_iter().find(|document| {
        crate::project::source_document_uri(primary, document).as_ref() == Ok(origin)
    })?;
    Some((owner, map.project_source(owner)?))
}

impl HickBackend {
    async fn completion_project(
        &self,
        origin: &Url,
    ) -> Option<(Url, crate::source_identity::SourceRevision)> {
        let documents = self.documents.read().await;
        let source = documents.get(origin).filter(|entry| !entry.preparing)?;
        let mut projects = documents.iter().filter(|(uri, entry)| {
            *uri != origin && entry.project_dependencies.contains(origin)
        });
        let (root, _) = projects.next()?;
        projects
            .next()
            .is_none()
            .then(|| (root.clone(), source.source_revision))
    }

    async fn contributed_completion_target(
        &self,
        root: &Url,
        origin: &Url,
        source_revision: crate::source_identity::SourceRevision,
        caret: Position,
    ) -> Option<(Url, String, Position)> {
        let (source_hash, project_hash) = {
            let documents = self.documents.read().await;
            let entry = documents.get(origin).filter(|entry| {
                !entry.preparing && entry.source_revision == source_revision
            })?;
            let project = documents.get(root).filter(|entry| !entry.preparing)?;
            (entry.source_hash.clone()?, project.source_hash.clone()?)
        };
        let index = self.vfile_index.read().await;
        let mut targets = index.iter().filter_map(|(virtual_uri, mapping)| {
            if &mapping.hick_uri != root || project_hash != mapping.primary_source_hash {
                return None;
            }
            let map = &mapping.position_map;
            let (owner, source) = completion_contributor(root, map, origin)?;
            if diagnostic_source_digest(source) != source_hash {
                return None;
            }
            let (line, column) = map.generated_position_in(owner, caret.line, caret.character)?;
            Some((
                virtual_uri.clone(),
                mapping.language_id.clone(),
                Position::new(line, column),
            ))
        });
        let target = targets.next()?;
        targets.next().is_none().then_some(target)
    }

    pub(super) async fn contributor_caret_target(
        &self,
        origin: &Url,
        caret: Position,
    ) -> Option<(String, (Url, String, Position))> {
        let (project, source_revision) = self.completion_project(origin).await?;
        if !self.await_caret_projection(&project).await {
            return None;
        }
        let revision = self.provider_source_revision().await;
        let target = self
            .contributed_completion_target(&project, origin, source_revision, caret)
            .await?;
        Some((revision, target))
    }

    pub(super) async fn await_caret_projection(&self, origin: &Url) -> bool {
        let (gate, hash) = {
            let documents = self.documents.read().await;
            let Some(entry) = documents.get(origin) else { return false; };
            if !entry.preparing {
                return true;
            }
            (entry.preparation.clone(), entry.source_hash.clone())
        };
        let _preparation = gate.lock().await;
        self.documents.read().await.get(origin).is_some_and(|entry| {
            !entry.preparing && entry.source_hash == hash && Arc::ptr_eq(&entry.preparation, &gate)
        })
    }

    pub(super) async fn provider_completion(
        &self,
        params: CompletionParams,
    ) -> Result<Option<CompletionResponse>> {self.provider_completion_with_programs(params,vec![2]).await
    }
    /// A workspace bridge is shared by hosts. Negotiate on each query, not global initialize.
    pub async fn source_bound_completion(&self,raw:Value)->Result<Option<CompletionResponse>>{
        let object=raw.as_object().ok_or_else(||completion_error("Malformed completion request"))?;
        if object.keys().any(|key|!["textDocument","position","context","workDoneToken","partialResultToken","transform_program_versions"].contains(&key.as_str())){return Err(completion_error("Unsupported completion request fields"))};
        let mut programs=if let Some(raw)=raw.get("transform_program_versions"){let values=raw.as_array().filter(|a|a.len()<=2).ok_or_else(||completion_error("Malformed completion program versions"))?;values.iter().map(|n|n.as_u64().and_then(|n|u32::try_from(n).ok()).ok_or_else(||completion_error("Malformed completion program version"))).collect::<Result<Vec<_>>>()?}else{vec![2]};
        crate::snippet_transform::validate_program_versions(&programs).map_err(completion_error)?;programs.sort_unstable();
        let params=serde_json::from_value(raw).map_err(|_|completion_error("Malformed completion query"))?;
        self.provider_completion_with_programs(params,programs).await
    }
    async fn provider_completion_with_programs(&self,params:CompletionParams,programs:Vec<u32>)->Result<Option<CompletionResponse>>{
        let source = params.text_document_position;
        let origin = source.text_document.uri;
        if !self.await_caret_projection(&origin).await {
            return Ok(None);
        }
        let revision = self.provider_source_revision().await;
        let (revision, (virtual_uri, language, position)) =
            if let Some(target) = self.virtual_target(&origin, source.position).await {
                if target.0 == origin && is_markdown_path(&origin) {
                    (revision, self.virtual_read_target(&origin, source.position).await.unwrap_or(target))
                } else {
                    (revision, target)
                }
            } else if let Some(target) = self.contributor_caret_target(&origin, source.position).await {
                target
            } else if let Some(target) = self.virtual_read_target(&origin, source.position).await {
                (revision, target)
            } else {
                return Ok(None);
            };
        let Some(root) = self.root_of(&virtual_uri).await else {
            return Ok(None);
        };
        let (handle, resolve, triggers) = {
            let dispatcher = self.dispatcher.lock().await;
            let Ok(handle) = dispatcher.get_child(&language, &root) else {
                return Ok(None);
            };
            let resolve = dispatcher
                .server_capabilities(&language, &root)
                .and_then(|caps| caps.pointer("/completionProvider/resolveProvider"))
                .and_then(Value::as_bool)
                == Some(true);
            (
                handle.clone(),
                resolve,
                completion_triggers(dispatcher.server_capabilities(&language, &root)),
            )
        };
        let source_capture = self
            .capture_completion_source(&origin, &virtual_uri, &language)
            .await?;
        self.require_provider_revision(&revision).await?;
        let mut request = json!({"textDocument":{"uri":virtual_uri},"position":position});
        if params.context.as_ref().is_some_and(|context| {
            context.trigger_kind == CompletionTriggerKind::TRIGGER_CHARACTER
                && !context
                    .trigger_character
                    .as_ref()
                    .is_some_and(|character| triggers.contains(character))
        }) {
            return Ok(Some(CompletionResponse::Array(vec![])));
        }
        if let Some(context) = completion_query_context(params.context, &triggers)? {
            request["context"] = context;
        }
        let mut result = match handle.request("textDocument/completion", request).await {
            Ok(result) => result,
            Err(error) => {
                let source_current = self.require_completion_source(&origin, &source_capture).await.is_ok();
                let child_current = self.dispatcher.lock().await.get_child(&language, &root)
                    .is_ok_and(|current| current.same_connection(&handle));
                if superseded_completion_transport(&error, source_current, child_current) {
                    return Ok(None);
                }
                return Err(child_request_error(error));
            }
        };
        self.require_provider_revision(&revision).await?;
        if result.is_null() {
            return Ok(None);
        }
        let index = self.index_snapshot().await;
        let (primary, map) = index
            .get(&uri_key(virtual_uri.as_str()))
            .ok_or_else(|| completion_error("Completion source mapping changed. Request again."))?;
        let items = completion_items(&mut result)?;
        if items.len() > 2048 {
            return Err(completion_error(
                "More than 2,048 completion items. Type a longer prefix.",
            ));
        }
        // Ordinary items and opaque deferred items need no snippet compilation.
        // Only legacy inline snippets are admitted before their edits reach an older host.
        if !programs.contains(&3){let mut admission_budget=crate::snippet::SnippetExpansionBudget::default();let mut syntax_bytes=0usize;let mut allowed=Vec::with_capacity(items.len());for item in items.iter(){let keep=if let Some(syntax)=completion_snippet_syntax(item)?{syntax_bytes=syntax_bytes.checked_add(syntax.len()).filter(|n|*n<=1_048_576).ok_or_else(||completion_error("Completion snippet admission budget exceeded. Type a longer prefix."))?;{let result=crate::snippet::requested_variables_with_programs_and_budget(syntax,&programs,&mut admission_budget);if admission_budget.exhausted(){return Err(completion_error("Completion snippet admission budget exceeded. Type a longer prefix."))};result.is_ok()}}else{true};if keep{allowed.push(item.clone())}};*items=allowed;}
        let prefix = {
            let documents = self.documents.read().await;
            let entry = documents.get(&origin).filter(|entry| source_capture.matches(entry))
                .ok_or_else(|| completion_error("Completion source changed. Request again."))?;
            crate::structural::position_to_byte(&entry.source_text, source.position.line, source.position.character)
                .map(|offset| {
                    let before = &entry.source_text[..offset];
                    let start = before.char_indices().rev().find(|(_, c)| !c.is_alphanumeric() && *c != '_' && *c != '$')
                        .map_or(0, |(index, c)| index + c.len_utf8());
                    before[start..].to_owned()
                }).unwrap_or_default()
        };
        rank_completion_items(items, &prefix);
        let mut offered = std::mem::take(items).into_iter().filter_map(|item| {
            match map_completion_item(&item, primary, map, &origin, position) {
                Ok(mapped) => Some(Ok((item, mapped))),
                Err(_) if map.is_inspection() => None,
                Err(error) => Some(Err(error)),
            }
        }).collect::<Result<Vec<_>>>()?;
        // csharp-ls supplies only bare names initially. Resolve a bounded set
        // of matching callable offers for presentation, never for acceptance.
        if language == "csharp" && resolve {
            let candidates = offered.iter_mut().filter(|(original, _)| {
                matches!(original["kind"].as_u64(), Some(2 | 3 | 4))
                    && original["detail"].as_str().is_none_or(|detail| !detail.contains('('))
                    && completion_prefix_matches(original, &prefix)
            }).take(64);
            futures_util::future::join_all(candidates.map(|(original, mapped)| {
                let handle = handle.clone();
                async move {
                    if let Ok(resolved) = handle.request_with_reply_timeout(
                        "completionItem/resolve", original.clone(), Duration::from_millis(600),
                    ).await {
                        preserve_completion_presentation(original, mapped, &resolved);
                    }
                }
            })).await;
        }
        self.require_provider_revision(&revision).await?;
        self.require_completion_source(&origin, &source_capture)
            .await?;
        let mut held = self.prepared_completions.lock().await;
        for (original, mut mapped) in offered {
            let token = held.items.insert(
                Instant::now(),
                revision.clone(),
                HeldCompletion {
                    original,
                    handle: handle.clone(),
                    resolve,
                    virtual_uri: virtual_uri.clone(),
                    origin: origin.clone(),
                    position,
                    authored_position: source.position,
                    source: source_capture.clone(),
                    programs:programs.clone(),
                    grouped_clipboard_retry: None,
                },
            );
            mapped["data"] = json!({
                "hickory_completion": token,
                "hickory_context": source_capture.proof(&origin),
                "hickory_transform_program_versions": programs,
                "hickory_can_resolve": resolve,
            });
            items.push(mapped);
        }
        drop(held);
        self.require_provider_revision(&revision).await?;
        serde_json::from_value(result)
            .map(Some)
            .map_err(|_| completion_error("Malformed mapped completion response"))
    }
</ui:copy>

## Resolve against the retained original, never caller substitutions

Only the backend token selects a completion. The same held child receives its own semantic original, while eager providers return the retained value without an unsupported resolve RPC. Re-project complete resolved edits against current source mappings and refuse stale/foreign artifacts or provider errors. Resolution never applies edits, executes a command or saves source.

The offered wrapper also carries an exact source hash and opaque document lifetime revision. Versioned editor context must match that held proof before its selection, captured local clock or seed can be used. Expand only reachable variables and charge their actual values; hidden defaults cannot trigger clipboard reads or consume unrelated value budgets. A demanded clipboard retry retains the already resolved child item under a new bounded token, so the original opaque provider payload is sent once and clipboard content never reaches the language child. Denial produces an explicit fallback notice. Every returned plan is still a proposal under the original source and ownership guards.

<ui:copy id="completion-provider-resolve">
    pub(super) async fn resolve_provider_completion(
        &self,
        item: CompletionItem,
    ) -> Result<CompletionItem> {
        let token = item
            .data
            .as_ref()
            .and_then(|data| data.get("hickory_completion"))
            .and_then(Value::as_str)
            .ok_or_else(|| completion_error("Unknown completion. Request completions again."))?;
        let revision = self.provider_source_revision().await;
        let held = self
            .prepared_completions
            .lock()
            .await
            .items
            .get(Instant::now(), token, &revision)
            .ok_or_else(|| {
                completion_error("Completion expired or source changed. Request completions again.")
            })?;
        self.require_completion_source(&held.origin, &held.source)
            .await?;
        let raw_context = item
            .data
            .as_ref()
            .and_then(|data| data.get("hickory_context"))
            .filter(|raw| raw.get("version").is_some());
        if let Some(expected) = &held.grouped_clipboard_retry {
            if !raw_context.is_some_and(|raw| {
                raw.get("clipboard").is_some_and(Value::is_object)
                    && grouped_clipboard_identity(raw) == *expected
            }) {
                return Err(completion_error("Grouped clipboard reply changed its captured context."));
            }
        }
        let editor_context = match raw_context {
            Some(raw) => Some(
                self.read_completion_context(&held.origin, &held.source, raw, held.authored_position)
                    .await?,
            ),
            None => None,
        };
        if let Some(context)=&editor_context {let mut programs=context.transform_program_versions.clone();programs.sort_unstable();if programs!=held.programs{return Err(completion_error("Completion program support changed. Request again."))}}
        if let Some(programs)=item.data.as_ref().and_then(|data|data.get("hickory_transform_program_versions")){if programs!=&json!(held.programs){return Err(completion_error("Foreign completion program policy. Request again."))}}
        let mut original = held.original.clone();
        if held.resolve {
            let resolved = held
                .handle
                .request("completionItem/resolve", original.clone())
                .await
                .map_err(child_request_error)?;
            self.require_provider_revision(&revision).await?;
            self.require_completion_source(&held.origin, &held.source)
                .await?;
            let fields = resolved
                .as_object()
                .ok_or_else(|| completion_error("Provider did not resolve this completion"))?;
            let object = original
                .as_object_mut()
                .ok_or_else(|| completion_error("Malformed held completion"))?;
            for (key, value) in fields {
                object.insert(key.clone(), value.clone());
            }
        }
        let index = self.index_snapshot().await;
        let (primary, map) = index
            .get(&uri_key(held.virtual_uri.as_str()))
            .ok_or_else(|| completion_error("Completion source mapping changed. Request again."))?;
        let mut mapped = map_completion_item(&original, primary, map, &held.origin, held.position)?;
        let mut response_token = token.to_owned();
        let mut context_request = false;
        let mut unavailable = vec![];
        let snippet = if let Some(context) = &editor_context {
            if let Some(syntax) = completion_snippet_syntax(&mapped)? {
                let mut expansion_budget=crate::snippet::SnippetExpansionBudget::default();
                let requested =
                    crate::snippet::requested_variables_with_programs_and_budget(syntax,&context.transform_program_versions,&mut expansion_budget).map_err(completion_error)?;
                let variables = self
                    .completion_variables(&held.origin, &held.source, context, &requested, true,&mut expansion_budget)
                    .await?;
                let requested = crate::snippet::effective_requested_variables_with_programs_and_budget(syntax, &variables,&context.transform_program_versions,&mut expansion_budget)
                    .map_err(completion_error)?;
                let variables = self
                    .completion_variables(&held.origin, &held.source, context, &requested, false,&mut expansion_budget)
                    .await?;
                let plan = crate::snippet::expand_snippet_with_programs_and_budget(syntax, &variables,&context.transform_program_versions,&mut expansion_budget)
                    .map_err(completion_error)?;
                if requested.contains("CLIPBOARD") && context.snapshot.clipboard.is_none() {
                    let mut cached = held.clone();
                    cached.original = original;
                    cached.resolve = false;
                    if context.caret.is_some() {
                        cached.grouped_clipboard_retry = raw_context.map(grouped_clipboard_identity);
                    }
                    response_token = self.prepared_completions.lock().await.items.insert(
                        Instant::now(),
                        revision.clone(),
                        cached,
                    );
                    context_request = true;
                    None
                } else {
                    for name in &requested {
                        if name == "CLIPBOARD" && context.snapshot.clipboard == Some(None)
                            || name.starts_with("CURRENT_") && context.snapshot.date.is_none()
                            || matches!(name.as_str(), "RANDOM" | "RANDOM_HEX" | "UUID")
                                && context.snapshot.random.is_none()
                        {
                            unavailable.push(name.clone())
                        }
                    }
                    Some(plan.metadata(syntax))
                }
            } else {
                None
            }
        } else {
            completion_snippet_data(&mapped, &held.origin, held.position, map)?
        };
        mapped["data"] = json!({"hickory_completion":response_token,"hickory_context":held.source.proof(&held.origin),"hickory_transform_program_versions":held.programs});
        if context_request {
            mapped["data"]["hickory_context_request"] =
                json!({"version":1,"variables":["CLIPBOARD"]});
        }
        if !unavailable.is_empty() {
            mapped["data"]["hickory_context_unavailable"] = json!(unavailable);
        }
        if let Some(snippet) = snippet {
            mapped["data"]["hickory_snippet"] = snippet;
        }
        self.require_completion_source(&held.origin, &held.source)
            .await?;
        self.require_provider_revision(&revision).await?;
        serde_json::from_value(mapped)
            .map_err(|_| completion_error("Malformed resolved completion"))
    }
}
</ui:copy>

## Check defaults, ownership and opaque fields

Focused cases exercise default data overrides and snippet/edit defaults, dedented primary/import coordinates and untouched range-shaped provider data. Foreign owners, cursor-escaping replacements and imports spanning noncontiguous source fragments must refuse.

<ui:copy id="completion-provider-witness">
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn retired_completion_transport_is_quiet_only_for_the_obsolete_capture() {
        let exit = ChildLspError::ProcessExited;
        let broken_pipe = ChildLspError::Io(std::io::Error::from(std::io::ErrorKind::BrokenPipe));
        let provider_error = ChildLspError::JsonRpc { code: -32000, message: "bad completion".into() };
        assert!(superseded_completion_transport(&exit, false, false));
        assert!(superseded_completion_transport(&broken_pipe, false, false));
        assert!(!superseded_completion_transport(&exit, true, true));
        assert!(!superseded_completion_transport(&exit, false, true));
        assert!(!superseded_completion_transport(&exit, true, false));
        assert!(!superseded_completion_transport(&provider_error, false, false));
    }

    #[test]
    fn trigger_context_is_bound_to_the_actual_producing_child_capabilities() {
        let declared = completion_triggers(Some(
            &json!({"completionProvider":{"triggerCharacters":[".","😀","invalid",false]}}),
        ));
        assert_eq!(
            declared,
            std::collections::BTreeSet::from([".".into(), "😀".into()])
        );
        let context = |kind: u32, character: &str| {
            serde_json::from_value(json!({"triggerKind":kind,"triggerCharacter":character}))
                .unwrap()
        };
        assert_eq!(
            completion_query_context(Some(context(2, ".")), &declared).unwrap(),
            Some(json!({"triggerKind":2,"triggerCharacter":"."}))
        );
        assert!(completion_query_context(Some(context(2, ":")), &declared).is_err());
        assert_eq!(
            completion_query_context(Some(context(3, ".")), &declared).unwrap(),
            Some(json!({"triggerKind":3}))
        );
        assert!(completion_query_context(Some(context(99, ".")), &declared).is_err());
        assert!(completion_query_context(None, &declared).unwrap().is_none());
    }
    #[test]
    fn completion_ranking_uses_sort_text_and_retains_equal_import_candidates() {
        let candidates = vec![
            json!({"label":"Duration","sortText":"2","detail":"from library"}),
            json!({"label":"Duration","sortText":"1","detail":"from project"}),
            json!({"label":"Duration","sortText":"1","detail":"from workspace"}),
            json!({"label":"0default","detail":"fallback label"}),
        ];
        let mut ranked = candidates.clone();
        rank_completion_items(&mut ranked, "");
        assert_eq!(
            ranked,
            vec![candidates[3].clone(), candidates[1].clone(), candidates[2].clone(), candidates[0].clone()]
        );

        let mut without_rank = vec![json!({"label":"z"}), json!({"label":"a","sortText":""})];
        let original = without_rank.clone();
        rank_completion_items(&mut without_rank, "");
        assert_eq!(without_rank, original);

        let mut methods = vec![
            json!({"label":"AddKeyedSingleton","sortText":"0"}),
            json!({"label":"AddSingleton","sortText":"2","detail":"(Type serviceType)"}),
            json!({"label":"AddSingleton","sortText":"1","detail":"(TService instance)"}),
            json!({"label":"AddSingletonExtra","sortText":"0"}),
        ];
        rank_completion_items(&mut methods, "AddSingleton");
        assert_eq!(methods[0]["detail"], "(TService instance)");
        assert_eq!(methods[1]["detail"], "(Type serviceType)");
        assert_eq!(methods[2]["label"], "AddSingletonExtra");
        assert_eq!(methods[3]["label"], "AddKeyedSingleton");
    }

    #[test]
    fn csharp_presentation_resolves_signatures_without_admitting_provider_edits() {
        let original = json!({"label":"AddSingleton","kind":2,"insertText":"AddSingleton","data":"held"});
        let mut mapped = original.clone();
        let resolved = json!({"label":"AddSingleton","kind":2,"detail":"AddSingleton(Type serviceType)",
            "documentation":{"value":" (+ 4 generic overloads)\nAdds a service."},
            "insertText":"different", "data":"different"});
        preserve_completion_presentation(&original, &mut mapped, &resolved);
        assert_eq!(mapped["detail"], "AddSingleton(Type serviceType) (+ 4 generic overloads)");
        assert_eq!(mapped["insertText"], original["insertText"]);
        assert_eq!(mapped["data"], original["data"]);
        assert!(completion_prefix_matches(&original, "AddSingleton"));
        assert!(!completion_prefix_matches(&original, "AddKeyed"));
    }

    #[test]
    fn completion_defaults_expand_before_retaining_the_provider_item() {
        let range = json!({"start":{"line":0,"character":0},"end":{"line":0,"character":3}});
        let mut response = json!({"isIncomplete":false,"itemDefaults":{"editRange":range,"insertTextFormat":2,"data":{"provider":"default"}},"items":[{"label":"display","textEditText":"${1:value}","data":{"provider":"specific"}},{"label":"fallback"}]});
        let items = completion_items(&mut response).unwrap();
        assert_eq!(items[0]["textEdit"]["newText"], "${1:value}");
        assert_eq!(items[0]["data"]["provider"], "specific");
        assert_eq!(items[1]["data"]["provider"], "default");
        assert_eq!(items[1]["textEdit"]["range"], range);
        assert_eq!(items[1]["insertTextFormat"], 2);
    }
    #[test]
    fn completion_projection_maps_known_edits_without_rewriting_opaque_data() {
        let origin = Url::parse("file:///book.md").unwrap();
        let map = PositionMap::build(&[crate::virtual_file::VirtualSegment {
            text: "import\nold\n".into(),
            source_span: None,
            source_line: 6,
            source_column: 2,
        }]);
        let original = json!({"label":"new","textEdit":{"range":{"start":{"line":1,"character":0},"end":{"line":1,"character":3}},"newText":"new\nnext"},"additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"import other\n"}],"data":{"range":{"start":{"line":91,"character":0},"end":{"line":91,"character":1}}}});
        let mapped =
            map_completion_item(&original, &origin, &map, &origin, Position::new(1, 2)).unwrap();
        assert_eq!(
            mapped["textEdit"]["range"]["start"],
            json!({"line":6,"character":2})
        );
        assert_eq!(mapped["textEdit"]["newText"], "new\n  next");
        assert_eq!(
            mapped["additionalTextEdits"][0]["range"]["start"]["line"],
            5
        );
        assert_eq!(mapped["data"], original["data"]);
        assert_eq!(original["textEdit"]["range"]["start"]["line"], 1);
        assert!(
            map_completion_item(
                &original,
                &origin,
                &map,
                &Url::parse("file:///other.md").unwrap(),
                Position::new(1, 2)
            )
            .is_err()
        );
    }
    #[test]
    fn literal_fence_completions_map_only_the_open_authored_body() {
        let source = "Title 😀\r\n  ```python exec=\"true\"\r\n  book.pC\r\n  end = 0\r\n  ```\r\n";
        let prepared = crate::fenced_source::FencedReadings::prepare(source).unwrap();
        let map = PositionMap::inspection(&prepared.readings[0], prepared.sources).unwrap();
        let origin = Url::parse("file:///book.md").unwrap();
        let caret = Position::new(0, 7);
        let range = Range::new(Position::new(0, 5), caret);
        let mut item = json!({"label":"priceCents","textEdit":{"range":range,"newText":"priceCents"},
            "additionalTextEdits":[{"range":Range::new(Position::new(0, 0),Position::new(0, 0)), "newText":"import price\r\n"}]});
        let mapped = map_completion_item(&item, &origin, &map, &origin, caret).unwrap();
        assert_eq!(mapped["textEdit"]["range"], json!(Range::new(Position::new(2, 7), Position::new(2, 9))));
        assert_eq!(mapped["additionalTextEdits"][0]["range"]["start"], json!(Position::new(2, 2)));
        assert_eq!(mapped["additionalTextEdits"][0]["newText"], "import price\r\n  ");
        let fallback = map_completion_item(&json!({"label":"priceCents"}), &origin, &map, &origin, caret).unwrap();
        assert_eq!(fallback["textEdit"], mapped["textEdit"]);
        assert!(map.source_edit_range(range).is_none());
        assert!(map_completion_item(&item, &origin, &map, &Url::parse("file:///other.md").unwrap(), caret).is_err());
        item["additionalTextEdits"][0]["range"] = json!(Range::new(Position::new(2, 0), Position::new(2, 0)));
        assert!(map_completion_item(&item, &origin, &map, &origin, caret).is_err());
        item.as_object_mut().unwrap().remove("additionalTextEdits");
        item["textEdit"]["newText"] = json!("priceCents\r\n  ```");
        assert!(map_completion_item(&item, &origin, &map, &origin, caret).is_err());
    }
    #[test]
    fn completion_ranges_cannot_escape_the_cursor_or_swallow_source_fragments() {
        let origin = Url::parse("file:///book.md").unwrap();
        let map = PositionMap::build(&[
            crate::virtual_file::VirtualSegment {
                text: "old\n".into(),
                source_span: None,
                source_line: 1,
                source_column: 0,
            },
            crate::virtual_file::VirtualSegment {
                text: "next\n".into(),
                source_span: None,
                source_line: 10,
                source_column: 0,
            },
        ]);
        let base = json!({"label":"new","textEdit":{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":3}},"newText":"new"}});
        assert!(map_completion_item(&base, &origin, &map, &origin, Position::new(1, 1)).is_err());
        let mut crossing = base.clone();
        crossing["additionalTextEdits"] = json!([{"range":{"start":{"line":0,"character":0},"end":{"line":1,"character":3}},"newText":"replacement"}]);
        assert!(
            map_completion_item(&crossing, &origin, &map, &origin, Position::new(0, 1)).is_err()
        );
        let mut backwards = base;
        backwards["textEdit"] = json!({"insert":{"start":{"line":0,"character":0},"end":{"line":0,"character":3}},"replace":{"start":{"line":0,"character":0},"end":{"line":0,"character":2}},"newText":"replacement"});
        assert!(
            map_completion_item(&backwards, &origin, &map, &origin, Position::new(0, 1)).is_err()
        );
    }
}
</ui:copy>

## Expand only the resolved authored snippet

Expand after exact source projection and authored indentation so field positions describe the text the host will actually insert. Rebuild versioned metadata from the held provider item; provider-supplied metadata is never authoritative. File and line variables use the authored identity and mapped cursor. Other recognized but unavailable variables use defaults or empty text; unknown names remain editable. Unsupported syntax refuses this chosen completion without applying imports. Full snippet advertisement remains disabled until host field editing is integrated.

<ui:copy id="completion-provider-snippet-wire">
fn completion_snippet_syntax(item: &Value) -> Result<Option<&str>> {
    if item.get("insertTextFormat").and_then(Value::as_u64) != Some(2) {
        return Ok(None);
    }
    let syntax = item
        .get("textEdit")
        .and_then(|edit| edit.get("newText"))
        .or_else(|| item.get("insertText"))
        .or_else(|| item.get("label"))
        .and_then(Value::as_str)
        .ok_or_else(|| completion_error("Missing snippet insertion text"))?;
    Ok(Some(syntax))
}
fn completion_snippet_data(
    item: &Value,
    origin: &Url,
    position: Position,
    map: &PositionMap,
) -> Result<Option<Value>> {
    let Some(syntax) = completion_snippet_syntax(item)? else {
        return Ok(None);
    };
    let mut variables: std::collections::BTreeMap<String, Option<String>> = [
        "TM_SELECTED_TEXT",
        "TM_CURRENT_LINE",
        "TM_CURRENT_WORD",
        "TM_LINE_INDEX",
        "TM_LINE_NUMBER",
        "TM_FILENAME",
        "TM_FILENAME_BASE",
        "TM_DIRECTORY",
        "TM_FILEPATH",
        "RELATIVE_FILEPATH",
        "WORKSPACE_NAME",
        "WORKSPACE_FOLDER",
        "CLIPBOARD",
        "CURRENT_YEAR",
        "CURRENT_YEAR_SHORT",
        "CURRENT_MONTH",
        "CURRENT_MONTH_NAME",
        "CURRENT_MONTH_NAME_SHORT",
        "CURRENT_DATE",
        "CURRENT_DAY_NAME",
        "CURRENT_DAY_NAME_SHORT",
        "CURRENT_HOUR",
        "CURRENT_MINUTE",
        "CURRENT_SECOND",
        "CURRENT_SECONDS_UNIX",
        "CURRENT_TIMEZONE_OFFSET",
        "RANDOM",
        "RANDOM_HEX",
        "UUID",
        "BLOCK_COMMENT_START",
        "BLOCK_COMMENT_END",
        "LINE_COMMENT",
    ]
    .into_iter()
    .map(|name| (name.into(), None))
    .collect();
    if let Ok(path) = origin.to_file_path() {
        for (name, value) in [
            ("TM_FILEPATH", Some(path.as_path())),
            ("TM_DIRECTORY", path.parent()),
        ] {
            if let Some(value) = value.and_then(|path| path.to_str()) {
                variables.insert(name.into(), Some(value.into()));
            }
        }
        for (name, value) in [
            ("TM_FILENAME", path.file_name()),
            ("TM_FILENAME_BASE", path.file_stem()),
        ] {
            if let Some(value) = value.and_then(|value| value.to_str()) {
                variables.insert(name.into(), Some(value.into()));
            }
        }
    }
    if let Some((_, range)) = map.source_edit_range(Range::new(position, position)) {
        variables.insert("TM_LINE_INDEX".into(), Some(range.start.line.to_string()));
        variables.insert(
            "TM_LINE_NUMBER".into(),
            Some((u64::from(range.start.line) + 1).to_string()),
        );
    }
    let plan = crate::snippet::expand_snippet(syntax, &variables).map_err(completion_error)?;
    Ok(Some(
        json!({"version":1,"syntax":syntax,"text":plan.text,"fields":plan.fields.into_iter().map(|field|json!({"id":field.id,"parent":field.parent,"index":field.index,"from":field.from,"to":field.to,"choices":field.choices})).collect::<Vec<_>>()}),
    ))
}
#[cfg(test)]
mod snippet_wire_tests {
    use super::*;
    #[test]
    fn resolved_snippet_metadata_uses_authored_coordinates_and_never_provider_metadata() {
        let item = json!({"label":"function","insertTextFormat":2,"insertText":"${1:😀 value} = $1; ${TM_FILENAME} ${TM_LINE_NUMBER}$0","data":{"hickory_snippet":{"text":"forged"}}});
        let plan = completion_snippet_data(
            &item,
            &Url::parse("file:///work/a%20file.py").unwrap(),
            Position::new(2, 1),
            &PositionMap::identity(4),
        )
        .unwrap()
        .unwrap();
        assert_eq!(plan["text"], "😀 value = 😀 value; a file.py 3");
        assert_eq!(plan["fields"][0]["to"], 8);
        assert_eq!(plan["syntax"], item["insertText"]);
        let unsupported =
            json!({"label":"unsupported","insertTextFormat":2,"insertText":"${1/x/y/}"});
        assert!(
            completion_snippet_data(
                &unsupported,
                &Url::parse("file:///a.py").unwrap(),
                Position::new(0, 0),
                &PositionMap::identity(4)
            )
            .is_err()
        );
    }
}
</ui:copy>

<ui:file path="crates/hick-lsp/src/backend/completions.rs"><ui:paste select="#completion-provider-context"/><ui:paste select="#completion-provider-defaults"/><ui:paste select="#completion-provider-projection"/><ui:paste select="#completion-provider-query"/><ui:paste select="#completion-provider-resolve"/><ui:paste select="#completion-provider-witness"/><ui:paste select="#completion-provider-snippet-wire"/></ui:file>
</ui:doc>
