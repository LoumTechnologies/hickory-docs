// Read links as labels, edit their Markdown in place, and follow on double-click.

import { request } from "../api/client";
import { openFileLink, workspaceLinkTarget } from "../lib/revealLine";
import { editorLanguageActions } from "./languageActions";
import type { UiOutcome } from "../lib/uiActions";
import { Prec, RangeSetBuilder, StateField } from "@codemirror/state";
import type { EditorState, Extension, Range } from "@codemirror/state";
import { Decoration, EditorView, keymap, WidgetType } from "@codemirror/view";
import type { DecorationSet } from "@codemirror/view";

import { proseFileReferences, scanMarkdownProse } from "./hickDoc";
import { findLinks, isLocalTarget, resolveTarget } from "../lib/mdLinks";
import type { MdLink } from "../lib/mdLinks";

/** The modifier that follows a link, named the way the platform names it. */
export const FOLLOW_KEY =
  typeof navigator !== "undefined" && /mac/i.test(navigator.platform ?? "")
    ? "\u2318"
    : "Ctrl";

const linkLabel = Decoration.mark({
  class: "cm-md-link",
  attributes: { "data-tip": `Open link with ${FOLLOW_KEY}-click or ${FOLLOW_KEY}+Shift+Enter at the caret` },
});
const linkMark = Decoration.mark({ class: "cm-md-mark cm-md-link-mark" });

export function mediaKind(path: string): "image" | "video" | null {
  const name = /^https?:\/\//i.test(path) ? new URL(path).pathname : path;
  if (/\.(mp4|m4v|mov|webm|ogv)$/i.test(name)) return "video";
  if (/\.(png|jpe?g|gif|webp|svg|avif|bmp|ico|tiff?|hei[cf])$/i.test(name)) return "image";
  return null;
}

/** The workspace media route is same origin. */
export function assetUrl(rootRelative: string): string {
  return `/api/asset?path=${encodeURIComponent(rootRelative)}`;
}

export function mediaTarget(docPath: string | null, target: string) {
  try {
    const resolved = target.startsWith("/") && !target.startsWith("//")
      ? workspaceLinkTarget(target.slice(1), "")?.path
      : workspaceLinkTarget(target, docPath ?? "")?.path;
    const src = resolved ? assetUrl(resolved) : /^https?:\/\//i.test(target) ? target : null;
    if (!src) return null;
    return { src, resolved: resolved ?? null, video: mediaKind(resolved ?? target) === "video" };
  } catch { return null; }
}

/** The picture under the line that references it. */
class ImageWidget extends WidgetType {
  constructor(
    readonly src: string,
    readonly alt: string,
    /** Root-relative path of the pictured file, for click-through. */
    readonly target: string | null,
    readonly onOpenSource?: (rootRelative: string) => boolean,
    readonly video = false,
  ) {
    super();
  }

  // Two widgets for the same picture are the same widget: without this,
  // every keystroke elsewhere on the line rebuilds the <img> and the image
  // visibly reloads while you type.
  eq(other: ImageWidget): boolean {
    return other.video === this.video && other.src === this.src && other.alt === this.alt && other.target === this.target && other.onOpenSource === this.onOpenSource;
  }

  toDOM(): HTMLElement {
    const wrap = document.createElement("div");
    wrap.className = "cm-md-image";
    const img = this.video ? document.createElement("video") : document.createElement("img");
    img.src = this.src;
    if (img instanceof HTMLVideoElement) {
      img.controls = true;
      img.playsInline = true;
      img.preload = "metadata";
      img.setAttribute("aria-label", this.alt || "Embedded video");
      img.style.cssText = "display:block;max-width:100%;max-height:24rem";
    } else img.alt = this.alt;
    // A missing picture says so in words. An <img> that fails silently leaves
    // a broken-icon glyph and no clue which file is not there.
    img.addEventListener("error", () => {
      wrap.classList.add("cm-md-image--missing");
      wrap.textContent = `Could not display ${this.alt || (this.video ? "video" : "image")}. Check the path or try another format.`;
    });
    // A picture this document GENERATES can answer "where did you come
    // from?": clicking it jumps to the block that writes it. The handler
    // says whether it knew the file; an outside image keeps a plain cursor.
    if (!this.video && this.target && this.onOpenSource) {
      const target = this.target;
      const open = this.onOpenSource;
      img.addEventListener("click", () => {
        if (open(target)) return;
      });
      wrap.classList.add("cm-md-image--sourced");
      wrap.dataset.tip = "Click: go to the block that generates this image";
    }
    wrap.appendChild(img);
    return wrap;
  }

  // The picture is decoration over text the editor still owns; clicks in it
  // are not the editor's business.
  ignoreEvent(): boolean {
    return true;
  }
}

export interface MdLinksConfig {
  /** The document being edited, root-relative. Decides what a relative
   * destination resolves to; null (an untitled buffer) resolves against the
   * folder root. */
  docPath: () => string | null;
  onFollow?: (target: string) => UiOutcome;
  /** Parsed include tags share navigation, without guessing namespace syntax. */
  includes?: (state: EditorState) => readonly { from: number; to: number; target: string }[];
  /** Ranges to leave alone — a fenced block, a generated file's body. A
   * `[…](…)` inside a shell script is shell, not a link. */
  skip?: (state: EditorState) => readonly (readonly [number, number])[];
  /** Draw the pictures. Off for a pane where a wide image would fight the
   * layout (a split output, a diff). */
  images?: boolean;
  /** A click on a pictured file this document generates: jump to the block
   * that writes it. Return true when handled (the path was one of ours). */
  onOpenImageSource?: (rootRelative: string) => boolean;
}

/** Whether `pos` falls inside one of the sorted ranges. */
function skipped(pos: number, ranges: readonly (readonly [number, number])[]): boolean {
  for (const [from, to] of ranges) {
    if (from > pos) return false;
    if (pos < to) return true;
  }
  return false;
}

/** Every link in the buffer that is not inside a range this extension skips. */
export function linksIn(
  state: EditorState,
  config: MdLinksConfig,
): { link: MdLink; from: number }[] {
  const text = state.doc.toString();
  const skips = config.skip?.(state) ?? [];
  const links = findLinks(text).filter(link => !skipped(link.from, skips));
  if (text.includes("@")) links.push(...proseFileReferences(text, skips, links));
  return links.sort((a, b) => a.from - b.from).map(link => ({ link, from: link.from }));
}

function decorationsFor(state: EditorState, config: MdLinksConfig): DecorationSet {
  const ranges: Range<Decoration>[] = [];
  const docPath = config.docPath();
  const seenLines = new Set<number>();
  const text = state.doc.toString();
  const proseCode = config.images && text.includes("![")
    ? scanMarkdownProse(text, config.skip?.(state).map(([from, to]) => [from, to]) ?? [], []).inline.filter(mark => mark.kind === "code") : [];
  for (const { link } of linksIn(state, config)) {
    // Keep a destination editable after entering its label, until the caret
    // leaves the whole link. A caret elsewhere on this line reveals nothing.
    const editing = link.image || state.selection.ranges.some(r => r.from <= link.to && r.to >= link.from);
    const punctuation = editing ? linkMark : Decoration.replace({});
    if (link.from < link.textFrom) ranges.push(punctuation.range(link.from, link.textFrom));
    if (link.textTo > link.textFrom) ranges.push(linkLabel.range(link.textFrom, link.textTo));
    if (link.textTo < link.to) ranges.push(punctuation.range(link.textTo, link.to));
    if (!config.images || !link.image) continue;
    const media = mediaTarget(docPath, link.target);
    if (!media || proseCode.some(mark => link.from >= mark.openFrom && link.from < mark.closeTo)) continue;
    // One picture per line, drawn after it: two images on one line would
    // otherwise stack two block widgets at the same offset in an order
    // nobody chose.
    const line = state.doc.lineAt(link.from);
    if (seenLines.has(line.number)) continue;
    seenLines.add(line.number);
    ranges.push(
      Decoration.widget({
        widget: new ImageWidget(media.src, link.text, media.resolved, config.onOpenImageSource, media.video),
        side: 1,
        block: true,
      }).range(line.to),
    );
  }
  ranges.sort((a, b) => a.from - b.from || (a.value.startSide ?? 0) - (b.value.startSide ?? 0));
  const builder = new RangeSetBuilder<Decoration>();
  for (const range of ranges) builder.add(range.from, range.to, range.value);
  return builder.finish();
}

/**
 * Follow `target` from the document at `docPath`.
 *
 * The workspace opens a local link by its exact resolved path with its
 * regular source-navigation handler. The OS opens external URLs.
 */
export function followLink(docPath: string | null, target: string): UiOutcome {
  if (!isLocalTarget(target)) {
    if (/^(https?|mailto|tel):/i.test(target)) {
      void request("POST", "/api/open-external", { url: target }).catch(error => {
        window.dispatchEvent(new CustomEvent("hickory-link-error", { detail: String(error) }));
      });
      return { status: "completed", value: { navigation_requested: true, tab_handle_returned: false, target, scope: "Default browser request only; no page-load witness" } };
    }
    return { status: "unavailable", reason: "This link has no supported navigation target" };
  }
  const resolved = target.startsWith("/")
    ? workspaceLinkTarget(target.slice(1), "")
    : workspaceLinkTarget(target, docPath ?? "");
  if (!resolved) return { status: "unavailable", reason: "This link cannot resolve against the current document" };
  openFileLink(resolved.path, resolved.line);
  return { status: "completed", value: { navigation_requested: true, path: resolved.path, scope: "Shell open request only; no loaded-document witness" } };
}

/** The link whose text covers `pos`, or null. */
export function linkAt(
  state: EditorState,
  config: MdLinksConfig,
  pos: number,
): MdLink | null {
  for (const { link } of linksIn(state, config)) {
    if (pos >= link.from && pos <= link.to) return link;
  }
  for (const include of config.includes?.(state) ?? []) {
    if (pos >= include.from && pos <= include.to) return {
      ...include, image: false, text: include.target,
      textFrom: include.from, textTo: include.to, targetFrom: include.from, targetTo: include.to,
    };
  }
  return null;
}

/** Labels for reading, Markdown for editing, double-click navigation and images. */
export function mdLinks(config: MdLinksConfig): Extension {
  const follow = config.onFollow ?? (target => followLink(config.docPath(), target));
  const atEvent = (event: MouseEvent, view: EditorView) => {
    const label = event.target instanceof Element ? event.target.closest(".cm-md-link") : null;
    const pos = label ? view.posAtDOM(label) : view.posAtCoords({ x: event.clientX, y: event.clientY });
    return pos === null ? null : linkAt(view.state, config, pos);
  };
  const position = { type: "number" as const, integer: true, minimum: 0, maximum: 100_000_000 };
  // First click expands the source and can move text under the second click.
  // Retain its destination for the duration of this double-click gesture.
  let pressed: { target: string; x: number; y: number; time: number } | null = null;
  return [
    editorLanguageActions.of({
      id: "markdown-links", label: "Read markdown link page",
      parameters: { first: position, count: { ...position, minimum: 1, maximum: 64 } },
      enabled: () => true, revision: () => config.docPath(),
      execute: async (view, args) => {
        const links = linksIn(view.state, config), first = args.first as number, count = args.count as number;
        if (first > links.length) return { status: "unavailable", reason: "Link page is outside current source" };
        const page = links.slice(first, first + count).map(({ link }) => ({ ...link }));
        if (new TextEncoder().encode(JSON.stringify(page)).length > 8192) return { status: "unavailable", reason: "Link page exceeds 8192 UTF-8 bytes; read the bounded editor source instead" };
        return { status: "completed", value: { links: page, total: links.length, next: first + count < links.length ? first + count : null, coordinate_unit: "UTF-16 code units" } };
      },
    }),
    editorLanguageActions.of({
      id: "follow-markdown-link", label: "Follow markdown link",
      parameters: { position }, enabled: () => true, revision: () => config.docPath(),
      execute: async (view, args) => {
        const link = linkAt(view.state, config, args.position as number);
        return link ? follow(link.target) : { status: "unavailable", reason: "There is no navigable markdown link at this current source position" };
      },
    }),
    ...(config.images && config.onOpenImageSource ? [editorLanguageActions.of({
      id: "markdown-image-source", label: "Open generated markdown image source",
      parameters: { position }, enabled: () => true, revision: () => config.docPath(),
      execute: async (view, args) => {
        const link = linkAt(view.state, config, args.position as number);
        const target = link?.image ? resolveTarget(config.docPath(), link.target) : null;
        if (!target || !config.onOpenImageSource?.(target)) return { status: "unavailable", reason: "This image has no generating source block in the current document" };
        return { status: "completed", value: { source_selection_requested: true, target, source_written: false } };
      },
    })] : []),
    StateField.define<{ path: string | null; decorations: DecorationSet }>({
      create: (state) => ({ path: config.docPath(), decorations: decorationsFor(state, config) }),
      // Renaming the owning document can change asset resolution without edits.
      update: (value, tr) => tr.docChanged || tr.selection || value.path !== config.docPath() ? { path: config.docPath(), decorations: decorationsFor(tr.state, config) } : value,
      provide: (f) => EditorView.decorations.from(f, value => value.decorations),
    }),
    Prec.high(keymap.of([{
      key: "Mod-Shift-Enter",
      run(view) {
        const link = linkAt(view.state, config, view.state.selection.main.head);
        if (!link) return false;
        follow(link.target);
        return true;
      },
    }])),
    Prec.highest(EditorView.domEventHandlers({
      dblclick(event, view) {
        if (event.button !== 0) return false;
        const target = pressed && event.timeStamp - pressed.time < 1000 && Math.abs(event.clientX - pressed.x) < 5 && Math.abs(event.clientY - pressed.y) < 5
          ? pressed.target : atEvent(event, view)?.target;
        pressed = null;
        if (!target) return false;
        event.preventDefault();
        follow(target);
        return true;
      },
      contextmenu(event, view) {
        const pos = view.posAtCoords({ x: event.clientX, y: event.clientY });
        const link = pos === null ? null : linkAt(view.state, config, pos);
        if (!link) return false;
        event.preventDefault();
        window.dispatchEvent(new CustomEvent("hickory-link-menu", { detail: {
          path: resolveTarget(config.docPath(), link.target), target: link.target,
          x: event.clientX, y: event.clientY,
        } }));
        return true;
      },
      mousedown(event, view) {
        if (event.button !== 0) return false;
        const link = atEvent(event, view);
        if (event.detail < 2) {
          pressed = link ? { target: link.target, x: event.clientX, y: event.clientY, time: event.timeStamp } : null;
        }
        if (!(event.metaKey || event.ctrlKey)) return false;
        if (!link) return false;
        event.preventDefault();
        follow(link.target);
        return true;
      },
    })),
  ];
}
