<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-dap/src/session.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-3c41c22e0551"></a>
## `crates/hick-dap/src/session.rs`

Related contracts: [A Breakpoint Can Carry A Condition](../../../../guarantees/debugging/a-breakpoint-can-carry-a-condition/contract.md), [A Breakpoint That Is Not Bound Yet Is Not Refused](../../../../guarantees/debugging/a-breakpoint-that-is-not-bound-yet-is-not-refused/contract.md), [A Plain File Has The Same Debugger A Document Has](../../../../guarantees/debugging/a-plain-file-has-the-same-debugger/contract.md), [Use the adapter’s transport and the current measured language support](../../../../guarantees/debugging/an-adapter-that-listens-is-connected-to/contract.md), [An Adapter That Runs On A Second Connection Is Followed](../../../../guarantees/debugging/an-adapter-that-runs-on-a-second-connection-is-followed/contract.md), [A `hick:file` Is A Generated File However Deeply It Is Nested](../../../../guarantees/editor-intelligence/a-file-block-is-a-file-however-deeply-it-is-nested/contract.md).

<a id="f-3c41c22e0551-source_breakpoints"></a>
### `source_breakpoints`

A debug session over one cell: breakpoints, stepping, and evaluation.
Everything a caller needs is here, in document coordinates. The three
surfaces above this — the app, `<hick:capture>`, and the MCP tools — differ
only in who calls it and whether anything is written down.
## Coordinates
A breakpoint is set on a line of the `.md` document; the adapter needs a
line in the generated file. A stack frame comes back in the generated file
and has to be shown on the document's line. That mapping already exists —
it is what makes the language server work — so this uses it rather than a
second one that could disagree.
## What a session may not do
Write. Not to the document, not to the transcripts, not to the outputs.
The scratch workdir a session runs in is discarded when it ends. Stepping
is a read of a running program, and the only thing in this product that
writes a document is a run or a person.

<storycode:copy id="f-3c41c22e0551-source_breakpoints">
//! A debug session over one cell: breakpoints, stepping, and evaluation.
//!
//! Everything a caller needs is here, in document coordinates. The three
//! surfaces above this — the app, `<hick:capture>`, and the MCP tools — differ
//! only in who calls it and whether anything is written down.
//!
//! ## Coordinates
//!
//! A breakpoint is set on a line of the `.md` document; the adapter needs a
//! line in the generated file. A stack frame comes back in the generated file
//! and has to be shown on the document's line. That mapping already exists —
//! it is what makes the language server work — so this uses it rather than a
//! second one that could disagree.
//!
//! ## What a session may not do
//!
//! Write. Not to the document, not to the transcripts, not to the outputs.
//! The scratch workdir a session runs in is discarded when it ends. Stepping
//! is a read of a running program, and the only thing in this product that
//! writes a document is a run or a person.

use std::collections::HashMap;
#[cfg(test)]
use std::path::Path;
use std::path::PathBuf;
use std::sync::Arc;
use std::time::Duration;

use anyhow::{Context, Result, bail};
use serde::{Deserialize, Serialize};
use serde_json::{Value, json};
use tokio::sync::{broadcast, mpsc};

use crate::adapter::Adapter;
use crate::protocol::Event;
</storycode:copy>
<a id="f-3c41c22e0551-private_capture_session"></a>
### `private_capture_session`

<storycode:copy id="f-3c41c22e0551-private_capture_session">
#[path = "private_capture_session.rs"]
mod private_capture_session;
#[path = "source_breakpoints.rs"]
mod source_breakpoints;
</storycode:copy>
<a id="f-3c41c22e0551-Capabilities"></a>
### `Capabilities`

What this adapter can actually do, read from its `initialize` reply.
Every control the UI offers is gated on one of these. A button that is
present and silently does nothing is worse than one that is absent.

<storycode:copy id="f-3c41c22e0551-Capabilities">
/// What this adapter can actually do, read from its `initialize` reply.
///
/// Every control the UI offers is gated on one of these. A button that is
/// present and silently does nothing is worse than one that is absent.
#[derive(Debug, Clone, Default, Serialize, Deserialize, PartialEq, Eq)]
pub struct Capabilities {
    /// The engine supports scope-bound reading of positive adapter source references.
    /// An individual provider can still refuse the content request explicitly.
    #[serde(default)]
    pub source_content: bool,
    /// The engine can query DAP's base scopes/variables for a selected frame.
    /// Individual adapter reads may still refuse and remain explicit failures.
    #[serde(default)]
    pub frame_locals: bool,
    /// A source-guarded temporary breakpoint implements primary-source run-to.
    #[serde(default)]
    pub run_to: bool,
    #[serde(default)]
    pub force_step_over: bool,
    #[serde(default)]
    pub force_run_to: bool,
    #[serde(default)]
    pub function_breakpoints: bool,
    pub conditional_breakpoints: bool,
    pub hit_conditional_breakpoints: bool,
    pub log_points: bool,
    pub set_variable: bool,
    #[serde(default)]
    pub set_expression: bool,
    /// Drop frame — re-enter the current function from its first line. The
    /// honest 80% of "step back": it re-runs rather than rewinds, so side
    /// effects already performed stay performed.
    pub restart_frame: bool,
    pub step_in_targets: bool,
    /// Move the instruction pointer within the current frame — Python's
    /// `jump`, "set next statement" elsewhere. The OTHER way backwards, and
    /// the one debugpy has: where `restartFrame` re-enters a function from
    /// the top, this goes to any line in the frame, including an earlier one.
    /// Both re-run rather than rewind; neither undoes a side effect.
    pub goto_targets: bool,
    /// True reverse execution. Almost no adapter has it; the UI greys the
    /// control rather than offering one that fails.
    pub step_back: bool,
    pub terminate_threads: bool,
    #[serde(default)]
    pub exception_info: bool,
    #[serde(default)]
    pub exception_filter_options: bool,
    #[serde(default)]
    pub module_inventory: bool,
    #[serde(default)]
    pub modules_request: bool,
    #[serde(default)]
    pub disassemble: bool,
    #[serde(default)]
    pub expression_completions: bool,
    pub exception_filters: Vec<ExceptionFilter>,
}
</storycode:copy>
<a id="f-3c41c22e0551-ExceptionFilter"></a>
### `ExceptionFilter`

<storycode:copy id="f-3c41c22e0551-ExceptionFilter">
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct ExceptionFilter {
    pub id: String,
    pub label: String,
}
</storycode:copy>
<a id="f-3c41c22e0551-impl-Capabilities"></a>
### `impl-Capabilities`

<storycode:copy id="f-3c41c22e0551-impl-Capabilities">
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct ExceptionFilterOption {
    pub filter_id: String,
    pub condition: String,
}

#[derive(Clone, Default)]
pub struct ExceptionSelection {
    pub filters: Vec<String>,
    pub options: Vec<ExceptionFilterOption>,
}

impl Capabilities {
    fn from_initialize(body: &Value) -> Self {
        let flag = |name: &str| body.get(name).and_then(Value::as_bool).unwrap_or(false);
        Self {
            frame_locals: true,
            source_content: true,
            run_to: true,
            force_step_over: false,
            force_run_to: false,
            function_breakpoints: flag("supportsFunctionBreakpoints"),
            conditional_breakpoints: flag("supportsConditionalBreakpoints"),
            hit_conditional_breakpoints: flag("supportsHitConditionalBreakpoints"),
            log_points: flag("supportsLogPoints"),
            set_variable: flag("supportsSetVariable"),
            set_expression: flag("supportsSetExpression"),
            restart_frame: flag("supportsRestartFrame"),
            step_in_targets: flag("supportsStepInTargetsRequest"),
            goto_targets: flag("supportsGotoTargetsRequest"),
            step_back: flag("supportsStepBack"),
            terminate_threads: flag("supportsTerminateThreadsRequest"),
            exception_info: flag("supportsExceptionInfoRequest"),
            exception_filter_options: flag("supportsExceptionFilterOptions"),
            module_inventory: true,
            modules_request: flag("supportsModulesRequest"),
            disassemble: flag("supportsDisassembleRequest"),
            expression_completions: flag("supportsCompletionsRequest"),
            exception_filters: body
                .get("exceptionBreakpointFilters")
                .and_then(Value::as_array)
                .map(|filters| {
                    filters
                        .iter()
                        .filter_map(|f| {
                            Some(ExceptionFilter {
                                id: f.get("filter")?.as_str()?.to_string(),
                                label: f.get("label")?.as_str()?.to_string(),
                            })
                        })
                        .collect()
                })
                .unwrap_or_default(),
        }
    }
}
</storycode:copy>
<a id="f-3c41c22e0551-Breakpoint"></a>
### `Breakpoint`

A breakpoint, in the document's own coordinates.

<storycode:copy id="f-3c41c22e0551-Breakpoint">
/// A breakpoint, in the document's own coordinates.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Breakpoint {
    /// 0-based line in the `.md` document.
    pub line: u32,
    /// Stop only when this is true, in the debuggee's language.
    #[serde(default)]
    pub condition: Option<String>,
    /// Stop only on the Nth hit (`">5"`, `"%3"` — the adapter's own syntax).
    #[serde(default)]
    pub hit_condition: Option<String>,
    /// Log and continue instead of stopping. What a capture uses when the
    /// adapter supports it: the same effect in one round trip rather than
    /// three.
    #[serde(default)]
    pub log_message: Option<String>,
}
</storycode:copy>
<a id="f-3c41c22e0551-SourceBreakpoints"></a>
### `SourceBreakpoints`

A breakpoint set in a source other than the session's entry document.

<storycode:copy id="f-3c41c22e0551-SourceBreakpoints">
/// A breakpoint set in a source other than the session's entry document.
pub struct SourceBreakpoints {
    pub source: String,
    /// Required by guarded UI startup; trusted internal callers may omit it.
    pub source_hash: Option<String>,
    pub document: PathBuf,
    pub breakpoints: Vec<Breakpoint>,
}
</storycode:copy>
<a id="f-3c41c22e0551-BreakpointStatus"></a>
### `BreakpointStatus`

<storycode:copy id="f-3c41c22e0551-BreakpointStatus">
/// What came back when a breakpoint was set.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct BreakpointStatus {
    pub line: u32,
    /// Whether the adapter has bound this line — see [`BindState`], and note
    /// that it has three answers rather than two.
    pub state: BindState,
    #[serde(default)]
    pub message: Option<String>,
    /// The document line the adapter actually bound it to, when that is not
    /// the line that was asked for.
    ///
    /// Adapters slide a breakpoint down to the nearest line that can hold one
    /// — a blank line, a comment, or a docstring becomes the statement after
    /// it. Silently keeping the requested line makes the gutter disagree with
    /// where the program stops, and makes a `<hick:capture>` on a docstring
    /// look like a breakpoint that never fires.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub moved_to: Option<u32>,
}
</storycode:copy>
<a id="f-3c41c22e0551-BindState"></a>
### `BindState`

Whether a breakpoint is bound, and the reason a bool was not enough.
`setBreakpoints` answers `verified: false` for two situations DAP does not
distinguish, and this product had been reading both as "will never bind":
* **debugpy** verifies while answering, so `false` really is a refusal.
* **netcoredbg** answers every breakpoint `false` with "The breakpoint is
pending and will be resolved when debugging starts", binds it when the
module loads, and says so in a `breakpoint` **event**. Verified on
2026-08-27 by stopping a real C# program on a breakpoint that had been
reported unverified (`crates/hick-dap/tests/live_session_csharp.rs`).
Reading the adapter's message text would tell them apart and is refused:
it is a string another project owns. What is used instead is what DAP
actually states — an unconfirmed breakpoint is unconfirmed, not doomed —
so the only certain refusal is the one made here, before the adapter is
asked at all.

<storycode:copy id="f-3c41c22e0551-BindState">
/// Whether a breakpoint is bound, and the reason a bool was not enough.
///
/// `setBreakpoints` answers `verified: false` for two situations DAP does not
/// distinguish, and this product had been reading both as "will never bind":
///
/// * **debugpy** verifies while answering, so `false` really is a refusal.
/// * **netcoredbg** answers every breakpoint `false` with "The breakpoint is
///   pending and will be resolved when debugging starts", binds it when the
///   module loads, and says so in a `breakpoint` **event**. Verified on
///   2026-08-27 by stopping a real C# program on a breakpoint that had been
///   reported unverified (`crates/hick-dap/tests/live_session_csharp.rs`).
///
/// Reading the adapter's message text would tell them apart and is refused:
/// it is a string another project owns. What is used instead is what DAP
/// actually states — an unconfirmed breakpoint is unconfirmed, not doomed —
/// so the only certain refusal is the one made here, before the adapter is
/// asked at all.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum BindState {
    /// The adapter confirmed this line. The program will stop here.
    Bound,
    /// The adapter has not confirmed it yet. Usual for a compiled language,
    /// where nothing can be bound until the module is loaded — and the
    /// honest word for "we do not know", which is what DAP has said so far.
    Pending,
    /// There is nothing here to stop on, and no adapter was asked. The one
    /// case this product can be certain about: a document line that maps to
    /// no generated code at all.
    Refused,
}
</storycode:copy>
<a id="f-3c41c22e0551-impl-BindState"></a>
### `impl-BindState`

<storycode:copy id="f-3c41c22e0551-impl-BindState">
impl BindState {
    /// Whether the program will definitely not stop here.
    pub fn is_refused(self) -> bool {
        self == BindState::Refused
    }

    /// Whether the adapter has confirmed it.
    pub fn is_bound(self) -> bool {
        self == BindState::Bound
    }
}
</storycode:copy>
<a id="f-3c41c22e0551-stopped_from"></a>
### `stopped_from`

<storycode:copy id="f-3c41c22e0551-stopped_from">
/// Read a `stopped` event body.
fn stopped_from(body: &Value) -> Stopped {
    Stopped {
        reason: body
            .get("reason")
            .and_then(Value::as_str)
            .unwrap_or("?")
            .into(),
        thread_id: body
            .get("threadId")
            .and_then(Value::as_i64)
            .filter(|id| i32::try_from(*id).is_ok())
            .unwrap_or(0),
        thread_id_known: body
            .get("threadId")
            .and_then(Value::as_i64)
            .is_some_and(|id| i32::try_from(id).is_ok()),
        all_threads_stopped: body
            .get("allThreadsStopped")
            .and_then(Value::as_bool)
            .unwrap_or(false),
        description: body
            .get("description")
            .and_then(Value::as_str)
            .map(str::to_string),
        text: body.get("text").and_then(Value::as_str).map(str::to_string),
    }
}
</storycode:copy>
<a id="f-3c41c22e0551-stack_frame"></a>
### `stack_frame`

<storycode:copy id="f-3c41c22e0551-stack_frame">
#[path = "stack_frame.rs"]
mod stack_frame;
</storycode:copy>
<a id="f-3c41c22e0551-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-3c41c22e0551-use_declaration">
pub use stack_frame::Frame;
</storycode:copy>
### Admit a bounded reported thread observation

Thread identities are protocol integers, not array positions or truthy counters. Keep valid zero/negative handles and require each reported identity exactly once before the host can select a stack.

<storycode:copy id="debug-thread-observations">
/// One adapter-reported thread. Names and identities are observations, not
/// evidence that every thread is paused or that a source revision is current.
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct Thread {
    pub id: i64,
    pub name: String,
}

fn decode_threads(body: &Value) -> Result<Vec<Thread>> {
    let threads: Vec<Thread> = serde_json::from_value(
        body.get("threads")
            .cloned()
            .context("Adapter returned no thread list")?,
    )
    .context("Adapter returned a malformed thread list")?;
    let mut ids = std::collections::HashSet::new();
    if threads.len() > 4096
        || threads.iter().any(|thread| {
            i32::try_from(thread.id).is_err() || thread.name.len() > 4096 || !ids.insert(thread.id)
        })
    {
        bail!("Adapter thread list has invalid, duplicate or excessive identities");
    }
    Ok(threads)
}
</storycode:copy>

### Check thread identity and refusal boundaries

The cases retain report order and exact names, distinguish a valid empty report from unavailable data, and reject malformed, duplicate or excessive identities before any UI mutation.

<storycode:copy id="debug-thread-observation-tests">
#[cfg(test)]
#[test]
fn thread_lists_retain_adapter_identity_and_refuse_ambiguous_values() {
    let threads =
        decode_threads(&json!({"threads":[{"id":7,"name":"worker λ"},{"id":2,"name":"main"}]}))
            .unwrap();
    assert_eq!(
        threads,
        [
            Thread {
                id: 7,
                name: "worker λ".into()
            },
            Thread {
                id: 2,
                name: "main".into()
            }
        ]
    );
    assert!(decode_threads(&json!({"threads":[]})).unwrap().is_empty());
    assert_eq!(
        decode_threads(&json!({"threads":[{"id":0,"name":"zero"},{"id":-1,"name":"negative"}]}))
            .unwrap()
            .iter()
            .map(|entry| entry.id)
            .collect::<Vec<_>>(),
        [0, -1]
    );
    for body in [
        json!({}),
        json!({"threads":null}),
        json!({"threads":[{"id":7,"name":"a"},{"id":7,"name":"b"}]}),
        json!({"threads":[{"id":true,"name":"boolean"}]}),
        json!({"threads":[{"id":1.5,"name":"fraction"}]}),
        json!({"threads":[{"id":2147483648i64,"name":"outside protocol identity range"}]}),
        json!({"threads":[{"id":1,"name":"x".repeat(4097)}]}),
        json!({"threads":(1..=4097).map(|id| json!({"id":id,"name":"worker"})).collect::<Vec<_>>()}),
    ] {
        assert!(decode_threads(&body).is_err(), "accepted {body}");
    }
}
</storycode:copy>

<a id="f-3c41c22e0551-Variable"></a>
### Retain a reported variable value

A value retains its adapter reference for optional expansion; text alone never supplies a container reference.

<storycode:copy id="f-3c41c22e0551-Variable">
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Variable {
    pub name: String,
    pub value: String,
    #[serde(default)]
    pub type_name: Option<String>,
    /// Non-zero when this value has children to expand, lazily.
    #[serde(default)]
    pub variables_reference: i64,
    /// Positive adapter container from the variables response, when writable.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub writable_container: Option<i64>,
}
</storycode:copy>
<a id="f-3c41c22e0551-Exit"></a>
### `Exit`

How the debuggee ended.
DAP splits the end across two events: `exited` carries the exit code and
`terminated` merely says it is over. Adapters send either, both, in either
order — so the code stays optional even once the end itself is certain.

<storycode:copy id="f-3c41c22e0551-Exit">
/// How the debuggee ended.
///
/// DAP splits the end across two events: `exited` carries the exit code and
/// `terminated` merely says it is over. Adapters send either, both, in either
/// order — so the code stays optional even once the end itself is certain.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
pub struct Exit {
    pub code: Option<i64>,
}
</storycode:copy>
<a id="f-3c41c22e0551-Stopped"></a>
### `Stopped`

A disassembly read starts at the adapter’s opaque instruction reference and
asks for a fixed window. Normalize only the display fields so the UI can show
addresses and symbols without interpreting references as addresses.

<storycode:copy id="f-3c41c22e0551-Stopped">
const MODULE_LIMIT: usize = 512;

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct DebugModule {
    pub name: String,
    pub path: Option<String>,
    pub version: Option<String>,
    pub symbol_status: Option<String>,
    pub symbol_file: Option<String>,
}

#[derive(Debug, Serialize, Deserialize)]
pub struct ModuleInventory {
    pub modules: Vec<DebugModule>,
    pub snapshot: bool,
    pub truncated: bool,
}

#[derive(Debug, Serialize, Deserialize)]
pub struct DisassembledInstruction {
    pub address: String,
    pub instruction: String,
    pub symbol: Option<String>,
    pub bytes: Option<String>,
}

#[derive(Debug, Serialize, Deserialize, PartialEq, Eq)]
pub struct ExpressionCompletion {
    pub label: String,
    pub text: String,
    pub start: usize,
    pub length: usize,
    pub selection_start: usize,
    pub selection_length: usize,
}

fn utf16_boundary(text: &str, offset: usize) -> bool {
    let mut units = 0;
    for ch in text.chars() {
        if units >= offset { break; }
        units += ch.len_utf16();
    }
    units == offset
}

fn decode_expression_completions(body: &Value, draft: &str, cursor: usize) -> Result<Vec<ExpressionCompletion>> {
    let rows = body.get("targets").and_then(Value::as_array)
        .context("The adapter omitted expression suggestions")?;
    Ok(rows.iter().take(64).filter_map(|row| {
        let label = row.get("label")?.as_str()?;
        let text = row.get("text").and_then(Value::as_str).filter(|text| !text.is_empty()).unwrap_or(label);
        if label.is_empty() || label.len() > 1024 || text.len() > 4096 || text.contains(['\r', '\n', '\0']) {
            return None;
        }
        let offset = |key: &str, default| match row.get(key) {
            None => Some(default),
            Some(value) => usize::try_from(value.as_u64()?).ok(),
        };
        let start = offset("start", cursor + 1)?.checked_sub(1)?;
        let length = offset("length", 0)?;
        let selection_start = offset("selectionStart", text.encode_utf16().count())?;
        let selection_length = offset("selectionLength", 0)?;
        if !utf16_boundary(draft, start) || !utf16_boundary(draft, start.checked_add(length)?) ||
            !utf16_boundary(text, selection_start) || !utf16_boundary(text, selection_start.checked_add(selection_length)?) {
            return None;
        }
        Some(ExpressionCompletion { label: label.into(), text: text.into(), start, length, selection_start, selection_length })
    }).collect())
}

const DISASSEMBLY_WINDOW: usize = 48;

fn decode_disassembly(body: &Value) -> Result<Vec<DisassembledInstruction>> {
    let rows = body.get("instructions").and_then(Value::as_array)
        .context("The adapter omitted the instruction list")?;
    anyhow::ensure!(rows.len() <= DISASSEMBLY_WINDOW, "The adapter exceeded the instruction window");
    rows.iter().map(|row| {
        let text = |key, limit| row.get(key).and_then(Value::as_str)
            .map(|text| text.chars().take(limit).collect::<String>());
        Ok(DisassembledInstruction {
            address: text("address", 128).filter(|address| !address.is_empty())
                .context("The adapter omitted an instruction address")?,
            instruction: text("instruction", 2048).context("The adapter omitted instruction text")?,
            symbol: text("symbol", 512),
            bytes: text("instructionBytes", 512),
        })
    }).collect()
}

fn module_id(row: &Value) -> Option<String> {
    let id = row.get("id")?;
    (id.as_str().is_some_and(|text| !text.is_empty() && text.len() <= 1024) || id.is_i64() || id.is_u64())
        .then(|| id.to_string())
}
fn debug_module(row: &Value) -> Option<DebugModule> {
    let text = |key, limit| row.get(key).and_then(Value::as_str).filter(|value| !value.is_empty())
        .map(|value| value.chars().take(limit).collect::<String>());
    Some(DebugModule {
        name: text("name", 512)?,
        path: text("path", 2048),
        version: text("version", 512),
        symbol_status: text("symbolStatus", 1024),
        symbol_file: text("symbolFilePath", 2048),
    })
}

#[derive(Default)]
struct ModuleEvents {
    rows: std::collections::BTreeMap<String, DebugModule>,
    truncated: bool,
}

impl ModuleEvents {
    fn record(&mut self, body: &Value) {
        let Some(row) = body.get("module") else { return };
        let Some(id) = module_id(row) else { return };
        match body.get("reason").and_then(Value::as_str) {
            Some("removed") => { self.rows.remove(&id); }
            Some("new" | "changed") => {
                if let Some(module) = debug_module(row) {
                    if self.rows.len() == MODULE_LIMIT && !self.rows.contains_key(&id) {
                        self.truncated = true;
                        return;
                    }
                    self.rows.insert(id, module);
                }
            }
            _ => {}
        }
    }
}

/// Adapter-reported exception details for one stopped thread.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ExceptionInfo {
    pub id: String,
    pub break_mode: String,
    pub description: Option<String>,
    pub message: Option<String>,
    pub type_name: Option<String>,
    pub stack_trace: Option<String>,
}

/// Why the program stopped.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Stopped {
    pub reason: String,
    pub thread_id: i64,
    #[serde(default)]
    pub thread_id_known: bool,
    #[serde(default)]
    pub all_threads_stopped: bool,
    #[serde(default)]
    pub description: Option<String>,
    #[serde(default)]
    pub text: Option<String>,
}
</storycode:copy>
<a id="f-3c41c22e0551-Step"></a>
### `Step`

<storycode:copy id="f-3c41c22e0551-Step">
/// How to move.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Step {
    Over,
    ForceOver,
    In,
    Out,
    Continue,
    /// Re-enter the current function from its first line (`restartFrame`).
    DropFrame,
    /// True reverse execution, where an adapter has it.
    Back,
}
</storycode:copy>
<a id="f-3c41c22e0551-impl-Step"></a>
### `impl-Step`

<storycode:copy id="f-3c41c22e0551-impl-Step">
impl Step {
    fn command(self) -> &'static str {
        match self {
            Step::Over | Step::ForceOver => "next",
            Step::In => "stepIn",
            Step::Out => "stepOut",
            Step::Continue => "continue",
            Step::DropFrame => "restartFrame",
            Step::Back => "stepBack",
        }
    }
}
</storycode:copy>
<a id="f-3c41c22e0551-Session"></a>
### `Session`

A launched process belongs to its captured project; an attached process does not.
Retain that distinction on the session so shutdown detaches external targets and
stack frames cannot borrow the open editor's source hash. Endpoint attachment is
an engine primitive; profile selection and host acceptance remain separate work.

<storycode:copy id="f-3c41c22e0551-Session">
/// One cell, being debugged.
pub struct Session {
    attached: bool,
    terminal: Option<Arc<LaunchTerminal>>,
    // Retain ordinary adapter output before configurationDone can start the
    // program. A late UI subscriber must not lose the first print statement.
    output: Arc<std::sync::Mutex<Vec<Value>>>,
    module_events: Arc<std::sync::Mutex<ModuleEvents>>,
    pub observation_source: Option<hick_observe::Source>,
    /// The breakpoint statuses as they stand, promoted in place by the
    /// `breakpoint` event. A plain `std` mutex because the event pump is not
    /// async and only ever swaps a small vector.
    statuses: Arc<std::sync::Mutex<Vec<BreakpointStatus>>>,
    /// The adapter's own breakpoint ids, mapped to the document lines they
    /// belong to. Matching an event by id rather than by coordinates matters
    /// because an adapter may have slid the breakpoint to another line.
    bound_ids: Arc<std::sync::Mutex<HashMap<i64, u32>>>,
    adapter: Adapter,
    /// The supervising connection of a multi-session adapter, held open.
    ///
    /// js-debug's launching connection owns the server process and does not
    /// run the program; dropping it would take the server down with the
    /// session still using it. Shut down after the child, never used.
    parent: Option<Adapter>,
    /// A hosted Java adapter shares this owned language-server process.
    java_host: tokio::sync::Mutex<Option<hick_plugins::java_debug::Prepared>>,
    capabilities: Capabilities,
    /// Maps the generated file back to the document, and the document to it.
    mapping: Arc<Mapping>,
    /// The most recent stop, so a caller that missed the event can still ask.
    last_stopped: tokio::sync::Mutex<Option<Stopped>>,
    /// The breakpoints the *caller* asked for, as opposed to whatever is
    /// momentarily set in the adapter.
    ///
    /// `setBreakpoints` replaces every breakpoint in a file, so a one-shot
    /// breakpoint for "run to cursor" cannot simply be added: sending it
    /// deletes the ones a person put there. Keeping the asked-for set here is
    /// what lets the temporary one be layered over it and then taken away.
    desired: tokio::sync::Mutex<Vec<Breakpoint>>,
    sources: Arc<source_breakpoints::Sources>,
    /// Set while a one-shot "run to" breakpoint is in the adapter, so the
    /// next stop can take it out again.
    running_to: tokio::sync::Mutex<Option<u32>>,
    exception_filters: tokio::sync::Mutex<Option<ExceptionSelection>>,
    /// Serializes temporary breakpoint delivery with user replacements and stop cleanup.
    breakpoint_transition: tokio::sync::Mutex<()>,
    /// Stops, queued from the moment the session exists.
    ///
    /// A caller subscribing only when it is ready to wait loses any stop that
    /// arrived first — and after a `continue`, the program can hit the next
    /// breakpoint before the request even returns. That race is not
    /// theoretical: it made a `<hick:capture>` record its first hit and no
    /// other. A queue filled by a task that starts with the session cannot
    /// miss one.
    stops: tokio::sync::Mutex<mpsc::UnboundedReceiver<Option<Stopped>>>,
    /// How the debuggee ended, once it has. Written by the same watch task
    /// that queues stops, so by the time a waiter hears "no more stops" the
    /// exit is already recorded.
    exit: Arc<std::sync::Mutex<Option<Exit>>>,
}
</storycode:copy>
<a id="f-3c41c22e0551-use_declaration-2"></a>
### `use_declaration`

<storycode:copy id="f-3c41c22e0551-use_declaration-2">
use crate::mapping::Mapping;
</storycode:copy>
<a id="f-3c41c22e0551-Launch"></a>
### `Launch`

<storycode:copy id="f-3c41c22e0551-Launch">
/// Function names alone remain valid alongside conditional entries on the wire.
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(untagged)]
pub enum FunctionBreakpoint {
    Name(String),
    Conditional {
        name: String,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        condition: Option<String>,
        #[serde(default, skip_serializing_if = "Option::is_none")]
        hit_condition: Option<String>,
    },
}

impl From<&str> for FunctionBreakpoint {
    fn from(name: &str) -> Self { Self::Name(name.to_owned()) }
}

impl FunctionBreakpoint {
    fn parts(&self) -> (&str, Option<&str>, Option<&str>) {
        match self {
            Self::Name(name) => (name, None, None),
            Self::Conditional { name, condition, hit_condition } =>
                (name, condition.as_deref(), hit_condition.as_deref()),
        }
    }
}

/// How the program under test is started.
pub struct Launch {
    /// Adapter function names installed before the program can execute.
    pub function_breakpoints: Vec<FunctionBreakpoint>,
    pub exception_filters: Option<ExceptionSelection>,
    /// The adapter command, from discovery.
    pub adapter: Vec<String>,
    /// How that adapter is talked to. `Transport::Stdio` is the default,
    /// which is what every caller meant before some adapters turned out to
    /// be servers.
    pub transport: crate::adapter::Transport,
    /// Launch keys this ADAPTER requires, from discovery. Merged under
    /// `extra`, which is the caller's.
    pub adapter_extra: Value,
    /// Whether this adapter runs the program on a SECOND connection.
    pub multi_session: bool,
    /// The program the cell runs, as the adapter's `launch` wants it.
    pub program: PathBuf,
    /// Working directory — the session's own scratch clone, never the one a
    /// run would write outputs from.
    pub cwd: PathBuf,
    /// Language-specific launch arguments merged over the defaults.
    ///
    /// The adapter's OWN required keys come from discovery
    /// (`Discovered::launch_extra`) and are merged first, so a caller's
    /// `extra` can still override them.
    pub extra: Value,
}
</storycode:copy>
<a id="f-3c41c22e0551-wait_for_start_debugging"></a>
### `wait_for_start_debugging`

Wait for the adapter to ask us to start a child session, and answer it.
The answer matters: DAP is bidirectional and js-debug waits on this one
before it will do anything further. Returning the `configuration`
unchanged is deliberate — it carries `__pendingTargetId`, which is the
adapter's own name for the target, and inventing any part of it would
attach the child to nothing.

When the user attaches to a running process, accept only a child `attach`
request with a configuration object. A reverse request cannot turn the
user's read-only attachment into a launch.

<storycode:copy id="f-3c41c22e0551-wait_for_start_debugging">
/// Wait for the adapter to ask us to start a child session, and answer it.
///
/// The answer matters: DAP is bidirectional and js-debug waits on this one
/// before it will do anything further. Returning the `configuration`
/// unchanged is deliberate — it carries `__pendingTargetId`, which is the
/// adapter's own name for the target, and inventing any part of it would
/// attach the child to nothing.
async fn wait_for_start_debugging(
    events: &mut broadcast::Receiver<Event>,
    adapter: &Adapter,
    attached: bool,
) -> Result<Value> {
    let deadline = Duration::from_secs(30);
    let found = tokio::time::timeout(deadline, async {
        loop {
            let event = match events.recv().await {
                Ok(event) => event,
                // Lagged: the burst of telemetry js-debug emits can overrun a
                // slow subscriber, and the request may have been in it.
                Err(broadcast::error::RecvError::Lagged(_)) => continue,
                Err(_) => return None,
            };
            if event.event == "hick/reverseRequest/startDebugging" {
                return Some(event);
            }
        }
    })
    .await
    .ok()
    .flatten();
    let event = found.context("no `startDebugging` request arrived")?;
    let configuration = event.body.get("configuration");
    if attached {
        anyhow::ensure!(
            event.body.get("request").and_then(Value::as_str) == Some("attach")
                && configuration.is_some_and(Value::is_object),
            "The adapter did not provide a valid child attachment"
        );
    }
    // `reverse_as_event` carries the request's own seq, which is what a
    // response has to name.
    adapter
        .respond(event.seq, "startDebugging", json!({}))
        .await?;
    Ok(configuration.cloned().unwrap_or_else(|| json!({})))
}
</storycode:copy>
<a id="debug-launch-source-admission"></a>
### Verify captured source positions before adapter startup

The UI supplies hashes of the exact text that owns its positions. Compare both
the pinned mapping and current physical identity before starting an adapter.
Additional plain sources may join this snapshot only before startup, never by
borrowing a file read after a pause. Internal capture callers can omit UI stamps.

A module launch explicitly clears the ordinary program default with null. Remove
that sentinel before sending DAP: debugpy rejects a present null program rather
than treating it as absent. Keep every other adapter option unchanged.

<storycode:copy id="debug-launch-source-admission">
fn omit_cleared_module_program(arguments: &mut Value) {
    if arguments.get("module").is_some_and(Value::is_string)
        && arguments.get("program").is_some_and(Value::is_null)
    {
        arguments.as_object_mut().unwrap().remove("program");
    }
}
impl Session {
    fn checked_mapping(
        mapping: Arc<Mapping>,
        sources: &[SourceBreakpoints],
    ) -> Result<Arc<Mapping>> {
        let mut pinned = (*mapping).clone();
        for set in sources {
            if let Some(expected) = &set.source_hash {
                if pinned.is_identity() {
                    let bytes =
                        std::fs::read(&set.document).context("Reading guarded launch source")?;
                    anyhow::ensure!(
                        Mapping::source_digest(&bytes) == *expected,
                        "Launch source changed. Save or reload it and prepare Debug again."
                    );
                    let line_count = bytes.iter().filter(|byte| **byte == b'\n').count() + 1;
                    anyhow::ensure!(
                        set.breakpoints
                            .iter()
                            .all(|bp| (bp.line as usize) < line_count),
                        "Launch breakpoint lies outside its source. Refresh the breakpoint positions and try Debug again."
                    );
                    pinned.capture_initial_source(&set.document, &bytes);
                }
                anyhow::ensure!(
                    pinned.source_hash(&set.document).as_ref() == Some(expected),
                    "Breakpoint source does not match the captured launch project. Choose Debug again."
                );
            }
        }
        Ok(Arc::new(pinned))
    }
    pub fn source_hash(&self, document: &std::path::Path) -> Option<String> {
        if self.attached { None } else { self.mapping.source_hash(document) }
    }
    pub fn primary_source_hash(&self) -> Option<String> {
        if self.attached { None } else { self.mapping.source_hash(self.mapping.document()) }
    }
    pub fn source_document(&self) -> &std::path::Path {
        self.mapping.document()
    }
}
</storycode:copy>

<a id="f-3c41c22e0551-impl-Session"></a>
### `impl-Session`

Ask for expression completions with the selected stopped frame and the exact
draft. Convert between Hickory’s zero-based UTF-16 offsets and the adapter’s
one-based columns, and discard ranges that split a surrogate pair.

Install adapter-default exception filters before completing configuration.
An explicit launch selection replaces those defaults, including an empty
selection. Report active filters only after the adapter accepts them.

A temporary run-to breakpoint and a live user replacement both replace complete
adapter file sets. Hold one transition lock across reading the user's wishes,
delivery, temporary-state installation and resume; stop cleanup uses the same
lock. A failed cleanup remains pending and returns an explicit error rather than
leaving an invisible breakpoint while claiming the stop is fully reconciled.

Stack reads request successive pages instead of silently hiding frames after the
first fifty. A reported total must remain stable and be fully satisfied; duplicate
identities, premature exhaustion and the explicit 4096-frame budget refuse a
complete reading. This bounds provider-controlled memory without presenting a
truncated stack as the whole call chain.

Stdout and stderr can arrive as soon as `configurationDone` starts a program.
Subscribe before that request and retain a bounded queue, so the first print does
not depend on a UI subscriber arriving in time. Drain the queue at an ordinary
debugger response boundary. Output locations use the same mapping as stack frames;
a missing adapter source or line remains absent, rather than borrowing a stop.
The queue belongs to this public interactive session, not private prediction capture.

Read the adapter's thread list separately from stack and locals. Keep exact
reported names and integer identities; reject missing, duplicate or excessive
identities before a host can use a row to select another stack. A reported thread
is not proof that it is stopped. The bridge must obtain a successful stack read
and match its stopped observation before changing selection.

An explicit js-debug Node attach uses the selected loopback DAP endpoint as
a supervisor. Follow its target on a sibling connection to the very same
port. Keep attachment semantics on both connections so neither gains source
authority or terminates the already-running process on Stop. Other endpoint
types retain the single-connection handshake and its existing latency.

Java also uses a loopback endpoint, but launching through it creates an owned
debuggee. Validate the launch capture before starting the language server.
Use its returned classpath and main class in the ordinary DAP launch. Keep
the server alive for that session and end it after disconnecting the adapter.

An ordinary workspace Debug launch can reserve an interactive terminal after source admission. External attachments and private capture keep their existing DAP transport. For adapters using the terminal, render the PTY stream directly. An adapter that only emits DAP output can still supply a transcript in the same tab.

A runner can start a test host before the debugger connects. Its verified process
ID belongs to the runner, while the captured source and breakpoints belong to
the session. Choose the DAP request independently of source authority. An
owned test host receives an attach request and retains the same source mapping
and Stop behavior as an ordinary launch. A user-selected external endpoint
still detaches on Stop and cannot use captured source coordinates.

<storycode:copy id="f-3c41c22e0551-impl-Session">
// Keep the slave alive through configuration and every pause. A failed or
// canceled startup releases it even when no Session reached the registry.
struct LaunchTerminal(Arc<hick_term::Session>);
impl Drop for LaunchTerminal {
    fn drop(&mut self) { self.0.finish_debug(None); }
}

#[derive(Clone, Copy)]
enum Startup {
    Launch,
    OwnedProcess(std::num::NonZeroU32),
    OwnedJvm,
    OwnedInspector,
    #[cfg(unix)]
    OwnedAdapter,
    ExternalAttach,
}

impl Session {
    pub async fn start_with_sources(
        launch: Launch,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[SourceBreakpoints],
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        Self::start_with_terminal(launch, mapping, breakpoints, sources, None).await
    }

    pub async fn start_with_terminal(
        launch: Launch,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[SourceBreakpoints],
        terminals: Option<Arc<hick_term::Terminals>>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        Self::start_workspace(launch, mapping, breakpoints, sources, terminals, Startup::Launch, None).await
    }

    /// Attach to a runner-owned child. The caller must retain ownership of the
    /// live process and verify that it was prepared from the admitted sources.
    pub async fn attach_to_owned_process(
        launch: Launch,
        process_id: std::num::NonZeroU32,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[SourceBreakpoints],
        terminals: Option<Arc<hick_term::Terminals>>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        anyhow::ensure!(!launch.multi_session, "Owned process attachment requires a single-session adapter");
        Self::start_workspace(
            launch, mapping, breakpoints, sources, terminals, Startup::OwnedProcess(process_id), None,
        ).await
    }

    pub async fn attach_to_owned_inspector(
        mut launch: Launch,
        port: std::num::NonZeroU16,
        mapping: Arc<Mapping>,
        sources: &[SourceBreakpoints],
        terminals: Option<Arc<hick_term::Terminals>>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        launch.extra["request"] = json!("attach");
        launch.extra["address"] = json!("127.0.0.1");
        launch.extra["port"] = json!(port.get());
        launch.extra["continueOnAttach"] = json!(true);
        Self::start_workspace(launch, mapping, &[], sources, terminals, Startup::OwnedInspector, None).await
    }

    /// A runner has already opened a private socket and suspended at bootstrap.
    #[cfg(unix)]
    pub async fn attach_to_owned_socket(
        launch: Launch,
        stream: tokio::net::UnixStream,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[SourceBreakpoints],
        terminals: Option<Arc<hick_term::Terminals>>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        Self::start_workspace(
            launch, mapping, breakpoints, sources, terminals, Startup::OwnedAdapter, Some(Adapter::attach_unix(stream)),
        ).await
    }

    async fn start_workspace(
        launch: Launch,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[SourceBreakpoints],
        terminals: Option<Arc<hick_term::Terminals>>,
        startup: Startup,
        connected: Option<Adapter>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        let mapping = Self::checked_mapping(mapping, sources)?;
        let terminal = terminals.as_ref().map(|registry| {
            registry.reserve_debug(format!("Debug · {}", launch.program.file_name().unwrap_or_default().to_string_lossy()), launch.cwd.clone())
                .map(|session| Arc::new(LaunchTerminal(session)))
        }).transpose()?;
        let adapter = match connected {
            Some(adapter) => adapter,
            None => Adapter::start(&launch.adapter, launch.transport).await?,
        };
        let extra = launch.extra.clone();
        let result = Self::start_on(adapter, None, &launch, extra, mapping, breakpoints, sources, startup,
            terminal.clone()).await?;
        if let (Some(registry), Some(terminal)) = (terminals, terminal) {
            registry.retain(terminal.0.clone());
        }
        Ok(result)
    }

    pub async fn start_java_with_sources(
        mut launch: Launch,
        project_root: &std::path::Path,
        install_root: &std::path::Path,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[SourceBreakpoints],
        on_build: &mut (dyn FnMut(crate::BuildOutput) + Send),
        terminals: Option<Arc<hick_term::Terminals>>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        let mapping = Self::checked_mapping(mapping, sources)?;
        let prepared = hick_plugins::java_debug::prepare(
            &launch.program, project_root, install_root, on_build,
        ).await?;
        launch.transport = crate::adapter::Transport::Attached(prepared.port);
        launch.adapter_extra = prepared.launch.clone();
        launch.adapter_extra["cwd"] = json!(launch.cwd);
        let (session, statuses) = Self::start_with_terminal(launch, mapping, breakpoints, sources, terminals).await?;
        *session.java_host.lock().await = Some(prepared);
        Ok((session, statuses))
    }

    /// Attach to a suspended JVM owned by an admitted test runner.
    pub async fn attach_java_test(
        mut launch: Launch,
        prepared: hick_plugins::java_debug::Prepared,
        debuggee_port: std::num::NonZeroU16,
        mapping: Arc<Mapping>,
        sources: &[SourceBreakpoints],
        terminals: Option<Arc<hick_term::Terminals>>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        launch.transport = crate::adapter::Transport::Attached(prepared.port);
        launch.extra = prepared.launch.clone();
        launch.extra["port"] = json!(debuggee_port.get());
        let (session, statuses) = Self::start_workspace(
            launch, mapping, &[], sources, terminals, Startup::OwnedJvm, None,
        ).await?;
        *session.java_host.lock().await = Some(prepared);
        Ok((session, statuses))
    }

    /// Attach to an explicitly selected loopback DAP endpoint. The external
    /// process has no captured-source authority and is detached on shutdown.
    pub async fn attach_to_endpoint(
        port: u16,
        arguments: Value,
        mapping: Arc<Mapping>,
    ) -> Result<Self> {
        anyhow::ensure!(port != 0, "Choose a nonzero adapter endpoint port");
        anyhow::ensure!(arguments.is_object(), "Attach arguments must be an object");
        let multi_session = arguments.get("type").and_then(Value::as_str) == Some("pwa-node");
        let adapter = Adapter::attach(port).await?;
        let launch = Launch {
            function_breakpoints: Vec::new(),
            exception_filters: None,
            adapter: Vec::new(), transport: crate::adapter::Transport::Attached(port),
            adapter_extra: json!({}), multi_session,
            program: PathBuf::new(), cwd: PathBuf::new(), extra: json!({}),
        };
        let (session, _) = Self::start_on(adapter, None, &launch, arguments,
            mapping, &[], &[], Startup::ExternalAttach, None).await?;
        Ok(session)
    }

    /// Use a local adapter for a process that Hickory does not own.
    /// No source-bound breakpoint or termination authority is granted.
    pub async fn attach_to_process(
        adapter: crate::Discovered,
        pid_argument: &str,
        pid: std::num::NonZeroU32,
        mapping: Arc<Mapping>,
    ) -> Result<Self> {
        anyhow::ensure!(!adapter.hosted && !adapter.multi_session,
            "Local process attachment requires a standalone, single-session adapter");
        let launch = Launch {
            function_breakpoints: Vec::new(),
            exception_filters: None,
            adapter: adapter.command,
            transport: adapter.transport,
            adapter_extra: adapter.launch_extra,
            multi_session: false,
            program: PathBuf::new(),
            cwd: PathBuf::new(),
            extra: json!({pid_argument: pid.get()}),
        };
        let (session, _) = Self::start_workspace(
            launch, mapping, &[], &[], None, Startup::ExternalAttach, None,
        ).await?;
        Ok(session)
    }

    /// Start a session on one connection, following a child if the adapter
    /// asks for one.
    ///
    /// `parent` is the supervising connection of a multi-session adapter,
    /// held only so that it stays alive and can be shut down: js-debug's
    /// launching connection owns the server process, and the program runs on
    /// a sibling.
    #[allow(clippy::too_many_arguments)]
    async fn start_on(
        adapter: Adapter,
        parent: Option<Adapter>,
        launch: &Launch,
        extra: Value,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        source_breakpoints: &[SourceBreakpoints],
        startup: Startup,
        terminal: Option<Arc<LaunchTerminal>>,
    ) -> Result<(Self, Vec<BreakpointStatus>)> {
        let attached = matches!(startup, Startup::ExternalAttach);
        if let Some(terminal) = &terminal {
            adapter.bind_terminal(&terminal.0, &launch.cwd);
        }
        let mut watch = adapter.events();
        // Subscribed BEFORE initialize: `initialized` arrives as an event and
        // routinely beats the response to the request that caused it.
        let mut events = adapter.events();
        // A separate subscription for the same reason, one step later:
        // `startDebugging` can arrive before `configurationDone` is answered,
        // and a receiver created after the fact would have missed it.
        let mut child_watch = adapter.events();

        let body = adapter
            .request(
                "initialize",
                json!({
                    "clientID": "hick",
                    "clientName": "Hickory Docs",
                    "adapterID": "hick",
                    "linesStartAt1": true,
                    "columnsStartAt1": true,
                    "pathFormat": "path",
                    "supportsVariableType": true,
                    "supportsRunInTerminalRequest": terminal.is_some(),
                    // Declared, because it is now true: a `startDebugging`
                    // request is answered and followed. An adapter that
                    // multiplexes decides what to send from this.
                    "supportsStartDebuggingRequest": true,
                }),
            )
            .await
            .context("the adapter refused to initialize")?;
        let mut capabilities = Capabilities::from_initialize(&body);
        capabilities.force_step_over = !attached;
        capabilities.force_run_to = !attached;
        let default_exception_filters = body.get("exceptionBreakpointFilters").and_then(Value::as_array)
            .filter(|filters| !filters.is_empty())
            .map(|filters| filters.iter()
                .filter(|filter| filter.get("default").and_then(Value::as_bool) == Some(true))
                .filter_map(|filter| filter.get("filter").and_then(Value::as_str).map(str::to_owned))
                .collect::<Vec<_>>())
            .filter(|filters| !filters.is_empty());

        let mut launch_args = json!({
            "program": launch.program.to_string_lossy(),
            "cwd": launch.cwd.to_string_lossy(),
            "noDebug": false,
            // Stepping into the standard library is a way to lose ten minutes.
            "justMyCode": true,
            "console": "internalConsole",
        });
        if !matches!(startup, Startup::Launch) { launch_args = json!({}); }
        merge(&mut launch_args, &launch.adapter_extra);
        // For a child this is the configuration the adapter handed back,
        // `__pendingTargetId` and all — which is what names the target this
        // connection is for.
        merge(&mut launch_args, &extra);
        omit_cleared_module_program(&mut launch_args);
        if let Some(terminal) = &terminal {
            launch_args["console"] = json!("integratedTerminal");
            if let Some(program) = launch.adapter.first().and_then(|path| std::path::Path::new(path).file_stem()).and_then(|name| name.to_str()) {
                match program {
                    "codelldb" => launch_args["terminal"] = json!("integrated"),
                    "lldb-dap" | "lldb-vscode" => launch_args["runInTerminal"] = json!(true),
                    #[cfg(any(target_os = "macos", target_os = "linux"))]
                    "dlv" => {
                        let device = terminal.0.debug_device()?;
                        launch_args["outputMode"] = json!("local");
                        launch_args["stdinFrom"] = json!(device);
                        launch_args["stdoutTo"] = json!(device);
                        launch_args["stderrTo"] = json!(device);
                    }
                    _ => {}
                }
            }
        }

        // SENT, NOT AWAITED, and this is the one ordering that must be right.
        //
        // Most adapters do not answer `launch` until after
        // `configurationDone` — the launch is not finished until the client
        // has finished configuring it. Awaiting the response here therefore
        // deadlocks forever: we wait for a reply that is waiting for a
        // request we have not sent because we are waiting for the reply.
        //
        // The protocol's real sequence is: send launch, wait for the
        // `initialized` EVENT, set breakpoints, send configurationDone — and
        // only then does the launch response arrive.
        let request = match startup {
            Startup::Launch => "launch",
            Startup::OwnedProcess(process_id) => {
                launch_args["processId"] = json!(process_id.get());
                "attach"
            }
            #[cfg(unix)]
            Startup::OwnedAdapter => "attach",
            Startup::OwnedJvm | Startup::OwnedInspector | Startup::ExternalAttach => "attach",
        };
        adapter
            .notify(request, launch_args)
            .await
            .with_context(|| format!("sending debugger {request}"))?;

        // The adapter says when it is ready for breakpoints. Setting them
        // before this is the other classic DAP mistake: they are accepted and
        // silently dropped.
        wait_for_event(&mut events, "initialized", Duration::from_secs(30))
            .await
            .context("the adapter never became ready for breakpoints")?;

        let statuses: Arc<std::sync::Mutex<Vec<BreakpointStatus>>> =
            Arc::new(std::sync::Mutex::new(Vec::new()));
        let bound_ids: Arc<std::sync::Mutex<HashMap<i64, u32>>> =
            Arc::new(std::sync::Mutex::new(HashMap::new()));
        let sources = Arc::new(source_breakpoints::Sources::default());
        let promoting_sources = sources.clone();
        let promoting = statuses.clone();
        let promoting_ids = bound_ids.clone();

        let (tx, stops) = mpsc::unbounded_channel();
        let exit: Arc<std::sync::Mutex<Option<Exit>>> = Arc::new(std::sync::Mutex::new(None));
        let ended = exit.clone();
        let output = Arc::new(std::sync::Mutex::new(Vec::<Value>::new()));
        let captured_output = output.clone();
        let module_events = Arc::new(std::sync::Mutex::new(ModuleEvents::default()));
        let captured_modules = module_events.clone();
        let terminal_output = terminal.as_ref().map(|terminal| Arc::downgrade(&terminal.0));
        tokio::spawn(async move {
            loop {
                let event = match watch.recv().await {
                    Ok(event) => event,
                    Err(broadcast::error::RecvError::Lagged(_)) => {
                        captured_modules.lock().unwrap().truncated = true;
                        continue;
                    }
                    Err(broadcast::error::RecvError::Closed) => break,
                };
                match event.event.as_str() {
                    "module" => captured_modules.lock().unwrap().record(&event.body),
                    "output" => {
                        if matches!(
                            event.body.get("category").and_then(Value::as_str),
                            Some("stdout" | "stderr")
                        ) {
                            let terminal = terminal_output.as_ref().and_then(std::sync::Weak::upgrade);
                            // Bytes from the real PTY already contain both streams.
                            if terminal.as_ref().is_some_and(|terminal| terminal.debug_interactive()) {
                                continue;
                            }

                            let mut body = event.body;
                            if let Some(text) = body.get("output").and_then(Value::as_str) {
                                if text.len() > 16384 {
                                    let end = text.floor_char_boundary(16384);
                                    body["output"] = json!(format!(
                                        "{}\n[output chunk truncated]\n",
                                        &text[..end]
                                    ));
                                }
                            }
                            if let Some(terminal) = terminal {
                                if let Some(text) = body["output"].as_str() {
                                    terminal.inject(text.replace("\r\n", "\n").replace('\n', "\r\n").as_bytes());
                                }
                                continue;
                            }
                            let mut held = captured_output.lock().unwrap();
                            if held.len() == 256 {
                                held.remove(0);
                            }
                            held.push(body);
                        }
                    }
                    "stopped" => {
                        if tx.send(Some(stopped_from(&event.body))).is_err() {
                            return;
                        }
                    }
                    // `None` is "there will be no more stops", which is what
                    // a waiting caller needs to hear. The exit is recorded
                    // FIRST, so whoever hears it can ask how it ended:
                    // `exited` carries the code, `terminated` does not, and
                    // whichever arrives first is the one we act on.
                    "exited" => {
                        let code = event.body.get("exitCode").and_then(Value::as_i64);
                        *ended.lock().unwrap() = Some(Exit { code });
                        let _ = tx.send(None);
                        return;
                    }
                    "terminated" => {
                        *ended.lock().unwrap() = Some(Exit { code: None });
                        let _ = tx.send(None);
                        return;
                    }
                    // How an adapter says a breakpoint it could not confirm
                    // at set time has now bound. Without this, every
                    // breakpoint in a compiled language stays "pending" for
                    // the life of the session while working perfectly.
                    "breakpoint" => {
                        promoting_sources.promote(&event.body);
                        let Some(reported) = event.body.get("breakpoint") else {
                            continue;
                        };
                        if reported.get("verified").and_then(Value::as_bool) != Some(true) {
                            continue;
                        }
                        let Some(id) = reported.get("id").and_then(Value::as_i64) else {
                            continue;
                        };
                        let line = promoting_ids.lock().unwrap().get(&id).copied();
                        let Some(line) = line else { continue };
                        let mut held = promoting.lock().unwrap();
                        if let Some(status) =
                            held.iter_mut().find(|status| status.line == line)
                            // A refusal made here, before any adapter was
                            // asked, is not something an adapter may overturn.
                            && !status.state.is_refused()
                        {
                            status.state = BindState::Bound;
                            status.message = None;
                        }
                    }
                    _ => {}
                }
            }
            // The adapter's stream ended without saying so: the process is
            // gone, and that is an end too — just one with nothing to report.
            let mut recorded = ended.lock().unwrap();
            if recorded.is_none() {
                *recorded = Some(Exit { code: None });
            }
            drop(recorded);
            let _ = tx.send(None);
        });

        let is_supervisor = launch.multi_session && parent.is_none();
        let observation_source = if attached { None } else { mapping.observation_source() };
        let session = Self {
            attached,
            terminal: terminal.clone(),
            output,
            module_events,
            observation_source,
            parent,
            java_host: tokio::sync::Mutex::new(None),
            adapter,
            capabilities,
            mapping: mapping.clone(),
            statuses,
            bound_ids,
            sources,
            last_stopped: tokio::sync::Mutex::new(None),
            desired: tokio::sync::Mutex::new(Vec::new()),
            running_to: tokio::sync::Mutex::new(None),
            breakpoint_transition: tokio::sync::Mutex::new(()),
            exception_filters: tokio::sync::Mutex::new(None),
            stops: tokio::sync::Mutex::new(stops),
            exit,
        };
        session.set_breakpoints(breakpoints).await?;
        for set in source_breakpoints {
            if set.source.is_empty() {
                session.set_breakpoints(&set.breakpoints).await?;
            } else {
                session
                    .set_source_breakpoints(&set.source, &set.document, &set.breakpoints)
                    .await?;
            }
        }
        // Confirm the requested selection or adapter defaults before releasing execution.
        // Some([]) explicitly clears the defaults.
        if let Some(selection) = &launch.exception_filters {
            session.set_exception_selection(&selection.filters, &selection.options).await?;
        } else if let Some(filters) = &default_exception_filters {
            session.set_exception_breakpoints(filters).await?;
        }
        if !launch.function_breakpoints.is_empty() {
            session.set_function_breakpoints(&launch.function_breakpoints).await?;
        }
        session
            .adapter
            .request("configurationDone", json!({}))
            .await?;

        // A multi-session adapter has not run anything yet. This connection
        // launched a supervisor, whose answer is a request back: "start
        // debugging this target". The breakpoints just set on it came back
        // `provisionalBreakpoint` and will never fire; the ones that matter
        // are set on the sibling below, by the recursion.
        if is_supervisor {
            let configuration = wait_for_start_debugging(&mut child_watch, &session.adapter, attached)
                .await
                .context("following the adapter's debug target on a second connection")?;
            let sibling = session.adapter.sibling().await?;
            let parent = session.into_parent();
            return Box::pin(Self::start_on(
                sibling,
                Some(parent),
                launch,
                configuration,
                mapping.clone(),
                breakpoints,
                source_breakpoints,
                startup,
                terminal,
            ))
            .await;
        }
        let statuses = session.breakpoint_statuses();
        Ok((session, statuses))
    }

    /// Give up everything but the connection, so it can be held open.
    fn into_parent(self) -> Adapter {
        self.adapter
    }

    pub fn terminal_id(&self) -> Option<&str> {
        self.terminal.as_ref().map(|terminal| terminal.0.id.as_str())
    }

    pub fn capabilities(&self) -> &Capabilities {
        &self.capabilities
    }

    /// How the debuggee ended — `None` while it is still running.
    ///
    /// Set the moment the adapter reports `exited` or `terminated`, which is
    /// what lets a caller that just heard "no more stops" say whether that
    /// was a clean exit, a failure code, or an adapter that simply went away.
    pub fn exit(&self) -> Option<Exit> {
        *self.exit.lock().unwrap()
    }

    /// Drain stdout/stderr with adapter-supplied locations mapped through the
    /// same source provenance as stack frames. Missing locations stay absent.
    pub fn take_output(&self) -> Vec<Value> {
        std::mem::take(&mut *self.output.lock().unwrap())
            .into_iter()
            .map(|body| Self::output_event(&self.mapping, body))
            .collect()
    }
    fn output_event(mapping: &Mapping, body: Value) -> Value {
        let path = body
            .pointer("/source/path")
            .and_then(Value::as_str)
            .map(PathBuf::from);
        let line = body
            .get("line")
            .and_then(Value::as_u64)
            .and_then(|n| u32::try_from(n).ok())
            .and_then(|n| n.checked_sub(1));
        let mapped = path
            .as_ref()
            .zip(line)
            .and_then(|(p, l)| mapping.source_location(p, l));
        json!({ "category": body.get("category"), "text": body.get("output"),
                "source": mapped.as_ref().map(|(p, _)| p.to_string_lossy().into_owned()), "line": mapped.map(|(_, l)| l) })
    }

    pub fn events(&self) -> broadcast::Receiver<Event> {
        self.adapter.events()
    }

    /// The breakpoint statuses as they stand now, including any promotion a
    /// `breakpoint` event has made since they were set.
    ///
    /// This is what a caller should show after the program has started: for a
    /// compiled language the set-time answer is "pending" for everything, and
    /// the truth arrives a moment later.
    pub fn breakpoint_statuses(&self) -> Vec<BreakpointStatus> {
        self.statuses.lock().unwrap().clone()
    }

    /// Wait for the next stop, or for the program to end.
    ///
    /// Reads the queue that has been filling since the session started, so a
    /// stop that arrived before this call is still waiting here.
    pub async fn wait_for_stop(&self, timeout: Duration) -> Result<Option<Stopped>> {
        let mut stops = self.stops.lock().await;
        let received = match tokio::time::timeout(timeout, stops.recv()).await {
            Ok(received) => received,
            Err(_) => return Ok(None),
        };
        drop(stops);
        self.accept_stop(received).await
    }

    /// Interactive runs end only on a real adapter termination/channel closure,
    /// never because a bounded capture wait elapsed. The socket task is detached
    /// from editing and explicit Stop can still shut down the adapter.
    pub async fn wait_until_stop(&self) -> Result<Option<Stopped>> {
        let received = self.stops.lock().await.recv().await;
        self.accept_stop(received).await
    }

    async fn accept_stop(&self, received: Option<Option<Stopped>>) -> Result<Option<Stopped>> {
        match received {
            Some(Some(mut stopped)) => {
                self.clear_temporary_breakpoints().await?;
                if !stopped.thread_id_known {
                    if !stopped.all_threads_stopped {
                        bail!("The adapter stopped without identifying a stopped thread");
                    }
                    stopped.thread_id = self
                        .threads()
                        .await?
                        .first()
                        .context("The stopped adapter reported no threads")?
                        .id;
                    stopped.thread_id_known = true;
                }
                *self.last_stopped.lock().await = Some(stopped.clone());
                Ok(Some(stopped))
            }
            // The program ended, or the adapter is gone: either way there
            // will be no more stops.
            Some(None) | None => Ok(None),
        }
    }

    /// Take out the one-shot breakpoint a "run to" left, if there is one.
    ///
    /// Called on every stop rather than only the one it caused: a program
    /// that hits a real breakpoint on the way to the cursor has arrived
    /// somewhere the person is now looking at, and leaving an invisible
    /// breakpoint armed behind them is how a later `continue` stops for no
    /// reason anyone can see.
    async fn clear_temporary_breakpoints(&self) -> Result<()> {
        let _transition = self.breakpoint_transition.lock().await;
        self.restore_run_to().await?;
        self.restore_breakpoint_suppression().await
    }

    async fn restore_run_to(&self) -> Result<()> {
        if self.running_to.lock().await.is_some() {
            let desired = self.desired.lock().await.clone();
            self.apply_breakpoints(&desired).await.context("The temporary run-to breakpoint could not be removed; reconcile breakpoints before continuing")?;
            *self.running_to.lock().await = None;
        }
        Ok(())
    }

    /// Request threads independently of stack/locals, so a failed optional read
    /// does not hide the last readable stopped position.
    pub async fn threads(&self) -> Result<Vec<Thread>> {
        let body = self.adapter.request("threads", json!({})).await?;
        decode_threads(&body)
    }

    /// Interrupt running execution. Only the adapter's stopped event admits a stack.
    pub async fn pause(&self) -> Result<()> {
        let thread = self.threads().await?.into_iter().next()
            .context("The debug adapter reported no runnable threads")?;
        self.adapter.request("pause", json!({"threadId": thread.id})).await?;
        Ok(())
    }

    /// The call stack, in document coordinates where it can be.
    pub async fn stack(&self, thread_id: i64) -> Result<Vec<Frame>> {
        let mut frames = Vec::new();
        let mut identities = std::collections::HashSet::new();
        let mut total = None;
        loop {
            let body = self.adapter.request("stackTrace", json!({
                "threadId": thread_id, "startFrame": frames.len(), "levels": 50
            })).await?;
            if let Some(value) = body.get("totalFrames") {
                let reported = value.as_u64().filter(|n| *n <= 4096)
                    .context("Adapter stack total exceeds the 4096-frame interactive budget or is invalid")? as usize;
                if let Some(previous) = total {
                    if previous != reported { bail!("Adapter stack changed while its pages were being read; pause and read it again"); }
                }
                total = Some(reported);
            }
            let mut page = Frame::from_response(&self.mapping, &body)?;
            if self.attached {
                for frame in &mut page {
                    frame.line = None;
                    frame.in_document = false;
                    frame.source_hash = None;
                    frame.source = frame.adapter_source.clone();
                    frame.source_line = frame.adapter_line;
                }
            }
            let count = page.len();
            if frames.len().saturating_add(count) > 4096 {
                bail!("Adapter stack exceeds the 4096-frame interactive budget");
            }
            for frame in page {
                if !identities.insert(frame.id) {
                    bail!("Adapter stack paging repeated a frame identity; a complete stack was not confirmed");
                }
                frames.push(frame);
            }
            if let Some(expected) = total {
                if frames.len() > expected { bail!("Adapter stack pages exceed their reported total"); }
                if frames.len() == expected { return Ok(frames); }
                if count == 0 { bail!("Adapter stack paging ended before its reported total"); }
            } else if count < 50 {
                return Ok(frames);
            }
        }
    }

    /// The variables visible in a frame, flattened across its scopes.
    pub async fn variables(&self, frame_id: i64) -> Result<Vec<Variable>> {
        let scopes = self
            .adapter
            .request("scopes", json!({ "frameId": frame_id }))
            .await?;
        let mut out = Vec::new();
        for scope in scopes
            .get("scopes")
            .and_then(Value::as_array)
            .context("Adapter returned no valid scope list")?
        {
            // `expensive` scopes are things like "Globals" that an adapter
            // warns will cost real time to fetch. Skipped: an inline-value
            // display that stalls the editor is worse than one that shows
            // less.
            if scope
                .get("expensive")
                .and_then(Value::as_bool)
                .unwrap_or(false)
            {
                continue;
            }
            let Some(reference) = scope.get("variablesReference").and_then(Value::as_i64) else {
                continue;
            };
            out.extend(self.children(reference).await?);
        }
        Ok(out)
    }

    /// Expand one composite value, lazily.
    pub async fn children(&self, variables_reference: i64) -> Result<Vec<Variable>> {
        if variables_reference == 0 {
            return Ok(Vec::new());
        }
        let body = self
            .adapter
            .request(
                "variables",
                json!({ "variablesReference": variables_reference }),
            )
            .await?;
        Ok(body
            .get("variables")
            .and_then(Value::as_array)
            .context("Adapter returned no valid variable list")?
            .iter()
            .map(|v| Variable {
                writable_container: (self.capabilities.set_variable && variables_reference > 0 &&
                    v.get("name").and_then(Value::as_str).is_some_and(|name| !name.is_empty()) &&
                    !v.pointer("/presentationHint/attributes").and_then(Value::as_array)
                        .is_some_and(|attrs| attrs.iter().any(|attr| attr == "readOnly")))
                    .then_some(variables_reference),
                name: v
                    .get("name")
                    .and_then(Value::as_str)
                    .unwrap_or("?")
                    .to_string(),
                value: v
                    .get("value")
                    .and_then(Value::as_str)
                    .unwrap_or("")
                    .to_string(),
                type_name: v.get("type").and_then(Value::as_str).map(str::to_string),
                variables_reference: v
                    .get("variablesReference")
                    .and_then(Value::as_i64)
                    .unwrap_or(0),
            })
            .collect())
    }

    /// Evaluate an expression in a frame.
    ///
    /// `context` is DAP's own: `watch` for something evaluated repeatedly (a
    /// capture, a watch pane), `hover` for a tooltip, `repl` for something a
    /// person typed. Adapters treat them differently — several refuse side
    /// effects in `watch` — which is exactly why a capture uses it.
    pub async fn evaluate(
        &self,
        expression: &str,
        frame_id: Option<i64>,
        context: &str,
    ) -> Result<Variable> {
        let mut args = json!({ "expression": expression, "context": context });
        if let Some(frame_id) = frame_id {
            args["frameId"] = json!(frame_id);
        }
        let body = self.adapter.request("evaluate", args).await?;
        Ok(Variable {
            name: expression.to_string(),
            writable_container: None,
            value: body
                .get("result")
                .and_then(Value::as_str)
                .unwrap_or("")
                .to_string(),
            type_name: body.get("type").and_then(Value::as_str).map(str::to_string),
            variables_reference: body
                .get("variablesReference")
                .and_then(Value::as_i64)
                .unwrap_or(0),
        })
    }

    /// Move.
    pub async fn step(&self, step: Step, thread_id: i64, frame_id: Option<i64>) -> Result<()> {
        anyhow::ensure!(!self.breakpoint_suppression_active(), "Wait for the forced movement and breakpoint restoration to finish");
        match step {
            Step::ForceOver => self.force_step_over(thread_id).await?,
            Step::DropFrame => {
                if !self.capabilities.restart_frame {
                    if self.capabilities.goto_targets {
                        bail!(
                            "this debug adapter cannot drop a frame, but it CAN move the \
                             instruction pointer: jump to an earlier line in this frame instead. \
                             Both re-run rather than rewind."
                        );
                    }
                    bail!(
                        "this debug adapter can neither drop a frame nor move the instruction \
                         pointer, so there is no way backwards short of starting again. The \
                         controls that do work are step over, in, out and continue."
                    );
                }
                let frame_id = frame_id.context("dropping a frame needs the frame to drop")?;
                self.adapter
                    .request("restartFrame", json!({ "frameId": frame_id }))
                    .await?;
            }
            Step::Back => {
                if !self.capabilities.step_back {
                    bail!(
                        "this debug adapter cannot step backwards — almost none can, because it \
                         requires recorded execution. Drop frame re-runs the current function \
                         from its first line, which is usually what was wanted."
                    );
                }
                self.adapter
                    .request("stepBack", json!({ "threadId": thread_id }))
                    .await?;
            }
            other => {
                self.adapter
                    .request(other.command(), json!({ "threadId": thread_id }))
                    .await?;
            }
        }
        Ok(())
    }

    /// Run to a document line without setting a permanent breakpoint.
    ///
    /// Layer one unconditional breakpoint over the requested source set.
    /// Other breakpoints remain active. The next stop restores the source set.
    pub async fn run_to(&self, line: u32, thread_id: i64) -> Result<()> {
        self.run_to_inner(line, thread_id, false).await
    }

    pub async fn force_run_to(&self, line: u32, thread_id: i64) -> Result<()> {
        anyhow::ensure!(self.capabilities.force_run_to, "Force Run to Cursor requires an owned debugger session");
        self.run_to_inner(line, thread_id, true).await
    }

    async fn run_to_inner(&self, line: u32, thread_id: i64, force: bool) -> Result<()> {
        anyhow::ensure!(!self.attached, "External process source revision is unverified; source-coordinate execution is unavailable");
        let _transition = self.breakpoint_transition.lock().await;
        if self.breakpoint_suppression_active() {
            bail!("Wait for the forced movement to finish before running to a line");
        }
        if self.running_to.lock().await.is_some() {
            bail!("A run-to breakpoint is still pending; wait for its stop or reconcile breakpoints");
        }
        self.mapping
            .to_generated(line)
            .context("that line is prose, not code — there is nothing there to run to")?;
        let mut set = self.desired.lock().await.clone();
        if !set.iter().any(|bp| bp.line == line) {
            set.push(Breakpoint {
                line,
                condition: None,
                hit_condition: None,
                log_message: None,
            });
        }
        // Retain cleanup intent before the first await that may change adapter
        // state, including partial delivery failure or task cancellation.
        *self.running_to.lock().await = Some(line);
        let operation = async {
            if force {
                self.begin_breakpoint_suppression().await?;
            }
            let statuses = self.apply_run_to_breakpoints(&set, line).await?;
            if statuses.iter().find(|status| status.line == line)
                .is_none_or(|status| status.state.is_refused()) {
                bail!("nothing to run to on that line — the adapter could not bind a breakpoint there");
            }
            self.adapter.request("continue", json!({ "threadId": thread_id })).await?;
            Ok::<(), anyhow::Error>(())
        }.await;
        if let Err(error) = operation {
            let recovery = async {
                self.restore_run_to().await?;
                self.restore_breakpoint_suppression().await
            }.await;
            if let Err(restore) = recovery {
                bail!("Run to Cursor failed: {error:#}. Breakpoint restoration failed: {restore:#}");
            }
            return Err(error);
        }
        Ok(())
    }

    /// Move the instruction pointer to a document line in the current frame.
    ///
    /// The backwards move that actually exists for most adapters. Jumping to
    /// an earlier line re-executes from there — it does not rewind, so
    /// anything already written stays written — but "I stepped one too far,
    /// do that again" is answered, which is what people want from stepping
    /// back nine times in ten.
    ///
    /// Constrained to the current frame by the protocol, which is also the
    /// only place it is meaningful: jumping into a different function would
    /// arrive with the wrong locals.
    pub async fn jump_to(&self, line: u32, thread_id: i64) -> Result<()> {
        anyhow::ensure!(!self.attached, "External process source revision is unverified; source-coordinate execution is unavailable");
        if !self.capabilities.goto_targets {
            bail!(
                "this debug adapter cannot move the instruction pointer. Neither it nor drop \
                 frame is available here, so the only way back is to start the session again."
            );
        }
        let (path, target_line) = self
            .mapping
            .to_generated(line)
            .context("that line is prose, not code — there is nothing there to jump to")?;

        let body = self
            .adapter
            .request(
                "gotoTargets",
                json!({
                    "source": { "path": path.to_string_lossy() },
                    "line": target_line + 1,
                }),
            )
            .await?;
        let target = body
            .get("targets")
            .and_then(Value::as_array)
            .and_then(|targets| targets.first())
            .and_then(|target| target.get("id"))
            .and_then(Value::as_i64)
            .context(
                "the adapter offers no jump target on that line — a line inside a different \
                 function, or one the compiler removed, cannot be jumped to",
            )?;

        self.adapter
            .request("goto", json!({ "threadId": thread_id, "targetId": target }))
            .await
            .with_context(|| {
                // The adapter's own message for this is routinely empty, and
                // the cause is almost always the same one: the pointer can
                // only move within the frame you are stopped in. Arriving
                // somewhere else would arrive with the wrong locals, so the
                // constraint is the protocol's, not ours.
                format!(
                    "could not move the instruction pointer to line {line}. It has to be a line \
                     in the function you are stopped in — stepping out of that function first is \
                     the usual reason this fails."
                )
            })?;
        Ok(())
    }

    /// Change a variable's value in the running program.
    pub async fn set_variable(&self, container: i64, name: &str, value: &str) -> Result<Variable> {
        if !self.capabilities.set_variable {
            bail!("this debug adapter cannot change a variable's value");
        }
        let body = self
            .adapter
            .request(
                "setVariable",
                json!({ "variablesReference": container, "name": name, "value": value }),
            )
            .await?;
        Ok(Variable {
            name: name.to_string(),
            writable_container: Some(container),
            value: body
                .get("value")
                .and_then(Value::as_str)
                .unwrap_or("")
                .to_string(),
            type_name: body.get("type").and_then(Value::as_str).map(str::to_string),
            variables_reference: body
                .get("variablesReference")
                .and_then(Value::as_i64)
                .unwrap_or(0),
        })
    }

    /// Ask the adapter to assign to an expression in a reported frame.
    pub async fn set_expression(&self, frame: i64, expression: &str, value: &str) -> Result<Variable> {
        anyhow::ensure!(self.capabilities.set_expression, "This adapter does not support setting expression values");
        anyhow::ensure!(!expression.trim().is_empty() && expression.len() <= 4096 && value.len() <= 16_384,
            "Use an expression up to 4 KiB and a value up to 16 KiB");
        let body = self.adapter.request("setExpression", json!({
            "frameId": frame, "expression": expression, "value": value,
        })).await?;
        Ok(Variable {
            name: expression.to_owned(),
            value: body.get("value").and_then(Value::as_str).unwrap_or("").to_owned(),
            type_name: body.get("type").and_then(Value::as_str).map(str::to_owned),
            variables_reference: body.get("variablesReference").and_then(Value::as_i64).unwrap_or(0),
            writable_container: None,
        })
    }

    pub async fn active_exception_selection(&self) -> ExceptionSelection {
        self.exception_filters.lock().await.clone().unwrap_or_default()
    }

    /// Break where an exception is raised rather than where it surfaced.
    pub async fn set_exception_breakpoints(&self, filters: &[String]) -> Result<()> {
        self.set_exception_selection(filters, &[]).await
    }

    // A conditional filter replaces its unconditional ID. Sending both would
    // let the unconditional entry match every exception for that filter.
    pub async fn set_exception_selection(&self, filters: &[String], options: &[ExceptionFilterOption]) -> Result<()> {
        anyhow::ensure!(options.is_empty() || self.capabilities.exception_filter_options,
            "This adapter does not support exception filter conditions");
        let mut seen = std::collections::HashSet::new();
        anyhow::ensure!(filters.len().saturating_add(options.len()) <= self.capabilities.exception_filters.len() &&
            filters.iter().chain(options.iter().map(|option| &option.filter_id)).all(|id|
                seen.insert(id) && self.capabilities.exception_filters.iter().any(|filter| &filter.id == id)),
            "Choose distinct exception filters reported by this debugger");
        anyhow::ensure!(options.iter().all(|option| !option.condition.trim().is_empty() &&
            option.condition.len() <= 4096 && !option.condition.contains('\0')),
            "Use an exception filter condition between 1 and 4096 bytes");
        let selection = ExceptionSelection { filters: filters.to_vec(), options: options.to_vec() };
        let _transition = self.breakpoint_transition.lock().await;
        if !self.breakpoint_suppression_active() {
            self.deliver_exception_breakpoints(&selection).await?;
        }
        *self.exception_filters.lock().await = Some(selection);
        Ok(())
    }

    /// Step into a target selected from the current frame's adapter response.
    pub async fn step_into_target(&self, thread_id: i64, target_id: i64) -> Result<()> {
        anyhow::ensure!(self.capabilities.step_in_targets, "This adapter does not support Smart Step Into");
        anyhow::ensure!(!self.breakpoint_suppression_active(), "Wait for the forced movement to finish");
        self.adapter.request("stepIn", json!({ "threadId": thread_id, "targetId": target_id })).await?;
        Ok(())
    }

    /// Prefer a current adapter inventory. Event-only adapters report observed changes.
    pub async fn modules(&self) -> Result<ModuleInventory> {
        if self.capabilities.modules_request {
            let body = self.adapter.request("modules", json!({
                "startModule": 0, "moduleCount": MODULE_LIMIT,
            })).await?;
            let rows = body.get("modules").and_then(Value::as_array)
                .context("The adapter did not return a module list")?;
            let mut ids = std::collections::HashSet::new();
            let modules = rows.iter().take(MODULE_LIMIT).map(|row| {
                let id = module_id(row).context("The adapter returned an invalid module identity")?;
                anyhow::ensure!(ids.insert(id), "The adapter returned duplicate modules");
                debug_module(row).context("The adapter returned a module without a name")
            }).collect::<Result<Vec<_>>>()?;
            let truncated = rows.len() > MODULE_LIMIT || body.get("totalModules")
                .and_then(Value::as_u64).is_some_and(|total| total > modules.len() as u64);
            return Ok(ModuleInventory { modules, snapshot: true, truncated });
        }
        let events = self.module_events.lock().unwrap();
        Ok(ModuleInventory { modules: events.rows.values().cloned().collect(), snapshot: false, truncated: events.truncated })
    }

    /// The browser supplies zero-based UTF-16 offsets in a single-line draft.
    pub async fn complete_expression(&self, frame: i64, text: &str, cursor: usize) -> Result<Vec<ExpressionCompletion>> {
        anyhow::ensure!(self.capabilities.expression_completions, "This adapter does not provide expression suggestions");
        anyhow::ensure!(text.len() <= 4096 && !text.contains(['\r', '\n', '\0']) && utf16_boundary(text, cursor),
            "Use a single-line expression up to 4096 bytes and a valid caret position");
        let response = self.adapter.request("completions", json!({
            "frameId": frame, "text": text, "column": cursor + 1,
        })).await?;
        decode_expression_completions(&response, text, cursor)
    }

    pub async fn disassemble(&self, reference: &str) -> Result<Vec<DisassembledInstruction>> {
        anyhow::ensure!(self.capabilities.disassemble, "This adapter does not report disassembly");
        let body = self.adapter.request("disassemble", json!({
            "memoryReference": reference,
            "instructionOffset": 0,
            "instructionCount": DISASSEMBLY_WINDOW,
            "resolveSymbols": true,
        })).await?;
        decode_disassembly(&body)
    }

    pub async fn exception_info(&self, thread_id: i64) -> Result<ExceptionInfo> {
        anyhow::ensure!(self.capabilities.exception_info, "This adapter does not report exception details");
        let response = self.adapter.request("exceptionInfo", json!({ "threadId": thread_id })).await?;
        let text = |value: &Value, key: &str, limit| {
            value.get(key).and_then(Value::as_str).filter(|text| !text.is_empty())
                .map(|text| text.chars().take(limit).collect::<String>())
        };
        let details = response.get("details").unwrap_or(&Value::Null);
        Ok(ExceptionInfo {
            id: text(&response, "exceptionId", 1024).context("The adapter omitted the exception identity")?,
            break_mode: text(&response, "breakMode", 64).context("The adapter omitted the exception break mode")?,
            description: text(&response, "description", 4096),
            message: text(details, "message", 4096),
            type_name: text(details, "fullTypeName", 1024).or_else(|| text(details, "typeName", 1024)),
            stack_trace: text(details, "stackTrace", 32768),
        })
    }

    /// Which calls on this line could be stepped into.
    pub async fn step_in_targets(&self, frame_id: i64) -> Result<Vec<(i64, String)>> {
        if !self.capabilities.step_in_targets {
            return Ok(Vec::new());
        }
        let body = self
            .adapter
            .request("stepInTargets", json!({ "frameId": frame_id }))
            .await?;
        Ok(body
            .get("targets")
            .and_then(Value::as_array)
            .cloned()
            .unwrap_or_default()
            .iter()
            .filter_map(|t| {
                Some((
                    t.get("id")?.as_i64()?,
                    t.get("label")?.as_str()?.to_string(),
                ))
            })
            .collect())
    }

    pub async fn shutdown(&self) {
        let java_host = self.java_host.lock().await.take();
        if let Some(mut host) = java_host {
            // The owned JVM must stay alive long enough to stop its debuggee.
            let _ = tokio::time::timeout(Duration::from_secs(3), self.adapter.request(
                "disconnect", json!({"terminateDebuggee": true}),
            )).await;
            host.shutdown().await;
        } else {
            // Stop the child before the connection that owns its server.
            self.adapter.disconnect(!self.attached).await;
            if let Some(parent) = &self.parent {
                parent.disconnect(!self.attached).await;
            }
        }
        if let Some(terminal) = &self.terminal {
            let code = self.exit().and_then(|exit| exit.code).and_then(|code| code.try_into().ok());
            terminal.0.finish_debug(code);
        }
    }
}
</storycode:copy>
<a id="f-3c41c22e0551-wait_for_event"></a>
### `wait_for_event`

<storycode:copy id="f-3c41c22e0551-wait_for_event">
/// Wait for one named event.
async fn wait_for_event(
    events: &mut broadcast::Receiver<Event>,
    name: &str,
    timeout: Duration,
) -> Result<Event> {
    let deadline = tokio::time::Instant::now() + timeout;
    loop {
        let remaining = deadline.saturating_duration_since(tokio::time::Instant::now());
        if remaining.is_zero() {
            bail!("timed out waiting for the adapter's `{name}` event");
        }
        match tokio::time::timeout(remaining, events.recv()).await {
            Ok(Ok(event)) if event.event == name => return Ok(event),
            Ok(Ok(_)) => {}
            Ok(Err(broadcast::error::RecvError::Lagged(_))) => {}
            _ => bail!("the adapter ended before sending `{name}`"),
        }
    }
}
</storycode:copy>
<a id="f-3c41c22e0551-merge"></a>
### `merge`

<storycode:copy id="f-3c41c22e0551-merge">
/// Merge `extra` over `base`, one level deep.
fn merge(base: &mut Value, extra: &Value) {
    let (Some(base), Some(extra)) = (base.as_object_mut(), extra.as_object()) else {
        return;
    };
    for (key, value) in extra {
        base.insert(key.clone(), value.clone());
    }
}
</storycode:copy>
<a id="debug-source-admission-tests"></a>
### Exercise source admission without starting a provider

The opt-in .NET launch witness runs caught exceptions with an active filter,
a cleared selection, and an adapter condition that names only the second
exception type. It checks the stop reason and the reported exception identity.
When the adapter lacks hit counts or logpoints, it also checks that neither
request accidentally stops the program.

The disassembly decoder checks required display fields and rejects responses
that exceed the requested window. The owned-process witness also verifies the
DAP request and confirms the opaque handle comes from the stopped stack.

These checks change physical source after capture and demand refusal before
the adapter-start call. They also demonstrate that a late disk change cannot
replace the hash retained by a launch mapping. Actual adapter and host flows
remain separate integration receipts.

Two endpoint fixtures check the attachment boundary over ordinary loopback
TCP. The Node supervisor issues its reverse request after configuration. Only
the sibling receives stack reads, and both connections detach with process
termination disabled. A supplied source path still grants no authored-source
authority to either attachment. The runner-owned test host uses the same
wire handshake with an admitted process ID. Its breakpoint must bind before
configuration completes, its frame keeps the captured source hash, and Stop
asks the adapter to terminate it.

<storycode:copy id="debug-source-admission-tests">
#[cfg(test)]
mod source_admission_tests {
    use super::*;
    #[test]
    fn expression_completions_validate_utf16_ranges() {
        let rows = decode_expression_completions(&json!({"targets":[
            {"label":"value","start":3,"length":1,"selectionStart":1,"selectionLength":2},
            {"label":"split pair","start":2,"length":1},
            {"label":"invalid range","start":3,"length":4},
            {"label":"append"},
        ]}), "😀v", 3).unwrap();
        assert_eq!(rows.len(), 2);
        assert_eq!((rows[0].start, rows[0].length, rows[0].selection_start, rows[0].selection_length), (2, 1, 1, 2));
        assert_eq!((rows[1].start, rows[1].length), (3, 0));
    }

    #[test]
    fn disassembly_decodes_only_bounded_display_rows() {
        let row = json!({"address":"0x1234","instruction":"ret","instructionBytes":"c3","symbol":"return_here"});
        let reading = decode_disassembly(&json!({"instructions":[row.clone()]})).unwrap();
        assert_eq!(reading[0].address, "0x1234");
        assert_eq!(reading[0].instruction, "ret");
        assert_eq!(reading[0].bytes.as_deref(), Some("c3"));
        assert_eq!(reading[0].symbol.as_deref(), Some("return_here"));
        assert!(decode_disassembly(&json!({"instructions":[{"instruction":"ret"}]})).is_err());
        assert!(decode_disassembly(&json!({"instructions":vec![row; DISASSEMBLY_WINDOW + 1]})).is_err());
    }

    // A real TCP exchange checks the attach ordering and the disconnect bit;
    // matching path text must not confer source authority on an external target.
    #[tokio::test]
    async fn endpoint_attach_detaches_and_keeps_frames_unverified() {
        assert_endpoint_attach(false, false, false).await;
    }

    #[tokio::test]
    async fn node_endpoint_attach_follows_the_exact_child_and_detaches_both_connections() {
        assert_endpoint_attach(true, false, false).await;
    }

    #[tokio::test]
    async fn owned_process_attach_binds_source_and_terminates_on_stop() {
        assert_endpoint_attach(false, true, false).await;
    }

    #[tokio::test]
    async fn explicit_process_attach_detaches_and_keeps_frames_unverified() {
        assert_endpoint_attach(false, false, true).await;
    }

    #[tokio::test]
    #[ignore = "requires a .NET 10 SDK and netcoredbg on PATH"]
    async fn managed_process_attach_keeps_external_app_running() {
        use tokio::io::{AsyncBufReadExt, BufReader};
        let root = tempfile::tempdir().unwrap();
        let source = root.path().join("Program.cs");
        std::fs::write(&source, "System.Console.WriteLine(\"ready\"); System.Threading.Thread.Sleep(60000);").unwrap();
        std::fs::write(root.path().join("App.csproj"),
            r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>"#).unwrap();
        let build = tokio::process::Command::new("dotnet").args(["build", "--nologo"])
            .current_dir(root.path()).output().await.unwrap();
        assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stdout));
        let mut app = tokio::process::Command::new("dotnet")
            .arg(root.path().join("bin/Debug/net10.0/App.dll"))
            .stdout(std::process::Stdio::piped()).kill_on_drop(true).spawn().unwrap();
        let mut output = BufReader::new(app.stdout.take().unwrap()).lines();
        let ready = tokio::time::timeout(std::time::Duration::from_secs(10), output.next_line()).await.unwrap().unwrap();
        assert_eq!(ready.as_deref(), Some("ready"));
        let adapter = crate::adapter_for_language("csharp", root.path()).unwrap();
        let (_, pid_argument) = hick_plugins::process_attach("csharp").unwrap();
        let pid = app.id().and_then(std::num::NonZeroU32::new).unwrap();
        if let Some(discover) = hick_plugins::process_discovery("csharp") {
            let listed = discover(None).unwrap();
            let process = listed.iter().find(|process| process.pid == pid).expect("fixture app listed");
            let confirmed = discover(Some(pid)).unwrap();
            assert_eq!(confirmed[0].start_time, process.start_time);
        }
        let session = Session::attach_to_process(
            adapter, pid_argument, pid,
            Arc::new(Mapping::identity(&source)),
        ).await.unwrap();
        assert!(!session.threads().await.unwrap().is_empty());
        assert!(session.primary_source_hash().is_none());
        session.pause().await.unwrap();
        let stopped = session.wait_for_stop(std::time::Duration::from_secs(5)).await.unwrap().unwrap();
        let frames = session.stack(stopped.thread_id).await.unwrap();
        assert!(!frames.is_empty());
        assert!(frames.iter().all(|frame| !frame.in_document));
        session.shutdown().await;
        assert!(app.try_wait().unwrap().is_none(), "Detach must leave the app running");
        app.kill().await.unwrap();
        if let Some(discover) = hick_plugins::process_discovery("csharp") {
            assert!(discover(Some(pid)).unwrap().is_empty());
        }
    }

    #[tokio::test]
    #[ignore = "requires a .NET 10 SDK and netcoredbg on PATH"]
    async fn managed_launch_applies_exception_filters_before_user_code() {
        let root = tempfile::tempdir().unwrap();
        let source = root.path().join("Program.cs");
        std::fs::write(&source, r#"
try {
    throw new System.ArgumentException("ignore this type");
} catch (System.ArgumentException) {
    System.Console.WriteLine("caught argument");
}
try {
    throw new System.InvalidOperationException("launch filter witness");
} catch (System.InvalidOperationException) {
    System.Console.WriteLine("caught");
}
"#).unwrap();
        std::fs::write(root.path().join("App.csproj"),
            r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>"#).unwrap();
        let build = tokio::process::Command::new("dotnet").args(["build", "--nologo"])
            .current_dir(root.path()).output().await.unwrap();
        assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stdout));
        let adapter = crate::adapter_for_language("csharp", root.path()).unwrap();
        let start = |selection: ExceptionSelection| Launch {
                adapter: adapter.command.clone(),
                transport: adapter.transport.clone(),
                adapter_extra: adapter.launch_extra.clone(),
                multi_session: adapter.multi_session,
                program: root.path().join("bin/Debug/net10.0/App.dll"),
                cwd: root.path().to_owned(),
                extra: json!({}),
                function_breakpoints: Vec::new(),
                exception_filters: Some(selection),
            };
        for filters in [vec!["all".to_owned()], vec![]] {
            let expect_exception = !filters.is_empty();
            let (session, _) = Session::start_with_sources(
                start(ExceptionSelection { filters: filters.clone(), options: Vec::new() }),
                Arc::new(Mapping::identity(&source)), &[], &[],
            ).await.unwrap();
            assert_eq!(session.active_exception_selection().await.filters, filters);
            let stopped = tokio::time::timeout(std::time::Duration::from_secs(10), session.wait_until_stop())
                .await.expect("adapter reports a stop or clean exit").unwrap();
            if expect_exception {
                assert_eq!(stopped.unwrap().reason, "exception");
            } else {
                assert!(stopped.is_none(), "cleared filters should let the caught exception run");
                assert_eq!(session.exit().and_then(|exit| exit.code), Some(0));
            }
            session.shutdown().await;
        }

        let breakpoint = Breakpoint { line: 2, condition: None, hit_condition: None, log_message: None };
        let (session, _) = Session::start_with_sources(
            start(ExceptionSelection::default()), Arc::new(Mapping::identity(&source)), &[breakpoint], &[],
        ).await.unwrap();
        let at_throw = session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        assert_eq!(at_throw.reason, "breakpoint");
        let option = ExceptionFilterOption { filter_id: "all".to_owned(),
            condition: "System.InvalidOperationException".to_owned() };
        assert!(session.set_exception_selection(&["all".to_owned()], std::slice::from_ref(&option)).await.is_err());
        session.set_exception_selection(&[], std::slice::from_ref(&option)).await.unwrap();
        session.step(Step::Continue, at_throw.thread_id, None).await.unwrap();
        let caught = session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        assert_eq!(caught.reason, "exception");
        let details = session.exception_info(caught.thread_id).await.unwrap();
        assert_eq!(details.id.rsplit('/').next(), Some("System.InvalidOperationException"));
        session.shutdown().await;

        let (restarted, _) = Session::start_with_sources(
            start(ExceptionSelection { filters: Vec::new(), options: vec![option.clone()] }),
            Arc::new(Mapping::identity(&source)), &[], &[],
        ).await.unwrap();
        assert_eq!(restarted.active_exception_selection().await.options, [option]);
        let caught = restarted.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        assert_eq!(caught.reason, "exception");
        let details = restarted.exception_info(caught.thread_id).await.unwrap();
        assert_eq!(details.id.rsplit('/').next(), Some("System.InvalidOperationException"));
        let capabilities = restarted.capabilities().clone();
        restarted.shutdown().await;

        let mut unsupported = Vec::new();
        if !capabilities.log_points {
            unsupported.push(Breakpoint {
                line: 2, condition: None, hit_condition: None, log_message: Some("reached".into()),
            });
        }
        if !capabilities.hit_conditional_breakpoints {
            unsupported.push(Breakpoint {
                line: 7, condition: None, hit_condition: Some("3".into()), log_message: None,
            });
        }
        if !unsupported.is_empty() {
            let (session, statuses) = Session::start_with_sources(start(ExceptionSelection::default()),
                Arc::new(Mapping::identity(&source)), &unsupported, &[]).await.unwrap();
            assert_eq!(statuses.len(), unsupported.len());
            assert!(statuses.iter().all(|status| status.state == BindState::Refused));
            let stopped = tokio::time::timeout(std::time::Duration::from_secs(10), session.wait_until_stop())
                .await.expect("adapter reports clean exit").unwrap();
            assert!(stopped.is_none(), "unsupported options must never create an ordinary breakpoint");
            assert_eq!(session.exit().and_then(|exit| exit.code), Some(0));
            session.shutdown().await;
        }
    }

    async fn assert_endpoint_attach(multi_session: bool, owned: bool, external_pid: bool) {
        use tokio::io::{AsyncBufReadExt, AsyncReadExt, AsyncWriteExt, BufReader};
        use tokio::net::TcpStream;
        async fn serve_connection(
            stream: TcpStream,
            path: PathBuf,
            attach_arguments: Value,
            child: Option<Value>,
            owned: bool,
        ) -> Vec<String> {
            let (read, mut write) = stream.into_split();
            let mut read = BufReader::new(read);
            let mut commands = Vec::new();
            let mut acknowledged = false;
            loop {
                let mut length = 0;
                loop {
                    let mut header = String::new();
                    assert!(read.read_line(&mut header).await.unwrap() > 0);
                    if header == "\r\n" { break; }
                    if let Some(value) = header.strip_prefix("Content-Length:") {
                        length = value.trim().parse::<usize>().unwrap();
                    }
                }
                let mut bytes = vec![0; length];
                read.read_exact(&mut bytes).await.unwrap();
                let request: Value = serde_json::from_slice(&bytes).unwrap();
                let command = request["command"].as_str().unwrap();
                if request["type"] == "response" {
                    assert!(child.is_some());
                    assert_eq!(command, "startDebugging");
                    assert_eq!(request["request_seq"], 3);
                    assert_eq!(request["success"], true);
                    acknowledged = true;
                    continue;
                }
                commands.push(command.to_owned());
                if command == "disconnect" {
                    assert_eq!(request["arguments"]["terminateDebuggee"], owned);
                    assert_eq!(acknowledged, child.is_some());
                    return commands;
                }
                if command == "attach" {
                    assert_eq!(request["arguments"], attach_arguments);
                }
                let body = match command {
                    "initialize" if owned => json!({"supportsDisassembleRequest":true,"supportsCompletionsRequest":true}),
                    "completions" => {
                        assert_eq!(request["arguments"], json!({"frameId":7,"text":"😀v","column":4}));
                        json!({"targets":[{"label":"value","start":3,"length":1}]})
                    }
                    "disassemble" => {
                        assert!(owned);
                        assert_eq!(request["arguments"], json!({
                            "memoryReference":"opaque-ip", "instructionOffset":0,
                            "instructionCount":DISASSEMBLY_WINDOW, "resolveSymbols":true,
                        }));
                        json!({"instructions":[{"address":"0x42","instruction":"ret"}]})
                    }
                    "setBreakpoints" => {
                        assert!(owned);
                        assert_eq!(request["arguments"]["source"]["path"], json!(path));
                        assert_eq!(request["arguments"]["breakpoints"][0]["line"], 1);
                        json!({"breakpoints":[{"id":9,"line":1,"verified":true}]})
                    }
                    "stackTrace" => json!({"totalFrames":1,"stackFrames":[{
                        "id":7,"name":"external","line":1,"instructionPointerReference":"opaque-ip",
                        "source":{"path":path,"sourceReference":if owned { 0 } else { 12 }}
                    }]}),
                    _ => json!({}),
                };
                let response = json!({"seq":1,"type":"response","request_seq":request["seq"],
                    "success":true,"command":command,"body":body});
                write.write_all(&crate::protocol::frame(&response)).await.unwrap();
                if command == "attach" {
                    let event = json!({"seq":2,"type":"event","event":"initialized"});
                    write.write_all(&crate::protocol::frame(&event)).await.unwrap();
                }
                if command == "configurationDone" && let Some(configuration) = &child {
                    let reverse = json!({"seq":3,"type":"request","command":"startDebugging",
                        "arguments":{"request":"attach","configuration":configuration}});
                    write.write_all(&crate::protocol::frame(&reverse)).await.unwrap();
                }
                write.flush().await.unwrap();
            }
        }
        let root = tempfile::tempdir().unwrap();
        let path = root.path().join("main.py");
        std::fs::write(&path, "answer=41\n").unwrap();
        let mapping = Arc::new(Mapping::identity(&path));
        let listener = tokio::net::TcpListener::bind(("127.0.0.1", 0)).await.unwrap();
        let port = listener.local_addr().unwrap().port();
        let process_id = std::num::NonZeroU32::new(12345).unwrap();
        let arguments = if owned { json!({"processId":process_id.get()}) }
            else if external_pid { json!({"processId":process_id.get()}) }
            else if multi_session { json!({"type":"pwa-node","port":55123}) }
            else { json!({"justMyCode":false}) };
        let parent_arguments = arguments.clone();
        let child = multi_session.then(|| json!({"type":"pwa-node","__pendingTargetId":"owned-child"}));
        let source_path = path.clone();
        let server = tokio::spawn(async move {
            let (parent, _) = listener.accept().await.unwrap();
            let parent = tokio::spawn(serve_connection(parent, path.clone(), parent_arguments, child.clone(), owned));
            let sibling = if let Some(arguments) = child {
                let (stream, _) = listener.accept().await.unwrap();
                Some(serve_connection(stream, path, arguments, None, false).await)
            } else { None };
            (parent.await.unwrap(), sibling)
        });
        if owned {
            let source_hash = mapping.source_hash(&source_path).unwrap();
            let launch = Launch {
                function_breakpoints: Vec::new(),
                exception_filters: None,
                adapter: Vec::new(),
                transport: crate::adapter::Transport::Attached(port),
                adapter_extra: json!({}),
                multi_session: false,
                program: source_path,
                cwd: root.path().to_path_buf(),
                extra: json!({"processId": 1}),
            };
            let breakpoint = Breakpoint { line: 0, condition: None, hit_condition: None, log_message: None };
            let (session, statuses) = Session::attach_to_owned_process(
                launch, process_id, mapping, &[breakpoint], &[], None,
            ).await.unwrap();
            assert_eq!(statuses[0].state, BindState::Bound);
            assert_eq!(session.primary_source_hash().as_deref(), Some(source_hash.as_str()));
            let frames = session.stack(1).await.unwrap();
            assert!(frames[0].in_document);
            assert_eq!(frames[0].source_hash.as_deref(), Some(source_hash.as_str()));
            let reference = frames[0].instruction_reference.as_deref().unwrap();
            let instructions = session.disassemble(reference).await.unwrap();
            assert_eq!(instructions[0].instruction, "ret");
            let suggestions = session.complete_expression(frames[0].id, "😀v", 3).await.unwrap();
            assert_eq!((suggestions[0].start, suggestions[0].length), (2, 1));
            session.shutdown().await;
            let (commands, _) = server.await.unwrap();
            assert_eq!(commands, ["initialize", "attach", "setBreakpoints", "configurationDone", "stackTrace", "disassemble", "completions", "disconnect"]);
            return;
        }
        let session = if external_pid {
            let adapter = crate::Discovered {
                adapter: "netcoredbg",
                launch_keys: hick_plugins::DebugLaunchKeys::NONE,
                command: Vec::new(),
                transport: crate::Transport::Attached(port),
                hosted: false,
                multi_session: false,
                launch_extra: json!({}),
                origin: "machine",
            };
            Session::attach_to_process(adapter, "processId", process_id, mapping).await.unwrap()
        } else {
            Session::attach_to_endpoint(port, arguments, mapping).await.unwrap()
        };
        assert!(session.observation_source.is_none());
        assert!(session.primary_source_hash().is_none());
        assert!(session.set_breakpoints(&[Breakpoint { line:0, condition:None, hit_condition:None, log_message:None }]).await.is_err());
        let frames = session.stack(1).await.unwrap();
        assert_eq!(frames.len(), 1);
        assert!(!frames[0].in_document);
        assert!(frames[0].line.is_none() && frames[0].source_hash.is_none());
        assert_eq!(frames[0].source_reference, Some(12));
        assert!(session.run_to(0, 1).await.is_err());
        assert!(session.jump_to(0, 1).await.is_err());
        session.shutdown().await;
        let (parent, child) = server.await.unwrap();
        if let Some(child) = child {
            assert_eq!(parent, ["initialize", "attach", "configurationDone", "disconnect"]);
            assert_eq!(child, ["initialize", "attach", "configurationDone", "stackTrace", "disconnect"]);
        } else {
            assert_eq!(parent, ["initialize", "attach", "configurationDone", "stackTrace", "disconnect"]);
        }
    }

    #[test]
    fn module_launch_omits_only_explicitly_cleared_program() {
        let mut arguments = json!({"program":null,"module":"pytest","args":["test_x.py"]});
        omit_cleared_module_program(&mut arguments);
        assert!(arguments.get("program").is_none());
        assert_eq!(arguments["module"], "pytest");
        for mut unchanged in [json!({"program":"main.py","module":"x"}), json!({"program":null}), json!({"program":"main.py"})] {
            let original = unchanged.clone();
            omit_cleared_module_program(&mut unchanged);
            assert_eq!(unchanged, original);
        }
    }
    #[test]
    fn launch_positions_require_pinned_and_current_bytes_before_adapter_start() {
        let root = tempfile::tempdir().unwrap();
        let path = root.path().join("main.py");
        std::fs::write(&path, "value=1\n").unwrap();
        let mapping = Arc::new(Mapping::identity(&path));
        let expected = mapping.source_hash(&path).unwrap();
        let set = SourceBreakpoints {
            source: String::new(),
            document: path.clone(),
            source_hash: Some(expected),
            breakpoints: vec![],
        };
        assert!(Session::checked_mapping(mapping.clone(), std::slice::from_ref(&set)).is_ok());
        std::fs::write(&path, "value=2\n").unwrap();
        assert!(Session::checked_mapping(mapping, std::slice::from_ref(&set)).is_err());
    }
    #[test]
    fn requested_plain_source_joins_only_the_initial_snapshot() {
        let root = tempfile::tempdir().unwrap();
        let primary = root.path().join("main.py");
        let other = root.path().join("helper.py");
        std::fs::write(&primary, "import helper\n").unwrap();
        std::fs::write(&other, "answer=41\n").unwrap();
        let mapping = Arc::new(Mapping::identity(&primary));
        assert!(mapping.source_hash(&other).is_none());
        let hash = Mapping::source_digest(b"answer=41\n");
        let set = SourceBreakpoints {
            source: "hick:///helper.py".into(),
            document: other.clone(),
            source_hash: Some(hash.clone()),
            breakpoints: vec![],
        };
        let pinned = Session::checked_mapping(mapping, std::slice::from_ref(&set)).unwrap();
        assert_eq!(pinned.source_hash(&other), Some(hash.clone()));
        std::fs::write(&other, "answer=42\n").unwrap();
        assert_eq!(pinned.source_hash(&other), Some(hash));
        assert!(Session::checked_mapping(pinned, std::slice::from_ref(&set)).is_err());
    }
}
</storycode:copy>

<a id="f-3c41c22e0551-tests"></a>
### `tests`

<storycode:copy id="f-3c41c22e0551-tests">
#[cfg(test)]
#[path = "session/tests/tests.rs"]
mod tests;
</storycode:copy>

### Assemble `crates/hick-dap/src/session.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

## Read literal source bytes supplied by a stopped adapter

A positive adapter source reference names no filesystem path. Bound the reference,
text bytes and MIME metadata, and return literal content only. The shared
[stopped-frame admission](../../../debug-adapter-sources.md) checks that the
current frame actually reported the reference; this low-level transport method
alone grants no workspace edit, navigation or breakpoint authority.

<storycode:copy id="debug-adapter-source-content">
impl Session {
    /// Read bytes owned by the adapter, never a same-named workspace file.
    pub async fn source_content(&self, reference: i64) -> Result<(String, Option<String>)> {
        if !(1..=i32::MAX as i64).contains(&reference) { bail!("Adapter source reference is invalid"); }
        let body = self.adapter.request("source", json!({"sourceReference":reference})).await?;
        let content = body.get("content").and_then(Value::as_str).context("Adapter returned no readable source content")?;
        if content.len() > 8 * 1024 * 1024 { bail!("Adapter source exceeds the 8 MiB reading budget"); }
        let mime = match body.get("mimeType") {
            None | Some(Value::Null) => None,
            Some(Value::String(value)) if value.len() <= 256 && !value.chars().any(char::is_control) => Some(value.clone()),
            _ => bail!("Adapter returned an invalid source MIME observation"),
        };
        Ok((content.to_owned(), mime))
    }

}
</storycode:copy>

<storycode:file path="crates/hick-dap/src/session.rs"><storycode:paste select="#f-3c41c22e0551-source_breakpoints"/><storycode:paste select="#f-3c41c22e0551-private_capture_session"/><storycode:paste select="#f-3c41c22e0551-Capabilities"/><storycode:paste select="#f-3c41c22e0551-ExceptionFilter"/><storycode:paste select="#f-3c41c22e0551-impl-Capabilities"/><storycode:paste select="#f-3c41c22e0551-Breakpoint"/><storycode:paste select="#f-3c41c22e0551-SourceBreakpoints"/><storycode:paste select="#f-3c41c22e0551-BreakpointStatus"/><storycode:paste select="#f-3c41c22e0551-BindState"/><storycode:paste select="#f-3c41c22e0551-impl-BindState"/><storycode:paste select="#f-3c41c22e0551-stopped_from"/><storycode:paste select="#f-3c41c22e0551-stack_frame"/><storycode:paste select="#f-3c41c22e0551-use_declaration"/><storycode:paste select="#debug-thread-observations"/><storycode:paste select="#debug-thread-observation-tests"/><storycode:paste select="#f-3c41c22e0551-Variable"/><storycode:paste select="#f-3c41c22e0551-Exit"/><storycode:paste select="#f-3c41c22e0551-Stopped"/><storycode:paste select="#f-3c41c22e0551-Step"/><storycode:paste select="#f-3c41c22e0551-impl-Step"/><storycode:paste select="#f-3c41c22e0551-Session"/><storycode:paste select="#f-3c41c22e0551-use_declaration-2"/><storycode:paste select="#f-3c41c22e0551-Launch"/><storycode:paste select="#f-3c41c22e0551-wait_for_start_debugging"/><storycode:paste select="#debug-launch-source-admission"/><storycode:paste select="#f-3c41c22e0551-impl-Session"/><storycode:paste select="#f-3c41c22e0551-wait_for_event"/><storycode:paste select="#f-3c41c22e0551-merge"/><storycode:paste select="#debug-source-admission-tests"/><storycode:paste select="#f-3c41c22e0551-tests"/><storycode:paste select="#debug-adapter-source-content"/></storycode:file>

</storycode:doc>
