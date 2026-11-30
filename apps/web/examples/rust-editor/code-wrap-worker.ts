import type { CodeWrapWorkerReply, CodeWrapWorkerRequest } from "./buffer";

type WrapExports = WebAssembly.Exports & {
  memory: WebAssembly.Memory;
  hick_editor_wasm_alloc(bytes: number): number;
  hick_editor_wasm_free(pointer: number, bytes: number): void;
  hick_editor_code_wrap_index_open(pointer: number, bytes: number): number;
  hick_editor_wasm_export_code_window(index: number, start: number, end: number, output: number, words: number): number;
};

const worker = self as unknown as {
  onmessage: (event: MessageEvent<CodeWrapWorkerRequest>) => void;
  postMessage(reply: CodeWrapWorkerReply, transfer?: Transferable[]): void;
};
let api: WrapExports, input: number, byteLength: number, copied = 0, index = 0;
let pending = Promise.resolve();
worker.onmessage = ({ data }) => {
  pending = pending.then(() => receive(data)).catch(() => worker.postMessage({ kind: "error" }));
};

async function receive(message: CodeWrapWorkerRequest) {
  switch (message.kind) {
    case "open": {
      const runtime = message.runtime;
      if (typeof runtime === "string") {
        const bindings = await import(/* @vite-ignore */ runtime);
        api = await bindings.default() as WrapExports;
      } else {
        const instance = await WebAssembly.instantiate(runtime);
        api = instance.exports as WrapExports;
      }
      byteLength = message.byteLength;
      input = api.hick_editor_wasm_alloc(byteLength) >>> 0;
      if (!input) throw new Error("Could not allocate the code source.");
      break;
    }
    case "append": {
      const bytes = message.bytes;
      if (!input || bytes.length > byteLength - copied) throw new Error("Invalid code source transfer.");
      new Uint8Array(api.memory.buffer, input + copied, bytes.length).set(bytes);
      copied += bytes.length;
      break;
    }
    case "finish":
      if (!input || copied !== byteLength) throw new Error("Incomplete code source transfer.");
      index = api.hick_editor_code_wrap_index_open(input, byteLength) >>> 0;
      api.hick_editor_wasm_free(input, byteLength);
      input = 0;
      if (!index) throw new Error("Could not index the code source.");
      worker.postMessage({ kind: "ready" });
      break;
    case "window": {
      const range = message.range;
      const words = 1 + 3 * (range.end - range.start);
      const output = api.hick_editor_wasm_alloc(words * 4) >>> 0;
      if (!output) throw new Error("Could not allocate a code window.");
      try {
        const count = api.hick_editor_wasm_export_code_window(index, range.start, range.end, output, words);
        if (count < 0) worker.postMessage({ kind: "window", range });
        else {
          const packet = new Uint32Array(api.memory.buffer, output, count).slice();
          worker.postMessage({ kind: "window", range, packet }, [packet.buffer]);
        }
      } finally {
        api.hick_editor_wasm_free(output, words * 4);
      }
      break;
    }
  }
}
