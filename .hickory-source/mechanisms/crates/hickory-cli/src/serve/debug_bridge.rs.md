<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/debug_bridge.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-b6fc115ecefd"></a>
## `crates/hickory-cli/src/serve/debug_bridge.rs`

Related contracts: [A Breakpoint That Is Not Bound Yet Is Not Refused](../../../../../guarantees/debugging/a-breakpoint-that-is-not-bound-yet-is-not-refused/contract.md), [Launch the artifact built from the selected compiled project](../../../../../guarantees/debugging/a-compiled-language-launches-what-a-build-produced/contract.md), [Install a supported missing debugger and resume the requested launch](../../../../../guarantees/debugging/a-missing-debugger-is-a-button/contract.md), [A Plain File Has The Same Debugger A Document Has](../../../../../guarantees/debugging/a-plain-file-has-the-same-debugger/contract.md), [An Exception Breakpoint Uses The Adapter's Own Filters](../../../../../guarantees/debugging/an-exception-breakpoint-uses-the-adapters-own-filters/contract.md), [Debugging A Document Never Writes To The Project](../../../../../guarantees/debugging/debugging-never-writes-to-the-project/contract.md), [Observations read beside their captured source](../../../../../guarantees/debugging/source-anchored-observation-reading/contract.md).

<a id="f-b6fc115ecefd-sources"></a>
### `sources`

The app's debugger, on channel `0x03`.
## Why this is not raw DAP
The spec sketched this as "DAP messages the way `0x02` carries LSP ones".
Building it showed that to be the wrong shape, for one reason: DAP speaks
in the coordinates of the file the debugger is running, and the app speaks
in the coordinates of the document a person is reading. Proxying raw DAP
would put that mapping in the browser — a second implementation of the one
thing the session API exists to get right, in the one place least able to
test it.
So the channel carries the session API's own verbs, and the mapping stays
in Rust with the code that already knows how to do it. The client is a
debugger UI, not a debug adapter client.
## What it may not do
Write. There is no edit operation on this channel — document edits go
through the CRDT room and the hashline API, neither of which this holds —
and a session's debuggee runs in a scratch copy that is deleted with it.
That is what makes "no amount of stepping can change the file" a fact
about the plumbing rather than a promise about behaviour.

<storycode:copy id="f-b6fc115ecefd-sources">
//! The app's debugger, on channel `0x03`.
//!
//! ## Why this is not raw DAP
//!
//! The spec sketched this as "DAP messages the way `0x02` carries LSP ones".
//! Building it showed that to be the wrong shape, for one reason: DAP speaks
//! in the coordinates of the file the debugger is running, and the app speaks
//! in the coordinates of the document a person is reading. Proxying raw DAP
//! would put that mapping in the browser — a second implementation of the one
//! thing the session API exists to get right, in the one place least able to
//! test it.
//!
//! So the channel carries the session API's own verbs, and the mapping stays
//! in Rust with the code that already knows how to do it. The client is a
//! debugger UI, not a debug adapter client.
//!
//! ## What it may not do
//!
//! Write. There is no edit operation on this channel — document edits go
//! through the CRDT room and the hashline API, neither of which this holds —
//! and a session's debuggee runs in a scratch copy that is deleted with it.
//! That is what makes "no amount of stepping can change the file" a fact
//! about the plumbing rather than a promise about behaviour.

use anyhow::Context;
use std::path::PathBuf;
use std::sync::Arc;
use std::time::Duration;

use hick_dap::BuildOutput;
use hickory_collab::CHANNEL_DEBUG;
use serde_json::{Value, json};
use tokio::sync::mpsc;

use crate::debug_sessions::Registry;
</storycode:copy>
<a id="f-b6fc115ecefd-protocol"></a>
### `protocol`

<storycode:copy id="f-b6fc115ecefd-protocol">
#[path = "debug_protocol.rs"]
mod protocol;
#[path = "debug_sources.rs"]
mod sources;
</storycode:copy>
<a id="f-b6fc115ecefd-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-b6fc115ecefd-use_declaration">
#[path = "debug_adapter_sources.rs"]
mod adapter_sources;
pub use protocol::{InstallOffer, Request, Response};
</storycode:copy>
<a id="f-b6fc115ecefd-handle"></a>
### `handle`

Session execution and response publication share one operation lifetime. Socket
tasks can run independently so editing never waits for a debuggee, but enqueue
the complete response group while the session mutex is still held. Releasing it
before enqueueing permits a delayed old reading to follow a newer thread change.
The synchronous delivery callback closes that gap without another scheduler or
locking the editor. Evaluation and expansion also carry explicit request/pause
scope so clients can reject superseded answers independently of transport order.

Handle one request and produce the responses to send back.
Returns several because one action often has two answers: a step both
moves and lands somewhere, and the app wants the landing.

A short program can finish during its Start request. Retain its live session
through the response batch even when completion removes it from the registry.
Drain output before sending Finished, while clients can still recognize the
session. The native `run_output` batch has its own wire name so browser-worker
output events retain their separate streaming interface.

Saved test Debug sends one preparation receipt as soon as the saved scope is
admitted. It acknowledges the exact choice and gives slow Cargo and adapter
preparation time to finish. Only the subsequent Started receipt grants a
session. Delivery records the preparation prefix once, including when the
build later fails.

<storycode:copy id="f-b6fc115ecefd-handle">
/// Handle one request and produce the responses to send back.
///
/// Returns several because one action often has two answers: a step both
/// moves and lands somewhere, and the app wants the landing.
#[cfg(test)]
pub async fn handle(
    registry: &Arc<Registry>,
    root: &std::path::Path,
    request: Request,
) -> Vec<Response> {
    handle_with(registry, root, request, |_| {}).await
}

/// Queue a complete response group before releasing the session operation lock.
/// Sockets spawn independent tasks; serial execution alone cannot order replies
/// if an old task is descheduled between returning and enqueueing its answer.
pub async fn dispatch(
    registry: &Arc<Registry>,
    root: &std::path::Path,
    request: Request,
    tx: &mpsc::UnboundedSender<Vec<u8>>,
) {
    let _ = handle_with(registry, root, request, |responses| reply(tx, responses)).await;
}

enum LaunchProgress<'a> {
    Preparing(Response),
    Started(&'a [Response]),
}

// The Rust harness can spend up to 120 seconds in its bounded Cargo and
// metadata phase. Adapter TCP connection and the DAP initialized event each
// allow up to 30 seconds. This permits a bounded client wait. It does not put
// a new cancellation deadline on DAP operations already sent to the adapter.
const TEST_PREPARATION_WAIT_MS: u32 = 180_000;

async fn handle_with(
    registry: &Arc<Registry>,
    root: &std::path::Path,
    request: Request,
    mut deliver: impl FnMut(&[Response]) + Send,
) -> Vec<Response> {
    let output_id = request.session_id().map(str::to_owned);
    let about = about_of(&request);
    let request_id = match &request {
        Request::StartTest(value) => Some(value.request_id.clone()),
        Request::Source(value) => Some(value.request_id.clone()),
        Request::Pause { request_id, .. } | Request::MuteBreakpoints { request_id, .. } | Request::SmartStep { request_id, .. } | Request::FunctionBreakpoints { request_id, .. } | Request::ExceptionInfo { request_id, .. } | Request::SetExpression { request_id, .. } | Request::Modules { request_id, .. } | Request::Disassemble { request_id, .. } | Request::CompleteExpression { request_id, .. } => Some(request_id.clone()),
        Request::Start { request_id, .. }
        | Request::Threads { request_id, .. }
        | Request::SelectThread { request_id, .. }
        | Request::State { request_id, .. }
        | Request::Eval { request_id, .. }
        | Request::Children { request_id, .. }
        | Request::Breakpoints { request_id, .. }
        | Request::SourceBreakpoints { request_id, .. }
        | Request::Step { request_id, .. }
        | Request::Jump { request_id, .. }
        | Request::RunTo { request_id, .. }
        | Request::SetExceptionBreakpoints { request_id, .. }
        | Request::SetVariable { request_id, .. } => request_id.clone(),
        _ => None,
    };
    let lines = lines_of(&request);
    let doc = match &request {
        Request::Start { doc, .. } => Some(doc.clone()),
        Request::StartTest(value) => Some(value.doc.clone()),
        _ => None,
    };
    // Collected out here rather than inside, because the case that needs it
    // is the failing one: a build that fails takes `handle_inner` down the
    // error arm, and anything gathered in there would go with it.
    let mut built: Vec<Value> = Vec::new();
    // Serialize state/evaluation/movement so a receipt cannot cross a resume.
    let operation_live = match request.session_id() {
        Some(id) => registry.get(id).await.ok(),
        None => None,
    };
    let _operation = match &operation_live {
        // Start and Step hold the operation lock while waiting for a stop.
        // Pause signals that waiter without competing to read the stop event.
        Some(_) if matches!(request, Request::Stop { .. } | Request::Pause { .. } | Request::Source(_) | Request::Modules { .. }) => None,
        Some(live)
            if matches!(
                request,
                Request::Breakpoints { .. }
                    | Request::SourceBreakpoints { .. }
                    | Request::MuteBreakpoints { .. }
                    | Request::FunctionBreakpoints { .. }
                    | Request::SetExceptionBreakpoints { .. }
            ) =>
        {
            Some(live.breakpoint_operation.lock().await)
        }
        Some(live) => Some(live.operation.lock().await),
        None => None,
    };
    let mut started_live = None;
    let mut started_operation = None;
    let mut delivered_prefix = 0;
    let mut preparation = None;
    let mut progress = |update: LaunchProgress<'_>| match update {
        LaunchProgress::Preparing(response) => {
            deliver(std::slice::from_ref(&response));
            preparation = Some(response);
            delivered_prefix += 1;
        }
        LaunchProgress::Started(responses) => {
            deliver(responses);
            delivered_prefix += responses.len();
        }
    };
    let result = handle_inner(
        registry,
        root,
        request,
        &mut built,
        &mut started_live,
        &mut started_operation,
        &mut progress,
    )
    .await;
    drop(progress);
    let mut out: Vec<_> = preparation.into_iter().collect();
    // A success already moved its entire Build/Started batch into the live
    // prefix. Remaining build messages precede only the terminal failure.
    if !built.is_empty() {
        out.push(Response::Build {
            request_id: request_id.clone(),
            doc: doc.clone().unwrap_or_default(),
            events: built,
        });
    }
    match result {
        Ok(mut responses) => {
            for response in &mut responses {
                if let Response::Failed {
                    request_id: id,
                    about: operation,
                    ..
                } = response
                {
                    if id.is_none() {
                        *id = request_id.clone();
                    }
                    if operation.is_none() {
                        *operation = Some(about.to_owned());
                    }
                }
            }
            out.extend(responses);
        }
        Err((session, error)) => {
            // Typed, not string-matched: `MissingAdapter` exists so this
            // decision is made on a fact rather than on the wording of a
            // sentence somebody may reword.
            let offer_install = error
                .downcast_ref::<hick_dap::MissingAdapter>()
                .filter(|missing| missing.installable)
                .map(|missing| InstallOffer {
                    kind: "dap".to_string(),
                    language: missing.language.clone(),
                });
            out.push(Response::Failed {
                scope_retired: false,
                request_id,
                doc: if session.is_none() { doc } else { None },
                session,
                message: format!("{error:#}"),
                about: Some(about.to_string()),
                lines,
                offer_install,
            })
        }
    }
    // The operation retains its Live even when Finished reaps the registry.
    // Send output before Finished, so clients still recognize its session.
    let started = out.iter().find_map(|response| match response {
        Response::Started { session, .. } => Some(session.clone()),
        _ => None,
    });
    // A program can finish during Start itself; retain that Live across reaping.
    let output_live = operation_live.as_ref().cloned().or(started_live);
    if let Some(live) = output_live {
        let mut events = live
            .session
            .take_output()
            .into_iter()
            .map(|mut event| {
                if let Some(path) = event.get("source").and_then(Value::as_str) {
                    if let Ok(relative) = std::path::Path::new(path).strip_prefix(root) {
                        event["source"] = json!(relative.to_string_lossy());
                    }
                }
                event
            })
            .collect::<Vec<_>>();
        events.extend(live.take_runner_output().into_iter().filter_map(|row| {
            let (category, text) = match row {
                BuildOutput::Out(text) => ("stdout", text),
                BuildOutput::Err(text) => ("stderr", text),
                _ => return None,
            };
            Some(json!({ "category": category, "text": format!("{text}\n") }))
        }));
        if !events.is_empty() {
            let session = started.or(output_id).or_else(|| {
                out.iter().find_map(|response| match response {
                    Response::Stopped { session, .. }
                    | Response::Finished { session, .. }
                    | Response::Ended { session } => Some(session.clone()),
                    _ => None,
                })
            });
            if let Some(session) = session {
                let at = out
                    .iter()
                    .position(|r| matches!(r, Response::Finished { .. } | Response::Ended { .. }))
                    .unwrap_or(out.len());
                out.insert(at, Response::RunOutput { session, events });
            }
        }
    }
    deliver(&out[delivered_prefix..]);
    out
}
</storycode:copy>
<a id="f-b6fc115ecefd-build_event"></a>
### `build_event`

One build line, in the shape the client's terminal already reads.
`t` is milliseconds since the build started — the same meaning `t` has on
a cell's transcript, so the same component orders them the same way.

<storycode:copy id="f-b6fc115ecefd-build_event">
/// One build line, in the shape the client's terminal already reads.
///
/// `t` is milliseconds since the build started — the same meaning `t` has on
/// a cell's transcript, so the same component orders them the same way.
fn build_event(line: BuildOutput, since: std::time::Instant) -> Value {
    let t = since.elapsed().as_millis() as u64;
    match line {
        BuildOutput::Cmd(text) => json!({ "t": t, "kind": "cmd", "data": text }),
        // A note is this app talking, not the build tool. It is carried as
        // output rather than as a fifth kind because the terminal renders
        // what a person reads, and the indent is how the spec writes it.
        BuildOutput::Note(text) => json!({ "t": t, "kind": "out", "data": format!("  {text}\n") }),
        BuildOutput::Out(text) => json!({ "t": t, "kind": "out", "data": format!("{text}\n") }),
        BuildOutput::Err(text) => json!({ "t": t, "kind": "err", "data": format!("{text}\n") }),
        BuildOutput::Exit(code) => json!({ "t": t, "kind": "exit", "code": code }),
    }
}
</storycode:copy>
<a id="f-b6fc115ecefd-about_of"></a>
### `about_of`

The name of the request, for a failure to point at.

<storycode:copy id="f-b6fc115ecefd-about_of">
/// The name of the request, for a failure to point at.
fn about_of(request: &Request) -> &'static str {
    match request {
        Request::Start { .. } | Request::StartTest(_) => "start",
        Request::Breakpoints { .. } => "breakpoints",
        Request::SourceBreakpoints { .. } => "source_breakpoints",
        Request::State { .. } => "state",
        Request::Threads { .. } => "threads",
        Request::Source(_) => "source",
        Request::SelectThread { .. } => "select_thread",
        Request::Located { .. } => "located",
        Request::Eval { .. } => "eval",
        Request::Pause { .. } => "pause",
        Request::MuteBreakpoints { .. } => "mute_breakpoints",
        Request::Step { .. } => "step",
        Request::SmartStep { .. } => "smart_step",
        Request::ExceptionInfo { .. } => "exception_info",
        Request::Modules { .. } => "modules",
        Request::Disassemble { .. } => "disassemble",
        Request::CompleteExpression { .. } => "complete_expression",
        Request::Jump { .. } => "jump",
        Request::RunTo { .. } => "run_to",
        Request::Children { .. } => "children",
        Request::SetExceptionBreakpoints { .. } => "exception_breakpoints",
        Request::FunctionBreakpoints { .. } => "function_breakpoints",
        Request::SetVariable { .. } => "set_variable",
        Request::SetExpression { .. } => "set_expression",
        Request::Stop { .. } => "stop",
    }
}
</storycode:copy>
<a id="f-b6fc115ecefd-lines_of"></a>
### `lines_of`

The document lines a request is about, when it is about lines.

<storycode:copy id="f-b6fc115ecefd-lines_of">
/// The document lines a request is about, when it is about lines.
fn lines_of(request: &Request) -> Vec<u32> {
    match request {
        Request::StartTest(value) => value.breakpoints.iter().map(|bp| bp.line).collect(),
        Request::Start { breakpoints, .. } | Request::Breakpoints { breakpoints, .. } => {
            breakpoints.iter().map(|b| b.line).collect()
        }
        Request::Jump { line, .. } | Request::RunTo { line, .. } => vec![*line],
        _ => Vec::new(),
    }
}
</storycode:copy>
<a id="f-b6fc115ecefd-Failure"></a>
### `Failure`

<storycode:copy id="f-b6fc115ecefd-Failure">
type Failure = (Option<String>, anyhow::Error);
</storycode:copy>
<a id="debug-observation-admission"></a>
### Admit effects against an observed stop and frame

A delayed callback must not act on a new pause merely because the adapter reused
a frame or variable reference. Require the whole causal scope before effects,
and register composite references only under the frame that reported them.
Source-position effects additionally match the pinned launch-source hash.
A stack read can allocate new adapter frame IDs even while the same thread is
paused. Keep the exact stack sent in the stopped response. Any re-observation
retires that response's frame IDs, source references, and variable references
together before fetching replacements.

<storycode:copy id="debug-observation-admission">
fn intent_ticket(value: Option<&str>) -> anyhow::Result<&str> {
    let value = value.context(
        "Debugger request identity is missing. Refresh this debugger with a compatible client.",
    )?;
    anyhow::ensure!(
        !value.is_empty() && value.len() <= 256 && !value.chars().any(char::is_control),
        "Debugger request identity is invalid. Refresh its controls and retry."
    );
    Ok(value)
}
async fn observed_scope(
    live: &crate::debug_sessions::Live,
    stop: Option<u64>,
    thread: Option<i64>,
    request_id: Option<&str>,
) -> anyhow::Result<(u64, i64)> {
    intent_ticket(request_id)?;
    let actual_stop = *live.stop_generation.lock().await;
    let actual_thread = (*live.thread_id.lock().await)
        .context("The debugger has no stopped thread. Pause it before this operation.")?;
    anyhow::ensure!(
        live.stopped.lock().await.is_some()
            && stop == Some(actual_stop)
            && thread == Some(actual_thread),
        "Debugger observation changed. Read the current stopped frame before trying again."
    );
    Ok((actual_stop, actual_thread))
}
async fn observed_frame(
    live: &crate::debug_sessions::Live,
    stop: u64,
    thread: i64,
    frame: Option<i64>,
) -> anyhow::Result<i64> {
    let frame = frame.context("Select a current stopped frame before this operation.")?;
    anyhow::ensure!(
        live.published_stack.lock().await.as_ref().is_some_and(|stack| {
            stack.stop == stop && stack.thread == thread
                && stack.frame_ids.contains(&frame)
        }),
        "Frame was not reported in the current stopped stack. Read its stack again."
    );
    Ok(frame)
}
async fn retire_observation(live: &crate::debug_sessions::Live) {
    *live.published_stack.lock().await = None;
    live.adapter_sources.lock().await.clear();
    *live.reading.lock().await = None;
    live.value_references.lock().await.clear();
    *live.stop_generation.lock().await += 1;
}
</storycode:copy>

<a id="f-b6fc115ecefd-handle_inner"></a>
### `handle_inner`

Thread discovery is an independent adapter read over a stopped session. Return
the current stop generation beside reported identities. Selection re-reads the
adapter's list, requires that same stop generation and successfully reads the
chosen thread's stack before changing the selection. When the adapter cannot
read that stack, the existing thread remains selected and its previous frames
become history because the request may have invalidated their IDs. Successful
selection publishes the same stack under a fresh observation. The existing per-session
operation lock serializes these reads with stepping and evaluation.

Require either the actual stopped thread or the adapter's explicit
`allThreadsStopped` observation before selecting another thread. Missing stop
identity never becomes an invented thread 1. Frame-local reads validate the
selected thread's current stack and return a separately scoped result. Stack or
locals failures stay explicit and cannot create an observed-empty evidence
reading. Interactive waits have no capture deadline: publish Started promptly,
keep live breakpoint updates and Stop available, then report actual stop/end.

<storycode:copy id="f-b6fc115ecefd-handle_inner">
async fn handle_inner(
    registry: &Arc<Registry>,
    root: &std::path::Path,
    request: Request,
    built: &mut Vec<Value>,
    started_live: &mut Option<Arc<crate::debug_sessions::Live>>,
    started_operation: &mut Option<tokio::sync::OwnedMutexGuard<()>>,
    progress: &mut (impl FnMut(LaunchProgress<'_>) + Send),
) -> Result<Vec<Response>, Failure> {
    let (request, test_launch) = match request {
        Request::StartTest(value) => (
            Request::Start {
                doc: value.doc,
                request_id: Some(value.request_id),
                breakpoints: value.breakpoints,
                function_breakpoints: Vec::new(),
                exception_filters: None,
                exception_filter_options: Vec::new(),
                program: None,
                project: None,
                profile: None,
                sources: value.sources,
                source_hash: Some(value.source_hash),
                source_hashes: value.source_hashes,
                source_test: None,
            },
            Some(value.source_test),
        ),
        Request::Start {
            source_test: Some(_),
            ..
        } => {
            return Err((
                None,
                anyhow::anyhow!(
                    "Source tests require the start_test operation; ordinary Debug fallback is disabled"
                ),
            ));
        }
        other => (other, None),
    };
    match request {
        Request::StartTest(_) => unreachable!("Test launch was normalized above"),
        Request::Source(request) => adapter_sources::read(registry, request).await,
        Request::Located {
            session,
            location,
            scope,
            how,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let thread = (*live.thread_id.lock().await)
                .context("Pause the debugger before a located action")
                .map_err(|e| (Some(session.clone()), e))?;
            let stop = *live.stop_generation.lock().await;
            let frame = live.published_stack.lock().await.as_ref()
                .filter(|stack| stack.stop == stop && stack.thread == thread)
                .and_then(|stack| stack.frame_ids.first().copied())
                .context("Read the current stopped stack before a located action")
                .map_err(|e| (Some(session.clone()), e))?;
            let line = live
                .resolve_location_at_frame(&location, &scope, Some(frame))
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            match how {
                protocol::LocatedAction::RunTo => live.session.run_to(line, thread).await,
                protocol::LocatedAction::Jump => live.session.jump_to(line, thread).await,
            }
            .map_err(|e| (Some(session.clone()), e))?;
            retire_observation(&live).await;
            if matches!(how, protocol::LocatedAction::RunTo) {
                *live.stopped.lock().await = None;
            }
            Ok(match how {
                protocol::LocatedAction::Jump => settle_in_place(root, &session, &live).await,
                protocol::LocatedAction::RunTo => settle(registry, root, &session, &live).await,
            })
        }
        Request::SourceBreakpoints {
            session,
            source,
            breakpoints,
            source_hash,
            request_id,
        } => Ok(vec![
            sources::set(
                registry,
                root,
                session,
                source,
                breakpoints,
                source_hash,
                request_id,
            )
            .await,
        ]),
        Request::Start {
            doc,
            request_id,
            breakpoints,
            program,
            project,
            profile,
            sources,
            source_hash,
            source_hashes,
            function_breakpoints,
            exception_filters,
            exception_filter_options,
            source_test: _,
        } => {
            let exception_filters = if exception_filters.is_some() || !exception_filter_options.is_empty() {
                Some(hick_dap::session::ExceptionSelection {
                    filters: exception_filters.unwrap_or_default(), options: exception_filter_options,
                })
            } else {
                None
            };
            let launch_request = intent_ticket(request_id.as_deref())
                .map_err(|e| (None, e))?;
            let primary_hash = sources::valid_hash(source_hash.as_deref())
                .map_err(|e| (None, e))?
                .to_owned();
            let mut sources =
                sources::initial(root, sources, source_hashes).map_err(|e| (None, e))?;
            let path = resolve(root, &doc).map_err(|e| (None, e))?;
            if !doc.starts_with("hick-project:///") {
                if super::source_tests::digest(&std::fs::read(&path).map_err(|e| (None, e.into()))?)
                    != primary_hash
                {
                    return Err((
                        None,
                        anyhow::anyhow!(
                            "Displayed launch source changed. Save or reload it before Debug."
                        ),
                    ));
                }
            }
            sources.push(hick_dap::SourceBreakpoints {
                source: String::new(),
                document: path.clone(),
                source_hash: Some(primary_hash),
                breakpoints: breakpoints.clone(),
            });
            let endpoint = hick_lsp::ProjectEndpoint::parse(project.as_deref().unwrap_or("new"))
                .map_err(|e| (None, anyhow::Error::msg(e)))?;
            let since = std::time::Instant::now();
            let mut on_build = |line| built.push(build_event(line, since));
            // A document is woven into a scratch copy and debugged there; a
            // file that is not one is debugged as itself, in its own project,
            // with the folder the app opened as the root that bounds the
            // search for that project.
            let mut test_binding = None;
            let started = if let Some(request) = test_launch {
                let workspace = root.to_path_buf();
                let admitted = tokio::task::spawn_blocking(move || {
                    super::test_debug::admit(&workspace, &request)
                })
                .await
                .map_err(|error| (None, anyhow::anyhow!("Test admission failed: {error}")))?
                .map_err(|error| (None, anyhow::anyhow!("{}", error.detail())))?;
                if !admitted.plan.available {
                    return Err((
                        None,
                        anyhow::anyhow!(
                            "{}",
                            admitted
                                .plan
                                .reason
                                .as_deref()
                                .unwrap_or("Test Debug is unavailable")
                        ),
                    ));
                }
                if admitted.plan.source_uri != doc
                    || admitted.plan.source_hash != source_hash.as_deref().unwrap_or("")
                {
                    return Err((
                        None,
                        anyhow::anyhow!(
                            "Test debug input identity changed. Refresh source tests before launching."
                        ),
                    ));
                }
                progress(LaunchProgress::Preparing(Response::TestPreparing {
                    request_id: launch_request.to_owned(),
                    doc: doc.clone(),
                    wait_ms: TEST_PREPARATION_WAIT_MS,
                    source_test: admitted.binding.clone(),
                }));
                test_binding = Some(admitted.binding);
                crate::test_debug_sessions::start_test_with_sources(
                    registry, admitted.launch, &sources, &mut on_build,
                )
                .await
            } else if let Some(profile) = profile {
                let context = registry
                    .launch_context(
                        root,
                        &doc,
                        project.as_deref().unwrap_or("new"),
                        program.as_deref(),
                    )
                    .map_err(|e| (None, e))?;
                let result = registry
                    .start_profile(context, &profile, &[], &sources, &function_breakpoints, exception_filters.as_ref(), &mut on_build)
                    .await;
                if result.as_ref().is_ok_and(|(_, live, _)| live.session.primary_source_hash().is_some()) {
                    super::launch_profiles::remember_profile(root, &doc, project.as_deref().unwrap_or("new"),
                        program.as_deref(), super::launch_profiles::PreferenceMode::Debug, &profile.id);
                }
                result
            } else if doc.starts_with("hick-project:///") {
                let uri = tower_lsp::lsp_types::Url::parse(&doc).map_err(|e| (None, e.into()))?;
                registry
                    .start_captured_with_sources(&uri, program.as_deref(), &[], &sources, &function_breakpoints, exception_filters.as_ref(), &mut on_build)
                    .await
            } else if crate::debug_sessions::is_document(&path) {
                registry
                    .start_at_with_sources(
                        &path,
                        &[],
                        program.as_deref(),
                        &endpoint,
                        &sources,
                        &function_breakpoints,
                        exception_filters.as_ref(),
                        &mut on_build,
                    )
                    .await
            } else {
                registry
                    .start_plain_with_sources(&path, root, &[], &sources, &function_breakpoints, exception_filters.as_ref(), &mut on_build)
                    .await
            };
            let (session, live, statuses) = started.map_err(|e| (None, e))?;
            {
                let mut intents = live.breakpoint_intents.lock().unwrap();
                for set in &sources {
                    intents.insert(
                        set.source.clone(),
                        crate::debug_sessions::BreakpointIntent {
                            request_id: request_id.clone().unwrap(),
                            source_hash: set.source_hash.clone().unwrap(),
                        },
                    );
                }
            }
            *started_live = Some(live.clone());
            *started_operation = Some(live.operation.clone().lock_owned().await);
            let mut out = Vec::new();
            if !built.is_empty() {
                out.push(Response::Build {
                    request_id: request_id.clone(),
                    doc: doc.clone(),
                    events: std::mem::take(built),
                });
            }
            let exception_selection = live.session.active_exception_selection().await;
            out.push(Response::Started {
                request_id,
                session: session.clone(),
                doc,
                capabilities: live.session.capabilities().clone(),
                can_pause: true,
                can_mute_breakpoints: live.session.can_mute_breakpoints(),
                function_breakpoints,
                exception_filters: exception_selection.filters,
                exception_filter_options: exception_selection.options,
                source_hash: live.session.primary_source_hash(),
                terminal_id: live.session.terminal_id().map(str::to_owned),
                browser_on_listen: live.browser_on_listen.clone(),
                source_test: test_binding,
                breakpoints: statuses,
            });
            out.extend(sources::statuses(&session, &live));
            // Expose the real session immediately, so Stop and live breakpoint
            // updates work while a program runs towards its first stop.
            progress(LaunchProgress::Started(&out));
            out.extend(settle(registry, root, &session, &live).await);
            Ok(out)
        }

        Request::Breakpoints {
            session,
            breakpoints,
            source_hash,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let ticket = intent_ticket(request_id.as_deref())
                .map_err(|e| (Some(session.clone()), e))?
                .to_owned();
            let lines = breakpoints
                .iter()
                .map(|value| value.line)
                .collect::<Vec<_>>();
            let hash = sources::validate_primary(&live, source_hash.as_deref(), &lines)
                .map_err(|e| (Some(session.clone()), e))?;
            let update = sources::IntentUpdate::begin(&live.breakpoint_intents);
            live.session
                .set_breakpoints(&breakpoints)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            update.accept(
                String::new(),
                crate::debug_sessions::BreakpointIntent {
                    request_id: ticket,
                    source_hash: hash,
                },
            );
            Ok(vec![sources::primary_status(&session, &live)])
        }

        Request::MuteBreakpoints { session, request_id, muted } => {
            intent_ticket(Some(&request_id)).map_err(|error| (Some(session.clone()), error))?;
            let live = registry.get(&session).await.map_err(|error| (Some(session.clone()), error))?;
            let update = sources::IntentUpdate::begin(&live.breakpoint_intents);
            live.session.set_breakpoints_muted(muted).await.map_err(|error| (Some(session.clone()), error))?;
            update.restore();
            let mut out = vec![Response::BreakpointsMuted { session: session.clone(), request_id, muted }];
            out.push(sources::primary_status(&session, &live));
            out.extend(sources::statuses(&session, &live));
            Ok(out)
        }
        Request::Threads {
            session,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|error| (Some(session.clone()), error))?;
            let selected = (*live.thread_id.lock().await).ok_or_else(|| {
                (
                    Some(session.clone()),
                    anyhow::anyhow!("Pause the debugger before reading threads"),
                )
            })?;
            let stop = *live.stop_generation.lock().await;
            let threads = live
                .session
                .threads()
                .await
                .map_err(|error| (Some(session.clone()), error))?;
            Ok(vec![Response::Threads {
                session,
                request_id,
                stop,
                selected,
                threads,
            }])
        }
        Request::SelectThread {
            session,
            thread,
            stop,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|error| (Some(session.clone()), error))?;
            if live.thread_id.lock().await.is_none() || *live.stop_generation.lock().await != stop {
                return Err((
                    Some(session),
                    anyhow::anyhow!("The stopped thread observation changed. Read threads again."),
                ));
            }
            if !live
                .stopped
                .lock()
                .await
                .as_ref()
                .is_some_and(|stopped| stopped.all_threads_stopped || stopped.thread_id == thread)
            {
                return Err((
                    Some(session),
                    anyhow::anyhow!(
                        "The adapter has not reported this thread stopped. Pause it before selecting its stack."
                    ),
                ));
            }
            let threads = live
                .session
                .threads()
                .await
                .map_err(|error| (Some(session.clone()), error))?;
            if !threads.iter().any(|entry| entry.id == thread) {
                return Err((
                    Some(session),
                    anyhow::anyhow!(
                        "The selected thread is no longer reported by the adapter. Read threads again."
                    ),
                ));
            }
            // The stack query may invalidate adapter IDs from the old stack.
            // An adapter refusal keeps the selected thread but retires its old frames.
            retire_observation(&live).await;
            let frames = match live.session.stack(thread).await {
                Ok(frames) => frames,
                Err(error) => return Ok(vec![Response::Failed {
                    scope_retired: true,
                    request_id,
                    session: Some(session),
                    doc: None,
                    message: format!("Cannot read the selected thread stack: {error:#}"),
                    about: None,
                    lines: Vec::new(),
                    offer_install: None,
                }]),
            };
            *live.thread_id.lock().await = Some(thread);
            let stop = *live.stop_generation.lock().await;
            let mut replies = publish_position(root, &session, &live, "thread selection", stop, thread, Ok(frames)).await;
            replies.push(Response::Threads {
                session,
                request_id,
                stop,
                selected: thread,
                threads,
            });
            Ok(replies)
        }
        Request::State {
            session,
            frame,
            stop: expected_stop,
            thread: expected_thread,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            if let Some(frame) = frame {
                let (stop, thread) =
                    observed_scope(&live, expected_stop, expected_thread, request_id.as_deref())
                        .await
                        .map_err(|e| (Some(session.clone()), e))?;
                observed_frame(&live, stop, thread, Some(frame))
                    .await
                    .map_err(|e| (Some(session.clone()), e))?;
                let variables = live
                    .session
                    .variables(frame)
                    .await
                    .map_err(|error| (Some(session.clone()), error))?;
                live.remember_values(stop, thread, frame, &variables)
                    .await
                    .map_err(|e| (Some(session.clone()), e))?;
                Ok(vec![Response::FrameVariables {
                    session,
                    stop,
                    thread,
                    frame,
                    request_id,
                    variables,
                }])
            } else {
                // If a previous observation failed after resume, only a new
                // actual stop can restore authority. A bounded refresh may
                // consume that queued stop; it never rebrands the old frame.
                if live.stopped.lock().await.is_none() {
                    if let Ok(Some(stopped)) =
                        live.session.wait_for_stop(Duration::from_millis(400)).await
                    {
                        *live.thread_id.lock().await = Some(stopped.thread_id);
                        *live.stopped.lock().await = Some(stopped);
                    }
                }
                Ok(position(root, &session, &live).await)
            }
        }

        Request::Eval {
            session,
            expression,
            frame,
            context,
            stop: expected_stop,
            thread: expected_thread,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let (stop, thread) =
                observed_scope(&live, expected_stop, expected_thread, request_id.as_deref())
                    .await
                    .map_err(|e| (Some(session.clone()), e))?;
            let frame = observed_frame(&live, stop, thread, frame)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let value = live
                .session
                .evaluate(&expression, Some(frame), &context)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            live.remember_values(stop, thread, frame, std::slice::from_ref(&value))
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let mut out = Vec::new();
            if let Some(reading) = live
                .record_expression(&expression, &value.value, Some(frame))
                .await
                .map_err(|e| (Some(session.clone()), e))?
            {
                out.push(Response::Reading {
                    session: session.clone(),
                    reading,
                });
            }
            out.push(Response::Value {
                session,
                stop,
                thread: Some(thread),
                frame: Some(frame),
                request_id,
                expression,
                value: value.value,
                type_name: value.type_name,
                reference: value.variables_reference,
            });
            Ok(out)
        }

        Request::Modules { session, request_id } => {
            let scoped = |error| (Some(session.clone()), error);
            intent_ticket(Some(&request_id)).map_err(scoped)?;
            let live = registry.get(&session).await.map_err(scoped)?;
            let inventory = live.session.modules().await.map_err(scoped)?;
            Ok(vec![Response::Modules { session, request_id, inventory }])
        }

        Request::CompleteExpression { session, stop, thread, frame, request_id, text, cursor } => {
            let scoped = |error| (Some(session.clone()), error);
            let live = registry.get(&session).await.map_err(scoped)?;
            observed_scope(&live, Some(stop), Some(thread), Some(&request_id)).await.map_err(scoped)?;
            observed_frame(&live, stop, thread, Some(frame)).await.map_err(scoped)?;
            let items = live.session.complete_expression(frame, &text, cursor).await.map_err(scoped)?;
            Ok(vec![Response::ExpressionCompletions { session, stop, thread, frame, request_id, items }])
        }

        // Resolve the handle from the published stack under the stopped-operation lock.
        // The client selects a frame and cannot supply a different memory reference.
        Request::Disassemble { session, stop, thread, frame, request_id } => {
            let scoped = |error| (Some(session.clone()), error);
            let live = registry.get(&session).await.map_err(scoped)?;
            observed_scope(&live, Some(stop), Some(thread), Some(&request_id)).await.map_err(scoped)?;
            let reference = live.published_stack.lock().await.as_ref()
                .filter(|stack| stack.stop == stop && stack.thread == thread)
                .and_then(|stack| stack.instruction_references.get(&frame).cloned())
                .context("The current stopped frame has no reported instruction reference")
                .map_err(scoped)?;
            let instructions = live.session.disassemble(&reference).await.map_err(scoped)?;
            Ok(vec![Response::Disassembly { session, stop, thread, frame, request_id, instructions }])
        }

        Request::ExceptionInfo { session, stop, thread, request_id } => {
            let scoped = |error| (Some(session.clone()), error);
            let live = registry.get(&session).await.map_err(scoped)?;
            observed_scope(&live, Some(stop), Some(thread), Some(&request_id)).await.map_err(scoped)?;
            if !live.stopped.lock().await.as_ref()
                .is_some_and(|pause| pause.reason == "exception" && pause.thread_id == thread) {
                return Err(scoped(anyhow::anyhow!("Choose the thread that stopped on an exception before reading its details")));
            }
            let details = live.session.exception_info(thread).await.map_err(scoped)?;
            Ok(vec![Response::ExceptionInfo { session, stop, thread, request_id, details }])
        }

        Request::SmartStep { session, stop, thread, frame, request_id, selection } => {
            let scoped = |error| (Some(session.clone()), error);
            let live = registry.get(&session).await.map_err(scoped)?;
            observed_scope(&live, Some(stop), Some(thread), Some(&request_id)).await.map_err(scoped)?;
            observed_frame(&live, stop, thread, Some(frame)).await.map_err(scoped)?;
            if !live.session.capabilities().step_in_targets {
                return Err(scoped(anyhow::anyhow!("This adapter does not support Smart Step Into")));
            }
            if let Some(selection) = selection {
                let reported = live.published_stack.lock().await.as_ref()
                    .and_then(|stack| stack.step_targets.as_ref())
                    .is_some_and(|targets| targets.contains(frame, &selection.request_id, selection.target));
                if !reported {
                    return Err(scoped(anyhow::anyhow!("Read the current frame's Smart Step Into targets before choosing a call")));
                }
                live.session.step_into_target(thread, selection.target).await.map_err(scoped)?;
                retire_observation(&live).await;
                *live.stopped.lock().await = None;
                return Ok(settle(registry, root, &session, &live).await);
            }
            // The operation lock keeps the stack current during the adapter read.
            // A failed refresh must retire the previous selection inventory too.
            if let Some(stack) = live.published_stack.lock().await.as_mut() {
                stack.step_targets = None;
            }
            let reported = live.session.step_in_targets(frame).await.map_err(scoped)?;
            let mut ids = std::collections::HashSet::new();
            let mut targets = Vec::new();
            for (id, label) in reported.into_iter().take(256) {
                if label.trim().is_empty() || !ids.insert(id) {
                    return Err(scoped(anyhow::anyhow!("The adapter reported malformed Smart Step Into targets")));
                }
                targets.push(protocol::StepTarget { id, label: label.chars().take(256).collect() });
            }
            let mut stack = live.published_stack.lock().await;
            let published = stack.as_mut().ok_or_else(|| scoped(anyhow::anyhow!("The stopped stack is no longer available")))?;
            published.step_targets = Some(crate::debug_sessions::PublishedStepTargets {
                frame, request_id: request_id.clone(), ids,
            });
            drop(stack);
            Ok(vec![Response::StepTargets { session, stop, thread, frame, request_id, targets }])
        }

        Request::Pause { session, request_id } => {
            let live = registry.get(&session).await.map_err(|error| (Some(session.clone()), error))?;
            intent_ticket(Some(&request_id)).map_err(|error| (Some(session.clone()), error))?;
            let running = live.stopped.lock().await.is_none();
            if !running {
                return Err((Some(session), anyhow::anyhow!("The debugger is already stopped")));
            }
            live.session.pause().await.map_err(|error| (Some(session), error))?;
            Ok(Vec::new())
        }

        Request::Step {
            session,
            how,
            frame,
            stop,
            thread,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let (stop, thread) = observed_scope(&live, stop, thread, request_id.as_deref())
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let frame = match frame {
                Some(frame) => Some(
                    observed_frame(&live, stop, thread, Some(frame))
                        .await
                        .map_err(|e| (Some(session.clone()), e))?,
                ),
                None if matches!(how, hick_dap::Step::DropFrame) => {
                    return Err((
                        Some(session),
                        anyhow::anyhow!(
                            "Drop frame requires a current frame. Read its stack before trying again."
                        ),
                    ));
                }
                None => None,
            };
            live.session
                .step(how, thread, frame)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            retire_observation(&live).await;
            *live.stopped.lock().await = None;
            Ok(settle(registry, root, &session, &live).await)
        }
        Request::Jump {
            session,
            line,
            stop,
            thread,
            request_id,
            source_hash,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let (_, thread) = observed_scope(&live, stop, thread, request_id.as_deref())
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            sources::validate_primary(&live, source_hash.as_deref(), &[line])
                .map_err(|e| (Some(session.clone()), e))?;
            live.session
                .jump_to(line, thread)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            retire_observation(&live).await;
            Ok(settle_in_place(root, &session, &live).await)
        }
        Request::RunTo {
            session,
            line,
            force,
            stop,
            thread,
            request_id,
            source_hash,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let (_, thread) = observed_scope(&live, stop, thread, request_id.as_deref())
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            sources::validate_primary(&live, source_hash.as_deref(), &[line])
                .map_err(|e| (Some(session.clone()), e))?;
            let result = if force {
                live.session.force_run_to(line, thread).await
            } else {
                live.session.run_to(line, thread).await
            };
            result.map_err(|e| (Some(session.clone()), e))?;
            retire_observation(&live).await;
            *live.stopped.lock().await = None;
            Ok(settle(registry, root, &session, &live).await)
        }

        Request::Children {
            session,
            reference,
            stop,
            thread,
            frame,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let (stop, thread) = observed_scope(&live, stop, thread, request_id.as_deref())
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let frame = observed_frame(&live, stop, thread, frame)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            live.require_reference(stop, thread, frame, reference)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let variables = live
                .session
                .children(reference)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            live.remember_values(stop, thread, frame, &variables)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            Ok(vec![Response::Children {
                session,
                stop,
                thread: Some(thread),
                frame: Some(frame),
                request_id,
                reference,
                variables,
            }])
        }
        Request::SetExpression { session, expression, value, stop, thread, frame, request_id } => {
            let scoped = |error| (Some(session.clone()), error);
            let live = registry.get(&session).await.map_err(scoped)?;
            observed_scope(&live, Some(stop), Some(thread), Some(&request_id)).await.map_err(scoped)?;
            observed_frame(&live, stop, thread, Some(frame)).await.map_err(scoped)?;
            let variable = live.session.set_expression(frame, &expression, &value).await.map_err(scoped)?;
            let mut replies = vec![Response::VariableSet {
                session: session.clone(), stop, thread, frame, request_id: Some(request_id), variable,
            }];
            replies.extend(position(root, &session, &live).await);
            Ok(replies)
        }

        Request::SetVariable {
            session,
            container,
            name,
            value,
            stop,
            thread,
            frame,
            request_id,
        } => {
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let (stop, thread) = observed_scope(&live, stop, thread, request_id.as_deref())
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let frame = observed_frame(&live, stop, thread, frame)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            live.require_writable_variable(stop, thread, frame, container, &name)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            if value.len() > 16_384 {
                return Err((Some(session), anyhow::anyhow!("Variable edit exceeds 16 KiB")));
            }
            let variable = live.session
                .set_variable(container, &name, &value)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            let mut replies = vec![Response::VariableSet {
                session: session.clone(), stop, thread, frame, request_id, variable,
            }];
            replies.extend(position(root, &session, &live).await);
            Ok(replies)
        }

        Request::FunctionBreakpoints { session, request_id, names } => {
            let scoped = |error| (Some(session.clone()), error);
            intent_ticket(Some(&request_id)).map_err(scoped)?;
            let live = registry.get(&session).await.map_err(scoped)?;
            live.session.set_function_breakpoints(&names).await.map_err(scoped)?;
            Ok(vec![Response::FunctionBreakpoints { session, request_id, names }])
        }

        Request::SetExceptionBreakpoints { session, filters, options, request_id } => {
            if request_id.is_some() {
                intent_ticket(request_id.as_deref()).map_err(|error| (Some(session.clone()), error))?;
            }
            let live = registry
                .get(&session)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            live.session
                .set_exception_selection(&filters, &options)
                .await
                .map_err(|e| (Some(session.clone()), e))?;
            Ok(request_id.into_iter().map(|request_id| Response::ExceptionBreakpoints {
                session: session.clone(), request_id, filters: filters.clone(), options: options.clone(),
            }).collect())
        }

        Request::Stop { session } => {
            // Reap rather than stop: the debuggee finishing and the person
            // pressing Stop legitimately race, and the loser must find
            // "already gone" — the state they asked for — rather than an
            // error about a session that ended a beat before they clicked.
            registry.reap(&session).await;
            Ok(vec![Response::Ended { session }])
        }
    }
}
</storycode:copy>
<a id="f-b6fc115ecefd-settle"></a>
### `settle`

Wait for the program to stop again, then describe where it is.
When the answer is "it ended", the session is reaped HERE, before the
client is told: a debuggee that ran to completion must not leave its
adapter process, scratch clone and registry entry waiting fifteen minutes
for the idle sweep. Reaping is idempotent with the explicit stop that may
arrive a beat later.

<storycode:copy id="f-b6fc115ecefd-settle">
/// Wait for the program to stop again, then describe where it is.
///
/// When the answer is "it ended", the session is reaped HERE, before the
/// client is told: a debuggee that ran to completion must not leave its
/// adapter process, scratch clone and registry entry waiting fifteen minutes
/// for the idle sweep. Reaping is idempotent with the explicit stop that may
/// arrive a beat later.
async fn settle(
    registry: &Arc<Registry>,
    root: &std::path::Path,
    session: &str,
    live: &Arc<crate::debug_sessions::Live>,
) -> Vec<Response> {
    match live.session.wait_until_stop().await {
        Ok(Some(stopped)) => {
            *live.thread_id.lock().await = Some(stopped.thread_id);
            *live.stopped.lock().await = Some(stopped.clone());
            let mut out = vec![sources::primary_status(session, live)];
            out.extend(sources::statuses(session, live));
            out.extend(position_with(root, session, live, &stopped.reason).await);
            out
        }
        Ok(None) => {
            *live.thread_id.lock().await = None;
            // A build runner can still be reporting after its worker exits.
            live.wait_for_runner_output().await;
            registry.reap(session).await;
            vec![Response::Finished {
                session: session.to_string(),
                exit_code: live.session.exit().and_then(|exit| exit.code),
            }]
        }
        Err(error) => vec![Response::Failed {
            scope_retired: true,
            request_id: None,
            session: Some(session.to_string()),
            doc: None,
            message: format!("{error:#}"),
            about: None,
            lines: Vec::new(),
            offer_install: None,
        }],
    }
}
</storycode:copy>
<a id="f-b6fc115ecefd-settle_in_place"></a>
### `settle_in_place`

Answer a move that leaves the program *already stopped*.
A jump moves the instruction pointer without resuming, and the protocol
says the adapter then reports a `stopped` with reason `goto`. debugpy does
not, so waiting for one is waiting for the timeout — and the app would sit
with a stale paused line for a minute over a move that already happened.
A short grace period picks up the event where an adapter does send it, and
otherwise the answer is simply where we are now.

<storycode:copy id="f-b6fc115ecefd-settle_in_place">
/// Answer a move that leaves the program *already stopped*.
///
/// A jump moves the instruction pointer without resuming, and the protocol
/// says the adapter then reports a `stopped` with reason `goto`. debugpy does
/// not, so waiting for one is waiting for the timeout — and the app would sit
/// with a stale paused line for a minute over a move that already happened.
/// A short grace period picks up the event where an adapter does send it, and
/// otherwise the answer is simply where we are now.
async fn settle_in_place(
    root: &std::path::Path,
    session: &str,
    live: &Arc<crate::debug_sessions::Live>,
) -> Vec<Response> {
    if let Ok(Some(stopped)) = live.session.wait_for_stop(Duration::from_millis(400)).await {
        *live.thread_id.lock().await = Some(stopped.thread_id);
        *live.stopped.lock().await = Some(stopped.clone());
        return position_with(root, session, live, &stopped.reason).await;
    }
    position_with(root, session, live, "goto").await
}
</storycode:copy>
<a id="f-b6fc115ecefd-position"></a>
### `position`

<storycode:copy id="f-b6fc115ecefd-position">
async fn position(
    root: &std::path::Path,
    session: &str,
    live: &Arc<crate::debug_sessions::Live>,
) -> Vec<Response> {
    position_with(root, session, live, "state").await
}
</storycode:copy>
<a id="f-b6fc115ecefd-relative_source"></a>
### `relative_source`

A frame's source, in the client's own scheme when it is a file in the
folder the app opened.
The adapter names a frame's file the way it was compiled or launched —
an absolute path. A frame outside the file being debugged but inside the
project (`src/lib.rs` under a plain `src/main.rs`) is one the app can
open as a tab, and the tab is addressed by the root-relative path every
other part of the app uses. A path outside the root — a document's
scratch copy, the standard library — is left as the adapter said it.

<storycode:copy id="f-b6fc115ecefd-relative_source">
/// A frame's source, in the client's own scheme when it is a file in the
/// folder the app opened.
///
/// The adapter names a frame's file the way it was compiled or launched —
/// an absolute path. A frame outside the file being debugged but inside the
/// project (`src/lib.rs` under a plain `src/main.rs`) is one the app can
/// open as a tab, and the tab is addressed by the root-relative path every
/// other part of the app uses. A path outside the root — a document's
/// scratch copy, the standard library — is left as the adapter said it.
pub fn relative_source(root: &std::path::Path, frame: hick_dap::Frame) -> hick_dap::Frame {
    let Some(source) = frame.source.as_deref() else {
        return frame;
    };
    let path = std::path::Path::new(source);
    let relative: Option<PathBuf> = match path.strip_prefix(root) {
        Ok(rel) => Some(rel.to_path_buf()),
        Err(_) => match (root.canonicalize(), path.canonicalize()) {
            (Ok(root), Ok(path)) => path.strip_prefix(&root).ok().map(|p| p.to_path_buf()),
            _ => None,
        },
    };
    match relative {
        Some(relative) => hick_dap::Frame {
            source: Some(relative.to_string_lossy().replace('\\', "/")),
            ..frame
        },
        None => frame,
    }
}
</storycode:copy>
<a id="f-b6fc115ecefd-position_with"></a>
### `position_with`

The stack, the top frame's variables, and the line the gutter marks.

<storycode:copy id="f-b6fc115ecefd-position_with">
/// The stack, the top frame's variables, and the line the gutter marks.
async fn position_with(
    root: &std::path::Path,
    session: &str,
    live: &Arc<crate::debug_sessions::Live>,
    reason: &str,
) -> Vec<Response> {
    if live.stopped.lock().await.is_none() {
        return vec![Response::Failed {scope_retired:true,request_id:None,session:Some(session.to_owned()),doc:None,message:"A current pause is not confirmed. Keep the retained stack as history and use Stop or pause the running program before reading another frame.".into(),about:None,lines:vec![],offer_install:None}];
    }
    let thread = match *live.thread_id.lock().await {
        Some(thread) => thread,
        None => {
            return vec![Response::Finished {
                session: session.to_string(),
                exit_code: live.session.exit().and_then(|exit| exit.code),
            }];
        }
    };
    if live.published_stack.lock().await.is_some() {
        retire_observation(live).await;
    }
    let stop = *live.stop_generation.lock().await;
    let frames = live.session.stack(thread).await;
    publish_position(root, session, live, reason, stop, thread, frames).await
}

async fn publish_position(
    root: &std::path::Path,
    session: &str,
    live: &Arc<crate::debug_sessions::Live>,
    reason: &str,
    stop: u64,
    thread: i64,
    frames: anyhow::Result<Vec<hick_dap::Frame>>,
) -> Vec<Response> {
    let (frames, stack_error) = match frames {
        Ok(frames) => (
            frames
                .into_iter()
                .map(|frame| relative_source(root, frame))
                .collect::<Vec<_>>(),
            None,
        ),
        Err(error) => (Vec::new(), Some(error.to_string())),
    };
    let (mut variables, mut variables_error) = match frames.first() {
        Some(frame) => match live.session.variables(frame.id).await {
            Ok(variables) => (variables, None),
            Err(error) => (Vec::new(), Some(error.to_string())),
        },
        None => (Vec::new(), None),
    };
    if variables_error.is_none()
        && let Some(frame) = frames.first()
    {
        if let Err(error) = live
            .remember_values(stop, thread, frame.id, &variables)
            .await
        {
            variables.clear();
            variables_error = Some(error.to_string());
        }
    }
    let mut out = Vec::new();
    if stack_error.is_none()
        && variables_error.is_none()
        && let Ok(Some(reading)) = live
            .capture_reading(
                session,
                reason,
                &frames,
                &variables,
                frames.first().map(|f| f.id),
            )
            .await
    {
        out.push(Response::Reading {
            session: session.into(),
            reading,
        });
    }
    let observation_scope = out.iter().find_map(|r| match r {
        Response::Reading { reading, .. } => Some(reading.scope.clone()),
        _ => None,
    });
    if stack_error.is_none() {
        *live.adapter_sources.lock().await = adapter_sources::reported(&frames, stop, thread);
        *live.published_stack.lock().await = Some(crate::debug_sessions::PublishedStack {
            stop,
            thread,
            frame_ids: frames.iter().map(|frame| frame.id).collect(),
            instruction_references: frames.iter().filter_map(|frame| {
                frame.instruction_reference.clone().map(|reference| (frame.id, reference))
            }).collect(),
            step_targets: None,
        });
    }
    out.push(Response::Stopped {
        stop,
        thread,
        stack_error,
        variables_error,
        observation_scope,
        session: session.to_string(),
        reason: reason.to_string(),
        exception_stop: live.stopped.lock().await.as_ref()
            .is_some_and(|pause| pause.reason == "exception" && pause.thread_id == thread),
        line: frames.first().and_then(|frame| frame.line),
        frames,
        variables,
    });
    out
}
</storycode:copy>
<a id="f-b6fc115ecefd-top_frame"></a>
### `top_frame`

<storycode:copy id="f-b6fc115ecefd-top_frame">
#[cfg(test)]
async fn top_frame(live: &Arc<crate::debug_sessions::Live>) -> Option<i64> {
    live.published_stack.lock().await.as_ref()?.frame_ids.first().copied()
}
</storycode:copy>
<a id="f-b6fc115ecefd-resolve"></a>
### `resolve`

The client names a document in its own scheme; this is where it lives.

<storycode:copy id="f-b6fc115ecefd-resolve">
/// The client names a document in its own scheme; this is where it lives.
fn resolve(root: &std::path::Path, doc: &str) -> anyhow::Result<PathBuf> {
    crate::debug_sessions::source_document(root, doc)
}
</storycode:copy>
<a id="f-b6fc115ecefd-frame_of"></a>
### `frame_of`

<storycode:copy id="f-b6fc115ecefd-frame_of">
/// Send one response as a `0x03` frame.
pub fn frame_of(response: &Response) -> Vec<u8> {
    let mut frame = vec![CHANNEL_DEBUG];
    let body = serde_json::to_vec(response).unwrap_or_else(|_| b"{}".to_vec());
    frame.extend_from_slice(&body);
    frame
}
</storycode:copy>
<a id="f-b6fc115ecefd-request_of"></a>
### `request_of`

<storycode:copy id="f-b6fc115ecefd-request_of">
/// Parse a `0x03` frame from the client.
pub fn request_of(data: &[u8]) -> Result<Request, serde_json::Error> {
    serde_json::from_slice(&data[1..])
}
</storycode:copy>
<a id="f-b6fc115ecefd-reply"></a>
### `reply`

Send responses to the client, dropping them if it has gone.

<storycode:copy id="f-b6fc115ecefd-reply">
/// Send responses to the client, dropping them if it has gone.
pub fn reply(tx: &mpsc::UnboundedSender<Vec<u8>>, responses: &[Response]) {
    for response in responses {
        if tx.send(frame_of(response)).is_err() {
            return;
        }
    }
}
</storycode:copy>
<a id="f-b6fc115ecefd-describe"></a>
### `describe`

The shape the client sees, for its own tests.

<storycode:copy id="f-b6fc115ecefd-describe">
/// The shape the client sees, for its own tests.
pub fn describe() -> Value {
    json!({
        "channel": CHANNEL_DEBUG,
        "requests": [
            "start", "start_test", "breakpoints", "state", "eval", "step", "pause", "mute_breakpoints", "jump", "run_to",
            "children", "exception_breakpoints", "set_variable", "set_expression", "stop", "located", "threads", "select_thread", "smart_step", "function_breakpoints", "exception_info", "modules", "disassemble", "complete_expression"
        ],
        "responses": [
            "started", "stopped", "breakpoints", "breakpoints_muted", "value", "children",
            "finished", "ended", "failed", "build", "test_preparing", "reading", "threads", "frame_variables", "step_targets", "function_breakpoints", "exception_info", "variable_set", "modules", "disassembly", "exception_breakpoints", "expression_completions"
        ],
    })
}
</storycode:copy>
<a id="f-b6fc115ecefd-tests"></a>
### `tests`

<storycode:copy id="f-b6fc115ecefd-tests">
#[cfg(test)]
#[path = "debug_bridge/tests/tests.rs"]
mod tests;
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/debug_bridge.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/debug_bridge.rs"><storycode:paste select="#f-b6fc115ecefd-sources"/><storycode:paste select="#f-b6fc115ecefd-protocol"/><storycode:paste select="#f-b6fc115ecefd-use_declaration"/><storycode:paste select="#f-b6fc115ecefd-handle"/><storycode:paste select="#f-b6fc115ecefd-build_event"/><storycode:paste select="#f-b6fc115ecefd-about_of"/><storycode:paste select="#f-b6fc115ecefd-lines_of"/><storycode:paste select="#f-b6fc115ecefd-Failure"/><storycode:paste select="#debug-observation-admission"/><storycode:paste select="#f-b6fc115ecefd-handle_inner"/><storycode:paste select="#f-b6fc115ecefd-settle"/><storycode:paste select="#f-b6fc115ecefd-settle_in_place"/><storycode:paste select="#f-b6fc115ecefd-position"/><storycode:paste select="#f-b6fc115ecefd-relative_source"/><storycode:paste select="#f-b6fc115ecefd-position_with"/><storycode:paste select="#f-b6fc115ecefd-top_frame"/><storycode:paste select="#f-b6fc115ecefd-resolve"/><storycode:paste select="#f-b6fc115ecefd-frame_of"/><storycode:paste select="#f-b6fc115ecefd-request_of"/><storycode:paste select="#f-b6fc115ecefd-reply"/><storycode:paste select="#f-b6fc115ecefd-describe"/><storycode:paste select="#f-b6fc115ecefd-tests"/></storycode:file>

</storycode:doc>
