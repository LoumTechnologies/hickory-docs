type EditorExports = WebAssembly.Exports & {
  memory: WebAssembly.Memory;
  hick_editor_wasm_alloc(size: number): number;
  hick_editor_wasm_free(address: number, size: number): void;
  hick_editor_wasm_builder_open?(): number;
  hick_editor_wasm_builder_append?(builder: number, address: number, size: number): boolean;
  hick_editor_wasm_builder_finish?(builder: number): number;
  hick_editor_wasm_builder_close?(builder: number): void;
  hick_editor_wasm_same_text(left: number, right: number): boolean;
  hick_editor_wasm_wrap(snapshot: number, start: number, end: number, advances: number, output: number,
    width: number, indent: number, code: boolean): number;
  hick_editor_wasm_wrap_paragraph(snapshot: number, start: number, end: number, advances: number, output: number,
    width: number, endings: number, count: number): number;
  hick_editor_wasm_code_wrap_offsets?(snapshot: number, start: number, end: number, output: number): number;
  hick_editor_wasm_index_code_line?(snapshot: number, start: number, end: number): number;
  hick_editor_code_wrap_index_open?(data: number, length: number): number;
  hick_editor_wasm_export_code_window?(index: number, start: number, end: number, output: number, capacity: number): number;
  hick_editor_wasm_import_code_window?(snapshot: number, start: number, end: number, packet: number, words: number): number;
  hick_editor_code_wrap_index_close?(index: number): void;
  hick_editor_code_wrap_window_end?(index: number, maximum: number): number;
  hick_editor_wasm_indexed_code_offsets?(index: number, start: number, end: number, output: number): number;
  hick_editor_wasm_wrap_indexed_code?(index: number, start: number, end: number, advances: number, output: number,
    width: number, indent: number): number;
  hick_editor_open(address: number, size: number): number;
  hick_editor_close(buffer: number): void;
  hick_editor_snapshot(buffer: number): number;
  hick_editor_release(snapshot: number): void;
  hick_editor_utf16_length(snapshot: number): number;
  hick_editor_line_count(snapshot: number): number;
  hick_editor_line_at(snapshot: number, offset: number, out: number): number;
  hick_editor_line_utf16(snapshot: number, line: number, out: number): number;
  hick_editor_utf8_range(snapshot: number, start: number, end: number, out: number): number;
  hick_editor_read_utf8(snapshot: number, start: number, end: number, out: number, capacity: number): number;
  hick_editor_replace(buffer: number, snapshot: number, start: number, end: number, input: number, len: number): number;
  hick_editor_wasm_replace_many(buffer: number, snapshot: number, input: number, len: number, count: number): number;
};

type ReplicaExports = EditorExports & {
  hick_editor_replica_open(clientID: number): number;
  hick_editor_replica_open_with_history?(clientID: number): number;
  hick_editor_replica_can_replay_history?(handle: number, backward: boolean): boolean;
  hick_editor_wasm_replay_history?(handle: number, backward: boolean): number;
  hick_editor_replica_close(handle: number): void;
  hick_editor_replica_snapshot(handle: number): number;
  hick_editor_replica_replace(handle: number, snapshot: number, start: number, end: number, data: number, size: number): number;
  hick_editor_replica_replace_joining_history?(handle: number, snapshot: number, start: number, end: number, data: number, size: number): number;
  hick_editor_replica_replace_utf16_many?(handle: number, snapshot: number, data: number, size: number, count: number): number;
  hick_editor_replica_apply(handle: number, data: number, size: number): number;
  hick_editor_wasm_apply_changes(handle: number, data: number, size: number): number;
  hick_editor_replica_vector(handle: number): number;
  hick_editor_replica_diff(handle: number, data: number, size: number): number;
  hick_editor_replica_anchor(handle: number, snapshot: number, offset: number, right: boolean): number;
  hick_editor_replica_resolve(handle: number, data: number, size: number, out: number): number;
  hick_editor_blob_data(blob: number): number;
  hick_editor_blob_len(blob: number): number;
  hick_editor_blob_close(blob: number): void;
};

const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });
export const MAX_WRAP_UNITS = 16_384;
export const MAX_INDEXED_CODE_UNITS = 262_144;

export async function loadEditor(wasm: BufferSource) {
  const { instance, module } = await WebAssembly.instantiate(wasm);
  return bufferOpener(instance.exports as EditorExports, module);
}

function bufferOpener(api: EditorExports, runtime?: CodeWrapRuntime) {
  return Object.assign((source: Uint8Array) => EditorBuffer.open(api, source, runtime), {
    incremental: (source: Uint8Array, cancelled: () => boolean) =>
      EditorBuffer.openIncrementally(api, source, cancelled, runtime),
  });
}

export function openReplica(exports: WebAssembly.Exports, savedPreview?: Uint8Array, bindingsURL?: string): EditorReplica {
  const api = exports as ReplicaExports;
  if (!api.hick_editor_replica_open) throw new Error("Build the editor with the collaboration feature to open a room.");
  if (savedPreview !== undefined && (!api.hick_editor_wasm_same_text || !api.hick_editor_wasm_apply_changes)) {
    throw new Error("Rebuild the Rust room assets to open a saved preview.");
  }
  return new EditorReplica(api, savedPreview, bindingsURL);
}

export async function loadPackagedEditorReplica(base: string | URL, savedPreview?: Uint8Array): Promise<EditorReplica> {
  const runtime = await loadPackagedEditorRoom(base);
  return runtime.openReplica(savedPreview);
}

export async function loadPackagedEditorRoom(base: string | URL) {
  const address = new URL("hick_editor_room.json", base);
  const response = await fetch(address, { cache: "no-cache" });
  if (!response.ok) throw new Error("This browser build does not provide Rust rooms.");
  const manifest: { version?: unknown; module?: unknown } | null = await response.json();
  if (manifest?.version !== 1 || typeof manifest.module !== "string"
    || !/^(?:hick_editor_room|assets\/hick_editor_room-[0-9a-f]{20})\/hick_editor\.js$/.test(manifest.module)) {
    throw new Error("The Rust room asset manifest is incompatible.");
  }
  const bindingsURL = new URL(manifest.module, address).href;
  const module = await import(/* @vite-ignore */ bindingsURL);
  const exports = await module.default() as ReplicaExports;
  return {
    openReplica: (savedPreview?: Uint8Array) => openReplica(exports, savedPreview, bindingsURL),
    openBuffer: bufferOpener(exports, bindingsURL),
  };
}

class Memory {
  constructor(readonly api: EditorExports, readonly codeWrapRuntime?: CodeWrapRuntime) {}

  using<T>(size: number, fn: (pointer: number) => T): T {
    if (size === 0) return fn(0);
    const pointer = this.api.hick_editor_wasm_alloc(size) >>> 0;
    if (pointer === 0) throw new Error("The editor could not allocate a transfer buffer.");
    try {
      return fn(pointer);
    } finally {
      this.api.hick_editor_wasm_free(pointer, size);
    }
  }

  write<T>(bytes: Uint8Array, fn: (pointer: number, size: number) => T): T {
    return this.using(bytes.length, (pointer) => {
      this.bytes(pointer, bytes.length).set(bytes);
      return fn(pointer, bytes.length);
    });
  }

  bytes(pointer: number, size: number): Uint8Array {
    return new Uint8Array(this.api.memory.buffer, pointer, size);
  }

  out<T>(size: number, fill: (pointer: number) => number, read: (view: DataView) => T): T | undefined {
    return this.using(size, (pointer) => {
      if (fill(pointer) !== 0) return undefined;
      return read(new DataView(this.api.memory.buffer, pointer, size));
    });
  }

  range(fill: (pointer: number) => number): Span | undefined {
    return this.out(8, fill, (view) => ({ start: view.getUint32(0, true), end: view.getUint32(4, true) }));
  }
}

export interface Span {
  start: number;
  end: number;
}

/** Exact source coordinates and the continuation indent in CSS pixels. */
export interface WrappedRow extends Span { next: number; indent: number }
type CodeWrapRuntime = WebAssembly.Module | string;
export type CodeWrapWorkerRequest =
  | { kind: "open"; runtime: CodeWrapRuntime; byteLength: number }
  | { kind: "append"; bytes: Uint8Array }
  | { kind: "finish" }
  | { kind: "window"; range: Span };
export type CodeWrapWorkerReply =
  | { kind: "ready" }
  | { kind: "error" }
  | { kind: "window"; range: Span; packet?: Uint32Array };
export interface CodeWrapWorker {
  request(range: Span): void;
  close(): void;
}
export interface IndexedCodeLine {
  windowEnd(maximum: number): number | undefined;
  offsets(range: Span): Uint32Array | undefined;
  owns(source: EditorSnapshot): boolean;
  wrap(range: Span, advances: number, output: number, width: number, indent: number): number;
  close(): void;
}

export interface SourceReplacement extends Span { text: string }

function packedReplacements<T>(memory: Memory, edits: readonly SourceReplacement[],
                               apply: (input: number, size: number) => T): T | undefined {
  if (!edits.length) return;
  const texts = new Map<string, { bytes: Uint8Array; offset: number }>();
  let payload = 0;
  for (const edit of edits) {
    if (!validRange(edit) || /[\uD800-\uDFFF]/u.test(edit.text)) return;
    if (!texts.has(edit.text)) {
      const bytes = encoder.encode(edit.text);
      texts.set(edit.text, { bytes, offset: payload });
      payload += bytes.length;
    }
  }
  const table = 16 * edits.length;
  if (table + payload > 0x7fffffff) return;
  return memory.using(table + payload, pointer => {
    const packet = memory.bytes(pointer, table + payload);
    const view = new DataView(packet.buffer, packet.byteOffset, table);
    for (const [index, edit] of edits.entries()) {
      const text = texts.get(edit.text)!;
      const fields = [edit.start, edit.end, text.offset, text.bytes.length];
      for (const [field, value] of fields.entries()) view.setUint32(16 * index + 4 * field, value, true);
    }
    for (const { bytes, offset } of texts.values()) packet.set(bytes, table + offset);
    return apply(pointer, table + payload);
  });
}

export class EditorBuffer {
  private handle: number;
  private readonly memory: Memory;

  private constructor(memory: Memory, handle: number) {
    this.memory = memory;
    this.handle = handle >>> 0;
    if (!this.handle) throw new Error("The editor requires valid UTF-8 source.");
  }

  static open(api: EditorExports, source: Uint8Array, runtime?: CodeWrapRuntime) {
    const memory = new Memory(api, runtime);
    return new EditorBuffer(memory, memory.write(source, (pointer, size) => api.hick_editor_open(pointer, size)));
  }

  static async openIncrementally(api: EditorExports, source: Uint8Array, cancelled: () => boolean,
                                 runtime?: CodeWrapRuntime) {
    const { hick_editor_wasm_builder_open: open, hick_editor_wasm_builder_append: append,
      hick_editor_wasm_builder_finish: finish, hick_editor_wasm_builder_close: close } = api;
    if (cancelled()) return;
    if (!open || !append || !finish || !close) return EditorBuffer.open(api, source, runtime);
    const memory = new Memory(api, runtime);
    const builder = open() >>> 0;
    if (!builder) throw new Error("The editor could not allocate a source builder.");
    const chunkBytes = 128 * 1024;
    let ownsBuilder = true;
    try {
      let deadline = performance.now() + 4;
      for (let start = 0; start < source.length;) {
        let end = Math.min(source.length, start + chunkBytes);
        // Stop before a split scalar. Keep a minimum of one byte so malformed
        // input still reaches Rust's validator.
        while (end > start + 1 && (source[end] & 0xc0) === 0x80) end--;
        if (!memory.write(source.subarray(start, end), (pointer, size) => append(builder, pointer, size))) {
          throw new Error("The editor requires valid UTF-8 source.");
        }
        start = end;
        if (start < source.length && performance.now() >= deadline) {
          await new Promise<void>(resolve => setTimeout(resolve, 0));
          if (cancelled()) return;
          deadline = performance.now() + 4;
        }
      }
      ownsBuilder = false;
      return new EditorBuffer(memory, finish(builder));
    } finally {
      if (ownsBuilder) close(builder);
    }
  }

  snapshot(): EditorSnapshot {
    const handle = this.memory.api.hick_editor_snapshot(this.handle) >>> 0;
    if (!handle) throw new Error("The editor document is closed.");
    return new EditorSnapshot(this.memory, handle);
  }

  replace(snapshot: EditorSnapshot, range: Span, text: string): boolean {
    // TextEncoder substitutes lone surrogates. Refuse that lossy edit.
    if (!snapshot.ownedBy(this.memory) || /[\uD800-\uDFFF]/u.test(text) || !validRange(range)) return false;
    return this.memory.write(encoder.encode(text), (input, size) =>
      this.memory.api.hick_editor_replace(this.handle, snapshot.handle, range.start, range.end, input, size) === 0,
    );
  }

  replaceMany(snapshot: EditorSnapshot, edits: readonly SourceReplacement[]): boolean {
    const send = this.memory.api.hick_editor_wasm_replace_many;
    if (!send || !snapshot.ownedBy(this.memory)) return false;
    return packedReplacements(this.memory, edits,
      (input, size) => send(this.handle, snapshot.handle, input, size, edits.length)) === 0;
  }

  close(): void {
    this.memory.api.hick_editor_close(this.handle);
    this.handle = 0;
  }
}

export class EditorSnapshot {
  constructor(private readonly memory: Memory, private pointer: number) {}

  get handle(): number { return this.pointer; }

  ownedBy(memory: Memory): boolean { return this.memory === memory && this.pointer !== 0; }

  get length(): number { return this.memory.api.hick_editor_utf16_length(this.handle) >>> 0; }
  get lines(): number { return this.memory.api.hick_editor_line_count(this.handle) >>> 0; }

  line(index: number): Span | undefined {
    return this.memory.range((out) => this.memory.api.hick_editor_line_utf16(this.handle, index, out));
  }

  lineAt(offset: number): number | undefined {
    return this.memory.out(4, (out) => this.memory.api.hick_editor_line_at(this.handle, offset, out),
      (view) => view.getUint32(0, true));
  }

  read(range: Span): string | undefined {
    return this.withBytes(range, bytes => decoder.decode(bytes));
  }

  private byteRange(range: Span): Span | undefined {
    if (!validRange(range)) return undefined;
    const api = this.memory.api;
    return this.memory.range((out) => api.hick_editor_utf8_range(this.handle, range.start, range.end, out));
  }

  private withBytes<T>(range: Span, read: (bytes: Uint8Array) => T): T | undefined {
    const bytes = this.byteRange(range);
    if (!bytes) return undefined;
    return this.memory.using(bytes.end - bytes.start, (out) => {
      if (this.memory.api.hick_editor_read_utf8(this.handle, bytes.start, bytes.end, out, bytes.end - bytes.start) !== 0) {
        return undefined;
      }
      return read(this.memory.bytes(out, bytes.end - bytes.start));
    });
  }

  /**
   * Measure one paragraph or code line with cumulative CSS-pixel advances.
   * Supply one advance per UTF-16 boundary plus the initial zero. Inside a
   * surrogate pair, repeat the preceding advance. Widths must be nondecreasing.
   */
  wrap(range: Span, options: { width: number; kind: "prose" | "code"; indent?: number;
    softEndings?: readonly number[]; indexedCode?: IndexedCodeLine },
    measure: (source: string) => ArrayLike<number>): WrappedRow[] | undefined {
    const wrap = this.memory.api.hick_editor_wasm_wrap;
    const { start, end } = range;
    if (!wrap || !this.handle || !validRange({ start, end }) || end - start > MAX_WRAP_UNITS) return undefined;
    const index = options.indexedCode;
    if (index && (options.kind !== "code" || options.softEndings?.length || !index.owns(this))) return undefined;
    const units = (value: number) => Math.round(value * 64);
    const validUnits = (value: number) => Number.isInteger(value) && value >= 0 && value <= 0xffffffff;
    const width = units(options.width);
    const indent = units(options.indent ?? 0);
    if (!validUnits(width) || !width || !validUnits(indent) || indent >= width) return undefined;
    let source = this.read({ start, end });
    if (source === undefined) return undefined;
    const endings = options.softEndings ?? [];
    const wrapParagraph = this.memory.api.hick_editor_wasm_wrap_paragraph;
    const endingPacket = new Uint8Array(endings.length * 4);
    if (endings.length) {
      if (!wrapParagraph || options.kind !== "prose" || endings.length > source.length) return undefined;
      const view = new DataView(endingPacket.buffer);
      let consumed = 0;
      const pieces: string[] = [];
      for (const [index, absolute] of endings.entries()) {
        const offset = absolute - start;
        if (!Number.isInteger(offset) || offset < consumed || offset >= source.length) return undefined;
        const ending = source.startsWith("\r\n", offset) ? 2 : source[offset] === "\n"
          && source[offset - 1] !== "\r" ? 1 : 0;
        if (!ending) return undefined;
        pieces.push(source.slice(consumed, offset), " ");
        consumed = offset + ending;
        view.setUint32(index * 4, absolute, true);
      }
      source = pieces.join("") + source.slice(consumed);
    }
    const advances = measure(source);
    const entries = source.length + 1;
    if (!this.handle || advances.length !== entries || advances[0] !== 0) return undefined;
    const packet = new Uint8Array(entries * 4);
    const prefix = new DataView(packet.buffer);
    let previous = 0;
    for (let index = 0; index < entries; index++) {
      const advance = units(advances[index]);
      if (!validUnits(advance) || advance < previous) return undefined;
      prefix.setUint32(index * 4, advance, true);
      previous = advance;
    }
    if (!this.handle) return undefined;
    return this.memory.write(packet, (input) => this.memory.write(endingPacket, (soft) => {
      return this.memory.using(entries * 16, (output) => {
        const count = index ? index.wrap(range, input, output, width, indent) : soft
          ? wrapParagraph(this.handle, start, end, input, output, width, soft, endings.length)
          : wrap(this.handle, start, end, input, output, width, indent, options.kind === "code");
        if (count < 0 || count > entries) return undefined;
        const rows = new DataView(this.memory.api.memory.buffer, output, count * 16);
        const origin = index ? start : 0;
        return Array.from({ length: count }, (_, index) => {
          const offset = index * 16;
          return { start: origin + rows.getUint32(offset, true), end: origin + rows.getUint32(offset + 4, true),
            next: origin + rows.getUint32(offset + 8, true), indent: rows.getUint32(offset + 12, true) / 64 };
        });
      });
    }));
  }

  codeWrapOffsets(range: Span): Uint32Array | undefined {
    const offsets = this.memory.api.hick_editor_wasm_code_wrap_offsets;
    const { start, end } = range;
    if (!offsets || !this.handle || !validRange(range) || end - start > MAX_WRAP_UNITS) return undefined;
    return readWrapOffsets(this.memory, end - start, output => offsets(this.handle, start, end, output));
  }

  indexCodeLine(range: Span): IndexedCodeLine | undefined {
    const open = this.memory.api.hick_editor_wasm_index_code_line;
    if (!open || !this.memory.api.hick_editor_code_wrap_index_close || !this.handle || !validRange(range)) return;
    return this.ownCodeIndex(range, open(this.handle, range.start, range.end));
  }

  importCodeWindow(range: Span, packet: Uint32Array): IndexedCodeLine | undefined {
    const open = this.memory.api.hick_editor_wasm_import_code_window;
    if (!open || !this.memory.api.hick_editor_code_wrap_index_close || !this.handle || !validRange(range)) return;
    const bytes = new Uint8Array(packet.buffer, packet.byteOffset, packet.byteLength);
    return this.ownCodeIndex(range, this.memory.write(bytes, pointer =>
      open(this.handle, range.start, range.end, pointer, packet.length)));
  }

  private ownCodeIndex({ start, end }: Span, opened: number): IndexedCodeLine | undefined {
    const api = this.memory.api;
    const close = api.hick_editor_code_wrap_index_close;
    const windowEnd = api.hick_editor_code_wrap_window_end, offsets = api.hick_editor_wasm_indexed_code_offsets;
    const wrap = api.hick_editor_wasm_wrap_indexed_code;
    if (!opened || !close) return;
    if (!windowEnd || !offsets || !wrap) { close(opened); return; }
    let handle = opened;
    const ownsWindow = (window: Span) => !!handle && validRange(window) && window.start >= start
      && window.end <= end && window.end - window.start <= MAX_WRAP_UNITS;
    return {
      windowEnd(maximum) {
        if (!handle || !Number.isSafeInteger(maximum) || maximum <= start) return undefined;
        const boundary = windowEnd(handle, Math.min(end, maximum) - start);
        return boundary > 0 ? start + boundary : undefined;
      },
      offsets: window => ownsWindow(window) ? readWrapOffsets(this.memory, window.end - window.start,
        output => offsets(handle, window.start - start, window.end - start, output)) : undefined,
      owns: source => !!handle && source === this,
      wrap: (window, advances, output, width, indent) => ownsWindow(window)
        ? wrap(handle, window.start - start, window.end - start, advances, output, width, indent) : -1,
      close() {
        if (handle) close(handle);
        handle = 0;
      },
    };
  }

  startCodeWrapWorker(reply: (range: Span, packet?: Uint32Array) => void): CodeWrapWorker | undefined {
    const { api, codeWrapRuntime: runtime } = this.memory;
    if (!runtime || !api.hick_editor_code_wrap_index_open || !api.hick_editor_wasm_export_code_window
      || !api.hick_editor_wasm_import_code_window || !api.hick_editor_code_wrap_index_close) return;
    const length = this.length;
    const bytes = this.byteRange({ start: 0, end: length });
    if (!bytes) return;
    let worker: Worker;
    try { worker = new Worker(new URL("./code-wrap-worker.ts", import.meta.url), { type: "module" }); }
    catch { return; }
    let closed = false, ready = false;
    let requested: Span | undefined;
    const close = () => { closed = true; worker.terminate(); };
    const send = (message: CodeWrapWorkerRequest, transfer: Transferable[] = []) => worker.postMessage(message, transfer);
    worker.onerror = event => { event.preventDefault(); close(); };
    worker.onmessage = ({ data }: MessageEvent<CodeWrapWorkerReply>) => {
      if (closed) return;
      if (data.kind === "error") close();
      else if (data.kind === "ready") {
        ready = true;
        if (requested) send({ kind: "window", range: requested });
      } else reply(data.range, data.packet);
    };
    const copySource = async () => {
      send({ kind: "open", runtime, byteLength: bytes.end - bytes.start });
      for (let start = 0; start < length;) {
        // Yield between rope reads. Transfer each chunk instead of cloning a whole document string.
        await new Promise<void>(resolve => setTimeout(resolve, 0));
        if (closed || !this.handle) { close(); return; }
        let end = Math.min(length, start + 65_536);
        if (this.lineAt(end) === undefined) end--;
        const part = this.withBytes({ start, end }, source => source.slice());
        if (!part) { close(); return; }
        send({ kind: "append", bytes: part }, [part.buffer]);
        start = end;
      }
      send({ kind: "finish" });
    };
    void copySource().catch(close);
    return {
      request(range) {
        if (closed) return;
        requested = range;
        if (ready) send({ kind: "window", range });
      },
      close,
    };
  }

  close(): void {
    this.memory.api.hick_editor_release(this.pointer);
    this.pointer = 0;
  }
}

function readWrapOffsets(memory: Memory, units: number, measure: (output: number) => number): Uint32Array | undefined {
  return memory.using((units + 1) * 4, (output) => {
    const count = measure(output);
    if (count < 0 || count > units) return undefined;
    return new Uint32Array(memory.api.memory.buffer, output, count).slice();
  });
}

function validRange(range: Span): boolean {
  return Number.isSafeInteger(range.start) && Number.isSafeInteger(range.end)
    && range.start >= 0 && range.end >= range.start && range.end <= 0xffffffff;
}

type TrackPosition = (offset: number, right?: boolean) => () => number | undefined;

export function offsetAfterEdit(offset: number, { start, end, text }: SourceReplacement, right: boolean): number {
  if (offset < start || offset === start && !right) return offset;
  if (offset >= end) return offset + text.length - (end - start);
  return start + (right ? text.length : 0);
}

export interface EditorDocument {
  snapshot(): EditorSnapshot;
  replace(snapshot: EditorSnapshot, range: Span, text: string): boolean;
  replaceMany?(snapshot: EditorSnapshot, edits: readonly SourceReplacement[]): boolean;
  localHistory?: {
    canReplay(backward: boolean): boolean;
    replay(backward: boolean): readonly SourceReplacement[] | undefined;
    replaceJoining?(snapshot: EditorSnapshot, range: Span, text: string): boolean;
  };
  initialCaret?(): number;
  observeRemote?(listener: (track: TrackPosition) => () => void): () => void;
  deferRemote?(deferred: boolean): void;
  publishCaret?(snapshot: EditorSnapshot, offset: number | undefined): void;
  remoteCarets?(): { client: number; offset: number }[];
  observeCarets?(listener: () => void): () => void;
}

export class EditorReplica implements EditorDocument {
  private handle: number;
  private readonly memory: Memory;
  private preview?: EditorBuffer;
  private readonly remote = new Set<(track: TrackPosition) => () => void>();
  private readonly sourceEdits = new Set<(edits: readonly SourceReplacement[]) => void>();
  private deferred = false;
  private deferredUpdates: Uint8Array[] = [];
  readonly clientID: number;
  readonly localHistory?: EditorDocument["localHistory"];
  private carets = new Map<number, Uint8Array>();
  private resolvedCarets?: { client: number; offset: number }[];
  private localCaret?: { snapshot: EditorSnapshot; offset: number; publish: NonNullable<EditorReplica["onCaret"]> };
  private caretListeners = new Set<() => void>();
  onCaret?: (anchor: Uint8Array | undefined) => void;
  onUpdate?: (update: Uint8Array) => void;
  onInvalidUpdate?: () => void;

  constructor(private readonly api: ReplicaExports, savedPreview?: Uint8Array, bindingsURL?: string) {
    this.memory = new Memory(api, bindingsURL);
    if (savedPreview !== undefined) this.preview = EditorBuffer.open(api, savedPreview, bindingsURL);
    const [clientID] = crypto.getRandomValues(new Uint32Array(1));
    this.clientID = clientID;
    const open = api.hick_editor_replica_open_with_history;
    const canReplay = api.hick_editor_replica_can_replay_history;
    const replay = api.hick_editor_wasm_replay_history;
    if (open && canReplay && replay) {
      this.handle = open(clientID) >>> 0;
      this.localHistory = {
        canReplay: backward => Boolean(this.handle && !this.preview && canReplay(this.handle, backward)),
        replay: backward => {
          if (!this.localHistory?.canReplay(backward) || this.deferred) return;
          const bytes = this.blob(replay(this.handle, backward));
          if (!bytes || bytes.length < 4) { this.onInvalidUpdate?.(); return; }
          const end = 4 + new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(0, true);
          const edits = end <= bytes.length ? this.readChanges(bytes.subarray(end)) : undefined;
          if (!edits) { this.onInvalidUpdate?.(); return; }
          this.publishLocalUpdate(bytes.subarray(4, end));
          if (this.carets.size) this.notifyCarets();
          return edits;
        },
      };
      if (api.hick_editor_replica_replace_joining_history) {
        this.localHistory.replaceJoining = (snapshot, range, text) => this.replace(snapshot, range, text, true);
      }
    } else this.handle = api.hick_editor_replica_open(clientID) >>> 0;
  }

  private blob(pointer: number): Uint8Array | undefined {
    if (!pointer) return undefined;
    try {
      return this.memory.bytes(this.api.hick_editor_blob_data(pointer) >>> 0, this.api.hick_editor_blob_len(pointer) >>> 0).slice();
    } finally {
      this.api.hick_editor_blob_close(pointer);
    }
  }

  snapshot(): EditorSnapshot {
    return this.preview?.snapshot() ?? this.roomSnapshot();
  }

  private roomSnapshot(): EditorSnapshot {
    const pointer = this.api.hick_editor_replica_snapshot(this.handle) >>> 0;
    if (!pointer) throw new Error("The collaborative editor is closed.");
    return new EditorSnapshot(this.memory, pointer);
  }

  // Call after the first room sync and while the host's saved-source lease
  // still holds. Keeping the same bytes makes every viewport anchor exact.
  promoteSavedPreview(): boolean {
    const preview = this.preview;
    if (!preview) return this.handle !== 0;
    const saved = preview.snapshot();
    const live = this.roomSnapshot();
    try {
      if (!this.api.hick_editor_wasm_same_text(saved.handle, live.handle)) return false;
      const repaint = Array.from(this.remote, listener => listener(offset => () => offset));
      this.preview = undefined;
      preview.close();
      for (const refresh of repaint) refresh();
      this.notifyCarets();
      return true;
    } finally {
      saved.close();
      live.close();
    }
  }

  replace(snapshot: EditorSnapshot, range: Span, text: string, joining = false): boolean {
    const send = joining ? this.api.hick_editor_replica_replace_joining_history : this.api.hick_editor_replica_replace;
    if (!send || this.preview || !snapshot.ownedBy(this.memory) || /[\uD800-\uDFFF]/u.test(text) || !validRange(range)) return false;
    const update = this.memory.write(encoder.encode(text), (input, size) => this.blob(
      send(this.handle, snapshot.handle, range.start, range.end, input, size),
    ));
    return this.publishLocalUpdate(update);
  }

  replaceMany(snapshot: EditorSnapshot, edits: readonly SourceReplacement[]): boolean {
    const send = this.api.hick_editor_replica_replace_utf16_many;
    if (this.preview || !send || !snapshot.ownedBy(this.memory)) return false;
    const update = packedReplacements(this.memory, edits,
      (input, size) => this.blob(send(this.handle, snapshot.handle, input, size, edits.length)));
    return this.publishLocalUpdate(update);
  }

  private publishLocalUpdate(update: Uint8Array | undefined): boolean {
    if (!update) return false;
    if (update.length) {
      this.resolvedCarets = undefined;
      this.onUpdate?.(update);
    }
    return true;
  }

  vector(): Uint8Array | undefined { return this.blob(this.api.hick_editor_replica_vector(this.handle)); }

  diff(vector: Uint8Array): Uint8Array | undefined {
    return this.memory.write(vector, (input, size) => this.blob(this.api.hick_editor_replica_diff(this.handle, input, size)));
  }

  observeRemote(listener: (track: TrackPosition) => () => void): () => void {
    this.remote.add(listener);
    return () => this.remote.delete(listener);
  }

  observeRemoteEdits(listener: (edits: readonly SourceReplacement[]) => void): () => void {
    if (!this.api.hick_editor_wasm_apply_changes) throw new Error("Rebuild the Rust room assets to observe source edits.");
    this.sourceEdits.add(listener);
    return () => this.sourceEdits.delete(listener);
  }

  private applyAndReadEdits(update: Uint8Array): SourceReplacement[] | undefined {
    const bytes = this.memory.write(update, (input, size) =>
      this.blob(this.api.hick_editor_wasm_apply_changes(this.handle, input, size)));
    return bytes && this.readChanges(bytes);
  }

  private readChanges(bytes: Uint8Array): SourceReplacement[] | undefined {
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const edits: SourceReplacement[] = [];
    for (let offset = 0; offset < bytes.length;) {
      if (bytes.length - offset < 12) return;
      const start = view.getUint32(offset, true);
      const end = view.getUint32(offset + 4, true);
      const size = view.getUint32(offset + 8, true);
      offset += 12;
      if (start > end || size > bytes.length - offset) return;
      edits.push({ start, end, text: decoder.decode(bytes.subarray(offset, offset + size)) });
      offset += size;
    }
    return edits;
  }

  private anchor(snapshot: EditorSnapshot, offset: number, right: boolean): Uint8Array | undefined {
    if (!snapshot.ownedBy(this.memory) || !validRange({ start: offset, end: offset })) return undefined;
    return this.blob(this.api.hick_editor_replica_anchor(this.handle, snapshot.handle, offset, right));
  }

  private resolve(anchor: Uint8Array): number | undefined {
    return this.memory.write(anchor, (input, size) => this.memory.out(4,
      (out) => this.api.hick_editor_replica_resolve(this.handle, input, size, out), (view) => view.getUint32(0, true)));
  }

  publishCaret(snapshot: EditorSnapshot, offset: number | undefined): void {
    const publish = this.onCaret;
    if (this.preview || !publish) return;
    const previous = this.localCaret;
    if (offset !== undefined && previous?.snapshot === snapshot && previous.offset === offset && previous.publish === publish) return;
    const anchor = offset === undefined ? undefined : this.anchor(snapshot, offset, true);
    this.localCaret = anchor && offset !== undefined ? { snapshot, offset, publish } : undefined;
    publish(anchor);
  }

  updateCarets(carets: Map<number, Uint8Array>): void {
    this.carets = carets;
    this.resolvedCarets = undefined;
    this.notifyCarets();
  }

  remoteCarets(): { client: number; offset: number }[] {
    if (this.preview) return [];
    if (this.resolvedCarets) return this.resolvedCarets;
    const visible = [];
    for (const [client, anchor] of this.carets) {
      const offset = this.resolve(anchor);
      if (offset !== undefined) visible.push({ client, offset });
    }
    this.resolvedCarets = visible;
    return visible;
  }

  observeCarets(listener: () => void): () => void {
    this.caretListeners.add(listener);
    return () => this.caretListeners.delete(listener);
  }

  private notifyCarets(): void {
    for (const listener of this.caretListeners) listener();
  }

  deferRemote(deferred: boolean): void {
    if (this.preview) return;
    this.deferred = deferred;
    if (!deferred) {
      for (const update of this.deferredUpdates.splice(0)) if (!this.apply(update)) break;
    }
  }

  apply(update: Uint8Array): boolean {
    if (!this.handle) return false;
    if (this.deferred) {
      this.deferredUpdates.push(update.slice());
      return true;
    }
    const visible = !this.preview;
    const before = visible && this.remote.size && !this.sourceEdits.size ? this.roomSnapshot() : undefined;
    try {
      const readEdits = visible && (this.sourceEdits.size > 0 || (before?.length ?? 0) > 0)
        && Boolean(this.api.hick_editor_wasm_apply_changes);
      let edits: SourceReplacement[] | undefined;
      const track: TrackPosition = readEdits
        ? (offset, right = true) => () => edits?.reduce((at, edit) => offsetAfterEdit(at, edit, right), offset)
        : (offset, right = true) => {
          const anchor = before && this.anchor(before, offset, right);
          return () => anchor && this.resolve(anchor);
        };
      const refresh = visible ? Array.from(this.remote, listener => listener(track)) : [];
      let result: number;
      if (readEdits) {
        edits = this.applyAndReadEdits(update);
        result = edits ? Number(edits.length !== 0) : -1;
      } else {
        result = this.memory.write(update, (input, size) => this.api.hick_editor_replica_apply(this.handle, input, size));
      }
      if (result >= 0) this.resolvedCarets = undefined;
      if (result > 0) {
        if (edits) for (const listener of this.sourceEdits) listener(edits);
        for (const listener of refresh) listener();
      }
      if (result >= 0 && visible && this.carets.size) this.notifyCarets();
      if (result < 0) this.onInvalidUpdate?.();
      return result >= 0;
    } finally {
      before?.close();
    }
  }

  close(): void {
    this.preview?.close();
    this.preview = undefined;
    this.api.hick_editor_replica_close(this.handle);
    this.handle = 0;
    this.deferredUpdates = [];
    this.remote.clear();
    this.sourceEdits.clear();
    this.onUpdate = undefined;
    this.onInvalidUpdate = undefined;
    this.onCaret = undefined;
    this.localCaret = undefined;
    this.resolvedCarets = undefined;
    this.caretListeners.clear();
    this.carets.clear();
  }
}
import * as encoding from "lib0/encoding";
import * as decoding from "lib0/decoding";
import { messageYjsSyncStep1, messageYjsSyncStep2, messageYjsUpdate } from "y-protocols/sync";
import { Awareness, applyAwarenessUpdate, encodeAwarenessUpdate, removeAwarenessStates } from "y-protocols/awareness";
import { createRelativePositionFromJSON, decodeRelativePosition, Doc, encodeRelativePosition } from "yjs";

function yjsCaret(state: Record<string, unknown>): Uint8Array | undefined {
  const cursor = state.cursor;
  if (!cursor || typeof cursor !== "object" || !("head" in cursor)) return;
  const head = cursor.head;
  if (!head || typeof head !== "object") return;
  const { item, tname, type, assoc } = head as Record<string, unknown>;
  if (type != null || tname != null && tname !== "source") return;
  const affinity = typeof assoc === "number" && assoc < 0 ? -1 : 0;
  if (item == null) {
    if (tname !== "source") return;
    return encodeRelativePosition(createRelativePositionFromJSON({ tname, assoc: affinity }));
  }
  if (typeof item !== "object") return;
  const { client, clock } = item as Record<string, unknown>;
  if (typeof client !== "number" || !Number.isSafeInteger(client) || client < 0
      || typeof clock !== "number" || !Number.isInteger(clock) || clock < 0 || clock > 0xffffffff) return;
  return encodeRelativePosition(createRelativePositionFromJSON({ item: { client, clock }, assoc: affinity }));
}

export function connectEditorRoom(replica: EditorReplica, endpoint: URL,
                                  status: (state: "connecting" | "synced" | "offline" | "error") => void,
                                  current: () => boolean = () => true): () => void {
  let active: WebSocket | undefined;
  let timer: ReturnType<typeof setTimeout> | undefined;
  let probe: ReturnType<typeof setTimeout> | undefined;
  let deadline: ReturnType<typeof setTimeout> | undefined;
  let closed = false;
  let hasLocalEdits = false;
  const presenceDoc = new Doc();
  presenceDoc.clientID = replica.clientID;
  const awareness = new Awareness(presenceDoc);
  let lastCaret = "";
  let admitted = false;
  const field = "hickoryRustCaret";

  function sendAwareness() {
    if (!current() || !admitted || active?.readyState !== WebSocket.OPEN) return;
    const message = encoding.createEncoder();
    encoding.writeUint8(message, 0);
    encoding.writeVarUint(message, 1);
    encoding.writeVarUint8Array(message, encodeAwarenessUpdate(awareness, [replica.clientID]));
    active.send(encoding.toUint8Array(message));
  }
  awareness.on("update", ({ added, updated, removed }: { added: number[]; updated: number[]; removed: number[] }, origin: unknown) => {
    if (origin === "local" && [...added, ...updated, ...removed].includes(replica.clientID)) sendAwareness();
  });
  awareness.on("change", () => {
    const carets = new Map<number, Uint8Array>();
    for (const [client, state] of awareness.getStates()) {
      if (client === replica.clientID) continue;
      const bytes: unknown = state[field];
      const caret = Array.isArray(bytes) && bytes.length > 0 && bytes.length <= 64
        && bytes.every((byte) => Number.isInteger(byte) && byte >= 0 && byte <= 255)
        ? Uint8Array.from(bytes) : yjsCaret(state);
      if (caret) carets.set(client, caret);
    }
    replica.updateCarets(carets);
  });
  replica.onCaret = (anchor) => {
    const value = anchor ? Array.from(anchor) : null;
    const key = JSON.stringify(value);
    if (key === lastCaret) return;
    lastCaret = key;
    const point = anchor ? decodeRelativePosition(anchor) : null;
    awareness.setLocalState({ [field]: value, cursor: point && { anchor: point, head: point } });
  };
  const send = (kind: number, payload: Uint8Array | undefined) => {
    if (!current() || !payload || active?.readyState !== WebSocket.OPEN) return;
    const message = encoding.createEncoder();
    encoding.writeUint8(message, 0); // Hickory's Yjs channel
    encoding.writeVarUint(message, 0); // Yjs sync envelope
    encoding.writeVarUint(message, kind);
    encoding.writeVarUint8Array(message, payload);
    active.send(encoding.toUint8Array(message));
  };
  replica.onUpdate = (update) => {
    hasLocalEdits = true;
    send(messageYjsUpdate, update);
  };
  replica.onInvalidUpdate = fail;

  function expectSync(socket: WebSocket, milliseconds: number) {
    clearTimeout(deadline);
    deadline = setTimeout(() => disconnected(socket), milliseconds);
  }

  function nextProbe(socket: WebSocket) {
    clearTimeout(probe);
    probe = setTimeout(() => {
      if (socket !== active) return;
      if (!current()) { fail(); return; }
      expectSync(socket, 5_000);
      send(messageYjsSyncStep1, replica.vector());
    }, 12_000);
  }

  function disconnected(socket: WebSocket) {
    if (socket !== active) return;
    active = undefined;
    admitted = false;
    clearTimeout(probe);
    clearTimeout(deadline);
    socket.close();
    removeAwarenessStates(awareness, Array.from(awareness.getStates().keys()).filter((client) => client !== replica.clientID), socket);
    status("offline");
    if (!closed) timer = setTimeout(connect, 1_000);
  }

  function connect() {
    if (closed) return;
    if (!current()) { fail(); return; }
    status("connecting");
    if (closed) return;
    const socket = new WebSocket(endpoint);
    active = socket;
    socket.binaryType = "arraybuffer";
    expectSync(socket, 8_000);
    socket.onopen = () => {
      if (socket === active) send(messageYjsSyncStep1, replica.vector());
    };
    socket.onmessage = (event) => {
      if (socket !== active || !(event.data instanceof ArrayBuffer)) return;
      if (!current()) { fail(); return; }
      const frame = new Uint8Array(event.data);
      if (frame[0] !== 0) return;
      try {
        const decoder = decoding.createDecoder(frame.subarray(1));
        while (decoding.hasContent(decoder)) {
          const envelope = decoding.readVarUint(decoder);
          if (envelope === 1) {
            applyAwarenessUpdate(awareness, decoding.readVarUint8Array(decoder), socket);
            continue;
          }
          if (envelope !== 0) return;
          const kind = decoding.readVarUint(decoder);
          const payload = decoding.readVarUint8Array(decoder);
          if (kind === messageYjsSyncStep1) {
            if (hasLocalEdits) send(messageYjsSyncStep2, replica.diff(payload));
          }
          else if (kind === messageYjsSyncStep2 || kind === messageYjsUpdate) {
            if (!replica.apply(payload)) return;
            if (kind === messageYjsSyncStep2) {
              if (socket !== active) return;
              clearTimeout(deadline);
              nextProbe(socket);
              if (!admitted) {
                admitted = true;
                // A fresh clock lets peers redisplay a caret after its lease expired.
                awareness.setLocalState(awareness.getLocalState());
                status("synced");
              }
            }
          } else return;
        }
      } catch {
        fail();
      }
    };
    socket.onclose = () => disconnected(socket);
  }

  function close() {
    if (closed) return;
    closed = true;
    clearTimeout(timer);
    clearTimeout(probe);
    clearTimeout(deadline);
    awareness.setLocalState(null);
    const socket = active;
    active = undefined;
    socket?.close();
    replica.onUpdate = undefined;
    replica.onInvalidUpdate = undefined;
    replica.onCaret = undefined;
    replica.updateCarets(new Map());
    presenceDoc.destroy();
  }
  function fail() {
    close();
    status("error");
  }
  connect();
  return close;
}
