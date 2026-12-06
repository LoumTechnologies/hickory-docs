<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-dap/src/adapter.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-2b5d1652c2d2"></a>
## `crates/hick-dap/src/adapter.rs`

Related contracts: [A Debugger That Lives In A Language Server Is Asked For](../../../../guarantees/debugging/a-debugger-that-lives-in-a-language-server-is-asked-for/contract.md), [Use the adapter’s transport and the current measured language support](../../../../guarantees/debugging/an-adapter-that-listens-is-connected-to/contract.md), [An Adapter That Runs On A Second Connection Is Followed](../../../../guarantees/debugging/an-adapter-that-runs-on-a-second-connection-is-followed/contract.md).

<a id="f-2b5d1652c2d2-EVENT_BUFFER"></a>
### `EVENT_BUFFER`

A running debug adapter: one process, one request/response channel, and a
stream of events nobody asked for.
The shape mirrors `hick-lsp`'s child handle, with one structural
difference that matters. A language server answers questions; a debugger
*narrates*. `stopped`, `terminated`, `output` and `exited` arrive on their
own schedule, and the useful thing a caller does — "continue, then tell me
where we stop next" — is a request followed by an event, not a request
followed by a response. So events are broadcast to a subscriber rather
than returned, and every waiter reads the same stream.

<storycode:copy id="f-2b5d1652c2d2-EVENT_BUFFER">
//! A running debug adapter: one process, one request/response channel, and a
//! stream of events nobody asked for.
//!
//! The shape mirrors `hick-lsp`'s child handle, with one structural
//! difference that matters. A language server answers questions; a debugger
//! *narrates*. `stopped`, `terminated`, `output` and `exited` arrive on their
//! own schedule, and the useful thing a caller does — "continue, then tell me
//! where we stop next" — is a request followed by an event, not a request
//! followed by a response. So events are broadcast to a subscriber rather
//! than returned, and every waiter reads the same stream.

use std::collections::HashMap;
use std::process::Stdio;
use std::sync::Arc;
use std::sync::atomic::{AtomicI64, Ordering};

use anyhow::{Context, Result, bail};
use serde_json::{Value, json};
use tokio::io::{AsyncBufReadExt, AsyncRead, AsyncReadExt, AsyncWrite, AsyncWriteExt, BufReader};
use tokio::process::Child;
use tokio::sync::{Mutex, broadcast, oneshot};

use crate::protocol::{Event, Incoming, Response, ReverseRequest, content_length, frame};

/// How many events are buffered for a subscriber that is not reading yet.
///
/// A debugger's event traffic is bursty — a `continue` through a loop can
/// produce hundreds of `output` events before anyone asks — and a subscriber
/// that lags simply misses the oldest, which is the right failure for
/// terminal output and is why `stopped` is also tracked separately.
const EVENT_BUFFER: usize = 512;

</storycode:copy>
<a id="f-2b5d1652c2d2-CONNECT_TIMEOUT"></a>
### `CONNECT_TIMEOUT`

How long to keep trying to reach an adapter that listens on a socket.
Generous because the first connection can be behind a compile: `dlv dap`
answers at once, but a cold `node` start on a slow machine is seconds.

<storycode:copy id="f-2b5d1652c2d2-CONNECT_TIMEOUT">
/// How long to keep trying to reach an adapter that listens on a socket.
///
/// Generous because the first connection can be behind a compile: `dlv dap`
/// answers at once, but a cold `node` start on a slow machine is seconds.
const CONNECT_TIMEOUT: std::time::Duration = std::time::Duration::from_secs(30);

</storycode:copy>
<a id="f-2b5d1652c2d2-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-2b5d1652c2d2-use_declaration">
pub use hick_plugins::Transport;

</storycode:copy>
<a id="f-2b5d1652c2d2-use_declaration-2"></a>
### `use_declaration`

The `{port}` placeholder an adapter's arguments use.

<storycode:copy id="f-2b5d1652c2d2-use_declaration-2">
/// The `{port}` placeholder an adapter's arguments use.
pub use hick_plugins::PORT_PLACEHOLDER;

</storycode:copy>
<a id="f-2b5d1652c2d2-free_port"></a>
### `free_port`

A port nothing is listening on, released immediately so the adapter can
take it.
The gap between releasing and the adapter binding is a race, and it is the
same race every editor takes: DAP servers take a port number, not a
listening socket. Nothing here can close it, so it is named rather than
hidden.

<storycode:copy id="f-2b5d1652c2d2-free_port">
/// A port nothing is listening on, released immediately so the adapter can
/// take it.
///
/// The gap between releasing and the adapter binding is a race, and it is the
/// same race every editor takes: DAP servers take a port number, not a
/// listening socket. Nothing here can close it, so it is named rather than
/// hidden.
fn free_port() -> Result<u16> {
    let listener = std::net::TcpListener::bind("127.0.0.1:0")
        .context("finding a free port for the debug adapter")?;
    let port = listener.local_addr()?.port();
    drop(listener);
    Ok(port)
}

</storycode:copy>
<a id="f-2b5d1652c2d2-Adapter"></a>
### `Adapter`

<storycode:copy id="f-2b5d1652c2d2-Adapter">
pub struct Adapter {
    writer: Arc<Mutex<Box<dyn AsyncWrite + Send + Unpin>>>,
    next_seq: Arc<AtomicI64>,
    terminal: Arc<std::sync::Mutex<Option<TerminalRequest>>>,
    pending: Arc<Mutex<HashMap<i64, oneshot::Sender<Response>>>>,
    events: broadcast::Sender<Event>,
    /// The adapter process, when hick started one. Always `Some` today;
    /// `Option` because an adapter reached over a socket need not be ours to
    /// kill, and that is the shape the Java plugin will need.
    process: Arc<Mutex<Option<Child>>>,
    /// The port this adapter was reached on, when it was reached over TCP.
    ///
    /// Kept so a **sibling** connection can be opened to the same server,
    /// which is what a multi-session adapter requires: js-debug does not run
    /// the program on the connection that launched it, it asks the client to
    /// open another one.
    port: Option<u16>,
}

</storycode:copy>
<a id="f-2b5d1652c2d2-impl-Adapter"></a>
### `impl-Adapter`

Bind the PTY before initialization. Adapters can send a reverse request during configuration, while the session is waiting for its next DAP event. Answering in the reader keeps that request from waiting behind debugger commands.

<storycode:copy id="f-2b5d1652c2d2-impl-Adapter">
impl Adapter {
    /// Start `command` over the transport it speaks.
    pub async fn start(command: &[String], transport: Transport) -> Result<Self> {
        match transport {
            Transport::Stdio => Adapter::spawn(command).await,
            Transport::Tcp => Adapter::connect_tcp(command).await,
            Transport::Attached(port) => Adapter::attach(port).await,
            Transport::RubyProgram => bail!("Ruby Debug requires an owned program launch"),
        }
    }

    /// Private captures own their adapter process and discard non-protocol
    /// output instead of inheriting stdout/stderr into predictor-visible logs.
    pub async fn start_private(command: &[String], transport: Transport) -> Result<Self> {
        match transport {
            Transport::Stdio => Self::spawn_inner(command, true).await,
            Transport::Tcp => Self::connect_tcp_inner(command, true).await,
            Transport::Attached(_) => bail!("Private attached-adapter capture is unavailable"),
            Transport::RubyProgram => bail!("Ruby Debug requires an owned program launch"),
        }
    }

    /// Spawn `command` and talk to it over its own stdin and stdout.
    pub async fn spawn(command: &[String]) -> Result<Self> {
        Self::spawn_inner(command, false).await
    }
    async fn spawn_inner(command: &[String], private: bool) -> Result<Self> {
        let (program, args) = command
            .split_first()
            .context("a debug adapter command cannot be empty")?;

        let mut child = tokio::process::Command::new(program)
            .args(args)
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            // Inherited: an adapter's stderr is where it explains why it will
            // not start, and swallowing that is how "the debugger did
            // nothing" becomes unanswerable.
            .stderr(if private {
                Stdio::null()
            } else {
                Stdio::inherit()
            })
            .kill_on_drop(true)
            .spawn()
            .with_context(|| format!("spawning the debug adapter `{program}`"))?;

        let stdin = child.stdin.take().context("adapter stdin")?;
        let stdout = child.stdout.take().context("adapter stdout")?;
        Ok(Adapter::wire_inner(
            Box::new(stdin),
            stdout,
            Some(child),
            private,
        ))
    }

    /// Spawn a server that listens, then connect to it.
    ///
    /// `{port}` anywhere in the arguments is replaced with a free port. The
    /// process's stdout is left inherited along with its stderr: a listening
    /// adapter uses stdout for its own log lines ("Debug server listening
    /// at…"), and reading them as DAP frames would be wrong.
    pub async fn connect_tcp(command: &[String]) -> Result<Self> {
        Self::connect_tcp_inner(command, false).await
    }
    async fn connect_tcp_inner(command: &[String], private: bool) -> Result<Self> {
        let (program, args) = command
            .split_first()
            .context("a debug adapter command cannot be empty")?;
        let port = free_port()?;
        let args: Vec<String> = args
            .iter()
            .map(|arg| arg.replace(PORT_PLACEHOLDER, &port.to_string()))
            .collect();

        let child = tokio::process::Command::new(program)
            .args(&args)
            .stdin(Stdio::null())
            .stdout(if private {
                Stdio::null()
            } else {
                Stdio::inherit()
            })
            .stderr(if private {
                Stdio::null()
            } else {
                Stdio::inherit()
            })
            .kill_on_drop(true)
            .spawn()
            .with_context(|| format!("spawning the debug adapter `{program}`"))?;

        let deadline = std::time::Instant::now() + CONNECT_TIMEOUT;
        let stream = loop {
            match tokio::net::TcpStream::connect(("127.0.0.1", port)).await {
                Ok(stream) => break stream,
                Err(error) => {
                    if std::time::Instant::now() >= deadline {
                        return Err(anyhow::Error::new(error).context(format!(
                            "`{program}` never listened on port {port} within {}s. Its own \
                             output, above, is where it says why.",
                            CONNECT_TIMEOUT.as_secs()
                        )));
                    }
                    tokio::time::sleep(std::time::Duration::from_millis(50)).await;
                }
            }
        };
        // Nagle off: DAP is many small frames and a request that waits 40ms
        // for a coalescing buffer reads as a slow debugger.
        let _ = stream.set_nodelay(true);
        let (read, write) = stream.into_split();
        let mut adapter = Adapter::wire_inner(Box::new(write), read, Some(child), private);
        adapter.port = Some(port);
        Ok(adapter)
    }

    /// Connect to a server somebody else started, and own no process.
    ///
    /// Whoever obtained the port owns what is listening on it, and is
    /// responsible for ending it — `shutdown` here closes the conversation
    /// and kills nothing.
    pub async fn attach(port: u16) -> Result<Self> {
        let stream = tokio::net::TcpStream::connect(("127.0.0.1", port))
            .await
            .with_context(|| format!("connecting to the debug adapter on port {port}"))?;
        let _ = stream.set_nodelay(true);
        let (read, write) = stream.into_split();
        let mut adapter = Adapter::wire(Box::new(write), read, None);
        adapter.port = Some(port);
        Ok(adapter)
    }

    /// The owner has already connected to its private Unix-domain DAP server.
    #[cfg(unix)]
    pub fn attach_unix(stream: tokio::net::UnixStream) -> Self {
        let (read, write) = stream.into_split();
        Self::wire(Box::new(write), read, None)
    }

    /// A second connection to the same server, sharing its process.
    ///
    /// The process handle stays with the connection that spawned it: killing
    /// the server twice is not better than killing it once, and a sibling
    /// that outlived its parent would be talking to nothing.
    pub async fn sibling(&self) -> Result<Self> {
        let port = self
            .port
            .context("this adapter was not reached over a socket, so it has no sibling")?;
        let stream = tokio::net::TcpStream::connect(("127.0.0.1", port))
            .await
            .with_context(|| format!("opening a second connection to the adapter on {port}"))?;
        let _ = stream.set_nodelay(true);
        let (read, write) = stream.into_split();
        let mut adapter = Adapter::wire(Box::new(write), read, None);
        adapter.port = Some(port);
        Ok(adapter)
    }

    /// The half both transports share: one writer, one reader, one loop.
    fn wire<R>(writer: Box<dyn AsyncWrite + Send + Unpin>, reader: R, child: Option<Child>) -> Self
    where
        R: AsyncRead + Send + Unpin + 'static,
    {
        Self::wire_inner(writer, reader, child, false)
    }
    fn wire_inner<R>(
        writer: Box<dyn AsyncWrite + Send + Unpin>,
        reader: R,
        child: Option<Child>,
        private: bool,
    ) -> Self
    where
        R: AsyncRead + Send + Unpin + 'static,
    {
        let stdout = reader;
        let (events, _) = broadcast::channel(EVENT_BUFFER);
        let pending: Arc<Mutex<HashMap<i64, oneshot::Sender<Response>>>> =
            Arc::new(Mutex::new(HashMap::new()));

        let writer = Arc::new(Mutex::new(writer));
        let next_seq = Arc::new(AtomicI64::new(1));
        let terminal = Arc::new(std::sync::Mutex::new(None::<TerminalRequest>));
        let reader_writer = Arc::downgrade(&writer);
        let reader_seq = next_seq.clone();
        let reader_terminal = terminal.clone();
        let reader_pending = pending.clone();
        let reader_events = events.clone();
        tokio::spawn(async move {
            let mut stream = BufReader::new(stdout);
            loop {
                let Some(message) = read_message(&mut stream).await else {
                    break;
                };
                match serde_json::from_value::<Incoming>(message.clone()) {
                    Ok(Incoming::Response(response)) => {
                        if let Some(tx) = reader_pending.lock().await.remove(&response.request_seq)
                        {
                            let _ = tx.send(response);
                        }
                    }
                    Ok(Incoming::Event(event)) => {
                        // Ignored send error: nobody subscribed yet is normal
                        // and not a reason to stop reading.
                        let _ = reader_events.send(event);
                    }
                    Ok(Incoming::Request(request)) => {
                        if request.command == "runInTerminal" {
                            let target = reader_terminal.lock().unwrap().clone();
                            let result = match target {
                                Some(target) => tokio::task::spawn_blocking({
                                    let arguments = request.arguments.clone();
                                    move || target.run(arguments)
                                }).await.unwrap_or_else(|error| Err(error.into())),
                                None => Err(anyhow::anyhow!("This debug connection has no launch terminal")),
                            };
                            let mut reply = json!({
                                "seq": reader_seq.fetch_add(1, Ordering::SeqCst),
                                "type": "response", "command": request.command, "request_seq": request.seq,
                                "success": result.is_ok(),
                            });
                            match result {
                                Ok(pid) => reply["body"] = json!({"processId":pid}),
                                Err(error) => reply["message"] = json!(error.to_string()),
                            }
                            let Some(writer) = reader_writer.upgrade() else { break };
                            let mut writer = writer.lock().await;
                            if writer.write_all(&frame(&reply)).await.is_err() || writer.flush().await.is_err() {
                                break;
                            }
                            continue;
                        }
                        if !private {
                            tracing::debug!(command = %request.command, "adapter asked the client for something");
                        }
                        let _ = reader_events.send(reverse_as_event(&request));
                    }
                    Err(error) => {
                        if !private {
                            tracing::debug!(%error, "unparseable message from the adapter");
                        }
                    }
                }
            }
            // The adapter is gone. Anyone waiting on a response would
            // otherwise wait forever, so the map is dropped and their
            // receivers error.
            reader_pending.lock().await.clear();
        });

        Self {
            port: None,
            writer,
            next_seq,
            terminal,
            pending,
            events,
            process: Arc::new(Mutex::new(child)),
        }
    }

    pub fn bind_terminal(&self, terminal: &Arc<hick_term::Session>, cwd: &std::path::Path) {
        *self.terminal.lock().unwrap() = Some(TerminalRequest {
            terminal: Arc::downgrade(terminal), cwd: cwd.to_path_buf(),
        });
    }

    /// Subscribe to the event stream. Do this BEFORE the request that causes
    /// the event, or the event races the subscription.
    pub fn events(&self) -> broadcast::Receiver<Event> {
        self.events.subscribe()
    }

    /// Send a request and wait for its response.
    pub async fn request(&self, command: &str, arguments: Value) -> Result<Value> {
        let seq = self.next_seq.fetch_add(1, Ordering::SeqCst);
        let (tx, rx) = oneshot::channel();
        self.pending.lock().await.insert(seq, tx);

        let message = json!({
            "seq": seq,
            "type": "request",
            "command": command,
            "arguments": arguments,
        });
        self.send(&message).await?;

        let response = rx
            .await
            .with_context(|| format!("the adapter ended before answering `{command}`"))?;
        if !response.success {
            let detail = response.message.unwrap_or_else(|| "no reason given".into());
            bail!("the debug adapter refused `{command}`: {detail}");
        }
        Ok(response.body)
    }

    /// Answer a request the ADAPTER made of us.
    ///
    /// DAP is bidirectional, and an adapter that asks something and is never
    /// answered may simply stop. Until this existed every reverse request was
    /// turned into an event and dropped. js-debug waits for the response to
    /// `startDebugging` before the client starts its child session.
    pub async fn respond(&self, request_seq: i64, command: &str, body: Value) -> Result<()> {
        let seq = self.next_seq.fetch_add(1, Ordering::SeqCst);
        self.send(&json!({
            "seq": seq,
            "type": "response",
            "request_seq": request_seq,
            "success": true,
            "command": command,
            "body": body,
        }))
        .await
    }

    /// Send a request and do not wait. For `disconnect`, where waiting for a
    /// reply from a process that is exiting is a way to hang.
    pub async fn notify(&self, command: &str, arguments: Value) -> Result<()> {
        let seq = self.next_seq.fetch_add(1, Ordering::SeqCst);
        self.send(&json!({
            "seq": seq,
            "type": "request",
            "command": command,
            "arguments": arguments,
        }))
        .await
    }

    async fn send(&self, message: &Value) -> Result<()> {
        let mut stdin = self.writer.lock().await;
        stdin
            .write_all(&frame(message))
            .await
            .context("writing to the debug adapter")?;
        stdin
            .flush()
            .await
            .context("flushing to the debug adapter")?;
        Ok(())
    }

    /// End the adapter, politely then not.
    pub async fn shutdown(&self) {
        self.disconnect(true).await;
    }

    /// Detach leaves a process we did not launch alive. Only the adapter child
    /// owned by this connection may be reaped after the disconnect request.
    pub async fn disconnect(&self, terminate_debuggee: bool) {
        let _ = self
            .notify("disconnect", json!({ "terminateDebuggee": terminate_debuggee }))
            .await;
        // A short grace period, then the hammer: a debug adapter that will
        // not exit holds the debuggee, and the debuggee holds a workdir.
        let mut process = self.process.lock().await;
        let Some(process) = process.as_mut() else {
            return;
        };
        for _ in 0..20 {
            match process.try_wait() {
                Ok(Some(_)) => return,
                Ok(None) => tokio::time::sleep(std::time::Duration::from_millis(25)).await,
                Err(_) => break,
            }
        }
        let _ = process.kill().await;
    }
}

</storycode:copy>
<a id="f-2b5d1652c2d2-reverse_as_event"></a>
### `reverse_as_event`

The adapter reader answers `runInTerminal` on the same connection before
reading more events. The answer carries the original request sequence and the
spawned process ID. A connection without an owned launch terminal receives an
explicit failure. Other reverse requests remain available to session logic.

<storycode:copy id="f-2b5d1652c2d2-reverse_as_event">
/// A reverse request handled by the session, such as `startDebugging`.
fn reverse_as_event(request: &ReverseRequest) -> Event {
    Event {
        seq: request.seq,
        event: format!("hick/reverseRequest/{}", request.command),
        body: request.arguments.clone(),
    }
}

</storycode:copy>
<a id="f-2b5d1652c2d2-read_message"></a>
### `read_message`

Read one framed message, or `None` when the stream ends.

<storycode:copy id="f-2b5d1652c2d2-read_message">
/// The launch grants this connection a single PTY. An independently attached
/// adapter and a private capture cannot start commands through this grant.
#[derive(Clone)]
struct TerminalRequest {
    terminal: std::sync::Weak<hick_term::Session>,
    cwd: std::path::PathBuf,
}

impl TerminalRequest {
    fn run(&self, arguments: Value) -> Result<u32> {
        #[derive(serde::Deserialize)]
        #[serde(rename_all = "camelCase")]
        struct Arguments {
            args: Vec<String>,
            #[serde(default)]
            cwd: std::path::PathBuf,
            #[serde(default)]
            env: std::collections::BTreeMap<String, Option<String>>,
            #[serde(default)]
            args_can_be_interpreted_by_shell: bool,
        }
        let args: Arguments = serde_json::from_value(arguments)?;
        anyhow::ensure!(!args.args_can_be_interpreted_by_shell, "Debug terminal requires a direct argument vector");
        let terminal = self.terminal.upgrade().context("The debug launch terminal has ended")?;
        let cwd = if args.cwd.as_os_str().is_empty() { &self.cwd } else { &args.cwd };
        terminal.start_debug_command(&args.args, cwd, &args.env)
    }
}

/// Read one framed message, or `None` when the stream ends.
async fn read_message<R>(stream: &mut BufReader<R>) -> Option<Value>
where
    R: tokio::io::AsyncRead + Unpin,
{
    let mut header = String::new();
    loop {
        let mut line = String::new();
        if stream.read_line(&mut line).await.ok()? == 0 {
            return None;
        }
        if line == "\r\n" || line == "\n" {
            break;
        }
        header.push_str(&line);
    }
    let length = content_length(&header)?;
    let mut body = vec![0u8; length];
    stream.read_exact(&mut body).await.ok()?;
    serde_json::from_slice(&body).ok()
}

</storycode:copy>
<a id="f-2b5d1652c2d2-tests"></a>
### `tests`

The reverse-request witness leaves the connection unbound and sends a launch request anyway. The failure must name the request so the adapter can finish without ever invoking the supplied command.

<storycode:copy id="f-2b5d1652c2d2-tests">
#[cfg(test)]
mod tests {
    use super::*;

    #[tokio::test]
    async fn run_in_terminal_requires_an_owned_terminal() {
        let (client, mock) = tokio::io::duplex(4096);
        let (client_reader, client_writer) = tokio::io::split(client);
        let (mock_reader, mut mock_writer) = tokio::io::split(mock);
        let _adapter = Adapter::wire(Box::new(client_writer), client_reader, None);
        mock_writer.write_all(&frame(&json!({
            "type": "request", "seq": 41, "command": "runInTerminal",
            "arguments": {"args": ["no-command-may-start"], "cwd": "."},
        }))).await.unwrap();
        let mut reader = BufReader::new(mock_reader);
        let reply = tokio::time::timeout(std::time::Duration::from_secs(2), read_message(&mut reader))
            .await.unwrap().unwrap();
        assert_eq!(reply["request_seq"], 41);
        assert_eq!(reply["success"], false);
        assert_eq!(reply["message"], "This debug connection has no launch terminal");
    }

    #[tokio::test]
    async fn a_command_with_no_program_is_refused_before_spawning() {
        assert!(Adapter::spawn(&[]).await.is_err());
    }

    #[tokio::test]
    async fn an_adapter_that_is_not_installed_names_itself() {
        // The message a person sees when `hick dap install` has not been run.
        let error = match Adapter::spawn(&["definitely-not-an-adapter".into()]).await {
            Ok(_) => panic!("a nonexistent adapter appeared to start"),
            Err(error) => error.to_string(),
        };
        assert!(error.contains("definitely-not-an-adapter"), "{error}");
    }

    #[tokio::test]
    async fn a_response_from_a_dead_adapter_errors_rather_than_hanging() {
        // `true` exits immediately without speaking DAP. Waiting forever for
        // a reply is the failure mode this prevents: a debugger that appears
        // to be thinking when it is actually gone.
        let adapter = Adapter::spawn(&["true".into()]).await.expect("spawns");
        let result = tokio::time::timeout(
            std::time::Duration::from_secs(5),
            adapter.request("initialize", json!({})),
        )
        .await;
        assert!(result.is_ok(), "the request hung instead of failing");
        assert!(result.unwrap().is_err());
    }
}
</storycode:copy>

### Assemble `crates/hick-dap/src/adapter.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-dap/src/adapter.rs"><storycode:paste select="#f-2b5d1652c2d2-EVENT_BUFFER"/><storycode:paste select="#f-2b5d1652c2d2-CONNECT_TIMEOUT"/><storycode:paste select="#f-2b5d1652c2d2-use_declaration"/><storycode:paste select="#f-2b5d1652c2d2-use_declaration-2"/><storycode:paste select="#f-2b5d1652c2d2-free_port"/><storycode:paste select="#f-2b5d1652c2d2-Adapter"/><storycode:paste select="#f-2b5d1652c2d2-impl-Adapter"/><storycode:paste select="#f-2b5d1652c2d2-reverse_as_event"/><storycode:paste select="#f-2b5d1652c2d2-read_message"/><storycode:paste select="#f-2b5d1652c2d2-tests"/></storycode:file>

</storycode:doc>
