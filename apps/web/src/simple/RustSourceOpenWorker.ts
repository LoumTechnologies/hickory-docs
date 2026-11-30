const worker = self as unknown as {
  onmessage: ((event: MessageEvent<string>) => void) | null;
  postMessage(bytes: Uint8Array | null, transfer?: Transferable[]): void;
};
worker.onmessage = ({ data }) => {
  if (/[\uD800-\uDFFF]/u.test(data)) {
    worker.postMessage(null);
    return;
  }
  const bytes = new TextEncoder().encode(data);
  worker.postMessage(bytes, [bytes.buffer]);
};
export {};
