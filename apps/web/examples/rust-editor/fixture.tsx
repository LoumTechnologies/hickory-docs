import { createRoot } from "react-dom/client";
import { flushSync } from "react-dom";
import { RustEditor } from "./Editor";
import { connectEditorRoom, loadEditor, loadPackagedEditorReplica, loadPackagedEditorRoom, openReplica } from "./buffer";
import type { EditorReplica, EditorSnapshot } from "./buffer";

const root = document.querySelector<HTMLElement>("#fixture")!;
const params = new URLSearchParams(location.search);
const mode = params.get("mode");
const usesPreview = mode === "room" && params.has("savedPreview");
const sourceReadStarted = performance.now();
const source = mode === "yjs" || mode === "room" && !usesPreview ? undefined
  : new Uint8Array(await (await fetch("/fixture-source")).arrayBuffer());
const sourceReadMs = performance.now() - sourceReadStarted;
let benchmark: unknown;
let read: (full: boolean) => string | undefined;
let clientID: number | undefined;
let peerCaret: (() => number | undefined) | undefined;
let peerEdit: ((start: number, end: number, text: string) => boolean) | undefined;
let peerSource: (() => string | undefined) | undefined;
let peerUpdates = 0;
let shape: ((...args: Parameters<EditorSnapshot["wrap"]>) => ReturnType<EditorSnapshot["wrap"]>) | undefined;

function roomEndpoint() {
  const endpoint = new URL("/api/ws", params.get("engine") ?? location.href);
  endpoint.protocol = endpoint.protocol === "https:" ? "wss:" : "ws:";
  endpoint.searchParams.set("doc", `doc:${params.get("room")}`);
  return endpoint;
}

if (mode === "native") {
  const native = document.createElement("textarea");
  native.className = "rust-editor-field";
  native.setAttribute("aria-label", "Source editor");
  native.wrap = "off";
  native.spellcheck = false;
  native.readOnly = params.has("readonly");
  native.value = new TextDecoder().decode(source!);
  root.append(native);
  read = () => native.value;
} else if (mode === "yjs") {
  const [{ EditorView }, { Doc }, { Awareness }, { yCollab }, { WsRealtime }] = await Promise.all([
    import("@codemirror/view"), import("yjs"), import("y-protocols/awareness"), import("y-codemirror.next"),
    import("../../src/api/realtime"),
  ]);
  const doc = new Doc();
  const text = doc.getText("source");
  const awareness = new Awareness(doc);
  const endpoint = roomEndpoint();
  const transport = new WsRealtime(endpoint.searchParams.get("doc")!, () => new WebSocket(endpoint));
  transport.bindDoc(doc, awareness);
  await transport.whenSynced();
  const view = new EditorView({
    parent: root, doc: text.toString(),
    extensions: [yCollab(text, awareness), EditorView.contentAttributes.of({ "aria-label": "Source editor" })],
  });
  read = () => text.toString();
  peerCaret = () => {
    const marker = root.querySelector(".cm-ySelectionCaret");
    return marker ? view.posAtDOM(marker) : undefined;
  };
  root.dataset.room = "synced";
  addEventListener("pagehide", () => {
    view.destroy();
    awareness.setLocalState(null);
    transport.close();
    doc.destroy();
  }, { once: true });
} else {
  const bindingsPath = "/fixture-room.js";
  const packaged = params.get("roomAssets");
  const isolatedRoom = mode === "replica-wrap-code" || mode === "replica-history"
    ? await loadPackagedEditorRoom(location.href) : undefined;
  const replica = isolatedRoom ? isolatedRoom.openReplica() : mode !== "room" ? undefined
    : packaged ? await loadPackagedEditorReplica(packaged, source)
    : openReplica(await (await import(/* @vite-ignore */ bindingsPath)).default(), source);
  let peer: EditorReplica | undefined;
  if (isolatedRoom && replica) {
    const other = isolatedRoom.openReplica();
    peer = other;
    other.onUpdate = update => { if (!replica.apply(update)) throw new Error("Room rejected the peer edit."); };
    replica.onUpdate = update => {
      peerUpdates++;
      if (!other.apply(update)) throw new Error("Peer rejected the room edit.");
    };
    peerSource = () => {
      const view = other.snapshot();
      try { return view.read({ start: 0, end: view.length }); }
      finally { view.close(); }
    };
    peerEdit = (start, end, text) => {
      const base = other.snapshot();
      try { return other.replace(base, { start, end }, text); }
      finally { base.close(); }
    };
    if (!peerEdit(0, 0, new TextDecoder().decode(source!))) throw new Error("Could not seed the replica fixture.");
  }
  const runtimeStarted = performance.now();
  const opener = replica ? undefined : await loadEditor(await (await fetch("/fixture-editor.wasm")).arrayBuffer());
  const runtimeMs = performance.now() - runtimeStarted;
  const openStarted = performance.now();
  const buffer = replica ?? opener!(source!);
  const bufferOpenMs = performance.now() - openStarted;
  const app = createRoot(root);
  let closeRoom: (() => void) | undefined;
  const softWrap = mode === "wrap-prose" || mode === "wrap-paragraph" ? "prose"
    : mode === "wrap-code" || mode === "replica-wrap-code" ? "code" : undefined;
  if (softWrap || mode === "benchmark") root.style.width = "100vw";
  const paragraph = mode === "wrap-paragraph" && source
    ? new TextDecoder().decode(source).split("\r\n\r\n", 1)[0] : undefined;
  flushSync(() => app.render(<RustEditor buffer={buffer} readOnly={mode === "room" || params.has("readonly")} softWrap={softWrap}
    proseParagraphs={paragraph ? [{ start: 0, end: paragraph.length }] : undefined} />));
  if (replica && !isolatedRoom) {
    clientID = replica.clientID;
    let admitted = false;
    closeRoom = connectEditorRoom(replica, roomEndpoint(), (state) => {
      if (state === "synced") admitted = replica.promoteSavedPreview();
      root.dataset.room = state === "synced" && !admitted ? "preview-conflict" : state;
      app.render(<RustEditor buffer={buffer} readOnly={!admitted || state === "error"} />);
    });
  }
  read = (full) => {
    const view = buffer.snapshot();
    try {
      return view.read(full ? { start: 0, end: view.length } : view.line(view.lines - 1)!);
    } finally {
      view.close();
    }
  };
  shape = (...args) => {
    const view = buffer.snapshot();
    try { return view.wrap(...args); }
    finally { view.close(); }
  };
  if (mode === "benchmark") {
    await new Promise<void>(resolve => requestAnimationFrame(() => requestAnimationFrame(() => resolve())));
    benchmark = { sourceReadMs, runtimeMs, bufferOpenMs, openFrameMs: performance.now() - openStarted };
  }
  addEventListener("pagehide", () => {
    closeRoom?.();
    app.unmount();
    buffer.close();
    peer?.close();
  }, { once: true });
}

Object.assign(window, { editorFixture: { read, benchmark, clientID, peerCaret, peerEdit, peerSource, peerUpdateCount: () => peerUpdates, shape } });
root.dataset.ready = "true";
