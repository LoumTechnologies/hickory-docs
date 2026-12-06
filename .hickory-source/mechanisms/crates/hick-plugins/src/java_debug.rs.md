<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/java_debug.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-2d734a88c587"></a>
## `crates/hick-plugins/src/java_debug.rs`

Related contracts: [A Debugger That Lives In A Language Server Is Asked For](../../../../guarantees/debugging/a-debugger-that-lives-in-a-language-server-is-asked-for/contract.md).

<a id="f-2d734a88c587-READY_TIMEOUT"></a>
### `READY_TIMEOUT`

Starting a Java debug session, which means starting a language server.
# Why this exists at all
Every other adapter here is a program hick finds and spawns. `java-debug`
is not a program: it is an Eclipse plugin that runs **inside**
eclipse.jdt.ls, and the way a client gets a debug session out of it is to
send the language server an ordinary `workspace/executeCommand` named
`vscode.java.startDebugSession` and read a **port number** out of the
reply. From there it is ordinary DAP over TCP, which `hick-dap` already
speaks.
So this module is the seam `docs/specs/freeform/debugging-the-jvm.md`
describes: `hick-dap` must not depend on `hick-lsp` — that inverts the
layering and would let every debug session in every language drag a
language server behind it — so the crate that owns both ends does the
asking, and hands `hick-dap` a port.
# Why a dedicated server rather than the editor's
A document's Java is woven into a **scratch directory**, and jdt.ls is
rooted at one place for its lifetime. The editor's session is rooted at
the folder the app opened, which is not where the document's code is. So
a debug session gets its own short-lived server, rooted where the code
actually is.
This is the expensive part and it is not hidden: jdt.ls takes tens of
seconds to import a project the first time, and every step of it is
reported through `on_output` into the same terminal a build is watched in.
# What was measured, on 2026-09-04
A directory holding one `Main.java` and **no build file at all** is enough:
jdt.ls creates an "invisible project", compiles it with its own bundled
compiler (no `javac` on the machine is required), and
`vscode.java.startDebugSession` answers with a port. A breakpoint set over
that port came back `verified: true` and the program stopped on it. That
was the open question in the design, and it is the reason a document does
not have to generate a `pom.xml`.

<storycode:copy id="f-2d734a88c587-READY_TIMEOUT">
//! Starting a Java debug session, which means starting a language server.
//!
//! # Why this exists at all
//!
//! Every other adapter here is a program hick finds and spawns. `java-debug`
//! is not a program: it is an Eclipse plugin that runs **inside**
//! eclipse.jdt.ls, and the way a client gets a debug session out of it is to
//! send the language server an ordinary `workspace/executeCommand` named
//! `vscode.java.startDebugSession` and read a **port number** out of the
//! reply. From there it is ordinary DAP over TCP, which `hick-dap` already
//! speaks.
//!
//! So this module is the seam `docs/specs/freeform/debugging-the-jvm.md`
//! describes: `hick-dap` must not depend on `hick-lsp` — that inverts the
//! layering and would let every debug session in every language drag a
//! language server behind it — so the crate that owns both ends does the
//! asking, and hands `hick-dap` a port.
//!
//! # Why a dedicated server rather than the editor's
//!
//! A document's Java is woven into a **scratch directory**, and jdt.ls is
//! rooted at one place for its lifetime. The editor's session is rooted at
//! the folder the app opened, which is not where the document's code is. So
//! a debug session gets its own short-lived server, rooted where the code
//! actually is.
//!
//! This is the expensive part and it is not hidden: jdt.ls takes tens of
//! seconds to import a project the first time, and every step of it is
//! reported through `on_output` into the same terminal a build is watched in.
//!
//! # What was measured, on 2026-09-04
//!
//! A directory holding one `Main.java` and **no build file at all** is enough:
//! jdt.ls creates an "invisible project", compiles it with its own bundled
//! compiler (no `javac` on the machine is required), and
//! `vscode.java.startDebugSession` answers with a port. A breakpoint set over
//! that port came back `verified: true` and the program stopped on it. That
//! was the open question in the design, and it is the reason a document does
//! not have to generate a `pom.xml`.

use std::path::Path;
use std::process::Stdio;
use std::sync::atomic::{AtomicI64, Ordering};
use std::time::Duration;

use crate::build::BuildOutput;
use crate::java::installed;
use anyhow::{Context, Result, bail};
use serde_json::{Value, json};
use tokio::io::{AsyncBufReadExt, AsyncReadExt, AsyncWriteExt, BufReader};
use tokio::process::{Child, ChildStdin};
use tokio::sync::{Mutex, mpsc};

/// How long to wait for jdt.ls to report itself ready.
///
/// Generous on purpose: this is a JVM starting, an OSGi framework coming up,
/// and a project being imported. A machine that has never run it before is
/// slower again.
const READY_TIMEOUT: Duration = Duration::from_secs(180);

</storycode:copy>
<a id="f-2d734a88c587-COMMAND_TIMEOUT"></a>
### `COMMAND_TIMEOUT`

How long any one command may take once the server is ready.

<storycode:copy id="f-2d734a88c587-COMMAND_TIMEOUT">
/// How long any one command may take once the server is ready.
const COMMAND_TIMEOUT: Duration = Duration::from_secs(120);

</storycode:copy>
<a id="f-2d734a88c587-Prepared"></a>
### `Prepared`

What a debug session needs, once the language server has answered.

<storycode:copy id="f-2d734a88c587-Prepared">
/// What a debug session needs, once the language server has answered.
pub struct Prepared {
    /// The port java-debug is listening on.
    pub port: u16,
    /// The launch arguments java-debug requires: it does not take a
    /// `program`, it takes a main class and a classpath.
    pub launch: Value,
    /// The server, held for the life of the session. Dropping it kills
    /// jdt.ls, and java-debug lives inside jdt.ls.
    server: Child,
    // jdt.ls exits when its client closes stdin. The adapter shares that JVM.
    _lsp: Lsp,
}

</storycode:copy>
<a id="f-2d734a88c587-impl-Prepared"></a>
### `impl-Prepared`

Java Debug takes one argument string. Encode the profile's argument vector
for the adapter's parser so quotes, backslashes, spaces and empty arguments
stay within their original boundaries. The adapter launches the process
directly, using different backslash rules on Windows.

<storycode:copy id="f-2d734a88c587-impl-Prepared">
impl Prepared {
    /// End the language server, and the debug adapter inside it.
    pub async fn shutdown(&mut self) {
        let _ = self.server.kill().await;
    }
}

pub fn launch_arguments(arguments: &[String]) -> String {
    arguments.iter().map(|argument| quote_argument(argument, cfg!(windows)))
        .collect::<Vec<_>>().join(" ")
}

fn quote_argument(argument: &str, windows: bool) -> String {
    if !windows {
        return format!("\"{}\"", argument.replace('\\', "\\\\").replace('"', "\\\""));
    }
    let mut quoted = String::from("\"");
    let mut backslashes = 0;
    for character in argument.chars() {
        if character == '\\' {
            backslashes += 1;
            continue;
        }
        let count = if character == '"' { 2 * backslashes + 1 } else { backslashes };
        quoted.extend(std::iter::repeat_n('\\', count));
        quoted.push(character);
        backslashes = 0;
    }
    quoted.extend(std::iter::repeat_n('\\', 2 * backslashes));
    quoted.push('"');
    quoted
}

</storycode:copy>
<a id="f-2d734a88c587-Lsp"></a>
### `Lsp`

A minimal LSP client: enough to initialize, open a file, hear when the
server is ready, and execute three commands.
Deliberately not `hick_lsp::ChildLspHandle`. That handle serves the
EDITOR's session — one per workspace, rooted at the folder the app
opened, living as long as the window. This one is rooted at a scratch
directory and dies with the debug session, and entangling the two
lifetimes would mean a debug session could end the editor's intelligence.

<storycode:copy id="f-2d734a88c587-Lsp">
/// A minimal LSP client: enough to initialize, open a file, hear when the
/// server is ready, and execute three commands.
///
/// Deliberately not `hick_lsp::ChildLspHandle`. That handle serves the
/// EDITOR's session — one per workspace, rooted at the folder the app
/// opened, living as long as the window. This one is rooted at a scratch
/// directory and dies with the debug session, and entangling the two
/// lifetimes would mean a debug session could end the editor's intelligence.
struct Lsp {
    stdin: Mutex<ChildStdin>,
    next_id: AtomicI64,
    replies: Mutex<mpsc::UnboundedReceiver<(i64, Value)>>,
    status: Mutex<mpsc::UnboundedReceiver<String>>,
}

</storycode:copy>
<a id="f-2d734a88c587-impl-Lsp"></a>
### `impl-Lsp`

The preparer keeps one outstanding request. Closing the reply stream wakes
that request immediately. A live provider that supplies no reply still has
its ordinary timeout.

<storycode:copy id="f-2d734a88c587-impl-Lsp">
impl Lsp {
    fn start(child: &mut Child) -> Result<Self> {
        let stdin = child.stdin.take().context("jdt.ls stdin")?;
        let stdout = child.stdout.take().context("jdt.ls stdout")?;
        let (reply_tx, replies) = mpsc::unbounded_channel();
        let (status_tx, status_rx) = mpsc::unbounded_channel();
        tokio::spawn(async move {
            let mut stream = BufReader::new(stdout);
            while let Some(message) = read_message(&mut stream).await {
                if let Some(id) = message.get("id").and_then(Value::as_i64)
                    && message.get("method").is_none()
                {
                    let _ = reply_tx.send((id, message));
                } else if message.get("method").and_then(Value::as_str) == Some("language/status")
                    && let Some(kind) = message
                        .get("params")
                        .and_then(|p| p.get("type"))
                        .and_then(Value::as_str)
                {
                    let _ = status_tx.send(kind.to_string());
                }
            }
        });
        Ok(Self {
            stdin: Mutex::new(stdin),
            next_id: AtomicI64::new(0),
            replies: Mutex::new(replies),
            status: Mutex::new(status_rx),
        })
    }

    async fn send(&self, message: &Value) -> Result<()> {
        let body = serde_json::to_vec(message)?;
        let mut stdin = self.stdin.lock().await;
        stdin
            .write_all(format!("Content-Length: {}\r\n\r\n", body.len()).as_bytes())
            .await?;
        stdin.write_all(&body).await?;
        stdin.flush().await?;
        Ok(())
    }

    async fn notify(&self, method: &str, params: Value) -> Result<()> {
        self.send(&json!({"jsonrpc": "2.0", "method": method, "params": params}))
            .await
    }

    async fn request(&self, method: &str, params: Value, wait: Duration) -> Result<Value> {
        // This preparer issues one request at a time. The reader closes this
        // channel on protocol EOF, so an exited JVM cannot look like a slow one.
        let mut replies = self.replies.lock().await;
        let id = self.next_id.fetch_add(1, Ordering::SeqCst) + 1;
        self.send(&json!({"jsonrpc": "2.0", "id": id, "method": method, "params": params}))
            .await?;
        let reply = tokio::time::timeout(wait, async {
            while let Some((answered, reply)) = replies.recv().await {
                if answered == id { return Some(reply); }
            }
            None
        }).await.with_context(|| format!("the Java language server did not answer `{method}` in time"))?
            .with_context(|| format!("the Java language server connection closed before answering `{method}`"))?;
        if let Some(error) = reply.get("error") {
            bail!("the Java language server refused `{method}`: {error}");
        }
        Ok(reply.get("result").cloned().unwrap_or(Value::Null))
    }

    /// Wait for jdt.ls to say it has finished starting AND importing.
    ///
    /// `ServiceReady` is the one that matters: `Started` arrives before the
    /// project is imported, and a command sent then answers about a project
    /// that does not exist yet.
    async fn wait_ready(&self) -> Result<()> {
        let mut status = self.status.lock().await;
        let deadline = tokio::time::Instant::now() + READY_TIMEOUT;
        loop {
            let left = deadline.saturating_duration_since(tokio::time::Instant::now());
            if left.is_zero() {
                bail!(
                    "the Java language server never reported itself ready within {}s",
                    READY_TIMEOUT.as_secs()
                );
            }
            match tokio::time::timeout(left, status.recv()).await {
                Ok(Some(kind)) if kind == "ServiceReady" => return Ok(()),
                Ok(Some(_)) => continue,
                Ok(None) => bail!("the Java language server ended while starting"),
                Err(_) => continue,
            }
        }
    }
}

</storycode:copy>
<a id="f-2d734a88c587-read_message"></a>
### `read_message`

<storycode:copy id="f-2d734a88c587-read_message">
async fn read_message<R>(stream: &mut BufReader<R>) -> Option<Value>
where
    R: tokio::io::AsyncRead + Unpin,
{
    let mut length = None;
    loop {
        let mut line = String::new();
        if stream.read_line(&mut line).await.ok()? == 0 {
            return None;
        }
        if line == "\r\n" || line == "\n" {
            break;
        }
        if let Some(value) = line.to_ascii_lowercase().strip_prefix("content-length:") {
            length = value.trim().parse::<usize>().ok();
        }
    }
    let mut body = vec![0u8; length?];
    stream.read_exact(&mut body).await.ok()?;
    serde_json::from_slice(&body).ok()
}

</storycode:copy>
<a id="f-2d734a88c587-file_uri"></a>
### `file_uri`

Encode the path before sending it to JDT. A space, literal percent or hash in
the selected folder is part of the file's identity. Java receives an encoded
path and only the intended file can resolve to the main class.

<storycode:copy id="f-2d734a88c587-file_uri">
fn file_uri(path: &Path) -> String {
    use std::fmt::Write;

    let path = path.to_string_lossy();
    #[cfg(windows)]
    let path = path.replace('\\', "/");
    #[cfg(windows)]
    let remote = path.strip_prefix("//?/UNC/").or_else(|| {
        if path.starts_with("//?/") { None } else { path.strip_prefix("//") }
    });
    #[cfg(windows)]
    let path = path.strip_prefix("//?/").unwrap_or(&path);
    #[cfg(not(windows))]
    let remote: Option<&str> = None;
    let mut uri = String::from("file://");
    if remote.is_none() && !path.starts_with('/') {
        uri.push('/');
    }
    for byte in remote.unwrap_or(&path).bytes() {
        if byte.is_ascii_alphanumeric() || b"/:-._~".contains(&byte) {
            uri.push(char::from(byte));
        } else {
            write!(uri, "%{byte:02X}").expect("writing to a String cannot fail");
        }
    }
    uri
}

</storycode:copy>
<a id="f-2d734a88c587-prepare"></a>
### `prepare`

Start jdt.ls on `project_dir`, and ask it for a debug session for
`source`.
`cache_root` is the real project — where the installed server lives and
where jdt.ls's own workspace is kept, so that an import survives a
session and the second run is fast.

A suspended Kotlin test reaches Java Debug without the main class used for a
standalone Java launch. Give the adapter the Java project reported for the
exact test source set so evaluation can resolve that frame. Maven can report
only the Java test root even when the Kotlin plugin owns test compilation.
Use that root only when it is the Maven test directory beside the selected
Kotlin root. An absent or ambiguous import leaves the attach available for
breakpoints and locals.

<storycode:copy id="f-2d734a88c587-prepare">
/// Start jdt.ls on `project_dir`, and ask it for a debug session for
/// `source`.
///
/// `cache_root` is the real project — where the installed server lives and
/// where jdt.ls's own workspace is kept, so that an import survives a
/// session and the second run is fast.
pub async fn prepare(
    source: &Path,
    project_dir: &Path,
    cache_root: &Path,
    on_output: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<Prepared> {
    let (server, lsp) = start_host(source, project_dir, cache_root, None, on_output).await?;
    let main_class = main_class(&lsp, source).await?;
    let class_paths = class_paths(&lsp, source).await?;
    let port = adapter_port(&lsp).await?;
    on_output(BuildOutput::Exit(0));
    Ok(Prepared {
        port,
        launch: json!({
            "mainClass": main_class, "classPaths": class_paths,
            "cwd": project_dir.to_string_lossy(), "console": "internalConsole",
        }),
        server,
        _lsp: lsp,
    })
}

pub async fn prepare_attach(
    source: &Path,
    project_dir: &Path,
    cache_root: &Path,
    source_root: &Path,
    private_workspace: Option<&Path>,
    on_output: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<Prepared> {
    let (server, lsp) = start_host(source, project_dir, cache_root, private_workspace, on_output).await?;
    let mut launch = json!({ "hostName": "127.0.0.1", "sourcePaths": [source_root] });
    if source.extension().is_some_and(|extension| extension == "kt") {
        let projects = lsp.request(
            "workspace/executeCommand",
            json!({ "command": "java.project.listSourcePaths", "arguments": [] }),
            COMMAND_TIMEOUT,
        ).await;
        if let Ok(projects) = projects
            && let Some(project) = kotlin_test_project(source_root, &projects)
        {
            launch["projectName"] = json!(project);
        }
    }
    let port = adapter_port(&lsp).await?;
    Ok(Prepared {
        port,
        launch,
        server,
        _lsp: lsp,
    })
}

fn kotlin_test_project<'a>(source_root: &Path, projects: &'a Value) -> Option<&'a str> {
    let rows = projects["data"].as_array()?;
    let maven_test_root = source_root.with_file_name("java");
    let project_names = |root: &Path, maven_only: bool| {
        rows.iter().filter_map(|entry| {
            if Path::new(entry["path"].as_str()?) != root
                || (maven_only && entry["projectType"] != "Maven")
            {
                return None;
            }
            entry["projectName"].as_str().filter(|name| !name.is_empty())
        }).collect::<std::collections::BTreeSet<_>>()
    };
    let direct = project_names(source_root, false);
    let names = if direct.is_empty() { project_names(&maven_test_root, true) } else { direct };
    (names.len() == 1).then(|| names.into_iter().next()).flatten()
}

async fn start_host(
    source: &Path,
    project_dir: &Path,
    cache_root: &Path,
    private_workspace: Option<&Path>,
    on_output: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<(Child, Lsp)> {
    let found = installed(cache_root).with_context(|| {
        "Java needs the language server and the debug plugin, and one of them is missing.\n  \
         Next step: run `hick lsp install java` and `hick dap install java`. The debugger runs \
         as a plugin INSIDE the language server, so both are needed — this is the one language \
         here where that is true."
    })?;
    // Eclipse resolves its own installation files beside the launcher. Give
    // it the real installation even when the workspace reaches it via an alias.
    let launcher = found.launcher.canonicalize().context("Resolving the Java language server launcher")?;
    let configuration = found.configuration.canonicalize().context("Resolving the Java language server configuration")?;
    let bundle = found.bundle.canonicalize().context("Resolving the Java debugger bundle")?;

    // jdt.ls keeps its own workspace: compiled classes, indexes, and the
    // invisible project it makes for a directory with no build file. Kept
    // per project directory and OUTSIDE the scratch tree, so the second
    // debug session does not pay for the import again.
    // A constructed project has a unique runtime on each launch. Its
    // index belongs to that runtime and has nothing useful to reuse.
    let workspace = private_workspace.map(Path::to_owned).unwrap_or_else(|| {
        cache_root.join(".hick-cache/jdtls")
            .join(format!("ws-{:x}", seahash(&project_dir.to_string_lossy())))
    });
    std::fs::create_dir_all(&workspace)
        .with_context(|| format!("creating {}", workspace.display()))?;

    let argv = vec![
        "java".to_string(),
        "-Declipse.application=org.eclipse.jdt.ls.core.id1".into(),
        "-Dosgi.bundles.defaultStartLevel=4".into(),
        "-Declipse.product=org.eclipse.jdt.ls.core.product".into(),
        "-Dlog.level=ERROR".into(),
        "-Xmx1G".into(),
        "--add-modules=ALL-SYSTEM".into(),
        "--add-opens".into(),
        "java.base/java.util=ALL-UNNAMED".into(),
        "--add-opens".into(),
        "java.base/java.lang=ALL-UNNAMED".into(),
        "-jar".into(),
        launcher.to_string_lossy().into_owned(),
        "-configuration".into(),
        file_uri(&configuration),
        "-data".into(),
        workspace.to_string_lossy().into_owned(),
    ];
    on_output(BuildOutput::Cmd(format!(
        "java -jar {} (the Java language server, which hosts the debugger)",
        found
            .launcher
            .file_name()
            .unwrap_or_default()
            .to_string_lossy()
    )));

    let mut server = tokio::process::Command::new(&argv[0])
        .args(&argv[1..])
        .kill_on_drop(true)
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::null())
        .spawn()
        .context(
            "starting the Java language server. It needs a `java` on PATH — hick installs the \
             server, never a JDK.",
        )?;
    let lsp = Lsp::start(&mut server)?;

    on_output(BuildOutput::Note(
        "importing the project — the first time on a machine takes a while".into(),
    ));
    lsp.request(
        "initialize",
        json!({
            "processId": std::process::id(),
            "rootUri": file_uri(project_dir),
            "capabilities": { "workspace": { "executeCommand": { "dynamicRegistration": true } } },
            // The whole mechanism. Without this the server starts and knows
            // nothing about debugging: java-debug is a bundle it loads.
            "initializationOptions": {
                "bundles": [bundle.to_string_lossy()],
                "workspaceFolders": [file_uri(project_dir)],
                // The selected test runner compiles Kotlin. Eclipse's Java
                // autobuilder would copy .kt files into bin/test and report
                // those copies as the frames' sources.
                "settings": if source.extension().is_some_and(|extension| extension == "kt") {
                    json!({ "java": { "autobuild": { "enabled": false } } })
                } else {
                    json!({})
                },
            },
        }),
        READY_TIMEOUT,
    )
    .await?;
    lsp.notify("initialized", json!({})).await?;
    if source.extension().is_some_and(|extension| extension == "java") {
        lsp.notify(
            "textDocument/didOpen",
            json!({ "textDocument": {
                "uri": file_uri(source),
                "languageId": "java",
                "version": 1,
                "text": std::fs::read_to_string(source).unwrap_or_default(),
            }}),
        )
        .await?;
    }
    lsp.wait_ready().await?;
    on_output(BuildOutput::Note("project imported".into()));

    Ok((server, lsp))
}

async fn adapter_port(lsp: &Lsp) -> Result<u16> {
    lsp.request(
        "workspace/executeCommand",
        json!({ "command": "vscode.java.startDebugSession" }),
        COMMAND_TIMEOUT,
    ).await?
        .as_u64()
        .and_then(|port| u16::try_from(port).ok())
        .filter(|port| *port != 0)
        .context("the language server did not answer startDebugSession with a valid port")
}

</storycode:copy>
<a id="f-2d734a88c587-main_class"></a>
### `main_class`

The class holding `main`, asked of the server and falling back to the
file's own name.
`resolveMainClass` answers for the whole project, which is right when a
document generates one program and ambiguous when it generates two — so a
class matching this file's name wins over the project's first answer.

<storycode:copy id="f-2d734a88c587-main_class">
/// Read the project candidates and select a main class from the exact file.
/// Some inferred projects omit their main class when queried with a file URI.
/// Match the actual returned source path before the debugger is allowed to run.
async fn main_class(lsp: &Lsp, source: &Path) -> Result<String> {
    let uri = file_uri(source);
    let answered = lsp
        .request(
            "workspace/executeCommand",
            json!({ "command": "vscode.java.resolveMainClass", "arguments": [] }),
            COMMAND_TIMEOUT,
        )
        .await?;
    select_main_class(source, &uri, &answered)
}

fn select_main_class(source: &Path, uri: &str, candidates: &Value) -> Result<String> {
    let physical = source.canonicalize()?;
    let mut classes = candidates.as_array().into_iter().flatten().filter_map(|candidate| {
        let path = candidate.get("filePath")?.as_str()?;
        if path != uri && Path::new(path).canonicalize().ok().as_deref() != Some(physical.as_path()) {
            return None;
        }
        candidate.get("mainClass")?.as_str().filter(|class| !class.is_empty())
    }).collect::<Vec<_>>();
    classes.sort_unstable();
    classes.dedup();
    let stem = source.file_stem().and_then(|name| name.to_str());
    match classes.as_slice() {
        [] => bail!("No Java main method was reported for {}. Choose a Java source file with a main method.", source.display()),
        [only] => Ok((*only).to_owned()),
        many => many.iter().find(|class| class.rsplit('.').next() == stem).map(|class| (*class).to_owned())
            .context("The selected Java source has more than one main class. Choose a file with one main class."),
    }
}

</storycode:copy>
<a id="f-2d734a88c587-class_paths"></a>
### `class_paths`

The runtime classpath for the file's own project.

<storycode:copy id="f-2d734a88c587-class_paths">
/// The runtime classpath for the file's own project.
async fn class_paths(lsp: &Lsp, source: &Path) -> Result<Vec<String>> {
    let answered = lsp
        .request(
            "workspace/executeCommand",
            json!({
                "command": "java.project.getClasspaths",
                "arguments": [file_uri(source), "{\"scope\":\"runtime\"}"],
            }),
            COMMAND_TIMEOUT,
        )
        .await?;
    Ok(answered
        .get("classpaths")
        .and_then(Value::as_array)
        .map(|items| {
            items
                .iter()
                .filter_map(Value::as_str)
                .map(str::to_string)
                .collect()
        })
        .unwrap_or_default())
}

</storycode:copy>
<a id="f-2d734a88c587-seahash"></a>
### `seahash`

A stable short hash for a workspace directory name.

<storycode:copy id="f-2d734a88c587-seahash">
/// A stable short hash for a workspace directory name.
fn seahash(text: &str) -> u64 {
    // FNV-1a: a few lines, no dependency, and this only has to be stable and
    // collision-free enough to name a cache directory.
    let mut hash: u64 = 0xcbf29ce484222325;
    for byte in text.as_bytes() {
        hash ^= u64::from(*byte);
        hash = hash.wrapping_mul(0x100000001b3);
    }
    hash
}

</storycode:copy>
<a id="f-2d734a88c587-tests"></a>
### `tests`

When the Kotlin root is absent, accept one Maven project through the Java
test root in the same module. A different module or an ambiguous report
cannot choose the watch evaluation project.

<storycode:copy id="f-2d734a88c587-tests">
#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn kotlin_watch_uses_only_the_selected_maven_test_module() {
        let root = Path::new("/checkout/app/src/test/kotlin");
        let mut projects = json!({ "data": [
            { "path": "/checkout/peer/src/test/java", "projectType": "Maven", "projectName": "peer" },
            { "path": "/checkout/app/src/test/java", "projectType": "Gradle", "projectName": "other-build" },
        ] });
        assert_eq!(kotlin_test_project(root, &projects), None);
        projects["data"].as_array_mut().unwrap().push(json!({
            "path": "/checkout/app/src/test/java", "projectType": "Maven", "projectName": "app",
        }));
        assert_eq!(kotlin_test_project(root, &projects), Some("app"));
        projects["data"].as_array_mut().unwrap().push(json!({
            "path": "/checkout/app/src/test/java", "projectType": "Maven", "projectName": "duplicate",
        }));
        assert_eq!(kotlin_test_project(root, &projects), None);
    }

    #[test]
    fn a_workspace_name_is_stable_for_a_directory() {
        assert_eq!(seahash("/a/b"), seahash("/a/b"));
        assert_ne!(seahash("/a/b"), seahash("/a/c"));
    }

    #[test]
    fn java_launch_refuses_a_main_class_reported_for_another_file() {
        let root = tempfile::tempdir().unwrap();
        let wanted = root.path().join("Main.java");
        let other = root.path().join("Other.java");
        std::fs::write(&wanted, "").unwrap();
        std::fs::write(&other, "").unwrap();
        let uri = file_uri(&wanted);
        let unrelated = json!({"mainClass":"other.Main","filePath":other});
        assert!(select_main_class(&wanted, &uri, &json!([unrelated])).is_err());
        assert_eq!(select_main_class(&wanted, &uri, &json!([
            unrelated, {"mainClass":"owned.Main","filePath":uri}
        ])).unwrap(), "owned.Main");
    }

    #[test]
    fn java_argument_strings_keep_spaces_quotes_and_backslashes() {
        assert_eq!(quote_argument(r#"some\dir\"#, false), r#""some\\dir\\""#);
        assert_eq!(quote_argument(r#"some\dir\"#, true), r#""some\dir\\""#);
        assert_eq!(quote_argument(r#"a\"b"#, true), r#""a\\\"b""#);
        assert_eq!(quote_argument("", false), "\"\"");
    }

    #[test]
    fn java_source_uris_encode_the_literal_path() {
        assert_eq!(file_uri(Path::new("/owned # % λ/Main.java")),
            "file:///owned%20%23%20%25%20%CE%BB/Main.java");
    }

    #[cfg(unix)]
    #[tokio::test]
    async fn java_request_reports_provider_exit_before_its_timeout() {
        let mut server = tokio::process::Command::new("sh")
            .args(["-c", "IFS= read -r header; IFS= read -r separator; count=${header#*: }; count=${count%?}; dd bs=1 count=\"$count\" of=/dev/null 2>/dev/null"])
            .kill_on_drop(true)
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .spawn()
            .unwrap();
        let lsp = Lsp::start(&mut server).unwrap();
        let error = tokio::time::timeout(Duration::from_secs(3),
            lsp.request("initialize", json!({}), Duration::from_secs(30)))
            .await.expect("provider closure should resolve the request")
            .unwrap_err();
        assert!(error.to_string().contains("connection closed before answering `initialize`"));
        assert!(server.wait().await.unwrap().success());
    }
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/java_debug.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/java_debug.rs"><storycode:paste select="#f-2d734a88c587-READY_TIMEOUT"/><storycode:paste select="#f-2d734a88c587-COMMAND_TIMEOUT"/><storycode:paste select="#f-2d734a88c587-Prepared"/><storycode:paste select="#f-2d734a88c587-impl-Prepared"/><storycode:paste select="#f-2d734a88c587-Lsp"/><storycode:paste select="#f-2d734a88c587-impl-Lsp"/><storycode:paste select="#f-2d734a88c587-read_message"/><storycode:paste select="#f-2d734a88c587-file_uri"/><storycode:paste select="#f-2d734a88c587-prepare"/><storycode:paste select="#f-2d734a88c587-main_class"/><storycode:paste select="#f-2d734a88c587-class_paths"/><storycode:paste select="#f-2d734a88c587-seahash"/><storycode:paste select="#f-2d734a88c587-tests"/></storycode:file>

</storycode:doc>
