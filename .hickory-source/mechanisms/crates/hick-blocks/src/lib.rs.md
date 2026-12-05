<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-blocks/src/lib.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-5260198b0a7b"></a>
## `crates/hick-blocks/src/lib.rs`

Related contracts: [Trace conversation passages without confusing context with support](../../../../guarantees/agent/an-answer-in-the-agent-pane-has-ribbons/contract.md), [Cell formatting keeps numbers numeric](../../../../guarantees/authoring/cell-formatting-keeps-numbers-numeric/contract.md), [Apply repository exclusions when seeding execution inputs](../../../../guarantees/execution/a-volume-carries-what-the-repository-carries/contract.md), [An Action Is Asked Of The Element, And Carried Out By The Host](../../../../guarantees/language/an-action-is-asked-of-the-element/contract.md), [An Element Is Declared Once](../../../../guarantees/language/an-element-is-declared-once/contract.md).

<a id="f-5260198b0a7b-AttrSpec"></a>
### `AttrSpec`

The element registry.
A `.md` document is text plus namespaced tags, and the vocabulary of
those tags used to be declared nowhere: about fifty names matched as
string literals across the crates, four kinds in the block model the app
draws, six on the editor's card rail, twenty in the editor's own parser,
sixty-two in the Insert menu. Adding one element touched all of them.
This crate is the one place an element is declared. An [`Element`] says
what its tag is called, which attributes it takes, how it **renders** —
from a parsed tag and whatever facts a run produced, to one [`Block`] a
component draws — and which **actions** it answers. A [`Registry`] holds
the elements and walks a document into its blocks.
Three things it is not:
- **Not a parser.** `hick-lang` decides what is a tag. The registry only
decides what a tag *means* once parsed, and a tag it does not know is
drawn as nothing, exactly as before.
- **Not a runtime.** Rendering reads facts; it never produces them. What
a cell's transcript is comes from the pipeline, behind `Executor`, and
arrives here as context. An action may *ask* for a run; it does not
perform one.
- **Not opinionated about the facts.** The context an element renders
from is a type parameter, `Cx`, chosen by whoever builds the registry:
the pipeline crate hands its run results, a lens hands whatever it
views. The registry itself depends on the parser and nothing else.
A block is `{kind, span, ...props}`: `kind` names the component that
draws it (the same string on both sides of the wire), `span` is the
tag's byte span in the source — bytes, because provenance is
byte-precise and nothing here changes that — and the props are whatever
the element chose to say. See `docs/specs/freeform/the-minimal-core.md`.

<storycode:copy id="f-5260198b0a7b-AttrSpec">
//! The element registry.
//!
//! A `.md` document is text plus namespaced tags, and the vocabulary of
//! those tags used to be declared nowhere: about fifty names matched as
//! string literals across the crates, four kinds in the block model the app
//! draws, six on the editor's card rail, twenty in the editor's own parser,
//! sixty-two in the Insert menu. Adding one element touched all of them.
//!
//! This crate is the one place an element is declared. An [`Element`] says
//! what its tag is called, which attributes it takes, how it **renders** —
//! from a parsed tag and whatever facts a run produced, to one [`Block`] a
//! component draws — and which **actions** it answers. A [`Registry`] holds
//! the elements and walks a document into its blocks.
//!
//! Three things it is not:
//!
//! - **Not a parser.** `hick-lang` decides what is a tag. The registry only
//!   decides what a tag *means* once parsed, and a tag it does not know is
//!   drawn as nothing, exactly as before.
//! - **Not a runtime.** Rendering reads facts; it never produces them. What
//!   a cell's transcript is comes from the pipeline, behind `Executor`, and
//!   arrives here as context. An action may *ask* for a run; it does not
//!   perform one.
//! - **Not opinionated about the facts.** The context an element renders
//!   from is a type parameter, `Cx`, chosen by whoever builds the registry:
//!   the pipeline crate hands its run results, a lens hands whatever it
//!   views. The registry itself depends on the parser and nothing else.
//!
//! A block is `{kind, span, ...props}`: `kind` names the component that
//! draws it (the same string on both sides of the wire), `span` is the
//! tag's byte span in the source — bytes, because provenance is
//! byte-precise and nothing here changes that — and the props are whatever
//! the element chose to say. See `docs/specs/freeform/the-minimal-core.md`.

use std::collections::BTreeMap;

use hick_lang::{HickDocument, HickNode, HickTag};
use serde::Serialize;
use serde_json::{Map, Value};

/// One attribute an element accepts.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
pub struct AttrSpec {
    pub name: &'static str,
    pub required: bool,
    /// What the attribute means, in a sentence.
    pub doc: &'static str,
}

</storycode:copy>
<a id="f-5260198b0a7b-impl-AttrSpec"></a>
### `impl-AttrSpec`

<storycode:copy id="f-5260198b0a7b-impl-AttrSpec">
impl AttrSpec {
    pub const fn required(name: &'static str, doc: &'static str) -> Self {
        Self {
            name,
            required: true,
            doc,
        }
    }

    pub const fn optional(name: &'static str, doc: &'static str) -> Self {
        Self {
            name,
            required: false,
            doc,
        }
    }
}

</storycode:copy>
<a id="f-5260198b0a7b-AttributeError"></a>
### `AttributeError`

A structural error in an element's opening tag.
This is deliberately owned by the element vocabulary, rather than by a
particular renderer or executor: a misspelled attribute must mean the
same thing in the editor, `hick run`, and a CI-only lint.

<storycode:copy id="f-5260198b0a7b-AttributeError">
/// A structural error in an element's opening tag.
///
/// This is deliberately owned by the element vocabulary, rather than by a
/// particular renderer or executor: a misspelled attribute must mean the
/// same thing in the editor, `hick run`, and a CI-only lint.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct AttributeError {
    pub element: String,
    pub attribute: String,
    /// Byte span of the attribute name (not its value).
    pub span: (usize, usize),
}

</storycode:copy>
<a id="f-5260198b0a7b-impl-std-fmt-Display-for-AttributeError"></a>
### `impl-std::fmt::Display for AttributeError`

<storycode:copy id="f-5260198b0a7b-impl-std-fmt-Display-for-AttributeError">
impl std::fmt::Display for AttributeError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(
            f,
            "<hick:{}> does not accept attribute `{}`",
            self.element, self.attribute
        )?;
        if let Some(allowed) = accepted_attributes(&self.element) {
            write!(f, "; allowed: {}", allowed.join(", "))?;
        }
        Ok(())
    }
}

</storycode:copy>
<a id="f-5260198b0a7b-impl-std-error-Error-for-AttributeError"></a>
### `impl-std::error::Error for AttributeError`

<storycode:copy id="f-5260198b0a7b-impl-std-error-Error-for-AttributeError">
impl std::error::Error for AttributeError {}

</storycode:copy>
<a id="f-5260198b0a7b-accepted_attributes"></a>
### `accepted_attributes`

Attributes accepted by each built-in hick element.
The vocabulary is intentionally permissive about *elements* it does not
know: a document can carry a future extension without an older download
declaring its ordinary text broken. Once an element is known, however,
every attribute is a contract; silently ignoring a typo is never useful.
Keep this table at the parser/registry seam so every host can ask the same
question without pulling in an executor or a UI.

Notebook execution declares its language, selected table inputs and published table ID at this shared validation boundary. Accept those exact attributes before either execution or weaving; retain typo rejection for neighboring names. The execution DAG separately validates Python support, selectors and cycles.

<storycode:copy id="f-5260198b0a7b-accepted_attributes">
/// Attributes accepted by each built-in hick element.
///
/// The vocabulary is intentionally permissive about *elements* it does not
/// know: a document can carry a future extension without an older download
/// declaring its ordinary text broken. Once an element is known, however,
/// every attribute is a contract; silently ignoring a typo is never useful.
/// Keep this table at the parser/registry seam so every host can ask the same
/// question without pulling in an executor or a UI.
fn accepted_attributes(element: &str) -> Option<&'static [&'static str]> {
    Some(match element {
        "doc" => &["xmlns:hick", "weave", "volume", "volatile"],
        "session" => &[
            "xmlns:hick",
            "start",
            "doc",
            "source",
            "session",
            "cwd",
            "branch",
            "harness-version",
            "title",
        ],
        "container" => &["name", "image", "network", "mount"],
        "volume" => &["name", "path", "from", "read", "write", "input", "output"],
        "allow" => &["container", "read", "write"],
        "fork" => &["name", "from", "to", "container", "image"],
        "exec" => &[
            "language",
            "tables",
            "table",
            "container",
            "image",
            "mount",
            "timeout",
            "show",
            "freeze",
            "id",
            "output",
            "cmd",
            "after",
        ],
        "agent" => &["model", "timeout", "freeze", "id", "output", "max-turns"],
        "script" => &[
            "container",
            "image",
            "mount",
            "timeout",
            "show",
            "freeze",
            "id",
            "output",
        ],
        "file" => &[
            "path",
            "language",
            "from",
            "class",
            "id",
            "volatile",
            "after",
            "executable",
        ],
        "patch" => &["id", "after"],
        "project" => &["sources", "exclude", "entry"],
        "scope" => &["id", "after"],
        "entry" => &["id", "after", "path", "kind", "encoding", "executable"],
        "copy" | "cut" => &["id", "class", "select", "distinct", "separator"],
        "paste" => &["select", "separator", "min", "max", "distinct"],
        "expect" => &["match"],
        "transform" => &["select", "instruct", "from", "wrote", "cites", "model"],
        "check" => &[
            "claim", "against", "from", "cites", "instruct", "wrote", "model",
        ],
        "when" => &["test", "feature", "when"],
        "feature" => &[
            "name",
            "description",
            "requires",
            "conflicts_with",
            "exclusive_group",
        ],
        "var" => &["name", "value"],
        "needs" => &["bin", "for"],
        "capture" => &["at", "of", "when", "condition", "max"],
        "sample" => &["path", "from", "to", "caption"],
        "ingested" => &["key", "from", "hash", "sha256", "at", "files", "skipped"],
        "output" => &["output-for", "hash", "input-hash", "exit", "skipped"],
        "diagram" => &["renderer", "asserts", "verify-topology"],
        "table" => &[
            "path",
            "delimiter",
            "header",
            "language",
            "formats",
            "class",
            "id",
        ],
        "claim" => &["standing", "cites", "id", "class"],
        "private" => &[],
        "upstream" => &["path", "file"],
        "verify" => &["select", "from"],
        "substitute" => &["pattern", "value"],
        "val" => &["name", "value"],
        "exclude" => &["select"],
        // Session record vocabulary.
        "user" => &[
            "id",
            "turn",
            "parent",
            "parent-side",
            "goal",
            "provider",
            "model",
            "at",
            "interrupts",
        ],
        "assistant" => &["turn", "parent", "model", "at", "message"],
        "tool" => &["name", "call"],
        "tool-result" => &["id", "name", "call", "ok", "at"],
        "read" => &["file", "lines", "sha256", "commit"],
        "wrote" => &["file", "lines", "hashes", "sha256-lines"],
        "context" => &["kind", "at"],
        "observation" => &["id", "source", "exit"],
        "action" => &["lang"],
        "usage" => &[
            "turn",
            "scope",
            "input",
            "cache-write",
            "cache-read",
            "output",
            "cost-usd",
        ],
        "transcript" => &["id", "format"],
        "reasoning" | "input" | "next" => &[],
        _ => return None,
    })
}

</storycode:copy>
<a id="f-5260198b0a7b-attribute_errors"></a>
### `attribute_errors`

Find every misspelled attribute on known elements in `doc`.

<storycode:copy id="f-5260198b0a7b-attribute_errors">
/// Find every misspelled attribute on known elements in `doc`.
pub fn attribute_errors(source: &str, doc: &HickDocument) -> Vec<AttributeError> {
    fn walk(source: &str, nodes: &[HickNode], out: &mut Vec<AttributeError>) {
        for node in nodes {
            let HickNode::Tag(tag) = node else { continue };
            if let Some(allowed) = accepted_attributes(&tag.name) {
                for (attribute, span) in attribute_name_spans(source, tag) {
                    if !allowed.contains(&attribute.as_str()) {
                        out.push(AttributeError {
                            element: tag.name.clone(),
                            attribute,
                            span,
                        });
                    }
                }
            }
            walk(source, &tag.children, out);
        }
    }
    let mut out = Vec::new();
    walk(source, &doc.nodes, &mut out);
    out
}

</storycode:copy>
<a id="f-5260198b0a7b-attribute_name_spans"></a>
### `attribute_name_spans`

Attribute-name byte spans, recovered from the parser's opening-tag span.
`HickTag` deliberately keeps attributes as pairs; source spans belong to
diagnostics, not to the runtime AST, so this small scanner mirrors the
parser only at the opening-tag boundary.

<storycode:copy id="f-5260198b0a7b-attribute_name_spans">
/// Attribute-name byte spans, recovered from the parser's opening-tag span.
/// `HickTag` deliberately keeps attributes as pairs; source spans belong to
/// diagnostics, not to the runtime AST, so this small scanner mirrors the
/// parser only at the opening-tag boundary.
fn attribute_name_spans(source: &str, tag: &HickTag) -> Vec<(String, (usize, usize))> {
    let Some(span) = tag.source_span else {
        return Vec::new();
    };
    let bytes = source.as_bytes();
    let mut pos = span.start;
    while pos < span.end && bytes[pos] != b':' {
        pos += 1;
    }
    while pos < span.end && !matches!(bytes[pos], b' ' | b'\t' | b'\n' | b'\r' | b'>' | b'/') {
        pos += 1;
    }
    let mut out = Vec::new();
    while pos < span.end {
        while pos < span.end && matches!(bytes[pos], b' ' | b'\t' | b'\n' | b'\r') {
            pos += 1;
        }
        if pos >= span.end || matches!(bytes[pos], b'>' | b'/') {
            break;
        }
        let start = pos;
        while pos < span.end
            && !matches!(
                bytes[pos],
                b'=' | b' ' | b'\t' | b'\n' | b'\r' | b'>' | b'/'
            )
        {
            pos += 1;
        }
        if start == pos {
            break;
        }
        let name = source[start..pos].to_string();
        out.push((name, (start, pos)));
        while pos < span.end && matches!(bytes[pos], b' ' | b'\t' | b'\n' | b'\r') {
            pos += 1;
        }
        if pos < span.end && bytes[pos] == b'=' {
            pos += 1;
            while pos < span.end && matches!(bytes[pos], b' ' | b'\t' | b'\n' | b'\r') {
                pos += 1;
            }
            if pos < span.end && matches!(bytes[pos], b'\'' | b'\"') {
                let quote = bytes[pos];
                pos += 1;
                while pos < span.end && bytes[pos] != quote {
                    pos += 1;
                }
                pos = (pos + 1).min(span.end);
            }
        }
    }
    out
}

</storycode:copy>
<a id="f-5260198b0a7b-Block"></a>
### `Block`

One block the app draws: the component's name, where in the source it
comes from, and what the element chose to say about it.
Serialises flat — `{"kind": …, "span": [a, b], …props}` — which is the
shape the app has always read.

<storycode:copy id="f-5260198b0a7b-Block">
/// One block the app draws: the component's name, where in the source it
/// comes from, and what the element chose to say about it.
///
/// Serialises flat — `{"kind": …, "span": [a, b], …props}` — which is the
/// shape the app has always read.
#[derive(Debug, Clone, PartialEq)]
pub struct Block {
    pub kind: String,
    /// Byte span of the source this block stands for.
    pub span: (usize, usize),
    pub props: Map<String, Value>,
}

</storycode:copy>
<a id="f-5260198b0a7b-impl-Block"></a>
### `impl-Block`

<storycode:copy id="f-5260198b0a7b-impl-Block">
impl Block {
    /// A block with no props yet; add them with [`Block::with`].
    pub fn new(kind: impl Into<String>, span: (usize, usize)) -> Self {
        Self {
            kind: kind.into(),
            span,
            props: Map::new(),
        }
    }

    /// Set one prop. A `None` value is left out rather than written as
    /// `null`, so a reader can test presence.
    pub fn with(mut self, key: impl Into<String>, value: impl Serialize) -> Self {
        match serde_json::to_value(value) {
            Ok(Value::Null) => {}
            Ok(v) => {
                self.props.insert(key.into(), v);
            }
            Err(_) => {}
        }
        self
    }

    /// Read one prop back.
    pub fn prop(&self, key: &str) -> Option<&Value> {
        self.props.get(key)
    }

    /// Read one string prop back.
    pub fn str_prop(&self, key: &str) -> Option<&str> {
        self.props.get(key).and_then(Value::as_str)
    }
}

</storycode:copy>
<a id="f-5260198b0a7b-impl-Serialize-for-Block"></a>
### `impl-Serialize for Block`

<storycode:copy id="f-5260198b0a7b-impl-Serialize-for-Block">
impl Serialize for Block {
    fn serialize<S: serde::Serializer>(&self, serializer: S) -> Result<S::Ok, S::Error> {
        use serde::ser::SerializeMap;
        let mut map = serializer.serialize_map(Some(self.props.len() + 2))?;
        map.serialize_entry("kind", &self.kind)?;
        map.serialize_entry("span", &[self.span.0, self.span.1])?;
        for (k, v) in &self.props {
            map.serialize_entry(k, v)?;
        }
        map.end()
    }
}

</storycode:copy>
<a id="f-5260198b0a7b-Descend"></a>
### `Descend`

Which of a tag's children the walk visits after rendering it.

<storycode:copy id="f-5260198b0a7b-Descend">
/// Which of a tag's children the walk visits after rendering it.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Descend {
    /// Every child, in order — a `when` gate, a `file` whose nested cells
    /// are blocks of their own.
    All,
    /// No child: the element's content is its own.
    None,
    /// Only the children whose tag name is in the list, and their subtrees.
    /// An `exec` renders as a cell and then shows the files it `ingested`.
    Named(&'static [&'static str]),
}

</storycode:copy>
<a id="f-5260198b0a7b-Element"></a>
### `Element`

An element: one tag name, declared once.
`Cx` is whatever the registry's owner renders from — run results,
a commit, nothing. The trait says nothing about it.

<storycode:copy id="f-5260198b0a7b-Element">
/// An element: one tag name, declared once.
///
/// `Cx` is whatever the registry's owner renders from — run results,
/// a commit, nothing. The trait says nothing about it.
pub trait Element<Cx>: Send + Sync {
    /// The tag name, without prefix: `"exec"`, `"file"`.
    fn name(&self) -> &'static str;

    /// The component that draws this element's block. Defaults to the tag
    /// name; an element whose block is drawn by another element's
    /// component says so here.
    fn kind(&self) -> &'static str {
        self.name()
    }

    /// The attributes this element accepts.
    fn attributes(&self) -> &'static [AttrSpec] {
        &[]
    }

    /// What this tag looks like as a block, or `None` to draw nothing —
    /// a declaration, a gate, a fragment somebody else pastes.
    fn render(&self, tag: &HickTag, cx: &Cx) -> Option<Block>;

    /// Which children the walk visits after this tag.
    fn descend(&self) -> Descend {
        Descend::None
    }

    /// The actions this element answers, by name.
    fn actions(&self) -> &'static [&'static str] {
        &[]
    }

    /// The provenance this element declares about its block. The default
    /// declares none.
    fn links(&self, _tag: &HickTag, _cx: &Cx) -> Vec<Link> {
        Vec::new()
    }

    /// Answer one action. The default answers none.
    fn act(
        &self,
        action: &str,
        _tag: &HickTag,
        _cx: &Cx,
        _body: Value,
    ) -> Result<ActionOutcome, ActionError> {
        Err(ActionError::Unknown {
            element: self.name(),
            action: action.to_string(),
        })
    }
}

</storycode:copy>
<a id="f-5260198b0a7b-ActionOutcome"></a>
### `ActionOutcome`

What an action came to.
An element never runs anything and never writes the document; it
*asks*. The host that owns the registry — the server, the CLI — carries
the request out with the machinery it already has, so a cell's `run`
goes through the same `Executor` and the same run record as the Run
button always did.

<storycode:copy id="f-5260198b0a7b-ActionOutcome">
/// What an action came to.
///
/// An element never runs anything and never writes the document; it
/// *asks*. The host that owns the registry — the server, the CLI — carries
/// the request out with the machinery it already has, so a cell's `run`
/// goes through the same `Executor` and the same run record as the Run
/// button always did.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(tag = "outcome", rename_all = "kebab-case")]
pub enum ActionOutcome {
    /// A plain answer.
    Answer { value: Value },
    /// Run these cells (by the ids their blocks carry), or the whole
    /// document when empty.
    Run { cells: Vec<String> },
    /// Replace this byte span of the source with this text.
    Edit {
        span: (usize, usize),
        replacement: String,
    },
}

</storycode:copy>
<a id="f-5260198b0a7b-Family"></a>
### `Family`

Which kind of provenance a link is. Kept apart on purpose — see
`docs/specs/freeform/three-provenances.md`: lineage is derived from the
weave, context from the session record, declared is what a block says
about itself — and never drawn alike.

<storycode:copy id="f-5260198b0a7b-Family">
/// Which kind of provenance a link is. Kept apart on purpose — see
/// `docs/specs/freeform/three-provenances.md`: lineage is derived from the
/// weave, context from the session record, declared is what a block says
/// about itself — and never drawn alike.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Family {
    Lineage,
    Context,
    Declared,
}

</storycode:copy>
<a id="f-5260198b0a7b-LinkTarget"></a>
### `LinkTarget`

Where a link's far end is: a path in the open folder, and lines in it
when the record has them.

<storycode:copy id="f-5260198b0a7b-LinkTarget">
/// Where a link's far end is: a path in the open folder, and lines in it
/// when the record has them.
#[derive(Debug, Clone, PartialEq, Eq, Serialize)]
pub struct LinkTarget {
    pub path: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub lines: Option<(usize, usize)>,
}

</storycode:copy>
<a id="f-5260198b0a7b-Link"></a>
### `Link`

One provenance connection an element declares about its own block: from
a byte span of this document to a place in another (or the same) file.
An element says what it *knows*: a `read` knows the file it showed the
model, a `wrote` knows the lines it left, an assistant's prose knows what
it pointed at. What is drawn, and how, is the overlay's; what is true is
the element's, which is why this is declared beside `render` rather than
derived somewhere that has to know every element.

<storycode:copy id="f-5260198b0a7b-Link">
/// One provenance connection an element declares about its own block: from
/// a byte span of this document to a place in another (or the same) file.
///
/// An element says what it *knows*: a `read` knows the file it showed the
/// model, a `wrote` knows the lines it left, an assistant's prose knows what
/// it pointed at. What is drawn, and how, is the overlay's; what is true is
/// the element's, which is why this is declared beside `render` rather than
/// derived somewhere that has to know every element.
#[derive(Debug, Clone, PartialEq, Eq, Serialize)]
pub struct Link {
    pub family: Family,
    /// Byte span of the source this link starts from.
    pub span: (usize, usize),
    pub to: LinkTarget,
    /// What the link means, in one sentence, for the hover.
    pub title: String,
}

</storycode:copy>
<a id="f-5260198b0a7b-ActionError"></a>
### `ActionError`

<storycode:copy id="f-5260198b0a7b-ActionError">
/// Why an action was not carried out.
#[derive(Debug, thiserror::Error)]
pub enum ActionError {
    #[error("<hick:{element}> has no action '{action}'")]
    Unknown {
        element: &'static str,
        action: String,
    },
    #[error("{0}")]
    Refused(String),
    #[error(transparent)]
    Failed(#[from] Box<dyn std::error::Error + Send + Sync>),
}

</storycode:copy>
<a id="f-5260198b0a7b-ElementDescription"></a>
### `ElementDescription`

What a registry says about one element, for anything that needs the
vocabulary without the code: an Insert menu, a completion list, docs.

<storycode:copy id="f-5260198b0a7b-ElementDescription">
/// What a registry says about one element, for anything that needs the
/// vocabulary without the code: an Insert menu, a completion list, docs.
#[derive(Debug, Clone, Serialize)]
pub struct ElementDescription {
    pub name: &'static str,
    pub kind: &'static str,
    pub attributes: &'static [AttrSpec],
    pub actions: &'static [&'static str],
}

</storycode:copy>
<a id="f-5260198b0a7b-TextRenderer"></a>
### `TextRenderer`

Renders a document's prose — the text between tags — to a block, or to
nothing.

<storycode:copy id="f-5260198b0a7b-TextRenderer">
/// Renders a document's prose — the text between tags — to a block, or to
/// nothing.
pub type TextRenderer<Cx> = Box<dyn Fn(&str, (usize, usize), &Cx) -> Option<Block> + Send + Sync>;

</storycode:copy>
<a id="f-5260198b0a7b-Registry"></a>
### `Registry`

The elements, by tag name, and the walk that turns a document into
blocks.

<storycode:copy id="f-5260198b0a7b-Registry">
/// The elements, by tag name, and the walk that turns a document into
/// blocks.
pub struct Registry<Cx> {
    elements: BTreeMap<&'static str, Box<dyn Element<Cx>>>,
    text: Option<TextRenderer<Cx>>,
}

</storycode:copy>
<a id="f-5260198b0a7b-impl-Default-for-Registry-Cx"></a>
### `impl-Default for Registry<Cx>`

<storycode:copy id="f-5260198b0a7b-impl-Default-for-Registry-Cx">
impl<Cx> Default for Registry<Cx> {
    fn default() -> Self {
        Self::new()
    }
}

</storycode:copy>
<a id="f-5260198b0a7b-impl-Registry-Cx"></a>
### `impl-Registry<Cx>`

<storycode:copy id="f-5260198b0a7b-impl-Registry-Cx">
impl<Cx> Registry<Cx> {
    pub fn new() -> Self {
        Self {
            elements: BTreeMap::new(),
            text: None,
        }
    }

    /// Declare an element. Declaring a name twice is a programming error
    /// and panics: two answers to "what is `<hick:exec>`" is the bug this
    /// crate exists to make impossible.
    pub fn register(&mut self, element: impl Element<Cx> + 'static) -> &mut Self {
        let name = element.name();
        if self.elements.insert(name, Box::new(element)).is_some() {
            panic!("element <hick:{name}> registered twice");
        }
        self
    }

    /// How the text between tags renders. Without one, prose is skipped.
    pub fn text(&mut self, renderer: TextRenderer<Cx>) -> &mut Self {
        self.text = Some(renderer);
        self
    }

    pub fn get(&self, name: &str) -> Option<&dyn Element<Cx>> {
        self.elements.get(name).map(|e| e.as_ref())
    }

    /// Every element, in name order.
    pub fn describe(&self) -> Vec<ElementDescription> {
        self.elements
            .values()
            .map(|e| ElementDescription {
                name: e.name(),
                kind: e.kind(),
                attributes: e.attributes(),
                actions: e.actions(),
            })
            .collect()
    }

    /// The document as blocks, in source order. The root tag of a wrapped
    /// document is not a block; its children are.
    pub fn blocks(&self, doc: &HickDocument, cx: &Cx) -> Vec<Block> {
        let mut out = Vec::new();
        self.walk(&doc.nodes, cx, &mut out);
        out
    }

    /// Every link every element declares, in source order, following the
    /// same descent the block walk does.
    pub fn links(&self, doc: &HickDocument, cx: &Cx) -> Vec<Link> {
        let mut out = Vec::new();
        self.walk_links(&doc.nodes, cx, &mut out);
        out
    }

    fn walk_links(&self, nodes: &[HickNode], cx: &Cx, out: &mut Vec<Link>) {
        for node in nodes {
            let HickNode::Tag(tag) = node else { continue };
            let Some(element) = self.get(&tag.name) else {
                continue;
            };
            out.extend(element.links(tag, cx));
            match element.descend() {
                Descend::All => self.walk_links(&tag.children, cx, out),
                Descend::None => {}
                Descend::Named(names) => {
                    for child in tag.child_tags() {
                        if names.contains(&child.name.as_str()) {
                            self.walk_links(&child.children, cx, out);
                        }
                    }
                }
            }
        }
    }

    fn walk(&self, nodes: &[HickNode], cx: &Cx, out: &mut Vec<Block>) {
        for node in nodes {
            match node {
                HickNode::Text(text, span) => {
                    if let Some(render) = &self.text
                        && let Some(block) =
                            render(text, span.map(|s| (s.start, s.end)).unwrap_or((0, 0)), cx)
                    {
                        out.push(block);
                    }
                }
                HickNode::Tag(tag) => {
                    let Some(element) = self.get(&tag.name) else {
                        continue;
                    };
                    if let Some(block) = element.render(tag, cx) {
                        out.push(block);
                    }
                    match element.descend() {
                        Descend::All => self.walk(&tag.children, cx, out),
                        Descend::None => {}
                        Descend::Named(names) => {
                            for child in tag.child_tags() {
                                if names.contains(&child.name.as_str()) {
                                    self.walk(&child.children, cx, out);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    /// Answer an action on the tag that starts at `at` (a byte offset).
    ///
    /// Addressed by span rather than by ordinal so that an action lands on
    /// the block a person pointed at even after a block is inserted above
    /// it — the same reason the editor keys its rendered blocks by mapped
    /// position.
    pub fn act(
        &self,
        doc: &HickDocument,
        at: usize,
        action: &str,
        cx: &Cx,
        body: Value,
    ) -> Result<ActionOutcome, ActionError> {
        let Some(tag) = find_tag_at(&doc.nodes, at) else {
            return Err(ActionError::Refused(format!(
                "no element starts at byte {at} of this document"
            )));
        };
        let Some(element) = self.get(&tag.name) else {
            return Err(ActionError::Refused(format!(
                "<hick:{}> at byte {at} is not an element this registry knows",
                tag.name
            )));
        };
        element.act(action, tag, cx, body)
    }
}

</storycode:copy>
<a id="f-5260198b0a7b-find_tag_at"></a>
### `find_tag_at`

<storycode:copy id="f-5260198b0a7b-find_tag_at">
fn find_tag_at(nodes: &[HickNode], at: usize) -> Option<&HickTag> {
    for node in nodes {
        if let HickNode::Tag(tag) = node {
            if tag.source_span.is_some_and(|s| s.start == at) {
                return Some(tag);
            }
            if let Some(found) = find_tag_at(&tag.children, at) {
                return Some(found);
            }
        }
    }
    None
}

</storycode:copy>
<a id="f-5260198b0a7b-attr"></a>
### `attr`

<storycode:copy id="f-5260198b0a7b-attr">
/// The value of one attribute, owned.
pub fn attr(tag: &HickTag, name: &str) -> Option<String> {
    tag.get_attribute(name).map(str::to_string)
}

</storycode:copy>
<a id="f-5260198b0a7b-span_of"></a>
### `span_of`

The tag's opening span as `(start, end)`, or `(0, 0)` for a tag built
by hand.

<storycode:copy id="f-5260198b0a7b-span_of">
/// The tag's opening span as `(start, end)`, or `(0, 0)` for a tag built
/// by hand.
pub fn span_of(tag: &HickTag) -> (usize, usize) {
    tag.source_span.map(|s| (s.start, s.end)).unwrap_or((0, 0))
}

</storycode:copy>
<a id="f-5260198b0a7b-tests"></a>
### `tests`

<storycode:copy id="f-5260198b0a7b-tests">
#[cfg(test)]
mod tests {
    use super::*;

    struct Note;
    impl Element<()> for Note {
        fn name(&self) -> &'static str {
            "note"
        }
        fn attributes(&self) -> &'static [AttrSpec] {
            const ATTRS: &[AttrSpec] = &[AttrSpec::required("id", "the note's name")];
            ATTRS
        }
        fn render(&self, tag: &HickTag, _: &()) -> Option<Block> {
            Some(Block::new("note", span_of(tag)).with("id", attr(tag, "id")))
        }
        fn descend(&self) -> Descend {
            Descend::All
        }
        fn actions(&self) -> &'static [&'static str] {
            &["shout"]
        }
        fn act(
            &self,
            action: &str,
            tag: &HickTag,
            _: &(),
            _: Value,
        ) -> Result<ActionOutcome, ActionError> {
            match action {
                "shout" => Ok(ActionOutcome::Answer {
                    value: Value::String(tag.text_content().to_uppercase()),
                }),
                other => Err(ActionError::Unknown {
                    element: "note",
                    action: other.to_string(),
                }),
            }
        }
    }

    struct Gate;
    impl Element<()> for Gate {
        fn name(&self) -> &'static str {
            "gate"
        }
        fn render(&self, _: &HickTag, _: &()) -> Option<Block> {
            None
        }
        fn descend(&self) -> Descend {
            Descend::Named(&["inner"])
        }
    }

    struct Inner;
    impl Element<()> for Inner {
        fn name(&self) -> &'static str {
            "inner"
        }
        fn render(&self, _: &HickTag, _: &()) -> Option<Block> {
            None
        }
        fn descend(&self) -> Descend {
            Descend::All
        }
    }

    fn registry() -> Registry<()> {
        let mut r = Registry::new();
        r.register(Note).register(Gate).register(Inner);
        r.text(Box::new(|text, span, _| {
            (!text.trim().is_empty()).then(|| Block::new("prose", span).with("text", text.trim()))
        }));
        r
    }

    #[test]
    fn explicit_notebook_table_inputs_and_outputs_are_valid_attributes() {
        let source =
            r#"<hick:exec language="python" tables="Orders" table="Summary">pass</hick:exec>"#;
        assert!(attribute_errors(source, &hick_lang::parse(source).unwrap()).is_empty());
        let typo = source.replace("tables=", "tablez=");
        assert_eq!(
            attribute_errors(&typo, &hick_lang::parse(&typo).unwrap())[0].attribute,
            "tablez"
        );
    }
    #[test]
    fn a_block_serialises_flat() {
        let block = Block::new("note", (3, 9))
            .with("id", "a")
            .with("missing", None::<String>);
        let json = serde_json::to_value(&block).unwrap();
        assert_eq!(
            json,
            serde_json::json!({"kind": "note", "span": [3, 9], "id": "a"})
        );
    }

    #[test]
    fn an_unknown_attribute_is_reported_at_its_name() {
        let source = "<hick:paste from=\"#test1\" />";
        let doc = hick_lang::parse(source).unwrap();
        assert_eq!(
            attribute_errors(source, &doc),
            vec![AttributeError {
                element: "paste".to_string(),
                attribute: "from".to_string(),
                span: (12, 16),
            }]
        );
    }

    #[test]
    fn generated_transcript_and_session_metadata_are_valid_but_typos_are_not() {
        let source = r#"<hick:doc><hick:transcript id="meeting" format="vtt">WEBVTT</hick:transcript></hick:doc>"#;
        let doc = hick_lang::parse(source).unwrap();
        assert!(attribute_errors(source, &doc).is_empty());
        let source = r#"<hick:session start="now" doc="note.md"><hick:user id="in0" turn="t" provider="test" model="model">hi</hick:user><hick:usage turn="0" input="2" cache-write="0" cache-read="0" output="1" cost-usd="0.1"/></hick:session>"#;
        let doc = hick_lang::parse(source).unwrap();
        assert!(attribute_errors(source, &doc).is_empty());
        let typo = source.replace("cache-read=", "cache-raed=");
        let doc = hick_lang::parse(&typo).unwrap();
        let errors = attribute_errors(&typo, &doc);
        assert_eq!(errors.len(), 1);
        assert_eq!(errors[0].attribute, "cache-raed");
    }

    #[test]
    fn a_table_formula_language_is_a_known_attribute() {
        // Guarantee: docs/guarantees/authoring/cell-formatting-keeps-numbers-numeric.md
        let source = "<hick:table language=\"python\" formats=\"B2:USD\">a,b\n1,2</hick:table>";
        let doc = hick_lang::parse(source).unwrap();
        assert!(attribute_errors(source, &doc).is_empty());
    }

    #[test]
    fn volume_inputs_are_valid_but_misspelled_inputs_are_rejected() {
        // docs/guarantees/execution/a-volume-carries-what-the-repository-carries.md
        for source in [
            "<hick:volume name=\"src\" input=\".\" />",
            "<hick:volume name=\"src\" input=\".\" output=\".\" />",
        ] {
            let doc = hick_lang::parse(source).unwrap();
            assert!(attribute_errors(source, &doc).is_empty());
        }
        let source = "<hick:volume name=\"src\" imput=\".\" />";
        let doc = hick_lang::parse(source).unwrap();
        let errors = attribute_errors(source, &doc);
        assert_eq!(errors.len(), 1);
        assert_eq!(errors[0].attribute, "imput");
    }

    #[test]
    fn the_walk_renders_known_tags_and_prose_and_skips_the_rest() {
        let doc = hick_lang::parse("hello\n<hick:note id=\"a\">x</hick:note>\n<hick:other/>\nbye")
            .unwrap();
        let blocks = registry().blocks(&doc, &());
        let kinds: Vec<&str> = blocks.iter().map(|b| b.kind.as_str()).collect();
        assert_eq!(kinds, vec!["prose", "note", "prose", "prose"]);
        assert_eq!(blocks[1].str_prop("id"), Some("a"));
        assert_eq!(blocks[1].span, (6, 24));
    }

    #[test]
    fn descent_is_the_elements_choice() {
        let doc = hick_lang::parse(
            "<hick:gate><hick:inner><hick:note id=\"in\"/></hick:inner><hick:note id=\"out\"/></hick:gate>",
        )
        .unwrap();
        let blocks = registry().blocks(&doc, &());
        let ids: Vec<&str> = blocks.iter().filter_map(|b| b.str_prop("id")).collect();
        assert_eq!(ids, vec!["in"], "only the named child is entered");
    }

    #[test]
    fn an_action_is_addressed_by_span_and_answered_by_the_element() {
        let doc = hick_lang::parse("x\n<hick:note id=\"a\">quiet</hick:note>").unwrap();
        let r = registry();
        let answer = r.act(&doc, 2, "shout", &(), Value::Null).unwrap();
        assert_eq!(
            answer,
            ActionOutcome::Answer {
                value: Value::String("QUIET".into())
            }
        );
        assert_eq!(
            serde_json::to_value(&answer).unwrap(),
            serde_json::json!({"outcome": "answer", "value": "QUIET"})
        );
        let err = r.act(&doc, 2, "whisper", &(), Value::Null).unwrap_err();
        assert_eq!(err.to_string(), "<hick:note> has no action 'whisper'");
        let err = r.act(&doc, 0, "shout", &(), Value::Null).unwrap_err();
        assert!(err.to_string().contains("no element starts at byte 0"));
    }

    struct Cites;
    impl Element<()> for Cites {
        fn name(&self) -> &'static str {
            "cites"
        }
        fn render(&self, tag: &HickTag, _: &()) -> Option<Block> {
            Some(Block::new("cites", span_of(tag)))
        }
        fn links(&self, tag: &HickTag, _: &()) -> Vec<Link> {
            vec![Link {
                family: Family::Declared,
                span: span_of(tag),
                to: LinkTarget {
                    path: attr(tag, "file").unwrap_or_default(),
                    lines: Some((1, 2)),
                },
                title: "says so".into(),
            }]
        }
    }

    #[test]
    fn an_element_declares_its_own_links_and_the_walk_collects_them() {
        let mut r: Registry<()> = Registry::new();
        r.register(Cites).register(Gate).register(Inner);
        let doc = hick_lang::parse(
            "<hick:cites file=\"a.md\"/>\n<hick:gate><hick:inner><hick:cites file=\"b.md\"/></hick:inner></hick:gate>",
        )
        .unwrap();
        let links = r.links(&doc, &());
        let paths: Vec<&str> = links.iter().map(|l| l.to.path.as_str()).collect();
        assert_eq!(paths, vec!["a.md", "b.md"]);
        assert_eq!(links[0].family, Family::Declared);
        assert_eq!(links[0].span, (0, "<hick:cites file=\"a.md\"/>".len()));
        assert_eq!(
            serde_json::to_value(&links[0]).unwrap()["family"],
            "declared"
        );
    }

    #[test]
    fn describe_lists_the_vocabulary() {
        let described = registry().describe();
        let names: Vec<&str> = described.iter().map(|d| d.name).collect();
        assert_eq!(names, vec!["gate", "inner", "note"]);
        assert_eq!(described[2].attributes[0].name, "id");
        assert_eq!(described[2].actions, &["shout"]);
    }

    #[test]
    #[should_panic(expected = "registered twice")]
    fn registering_a_name_twice_is_refused() {
        let mut r: Registry<()> = Registry::new();
        r.register(Note).register(Note);
    }
}
</storycode:copy>

### Assemble `crates/hick-blocks/src/lib.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-blocks/src/lib.rs"><storycode:paste select="#f-5260198b0a7b-AttrSpec"/><storycode:paste select="#f-5260198b0a7b-impl-AttrSpec"/><storycode:paste select="#f-5260198b0a7b-AttributeError"/><storycode:paste select="#f-5260198b0a7b-impl-std-fmt-Display-for-AttributeError"/><storycode:paste select="#f-5260198b0a7b-impl-std-error-Error-for-AttributeError"/><storycode:paste select="#f-5260198b0a7b-accepted_attributes"/><storycode:paste select="#f-5260198b0a7b-attribute_errors"/><storycode:paste select="#f-5260198b0a7b-attribute_name_spans"/><storycode:paste select="#f-5260198b0a7b-Block"/><storycode:paste select="#f-5260198b0a7b-impl-Block"/><storycode:paste select="#f-5260198b0a7b-impl-Serialize-for-Block"/><storycode:paste select="#f-5260198b0a7b-Descend"/><storycode:paste select="#f-5260198b0a7b-Element"/><storycode:paste select="#f-5260198b0a7b-ActionOutcome"/><storycode:paste select="#f-5260198b0a7b-Family"/><storycode:paste select="#f-5260198b0a7b-LinkTarget"/><storycode:paste select="#f-5260198b0a7b-Link"/><storycode:paste select="#f-5260198b0a7b-ActionError"/><storycode:paste select="#f-5260198b0a7b-ElementDescription"/><storycode:paste select="#f-5260198b0a7b-TextRenderer"/><storycode:paste select="#f-5260198b0a7b-Registry"/><storycode:paste select="#f-5260198b0a7b-impl-Default-for-Registry-Cx"/><storycode:paste select="#f-5260198b0a7b-impl-Registry-Cx"/><storycode:paste select="#f-5260198b0a7b-find_tag_at"/><storycode:paste select="#f-5260198b0a7b-attr"/><storycode:paste select="#f-5260198b0a7b-span_of"/><storycode:paste select="#f-5260198b0a7b-tests"/></storycode:file>

</storycode:doc>
