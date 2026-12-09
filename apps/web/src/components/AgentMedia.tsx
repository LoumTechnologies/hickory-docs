import { useEffect, useMemo, useRef, useState, useSyncExternalStore } from "react";
import { mediaTarget } from "../editor/mdLinks";
import { findLinks } from "../lib/mdLinks";
import { fencedCodeRanges } from "../editor/markdownStyling";
import { parseHickDoc, scanMarkdownProse, verbatimRanges } from "../editor/hickDoc";
import type { Buffer } from "../simple/buffers";
import { createPortal } from "react-dom";
import type { AgentEditorContext, AgentMedia } from "../api/agentTypes";
import { base64Of } from "../editor/mdPaste";

export type Attachment = NonNullable<AgentEditorContext["attachments"]>[number];

export function attachmentMetadata(items: readonly Attachment[]): AgentMedia[] {
  return items.flatMap((item, index) => item.media_type.startsWith("image/") || item.media_type.startsWith("video/")
    ? [{ name: item.name, media_type: item.media_type, index }] : []);
}

export function mediaBudget(items: readonly Attachment[]): boolean {
  let small = 0, video = 0;
  for (const item of items) {
    if (item.media_type.startsWith("video/")) video += item.data.length;
    else small += item.data.length;
  }
  return items.length <= 8 && small <= 524288 && video <= 11184812;
}

function videoType(file: File) {
  const ext = file.name.split(".").at(-1)?.toLowerCase();
  if (ext === "mp4" || ext === "m4v") return "video/mp4";
  if (ext === "mov") return "video/quicktime";
  if (ext === "webm") return "video/webm";
  if (ext === "ogv") return "video/ogg";
  const type = file.type.split(";")[0];
  return ["video/mp4", "video/quicktime", "video/webm", "video/ogg"].includes(type) ? type : null;
}

export async function prepareAttachment(file: File): Promise<Attachment> {
  const movie = videoType(file);
  let bytes: Blob = file;
  let media_type = movie ?? (file.type || "application/octet-stream");
  if (!file.size) throw Error(`${file.name} is empty. Choose another file.`);
  if (file.type.startsWith("image/")) {
    if (file.size > 25 * 1024 * 1024) throw Error("Choose an image smaller than 25 MiB.");
    const image = await createImageBitmap(file);
    try {
      const canvas = document.createElement("canvas");
      for (const limit of [1024, 768, 512, 256]) {
        const scale = Math.min(1, limit / Math.max(image.width, image.height));
        canvas.width = Math.max(1, Math.round(image.width * scale));
        canvas.height = Math.max(1, Math.round(image.height * scale));
        canvas.getContext("2d")!.drawImage(image, 0, 0, canvas.width, canvas.height);
        const png = await new Promise<Blob | null>(resolve => canvas.toBlob(resolve, "image/png"));
        if (png && png.size <= 131072) { bytes = png; media_type = "image/png"; break; }
      }
      if (bytes === file) throw Error("Crop the image or choose a smaller one.");
    } finally { image.close(); }
  } else {
    if (file.type.startsWith("video/") && !movie) throw Error("Choose an MP4, MOV, WebM or Ogg video.");
    if (file.size > (movie ? 8 * 1024 * 1024 : 384 * 1024)) {
      throw Error(movie ? "Choose a clip smaller than 8 MiB." : "Choose a file smaller than 384 KiB.");
    }
  }
  const encoded = await base64Of(bytes);
  return { name: file.name || "pasted-image.png", media_type, data: encoded.slice(encoded.indexOf(",") + 1) };
}

export function MediaPreview({ src, name, video, compact = false }: {
  src: string; name: string; video: boolean; compact?: boolean;
}) {
  const [failed, setFailed] = useState(false);
  const [attempt, retry] = useState(0);
  const size = { maxWidth: compact ? 180 : "100%", maxHeight: compact ? 110 : "min(70vh, 720px)" };
  if (failed) return <span role="status">Could not display {name}. Check the file or try another format.{" "}
    <button type="button" onClick={() => { retry(value => value + 1); setFailed(false); }}>Retry</button></span>;
  return video
    ? <video key={attempt} aria-label={name} src={src} controls playsInline preload="metadata" style={size} onError={() => setFailed(true)} />
    : <img key={attempt} alt={name} src={src} style={size} onError={() => setFailed(true)} />;
}

// Native and Rust-backed text hosts keep their editor and selection. Their
// adjacent previews read authored destinations from the same immutable snapshot.
export function WorkspaceMediaEmbeds({ buffer }: { buffer: Buffer }) {
  useSyncExternalStore(buffer.subscribe, buffer.snapshot);
  const { text, file: { path } } = buffer;
  const media = useMemo(() => {
    if (!/\.m(?:d|arkdown)$/i.test(path) || !text.includes("![")) return [];
    const ranges = [...fencedCodeRanges(text), ...verbatimRanges(parseHickDoc(text).blocks)];
    const code = scanMarkdownProse(text, ranges, []).inline.filter(mark => mark.kind === "code");
    return findLinks(text).flatMap(link => {
      if (!link.image || ranges.some(([from, to]) => link.from >= from && link.from < to) ||
        code.some(mark => link.from >= mark.openFrom && link.from < mark.closeTo)) return [];
      const preview = mediaTarget(path, link.target);
      return preview ? [{ ...preview, name: link.text, offset: link.from }] : [];
    });
  }, [text, path]);
  if (!media.length) return null;
  return <div className="workspace-media-embeds">{media.map(item =>
    <MediaPreview key={item.offset + ":" + item.src} name={item.name} src={item.src} video={item.video} compact />)}
  </div>;
}

export function RecordedMedia({ subject, turn, files }: { subject: string; turn: string; files?: AgentMedia[] }) {
  if (!files?.length) return null;
  return <div className="agent-attachments">{files.map(item => <MediaPreview key={item.index}
    src={`/api/docs/${encodeURIComponent(subject)}/agent/turns/${encodeURIComponent(turn)}/attachments/${item.index}`}
    name={item.name} video={item.media_type.startsWith("video/")} compact />)}</div>;
}

export function AttachmentPreview({ files, disabled, remove }: {
  files: readonly Attachment[]; disabled: boolean; remove: (index: number) => void;
}) {
  return <div className="agent-attachments">{files.map((item, index) => <div key={index}>
    {/^(image|video)\//.test(item.media_type) && <MediaPreview key={item.data.slice(0, 80) + item.name + item.data.length}
      src={`data:${item.media_type};base64,${item.data}`} name={item.name} video={item.media_type.startsWith("video/")} compact />}
    <span>{item.name}</span> <button type="button" aria-label={`Remove ${item.name}`} disabled={disabled} onClick={() => remove(index)}>×</button>
  </div>)}</div>;
}

export function AttachmentButton({ disabled, onFiles, onError }: {
  disabled: boolean; onFiles: (files: File[]) => void; onError: (error: string) => void;
}) {
  const [menu, setMenu] = useState(false);
  const [mode, setMode] = useState<"photo" | "video" | null>(null);
  const [recording, setRecording] = useState(false);
  const picker = useRef<HTMLInputElement>(null);
  const dialog = useRef<HTMLDialogElement>(null);
  const preview = useRef<HTMLVideoElement>(null);
  const stream = useRef<MediaStream | null>(null);
  const recorder = useRef<MediaRecorder | null>(null);
  const timer = useRef<number>(0);
  const epoch = useRef(0);
  const report = useRef(onError);
  report.current = onError;
  function release() {
    epoch.current++;
    window.clearTimeout(timer.current);
    if (recorder.current?.state === "recording") recorder.current.stop();
    recorder.current = null;
    stream.current?.getTracks().forEach(track => track.stop());
    stream.current = null;
  }
  function close() { release(); setMode(null); setRecording(false); }
  useEffect(() => release, []);
  useEffect(() => {
    if (!mode) return;
    if (dialog.current && !dialog.current.open) dialog.current.showModal();
    if (preview.current) {
      preview.current.srcObject = stream.current;
      void preview.current.play().catch(() => {
        if (stream.current) report.current("Could not start the camera preview. Close it and try again.");
      });
    }
  }, [mode]);
  async function open(next: "photo" | "video") {
    setMenu(false);
    const intent = ++epoch.current;
    try {
      if (!navigator.mediaDevices?.getUserMedia || (next === "video" && typeof MediaRecorder === "undefined")) {
        throw Error("Camera capture is unavailable here. Use a secure connection or attach an existing file.");
      }
      const options = { video: { facingMode: "environment", width: { ideal: 640 }, height: { ideal: 480 } }, audio: next === "video" };
      let camera: MediaStream;
      try { camera = await navigator.mediaDevices.getUserMedia(options); }
      catch (error) {
        if (intent !== epoch.current) return;
        if (next !== "video" || !(error instanceof DOMException) || error.name !== "NotFoundError") throw error;
        camera = await navigator.mediaDevices.getUserMedia({ ...options, audio: false });
      }
      if (intent !== epoch.current) { camera.getTracks().forEach(track => track.stop()); return; }
      stream.current = camera;
      setMode(next);
    } catch (error) {
      if (intent === epoch.current) onError(`Could not open the camera. Allow camera access or attach an existing file. ${String(error)}`);
    }
  }
  function photo() {
    const view = preview.current;
    if (!view?.videoWidth) { onError("Wait for the camera preview and retry."); return; }
    const canvas = document.createElement("canvas");
    canvas.width = view.videoWidth; canvas.height = view.videoHeight;
    canvas.getContext("2d")!.drawImage(view, 0, 0);
    const intent = epoch.current;
    canvas.toBlob(blob => {
      if (intent !== epoch.current) return;
      if (blob) { close(); onFiles([new File([blob], "camera-photo.png", { type: "image/png" })]); }
      else onError("Could not take a picture. Try again or attach an existing photo.");
    }, "image/png");
  }
  function record() {
    if (!stream.current) return;
    if (recorder.current?.state === "recording") { recorder.current.stop(); return; }
    const intent = epoch.current, chunks: Blob[] = [];
    try {
      const mimeType = ["video/mp4", "video/webm"].find(value => MediaRecorder.isTypeSupported(value));
      const active = new MediaRecorder(stream.current, { mimeType, videoBitsPerSecond: 1_500_000 });
      recorder.current = active;
      active.ondataavailable = event => { if (event.data.size && intent === epoch.current) chunks.push(event.data); };
      active.onerror = () => {
        if (intent === epoch.current) { close(); onError("Could not record video. Try again or attach an existing clip."); }
      };
      active.onstop = () => {
        if (intent !== epoch.current) return;
        const type = (active.mimeType || chunks[0]?.type || "").split(";")[0];
        close();
        if (!chunks.length || !type.startsWith("video/")) { onError("No video was recorded. Try again."); return; }
        onFiles([new File(chunks, type === "video/mp4" ? "camera-video.mp4" : "camera-video.webm", { type })]);
      };
      active.start(250);
      setRecording(true);
      timer.current = window.setTimeout(() => { if (active.state === "recording") active.stop(); }, 15_000);
    } catch (error) {
      close();
      onError(`Could not record video. Try again or attach an existing clip. ${String(error)}`);
    }
  }
  return <span style={{ position: "relative" }}>
    <button type="button" aria-label="Attachments" aria-expanded={menu} disabled={disabled} onClick={() => setMenu(value => !value)}>📎</button>
    <input ref={picker} aria-label="Attach files" type="file" multiple hidden disabled={disabled} onChange={event => {
      onFiles(Array.from(event.target.files ?? [])); event.target.value = "";
    }} />
    {menu && !disabled && <span className="agent-attachment-menu" onKeyDown={event => { if (event.key === "Escape") setMenu(false); }}>
      <button type="button" onClick={() => { setMenu(false); picker.current?.click(); }}>Attach files</button>
      <button type="button" onClick={() => void open("photo")}>Take picture</button>
      <button type="button" onClick={() => void open("video")}>Record video</button>
    </span>}
    {mode && createPortal(<dialog ref={dialog} aria-label="Camera" onCancel={event => { event.preventDefault(); close(); }}
      style={{ width: "min(85vw, 720px)", background: "Canvas", color: "CanvasText", padding: 12 }}>
      <video ref={preview} autoPlay playsInline muted style={{ width: "100%", maxHeight: "70vh" }} />
      <button type="button" onClick={mode === "photo" ? photo : record}>{mode === "photo" ? "Use photo" : recording ? "Stop and use video" : "Start recording"}</button>
      <button type="button" onClick={close}>Cancel</button>
    </dialog>, document.body)}
  </span>;
}
