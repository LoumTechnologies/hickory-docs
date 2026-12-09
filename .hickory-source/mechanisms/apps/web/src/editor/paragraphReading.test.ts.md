<static:doc xmlns:static="http://www.hickorydocs.com/1.0">
# Keep paragraph reading separate from source bytes

Check the display joins against real Markdown and Hickory payloads, then replace the source to prove the decoration plan follows the current document. A read-only view must never rewrite its source merely to read as one paragraph. Check rendered CodeMirror lines too. A joined quote should contribute one
space, even when the editable view also installs the list and quote styling.
Consecutive file references keep their own rows and usable links in both views.

<static:copy id="static-apps-web-src-editor-paragraphReading-test-ts-0">
import { it, expect } from "vitest";
import { EditorState } from "@codemirror/state";
import { EditorView } from "@codemirror/view";
import { paragraphReading } from "./paragraphReading";
import { markdownStyling } from "./markdownStyling";
import { loadHickLang } from "./hickLang";
import { mdLinks } from "./mdLinks";
import { publishedProseLinks } from "../embed/sourceLinks";

it("joins prose visually without changing code, explicit breaks or document offsets", async () => {
  await loadHickLang();
  const source = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\nFirst part\n  continues here.\n\nAnother paragraph.\n\nHard break  \nstays.\n\n<h:file path="a.ts">\nconst count = 1;\ncount;\n</h:file>\n</h:doc>';
  const view = new EditorView({ state: EditorState.create({ doc: source, extensions: [EditorState.readOnly.of(true), paragraphReading()] }) });
  try {
    const ranges: [number, number][] = [];
    for (const decorations of view.state.facet(EditorView.decorations)) {
      if (typeof decorations !== "function") decorations.between(0, source.length, (from, to) => { ranges.push([from, to]); });
    }
    expect(ranges).toEqual([[source.indexOf("\n  continues"), source.indexOf("continues here.")]]);
    expect(view.state.doc.toString()).toBe(source);
    expect(view.state.doc.lineAt(source.indexOf("count;")).text).toBe("count;");
    view.dispatch({ changes: { from: 0, to: source.length, insert: "New paragraph\ncontinues.\n\nSeparate." } });
    const changed: [number, number][] = [];
    for (const decorations of view.state.facet(EditorView.decorations)) {
      if (typeof decorations !== "function") decorations.between(0, view.state.doc.length, (from, to) => { changed.push([from, to]); });
    }
    expect(changed).toEqual([[13, 14]]);
    expect(view.state.doc.toString()).toBe("New paragraph\ncontinues.\n\nSeparate.");
  } finally { view.destroy(); }
});

it.each([true, false])("renders list and quote continuations inline (readOnly=%s)", async (readOnly) => {
  await loadHickLang();
  const source = "- First item\n  with more text\n- Next item\n\n> A quote\n> with more prose\n>\n> Another paragraph";
  const view = new EditorView({ state: EditorState.create({
    doc: source,
    extensions: [EditorState.readOnly.of(readOnly), readOnly ? paragraphReading() : markdownStyling()],
  }) });
  try {
    const lines = [...view.contentDOM.querySelectorAll(".cm-line")].map(line => line.textContent);
    expect(lines).toContainEqual(expect.stringContaining("First item with more text"));
    expect(lines).toContainEqual(expect.stringContaining("A quote with more prose"));
    expect(lines).toContainEqual(expect.stringContaining("Another paragraph"));
    expect(view.state.doc.toString()).toBe(source);
  } finally { view.destroy(); }
});

it.each([true, false])("keeps each file reference on its own linked line (readOnly=%s)", async readOnly => {
  await loadHickLang();
  const references = ['@.instructions/just.md', '@include "notes/my plan.md"'];
  const source = ["First", "paragraph", ...references, "Last", "paragraph"].join("\n");
  const view = new EditorView({ state: EditorState.create({
    doc: source,
    extensions: [EditorState.readOnly.of(readOnly), paragraphReading(), readOnly
      ? publishedProseLinks(target => "?path=" + encodeURIComponent(target))
      : mdLinks({ docPath: () => "AGENTS.md" })],
  }) });
  try {
    const lines = [...view.contentDOM.querySelectorAll(".cm-line")];
    expect(lines.map(line => line.textContent)).toEqual(["First paragraph", ...references, "Last paragraph"]);
    expect(lines.slice(1, 3).map(line => line.querySelector(readOnly ? "a" : ".cm-md-link")?.textContent))
      .toEqual(references);
    expect(view.state.doc.toString()).toBe(source);
  } finally { view.destroy(); }
});
</static:copy>

<static:file path="apps/web/src/editor/paragraphReading.test.ts"><static:paste select="#static-apps-web-src-editor-paragraphReading-test-ts-0"/></static:file>
</static:doc>
