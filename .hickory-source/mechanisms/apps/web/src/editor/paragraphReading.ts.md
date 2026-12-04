<static:doc xmlns:static="http://www.hickorydocs.com/1.0">
# Read source-wrapped prose as flowing paragraphs

The editable document already uses `paragraphUnwrapChanges` to find Markdown prose soft breaks, including lists, quotes and setext headings, while excluding code payloads, tags, explicit hard breaks and other byte-sensitive structures. Both interactive editors and the static reader must make the same reading decision without applying those edits: hashes, language facts and anchors refer to the original source. Turn the planned joins into replacement decorations instead. Supply them directly from a state field because replacing a newline changes CodeMirror's height map; a viewport plugin cannot safely do that. Each visible space conceals only the selected newline and continuation indentation. The document and all offsets stay unchanged.

<static:copy id="static-apps-web-src-editor-paragraphReading-ts-0">
import { ChangeSet, StateEffect, StateField, type Extension, type Range } from "@codemirror/state";
import { Decoration, EditorView, ViewPlugin, WidgetType, type DecorationSet } from "@codemirror/view";
import { paragraphUnwrapChanges } from "./unwrapParagraphs";
import { hickLangReady, loadHickLang } from "./hickLang";

class ParagraphSpace extends WidgetType {
  eq() { return true; }
  toDOM() {
    const space = document.createElement("span");
    space.className = "cm-paragraph-space";
    space.textContent = " ";
    space.style.whiteSpace = "pre-wrap";
    return space;
  }
}

function paragraphJoins(source: string): DecorationSet {
  if (!hickLangReady()) return Decoration.none;
  const joins: Range<Decoration>[] = [];
  const plan = ChangeSet.of(paragraphUnwrapChanges(source), source.length);
  plan.iterChanges((from, to) => {
    joins.push(Decoration.replace({ widget: new ParagraphSpace() }).range(from, to));
  });
  return Decoration.set(joins, true);
}

/** A reading projection, never a source rewrite or a persisted preference. */
const refreshParagraphs = StateEffect.define<null>();
const paragraphReadingField = StateField.define<DecorationSet>({
    create: state => paragraphJoins(state.doc.toString()),
    update: (joins, transaction) => transaction.docChanged || transaction.effects.some(effect => effect.is(refreshParagraphs))
      ? paragraphJoins(transaction.newDoc.toString()) : joins,
    provide: field => EditorView.decorations.from(field),
});

// The same field can be requested by a reader and its prose styling without
// installing duplicate replacements over a newline.
const paragraphReadiness = ViewPlugin.fromClass(class {
  private destroyed = false;
  constructor(view: EditorView) {
    if (!hickLangReady()) void loadHickLang().then(() => {
      if (!this.destroyed) view.dispatch({ effects: [refreshParagraphs.of(null), view.scrollSnapshot()] });
    }).catch(() => { /* Keep the readable source available if parsing fails. */ });
  }
  destroy() { this.destroyed = true; }
});
export function paragraphReading(): Extension { return [paragraphReadingField, paragraphReadiness]; }
</static:copy>

<static:file path="apps/web/src/editor/paragraphReading.ts"><static:paste select="#static-apps-web-src-editor-paragraphReading-ts-0"/></static:file>
</static:doc>
