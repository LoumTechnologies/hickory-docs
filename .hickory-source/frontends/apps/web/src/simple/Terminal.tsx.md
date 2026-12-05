<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Keep a real PTY session independent of its tab

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Use xterm to interpret the PTY byte stream and encode keyboard, paste and control input. A single WebSocket preserves input ordering without dropping keystrokes while a REST write is in flight. The pane only attaches: the workspace retains the session identity, and a later mount receives retained replay before live output. Disconnects are visible and never replay input. Fit the emulator to the available rectangle and send its actual cell dimensions to the PTY; never infer cell width from a fixed pixel constant.

<ui:copy id="simple-5d9f52220f-0">
import { useEffect, useRef, useState, useSyncExternalStore } from "react";
import { Terminal as Emulator, type IBuffer, type ILink } from "@xterm/xterm";
import { FitAddon } from "@xterm/addon-fit";
import "@xterm/xterm/css/xterm.css";
import { api } from "../api/client";
export class TerminalSession {
  id: string | null = null;
  opening = false;
  error = "";
  browserOnListen: string | undefined;
  private version = 0;
  private listeners = new Set<() => void>();
  subscribe = (listener: () => void) => { this.listeners.add(listener); return () => { this.listeners.delete(listener); }; };
  snapshot = () => this.version;
  publish() { this.version++; this.listeners.forEach(listener => listener()); }
  async open() {
    if (this.id || this.opening) return;
    this.opening = true; this.error = ""; this.publish();
    try { this.id = (await api.openTerminal({ title: "Terminal" })).id; }
    catch (reason) { this.error = `${String(reason)} Check the terminal backend, then choose Terminal again.`; }
    finally { this.opening = false; this.publish(); }
  }
}
</ui:copy>

Attach the terminal renderer only once a session exists. Preserve byte order through one socket; disposal removes listeners and the view without sending a process-close request. Report disconnected input rather than silently discarding it or reconnecting and replaying keys. HTTP and HTTPS addresses are clickable in the rendered terminal, including addresses a server reports after binding a dynamic port. The link uses terminal cell positions and opens only on activation; OSC hyperlinks use the same browser policy. When a selected Run profile requests a browser page, the terminal status bar combines the observed listener with the configured route. The action is tied to the current terminal, including when it replays the startup output.

<ui:copy id="simple-terminal-web-attachment">
function webAddress(text: string): URL | undefined {
  if (!/^https?:\/\//i.test(text) || /[\p{Cc}\p{Cf}\\]/u.test(text)) return;
  try {
    const url = new URL(text);
    if ((url.protocol === "http:" || url.protocol === "https:") && !url.username && !url.password) return url;
  } catch { /* A partial or malformed address remains terminal text. */ }
}

function openTerminalLink(text: string) {
  const url = webAddress(text);
  if (url) window.open(url.href, "_blank", "noopener,noreferrer");
}

function terminalWebLinks(buffer: IBuffer, row: number, cols: number): ILink[] {
  // Coordinates are in terminal cells. A wide character or combining mark
  // before a URL changes the character offset without moving the same number
  // of cells. Record the cell for every UTF-16 offset as the row is read.
  let first = row - 1;
  while (first > 0 && buffer.getLine(first)?.isWrapped && row - first < 16) first--;
  if (buffer.getLine(first)?.isWrapped) return [];
  let text = "";
  const cells: {x: number; y: number; width: number}[] = [];
  const reuse = buffer.getNullCell();
  for (let y = first; y < first + 16; y++) {
    const line = buffer.getLine(y);
    if (!line || y > first && !line.isWrapped) break;
    const wrappedAfter = buffer.getLine(y + 1)?.isWrapped;
    if (wrappedAfter && y === first + 15) return [];
    const limit = Math.min(cols, line.length);
    for (let x = 0; x < limit; x++) {
      const cell = line.getCell(x, reuse);
      if (!cell || cell.getWidth() === 0) continue;
      const chars = cell.getChars();
      // A wide glyph can wrap off the last column, leaving an unused cell.
      if (!chars && wrappedAfter && x === cols - 1 && buffer.getLine(y + 1)?.getCell(0)?.getWidth() === 2) continue;
      const value = chars || " ";
      const position = {x: x + 1, y: y + 1, width: cell.getWidth()};
      for (let index = 0; index < value.length; index++) cells.push(position);
      text += value;
    }
  }
  return [...text.matchAll(/(?<![\w:/])https?:\/\/[^\s<>"'`]+/gi)].flatMap(match => {
    let shown = match[0].replace(/[.,;!?]+$/, "");
    for (const [open, close] of [["(", ")"], ["[", "]"], ["{", "}"]]) {
      while (shown.endsWith(close) && shown.split(close).length > shown.split(open).length) shown = shown.slice(0, -1);
    }
    const url = webAddress(shown);
    if (!url) return [];
    const start = cells[match.index], end = cells[match.index + shown.length - 1];
    if (!start || !end || row < start.y || row > end.y) return [];
    return [{
      range: {start: {x: start.x, y: start.y}, end: {x: end.x + end.width - 1, y: end.y}},
      text: shown,
      activate: () => openTerminalLink(url.href),
    }];
  });
}

function serverPage(buffer: IBuffer, route: string): URL | undefined {
  let last = buffer.baseY + buffer.cursorY - 1;
  for (let examined = 0; last >= 0 && examined < 16; examined++) {
    const row = buffer.getLine(last);
    if (!row) return;
    let first = last;
    while (first > 0 && last - first < 15 && buffer.getLine(first)?.isWrapped) first--;
    if (buffer.getLine(first)?.isWrapped) return;
    let text = "";
    for (let index = first; index <= last; index++) {
      text += buffer.getLine(index)?.translateToString(index === last) ?? "";
    }
    const match = /^\s*Now listening on:\s+(https?:\/\/\S+)\s*$/i.exec(text);
    if (match) {
      const listening = webAddress(match[1]);
      if (!listening || /[\p{Cc}\p{Cf}\\]/u.test(route)) return;
      if (listening.hostname === "0.0.0.0" || listening.hostname === "[::]") listening.hostname = "localhost";
      if (/^https?:\/\//i.test(route)) return webAddress(route);
      try {
        const destination = new URL(route, listening);
        return destination.origin === listening.origin ? destination : undefined;
      } catch { return; }
    }
    last = first - 1;
  }
}

export function Terminal({ session }: { session: TerminalSession }) {
  useSyncExternalStore(session.subscribe, session.snapshot);
  const host = useRef<HTMLDivElement>(null);
  const [page, setPage] = useState<{id:string; href:string}>();
  const readyPage = session.browserOnListen !== undefined && page?.id === session.id ? page.href : undefined;
  useEffect(() => {
    const id = session.id, route = session.browserOnListen, mount = host.current;
    if (!id || !mount) return;
    const terminal = new Emulator({ convertEol: false, cursorBlink: true, fontSize: 13, scrollback: 5000,
      theme: { background: "#10151d", foreground: "#e6edf3" },
      linkHandler: { allowNonHttpProtocols: false, activate: (_event, uri) => openTerminalLink(uri) },
    });
    const fit = new FitAddon(); terminal.loadAddon(fit); terminal.open(mount);
    const links = terminal.registerLinkProvider({
      provideLinks: (line, receive) => receive(terminalWebLinks(terminal.buffer.active, line, terminal.cols)),
    });
    const socket = new WebSocket(`${location.protocol === "https:" ? "wss" : "ws"}://${location.host}/api/terminals/ws?session=${encodeURIComponent(id)}`);
    socket.binaryType = "arraybuffer";
    let active = true, foundPage = false;
    const fail = (message: string) => { if (active) { session.error = message; session.publish(); } };
    socket.onopen = () => { if (active) { session.error = ""; session.publish(); measure(); } };
    socket.onmessage = event => {
      if (!active) return;
      terminal.write(typeof event.data === "string" ? event.data : new Uint8Array(event.data), () => {
        if (!active || session.id !== id || session.browserOnListen !== route || route === undefined || foundPage) return;
        const destination = serverPage(terminal.buffer.active, route);
        if (!destination) return;
        foundPage = true;
        setPage({id, href:destination.href});
      });
    };
    socket.onclose = () => fail("Terminal disconnected. Choose another tab and reopen Terminal to reconnect. Input was not retried.");
    socket.onerror = () => fail("Cannot connect to Terminal. Check the workspace connection and reopen the tab.");
    const typed = terminal.onData(data => {
      if (socket.readyState === WebSocket.OPEN) socket.send(data);
      else fail("Terminal is disconnected. Input was not sent. Reopen the tab before typing again.");
    });
    let lastSize = "";
    function measure() {
      if (!active || !mount!.clientWidth || !mount!.clientHeight) return;
      fit.fit();
      const size = `${terminal.rows}:${terminal.cols}`;
      if (lastSize === size) return;
      lastSize = size;
      void api.terminalResize(id!, terminal.rows, terminal.cols).catch(reason => {
        lastSize = ""; fail(`${String(reason)} Resize the pane to retry its terminal size.`);
      });
    }
    const observer = new ResizeObserver(measure); observer.observe(mount);
    const frame = requestAnimationFrame(measure);
    // Attaching never creates or closes the backend session. Replay comes from
    // this socket before live bytes, including ANSI cursor and mode sequences.
    return () => { active = false; cancelAnimationFrame(frame); observer.disconnect(); typed.dispose(); links.dispose(); socket.close(); terminal.dispose(); };
  }, [session, session.id, session.browserOnListen]);
  return <div className="terminal-body">
    <div ref={host} className="terminal-screen" aria-label="Terminal screen" />
    {session.error && <div role="alert" className="notice">{session.error}</div>}
    <footer className="pane-status" aria-label="Terminal status">
      <span className="pane-status-label" role="status">{session.error ? "Terminal issue" : session.opening ? "Opening…" : session.id ? "Session open" : "No session"}</span>
      {!session.error && readyPage && <a href={readyPage} target="_blank" rel="noopener noreferrer" title={readyPage}>Open application</a>}
    </footer>
  </div>;
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/web/src/simple/Terminal.tsx"><ui:paste select="#simple-5d9f52220f-0"/><ui:paste select="#simple-terminal-web-attachment"/></ui:file>

</ui:doc>
