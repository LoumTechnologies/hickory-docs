<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Separate model snippets from trusted host operations

For: Authors using an agent to change documents while retaining review control.

A model snippet runs in Monty and can request `run_command` through the ordinary
host tool protocol. The Agent pane and `hick agent` each ask the user to
authorize the exact arguments and resolved directory. A user can decline,
allow one invocation, or allow repeats with the same arguments and directory.
The Agent pane keeps repeat grants for the conversation while the server runs.
The terminal keeps repeat grants for its invocation.
Document auto-accept does not authorize commands. The approved directory is
both the working directory and the persistent write scope, including for child
processes. A command can initialize Git in the actual folder.

## What must happen

Model snippets execute in Monty without workspace mounts or a CPython/shell fallback. The trusted Python orchestrator runs under supported Seatbelt or Bubblewrap confinement; unavailable confinement refuses hosted execution. Python owns its conversation graph, prompts, retries, budget and completion attempts. Hickory supplies bounded transport, reviewed document edits, host operations and retained receipts. Registered window tools can expose execution, debugger, setup and filesystem effects under local policy. Stop cancels inference/review and terminates the confined process group; it does not approve a proposal or guarantee termination of an independent job already launched by a completed UI operation.

Before launching, the host checks the reviewed directory identity and requires
a dedicated OS sandbox. It refuses to run when access is declined or when
confinement is unavailable. The command policy removes inherited environment
variables, disables network access, and denies writes outside the approved
folder except to private scratch space and the null device. In particular,
a symlink to a file outside the grant does not make it writable. The session
shows the command and its progress while it runs. Each output stream is
expandable and capped at 8 KiB. The conversation retains the canonical
directory, exit status and bounded output, or
the reason it was refused. Stop cancels a pending review or interrupts the
command and cleans up its descendants. Writes already made may persist.

## Limits of the evidence

Trusted runtime installations and host policies remain assumptions. This is not an adversarial same-user security boundary. Standalone development has a different confinement boundary.
An implementation turn in an open folder can request commands. In a planning
turn the host advertises observation tools and rejects mutations, even when a
snippet names a hidden tool directly. The plan remains ordinary session text.
Linux uses PID namespaces for descendant cleanup. macOS also looks for
descendants that left the process group using a sandbox marker. A process
scan is best effort when processes are being created or reaped concurrently.


Earlier wording and all later notes remain in [the preserved original](../../../support/files/docs/guarantees/agent/python-execution-has-two-boundaries.md.md). The paragraph ledger records their exact ranges and dispositions.

Requirement decision: Retain both confinement layers and explicitly incorporate the later host-capability grant. Remove the implication that every possible workspace effect goes through document-edit approval.

Implementation review: not verified. Executed checks and human judgment are recorded separately. Source and test changes stale earlier evidence.


## Implementation

<a id="output-321d49b7f97d"></a>
## `apps/agent/src/hickory_agent_worker/__main__.py`

Choose and deliver agent context while preserving the host protocol and the evidence behind a turn.

Related contracts: [Separate model snippets from trusted host operations](contract.md).

<a id="f-321d49b7f97d-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-321d49b7f97d-expression_statement">
"""Private confined worker entry point. Use hickory-agent-dev for development."""
</storycode:copy>
<a id="f-321d49b7f97d-main"></a>
### `main`

<storycode:copy id="f-321d49b7f97d-main">
from .hosted import main

</storycode:copy>
<a id="f-321d49b7f97d-if_statement"></a>
### `if_statement`

<storycode:copy id="f-321d49b7f97d-if_statement">
if __name__ == "__main__":
    main()
</storycode:copy>

### Assemble `apps/agent/src/hickory_agent_worker/__main__.py`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/agent/src/hickory_agent_worker/__main__.py"><storycode:paste select="#f-321d49b7f97d-expression_statement"/><storycode:paste select="#f-321d49b7f97d-main"/><storycode:paste select="#f-321d49b7f97d-if_statement"/></storycode:file>

<a id="output-0704f5067c4f"></a>
## `apps/agent/tests/cli_cancel.py`

Choose and deliver agent context while preserving the host protocol and the evidence behind a turn.

Related contracts: [Separate model snippets from trusted host operations](contract.md).

<a id="f-0704f5067c4f-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-0704f5067c4f-expression_statement">
"""Guarantee: docs/guarantees/agent/python-execution-has-two-boundaries.md.
Drive the real CLI's terminal review with a local provider fixture; cancel, never approve.
"""
</storycode:copy>
<a id="f-0704f5067c4f-http-server"></a>
### `http.server`

<storycode:copy id="f-0704f5067c4f-http-server">
import http.server
</storycode:copy>
<a id="f-0704f5067c4f-json"></a>
### `json`

<storycode:copy id="f-0704f5067c4f-json">
import json
</storycode:copy>
<a id="f-0704f5067c4f-os"></a>
### `os`

<storycode:copy id="f-0704f5067c4f-os">
import os
</storycode:copy>
<a id="f-0704f5067c4f-pty"></a>
### `pty`

<storycode:copy id="f-0704f5067c4f-pty">
import pty
</storycode:copy>
<a id="f-0704f5067c4f-select"></a>
### `select`

<storycode:copy id="f-0704f5067c4f-select">
import select
</storycode:copy>
<a id="f-0704f5067c4f-signal"></a>
### `signal`

<storycode:copy id="f-0704f5067c4f-signal">
import signal
</storycode:copy>
<a id="f-0704f5067c4f-subprocess"></a>
### `subprocess`

<storycode:copy id="f-0704f5067c4f-subprocess">
import subprocess
</storycode:copy>
<a id="f-0704f5067c4f-sys"></a>
### `sys`

<storycode:copy id="f-0704f5067c4f-sys">
import sys
</storycode:copy>
<a id="f-0704f5067c4f-tempfile"></a>
### `tempfile`

<storycode:copy id="f-0704f5067c4f-tempfile">
import tempfile
</storycode:copy>
<a id="f-0704f5067c4f-threading"></a>
### `threading`

<storycode:copy id="f-0704f5067c4f-threading">
import threading
</storycode:copy>
<a id="f-0704f5067c4f-time"></a>
### `time`

<storycode:copy id="f-0704f5067c4f-time">
import time
</storycode:copy>
<a id="f-0704f5067c4f-Path"></a>
### `Path`

<storycode:copy id="f-0704f5067c4f-Path">
from pathlib import Path


</storycode:copy>
<a id="f-0704f5067c4f-Provider"></a>
### `Provider`

<storycode:copy id="f-0704f5067c4f-Provider">
class Provider(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        assert self.headers['Authorization'] == 'Bearer fixture-not-a-real-key'
        self.rfile.read(int(self.headers['Content-Length']))
        body = ('data: ' + json.dumps({
            'choices': [{'delta': {'content': json.dumps({'python':
                "tool('create_doc', {'path':'proposal.md', 'input':'Cancelled proposal'})"
            })}}],
            'usage': {'prompt_tokens': 1, 'completion_tokens': 1},
        }) + '\n\ndata: [DONE]\n\n').encode()
        self.send_response(200)
        self.send_header('Content-Type', 'text/event-stream')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


</storycode:copy>
<a id="f-0704f5067c4f-main"></a>
### `main`

<storycode:copy id="f-0704f5067c4f-main">
def main(binary, python):
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Provider)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    master, slave = pty.openpty()
    process = None
    try:
        with tempfile.TemporaryDirectory() as root:
            env = dict(os.environ, OPENAI_API_KEY='fixture-not-a-real-key',
                       OPENAI_BASE_URL=f'http://127.0.0.1:{server.server_port}/',
                       HICKORY_KEY_STORE=str(Path(root) / 'absent-keys.json'))
            process = subprocess.Popen(
                [binary, '--python', python, '--dir', root, '--provider', 'openai',
                 '--max-turns', '2', 'Propose a new note'],
                stdin=slave, stdout=slave, stderr=slave, env=env,
                start_new_session=True,
            )
            os.close(slave)
            output = b''
            deadline = time.monotonic() + 30
            while b"Type 'approve'" not in output:
                assert time.monotonic() < deadline, 'CLI never reached terminal approval'
                ready, _, _ = select.select([master], [], [], 0.2)
                if ready:
                    output += os.read(master, 65536)
                assert len(output) < 1_048_576, 'Unexpected CLI output growth'
            process.send_signal(signal.SIGINT)
            assert process.wait(timeout=5) != 0, 'Cancellation was reported successful'
            assert not Path(root, 'proposal.md').exists(), 'Cancelled edit was applied'
            records = list(Path(root, 'sessions').glob('*.md'))
            assert records and 'Python agent cancelled' in records[0].read_text()
            print('CLI cancels promptly while waiting for terminal approval; no write occurred')
    finally:
        if process is not None and process.poll() is None:
            process.kill()
            process.wait(timeout=5)
        os.close(master)
        server.shutdown()
        server.server_close()


</storycode:copy>
<a id="f-0704f5067c4f-if_statement"></a>
### `if_statement`

<storycode:copy id="f-0704f5067c4f-if_statement">
if __name__ == '__main__':
    main(*sys.argv[1:])
</storycode:copy>

### Assemble `apps/agent/tests/cli_cancel.py`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/agent/tests/cli_cancel.py"><storycode:paste select="#f-0704f5067c4f-expression_statement"/><storycode:paste select="#f-0704f5067c4f-http-server"/><storycode:paste select="#f-0704f5067c4f-json"/><storycode:paste select="#f-0704f5067c4f-os"/><storycode:paste select="#f-0704f5067c4f-pty"/><storycode:paste select="#f-0704f5067c4f-select"/><storycode:paste select="#f-0704f5067c4f-signal"/><storycode:paste select="#f-0704f5067c4f-subprocess"/><storycode:paste select="#f-0704f5067c4f-sys"/><storycode:paste select="#f-0704f5067c4f-tempfile"/><storycode:paste select="#f-0704f5067c4f-threading"/><storycode:paste select="#f-0704f5067c4f-time"/><storycode:paste select="#f-0704f5067c4f-Path"/><storycode:paste select="#f-0704f5067c4f-Provider"/><storycode:paste select="#f-0704f5067c4f-main"/><storycode:paste select="#f-0704f5067c4f-if_statement"/></storycode:file>

<a id="output-8403c94b656f"></a>
## `apps/web/src/components/AcpControls.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [ACP Agents Work In The Agent Pane And Leave A Hickory Record](../acp-agents-are-first-class/contract.md), [Separate model snippets from trusted host operations](contract.md).

<a id="f-8403c94b656f-defaults"></a>
### `defaults`

<storycode:copy id="f-8403c94b656f-defaults">
import { useCallback, useEffect, useId, useRef, useState } from "react";
import { useUiCommands, useUiRevision, UiActionsVisibility } from "../lib/uiActionBridge";
import type { UiCommand, UiOutcome } from "../lib/uiActions";
import { DiffView } from "./DiffView";
import { unifiedDiff } from "../lib/diff";
import { acpApi, type AcpState, type AcpUpdate, type AgentCommand, type ConfigOption, type AcpPermission } from "../api/acp";

const defaults: AgentCommand[] = [
  { id: "codex", name: "Codex", command: "codex-acp", args: [] },
  { id: "claude", name: "Claude Agent", command: "claude-agent-acp", args: [] },
];

</storycode:copy>
<a id="f-8403c94b656f-useAcp"></a>
### `useAcp`

<storycode:copy id="f-8403c94b656f-useAcp">
export function useAcp(doc: string, backend: string, session: string | undefined, running: string | null, hydrated = true) {
  const [agents, setAgents] = useState(defaults);
  const [state, setState] = useState<AcpState | null>(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [detecting, setDetecting] = useState(false);
  const [catalogueError, setCatalogueError] = useState<string | null>(null);
  const version = useRef(0);
  const refreshAgents = useCallback(async () => {
    setDetecting(true); setCatalogueError(null);
    try { setAgents((await acpApi.catalogue()).agents); }
    catch { setCatalogueError("Could not check installed agents. Try Refresh agents again."); }
    finally { setDetecting(false); }
  }, []);
  useEffect(() => {
    void refreshAgents();
    const focus = () => { void refreshAgents(); };
    window.addEventListener("focus", focus);
    return () => window.removeEventListener("focus", focus);
  }, [refreshAgents]);
  const connect = useCallback(async (): Promise<Operation> => {
    const stamp = ++version.current;
    setBusy(true); setError(null); setState(null);
    try { const next = await (backend === "python" ? acpApi.state(doc, backend, session ?? "") : acpApi.connect(doc, backend, session)); if (stamp === version.current) setState(next); return { state: next, superseded: stamp !== version.current }; }
    catch (e) { const error = e instanceof Error ? e.message : String(e); if (stamp === version.current) setError(error); return { error, superseded: stamp !== version.current }; }
    finally { if (stamp === version.current) setBusy(false); }
  }, [doc, backend, session]);
  const pythonAvailable = backend === "python" && agents.find(agent => agent.id === "python")?.available;
  useEffect(() => {
    if (hydrated && !running) void connect();
    // A running turn owns its connection; do not reconnect on optimistic UI updates.
  }, [connect, backend, hydrated, pythonAvailable]);
  useEffect(() => {
    if (!running && !state?.ready) return;
    const stamp = version.current;
    let live = true;
    const poll = () => { void Promise.resolve(acpApi.state(doc, backend)).then(s => { if (s && live && stamp === version.current) setState(s); }, () => undefined); };
    poll(); const timer = setInterval(poll, running ? 500 : 1500);
    return () => { live = false; clearInterval(timer); };
  }, [running, backend, doc, state?.ready]);
  const act = async (operation: () => Promise<AcpState>): Promise<Operation> => {
    const stamp = ++version.current;
    setBusy(true); setError(null);
    try { const next = await operation(); if (stamp === version.current) setState(next); return { state: next, superseded: stamp !== version.current }; }
    catch (e) { const error = e instanceof Error ? e.message : String(e); if (stamp === version.current) setError(error); return { error, superseded: stamp !== version.current }; }
    finally { if (stamp === version.current) setBusy(false); }
  };
  const install = async (): Promise<Operation> => {
    const stamp = ++version.current;
    setBusy(true); setError(null);
    try {
      setAgents((await acpApi.install(backend)).agents);
      if (stamp === version.current) return await connect();
      return { superseded: true };
    }
    catch (e) { const error = e instanceof Error ? e.message : String(e); if (stamp === version.current) setError(error); return { error, superseded: stamp !== version.current }; }
    finally { if (stamp === version.current) setBusy(false); }
  };
  return { agents, state, busy, error, connect, install, act, setState, setError, refreshAgents, detecting, catalogueError };
}

</storycode:copy>
<a id="f-8403c94b656f-Controls"></a>
### `Controls`

<storycode:copy id="f-8403c94b656f-Controls">
type Controls = ReturnType<typeof useAcp>;
</storycode:copy>
<a id="f-8403c94b656f-Operation"></a>
### `Operation`

<storycode:copy id="f-8403c94b656f-Operation">
type Operation = { state?: AcpState; error?: string; superseded?: boolean };
</storycode:copy>
<a id="f-8403c94b656f-operationOutcome"></a>
### `operationOutcome`

<storycode:copy id="f-8403c94b656f-operationOutcome">
function operationOutcome(result: Operation): UiOutcome {
  if (result.error) return { status: "unavailable", reason: result.error };
  if (result.superseded) return { status: "unavailable", reason: "The selected connection changed during this host operation; inspect the originating adapter before retrying because it may have completed" };
  return { status: "completed", value: { backend: result.state?.backend ?? null, ready: result.state?.ready ?? false, error: result.state?.error ?? null, session: result.state?.session ?? null, scope: "Returned host state; no provider turn or tool completion certified" } };
}
</storycode:copy>
<a id="f-8403c94b656f-AcpControls"></a>
### `AcpControls`

<storycode:copy id="f-8403c94b656f-AcpControls">
export function AcpControls({ doc, backend, running, control, settingsOpen = true, settingsOnly = false, showTools = true }: { doc: string; backend: string; running: boolean; control: Controls; settingsOpen?: boolean; settingsOnly?: boolean; showTools?: boolean }) {
  const { state, busy, error, agents } = control;
  const parent = `adapter-connection:${useId()}`;
  const [commandsOpen, setCommandsOpen] = useState(false);
  const revision = useUiRevision(() => [doc, backend, running, state, busy, error, agents, settingsOpen, settingsOnly, showTools, commandsOpen]);
  const availableAgent = agents.find(a => a.id === backend);
  const commands: { key: string; command: UiCommand }[] = [];
  const add = (key: string, label: string, parameters: UiCommand["parameters"], enabled: boolean, execute: UiCommand["execute"]) => commands.push({ key: `${parent}:${key}`, command: { label, parent, subject: parent, parameters, prerequisites: [], read: () => ({ revision: revision(), enabled }), execute } });
  add("read", "Read adapter connection bytes", { offset: { type: "number", minimum: 0, maximum: 1000000000, integer: true }, limit: { type: "number", minimum: 1, maximum: 8192, integer: true } }, true, async args => {
    const bytes = new TextEncoder().encode(JSON.stringify({ doc, backend, running, busy, error, ready: state?.ready ?? false, adapter_error: state?.error ?? null, settings: settingsOpen ? { agent: availableAgent ?? null, modes: state?.modes ?? null, config: state?.configOptions ?? [], auth_methods: state?.authMethods ?? [], commands: commandsOpen ? state?.commands ?? [] : "Expand Agent commands first" } : null, permission_count: !settingsOnly ? state?.permissions?.length ?? 0 : null, tool_count: !settingsOnly && showTools && running ? state?.tools?.length ?? 0 : null }));
    const offset = args.offset as number, end = Math.min(offset + (args.limit as number), bytes.length);
    if (offset > bytes.length) return { status: "unavailable", reason: "Offset outside connection state" };
    return { status: "completed", value: { bytes: Array.from(bytes.slice(offset, end)), encoding: "JSON UTF-8", offset, total_bytes: bytes.length, next_offset: end < bytes.length ? end : null } };
  });
  if (settingsOpen) {
    if (state?.edits?.mode === "auto-accept") add("review-policy", "Require document edit approval again", {}, !busy && !running, async () => operationOutcome(await control.act(() => acpApi.edits(doc, { mode: "review" }, backend))));
    if (backend === "python" ? !state?.ready : !running) add("connect", backend === "python" ? "Check conversation Python runtime" : "Reconnect conversation adapter", {}, !busy, async () => operationOutcome(await control.connect()));
    if (backend !== "python") {
      if (!state?.ready && availableAgent?.installable && !availableAgent.available) add("install", `Install conversation adapter: ${availableAgent.name.slice(0, 256)}`, {}, !busy, async () => operationOutcome(await control.install()));
      if (!state?.ready) for (const method of state?.authMethods?.filter(m => !m.type || m.type === "agent") ?? []) add(`auth:${method.id}`, `Authenticate conversation adapter: ${method.name.slice(0, 256)}`, {}, !busy, async (_args, actor) => {
        if (actor.kind === "agent") return { status: "requires_input", request: `adapter-auth:${doc}:${backend}:${method.id}`, reason: "A human completes the adapter's sign-in and consent; read actual readiness afterward" };
        return operationOutcome(await control.act(() => acpApi.authenticate(doc, method.id)));
      });
      if (!state?.configOptions?.length && state?.modes) add("mode", "Set adapter session mode", { mode: { type: "string", maxLength: 4096, choices: state.modes.availableModes.map(m => m.id) } }, !busy && !running, async (args, actor) => {
        if (actor.kind === "agent") return { status: "requires_input", request: `adapter-mode:${doc}:${backend}`, reason: "A human chooses the adapter execution mode; inspect its actual returned state" };
        return operationOutcome(await control.act(() => acpApi.configure(doc, "__mode", args.mode as string)));
      });
      if (state?.commands?.length) add("commands", "Set adapter commands visibility", { open: { type: "boolean" } }, true, async args => { setCommandsOpen(args.open as boolean); return { status: "completed", value: args.open }; });
    }
  }
  const invoke = useUiCommands(commands);
  const click = (key: string, args: Parameters<typeof invoke>[1] = {}) => { void invoke(`${parent}:${key}`, args).catch(reason => control.setError(String(reason))); };
  const reviewPolicy = settingsOpen && state?.edits?.mode === "auto-accept" && <button className="btn-link" disabled={busy || running} title={busy ? "An operation is already in progress." : running ? "Wait for the current operation to finish." : undefined} onClick={() => click("review-policy")}>Require document edit approval again</button>;
  if (backend === "python") return <div className="acp-controls" aria-label="Python agent controls">
    {reviewPolicy}
    {(error || state?.error) && <p role="alert" className="chat-note error">{error || state?.error}</p>}
    {settingsOpen && !state?.ready && <p>Set the Python runtime in <a href="#/settings">Settings → Agents</a>, then <button className="btn-link" disabled={busy} title={busy ? "An operation is already in progress." : undefined} onClick={() => click("connect")}>Check runtime</button>.</p>}
  </div>;
  const agent = agents.find(a => a.id === backend);
  return <div className="acp-controls" aria-label="Agent controls">
    {settingsOpen && <div className="acp-settings">
      {reviewPolicy}
      {!state?.configOptions?.length && state?.modes && <label>Mode<select aria-label="Mode" value={state.modes.currentModeId} disabled={busy || running} title={busy ? "An operation is already in progress." : running ? "Wait for the current operation to finish." : undefined}
        onChange={e => click("mode", { mode: e.target.value })}>
        {state.modes.availableModes.map(mode => <option key={mode.id} value={mode.id}>{mode.name}</option>)}
      </select></label>}
      {state?.configOptions?.map(option => <ConfigControl key={option.id} scope={`${doc}:${backend}:${state.session ?? "new"}`} option={option} disabled={busy || running}
        onChange={value => control.act(() => acpApi.configure(doc, option.id, value))} />)}
      {!state?.ready && !busy && agent?.installable && !agent.available &&
        <button className="btn" onClick={() => click("install")}>Install {agent.name} adapter</button>}
      {!state?.ready && !busy && state?.authMethods?.filter(m => !m.type || m.type === "agent").map(m =>
        <button className="btn" key={m.id} data-tip={m.description} onClick={() => click(`auth:${m.id}`)}>{m.name}</button>)}
      {!running && <button className="btn-link" disabled={busy} title={busy ? "An operation is already in progress." : undefined} onClick={() => click("connect")}>{busy ? "Connecting…" : "Reconnect"}</button>}
    </div>}
    {!settingsOnly && busy && <p className="muted" role="status">Connecting to {agent?.name ?? backend}… Sign-in may open in your browser.</p>}
    {!settingsOnly && (error || state?.error) && <p role="alert" className="chat-note error">{error || state?.error}</p>}
    {settingsOpen && !busy && agent?.available === false && <p className="muted">{agent.cli_available ? `${agent.name} CLI was found, but its ACP adapter is still needed. ` : ""}{agent.installable ? "Install the adapter above to connect." : "Install Node.js and npm to install a known adapter, or set its executable in Settings → Agents."}</p>}
    {settingsOpen && !busy && !state?.ready && <p className="muted">Use your agent’s own account or API key. Agent commands follow that agent’s permissions and sandbox.</p>}
    {settingsOpen && state?.commands?.length ? <details className="acp-commands" open={commandsOpen} onToggle={event => setCommandsOpen(event.currentTarget.open)}><summary>Agent commands</summary>
      {state.commands.map(c => <p key={c.name}><code>/{c.name}</code> — {c.description}</p>)}</details> : null}
    {!settingsOnly && state?.permissions?.map(permission => <PermissionControl key={permission.id} doc={doc} backend={backend} permission={permission} control={control} />)}
    {!settingsOnly && showTools && running && state?.tools?.map(tool => <AdapterTool key={tool.toolCallId} tool={tool} />)}
  </div>;
}

</storycode:copy>
<a id="f-8403c94b656f-PermissionControl"></a>
### `PermissionControl`

<storycode:copy id="f-8403c94b656f-PermissionControl">
function PermissionControl({ doc, backend, permission, control }: { doc: string; backend: string; permission: AcpPermission; control: Controls }) {
  const parent = `adapter-permission:${useId()}`;
  const [answering, setAnswering] = useState(false);
  const pending = useRef(false);
  const revision = useUiRevision(() => [doc, backend, permission, answering]);
  const invoke = useUiCommands([{ key: parent, command: {
    label: "Answer adapter permission", parent, subject: parent,
    parameters: { option: { type: "string", maxLength: 4096, choices: permission.options.map(o => o.optionId) } }, prerequisites: ["The human chooses an actual current adapter permission option"],
    read: () => ({ revision: revision(), enabled: !answering }),
    execute: async (args, actor): Promise<UiOutcome> => {
      if (actor.kind === "agent") return { status: "requires_input", request: `adapter-permission:${doc}:${backend}:${permission.id}`, reason: "The human must choose this adapter permission; inspect current request/status after that decision" };
      if (pending.current) return { status: "unavailable", reason: "Permission answer already in flight" };
      pending.current = true; setAnswering(true);
      try {
        const actual = await acpApi.permission(doc, permission.id, args.option as string);
        if (!actual.answered) { const reason = "The host did not accept this permission answer; refresh actual adapter state"; control.setError(reason); return { status: "unavailable", reason }; }
        control.setState(s => s ? { ...s, permissions: s.permissions?.filter(p => p.id !== permission.id) } : s);
        return { status: "completed", value: { request: permission.id, option: args.option, answered: actual.answered, tool_completion: "not established" } };
      } catch (e) { const reason = e instanceof Error ? e.message : String(e); control.setError(reason); return { status: "unavailable", reason }; }
      finally { pending.current = false; setAnswering(false); }
    },
  } }, { key: `${parent}:read`, command: {
    label: "Read adapter permission bytes", parent, subject: parent,
    parameters: { offset: { type: "number", minimum: 0, maximum: 1000000000, integer: true }, limit: { type: "number", minimum: 1, maximum: 8192, integer: true } }, prerequisites: [], read: () => ({ revision: revision(), enabled: true }),
    execute: async args => {
      const bytes = new TextEncoder().encode(JSON.stringify({ doc, backend, permission, answering }));
      const offset = args.offset as number, end = Math.min(offset + (args.limit as number), bytes.length);
      if (offset > bytes.length) return { status: "unavailable", reason: "Offset outside permission request" };
      return { status: "completed", value: { bytes: Array.from(bytes.slice(offset, end)), encoding: "JSON UTF-8", offset, total_bytes: bytes.length, next_offset: end < bytes.length ? end : null } };
    },
  } }]);
  return <section className="acp-permission" role="group" aria-label="Agent permission">
    <strong>{permission.toolCall.title ?? "The agent needs your permission"}</strong>
    <ToolDetails tool={permission.toolCall} />
    <div className="acp-settings">{permission.options.map(option => <button className="btn" key={option.optionId} disabled={answering} title={answering ? "A permission answer is being sent." : undefined} onClick={() => void invoke(parent, { option: option.optionId }).catch(reason => control.setError(String(reason)))}>{option.name}</button>)}</div>
  </section>;
}

</storycode:copy>
<a id="f-8403c94b656f-AdapterTool"></a>
### `AdapterTool`

<storycode:copy id="f-8403c94b656f-AdapterTool">
function AdapterTool({ tool }: { tool: AcpUpdate }) {
  const [open, setOpen] = useState(tool.status === "pending");
  const subject = `adapter-tool:${useId()}`;
  const revision = useUiRevision(() => [tool.toolCallId, tool.status, open]);
  useUiCommands([{ key: subject, command: { label: `Set adapter tool details visibility: ${(tool.title ?? tool.kind ?? "Agent tool").slice(0, 256)}`, parent: subject, subject, parameters: { open: { type: "boolean" } }, prerequisites: [], read: () => ({ revision: revision(), enabled: true, value: { open, status: tool.status ?? null } }), execute: async args => { setOpen(args.open as boolean); return { status: "completed", value: args.open }; } } }]);
  return <details className="acp-tool" open={open} onToggle={event => setOpen(event.currentTarget.open)}><summary>{tool.title ?? tool.kind ?? "Agent tool"} <span className="muted">{tool.status}</span></summary><UiActionsVisibility visible={open}><ToolDetails tool={tool} /></UiActionsVisibility></details>;
}

</storycode:copy>
<a id="f-8403c94b656f-ConfigControl"></a>
### `ConfigControl`

<storycode:copy id="f-8403c94b656f-ConfigControl">
function ConfigControl({ scope, option, disabled, onChange }: { scope: string; option: ConfigOption; disabled: boolean; onChange: (value: string | boolean) => Promise<Operation> }) {
  const subject = `adapter-config:${useId()}`;
  const revision = useUiRevision(() => [scope, option, disabled]);
  const values = option.options?.flatMap(o => "value" in o ? [o.value] : o.options.map(v => v.value)) ?? [];
  useUiCommands([{ key: subject, command: {
    label: `Set adapter configuration: ${option.name.slice(0, 256)}`, parent: subject, subject,
    parameters: { value: option.type === "boolean" ? { type: "boolean" } : { type: "string", maxLength: 16384, choices: values } }, prerequisites: [],
    read: () => ({ revision: revision(), enabled: !disabled, value: option.currentValue }),
    execute: async (args, actor) => {
      if (actor.kind === "agent" && /permission|sandbox|approval|(?:^|_)mode(?:$|_)/i.test(`${option.category ?? ""}_${option.id}`)) return { status: "requires_input", request: `adapter-config:${scope}:${option.id}`, reason: "A human must choose adapter permission/execution policy; observe the actual configuration afterward" };
      return operationOutcome(await onChange(args.value as string | boolean));
    },
  } }]);
  if (option.type === "boolean") return <label data-tip={option.description}><input type="checkbox" checked={option.currentValue === true} disabled={disabled} title={disabled ? "Agent configuration is locked during a turn." : undefined} onChange={e => void onChange(e.target.checked)} />{option.name}</label>;
  return <label data-tip={option.description}>{option.name}<select aria-label={option.name} value={String(option.currentValue)} disabled={disabled} title={disabled ? "Agent configuration is locked during a turn." : undefined} onChange={e => void onChange(e.target.value)}>
    {option.options?.map(o => "value" in o ? <option key={o.value} value={o.value}>{o.name}</option> : <optgroup key={o.group} label={o.name}>{o.options.map(v => <option key={v.value} value={v.value}>{v.name}</option>)}</optgroup>)}
  </select></label>;
}

</storycode:copy>
<a id="f-8403c94b656f-ToolDetails"></a>
### `ToolDetails`

<storycode:copy id="f-8403c94b656f-ToolDetails">
export function ToolDetails({ tool }: { tool: AcpUpdate }) {
  const subject = `adapter-tool-reading:${useId()}`;
  const revision = useUiRevision(() => tool);
  useUiCommands([{ key: subject, command: {
    label: "Read adapter tool details bytes", parent: subject, subject,
    parameters: { offset: { type: "number", minimum: 0, maximum: 1000000000, integer: true }, limit: { type: "number", minimum: 1, maximum: 8192, integer: true } }, prerequisites: [], read: () => ({ revision: revision(), enabled: true }),
    execute: async args => {
      const bytes = new TextEncoder().encode(JSON.stringify(tool));
      const offset = args.offset as number, end = Math.min(offset + (args.limit as number), bytes.length);
      if (offset > bytes.length) return { status: "unavailable", reason: "Offset outside current tool details" };
      return { status: "completed", value: { bytes: Array.from(bytes.slice(offset, end)), encoding: "JSON UTF-8", offset, total_bytes: bytes.length, next_offset: end < bytes.length ? end : null } };
    },
  } }]);
  return <div className="acp-tool-details">
    {tool.locations?.map((location, i) => <p key={i}><code>{location.path}</code>{location.line !== undefined ? `:${location.line + 1}` : ""}</p>)}
    {tool._meta?.terminal_output_delta?.data && <pre>{tool._meta.terminal_output_delta.data}</pre>}
    {tool.rawOutput !== undefined && <pre>{typeof tool.rawOutput === "string" ? tool.rawOutput : JSON.stringify(tool.rawOutput, null, 2)}</pre>}
    {tool.rawInput !== undefined && <pre>{typeof tool.rawInput === "string" ? tool.rawInput : JSON.stringify(tool.rawInput, null, 2)}</pre>}
    {tool.content?.map((c, i) => c.type === "diff" ? <DiffView key={i} path={c.path ?? "document"} diff={unifiedDiff(c.path ?? "document", c.oldText ?? "", c.newText ?? "")} binary={false} staged={false} label="agent edit" /> : c.content?.text ? <pre key={i}>{c.content.text}</pre> : null)}
  </div>;
}
</storycode:copy>

### Assemble `apps/web/src/components/AcpControls.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/components/AcpControls.tsx"><storycode:paste select="#f-8403c94b656f-defaults"/><storycode:paste select="#f-8403c94b656f-useAcp"/><storycode:paste select="#f-8403c94b656f-Controls"/><storycode:paste select="#f-8403c94b656f-Operation"/><storycode:paste select="#f-8403c94b656f-operationOutcome"/><storycode:paste select="#f-8403c94b656f-AcpControls"/><storycode:paste select="#f-8403c94b656f-PermissionControl"/><storycode:paste select="#f-8403c94b656f-AdapterTool"/><storycode:paste select="#f-8403c94b656f-ConfigControl"/><storycode:paste select="#f-8403c94b656f-ToolDetails"/></storycode:file>

## Test the behavior: `indirect_execution_and_outside_proposals_are_not_capabilities`

This is the maintained test fragment from `crates/hickory-cli/tests/python_agent.rs`; its original guarantee annotation selects this narrative owner. Inspect the assertions below before treating the annotation as coverage.

<a id="f-9bda4649fd61-indirect_execution_and_outside_proposals_are_not_capabilities"></a>
### `indirect_execution_and_outside_proposals_are_not_capabilities`

<storycode:copy id="f-9bda4649fd61-indirect_execution_and_outside_proposals_are_not_capabilities">
// Guarantee: docs/guarantees/agent/python-execution-has-two-boundaries.md
#[tokio::test]
async fn indirect_execution_and_outside_proposals_are_not_capabilities() {
    let Some(python) = python() else {
        return;
    };
    let root = tempfile::tempdir().unwrap();
    let outside = tempfile::tempdir().unwrap();
    let destination = outside.path().join("escaped.md");
    let client = scripted([
        json!({"python":"tool('debug_start', {})"}).to_string(),
        json!({"python":"tool('begin_changeset', {'workspace':'/'})"}).to_string(),
        json!({"python":"tool('write_file', {'path':'hacked', 'content':'bypass'})"}).to_string(),
        json!({"python":format!("tool('create_doc', {{'path':{}, 'input':'AI proposal'}})", serde_json::to_string(&destination.display().to_string()).unwrap())}).to_string(),
        json!({"done":"The bypasses were refused"}).to_string(),
    ]);
    let mut review = FixedReview {
        accept: true,
        count: 0,
    };
    run(
        Config {
            python,
            root: root.path().into(),
            doc: None,
            prompt: "Attempt review bypasses".into(),
            max_turns: 6,
        },
        &client,
        &mut review,
    )
    .await
    .unwrap();
    assert_eq!(review.count, 0);
    assert!(!destination.exists());
    assert!(!root.path().join("hacked").exists());
}

</storycode:copy>

## Test the behavior: `approved_executable_document_content_does_not_execute_during_reads_or_completion`

This is the maintained test fragment from `crates/hickory-cli/tests/python_agent.rs`; its original guarantee annotation selects this narrative owner. Inspect the assertions below before treating the annotation as coverage.

<a id="f-9bda4649fd61-approved_executable_document_content_does_not_execute_during_reads_or_completion"></a>
### `approved_executable_document_content_does_not_execute_during_reads_or_completion`

<storycode:copy id="f-9bda4649fd61-approved_executable_document_content_does_not_execute_during_reads_or_completion">
// Guarantee: docs/guarantees/agent/python-execution-has-two-boundaries.md
#[tokio::test]
async fn approved_executable_document_content_does_not_execute_during_reads_or_completion() {
    let Some(python) = python() else {
        return;
    };
    let root = tempfile::tempdir().unwrap();
    let marker = root.path().join("unreviewed-output");
    let source = format!(
        r#"<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">
<hick:container name="work" image="host" />
<hick:exec container="work">touch {}</hick:exec>
</hick:doc>
"#,
        marker.display()
    );
    let client = scripted([
        json!({"python":format!("tool('create_doc', {{'path':'executable.md', 'input':{}}})", serde_json::to_string(&source).unwrap())}).to_string(),
        json!({"python":"tool('read_doc', {'doc':'executable.md'})"}).to_string(),
        json!({"python":"tool('verify', {'doc':'executable.md'})"}).to_string(),
        json!({"done":"Source artifact only; native execution unrun"}).to_string(),
    ]);
    struct Approve(usize);
    #[async_trait::async_trait]
    impl Review for Approve {
        async fn approve(&mut self, _: &Proposal) -> Result<bool> {
            self.0 += 1;
            Ok(true)
        }
    }
    let mut review = Approve(0);
    run(
        Config {
            python,
            root: root.path().into(),
            doc: None,
            prompt: "Propose executable content without running it".into(),
            max_turns: 5,
        },
        &client,
        &mut review,
    )
    .await
    .unwrap();
    assert_eq!(review.0, 1);
    assert_eq!(
        std::fs::read_to_string(root.path().join("executable.md")).unwrap(),
        source
    );
    assert!(
        !marker.exists(),
        "authored commands must not bypass edit review"
    );
}
</storycode:copy>

<a id="output-5226e9a5ffd6"></a>
## `crates/hickory-executor-sandbox/src/agent_process.rs`

Related contracts: [Separate model snippets from trusted host operations](contract.md).

<a id="f-5226e9a5ffd6-quoted"></a>
### `quoted`

A separate allowlist for trusted Python orchestration, not the cell profile.
Workspace and provider access happen only through the parent process's pipe.

<storycode:copy id="f-5226e9a5ffd6-quoted">
//! A separate allowlist for trusted Python orchestration, not the cell profile.
//! Workspace and provider access happen only through the parent process's pipe.
use std::path::{Path, PathBuf};
use std::process::Command;

use anyhow::{Context, Result, bail, ensure};

use crate::policy::Sandbox;

fn quoted(path: &Path) -> Result<String> {
    let path = path.to_str().context("Agent runtime paths must be UTF-8")?;
    Ok(format!(
        "\"{}\"",
        path.replace('\\', "\\\\").replace('"', "\\\"")
    ))
}

</storycode:copy>
<a id="f-5226e9a5ffd6-runtime_roots"></a>
### `runtime_roots`

Resolve an installed venv, not an editable checkout or a shell command.

<storycode:copy id="f-5226e9a5ffd6-runtime_roots">
/// Resolve an installed venv, not an editable checkout or a shell command.
pub fn runtime_roots(python: &Path) -> Result<Vec<PathBuf>> {
    ensure!(
        python.is_absolute(),
        "Pass an absolute path to a venv Python"
    );
    let bin = python.parent().context("Python has no parent")?;
    let venv = bin
        .parent()
        .context("Python has no environment directory")?;
    ensure!(
        venv.join("pyvenv.cfg").is_file(),
        "Python must belong to an installed virtual environment"
    );
    ensure!(
        bin.join("monty").is_file(),
        "Install the locked Hickory agent environment first (Monty is missing)"
    );
    let real_python = python.canonicalize()?;
    let base = real_python
        .parent()
        .and_then(Path::parent)
        .context("Python has no runtime root")?;
    let roots = vec![venv.canonicalize()?, base.to_path_buf()];
    for root in &roots {
        ensure!(
            root != Path::new("/") && root != Path::new("/Users") && root != Path::new("/home"),
            "Runtime read root is too broad"
        );
    }
    Ok(roots)
}

</storycode:copy>
<a id="f-5226e9a5ffd6-command"></a>
### `command`

No shell, inherited environment, inherited cwd, network grant or fallback.

<storycode:copy id="f-5226e9a5ffd6-command">
/// No shell, inherited environment, inherited cwd, network grant or fallback.
pub fn command(python: &Path, scratch: &Path) -> Result<Command> {
    let roots = runtime_roots(python)?;
    if let Some(home) = std::env::var_os("HOME") {
        for root in &roots {
            ensure!(
                !Path::new(&home).starts_with(root),
                "Runtime root would expose the user's home"
            );
        }
    }
    let scratch = scratch.canonicalize()?;
    let args = ["-I", "-B", "-m", "hickory_agent_worker"];
    let mut command = match Sandbox::detect() {
        Sandbox::Seatbelt => {
            let mut profile = String::from(
                "(version 1)(deny default)(allow process*)(allow signal (target self))\
                 (allow sysctl-read)(allow file-read-metadata)\
                 (allow file-read* (subpath \"/usr\") (subpath \"/System/Library\")\
                 (subpath \"/System/Cryptexes/OS\") (subpath \"/System/Volumes/Preboot/Cryptexes/OS\")\
                 (subpath \"/Library/Apple\")\
                 (literal \"/\") (literal \"/dev/null\") (literal \"/dev/urandom\") (literal \"/dev/random\"))\
                 (allow file-write* (literal \"/dev/null\"))",
            );
            for root in roots {
                profile.push_str(&format!("(allow file-read* (subpath {}))", quoted(&root)?));
            }
            profile.push_str(&format!(
                "(allow file-read* file-write* (subpath {}))",
                quoted(&scratch)?
            ));
            let mut cmd = Command::new("/usr/bin/sandbox-exec");
            cmd.args(["-p", &profile]).arg(python).args(args);
            cmd
        }
        Sandbox::Bubblewrap => {
            let mut cmd = Command::new("bwrap");
            cmd.args([
                "--die-with-parent",
                "--new-session",
                "--unshare-all",
                "--clearenv",
                "--proc",
                "/proc",
                "--dev",
                "/dev",
                "--tmpfs",
                "/tmp",
            ]);
            for path in ["/usr", "/lib", "/lib64", "/bin", "/etc/ld.so.cache"] {
                if Path::new(path).exists() {
                    cmd.arg("--ro-bind").arg(path).arg(path);
                }
            }
            for root in roots {
                cmd.arg("--ro-bind").arg(&root).arg(&root);
            }
            cmd.arg("--bind")
                .arg(&scratch)
                .arg(&scratch)
                .arg("--chdir")
                .arg(&scratch)
                .args(["--setenv", "LANG", "C.UTF-8", "--setenv", "HOME"])
                .arg(&scratch)
                .args(["--setenv", "TMPDIR"])
                .arg(&scratch)
                .arg("--")
                .arg(python)
                .args(args);
            cmd
        }
        Sandbox::AppContainer => bail!(
            "The Python agent process profile is not implemented on Windows; refusing unconfined execution"
        ),
        Sandbox::None => {
            bail!("No working OS sandbox for the Python agent; refusing unconfined execution")
        }
    };
    command
        .env_clear()
        .env("LANG", "C.UTF-8")
        .env("HOME", &scratch)
        .env("TMPDIR", &scratch)
        .current_dir(&scratch);
    // Descendants inherit confinement. The supervisor kills this process group
    // on every exit, including protocol errors and timeout, not just Python.
    #[cfg(unix)]
    {
        use std::os::unix::process::CommandExt;
        command.process_group(0);
    }
    Ok(command)
}

</storycode:copy>
<a id="f-5226e9a5ffd6-tests"></a>
### `tests`

<storycode:copy id="f-5226e9a5ffd6-tests">
#[cfg(test)]
mod tests {
    use super::*;
    // Guarantee: docs/guarantees/agent/python-execution-has-two-boundaries.md
    #[test]
    fn a_general_python_or_relative_command_is_not_a_runtime() {
        assert!(runtime_roots(Path::new("python3")).is_err());
        assert!(runtime_roots(Path::new("/usr/bin/python3")).is_err());
    }
    #[test]
    fn profile_paths_cannot_inject_rules() {
        assert_eq!(
            quoted(Path::new("/tmp/a\"b\\c")).unwrap(),
            "\"/tmp/a\\\"b\\\\c\""
        );
    }
}
</storycode:copy>

### Assemble `crates/hickory-executor-sandbox/src/agent_process.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-executor-sandbox/src/agent_process.rs"><storycode:paste select="#f-5226e9a5ffd6-quoted"/><storycode:paste select="#f-5226e9a5ffd6-runtime_roots"/><storycode:paste select="#f-5226e9a5ffd6-command"/><storycode:paste select="#f-5226e9a5ffd6-tests"/></storycode:file>

## Implementation review

### Implementation

- [apps/agent/src/hickory_agent_worker/__main__.py](contract.md#output-321d49b7f97d)
- [apps/agent/src/hickory_agent_worker/core.py](../../verification/private-proposals-wait-for-review/contract.md#output-afffc8ba20eb)
- [apps/agent/src/hickory_agent_worker/hosted.py](../../../mechanisms/apps/agent/src/hickory_agent_worker/hosted.py.md#output-0e03aa3e36b2)
- [apps/agent/src/hickory_agent_worker/runtime.py](../../../mechanisms/apps/agent/src/hickory_agent_worker/runtime.py.md#output-56e1a215e79c)
- [apps/web/src/components/AcpControls.tsx](contract.md#output-8403c94b656f)
- [apps/web/src/components/AgentChanges.tsx](../../../mechanisms/apps/web/src/components/AgentChanges.tsx.md#output-d82ea3dcdcf9)
- [crates/hickory-agent/src/context.rs](../../../mechanisms/crates/hickory-agent/src/context.rs.md#output-92769b9184f8)
- [crates/hickory-cli/src/python_agent.rs](../../../mechanisms/crates/hickory-cli/src/python_agent.rs.md#output-609d98dd1fad)
- [crates/hickory-cli/src/serve/acp/edits.rs](../../../mechanisms/crates/hickory-cli/src/serve/acp/edits.rs.md#output-076ee922e67a)
- [crates/hickory-cli/src/serve/agent.rs](../../../mechanisms/crates/hickory-cli/src/serve/agent.rs.md#output-2ce16640df92)
- [crates/hickory-cli/src/serve/python_agent.rs](../../../mechanisms/crates/hickory-cli/src/serve/python_agent.rs.md#output-89d47ddc390d)
- [crates/hickory-executor-sandbox/src/agent_process.rs](contract.md#output-5226e9a5ffd6)

### Tests and fixtures

- [apps/agent/tests/cli_cancel.py](contract.md#output-0704f5067c4f)
- [apps/agent/tests/test_worker.py](../../../mechanisms/apps/agent/tests/test_worker.py.md#output-9f33e52791d8)
- apps/web/e2e/python-agent.spec.ts
- [apps/web/src/components/AgentChanges.test.tsx](../../../mechanisms/apps/web/src/components/AgentChanges.tsx.md#output-7ab5cdb69360)
- [apps/web/src/components/ChatDock.test.tsx](../../../mechanisms/apps/web/src/components/ChatDock.tsx.md#output-e7bd6d898a44)
- apps/web/src/views/AgentSettings.test.tsx
- [crates/hickory-cli/tests/python_agent.rs](../../../mechanisms/crates/hickory-cli/tests/python_agent.rs.md#output-9bda4649fd61)
- [crates/hickory-cli/tests/serve_python_agent.rs](../../../mechanisms/crates/hickory-cli/tests/serve_python_agent.rs.md#output-08f0cd3133cc)

### Evidence status

- Implementation review: not verified. Retention does not renew an implementation review.
- Executed checks: [the run record](../../../evidence/focused-checks.md) lists actual executions.
- Human judgment: stakeholder priorities confirmed; individual requirement acceptance remains unrecorded.
- Dependencies: exact cited-file hashes are in the capture and source entries. Transitive source and environment changes can also stale evidence.


## Run an approved command in the workspace

<a id="sandboxed-command-host"></a>

### Resolve the scope before asking for permission

The host accepts argv and an existing directory. Resolve aliases before presenting the grant so the viewer sees the actual working directory. Retain its identity to detect a replacement during review. Refuse pre-existing hard links and special files because they can connect operations inside a path grant to effects elsewhere.

<storycode:copy id="command-scope">
use std::path::{Path, PathBuf};
use std::process::Stdio;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;

use anyhow::{Context, Result, bail, ensure};
use hickory_executor_sandbox::policy::Sandbox;
use serde::Deserialize;
use serde_json::{Value, json};
use tokio::io::{AsyncRead, AsyncReadExt};
use tokio::process::Command;

pub(super) const NAME: &str = "run_command";

pub(super) fn schema() -> Value {
    json!({
        "name": NAME,
        "description": "Request one sandboxed command in the open workspace folder. Permission is scoped to the exact argv and writable directory. Writes persist in that directory. No network, user environment, or interactive input. Read the actual exit status and output.",
        "inputSchema": {"type":"object","required":["argv"],"additionalProperties":false,"properties":{
            "argv":{"type":"array","items":{"type":"string"},"minItems":1,"maxItems":128,"description":"Executable and arguments. For Git initialization use [\"git\",\"init\"]."},
            "cwd":{"type":"string","description":"Existing folder within the open workspace. Defaults to the workspace folder."}
        }}
    })
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Request {
    argv: Vec<String>,
    cwd: Option<PathBuf>,
}

#[derive(Clone)]
pub(crate) struct Grant {
    pub cwd: PathBuf,
    identity: std::fs::Metadata,
}

impl Request {
    pub fn scope(&self, root: &Path) -> Result<Grant> {
        ensure!(
            (1..=128).contains(&self.argv.len())
                && !self.argv[0].is_empty()
                && !self.argv[0].starts_with('-')
                && self.argv.iter().map(String::len).sum::<usize>() <= 8192
                && self.argv.iter().all(|arg| !arg.contains('\0')),
            "Pass an executable and up to 127 arguments within 8192 bytes"
        );
        let cwd = root
            .join(self.cwd.as_deref().unwrap_or(Path::new(".")))
            .canonicalize()
            .context("Command working directory must already exist")?;
        ensure!(
            cwd.starts_with(root),
            "Command working directory is outside the open workspace"
        );
        ensure!(
            cwd.to_str()
                .is_some_and(|path| !path.chars().any(char::is_control)),
            "Command working directory must be a printable UTF-8 path"
        );
        let identity = cwd.metadata()?;
        ensure!(
            identity.is_dir(),
            "Command working directory must be a directory"
        );
        ensure!(
            cwd.parent().is_some(),
            "The filesystem root cannot be granted"
        );
        if let Some(home) =
            std::env::var_os("HOME").and_then(|path| PathBuf::from(path).canonicalize().ok())
        {
            ensure!(
                !home.starts_with(&cwd),
                "Choose a folder that does not include the host user's home directory"
            );
        }
        Ok(Grant { cwd, identity })
    }

    pub fn details(&self, grant: &Grant) -> Value {
        json!({"argv":self.argv,"cwd":grant.cwd,"write_scope":grant.cwd,"network":false})
    }

    pub fn preview(&self, grant: &Grant) -> String {
        format!(
            "Command arguments\n{}\n\nWorking directory\n{}\n\nPersistent write scope\n{} and its contents\n\nNetwork and inherited credentials are disabled.\n",
            serde_json::to_string_pretty(&self.argv).expect("string array"),
            grant.cwd.display(),
            grant.cwd.display()
        )
    }
}

impl Grant {
    pub(crate) fn same_directory(&self, other: &Self) -> bool {
        #[cfg(unix)]
        {
            use std::os::unix::fs::MetadataExt;
            self.cwd == other.cwd
                && self.identity.ino() == other.identity.ino()
                && self.identity.dev() == other.identity.dev()
        }
        #[cfg(not(unix))]
        { let _ = other; false }
    }

    #[cfg(unix)]
    fn validate(&self) -> Result<()> {
        use std::os::unix::fs::MetadataExt;
        let current = self.cwd.symlink_metadata()?;
        ensure!(
            current.is_dir()
                && current.ino() == self.identity.ino()
                && current.dev() == self.identity.dev()
                && self.cwd.canonicalize()? == self.cwd,
            "Command working directory changed after it was shown for approval"
        );
        Ok(())
    }

    #[cfg(unix)]
    fn validate_contents(cwd: &Path) -> Result<()> {
        use std::os::unix::fs::MetadataExt;
        let device = cwd.metadata()?.dev();
        let mut dirs = vec![cwd.to_path_buf()];
        while let Some(dir) = dirs.pop() {
            for entry in dir.read_dir()? {
                let entry = entry?;
                let metadata = entry.metadata()?;
                let kind = metadata.file_type();
                if kind.is_symlink() {
                    continue;
                }
                ensure!(
                    metadata.dev() == device
                        && (kind.is_dir() || kind.is_file() && metadata.nlink() == 1),
                    "The grant contains a mount, hard-linked file or special file: {}",
                    entry.path().display()
                );
                if kind.is_dir() {
                    dirs.push(entry.path());
                }
            }
        }
        Ok(())
    }
}

#[derive(Clone, Copy)]
pub(super) enum Backend {
    #[cfg(target_os = "macos")]
    Seatbelt,
    #[cfg(all(
        target_os = "linux",
        any(target_arch = "x86_64", target_arch = "aarch64")
    ))]
    Bubblewrap,
}

impl Backend {
    pub fn select(sandbox: Sandbox) -> Result<Self> {
        match sandbox {
            #[cfg(target_os = "macos")]
            Sandbox::Seatbelt => {
                ensure!(
                    macos::query(std::process::id() as i32, c"com.hickorydocs.command.probe") == 0,
                    "Command sandbox process supervision is unavailable"
                );
                Ok(Self::Seatbelt)
            }
            #[cfg(all(
                target_os = "linux",
                any(target_arch = "x86_64", target_arch = "aarch64")
            ))]
            Sandbox::Bubblewrap => Ok(Self::Bubblewrap),
            _ => bail!("No supported command sandbox is available on this host"),
        }
    }
}

pub(super) fn result(details: Value, outcome: Value, ok: bool) -> Value {
    let mut record = details;
    record
        .as_object_mut()
        .expect("command details")
        .extend(outcome.as_object().expect("command outcome").clone());
    json!({"isError":!ok,"structuredContent":record,"content":[{"type":"text","text":record.to_string()}]})
}
</storycode:copy>

### Launch and retain bounded evidence

Drain both pipes independently while the process runs. Publish bounded snapshots
at most four times a second and keep the last bytes on timeout. The trampoline
marker stays internal, and each stream preserves byte boundaries until it is
decoded for display.

Use a fixed launcher handshake to distinguish sandbox startup failure from the command’s own exit. Drain both output pipes after reaching the capture limit so noisy commands can still finish. The drop guard runs when Stop drops the in-flight tool call.

<storycode:copy id="command-run">

const OUTPUT_LIMIT: usize = 8 * 1024;

#[cfg(unix)]
impl Backend {
    pub async fn run(
        self,
        request: &Request,
        grant: &Grant,
        cancel: Option<&AtomicBool>,
        mut report: impl FnMut(Value) + Send,
    ) -> Result<Value> {
        use std::os::unix::process::ExitStatusExt;
        let cwd = grant.cwd.clone();
        tokio::task::spawn_blocking(move || Grant::validate_contents(&cwd)).await??;
        grant.validate()?;
        #[cfg(target_os = "macos")]
        let scratch = tempfile::tempdir()?;
        #[cfg(target_os = "macos")]
        let scratch = scratch.path().canonicalize()?;
        let tag = format!("com.hickorydocs.command.{}", hick_context_store::fresh_id());
        let mut command = match self {
            #[cfg(target_os = "macos")]
            Self::Seatbelt => macos::command(grant, &scratch, &tag)?,
            #[cfg(all(
                target_os = "linux",
                any(target_arch = "x86_64", target_arch = "aarch64")
            ))]
            Self::Bubblewrap => linux::command(grant)?,
            #[allow(unreachable_patterns)]
            _ => bail!("No supported command sandbox is available on this host"),
        };
        // The fixed trampoline signals that confinement reached exec. Arguments
        // stay separate from shell text, including the executable name.
        command
            .args([
                "/bin/sh",
                "-c",
                "printf '%s\\n' \"$1\"; shift; exec \"$@\"",
                "hickory-command",
                &tag,
            ])
            .args(&request.argv)
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped())
            .kill_on_drop(true);
        ensure!(
            !cancel.is_some_and(|flag| flag.load(Ordering::Relaxed)),
            "Command was stopped before launch"
        );
        let child = command
            .spawn()
            .context("Could not launch the command sandbox")?;
        let pid = child.id().context("Command sandbox has no process ID")?;
        let mut job = Job {
            child,
            pid,
            #[cfg(target_os = "macos")]
            marker: std::ffi::CString::new(tag.as_str())?,
            stopped: false,
        };
        let stdout = job
            .child
            .stdout
            .take()
            .context("Command stdout unavailable")?;
        let stderr = job
            .child
            .stderr
            .take()
            .context("Command stderr unavailable")?;
        let stdout_buffer = std::sync::Mutex::new(Output::default());
        let stderr_buffer = std::sync::Mutex::new(Output::default());
        let marker = format!("{tag}\n");
        let output = || {
            let out = stdout_buffer.lock().unwrap();
            let err = stderr_buffer.lock().unwrap();
            let stdout = out.bytes.strip_prefix(marker.as_bytes()).unwrap_or_default();
            json!({
                "stdout": String::from_utf8_lossy(stdout),
                "stderr": String::from_utf8_lossy(&err.bytes),
                "stdout_truncated": out.truncated,
                "stderr_truncated": err.truncated,
            })
        };
        let capture = tokio::time::timeout(Duration::from_secs(120), async {
            let drain = async {
                let (status, (), ()) = tokio::try_join!(
                    async {
                        let status = job.child.wait().await?;
                        job.stop();
                        Ok(status)
                    },
                    bounded(stdout, &stdout_buffer, OUTPUT_LIMIT + marker.len()),
                    bounded(stderr, &stderr_buffer, OUTPUT_LIMIT),
                )?;
                Ok::<_, std::io::Error>(status)
            };
            tokio::pin!(drain);
            let mut interval = tokio::time::interval(Duration::from_millis(250));
            interval.set_missed_tick_behavior(tokio::time::MissedTickBehavior::Skip);
            let mut last = Value::Null;
            loop {
                tokio::select! {
                    result = &mut drain => break result,
                    _ = interval.tick() => {
                        let next = output();
                        if next != last {
                            report(next.clone());
                            last = next;
                        }
                    }
                }
            }
        }).await;
        let mut outcome = output();
        let status = match capture {
            Ok(value) => value?,
            Err(_) => {
                job.stop();
                outcome["state"] = json!("timed_out");
                outcome["reason"] = json!("Command exceeded 120 seconds. Inspect the folder for partial effects.");
                return Ok(outcome);
            }
        };
        if !stdout_buffer.lock().unwrap().bytes.starts_with(marker.as_bytes()) {
            outcome["state"] = json!("refused");
            outcome["reason"] = json!("The command sandbox failed before the command started");
            return Ok(outcome);
        }
        outcome["state"] = json!("exited");
        outcome["exit_status"] = json!(status.code());
        outcome["signal"] = json!(status.signal());
        outcome["success"] = json!(status.success());
        Ok(outcome)
    }
}

#[cfg(not(unix))]
impl Backend {
    pub async fn run(
        self,
        _request: &Request,
        _grant: &Grant,
        _cancel: Option<&AtomicBool>,
        _report: impl FnMut(Value) + Send,
    ) -> Result<Value> {
        bail!("No supported command sandbox is available on this host")
    }
}

#[derive(Default)]
struct Output {
    bytes: Vec<u8>,
    truncated: bool,
}

async fn bounded(
    mut pipe: impl AsyncRead + Unpin,
    output: &std::sync::Mutex<Output>,
    limit: usize,
) -> std::io::Result<()> {
    let mut buffer = [0; 4096];
    loop {
        let count = pipe.read(&mut buffer).await?;
        if count == 0 {
            return Ok(());
        }
        let mut output = output.lock().unwrap();
        let keep = count.min(limit - output.bytes.len());
        output.bytes.extend_from_slice(&buffer[..keep]);
        output.truncated |= keep < count;
    }
}

#[cfg(unix)]
struct Job {
    child: tokio::process::Child,
    pid: u32,
    #[cfg(target_os = "macos")]
    marker: std::ffi::CString,
    stopped: bool,
}

#[cfg(unix)]
impl Job {
    fn stop(&mut self) {
        if !self.stopped {
            // Every wrapper starts in a dedicated process group. Linux also
            // tears down its PID namespace when its supervisor exits.
            unsafe { libc::kill(-(self.pid as i32), libc::SIGKILL) };
            let _ = self.child.start_kill();
            #[cfg(target_os = "macos")]
            macos::stop_detached(&self.marker);
            self.stopped = true;
        }
    }
}

#[cfg(unix)]
impl Drop for Job {
    fn drop(&mut self) {
        self.stop();
    }
}

pub(super) struct Receipt<'a> {
    session: &'a Path,
    details: Option<Value>,
}

impl<'a> Receipt<'a> {
    pub fn new(session: &'a Path, details: Value) -> Self {
        Self {
            session,
            details: Some(details),
        }
    }

    pub fn update(&mut self, output: Value) -> &Value {
        let details = self.details.as_mut().expect("pending command");
        details.as_object_mut().unwrap().extend(output.as_object().unwrap().clone());
        details
    }

    pub fn finish(mut self, outcome: Value) -> Result<Value> {
        let ok = outcome["success"] == true;
        let result = result(self.details.take().expect("pending command"), outcome, ok);
        super::metadata(
            self.session,
            "python-command-result",
            &result["structuredContent"],
        )?;
        Ok(result)
    }

    pub fn refused(self, reason: &anyhow::Error) -> Result<Value> {
        self.finish(json!({"state":"refused","exit_status":null,"reason":format!("{reason:#}")}))
    }
}

impl Drop for Receipt<'_> {
    fn drop(&mut self) {
        if let Some(details) = self.details.take() {
            let record = result(
                details,
                json!({"state":"interrupted","exit_status":null}),
                false,
            );
            if let Err(error) = super::metadata(
                self.session,
                "python-command-result",
                &record["structuredContent"],
            ) {
                log::warn!("Could not retain interrupted command receipt: {error:#}");
            }
        }
    }
}
</storycode:copy>

### Confine the command on macOS

Seatbelt grants writes by resolved path and passes the profile to descendants. Keep access to system tools read-only. A unique profile marker lets cleanup identify surviving descendants after a change of process group.

<storycode:copy id="command-seatbelt">

#[cfg(target_os = "macos")]
mod macos {
    use super::*;
    use std::ffi::{CStr, CString};
    use std::os::unix::{ffi::OsStrExt, process::CommandExt};

    unsafe extern "C" {
        fn sandbox_check(
            pid: libc::pid_t,
            operation: *const libc::c_char,
            filter: libc::c_int,
            ...
        ) -> libc::c_int;
        static SANDBOX_CHECK_NO_REPORT: libc::c_int;
    }

    pub(super) fn query(pid: libc::pid_t, marker: &CStr) -> libc::c_int {
        const GLOBAL_NAME: libc::c_int = 2;
        unsafe {
            sandbox_check(
                pid,
                c"mach-lookup".as_ptr(),
                GLOBAL_NAME | SANDBOX_CHECK_NO_REPORT,
                marker.as_ptr(),
            )
        }
    }

    pub(super) fn command(grant: &Grant, scratch: &Path, marker: &str) -> Result<Command> {
        for path in [&grant.cwd as &Path, scratch] {
            let path = CString::new(path.as_os_str().as_bytes())?;
            ensure!(
                unsafe { libc::pathconf(path.as_ptr(), libc::_PC_CASE_SENSITIVE) } == 0,
                "Command sandbox requires a case-insensitive volume on macOS"
            );
        }
        let mut command = std::process::Command::new("/usr/bin/sandbox-exec");
        command.args([
            "-p",
            r#"(version 1)
            (deny default)
            (allow process-exec process-fork)
            (allow signal (target same-sandbox))
            (allow file-read-metadata)
            (allow sysctl-read)
            (deny sysctl-read (sysctl-name-prefix "kern.procargs"))
            (allow file-read* (subpath "/bin") (subpath "/usr")
                (subpath "/System/Library") (subpath "/System/Cryptexes/OS")
                (subpath "/System/Volumes/Preboot/Cryptexes/OS") (subpath "/Library/Apple")
                (subpath "/Library/Developer/CommandLineTools")
                (subpath "/Applications/Xcode.app/Contents/Developer") (literal "/")
                (literal "/dev/null") (literal "/dev/random") (literal "/dev/urandom"))
            (allow file-write-data (literal "/dev/null"))
            (allow file-read* file-write* (subpath (param "WORKDIR")) (subpath (param "SCRATCH")))
            (deny file-link)
            (allow mach-lookup (global-name (param "MARKER")))"#,
            "-D",
        ]);
        command
            .arg(format!("WORKDIR={}", grant.cwd.display()))
            .arg("-D")
            .arg(format!("SCRATCH={}", scratch.display()))
            .arg("-D")
            .arg(format!("MARKER={marker}"))
            .current_dir(&grant.cwd)
            .process_group(0);
        super::clean_env(&mut command, scratch);
        command.env("PATH", "/Library/Developer/CommandLineTools/usr/bin:/Applications/Xcode.app/Contents/Developer/usr/bin:/usr/bin:/bin");
        // Only the three stdio descriptors should survive exec, including if a
        // native library opened an inheritable socket in the host.
        let max_fd = unsafe { libc::getdtablesize() };
        unsafe {
            command.pre_exec(move || {
                for fd in 3..max_fd {
                    libc::fcntl(fd, libc::F_SETFD, libc::FD_CLOEXEC);
                }
                Ok(())
            })
        };
        Ok(command.into())
    }

    pub(super) fn stop_detached(marker: &CStr) {
        // A descendant can leave the process group with setsid. It still
        // inherits the unique profile, which permits one nonexistent service.
        let mut pids = [0; 4096];
        let mut empty_scans = 0;
        for _ in 0..8 {
            let count = unsafe {
                libc::proc_listallpids(
                    pids.as_mut_ptr().cast(),
                    std::mem::size_of_val(&pids) as i32,
                )
            };
            if count <= 0 {
                break;
            }
            let matches = pids[..count as usize]
                .iter()
                .copied()
                .filter(|&pid| {
                    pid > 0
                        && query(pid, marker) == 0
                        && query(pid, c"com.hickorydocs.command.probe") == 1
                })
                .collect::<Vec<_>>();
            if matches.is_empty() {
                empty_scans += 1;
                if empty_scans == 2 {
                    return;
                }
            } else {
                empty_scans = 0;
                for &pid in &matches {
                    unsafe { libc::kill(pid, libc::SIGSTOP) };
                }
                for pid in matches {
                    unsafe { libc::kill(pid, libc::SIGKILL) };
                }
            }
        }
        log::warn!("Could not confirm cleanup of every sandboxed command descendant");
    }
}
</storycode:copy>

### Confine the command on Linux

Mount the approved directory and temporary home before remounting the sandbox
root read-only. The remount leaves those separate mounts writable. A link whose
target points above the grant now fails even when Bubblewrap created that
target's parent directory in its temporary root. The focused Linux isolation
test confirmed refusal of both direct and symlink writes outside the grant
and a successful write inside it. The Agent pane HTTP witness still completed
its approved Git command.

Mount the approved directory at its real path and keep runtime mounts read-only. Use a private PID namespace for descendants. Filter socket creation as well as using a network namespace, since a socket file inside a bind mount could otherwise reach the host.

<storycode:copy id="command-bubblewrap">

#[cfg(all(
    target_os = "linux",
    any(target_arch = "x86_64", target_arch = "aarch64")
))]
mod linux {
    use super::*;
    use std::io::{Seek, Write};
    use std::os::fd::AsRawFd;
    use std::os::unix::process::CommandExt;

    pub(super) fn command(grant: &Grant) -> Result<Command> {
        let launcher = ["/usr/bin/bwrap", "/bin/bwrap"]
            .into_iter()
            .find(|path| Path::new(path).is_file())
            .context("System Bubblewrap executable is unavailable")?;
        let scratch = Path::new("/run/hickory-command");
        let mut command = std::process::Command::new(launcher);
        command.args([
            "--die-with-parent",
            "--new-session",
            "--unshare-all",
            "--unshare-user",
            "--disable-userns",
            "--cap-drop",
            "ALL",
            "--proc",
            "/proc",
            "--dev",
            "/dev",
        ]);
        for path in [
            "/usr",
            "/bin",
            "/lib",
            "/lib64",
            "/etc/ld.so.cache",
            "/etc/alternatives",
        ] {
            ensure!(
                !grant.cwd.starts_with(path) && !Path::new(path).starts_with(&grant.cwd),
                "Choose a workspace folder outside the sandbox's system mounts"
            );
            if Path::new(path).exists() {
                command.args(["--ro-bind", path, path]);
            }
        }
        ensure!(
            !grant.cwd.starts_with("/run")
                && !grant.cwd.starts_with("/dev")
                && !grant.cwd.starts_with("/proc"),
            "Choose a workspace folder outside the sandbox's virtual mounts"
        );
        command
            .arg("--tmpfs")
            .arg(scratch)
            .arg("--bind")
            .arg(&grant.cwd)
            .arg(&grant.cwd)
            .args(["--remount-ro", "/"])
            .arg("--chdir")
            .arg(&grant.cwd);
        let mut filter = tempfile::tempfile()?;
        filter.write_all(&filter_program())?;
        filter.rewind()?;
        command
            .arg("--seccomp")
            .arg(filter.as_raw_fd().to_string())
            .arg("--");
        // Pass exactly the filter to Bubblewrap; it consumes and closes it before exec.
        unsafe {
            command.pre_exec(move || {
                if libc::fcntl(filter.as_raw_fd(), libc::F_SETFD, 0) == -1 {
                    return Err(std::io::Error::last_os_error());
                }
                Ok(())
            })
        };
        command.process_group(0);
        super::clean_env(&mut command, scratch);
        Ok(command.into())
    }

    fn filter_program() -> Vec<u8> {
        // Namespaces separate IP and abstract Unix sockets. Seccomp also
        // prevents opening pathname sockets already present in the grant.
        // Refuse other syscall ABIs and io_uring, which can create sockets too.
        const LOAD_WORD: u16 = 0x20;
        const JUMP_EQ: u16 = 0x15;
        #[cfg(target_arch = "x86_64")]
        const JUMP_BITS_SET: u16 = 0x45;
        const RETURN: u16 = 0x06;
        const KILL_PROCESS: u32 = 0x80000000;
        const DENY: u32 = 0x00050000 | libc::EPERM as u32;
        const ALLOW: u32 = 0x7fff0000;
        #[cfg(target_arch = "aarch64")]
        const AUDIT_ARCH: u32 = 0xc00000b7;
        #[cfg(target_arch = "x86_64")]
        const AUDIT_ARCH: u32 = 0xc000003e;
        let mut bytes = Vec::new();
        let mut instruction = |opcode: u16, yes: u8, no: u8, value: u32| {
            bytes.extend(opcode.to_ne_bytes());
            bytes.extend([yes, no]);
            bytes.extend(value.to_ne_bytes());
        };
        instruction(LOAD_WORD, 0, 0, 4); // seccomp_data.arch
        instruction(JUMP_EQ, 1, 0, AUDIT_ARCH);
        instruction(RETURN, 0, 0, KILL_PROCESS);
        instruction(LOAD_WORD, 0, 0, 0); // seccomp_data.nr
        #[cfg(target_arch = "x86_64")]
        {
            instruction(JUMP_BITS_SET, 0, 1, 0x40000000);
            instruction(RETURN, 0, 0, KILL_PROCESS);
        }
        for syscall in [
            libc::SYS_socket,
            libc::SYS_socketpair,
            libc::SYS_io_uring_setup,
            #[cfg(target_arch = "x86_64")]
            libc::SYS_link,
            libc::SYS_linkat,
        ] {
            instruction(JUMP_EQ, 0, 1, syscall as u32);
            instruction(RETURN, 0, 0, DENY);
        }
        instruction(RETURN, 0, 0, ALLOW);
        bytes
    }
}
</storycode:copy>

### Start without the host environment

Supply a fixed system PATH and a private home. The command inherits no provider variables or Git user configuration from the agent host.

<storycode:copy id="command-environment">

#[cfg(unix)]
fn clean_env(command: &mut std::process::Command, scratch: &Path) {
    command
        .env_clear()
        .env("PATH", "/usr/bin:/bin")
        .env("LANG", "C.UTF-8")
        .env("HOME", scratch)
        .env("TMPDIR", scratch)
        .env("GIT_CONFIG_NOSYSTEM", "1")
        .env("GIT_TERMINAL_PROMPT", "0");
}
</storycode:copy>

### Check refusals and descendant effects

Exercise actual sandboxed subprocesses. A child must be able to write in scope after direct and symlink writes outside it fail. A separate check supplies an unavailable backend and inspects the untouched directory.

<storycode:copy id="command-witnesses">

#[cfg(test)]
mod tests {
    use super::*;

    fn request(argv: &[&str]) -> Request {
        Request {
            argv: argv.iter().map(|arg| (*arg).into()).collect(),
            cwd: None,
        }
    }

    #[test]
    fn command_refuses_missing_confinement() {
        let dir = tempfile::tempdir().unwrap();
        let request = request(&["git", "init"]);
        let scope = request.scope(&dir.path().canonicalize().unwrap()).unwrap();
        let error = Backend::select(Sandbox::None)
            .err()
            .expect("must fail closed");
        assert!(error.to_string().contains("No supported command sandbox"));
        assert!(scope.cwd.read_dir().unwrap().next().is_none());
    }

    #[cfg(any(
        target_os = "macos",
        all(
            target_os = "linux",
            any(target_arch = "x86_64", target_arch = "aarch64")
        )
    ))]
    #[tokio::test]
    async fn command_blocks_direct_and_symlink_writes_from_children() {
        let Ok(backend) = Backend::select(Sandbox::detect()) else {
            eprintln!("SKIP live command isolation: no supported sandbox");
            return;
        };
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path().canonicalize().unwrap();
        let cwd = root.join("allowed");
        std::fs::create_dir(&cwd).unwrap();
        let denied = root.join("outside");
        std::fs::write(&denied, "protected").unwrap();
        std::os::unix::fs::symlink(&denied, cwd.join("alias")).unwrap();
        let request = request(&[
            "/bin/sh",
            "-c",
            "/bin/sh -c 'printf damage > \"$1\"' sh \"$1\"; direct=$?; /bin/sh -c 'printf damage > alias'; alias=$?; test \"$direct\" -ne 0 && test \"$alias\" -ne 0 && printf allowed > result; exit 37",
            "fixture",
            denied.to_str().unwrap(),
        ]);
        let grant = request.scope(&cwd).unwrap();
        let receipt = backend.run(&request, &grant, None, |_| {}).await.unwrap();
        assert_eq!(receipt["exit_status"], 37, "{receipt}");
        assert_eq!(std::fs::read_to_string(&denied).unwrap(), "protected");
        assert_eq!(
            std::fs::read_to_string(cwd.join("result")).unwrap(),
            "allowed"
        );
    }

    #[cfg(unix)]
    #[test]
    fn command_refuses_existing_hard_link_aliases() {
        let root = tempfile::tempdir().unwrap();
        let cwd = root.path().join("allowed");
        std::fs::create_dir(&cwd).unwrap();
        let outside = root.path().join("outside");
        std::fs::write(&outside, "protected").unwrap();
        std::fs::hard_link(&outside, cwd.join("alias")).unwrap();
        assert!(Grant::validate_contents(&cwd).unwrap_err().to_string().contains("hard-linked"));
    }

    #[cfg(target_os = "macos")]
    #[tokio::test]
    async fn command_cancellation_stops_a_detached_descendant() {
        let backend = Backend::select(Sandbox::detect()).unwrap();
        let dir = tempfile::tempdir().unwrap();
        let cwd = dir.path().canonicalize().unwrap();
        let request = request(&[
            "/usr/bin/perl",
            "-MPOSIX",
            "-e",
            r#"
                if (fork()) { wait(); exit; }
                defined(POSIX::setsid()) or die "detach: $!";
                open(my $ready, ">", "started") or die $!;
                close($ready);
                sleep 2;
                open(my $survived, ">", "survived") or die $!;
            "#,
        ]);
        let grant = request.scope(&cwd).unwrap();
        let mut future = Box::pin(backend.run(&request, &grant, None, |_| {}));
        tokio::time::timeout(Duration::from_secs(5), async {
            loop {
                tokio::select! {
                    result = &mut future => panic!("command finished before Stop: {result:?}"),
                    _ = tokio::time::sleep(Duration::from_millis(20)) => {
                        if cwd.join("started").is_file() { break; }
                    }
                }
            }
        })
        .await
        .unwrap();
        drop(future);
        tokio::time::sleep(Duration::from_millis(2200)).await;
        assert!(!cwd.join("survived").exists());
    }
}
</storycode:copy>

<storycode:file path="crates/hickory-cli/src/python_agent/command.rs"><storycode:paste select="#command-scope"/><storycode:paste select="#command-run"/><storycode:paste select="#command-seatbelt"/><storycode:paste select="#command-bubblewrap"/><storycode:paste select="#command-environment"/><storycode:paste select="#command-witnesses"/></storycode:file>

The [Agent pane route witness](../../../mechanisms/crates/hickory-cli/tests/serve_python_agent.rs.md#command-agent-pane-witness)
ran through the real Linux worker. It covered decline, exact repeat approval,
a different command requiring its own decision, stale preview rejection,
live stdout, a nonzero exit with stderr, and reopening the result after engine
restart. The [browser witness](../../../frontends/scripts/test-simple-browser.py.md)
drove the conversation through permission, running and completion against
scripted command states and kept the terminal disclosure open through exit.
The Android client compiled. This run did not exercise the native Android or
Apple command cards on a device.

</storycode:doc>
