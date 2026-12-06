<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-debug/src/debug_sessions.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-24a9413a429b"></a>
## `crates/hick-debug/src/debug_sessions.rs`

Related contracts: [Launch the artifact built from the selected compiled project](../../../../guarantees/debugging/a-compiled-language-launches-what-a-build-produced/contract.md), [A Plain File Has The Same Debugger A Document Has](../../../../guarantees/debugging/a-plain-file-has-the-same-debugger/contract.md), [Debug the latest atomic project that still contains the displayed bytes](../../../../guarantees/debugging/debug-uses-the-latest-project-containing-the-displayed-code/contract.md), [Debugging A Document Never Writes To The Project](../../../../guarantees/debugging/debugging-never-writes-to-the-project/contract.md), [Keep language tools and debug launches tied to their captured project](../../../../guarantees/literate-projects/tools-select-complete-isolated-endpoints/contract.md).

<a id="f-24a9413a429b-profiles"></a>
### `profiles`

Live debug sessions, held by id.
The MCP tools and the app's debug channel both need "the session I started
a moment ago", and neither can hold it themselves — one answers stateless
tool calls, the other a socket that may reconnect. So sessions live here.
Two rules do most of the work:
* **A session is bounded.** It ends on an idle timeout whether or not
anyone remembers it. A debugger that outlives the conversation that
started it is a process holding a workdir open, and the first symptom is
a later run failing for no visible reason.
* **A session is a reader.** It runs in a scratch clone of the project and
its outputs are discarded, so no amount of stepping can change the
document, the files it generates, or a committed transcript.

<storycode:copy id="f-24a9413a429b-profiles">
//! Live debug sessions, held by id.
//!
//! The MCP tools and the app's debug channel both need "the session I started
//! a moment ago", and neither can hold it themselves — one answers stateless
//! tool calls, the other a socket that may reconnect. So sessions live here.
//!
//! Two rules do most of the work:
//!
//! * **A session is bounded.** It ends on an idle timeout whether or not
//!   anyone remembers it. A debugger that outlives the conversation that
//!   started it is a process holding a workdir open, and the first symptom is
//!   a later run failing for no visible reason.
//! * **A session is a reader.** It runs in a scratch clone of the project and
//!   its outputs are discarded, so no amount of stepping can change the
//!   document, the files it generates, or a committed transcript.

use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::{Duration, Instant};

use anyhow::{Context, Result, bail};
use hick_dap::{Breakpoint, BreakpointStatus, BuildOutput, Launch, Mapping, Session};
use tokio::sync::Mutex;

#[path = "debug_profiles.rs"]
mod profiles;
</storycode:copy>
<a id="f-24a9413a429b-reading"></a>
### `reading`

<storycode:copy id="f-24a9413a429b-reading">
#[path = "debug_reading.rs"]
mod reading;
</storycode:copy>
<a id="f-24a9413a429b-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-24a9413a429b-use_declaration">
pub use profiles::{safe_cwd, source_document};
</storycode:copy>
<a id="f-24a9413a429b-use_declaration-2"></a>
### `use_declaration`

<storycode:copy id="f-24a9413a429b-use_declaration-2">
pub use profiles::{LaunchContext, ProfileSelection};
</storycode:copy>
<a id="f-24a9413a429b-IDLE_TIMEOUT"></a>
### `IDLE_TIMEOUT`

How long a session may sit untouched before it is ended for us.

<storycode:copy id="f-24a9413a429b-IDLE_TIMEOUT">
/// How long a session may sit untouched before it is ended for us.
pub const IDLE_TIMEOUT: Duration = Duration::from_secs(15 * 60);
</storycode:copy>
<a id="f-24a9413a429b-Live"></a>
### `Live`

Keep positional operations ordered through response publication. The owned
session mutex can span initial launch without hiding the real session identity;
breakpoint configuration has its own ordered lane so it remains usable while
execution waits for a stop. Explicit Stop bypasses both waits and closes the
adapter. These are engine operation lifetimes, independent of any window's editor.

An owned test runner may finish writing after the adapter reports that its
worker exited. Keep a bounded tail that the bridge can drain as session output.
The same tail feeds preparation and live output, so crossing the attach
boundary never drops the reader or gives a noisy runner a blocking pipe.
When a provider owns a harness, its observed process exit is the outcome.
The adapter only saw the worker, which can exit normally after a test failure.
If the harness exit could not be observed, the result stays unknown.

A started session, plus what a caller needs to keep talking to it.

<storycode:copy id="f-24a9413a429b-Live">
/// A started session, plus what a caller needs to keep talking to it.
#[derive(Clone)]
pub struct BreakpointIntent {
    pub request_id: String,
    pub source_hash: String,
}

pub struct PublishedStack {
    pub stop: u64,
    pub thread: i64,
    pub frame_ids: Vec<i64>,
    pub instruction_references: std::collections::HashMap<i64, String>,
    pub step_targets: Option<PublishedStepTargets>,
}

pub struct PublishedStepTargets {
    pub frame: i64,
    pub request_id: String,
    pub ids: std::collections::HashSet<i64>,
}

impl PublishedStepTargets {
    pub fn contains(&self, frame: i64, request_id: &str, target: i64) -> bool {
        self.frame == frame && self.request_id == request_id && self.ids.contains(&target)
    }
}

#[derive(Default, Clone)]
pub struct PublishedValues {
    references: std::collections::HashSet<i64>,
    writable: std::collections::HashSet<(i64, String)>,
}

#[derive(Clone)]
pub struct RunnerOutput {
    rows: Arc<std::sync::Mutex<std::collections::VecDeque<BuildOutput>>>,
    completion: Arc<tokio::sync::watch::Sender<RunnerCompletion>>,
}
#[derive(Clone, Copy)]
enum RunnerCompletion {
    Pending,
    Finished(Option<i64>),
}
impl Default for RunnerOutput {
    fn default() -> Self {
        Self {
            rows: Arc::default(),
            completion: Arc::new(tokio::sync::watch::channel(RunnerCompletion::Pending).0),
        }
    }
}
impl RunnerOutput {
    pub fn push(&self, row: BuildOutput) {
        let mut held = self.rows.lock().unwrap();
        if held.len() == 64 {
            held.pop_front();
        }
        held.push_back(row);
    }

    pub fn take(&self) -> Vec<BuildOutput> {
        self.rows.lock().unwrap().drain(..).collect()
    }

    pub fn finish(&self, exit_code: Option<i64>) {
        self.completion.send_if_modified(|state| {
            if matches!(state, RunnerCompletion::Pending) {
                *state = RunnerCompletion::Finished(exit_code);
                true
            } else {
                false
            }
        });
    }

    pub async fn wait(&self, limit: Duration) -> Option<i64> {
        let mut signal = self.completion.subscribe();
        let finished = signal.wait_for(|state| matches!(state, RunnerCompletion::Finished(_)));
        let state = *tokio::time::timeout(limit, finished).await.ok()?.ok()?;
        match state {
            RunnerCompletion::Finished(code) => code,
            RunnerCompletion::Pending => None,
        }
    }
}

#[cfg(unix)]
pub struct PreparedRubyRunner {
    stream: tokio::net::UnixStream,
    lifetime: RubyRunnerLifetime,
}

#[cfg(unix)]
struct RubyRunnerLifetime {
    tasks: tokio::task::JoinSet<()>,
    output: RunnerOutput,
    _directory: tempfile::TempDir,
}

#[cfg(unix)]
impl Drop for RubyRunnerLifetime {
    fn drop(&mut self) {
        self.tasks.abort_all();
        self.output.finish(None);
    }
}

#[cfg(unix)]
struct RubyProcess {
    child: tokio::process::Child,
    pid: u32,
}

#[cfg(unix)]
impl Drop for RubyProcess {
    fn drop(&mut self) {
        unsafe { libc::kill(-(self.pid as i32), libc::SIGKILL); }
        let _ = self.child.start_kill();
    }
}

#[cfg(unix)]
async fn forward_ruby_output(
    stream: impl tokio::io::AsyncBufRead + Unpin,
    output: &RunnerOutput,
    event: fn(String) -> BuildOutput,
) {
    use tokio::io::{AsyncBufReadExt, AsyncReadExt};
    let mut stream = stream;
    loop {
        let mut bytes = Vec::new();
        match (&mut stream).take(8192).read_until(b'\n', &mut bytes).await {
            Ok(0) | Err(_) => return,
            Ok(_) => output.push(event(String::from_utf8_lossy(&bytes).trim_end_matches(['\r', '\n']).to_owned())),
        }
    }
}

/// Launch Ruby paused in its boot module, before executing the admitted file.
/// Test and application Debug own the same socket and process lifecycle.
#[cfg(unix)]
pub async fn prepare_ruby_runner(
    mut process: tokio::process::Command,
) -> Result<PreparedRubyRunner> {
    use std::os::unix::fs::FileTypeExt;
    use std::process::Stdio;
    let directory = tempfile::tempdir()?;
    let socket = directory.path().join("dap");
    let supplied = process.as_std().get_envs().map(|(key, _)| key.to_owned()).collect::<Vec<_>>();
    for name in std::env::vars_os().map(|(key, _)| key).chain(supplied) {
        if name.as_encoded_bytes().starts_with(b"RUBY_DEBUG_") {
            process.env_remove(name);
        }
    }
    process.env("RUBY_DEBUG_SOCK_PATH", &socket).env("RUBY_DEBUG_NO_RC", "1")
        .stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped())
        .process_group(0).kill_on_drop(true);
    let child = process.spawn().context("Starting Ruby with the debug gem")?;
    let pid = child.id().context("Ruby process identity missing")?;
    let mut child = RubyProcess { child, pid };
    let stdout = tokio::io::BufReader::new(child.child.stdout.take().context("Ruby stdout unavailable")?);
    let stderr = tokio::io::BufReader::new(child.child.stderr.take().context("Ruby stderr unavailable")?);
    let transcript = RunnerOutput::default();
    let mut streams = tokio::task::JoinSet::new();
    let captured = transcript.clone();
    streams.spawn(async move { forward_ruby_output(stdout, &captured, BuildOutput::Out).await });
    let captured = transcript.clone();
    streams.spawn(async move { forward_ruby_output(stderr, &captured, BuildOutput::Err).await });
    let stream = tokio::time::timeout(std::time::Duration::from_secs(20), async {
        loop {
            if let Some(status) = child.child.try_wait()? {
                while streams.join_next().await.is_some() {}
                let errors = transcript.take().into_iter().filter_map(|row| match row {
                    BuildOutput::Err(line) => Some(line),
                    _ => None,
                }).collect::<Vec<_>>().join("\n");
                anyhow::bail!("Ruby exited before opening its debugger socket ({status}). Make the debug gem available to the selected interpreter.\n{errors}");
            }
            match std::fs::symlink_metadata(&socket) {
                Ok(metadata) => {
                    anyhow::ensure!(metadata.file_type().is_socket(), "Ruby debugger handoff was not a socket");
                    match tokio::net::UnixStream::connect(&socket).await {
                        Ok(stream) => break Ok(stream),
                        Err(error) if error.kind() == std::io::ErrorKind::ConnectionRefused => {}
                        Err(error) => return Err(error.into()),
                    }
                }
                Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
                Err(error) => return Err(error.into()),
            }
            tokio::time::sleep(std::time::Duration::from_millis(25)).await;
        }
    }).await.context("Ruby did not open its debugger socket in time")??;
    let captured = transcript.clone();
    let mut tasks = tokio::task::JoinSet::new();
    tasks.spawn(async move {
        let (status, ()) = tokio::join!(child.child.wait(), async {
            while streams.join_next().await.is_some() {}
        });
        captured.finish(status.ok().and_then(|status| status.code()).map(i64::from));
    });
    Ok(PreparedRubyRunner {
        stream,
        lifetime: RubyRunnerLifetime { tasks, output: transcript, _directory: directory },
    })
}

pub struct Live {
    /// Exact frames from the last interactive stopped response.
    pub published_stack: Mutex<Option<PublishedStack>>,
    /// Positive references actually reported in the current stopped stack.
    pub adapter_sources: Mutex<HashMap<(u64, i64, i64), i64>>,
    pub breakpoint_intents: std::sync::Mutex<HashMap<String, BreakpointIntent>>,
    pub value_references: Mutex<HashMap<(u64, i64, i64), PublishedValues>>,
    pub source_aliases: Vec<String>,
    pub operation: Arc<Mutex<()>>,
    pub breakpoint_operation: Mutex<()>,
    pub stop_generation: Mutex<u64>,
    pub stopped: Mutex<Option<hick_dap::Stopped>>,
    pub observations: Mutex<hick_observe::Run>,
    pub reading: Mutex<Option<hick_observe::reading::Reading>>,
    pub session: Session,
    /// Page offered by this launch after its own terminal reports a listener.
    pub browser_on_listen: Option<String>,
    /// Owned constructed runtime or compiled-test artifacts, deleted with the session.
    /// Plain source debugging normally uses its project directly; selected compiled
    /// tests retain an owned build target while keeping a source-side working directory.
    scratch: Option<tempfile::TempDir>,
    /// Runner-owned lifetime guard. Stop releases it even when a caller still holds Live.
    runner: Mutex<Option<Box<dyn Send>>>,
    runner_output: Option<RunnerOutput>,
    /// The thread the program last stopped on, so a caller need not repeat it.
    pub thread_id: Mutex<Option<i64>>,
    last_touched: Mutex<Instant>,
}
</storycode:copy>
<a id="debug-reference-provenance"></a>
### Keep composite references inside their observed frame

Adapters can reuse numeric references. Record the roots returned by locals,
evaluation and expansion under the exact stop, selected thread and frame.
Unknown references refuse before adapter access. Motion and thread selection
retire this bounded table instead of granting a new frame an old capability.

<storycode:copy id="debug-reference-provenance">
impl Live {
    pub fn take_runner_output(&self) -> Vec<BuildOutput> {
        self.runner_output.as_ref().map_or_else(Vec::new, RunnerOutput::take)
    }

    pub async fn finished_exit_code(&self) -> Option<i64> {
        match &self.runner_output {
            Some(output) => output.wait(Duration::from_secs(3)).await,
            None => self.session.exit().and_then(|exit| exit.code),
        }
    }

    /// A variablesReference is meaningful only where the adapter reported it.
    /// Retire the entire table after motion or thread selection; selecting a
    /// caller still needs that caller's own observed reference roots.
    pub async fn remember_values(
        &self,
        stop: u64,
        thread: i64,
        frame: i64,
        values: &[hick_dap::Variable],
    ) -> Result<()> {
        let mut table = self.value_references.lock().await;
        anyhow::ensure!(
            table.contains_key(&(stop, thread, frame)) || table.len() < 64,
            "Variable frame budget exceeded. Resume or restart the debugger before reading more frames."
        );
        let key = (stop, thread, frame);
        let mut known = table.get(&key).cloned().unwrap_or_default();
        for value in values {
            anyhow::ensure!(
                (0..=i32::MAX as i64).contains(&value.variables_reference),
                "Adapter reported an invalid variable reference. Read this frame again."
            );
            if value.variables_reference > 0 {
                known.references.insert(value.variables_reference);
            }
            if let Some(container) = value.writable_container {
                anyhow::ensure!((1..=i32::MAX as i64).contains(&container), "Adapter reported an invalid variable container");
                known.writable.insert((container, value.name.clone()));
            }
        }
        anyhow::ensure!(
            known.references.len() <= 16384 && known.writable.len() <= 16384,
            "Variable reference budget exceeded. Resume or restart before expanding more values."
        );
        table.insert(key, known);
        Ok(())
    }
    pub async fn require_writable_variable(
        &self, stop: u64, thread: i64, frame: i64, container: i64, name: &str,
    ) -> Result<()> {
        anyhow::ensure!(self.value_references.lock().await.get(&(stop, thread, frame))
            .is_some_and(|values| values.writable.contains(&(container, name.to_owned()))),
            "Variable was not reported as writable in this stopped frame. Read its current value first.");
        Ok(())
    }

    pub async fn require_reference(
        &self,
        stop: u64,
        thread: i64,
        frame: i64,
        reference: i64,
    ) -> Result<()> {
        anyhow::ensure!(
            reference > 0
                && self
                    .value_references
                    .lock()
                    .await
                    .get(&(stop, thread, frame))
                    .is_some_and(|values| values.references.contains(&reference)),
            "Variable reference was not reported in this stopped frame. Read its locals or evaluate the expression again."
        );
        Ok(())
    }
}
</storycode:copy>

<a id="f-24a9413a429b-impl-Live"></a>
### `impl-Live`

<storycode:copy id="f-24a9413a429b-impl-Live">
impl Live {
    /// Owned runtime/artifact directory, for lifetime and cleanup checks.
    /// Plain source launches usually have none; compiled selected tests retain
    /// their build artifacts here even when their working directory is source-side.
    pub fn scratch_path(&self) -> Option<&Path> {
        self.scratch.as_ref().map(|dir| dir.path())
    }

    async fn shutdown(&self) {
        self.session.shutdown().await;
        drop(self.runner.lock().await.take());
    }

    async fn touch(&self) {
        *self.last_touched.lock().await = Instant::now();
    }

    async fn idle_for(&self) -> Duration {
        self.last_touched.lock().await.elapsed()
    }
}
</storycode:copy>
<a id="f-24a9413a429b-Registry"></a>
### `Registry`

<storycode:copy id="f-24a9413a429b-Registry">
#[derive(Default)]
pub struct Registry {
    sessions: Mutex<HashMap<String, Arc<Live>>>,
    reaping: Arc<Mutex<HashMap<String, tokio::sync::watch::Receiver<()>>>>,
    next_id: AtomicU64,
    session_namespace: std::sync::OnceLock<Result<String, String>>,
    projects: Arc<hick_lsp::ProjectContexts>,
    host_root: Option<PathBuf>,
    terminals: Option<Arc<hick_term::Terminals>>,
}
</storycode:copy>
<a id="debug-session-identity"></a>
### Keep session identity distinct across engine lifetimes

A restarted engine resets its counter. Reusing the old session spelling could
make delayed cleanup from a previously owned launch stop a new session. Allocate
one namespace per registry and keep its local counter inside that namespace;
frontends continue treating the entire identifier as opaque.

<storycode:copy id="debug-session-identity">
impl Registry {
    /// Check that a new session can be identified before preparing its runtime.
    pub fn ensure_session_namespace(&self) -> Result<&str> {
        let value=self.session_namespace.get_or_init(|| {
            let mut nonce=[0u8;16];
            getrandom::fill(&mut nonce).map_err(|error|format!("Cannot allocate a debugger identity: {error}. Restart the engine when system randomness is available."))?;
            Ok(nonce.iter().map(|byte|format!("{byte:02x}")).collect())
        });
        value.as_deref().map_err(|error| anyhow::anyhow!("{error}"))
    }
    fn next_session_identity(&self) -> Result<String> {
        Ok(format!(
            "dbg-{}-{}",
            self.ensure_session_namespace()?,
            self.next_id.fetch_add(1, Ordering::SeqCst)
        ))
    }
}
#[cfg(test)]
mod session_identity_tests {
    use super::*;
    #[tokio::test]
    async fn a_concurrent_reaper_waits_for_the_owned_shutdown() {
        let registry = Registry::new();
        let (finished, pending) = tokio::sync::watch::channel(());
        registry.reaping.lock().await.insert("owned".to_owned(), pending);
        let mut reap = std::pin::pin!(registry.reap("owned"));
        assert!(tokio::time::timeout(Duration::from_millis(10), &mut reap).await.is_err());
        assert!(!registry.reap("unrelated").await);
        drop(finished);
        assert!(!reap.await);
    }

    #[test]
    fn delayed_owned_cleanup_cannot_name_a_restarted_engines_session() {
        let previous = Registry::new();
        let first = previous.next_session_identity().unwrap();
        let second = previous.next_session_identity().unwrap();
        let restarted = Registry::new();
        let after_restart = restarted.next_session_identity().unwrap();
        assert_ne!(first, second);
        assert_ne!(first, after_restart);
        assert_ne!(second, after_restart);
    }
}
</storycode:copy>

<a id="f-24a9413a429b-impl-Registry"></a>
### `impl-Registry`

Use the same resolved adapter path for a plain file, a captured fence, a
constructed document and an explicit launch profile. A discovered Java
adapter denotes a language-server host. Pass the runtime project root and
the installation root separately so an authored launch imports its scratch
project while retaining the real workspace's installed adapter.

When a runner has already started a test host, transfer its lifetime guard
alongside the debugger session. Failed attachment drops the guard before a
session is visible. Stop, program completion and idle cleanup take the guard
after adapter shutdown, even when a host still holds a session reference.

<storycode:copy id="f-24a9413a429b-impl-Registry">
impl Registry {
    pub fn new() -> Self {
        Self::default()
    }
    pub fn with_projects(projects: Arc<hick_lsp::ProjectContexts>, host_root: PathBuf) -> Self {
        Self {
            projects,
            host_root: Some(host_root),
            ..Self::default()
        }
    }
    /// The UI shares its ordinary workspace terminals with owned Debug
    /// launches. MCP, capture and attach keep their existing adapter transport.
    pub fn with_terminals(mut self, terminals: Arc<hick_term::Terminals>) -> Self {
        self.terminals = Some(terminals);
        self
    }

    pub async fn start_captured(
        &self,
        uri: &tower_lsp::lsp_types::Url,
        breakpoints: &[Breakpoint],
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        self.start_captured_with_sources(uri, None, breakpoints, &[], &[], None, on_build)
            .await
    }
    pub async fn start_captured_with_sources(
        &self,
        uri: &tower_lsp::lsp_types::Url,
        requested_program: Option<&str>,
        breakpoints: &[Breakpoint],
        sources: &[hick_dap::SourceBreakpoints],
        function_breakpoints: &[hick_dap::session::FunctionBreakpoint],
        exception_filters: Option<&hick_dap::session::ExceptionSelection>,
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        let (id, path, context) = self.projects.get(uri).map_err(anyhow::Error::msg)?;
        let scratch = tempfile::tempdir()?;
        let (entry, mapping) = if let Some(program) = &context.recorded_fence {
            anyhow::ensure!(path == hick_lsp::ProjectContext::RECORDED_MESSAGE,
                "Debug the original message rather than its isolated program copy.");
            anyhow::ensure!(requested_program.is_none_or(|target| target == program),
                "The requested program is not the selected recorded fence. Choose Debug again.");
            let mapping = Mapping::recorded_fence(&context.tree, scratch.path(), &id, program)?;
            let [source] = sources else {
                anyhow::bail!("Recorded fence Debug needs its exact message revision. Reopen the fence and retry.");
            };
            anyhow::ensure!(source.source.is_empty() && source.document.as_path() == mapping.document()
                && source.source_hash.is_some() && source.source_hash == mapping.source_hash(mapping.document()),
                "The recorded fence does not match this message revision. Reopen the fence and retry.");
            let entry = scratch.path().join(program);
            let selected = context.tree.get(program).context("Recorded fence program is unavailable")?;
            std::fs::write(&entry, selected.bytes.as_ref())?;
            (entry, mapping)
        } else {
            hick_lsp::write_tree(scratch.path(), &context.tree).map_err(anyhow::Error::msg)?;
            let mapping = Mapping::captured(&context.tree, scratch.path(), &id, &path)?;
            (scratch.path().join(&path), mapping)
        };
        let install_root = self.host_root.as_deref().unwrap_or(scratch.path()).to_owned();
        let adapter = hick_dap::adapter_for(&entry, &install_root)?;
        let program = hick_dap::build(&entry, scratch.path(), scratch.path(), on_build).await?;
        self.start_discovered_session(
            Launch {
                function_breakpoints: function_breakpoints.to_vec(),
                exception_filters: exception_filters.cloned(),
                transport: adapter.transport,
                multi_session: adapter.multi_session,
                adapter_extra: adapter.launch_extra.clone(),
                adapter: adapter.command,
                program,
                cwd: scratch.path().into(),
                extra: serde_json::json!({}),
            },
            adapter.hosted.then_some((scratch.path().to_owned(), install_root.as_path())),
            mapping,
            breakpoints,
            sources,
            on_build,
            Some(scratch),
            None,
        )
        .await
    }

    /// Start a session over one document, in a scratch clone of its project
    /// — or over a plain file, in place.
    ///
    /// For a document the clone is what makes the isolation guarantee true
    /// rather than intended: the debuggee's writes land in a temp directory
    /// that is deleted when the session ends, so stepping through a cell
    /// that writes a file cannot touch the repository.
    ///
    /// A file that is not a document — `src/main.rs`, `app.py` — has nothing
    /// woven to protect and no transcript to keep honest; it is the person's
    /// own program in the person's own checkout, and it runs where their
    /// `cargo run` would, with `root` as the folder the app opened. See
    /// [`Self::start_plain`].
    pub async fn start(
        &self,
        document: &Path,
        breakpoints: &[Breakpoint],
        program: Option<&str>,
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        self.start_at(
            document,
            breakpoints,
            program,
            &hick_lsp::ProjectEndpoint::New,
            on_build,
        )
        .await
    }
    pub async fn start_at(
        &self,
        document: &Path,
        breakpoints: &[Breakpoint],
        program: Option<&str>,
        endpoint: &hick_lsp::ProjectEndpoint,
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        self.start_at_with_sources(document, breakpoints, program, endpoint, &[], &[], None, on_build)
            .await
    }
    pub async fn start_at_with_sources(
        &self,
        document: &Path,
        breakpoints: &[Breakpoint],
        program: Option<&str>,
        endpoint: &hick_lsp::ProjectEndpoint,
        sources: &[hick_dap::SourceBreakpoints],
        function_breakpoints: &[hick_dap::session::FunctionBreakpoint],
        exception_filters: Option<&hick_dap::session::ExceptionSelection>,
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        if !is_document(document) {
            // No folder was named, so the repository the file is in stands
            // in for it — the same bound a plain file's language server
            // falls back to.
            let root = repository_of(document);
            return self
                .start_plain_with_sources(document, &root, breakpoints, sources, function_breakpoints, exception_filters, on_build)
                .await;
        }
        let source = std::fs::read_to_string(document)
            .with_context(|| format!("reading {}", document.display()))?;
        let project = document.parent().unwrap_or(Path::new("."));

        let scratch = tempfile::tempdir().context("making a scratch directory for the session")?;
        let (mapping, files, selected_program) =
            crate::debug_documents::debug_state_at(document, &source, scratch.path(), endpoint)?;
        // Which file to run, when the document generates more than one.
        //
        // Guessing was the old behaviour and it is only right by accident: a
        // document with two Python files got the first one, with nothing on
        // screen to say which. Naming it is the caller's job; falling back to
        // the first debuggable file keeps "just debug this" working.
        let entry = match selected_program.as_deref().or(program) {
            Some(named) => {
                let wanted = scratch.path().join(named);
                files
                    .iter()
                    .find(|path| **path == wanted)
                    .cloned()
                    .with_context(|| {
                        format!(
                            "this document does not generate {named}. It generates: {}",
                            files
                                .iter()
                                .filter_map(|p| p.strip_prefix(scratch.path()).ok())
                                .map(|p| p.display().to_string())
                                .collect::<Vec<_>>()
                                .join(", ")
                        )
                    })?
            }
            None => hick_dap::entry_point(&files)?,
        };
        let adapter = hick_dap::adapter_for(&entry, project)?;
        tracing_adapter(&adapter);

        // A compiled language's generated file is not a program: `Program.cs`
        // is source, and what netcoredbg launches is the assembly a build
        // produces. `entry_point` and `adapter_for` above are unchanged and
        // still name the SOURCE, because the source is what has a language;
        // this is the step that turns it into the thing to launch. For
        // Python, Node and Go it returns the path it was given.
        //
        // `on_build` carries the build's own output out to whoever asked for
        // the session, and it is called on the failing path too — a build
        // that fails says why in MSBuild's words, and losing those in favour
        // of "build failed" is the thing this exists to prevent.
        let program = hick_dap::build(&entry, scratch.path(), project, on_build).await?;

        self.start_discovered_session(
            Launch {
                function_breakpoints: function_breakpoints.to_vec(),
                exception_filters: exception_filters.cloned(),
                transport: adapter.transport,
                multi_session: adapter.multi_session,
                adapter_extra: adapter.launch_extra.clone(),
                adapter: adapter.command,
                program: program.clone(),
                cwd: scratch.path().to_path_buf(),
                extra: serde_json::json!({}),
            },
            adapter.hosted.then_some((scratch.path().to_owned(), project)),
            mapping,
            breakpoints,
            sources,
            on_build,
            Some(scratch),
            None,
        )
        .await
    }

    /// Start a session over a file that is not a document, in its own
    /// project.
    ///
    /// The same adapters, the same session API, the same breakpoints and
    /// frames — with three differences that are all the same difference:
    /// the file is debugged **as itself**. The mapping is the identity
    /// (`Mapping::identity`), so a breakpoint on line 12 is a breakpoint on
    /// line 12 of the file; the build, when the language needs one, runs in
    /// the nearest project above the file and into that project's own
    /// output (`hick_dap::build_plain`); and the program runs with the
    /// project directory as its working directory, because that is where
    /// the person's own `cargo run` or `python app.py` would run it.
    ///
    /// `root` is the folder the app opened. Discovery looks for adapters
    /// from there, the way it does for a document, and no project file above
    /// it counts.
    pub async fn start_plain(
        &self,
        file: &Path,
        root: &Path,
        breakpoints: &[Breakpoint],
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        self.start_plain_with_sources(file, root, breakpoints, &[], &[], None, on_build)
            .await
    }
    pub async fn start_plain_with_sources(
        &self,
        file: &Path,
        root: &Path,
        breakpoints: &[Breakpoint],
        sources: &[hick_dap::SourceBreakpoints],
        function_breakpoints: &[hick_dap::session::FunctionBreakpoint],
        exception_filters: Option<&hick_dap::session::ExceptionSelection>,
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        if !file.is_file() {
            bail!(
                "{} is not a file in this folder, so there is nothing to debug.",
                file.display()
            );
        }
        let adapter = hick_dap::adapter_for(file, root)?;
        tracing_adapter(&adapter);
        let program = hick_dap::build_plain(file, root, on_build).await?;
        let cwd = project_dir_of(root, file);
        let extra = if hick_dap::language_of(file) == Some("python") {
            hick_project_env::python_interpreter(file.parent().unwrap_or(root), root)
                .map(|python| serde_json::json!({"python": python}))
                .unwrap_or_else(|| serde_json::json!({}))
        } else {
            serde_json::json!({})
        };
        self.start_discovered_session(
            Launch {
                function_breakpoints: function_breakpoints.to_vec(),
                exception_filters: exception_filters.cloned(),
                transport: adapter.transport,
                multi_session: adapter.multi_session,
                adapter_extra: adapter.launch_extra.clone(),
                adapter: adapter.command,
                program,
                cwd,
                extra,
            },
            adapter.hosted.then_some((root.to_owned(), root)),
            Mapping::identity(file),
            breakpoints,
            sources,
            on_build,
            None,
            None,
        )
        .await
    }

    async fn start_discovered_session(
        &self,
        mut launch: Launch,
        java_roots: Option<(PathBuf, &Path)>,
        mapping: Mapping,
        breakpoints: &[Breakpoint],
        sources: &[hick_dap::SourceBreakpoints],
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
        scratch: Option<tempfile::TempDir>,
        browser_on_listen: Option<String>,
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        let mapping = Arc::new(mapping);
        if launch.transport == hick_dap::Transport::RubyProgram {
            #[cfg(not(unix))]
            anyhow::bail!("Ruby Debug requires a Unix runtime");
            #[cfg(unix)]
            {
                let (ruby, adapter_args) = launch.adapter.split_first().context("Ruby interpreter unavailable")?;
                let mut command = tokio::process::Command::new(ruby);
                let arguments: Vec<String> = launch.extra.get("args").cloned().map(serde_json::from_value).transpose()?.unwrap_or_default();
                let environment: std::collections::BTreeMap<String, String> =
                    launch.extra.get("env").cloned().map(serde_json::from_value).transpose()?.unwrap_or_default();
                command.args(adapter_args).arg("--").arg(&launch.program).args(arguments)
                    .envs(environment).current_dir(&launch.cwd);
                let stop_at_entry = launch.extra["stopOnEntry"].as_bool().unwrap_or(false);
                launch.extra = serde_json::json!({ "localfs": true, "nonstop": !stop_at_entry });
                on_build(BuildOutput::Note("Starting Ruby with a private debugger socket".into()));
                let runner = prepare_ruby_runner(command).await?;
                return self.attach_ruby_runner(
                    launch, runner, mapping, breakpoints, sources, scratch, browser_on_listen,
                ).await;
            }
        }
        let (session, statuses) = if let Some((project_root, install_root)) = java_roots {
            Session::start_java_with_sources(
                launch, &project_root, install_root, mapping, breakpoints, sources, on_build, self.terminals.clone(),
            ).await?
        } else {
            self.start_runtime(launch, mapping, breakpoints, sources).await?
        };
        self.register_runtime(session, scratch, statuses, None, None, browser_on_listen).await
    }

    pub async fn start_runtime(
        &self,
        launch: Launch,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[hick_dap::SourceBreakpoints],
    ) -> Result<(Session, Vec<BreakpointStatus>)> {
        Session::start_with_terminal(launch, mapping, breakpoints, sources, self.terminals.clone()).await
    }

    /// The provider must admit the test host PID and supply a guard whose
    /// destructor closes its owned runner on every exit path.
    pub async fn attach_runner(
        &self,
        launch: Launch,
        process_id: std::num::NonZeroU32,
        inspector_port: Option<std::num::NonZeroU16>,
        runner: impl Send + 'static,
        output: Option<RunnerOutput>,
        mapping: Arc<Mapping>,
        sources: &[hick_dap::SourceBreakpoints],
        scratch: Option<tempfile::TempDir>,
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        let (session, statuses) = if let Some(port) = inspector_port {
            Session::attach_to_owned_inspector(launch, port, mapping, sources, self.terminals.clone()).await?
        } else {
            Session::attach_to_owned_process(launch, process_id, mapping, &[], sources, self.terminals.clone()).await?
        };
        self.register_runtime(session, scratch, statuses, Some(Box::new(runner)), output, None).await
    }

    #[cfg(unix)]
    pub async fn attach_ruby_runner(
        &self,
        launch: Launch,
        runner: PreparedRubyRunner,
        mapping: Arc<Mapping>,
        breakpoints: &[Breakpoint],
        sources: &[hick_dap::SourceBreakpoints],
        scratch: Option<tempfile::TempDir>,
        browser_on_listen: Option<String>,
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        let PreparedRubyRunner { stream, lifetime } = runner;
        let output = lifetime.output.clone();
        let (session, statuses) = Session::attach_to_owned_socket(
            launch, stream, mapping, breakpoints, sources, self.terminals.clone(),
        ).await?;
        self.register_runtime(session, scratch, statuses, Some(Box::new(lifetime)), Some(output), browser_on_listen).await
    }

    pub async fn attach_java_runner(
        &self,
        launch: Launch,
        adapter: hick_plugins::java_debug::Prepared,
        debuggee_port: std::num::NonZeroU16,
        runner: impl Send + 'static,
        output: RunnerOutput,
        mapping: Arc<Mapping>,
        sources: &[hick_dap::SourceBreakpoints],
        scratch: Option<tempfile::TempDir>,
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.ensure_session_namespace()?;
        let (session, statuses) = Session::attach_java_test(
            launch, adapter, debuggee_port, mapping, sources, self.terminals.clone(),
        ).await?;
        self.register_runtime(session, scratch, statuses, Some(Box::new(runner)), Some(output), None).await
    }

    /// Retain an adapter session and the scratch directory owned by its launch.
    pub async fn register(
        &self,
        session: Session,
        scratch: Option<tempfile::TempDir>,
        statuses: Vec<BreakpointStatus>,
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        self.register_runtime(session, scratch, statuses, None, None, None).await
    }

    async fn register_runtime(
        &self,
        session: Session,
        scratch: Option<tempfile::TempDir>,
        statuses: Vec<BreakpointStatus>,
        runner: Option<Box<dyn Send>>,
        runner_output: Option<RunnerOutput>,
        browser_on_listen: Option<String>,
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        let id = match self.next_session_identity() {
            Ok(id) => id,
            Err(error) => {
                session.shutdown().await;
                return Err(error);
            }
        };
        let observations = hick_observe::Run::new(
            session.observation_source.clone().into_iter().collect(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap_or_default()
                .as_millis() as u64,
        );
        let source_aliases = session
            .observation_source
            .as_ref()
            .and_then(|source| {
                let root = self.host_root.as_ref()?;
                let path = Path::new(&source.uri).canonicalize().ok()?;
                let root = root.canonicalize().ok()?;
                let relative = path
                    .strip_prefix(root)
                    .ok()?
                    .to_string_lossy()
                    .replace('\\', "/");
                Some(vec![relative.clone(), format!("hick:///{relative}")])
            })
            .unwrap_or_default();
        let live = Arc::new(Live {
            breakpoint_intents: std::sync::Mutex::new(HashMap::new()),
            published_stack: Mutex::new(None),
            adapter_sources: Mutex::new(HashMap::new()),
            value_references: Mutex::new(HashMap::new()),
            source_aliases,
            operation: Arc::new(Mutex::new(())),
            breakpoint_operation: Mutex::new(()),
            stop_generation: Mutex::new(1),
            stopped: Mutex::new(None),
            observations: Mutex::new(observations),
            reading: Mutex::new(None),
            session,
            browser_on_listen,
            scratch,
            runner: Mutex::new(runner),
            runner_output,
            thread_id: Mutex::new(None),
            last_touched: Mutex::new(Instant::now()),
        });
        self.sessions.lock().await.insert(id.clone(), live.clone());
        Ok((id, live, statuses))
    }

    /// Look a session up, and mark it as still wanted.
    pub async fn get(&self, id: &str) -> Result<Arc<Live>> {
        self.sweep().await;
        let live = self
            .sessions
            .lock()
            .await
            .get(id)
            .cloned()
            .with_context(|| {
                format!(
                    "no debug session `{id}`. It may have ended on its own: a session that sits \
                     untouched for {} minutes is closed, because a debugger nobody is watching is \
                     a process holding a working directory open.",
                    IDLE_TIMEOUT.as_secs() / 60
                )
            })?;
        live.touch().await;
        Ok(live)
    }

    /// End one session, and complain if there was nothing to end.
    pub async fn stop(&self, id: &str) -> Result<()> {
        if self.reap(id).await {
            Ok(())
        } else {
            bail!("no debug session `{id}` to stop")
        }
    }

    /// End one session if it is still here; true when this call did the work.
    ///
    /// The debuggee finishing and an explicit stop legitimately race — the
    /// app reaps the session the moment the program ends, and the person may
    /// press Stop a beat later. Whoever gets here second must find "already
    /// gone", not an error, so this is the idempotent form `stop` and the
    /// finished-program path both stand on. Concurrent requests wait for
    /// the same cleanup before confirming that the session has ended. The adapter process is killed by
    /// the shutdown, and the scratch clone is deleted when the last handle to
    /// the session drops.
    pub async fn reap(&self, id: &str) -> bool {
        let (mut pending, initiated) = {
            let mut reaping = self.reaping.lock().await;
            if let Some(pending) = reaping.get(id) {
                (pending.clone(), false)
            } else if let Some(live) = self.sessions.lock().await.remove(id) {
                let (finished, pending) = tokio::sync::watch::channel(());
                reaping.insert(id.into(), pending.clone());
                let reaping = Arc::clone(&self.reaping);
                let id = id.to_owned();
                tokio::spawn(async move {
                    live.shutdown().await;
                    drop(live);
                    drop(finished);
                    reaping.lock().await.remove(&id);
                });
                (pending, true)
            } else {
                return false;
            }
        };
        // The task closes the channel after the adapter and owned runner finish.
        let _ = pending.changed().await;
        initiated
    }

    /// End every session. Called when the process that owns them is going
    /// away, so nothing outlives the thing that started it.
    pub async fn stop_all(&self) {
        let sessions: Vec<Arc<Live>> = self.sessions.lock().await.drain().map(|(_, v)| v).collect();
        for live in sessions {
            live.shutdown().await;
        }
    }

    /// Close anything that has been idle too long.
    async fn sweep(&self) {
        let mut expired = Vec::new();
        {
            let sessions = self.sessions.lock().await;
            for (id, live) in sessions.iter() {
                if live.idle_for().await > IDLE_TIMEOUT {
                    expired.push(id.clone());
                }
            }
        }
        for id in expired {
            if self.reap(&id).await {
                tracing::info!(session = %id, "closed an idle debug session");
            }
        }
    }

    pub async fn len(&self) -> usize {
        self.sessions.lock().await.len()
    }

    pub async fn is_empty(&self) -> bool {
        self.len().await == 0
    }
}
</storycode:copy>
<a id="f-24a9413a429b-tracing_adapter"></a>
### `tracing_adapter`

<storycode:copy id="f-24a9413a429b-tracing_adapter">
fn tracing_adapter(found: &hick_dap::Discovered) {
    tracing::info!(
        adapter = found.adapter,
        origin = found.origin,
        command = found.command.join(" "),
        "discovered a debug adapter"
    );
}
</storycode:copy>
<a id="f-24a9413a429b-is_document"></a>
### `is_document`

The language of a generated file, by extension, for adapter routing.
Whether a path is a Markdown document, as opposed to a file to debug as
itself. By extension: the same line `hick-lsp` draws for a plain file's
language server.

<storycode:copy id="f-24a9413a429b-is_document">
/// The language of a generated file, by extension, for adapter routing.
///
/// Whether a path is a Markdown document, as opposed to a file to debug as
/// itself. By extension: the same line `hick-lsp` draws for a plain file's
/// language server.
pub fn is_document(path: &Path) -> bool {
    path.extension().is_some_and(|ext| ext == "md")
}
</storycode:copy>
<a id="f-24a9413a429b-repository_of"></a>
### `repository_of`

The nearest ancestor holding a `.git`, else the file's own directory.

<storycode:copy id="f-24a9413a429b-repository_of">
/// The nearest ancestor holding a `.git`, else the file's own directory.
fn repository_of(file: &Path) -> PathBuf {
    let own = file.parent().unwrap_or(Path::new(".")).to_path_buf();
    let mut dir = own.as_path();
    loop {
        if dir.join(".git").exists() {
            return dir.to_path_buf();
        }
        let Some(parent) = dir.parent() else {
            return own;
        };
        dir = parent;
    }
}
</storycode:copy>
<a id="f-24a9413a429b-project_dir_of"></a>
### `project_dir_of`

The directory a plain file's program runs in: the nearest project above
it (`Cargo.toml`, `package.json`, `pyproject.toml`, `go.mod`, a
`.csproj`), stopping at `root`, else the file's own directory.
The same rule the run-test gutter uses to pick where `cargo test` runs,
for the same reason: a program reads its config and writes its output
relative to where its own tools run it.

<storycode:copy id="f-24a9413a429b-project_dir_of">
/// The directory a plain file's program runs in: the nearest project above
/// it (`Cargo.toml`, `package.json`, `pyproject.toml`, `go.mod`, a
/// `.csproj`), stopping at `root`, else the file's own directory.
///
/// The same rule the run-test gutter uses to pick where `cargo test` runs,
/// for the same reason: a program reads its config and writes its output
/// relative to where its own tools run it.
fn project_dir_of(root: &Path, file: &Path) -> PathBuf {
    const MANIFESTS: [&str; 5] = [
        "Cargo.toml",
        "package.json",
        "pyproject.toml",
        "go.mod",
        ".csproj",
    ];
    let own = file.parent().unwrap_or(root).to_path_buf();
    let mut dir = own.as_path();
    loop {
        let Ok(entries) = std::fs::read_dir(dir) else {
            break;
        };
        let has_manifest = entries.flatten().any(|entry| {
            let name = entry.file_name();
            let name = name.to_string_lossy();
            MANIFESTS.iter().any(|m| {
                if m.starts_with('.') {
                    name.ends_with(m)
                } else {
                    name == *m
                }
            })
        });
        if has_manifest {
            return dir.to_path_buf();
        }
        if dir == root {
            break;
        }
        let Some(parent) = dir.parent() else { break };
        dir = parent;
    }
    own
}
</storycode:copy>
<a id="f-24a9413a429b-tests"></a>
### `tests`

<storycode:copy id="f-24a9413a429b-tests">
#[cfg(test)]
mod tests {
    use super::*;

    // Failed startup must close the runner even though no Live was published.
    #[tokio::test]
    async fn failed_runner_attach_releases_its_lifetime_guard() {
        let registry = Registry::new();
        let root = tempfile::tempdir().unwrap();
        let program = root.path().join("test.cs");
        std::fs::write(&program, "class Test {}").unwrap();
        let mapping = Arc::new(Mapping::identity(&program));
        let launch = Launch {
            function_breakpoints: Vec::new(),
            exception_filters: None,
            adapter: Vec::new(),
            transport: hick_dap::Transport::Stdio,
            adapter_extra: serde_json::json!({}),
            multi_session: true,
            program,
            cwd: root.path().to_path_buf(),
            extra: serde_json::json!({}),
        };
        let ownership = Arc::new(());
        let live_runner = Arc::downgrade(&ownership);
        let result = registry.attach_runner(
            launch, std::num::NonZeroU32::new(1).unwrap(), None, ownership, None, mapping, &[], None,
        ).await;
        assert!(result.is_err());
        assert!(live_runner.upgrade().is_none());
        assert!(registry.is_empty().await);
    }

    #[tokio::test]
    async fn an_unknown_session_says_why_it_might_be_gone() {
        let registry = Registry::new();
        let error = match registry.get("dbg-404").await {
            Ok(_) => panic!("a session that was never started was found"),
            Err(error) => error.to_string(),
        };
        assert!(error.contains("dbg-404"), "{error}");
        // The likely cause, named: sessions expire, and a caller that does
        // not know that reads "no such session" as a bug.
        assert!(error.contains("untouched"), "{error}");
    }

    #[tokio::test]
    async fn stopping_something_that_is_not_running_is_an_error_not_a_panic() {
        let registry = Registry::new();
        assert!(registry.stop("dbg-nope").await.is_err());
        assert!(registry.is_empty().await);
    }

    #[tokio::test]
    async fn a_document_with_nothing_debuggable_says_so() {
        let dir = tempfile::tempdir().unwrap();
        let doc = dir.path().join("d.md");
        std::fs::write(
            &doc,
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
             <hick:doc xmlns:hick=\"http://www.hickorydocs.com/1.0\" weave=\"o.md\">\n\
             # Only prose\n\
             </hick:doc>\n",
        )
        .unwrap();
        let registry = Registry::new();
        let error = match registry.start(&doc, &[], None, &mut |_| {}).await {
            Ok(_) => panic!("a document with no code started a debugger"),
            Err(error) => format!("{error:#}"),
        };
        assert!(error.contains("nothing to debug"), "{error}");
        assert!(error.contains("hick dap list"), "{error}");
    }

    #[tokio::test(flavor = "multi_thread")]
    async fn a_markdown_csharp_document_builds_and_stops_on_its_own_line() {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        std::fs::create_dir_all(root.join(".git")).unwrap();
        #[cfg(unix)]
        {
            let cache = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../.hick-cache");
            if cache.join("adapters/netcoredbg/netcoredbg").exists() {
                std::os::unix::fs::symlink(cache, root.join(".hick-cache")).unwrap();
            }
        }
        if hick_dap::discover("csharp", root).is_none() {
            eprintln!("SKIPPED: no C# debug adapter (`hick dap install csharp`)");
            return;
        }
        if std::process::Command::new("dotnet")
            .arg("--version")
            .status()
            .map(|status| !status.success())
            .unwrap_or(true)
        {
            eprintln!("SKIPPED: no .NET SDK on this machine");
            return;
        }
        let doc = root.join("greeter.md");
        std::fs::write(
            &doc,
            r#"# Greeter

<hick:file path="app/Greeter.csproj">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net10.0</TargetFramework>
  </PropertyGroup>
</Project>
</hick:file>

<hick:file path="app/Program.cs">
class Program
{
    static void Main()
    {
        System.Console.WriteLine("Hello");
    }
}
</hick:file>
"#,
        )
        .unwrap();

        let registry = Registry::new();
        let breakpoints = [Breakpoint {
            line: 16,
            condition: None,
            hit_condition: None,
            log_message: None,
        }];
        let (_id, live, _) = registry
            .start(&doc, &breakpoints, None, &mut |_| {})
            .await
            .expect("the Markdown document's C# project starts");
        let stopped = live
            .session
            .wait_for_stop(Duration::from_secs(60))
            .await
            .expect("the adapter answers")
            .expect("the C# breakpoint stops the program");
        let frames = live.session.stack(stopped.thread_id).await.unwrap();
        assert_eq!(frames[0].line, Some(16), "{frames:?}");
    }

    #[test]
    fn a_plain_file_runs_in_the_nearest_project_above_it() {
        // Protects docs/guarantees/debugging/a-plain-file-has-the-same-debugger.md
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path();
        std::fs::create_dir_all(root.join("crates/foo/src")).unwrap();
        std::fs::write(root.join("Cargo.toml"), "").unwrap();
        std::fs::write(root.join("crates/foo/Cargo.toml"), "").unwrap();
        let file = root.join("crates/foo/src/main.rs");
        std::fs::write(&file, "").unwrap();
        assert_eq!(project_dir_of(root, &file), root.join("crates/foo"));
        // A stray script with no manifest anywhere runs where it lives.
        let loose = tempfile::tempdir().unwrap();
        std::fs::create_dir_all(loose.path().join("tools")).unwrap();
        let script = loose.path().join("tools/x.py");
        std::fs::write(&script, "").unwrap();
        assert_eq!(
            project_dir_of(loose.path(), &script),
            loose.path().join("tools")
        );
        assert!(!is_document(&script));
        assert!(is_document(Path::new("notes/a.md")));
    }
}
</storycode:copy>

### Assemble `crates/hick-debug/src/debug_sessions.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.


<storycode:file path="crates/hick-debug/src/debug_sessions.rs"><storycode:paste select="#f-24a9413a429b-profiles"/><storycode:paste select="#f-24a9413a429b-reading"/><storycode:paste select="#f-24a9413a429b-use_declaration-2"/><storycode:paste select="#f-24a9413a429b-use_declaration"/><storycode:paste select="#f-24a9413a429b-IDLE_TIMEOUT"/><storycode:paste select="#f-24a9413a429b-Live"/><storycode:paste select="#debug-reference-provenance"/><storycode:paste select="#f-24a9413a429b-impl-Live"/><storycode:paste select="#f-24a9413a429b-Registry"/><storycode:paste select="#debug-session-identity"/><storycode:paste select="#f-24a9413a429b-impl-Registry"/><storycode:paste select="#f-24a9413a429b-tracing_adapter"/><storycode:paste select="#f-24a9413a429b-is_document"/><storycode:paste select="#f-24a9413a429b-repository_of"/><storycode:paste select="#f-24a9413a429b-project_dir_of"/><storycode:paste select="#f-24a9413a429b-tests"/></storycode:file>

## Compile the debugger separately

Build launch discovery, document mapping, and session lifetime in one library.
Its dependencies point toward the language and adapter crates. HTTP, MCP, and
workspace admission stay in the host, which can register an already admitted
test session with the same registry. Launch fingerprints serialize byte
origins, so this package enables that language feature for standalone builds.
The existing session identity witness
above still checks that an earlier engine lifetime cannot name a new session.

<storycode:entry path="crates/hick-debug/Cargo.toml">
[package]
name = "hick-debug"
version = "0.1.0"
edition.workspace = true
publish.workspace = true
license.workspace = true

[dependencies]
anyhow = "1"
getrandom = "0.3"
hick-dap = { path = "../hick-dap" }
hick-lang = { workspace = true, features = ["serde"] }
hick-lsp = { path = "../hick-lsp" }
hick-observe = { path = "../hick-observe" }
hick-plugins = { path = "../hick-plugins" }
hick-term = { path = "../hick-term" }
hick-project-env = { path = "../hick-project-env" }
ignore = "0.4"
libc = "0.2"
regex = "1"
serde = { version = "1", features = ["derive"] }
serde_json = "1"
sha2 = "0.10"
tempfile = "3"
tokio = { version = "1", features = ["fs", "io-util", "macros", "process", "rt", "sync", "time"] }
tower-lsp = "0.20"
tracing = "0.1"
</storycode:entry>

<storycode:entry path="crates/hick-debug/src/lib.rs">
//! Launch planning and live debugger sessions shared by Hickory hosts.

mod debug_documents;
pub mod debug_sessions;
pub mod launch_profiles;
</storycode:entry>

</storycode:doc>
