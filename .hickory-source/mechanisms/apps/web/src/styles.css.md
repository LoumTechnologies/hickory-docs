<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/styles.css

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-8695905e2358"></a>
## `apps/web/src/styles.css`

Hickory Docs — restrained, tool-grade UI. System fonts, no framework.
Theming: five explicit themes selected by `data-theme` on <html>

Related contracts: [A Generated Picture Shows As A Picture](../../../../guarantees/authoring/a-generated-picture-shows-as-a-picture/contract.md), [A Table Is A Dataset And A Paragraph](../../../../guarantees/authoring/a-table-is-a-dataset-and-a-paragraph/contract.md), [An Equation Renders And Shows Its Source](../../../../guarantees/authoring/an-equation-renders-and-shows-its-source/contract.md), [An Ingested Scaffold Opens As A Tree](../../../../guarantees/authoring/an-ingested-scaffold-opens-as-a-tree/contract.md), [Every Hover Hint Is Drawn In The App Theme](../../../../guarantees/authoring/every-hover-hint-is-drawn-in-the-app-theme/contract.md), [Markdown Quotes And Task Lists Are Read As Prose](../../../../guarantees/authoring/markdown-quotes-and-task-lists-are-read-as-prose/contract.md), [The editor keeps its space](../../../../guarantees/authoring/the-editor-keeps-its-space/contract.md), [The Gutters Never Skip A Number](../../../../guarantees/authoring/the-gutters-never-skip-a-number/contract.md), [The Measure Says What It Measures](../../../../guarantees/authoring/the-measure-says-what-it-measures/contract.md), [A Breakpoint That Is Not Bound Yet Is Not Refused](../../../../guarantees/debugging/a-breakpoint-that-is-not-bound-yet-is-not-refused/contract.md), [A Hover Is Rendered, Not Dumped](../../../../guarantees/editor-intelligence/a-hover-is-rendered-not-dumped/contract.md), [Stepping A Table Replays The Order The Host Chose](../../../../guarantees/execution/stepping-a-table-replays-the-order-the-host-chose/contract.md), [Ingested Bytes Are Editable And Never Report As Yours](../../../../guarantees/lineage/ingested-bytes-are-not-yours/contract.md), [Three Provenances Are Drawn Apart, And Any Subset Can Be Shown](../../../../guarantees/lineage/three-provenances-are-drawn-apart/contract.md).

This literal construction preserves embedded document syntax and exact file bytes. Its internal reasoning boundaries still need editorial review.

### Compare botanical themes without changing the reading layout

Fern keeps a warm near-white ground with sage surfaces; Forest uses green charcoal
with moss accents. These are optional explorations for engineers reading and
editing long documents. Existing logo assets, system fonts, type scale, spacing
and radii stay shared. No bitmap imagery or font download is required. Change
`--bg`, `--bg-raised`, `--bg-sunken`, `--fg`, `--fg-muted`, `--border` and the
accent tokens to refine either direction. Semantic status colors and syntax hues
inherit the established light or dark family rather than making all code green.

Computed sRGB contrast against the base background: Fern body 11.29:1, muted
5.50:1, accent 5.73:1; Forest body 12.58:1, muted 7.07:1, accent 8.61:1.
These measurements cover those text pairs, not every inherited syntax token or
translucent overlay. The botanical tree uses HTML buttons for keyboard selection;
its leaf shapes are decorative and current-turn text supplements its border.

The [embedded-table controls](../../../../frontends/contract.md#focused-controls-for-embedded-tables)
share a single editor line. The lower strip uses compact, inset controls so a
button's label and focus ring fit inside the native clip. Narrow strips scroll
horizontally without spending line height on a scrollbar. The
[mounted Apple witness](../../../../frontends/apps/apple-simple/Tests/ParityTests.swift.md)
checks the control bounds and keyboard access within that strip.

Draw the selection outline on the table cell so it spans the row even when its
text box is shorter than a neighboring wrapped value. The text box and inline
input still receive focus. The [browser and native bundle witness](../../../../frontends/scripts/test-simple-browser.py.md)
checks the outline on short and empty cells in a tall row.

<storycode:entry path="apps/web/src/styles.css">
/* Hickory Docs — restrained, tool-grade UI. System fonts, no framework. */

/* Theming: five explicit themes selected by `data-theme` on <html>
   (lib/theme.ts; a pre-bundle inline script in index.html sets it before
   first paint). `:root` carries the DEFAULT theme — "dark", a cool
   editor-grade palette — so an unset or garbage value can never flash the
   wrong colors. "light" and "warm-dark" override the full token set below.
   All contrast figures are against --bg: body text >= 7:1, muted >= 4.5:1. */

:root {
  color-scheme: dark;
  --bg: #1e2227;
  --bg-raised: #23282e;
  --bg-sunken: #191d21;
  --fg: #dde3ea; /* 12.4:1 on --bg */
  --fg-muted: #9aa5b1; /* 6.4:1 on --bg */
  --border: #363d45;
  --accent: #5eb0ef;
  --accent-2: #46c4bc;
  --ok: #66c07a;
  --ok-bg: #1d3226;
  --fail: #f47067;
  /* Used by the LSP error squiggle, .pane-error and .chat-error, none of
     which defined it — so `var(--danger)` resolved to nothing, the squiggle's
     gradient was invalid at computed-value time, and an error underline
     rendered with NO COLOUR while the warning (which had a fallback) showed
     up fine. */
  --danger: #f47067;
  --warn: #d9a13f;
  --fail-bg: #3b2422;
  --stale: #d0a253;
  --stale-bg: #342a17;
  --neutral-bg: #2a3138;
  --term-bg: #16191d;
  --term-fg: #d8dee6;
  --term-cmd: #8fd0a0;
  --term-prompt: #6f8f7a;
  --term-err: #e79088;
  --term-exit: #e7b568;
  --shadow: 0 1px 3px rgba(0, 0, 0, 0.5);
  /* Line diff (actual vs expected output): softer than --fail/--ok so a
     multi-line diff does not read as a wall of alarms. */
  --diff-del: #e5837a;
  --diff-ins: #79c98a;
  /* "Other occurrences of this symbol" (LSP documentHighlight). */
  --lsp-highlight: rgba(140, 150, 180, 0.18);
  /* Syntax token palette — shared by Document + Output views. Tuned for the
     cool ground: keyword blue / type teal / function violet / string green
     stay separable side by side. */
  --tok-keyword: #5eb0ef;
  --tok-string: #7fce8e;
  --tok-comment: #808c99;
  --tok-literal: #d9ab68;
  --tok-type: #4ec9b0;
  --tok-function: #b8a7f5;
  --tok-property: #7cc0da;
  --tok-tag: #6cb6ff;
  --tok-meta: #8a95a1;
  --tok-operator: #9aa5b1;
  /* Parameters, which only a language server can identify: close to the
     property tone but distinguishable, since the two sit side by side in a
     method body. */
  --tok-parameter: #c9b6f0;
  --tok-invalid: #f47067;
  /* Lineage ribbon palette (Split view) — one stable color per source
     fragment; hues spread so the bands stay tellable-apart at the 0.3–0.75
     opacities the overlay draws them at. Keep in sync with
     RIBBON_PALETTE_SIZE. */
  --ribbon-0: #6cb6ff;
  --ribbon-1: #46c4bc;
  --ribbon-2: #8ace6e;
  --ribbon-3: #b8a7f5;
  --ribbon-4: #e0a35f;
  --ribbon-5: #e5849b;
  /* The two OTHER provenances, each one hue, never from the lineage palette:
     context (what the model had in front of it) and declared (what the
     author says it cites). Stroke pattern does the rest — see
     .ribbon-family-context / -declared. */
  --ribbon-context: #f2b84b;
  --ribbon-declared: #9aa3ad;
  /* Editor chrome shared by every editor (editor/chrome.ts): the
     selection wash and the find-panel hit colours. */
  --select-bg: #2b4a6f;
  --search-hit: #5a4a24;
  --search-hit-on: #8a6f2c;
}

/* "light" — the original warm paper palette. */
:root[data-theme="light"],
:root[data-theme="fern"] {
  color-scheme: light;
  --bg: #faf9f7;
  --bg-raised: #ffffff;
  --bg-sunken: #f1efeb;
  --fg: #21201d;
  --fg-muted: #6f6a61;
  --border: #dcd8d0;
  --accent: #7a5c2e;
  --accent-2: #4a6b8a;
  --ok: #2c7a4b;
  --ok-bg: #e4f2e9;
  --fail: #b3372f;
  --danger: #b3372f;
  --warn: #b8860b;
  --fail-bg: #f9e7e5;
  --stale: #9a6b16;
  --stale-bg: #f6ecd7;
  --neutral-bg: #ecebe7;
  --term-bg: #1c1b19;
  --term-fg: #e8e5df;
  --term-cmd: #8fd0a0;
  --term-prompt: #6f8f7a;
  --term-err: #e79088;
  --term-exit: #e7b568;
  --shadow: 0 1px 3px rgba(30, 25, 15, 0.08);
  --diff-del: #b0554c;
  --diff-ins: #4a7d5f;
  --lsp-highlight: rgba(120, 120, 160, 0.18);
  --tok-keyword: #8a5a20;
  --tok-string: #2c7a4b;
  --tok-comment: #8f887b;
  --tok-literal: #9a6b16;
  --tok-type: #4a6b8a;
  --tok-function: #5f5a9e;
  --tok-property: #446b7a;
  --tok-tag: #7a5c2e;
  --tok-meta: #857f72;
  --tok-operator: #6f6a61;
  --tok-parameter: #6b5d8a;
  --tok-invalid: #b3372f;
  --ribbon-0: #7a5c2e;
  --ribbon-1: #4a6b8a;
  --ribbon-2: #2c7a4b;
  --ribbon-3: #5f5a9e;
  --ribbon-4: #9a6b16;
  --ribbon-5: #446b7a;
  --ribbon-context: #e0a63f;
  --ribbon-declared: #8a939c;
  --select-bg: #cfe0f5;
  --search-hit: #f5e4bd;
  --search-hit-on: #e8c878;
}

/* "warm-dark" — the original sepia dark palette, kept as a choice. */
:root[data-theme="warm-dark"] {
  color-scheme: dark;
  --bg: #161512;
  --bg-raised: #1e1d1a;
  --bg-sunken: #12110f;
  --fg: #e6e3dc;
  --fg-muted: #98938a;
  --border: #35332e;
  --accent: #c9a45e;
  --accent-2: #8db0cf;
  --ok: #6dbb8d;
  --ok-bg: #1c2f24;
  --fail: #e08a80;
  --danger: #e08a80;
  --warn: #d8a13a;
  --fail-bg: #38201d;
  --stale: #d3a54a;
  --stale-bg: #33290f;
  --neutral-bg: #26241f;
  --term-bg: #101010;
  --term-fg: #dedbd4;
  --term-cmd: #8fd0a0;
  --term-prompt: #6f8f7a;
  --term-err: #e79088;
  --term-exit: #e7b568;
  --shadow: 0 1px 3px rgba(0, 0, 0, 0.5);
  --diff-del: #e08a80;
  --diff-ins: #6dbb8d;
  --lsp-highlight: rgba(150, 145, 170, 0.2);
  --tok-keyword: #c9a45e;
  --tok-string: #6dbb8d;
  --tok-comment: #7f7a6e;
  --tok-literal: #d3a54a;
  --tok-type: #8db0cf;
  --tok-function: #a89ed6;
  --tok-property: #7fb0a8;
  --tok-tag: #c9a45e;
  --tok-meta: #8c877d;
  --tok-operator: #98938a;
  --tok-parameter: #b3a6d1;
  --tok-invalid: #e08a80;
  --ribbon-0: #c9a45e;
  --ribbon-1: #8db0cf;
  --ribbon-2: #6dbb8d;
  --ribbon-3: #a89ed6;
  --ribbon-4: #d3a54a;
  --ribbon-5: #7fb0a8;
  --ribbon-context: #e0a63f;
  --ribbon-declared: #8a939c;
  --select-bg: #4a3f28;
  --search-hit: #5c4a22;
  --search-hit-on: #8f7333;
}

/* Botanical alternatives reuse the established semantic/syntax palette for their
   light/dark family. These tokens swap the working surfaces, not typography or
   density: a theme change never moves the document under the reader. */
:root[data-theme="fern"] {
  color-scheme: light;
  --bg: #f3f5ee;
  --bg-raised: #fafbf6;
  --bg-sunken: #e8ede2;
  --fg: #28382c;
  --fg-muted: #586750;
  --border: #cbd4c3;
  --accent: #426943;
  --accent-2: #516e7a;
  --neutral-bg: #e1e8da;
  --select-bg: #d3e1c9;
  --search-hit: #e9dfb5;
  --search-hit-on: #d5c787;
  --tok-keyword: #426943;
  --tok-tag: #426943;
  --tok-comment: #65735e;
  --tok-meta: #65735e;
  --ribbon-0: #426943;
}
:root[data-theme="forest"] {
  color-scheme: dark;
  --bg: #1b2521;
  --bg-raised: #222e27;
  --bg-sunken: #16201c;
  --fg: #e0e8de;
  --fg-muted: #a3b29f;
  --border: #3c4c3f;
  --accent: #aec892;
  --accent-2: #9cbdbe;
  --neutral-bg: #2c3b30;
  --ok-bg: #243b2b;
  --term-bg: #131c18;
  --select-bg: #40553b;
  --search-hit: #554c2e;
  --search-hit-on: #75663b;
  --tok-keyword: #aec892;
  --tok-type: #9cbdbe;
  --tok-tag: #aec892;
  --tok-comment: #a3b29f;
  --tok-meta: #a3b29f;
  --ribbon-0: #aec892;
}

.hickory-tree__controls { display: flex; align-items: center; flex-wrap: wrap; gap: .5rem; padding: .35rem .5rem; }
.hickory-tree__controls button[aria-pressed="true"] { color: var(--accent); font-weight: 600; }
.hickory-tree__canvas { overflow: auto; max-height: 65vh; min-height: 180px; background: var(--bg-sunken); border-radius: 6px; }
.hickory-tree__canvas svg { display: block; margin: auto; }
.hickory-tree__branch { fill: none; stroke: var(--fg-muted); opacity: .35; stroke-linecap: round; }
.hickory-tree__branch--on { stroke: var(--accent); opacity: .9; }
.hickory-tree__leaf { fill: var(--accent); opacity: .6; }
.hickory-tree__node { width: 172px; height: 58px; overflow: hidden; border: 1px solid var(--border); border-radius: 8px; background: var(--bg-raised); color: var(--fg); text-align: left; font: inherit; font-size: 12px; padding: 6px 9px; cursor: pointer; }
.hickory-tree__node[aria-current="true"] { border: 2px solid var(--accent); }
.hickory-tree__node:hover, .hickory-tree__node:focus-visible { outline: 2px solid var(--accent); outline-offset: -2px; }
.hickory-tree__node span { display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }

* {
  box-sizing: border-box;
}

body {
  margin: 0;
  background: var(--bg);
  color: var(--fg);
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, "Helvetica Neue", sans-serif;
  font-size: 15px;
  line-height: 1.55;
}

.mono,
code,
pre {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, "Liberation Mono", monospace;
}

.app {
  min-height: 100vh;
  display: flex;
  flex-direction: column;
}

.content {
  flex: 1;
  min-height: 0;
}

/* --- buttons, chips, forms --- */
.btn {
  font: inherit;
  font-size: 0.86rem;
  padding: 0.32rem 0.75rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg-raised);
  color: var(--fg);
  cursor: pointer;
}

.btn:hover:not(:disabled) {
  border-color: var(--fg-muted);
}

.btn:disabled {
  opacity: 0.5;
  cursor: default;
}

.btn-primary {
  background: var(--accent);
  border-color: var(--accent);
  color: var(--bg-raised);
}

.btn-link {
  border: none;
  background: none;
  color: var(--fg-muted);
  padding: 0.25rem 0.4rem;
}

.btn-link:hover {
  color: var(--fg);
}

.btn.on {
  border-color: var(--accent);
  color: var(--accent);
}

.btn-icon {
  padding: 0.15rem 0.5rem;
  font-size: 0.8rem;
}

.chip {
  font-size: 0.72rem;
  padding: 0.1rem 0.55rem;
  border-radius: 999px;
  background: var(--neutral-bg);
  color: var(--fg-muted);
  white-space: nowrap;
}

.chip-ok { background: var(--ok-bg); color: var(--ok); }
.chip-failed { background: var(--fail-bg); color: var(--fail); }
.chip-stale { background: var(--stale-bg); color: var(--stale); }
.chip-running { background: var(--stale-bg); color: var(--stale); }
.chip-public { background: var(--ok-bg); color: var(--ok); }

input,
textarea {
  font: inherit;
  color: var(--fg);
  background: var(--bg-raised);
  border: 1px solid var(--border);
  border-radius: 6px;
  padding: 0.45rem 0.6rem;
}

input:focus,
textarea:focus {
  outline: 2px solid var(--accent);
  outline-offset: -1px;
}

.muted { color: var(--fg-muted); }
.error { color: var(--fail); }

/* --- auth --- */
.auth-page {
  display: grid;
  place-items: center;
  min-height: calc(100vh - 3rem);
  padding: 2rem 1rem;
}

.auth-card {
  width: min(22rem, 100%);
  display: flex;
  flex-direction: column;
  gap: 0.9rem;
  background: var(--bg-raised);
  border: 1px solid var(--border);
  border-radius: 10px;
  padding: 2rem;
  box-shadow: var(--shadow);
}

.auth-card label {
  display: flex;
  flex-direction: column;
  gap: 0.3rem;
  font-size: 0.85rem;
  color: var(--fg-muted);
}

.auth-tagline {
  margin: -0.5rem 0 0.25rem;
  color: var(--fg-muted);
  font-size: 0.9rem;
}

/* --- projects: a Drive-style rail + main pane --- */
.drive-page {
  display: flex;
  height: calc(100vh - 3rem);
}

.drive-rail {
  width: 16rem;
  flex: none;
  display: flex;
  flex-direction: column;
  gap: 0.6rem;
  background: var(--bg-sunken);
  border-right: 1px solid var(--border);
  padding: 1.1rem 0.9rem;
  overflow-y: auto;
}

.drive-rail-header {
  display: flex;
  align-items: center;
  gap: 0.45rem;
  color: var(--fg-muted);
  font-size: 0.72rem;
  text-transform: uppercase;
  letter-spacing: 0.07em;
  font-weight: 650;
  padding: 0 0.15rem 0.3rem;
}

.drive-rail-header svg { color: var(--accent); }

.drive-new-btn {
  font: inherit;
  font-weight: 600;
  font-size: 0.88rem;
  text-align: left;
  padding: 0.55rem 0.9rem;
  border: 1px solid var(--accent);
  border-radius: 999px;
  background: var(--accent);
  color: var(--bg-raised);
  cursor: pointer;
}

.drive-new-btn:hover { opacity: 0.92; }

.drive-new-form { padding: 0 0.1rem; }

.drive-rail-loading { padding: 0 0.15rem; }

.drive-project-list {
  list-style: none;
  margin: 0.3rem 0 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 0.1rem;
}

.drive-project-row {
  width: 100%;
  display: flex;
  align-items: center;
  gap: 0.5rem;
  font: inherit;
  font-size: 0.86rem;
  text-align: left;
  padding: 0.45rem 0.6rem;
  background: none;
  color: var(--fg);
  border: none;
  border-radius: 8px;
  cursor: pointer;
}

.drive-project-row:hover { background: var(--bg-raised); }
.drive-project-row.selected {
  background: var(--bg-raised);
  color: var(--accent);
  font-weight: 600;
}

.drive-project-icon { color: var(--fg-muted); font-size: 0.7rem; }
.drive-project-row.selected .drive-project-icon { color: var(--accent); }
.drive-project-name { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }

.drive-visibility-dot {
  width: 0.45rem;
  height: 0.45rem;
  border-radius: 999px;
  flex: none;
}
.drive-visibility-public { background: var(--ok); }
.drive-visibility-private { background: var(--fg-muted); }

.drive-main {
  flex: 1;
  min-width: 0;
  overflow-y: auto;
  padding: 1.75rem 2.25rem;
}

.drive-breadcrumb {
  color: var(--fg-muted);
  font-size: 0.85rem;
  margin: 0 0 1.1rem;
}
.drive-breadcrumb-sep { margin: 0 0.15rem; }

.drive-empty {
  height: 100%;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 0.6rem;
  color: var(--fg-muted);
}
.drive-empty svg { color: var(--border); }

@media (max-width: 44rem) {
  .drive-page { flex-direction: column; height: auto; }
  .drive-rail {
    width: auto;
    max-height: 40vh;
    border-right: none;
    border-bottom: 1px solid var(--border);
  }
}

.inline-form {
  display: flex;
  gap: 0.5rem;
}

.inline-form input { flex: 1; }

.doc-tree { margin-bottom: 1rem; }
.tree-root-row {
  justify-content: space-between;
  padding-left: 0.4rem;
  margin-bottom: 0.2rem;
}
.tree-toggle {
  display: flex;
  align-items: center;
  gap: 0.35rem;
  flex: 1;
  min-width: 0;
  background: none;
  border: none;
  padding: 0;
  font: inherit;
  color: inherit;
  cursor: pointer;
  text-align: left;
}
.tree-dir { justify-content: space-between; }
.tree-add-btn {
  background: none;
  border: none;
  color: var(--fg-muted);
  cursor: pointer;
  font-size: 0.85rem;
  line-height: 1;
  padding: 0.1rem 0.35rem;
  border-radius: 4px;
  opacity: 0;
}
.tree-row:hover .tree-add-btn,
.tree-root-row .tree-add-btn {
  opacity: 1;
}
.tree-add-btn:hover { background: var(--neutral-bg); color: var(--fg); }

/* --- document view --- */
/* The workspace is an APP SHELL, not a scrolling page: a fixed-height column
   where the document area scrolls internally and the agent dock keeps its own
   space along the bottom. Letting the page itself scroll put the dock (sticky)
   on top of the document instead of beside it, and made the editors' own
   scrollbars fight the window's. */
.doc-page {
  display: flex;
  flex-direction: column;
  height: 100vh;
  min-height: 0;
  overflow: hidden;
}

.doc-main {
  flex: 1;
  min-height: 0;
  min-width: 0;
  max-width: 52rem;
  width: 100%;
  margin: 0 auto;
  padding: 1.25rem 1.25rem 1rem;
  display: flex;
  flex-direction: column;
  overflow: hidden;
}

/* Only prose wants a measure. Split and generated code want the window. */
.doc-page.wide-mode .doc-main { max-width: none; }

.doc-toolbar {
  display: flex;
  align-items: center;
  gap: 0.75rem;
  flex-wrap: wrap;
  padding-bottom: 0.9rem;
  border-bottom: 1px solid var(--border);
  margin-bottom: 1.25rem;
}

.doc-path { font-size: 0.85rem; color: var(--fg-muted); flex: 1; }

.toolbar-actions {
  display: flex;
  align-items: center;
  gap: 0.5rem;
}

.segmented {
  display: inline-flex;
  border: 1px solid var(--border);
  border-radius: 6px;
  overflow: hidden;
}

.segmented button {
  font: inherit;
  font-size: 0.84rem;
  border: none;
  background: none;
  color: var(--fg-muted);
  padding: 0.3rem 0.7rem;
  cursor: pointer;
}

.segmented button.on {
  background: var(--neutral-bg);
  color: var(--fg);
}

.banner {
  padding: 0.6rem 0.9rem;
  border-radius: 8px;
  margin-bottom: 1rem;
  font-size: 0.9rem;
  border: 1px solid transparent;
}

.banner-pass { background: var(--ok-bg); color: var(--ok); border-color: color-mix(in srgb, var(--ok) 30%, transparent); }
.banner-fail { background: var(--fail-bg); color: var(--fail); border-color: color-mix(in srgb, var(--fail) 30%, transparent); }
.banner-pending { background: var(--neutral-bg); color: var(--fg-muted); }

/* Account-level notice (unconfirmed email). Laid out as a row so the action
   sits with the message rather than below it — this banner is persistent
   until acted on, so it must stay one line tall. */
.banner-warn {
  background: color-mix(in srgb, var(--warn) 12%, transparent);
  color: var(--fg);
  border-color: color-mix(in srgb, var(--warn) 35%, transparent);
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 1rem;
  flex-wrap: wrap;
}

/* --- blocks --- */
.blocks {
  display: flex;
  flex-direction: column;
  gap: 1.1rem;
}

.block-prose { max-width: 46rem; }
.block-prose h1 { font-size: 1.5rem; line-height: 1.25; margin: 0.5rem 0 0.75rem; }
.block-prose p { margin: 0.5rem 0; }
.block-prose code {
  background: var(--bg-sunken);
  border-radius: 4px;
  padding: 0.08em 0.32em;
  font-size: 0.88em;
}

.cell {
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-raised);
  overflow: hidden;
  box-shadow: var(--shadow);
}

.cell-header {
  display: flex;
  align-items: center;
  gap: 0.6rem;
  padding: 0.45rem 0.8rem;
  border-bottom: 1px solid var(--border);
  background: var(--bg-sunken);
  cursor: pointer;
}

.cell-container {
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.78rem;
  color: var(--fg-muted);
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.cell-lang { font-size: 0.75rem; color: var(--fg-muted); }

.cell-command {
  margin: 0;
  padding: 0.7rem 0.9rem;
  font-size: 0.85rem;
  overflow-x: auto;
  white-space: pre;
}

.cell-expect {
  border-top: 1px dashed var(--border);
  font-size: 0.82rem;
}

.cell-expect summary {
  padding: 0.4rem 0.9rem;
  color: var(--fg-muted);
  cursor: pointer;
}

.cell-expect pre {
  margin: 0;
  padding: 0.5rem 0.9rem 0.8rem;
  color: var(--fg-muted);
  overflow-x: auto;
}

.cell-figure {
  margin: 0;
  padding: 1rem 1.25rem 1.25rem;
  border-top: 1px solid var(--border);
}

.cell-figure svg {
  max-width: 100%;
  height: auto;
  display: block;
  color: var(--fg);
}

/* --- terminal / transcript --- */
.transcript {
  border-top: 1px solid var(--border);
}

/* The watching binding: an emulator, not a `<pre>`.

   The emulator is taken OUT OF FLOW, and that is load-bearing rather than
   tidiness. This panel is a CodeMirror block widget, so its width comes from
   `.cm-content`, which is a flex item with `min-width: auto` inside a
   horizontally scrolling `.cm-scroller` — it is as wide as its widest child.
   An in-flow emulator therefore measures its column, sets itself that wide,
   widens `.cm-content` by doing so, gets measured again, and runs away: this
   was watched climbing past 25000px in a browser before it was fixed. A
   `<pre>` never hit it because `word-break` meant it never exceeded its
   column. An absolutely positioned box contributes nothing to its parent's
   content width, so the measurement has a fixed point again.

   That leaves the wrapper with no height of its own, so the component sets
   one from the emulator after every write — height follows the rows the
   output actually used, capped in the component. `content-box` is explicit
   because that height is the emulator's, and the padding is this rule's. */
.watch-terminal {
  position: relative;
  box-sizing: content-box;
  padding: 0.6rem 0.9rem;
  background: var(--term-bg);
  color: var(--term-fg);
  overflow: hidden;
}
.watch-terminal .xterm {
  position: absolute;
  top: 0;
  left: 0;
  right: 0;
  padding: 0;
  max-height: none;
}
/* xterm draws a helper textarea and a cursor. There is no input path behind
   either in this binding, so neither should invite one. */
.watch-terminal .xterm-cursor-layer,
.watch-terminal .xterm .xterm-cursor {
  display: none;
}
.watch-terminal .xterm-screen {
  cursor: text;
}

/* Still used by the agent dock's streaming turn (SessionTurns), which is a
   text card and rightly so — a model's prose is not terminal output. */
.t-cursor {
  animation: blink 1.1s steps(1) infinite;
  color: var(--term-cmd);
}

@keyframes blink {
  50% { opacity: 0; }
}

/* --- sessions --- */
.session {
  border-left: 3px solid var(--border);
  padding: 0.35rem 0.9rem;
}

.session-assistant { border-left-color: var(--accent); }
.session-user { border-left-color: var(--accent-2); }

.session-role {
  font-size: 0.72rem;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--fg-muted);
}

.session-body {
  margin: 0.25rem 0 0;
  white-space: pre-wrap;
  font-family: inherit;
}

/* --- document editor (Typora-style WYSIWYG over raw .md source) ---
 *
 * NO border and NO radius. It used to be a rounded card, and the tab above it
 * was a second surface, and the document's own toolbar between them was a
 * third — so the tab appeared joined to the toolbar and the toolbar appeared
 * joined to nothing, while the document it was all about floated in a box
 * below. The tab strip is already drawn to read as the pane's own front edge
 * (see `.shell-tab--on`, the file-folder connection); the editor has to be
 * the surface that edge belongs to, which means being flush with it. */
.document-editor {
  overflow: hidden;
  background: var(--bg);
}

.document-editor {
  flex: 1;
  min-height: 0;
  display: flex;
}
.document-editor .cm-editor {
  flex: 1;
  min-height: 0;
  max-height: 100%;
  font-size: calc(0.95rem * var(--tab-zoom, 1));
}

.document-editor .cm-editor.cm-focused { outline: none; }

/* Prose reads like a document: proportional type, generous measure. */
.document-editor .cm-scroller {
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, "Helvetica Neue", sans-serif;
  line-height: var(--editor-document-leading, 1.45);
}

/* The editor uses the full pane; `--prose-wrap` supplies the reader's measure. */
.document-editor .cm-content {
  --cm-pad-x: var(--editor-pad-x, .75rem);
  max-width: none;
  margin: 0;
  padding: var(--editor-pad-top, .5rem) var(--cm-pad-x) var(--editor-pad-bottom, .75rem);
  caret-color: var(--fg);
  position: relative;
}

/* The measure, applied per LINE rather than to the page, so the line below
   can opt out of it. */
.document-editor .cm-line,
.output-editor .cm-line,
.plain-file .cm-line {
  max-width: var(--prose-wrap, 46rem);
}

/* Code keeps its lines and takes the whole pane.
 *
 * A shell command broken across two rows is a command you can no longer read
 * as one thing, and wrapping destroys any block whose meaning is in its
 * columns. So a code line drops the measure, stops wrapping, and overflows
 * into the horizontal scroll the scroller already provides. */
.cm-code-line {
  max-width: none;
  white-space: pre;
  width: max-content;
  min-width: 100%;
}

/* The margin line: dotted, quiet, and never in the way of a click. It is the
   editor's half of the ruler's marker — the two are drawn from the same
   character width, so they cannot drift apart. */
.document-editor .cm-content::before,
.output-editor .cm-content::before,
.plain-file .cm-content::before {
  content: "";
  position: absolute;
  top: 0;
  bottom: 0;
  left: calc(var(--cm-pad-x, 2.5rem) + var(--prose-wrap, 46rem));
  border-left: 1px dotted var(--border);
  pointer-events: none;
}

/* The ruler: a measuring stick above the text, aligned to the text rather
   than to its own box, because the gutter's width changes with the line
   count. Display-only apart from the marker. */
.editor-ruler {
  position: relative;
  height: 1.1rem;
  flex: 0 0 auto;
  border-bottom: 1px solid var(--border);
  background: var(--bg-raised);
  overflow: hidden;
  user-select: none;
}
.editor-ruler__ticks {
  position: absolute;
  inset: 0;
  pointer-events: none;
}
.editor-ruler__tick {
  position: absolute;
  top: 0;
  bottom: 0;
  width: 1px;
  background: var(--border);
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.58rem;
  line-height: 1.1rem;
  color: var(--fg-muted);
  /* The number sits to the right of its own tick, which is what makes the
     tick mark the column rather than the label's centre. */
  padding-left: 2px;
  white-space: nowrap;
}
.editor-ruler__tick--labelled { background: var(--fg-muted); }

/* The unit, in the lane the gutter occupies below the ruler. Small and quiet:
   it is there to be read once and then never again. */
.editor-ruler__unit {
  position: absolute;
  left: 4px;
  top: 0;
  line-height: 1.1rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.55rem;
  letter-spacing: 0.02em;
  color: var(--fg-muted);
  opacity: 0.7;
  pointer-events: none;
}

/* 45–75 characters per line: the comfortable range for continuous reading.
   Shaded rather than labelled, so it reads as a region the marker is inside
   or outside of rather than as two more numbers to parse. */
.editor-ruler__band {
  position: absolute;
  top: 0;
  bottom: 0;
  background: var(--accent);
  opacity: 0.08;
  pointer-events: none;
}
.editor-ruler__marker {
  position: absolute;
  top: 0;
  transform: translateX(-50%);
  height: 1.1rem;
  line-height: 1rem;
  padding: 0 2px;
  border: none;
  background: none;
  color: var(--fg-muted);
  font-size: 0.7rem;
  cursor: ew-resize;
  touch-action: none;
}
.editor-ruler__marker:hover,
.editor-ruler__marker:focus-visible,
.editor-ruler__marker--dragging { color: var(--accent); outline: none; }

/* Inside a table the same strip names the table's columns. A measuring stick
   over a grid is measuring the wrong thing — a column is not a character
   count — and this is where a spreadsheet has always put its letters. */
.editor-ruler--columns { background: var(--bg-sunken); }
.editor-ruler__columns { position: absolute; inset: 0; pointer-events: none; }
.editor-ruler__column {
  position: absolute;
  top: 0;
  bottom: 0;
  display: flex;
  align-items: center;
  justify-content: center;
  border-right: 1px solid var(--border);
  font-size: 0.62rem;
  line-height: 1;
  color: var(--fg-muted);
  overflow: hidden;
}
.editor-ruler__column:first-child { border-left: 1px solid var(--border); }

/* Headings: big type, `#` marks stay visible but dimmed. */
.cm-md-heading { font-weight: 650; line-height: 1.3; }
.cm-md-h1 { font-size: 1.8em; padding-top: 0.4em; }
.cm-md-h2 { font-size: 1.45em; padding-top: 0.35em; }
.cm-md-h3 { font-size: 1.2em; padding-top: 0.3em; }
.cm-md-h4, .cm-md-h5, .cm-md-h6 { font-size: 1.05em; }
/* Borrow the surrounding empty rows without changing their source coordinates. */
.cm-md-compact-heading { padding-top: 0; padding-bottom: 0; }
.cm-md-h1.cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.4) / 1.8); }
.cm-md-h2.cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.4) / 1.45); }
.cm-md-h3.cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.4) / 1.2); }
:is(.cm-md-h4, .cm-md-h5, .cm-md-h6).cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.4) / 1.05); }

.cm-md-mark {
  color: var(--fg-muted);
  opacity: 0.55;
  font-weight: 400;
}

.cm-md-strong { font-weight: 700; }
.cm-md-em { font-style: italic; }
.cm-md-code {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.88em;
  background: var(--bg-sunken);
  border-radius: 4px;
  padding: 0.05em 0.25em;
}

/* Links and images.
 *
 * The label is lit and the punctuation is dimmed by the same `.cm-md-mark`
 * every other markdown delimiter uses — nothing is hidden, because the source
 * is what is being edited. The underline is dotted rather than solid so a
 * link in a paragraph reads as a destination without turning prose into a
 * page of blue. */
.cm-md-link {
  color: var(--accent);
  text-decoration: underline;
  text-decoration-style: dotted;
  text-underline-offset: 2px;
  cursor: pointer;
}
.cm-md-link-mark { cursor: pointer; }

/* The picture, drawn UNDER the line that references it: the markdown stays
   visible and editable above it, so there is no state where the text is
   hidden behind a widget. Capped so a screenshot from a 6K display does not
   push the next paragraph off the screen. */
.cm-md-image {
  /* Padding rather than a vertical margin: this is a block widget, and
     CodeMirror measures one with `getBoundingClientRect()`, so a margin around
     it is height the height map never learns about — drifting every line below
     the picture away from its own line number. The border is on the <img>, so
     the gap can simply move inside. */
  padding: 0.35rem 0 0.5rem;
  max-width: var(--prose-wrap, 46rem);
}
.cm-md-image img {
  display: block;
  max-width: 100%;
  max-height: 24rem;
  object-fit: contain;
  object-position: left;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg-sunken);
}
.cm-md-image--missing {
  font-size: 0.78rem;
  color: var(--fg-muted);
  border: 1px dashed var(--border);
  border-radius: 6px;
  padding: 0.4rem 0.6rem;
}

/* A drop or paste that could not be written says so, above the ruler, until
   it is dismissed or the next one succeeds. */
.editor-asset-error {
  display: flex;
  align-items: flex-start;
  gap: 0.5rem;
  padding: 0.3rem 0.6rem;
  font-size: 0.78rem;
  color: var(--fg);
  background: var(--bg-raised);
  border-bottom: 1px solid var(--fail);
}
.editor-asset-error button {
  margin-left: auto;
  border: none;
  background: none;
  color: var(--fg-muted);
  cursor: pointer;
  font-size: 1rem;
  line-height: 1;
}

/* hick tags: visible, but subtle dimmed chrome. */
.cm-hick-chrome {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.78em;
  color: var(--fg-muted);
  opacity: 0.75;
}
.cm-hick-chrome.cm-hick-attr,
.cm-hick-attr { color: var(--accent-2); }

/* The hick:doc envelope: a line that is ONLY the wrapper tag is chrome, not
   content — shrunk and dimmed so a fresh document starts at the prose. The
   text stays present and editable. */
.cm-doc-frame-line {
  font-size: 0.7em;
  opacity: 0.4;
}

/* Hint shown inside an empty document body (decoration, not text). */
.cm-empty-doc-hint {
  color: var(--fg-muted);
  font-style: italic;
  opacity: 0.8;
  margin-left: 0.6rem;
  user-select: none;
}

/* The empty-buffer placeholder (the untitled document before it is a file). */
.document-editor .cm-placeholder {
  color: var(--fg-muted);
  font-style: italic;
  opacity: 0.8;
}

/* Exec cells: framed "cell" look via line decorations. */
.cm-cell-line {
  background: var(--bg-sunken);
  border-left: 2px solid var(--accent);
  border-right: 1px solid var(--border);
  padding-left: 0.8rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.85em;
}
.cm-cell-first {
  border-top: 1px solid var(--border);
  border-top-left-radius: 8px;
  border-top-right-radius: 8px;
  /* CM cannot measure margins; spacing must be padding (in the box). */
  padding-top: 0.2rem;
}
.cm-cell-last { border-bottom: 1px solid var(--border); }

/* File blocks: same frame, accent-2 spine. */
.cm-file-line {
  background: var(--bg-sunken);
  border-left: 2px solid var(--accent-2);
  border-right: 1px solid var(--border);
  padding-left: 0.8rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.85em;
}
.cm-file-first { border-top: 1px solid var(--border); }
.cm-file-last {
  border-bottom: 1px solid var(--border);
  border-bottom-left-radius: 8px;
  border-bottom-right-radius: 8px;
  padding-bottom: 0.2rem;
}

/* Ordinary Markdown fences are code too. Unlike a cell or a generated file,
 * they make no Hick-specific claim, so their frame is neutral; the fence's
 * info string still selects syntax colouring when the editor knows it. */
.cm-fence-line {
  background: var(--bg-sunken);
  border-left: 2px solid var(--border);
  border-right: 1px solid var(--border);
  padding-left: 0.8rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.85em;
}
.cm-fence-first {
  border-top: 1px solid var(--border);
  border-top-left-radius: 8px;
  border-top-right-radius: 8px;
  padding-top: 0.2rem;
}
.cm-fence-last {
  border-bottom: 1px solid var(--border);
  border-bottom-left-radius: 8px;
  border-bottom-right-radius: 8px;
  padding-bottom: 0.2rem;
}
.cm-fence-mark { color: var(--fg-muted); }

.cm-file-chip {
  display: inline-flex;
  align-items: center;
  gap: 0.5rem;
  padding: 0.05rem 0.5rem;
  background: var(--neutral-bg);
  border: 1px solid var(--border);
  border-radius: 999px;
  font-size: 0.72rem;
}
.cm-file-chip-path {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  color: var(--accent-2);
  font-weight: 600;
}
.cm-file-chip-lang { color: var(--fg-muted); }

/* Syntax token colors (embedded highlighting + Output view). One palette,
   both themes — see the --tok-* variables at the top. */
.tok-keyword { color: var(--tok-keyword); font-weight: 600; }
.tok-string { color: var(--tok-string); }
.tok-comment { color: var(--tok-comment); font-style: italic; }
.tok-literal { color: var(--tok-literal); }
.tok-type { color: var(--tok-type); }
.tok-function { color: var(--tok-function); }
.tok-definition { color: var(--tok-function); font-weight: 600; }
.tok-property { color: var(--tok-property); }
.tok-tag { color: var(--tok-tag); font-weight: 600; }
.tok-meta { color: var(--tok-meta); }
.tok-operator { color: var(--tok-operator); }
.tok-link { color: var(--accent-2); text-decoration: underline; }
.tok-invalid { color: var(--tok-invalid); }
/* classHighlighter fallbacks for names it emits directly. */
.tok-variableName { color: var(--fg); }
.tok-propertyName { color: var(--tok-property); }
.tok-typeName, .tok-className, .tok-namespace { color: var(--tok-type); }
.tok-number, .tok-bool, .tok-atom { color: var(--tok-literal); }
.tok-tagName, .tok-heading { color: var(--tok-tag); font-weight: 600; }
.tok-attributeName, .tok-labelName { color: var(--tok-property); }
.tok-punctuation { color: var(--tok-meta); }
.tok-docComment { color: var(--tok-comment); font-style: italic; }

/* Copy/cut fragments: a framed "fragment" card with a badge above. */
.cm-frag-line {
  background: color-mix(in srgb, var(--accent) 5%, var(--bg-sunken));
  border-left: 2px solid color-mix(in srgb, var(--accent) 55%, var(--border));
  border-right: 1px solid var(--border);
  padding-left: 0.8rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.85em;
}
.cm-frag-first { border-top: 1px solid var(--border); }
.cm-frag-last {
  border-bottom: 1px solid var(--border);
  border-bottom-left-radius: 8px;
  border-bottom-right-radius: 8px;
  padding-bottom: 0.2rem;
}
.cm-frag-cut {
  border-left-style: dashed;
  opacity: 0.75;
}

.cm-frag-chip {
  display: inline-flex;
  align-items: baseline;
  gap: 0.4rem;
  padding: 0.02rem 0.5rem;
  background: var(--neutral-bg);
  border: 1px solid var(--border);
  border-radius: 999px;
  font-size: 0.7rem;
}
.cm-frag-chip-kind {
  text-transform: uppercase;
  letter-spacing: 0.06em;
  font-size: 0.68rem;
  font-weight: 650;
  color: var(--accent);
}
.cm-frag-chip-handle {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  color: var(--accent-2);
  font-weight: 600;
}
.cm-frag-chip-lang { color: var(--fg-muted); }
.cm-frag-chip-hidden {
  margin-left: auto;
  color: var(--fg-muted);
  font-style: italic;
}
.cm-frag-chip-cut { border-style: dashed; }

/* Paste: inline selector chip; clicking selects the referenced fragment. */
.cm-paste-chip {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.78em;
  color: var(--accent-2);
  background: color-mix(in srgb, var(--accent-2) 10%, transparent);
  border: 1px solid color-mix(in srgb, var(--accent-2) 30%, var(--border));
  border-radius: 999px;
  padding: 0.05em 0.45em;
  cursor: pointer;
}
.cm-paste-chip:hover {
  background: color-mix(in srgb, var(--accent-2) 18%, transparent);
}

/* Conditional / declarative banners (hick:when, hick:feature, session turns). */
.cm-hick-banner {
  display: inline-flex;
  align-items: baseline;
  gap: 0.4rem;
  padding: 0.02rem 0.5rem;
  border: 1px solid var(--border);
  border-left: 3px solid var(--stale);
  border-radius: 999px;
  background: color-mix(in srgb, var(--stale) 6%, var(--bg-raised));
  font-size: 0.7rem;
}
.cm-hick-banner-label {
  text-transform: uppercase;
  letter-spacing: 0.06em;
  font-size: 0.68rem;
  font-weight: 650;
  color: var(--stale);
}
.cm-hick-banner-detail {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  color: var(--fg);
}
.cm-hick-banner-feature {
  border-left-color: var(--accent);
  background: color-mix(in srgb, var(--accent) 6%, var(--bg-raised));
}
.cm-hick-banner-feature .cm-hick-banner-label { color: var(--accent); }
/* ---- session turns: the conversation, rendered where it lives ----
   A hick:session document IS the conversation. These frames make it read as
   one inside the editor while every byte stays ordinary, editable text — the
   whole point being that you can edit what the agent said and re-run from
   there, which a chat transcript will never let you do. */
.cm-hick-banner-turn-you,
.cm-hick-banner-turn-user { border-left-color: var(--accent); background: color-mix(in srgb, var(--accent) 7%, var(--bg-raised)); }
.cm-hick-banner-turn-user .cm-hick-banner-label { color: var(--accent); }
.cm-hick-banner-turn-assistant { border-left-color: var(--accent-2); background: color-mix(in srgb, var(--accent-2) 7%, var(--bg-raised)); }
.cm-hick-banner-turn-assistant .cm-hick-banner-label { color: var(--accent-2); }
.cm-hick-banner-turn-action,
.cm-hick-banner-turn-tool { border-left-color: var(--fg-muted); background: var(--neutral-bg); }
.cm-hick-banner-turn-action .cm-hick-banner-label,
.cm-hick-banner-turn-tool .cm-hick-banner-label { color: var(--fg-muted); }
.cm-hick-banner-turn-observation,
.cm-hick-banner-turn-tool-result { border-left-color: var(--ok); background: color-mix(in srgb, var(--ok) 6%, var(--bg-raised)); }
.cm-hick-banner-turn-observation .cm-hick-banner-label,
.cm-hick-banner-turn-tool-result .cm-hick-banner-label { color: var(--ok); }

/* Turn bodies. Prose keeps the document's proportional type; anything the
   machine produced or consumed switches to mono, because it is code. */
.cm-turn-line {
  border-left: 3px solid transparent;
  padding-left: 0.7rem;
}
.cm-turn-user { border-left-color: color-mix(in srgb, var(--accent) 40%, transparent); }
.cm-turn-assistant { border-left-color: color-mix(in srgb, var(--accent-2) 40%, transparent); }
.cm-turn-action,
.cm-turn-tool {
  border-left-color: color-mix(in srgb, var(--fg-muted) 45%, transparent);
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.88em;
}
.cm-turn-observation,
.cm-turn-tool-result {
  border-left-color: color-mix(in srgb, var(--ok) 45%, transparent);
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.85em;
  color: var(--fg-muted);
}
.cm-turn-reasoning {
  border-left-color: color-mix(in srgb, var(--fg-muted) 35%, transparent);
  font-style: italic;
  color: var(--fg-muted);
}
/* What the harness put in front of the model (hick:context, from an
   imported transcript): quiet, mono, the ribbon-context colour. */
.cm-turn-context {
  border-left-color: color-mix(in srgb, var(--ribbon-context, var(--fg-muted)) 45%, transparent);
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.85em;
  color: var(--fg-muted);
}
.cm-hick-banner-turn-context { border-left-color: var(--ribbon-context, var(--fg-muted)); background: var(--neutral-bg); }
.cm-hick-banner-turn-context .cm-hick-banner-label { color: var(--ribbon-context, var(--fg-muted)); }

/* ---- speech bubbles: a session read as the conversation it is ----
   Each top-level turn is a bubble, both voices left-aligned, drawn with
   a line class:
   the line numbers count through it, the ribbons and braces still land on
   it, the tags are in it, and the caret goes anywhere. A bubble is a COLUMN
   (every line the same width) rather than shrink-wrapped per line, because
   lines are separate boxes and a ragged background is not a bubble. Both
   voices share the same column inside the prose measure.
   Padding, never margin, for the vertical gaps: CodeMirror's height map
   measures the line box and a margin is outside it. */
.document-editor .cm-bubble {
  /* The column both sides share: the prose measure, or the pane when the
     pane is narrower — a bubble that ran under the right rail would be a
     bubble with its tail cut off. */
  --bubble-col: min(var(--prose-wrap, 46rem), 100%);
  --chat-bg: var(--bg);
  border-left: 0;
  max-width: calc(var(--bubble-col) * 0.8);
  padding: 0 0.8rem;
  background: var(--bubble);
}
/* Both voices align left; colour identifies the speaker. */
.document-editor .cm-bubble-you {
  --bubble: color-mix(in srgb, var(--accent) 20%, var(--bg));
  margin-left: 0;
  text-align: left;
}
.document-editor .cm-bubble-agent {
  --bubble: var(--bg-raised);
  text-align: left;
}
/* Code pasted into what you said still reads left-to-right. */
.document-editor .cm-bubble-you.cm-code-line { text-align: left; }
/* A code line normally refuses to wrap and takes the whole pane; inside a
   bubble it wraps instead, because a command poking out of the bubble it is
   in reads as a broken bubble, not as a long command. */
.document-editor .cm-bubble.cm-code-line { min-width: 0; width: auto; white-space: pre-wrap; }
.cm-bubble-first {
  padding-top: 0.35rem;
  border-top-left-radius: 16px;
  border-top-right-radius: 16px;
}
.cm-bubble-last {
  position: relative;
  padding-bottom: 0.35rem;
  border-bottom-left-radius: 16px;
  border-bottom-right-radius: 16px;
}
/* The tail: the bubble's colour blob and the page's, overlapping, exactly as
   the dock's bubbles draw theirs. */
.cm-bubble-last::before,
.cm-bubble-last::after { content: ""; position: absolute; bottom: 0; height: 18px; pointer-events: none; }
.cm-bubble-last::before { width: 18px; background: var(--bubble); }
.cm-bubble-last::after { width: 10px; background: var(--chat-bg); }
.cm-bubble-agent.cm-bubble-last::before { left: -7px; border-bottom-right-radius: 15px; }
.cm-bubble-agent.cm-bubble-last::after { left: -10px; border-bottom-right-radius: 10px; }
.cm-bubble-you.cm-bubble-last::before { left: -7px; border-bottom-right-radius: 15px; }
.cm-bubble-you.cm-bubble-last::after { left: -10px; border-bottom-right-radius: 10px; }
/* Breathing room between one bubble and the next: a transparent top border
   on the first line (inside the line box, so the height map is right) with
   the background clipped to the padding box so it does not paint under it. */
.cm-bubble { background-clip: padding-box; }
.cm-bubble-first { border-top: 0.5rem solid transparent; }
/* Inside a bubble the tag chrome steps further back — the chip at the start
   of the line is the caption; the tag is the record. */
.document-editor .cm-bubble .cm-hick-chrome { opacity: 0.55; }
/* The chip leads the line: a gap after it, none before. */
.document-editor .cm-bubble .cm-inline-annotation:first-child { margin-left: 0; margin-right: 0.45rem; }
/* A nested frame inside a bubble keeps its spine; the bubble's own left
   padding already stands in for the outer one. */
.cm-bubble.cm-turn-tool,
.cm-bubble.cm-turn-action { border-left: 3px solid color-mix(in srgb, var(--fg-muted) 45%, transparent); }

/* The hick:when gated region: a quiet amber spine down its whole extent. */
.cm-when-line {
  border-left: 3px solid color-mix(in srgb, var(--stale) 45%, transparent);
  padding-left: 0.7rem;
}

/* Inline directive token chips (var, val, substitute, volume, secret, …). */
.cm-hick-token {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.78em;
  color: var(--fg-muted);
  background: var(--neutral-bg);
  border: 1px solid var(--border);
  border-radius: 5px;
  padding: 0.05em 0.35em;
}
.cm-token-secret {
  color: var(--stale);
  background: var(--stale-bg);
  border-color: color-mix(in srgb, var(--stale) 35%, var(--border));
}
.cm-token-deny,
.cm-token-exclude {
  color: var(--fail);
  background: color-mix(in srgb, var(--fail) 7%, var(--bg-raised));
}
.cm-token-allow,
.cm-token-include {
  color: var(--ok);
  background: color-mix(in srgb, var(--ok) 7%, var(--bg-raised));
}

/* Cell panel widget (run/status/transcript below each exec cell). */
.cell-panel {
  border: 1px solid var(--border);
  border-top: none;
  border-left: 2px solid var(--accent);
  border-radius: 0 0 8px 8px;
  background: var(--bg-raised);
  padding: 0.5rem 0.8rem 0.7rem;
  margin-bottom: 0.75rem;
  font-size: 0.85rem;
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
}
.cell-panel-bar {
  display: flex;
  align-items: center;
  gap: 0.6rem;
}
.cell-verified {
  font-size: 0.75rem;
  color: var(--ok);
  white-space: nowrap;
}
/* Same accent as the Output pane's `.cm-prov-ingested` lineage highlight —
   one visual language for "these bytes came from a run, not this
   document's author" across both views. */
.cell-ingested {
  font-size: 0.75rem;
  color: var(--accent-3, var(--accent-2));
  white-space: nowrap;
}
.cell-panel .transcript { margin-top: 0.5rem; }

/* Failed expectation: compact line diff of actual output vs the expect body
   (the one case where a second copy of the output earns its place). */
.cell-diff {
  margin-top: 0.5rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  overflow: hidden;
}
.cell-diff-title {
  padding: 0.25rem 0.7rem;
  font-size: 0.72rem;
  color: var(--fg-muted);
  background: var(--bg-sunken);
  border-bottom: 1px solid var(--border);
}
.cell-diff pre {
  margin: 0;
  padding: 0.5rem 0.7rem;
  font-size: 0.8rem;
  line-height: 1.5;
  overflow-x: auto;
}
.cell-diff .d-del { color: var(--diff-del); }
.cell-diff .d-ins { color: var(--diff-ins); }
.cell-diff .d-same { color: var(--fg-muted); }

/* Verified expect body in the SOURCE: this region IS the cell's output,
   confirmed by the last run. */
.cm-expect-verified {
  background: color-mix(in srgb, var(--ok) 9%, transparent);
  border-left: 2px solid var(--ok);
  margin-left: -2px;
}

/* A rendered diagram above its hick:diagram source.
 *
 * The picture reads as a figure — quiet frame, centred, wide enough to see —
 * and the line under it is the part that carries the weight: a diagram nothing
 * checks must not look like one that is proved. */
.diagram-panel {
  margin: 0.75rem 0 0.25rem;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  padding: 0.75rem 0.9rem 0.6rem;
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
}
.diagram-figure {
  display: flex;
  justify-content: center;
  overflow-x: auto;
}
.diagram-figure svg {
  max-width: 100%;
  height: auto;
}
.diagram-error {
  margin: 0;
  font-size: 0.82rem;
  color: var(--fail);
}
.diagram-assertions {
  margin: 0.55rem 0 0;
  padding-top: 0.45rem;
  border-top: 1px solid var(--border);
  font-size: 0.76rem;
  color: var(--ok);
}
/* Unchecked is not an error, so it is not red — it is quiet, and it says so
 * in words rather than by looking the same as a checked diagram. */
.diagram-assertions-none {
  color: var(--fg-muted);
  font-style: italic;
}
.diagram-assertions-failing {
  color: var(--fail);
  font-weight: 600;
}
.diagram-panel-unknown {
  margin: 0.5rem 0 0.25rem;
  font-size: 0.8rem;
}

/* The graph editor: a canvas in the document.
 *
 * Same frame and same assertion line as the mermaid panel — a scene is still
 * a diagram, and a drawn one must not look more (or less) authoritative than
 * a typed one. The canvas gets an explicit height because the widget it lives
 * in IS the document's height there. */
.graph-editor {
  margin: 0.75rem 0 0.25rem;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  padding: 0.5rem 0.6rem;
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
}
/* The panel takes focus on click so keys stay out of the buffer; that focus
 * is a plumbing fact, not something to draw a ring around. */
.graph-editor:focus {
  outline: none;
}
.graph-editor--loading {
  min-height: 280px;
}
.graph-editor__toolbar {
  display: flex;
  align-items: center;
  gap: 0.5rem;
  padding-bottom: 0.45rem;
  font-size: 0.78rem;
}
.graph-editor__toolbar button {
  font: inherit;
  color: var(--fg);
  background: var(--bg-sunken);
  border: 1px solid var(--border);
  border-radius: 6px;
  padding: 0.15rem 0.55rem;
  cursor: pointer;
}
.graph-editor__toolbar button:hover {
  border-color: var(--accent);
}
.graph-editor__derived {
  font-size: 0.74rem;
}
.graph-editor__refusal {
  font-size: 0.74rem;
  color: var(--fail);
}
/* The inspector: appears under the toolbar when something is selected, and
 * IS the styling surface — shape, palette swatches, arrowheads, dash, label.
 * A row of small named choices, not a colour picker: eight hues keep two
 * diagrams in one project looking like siblings. */
.graph-inspector {
  display: flex;
  align-items: center;
  gap: 0.6rem;
  padding: 0 0 0.45rem;
  font-size: 0.74rem;
  color: var(--fg-muted);
  /* Constant height on purpose: this row exists whether or not something is
   * selected, because the panel's height is the document's height there —
   * an inspector that comes and goes reflows the prose below the diagram
   * on every click. Overflow scrolls inside the row instead of wrapping. */
  min-height: 30px;
  overflow-x: auto;
  white-space: nowrap;
}
.graph-inspector__row {
  display: inline-flex;
  align-items: center;
  gap: 0.6rem;
}
.graph-inspector__hint {
  font-style: italic;
}
.graph-inspector__group {
  display: inline-flex;
  align-items: center;
  gap: 0.25rem;
}
.graph-inspector select,
.graph-inspector button,
.graph-inspector input {
  font: inherit;
  color: var(--fg);
  background: var(--bg-sunken);
  border: 1px solid var(--border);
  border-radius: 5px;
  padding: 0.1rem 0.4rem;
}
.graph-inspector__label {
  width: 9rem;
}
.graph-swatch {
  width: 16px;
  height: 16px;
  padding: 0 !important;
  border-radius: 4px !important;
  border: 1px solid var(--border) !important;
  cursor: pointer;
}
.graph-swatch:hover {
  outline: 2px solid var(--accent);
}
.graph-swatch--none {
  background: var(--bg-sunken) !important;
  color: var(--fg-muted);
  font-size: 0.7rem;
  line-height: 1;
  display: inline-flex;
  align-items: center;
  justify-content: center;
}
.graph-editor__canvas {
  border: 1px solid var(--border);
  border-radius: 6px;
  overflow: hidden;
  background: var(--bg-sunken);
}
/* The canvas owns the wheel only while the reader works in it (clicked in;
 * Escape or clicking away gives it back) — say so with the border rather
 * than leaving the mode to be discovered by a surprise zoom. */
.graph-editor__canvas--active {
  border-color: var(--accent);
}
/* React Flow paints its own pane; keep it on the app's theme. */
.graph-editor__canvas .react-flow {
  background: var(--bg-sunken);
}
.graph-node {
  box-sizing: border-box;
  /* Fill the React Flow wrapper BOTH ways: a div fills width on its own but
   * not height, and the resizer resizes the wrapper — without this a resize
   * grew the frame while the visible box kept its content height. */
  width: 100%;
  height: 100%;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 0.4rem 0.7rem;
  border: 1.5px solid var(--gn-stroke, var(--accent));
  border-radius: 6px;
  background: var(--gn-fill, var(--bg-raised));
  color: var(--fg);
  font-size: 0.8rem;
  text-align: center;
}
.graph-node--selected {
  box-shadow: 0 0 0 2px var(--accent);
}
.graph-node__open {
  margin-inline-start: 0.3rem;
  padding: 0.1rem 0.25rem;
  border: 0;
  color: inherit;
  background: transparent;
  cursor: pointer;
}
.graph-node__open:focus-visible {
  outline: 2px solid currentColor;
  outline-offset: 1px;
}
.graph-node--round,
.graph-node--pill {
  border-radius: 999px;
}
.graph-node--circle {
  border-radius: 50%;
}
/* The clipped shapes. A CSS border cannot follow a clip-path — the clip
 * cuts it off every slanted edge — so the outline is the element's own
 * background (the stroke colour) showing around an inset ::before that
 * carries the fill, both cut by the same polygon. */
.graph-node--diamond,
.graph-node--hexagon {
  border: none;
  border-radius: 0;
  background: var(--gn-stroke, var(--accent));
  position: relative;
}
.graph-node--diamond::before,
.graph-node--hexagon::before {
  content: "";
  position: absolute;
  inset: 2px;
  /* An opaque base under the fill: palette fills are translucent, and laid
   * straight over the stroke layer they read as a muddied stroke colour
   * instead of a fill. The gradient trick stacks the (possibly translucent)
   * fill over the theme's own opaque ground. */
  background-color: var(--bg-raised);
  background-image: linear-gradient(var(--gn-fill, transparent), var(--gn-fill, transparent));
}
/* Explicit polygons on the pseudo-elements rather than `clip-path: inherit`
 * — inherit-into-::before is exactly where webviews get quirky, and the two
 * copies must agree anyway. */
.graph-node--diamond::before {
  clip-path: polygon(50% 0, 100% 50%, 50% 100%, 0 50%);
}
.graph-node--hexagon::before {
  clip-path: polygon(12% 0, 88% 0, 100% 50%, 88% 100%, 12% 100%, 0 50%);
}
.graph-node--diamond > *,
.graph-node--hexagon > * {
  position: relative;
}
.graph-node--diamond {
  clip-path: polygon(50% 0, 100% 50%, 50% 100%, 0 50%);
}
.graph-node--hexagon {
  clip-path: polygon(12% 0, 88% 0, 100% 50%, 88% 100%, 12% 100%, 0 50%);
}
/* The selection halo is a box-shadow, which the clip also swallows: on the
 * clipped shapes selection brightens the outline layer instead. */
.graph-node--diamond.graph-node--selected,
.graph-node--hexagon.graph-node--selected {
  background: var(--accent);
}
.graph-node--cylinder {
  border-radius: 10px / 24px;
}
/* The connection bubbles: round, always faintly there — a target you can
 * see is a target you can aim for — and bright when the pointer is near or
 * a line is being drawn. The HIT target (14px) outsizes the visible dot.
 * Round on purpose: the resizer's corner grips are SQUARE, so what connects
 * and what resizes never look like each other. */
.graph-editor .react-flow__handle {
  width: 14px;
  height: 14px;
  background: transparent;
  border: none;
}
.graph-editor .react-flow__handle::after {
  content: "";
  position: absolute;
  inset: 4px;
  border-radius: 50%;
  background: var(--accent);
  border: 1px solid var(--bg-sunken);
  opacity: 0.45;
  transition: opacity 120ms ease;
}
.graph-editor .graph-node:hover .react-flow__handle::after,
.graph-editor .react-flow__handle:hover::after,
.graph-editor .react-flow__handle.connectingto::after,
.graph-editor .react-flow__handle.connectingfrom::after {
  opacity: 1;
}
/* The extra bubble — the free slot beside an attached line — carries no ink
 * at rest: a side with one line shows one bubble, not a queue of vacancies.
 * It appears while a connector is being dragged anywhere on the canvas
 * (that is when it is an offer), or when its node is hovered (that is how a
 * second line starts from the side). */
.graph-editor .react-flow__handle.graph-handle--extra::after {
  opacity: 0;
}
.graph-editor .graph-node--connecting .react-flow__handle.graph-handle--extra::after,
.graph-editor .graph-node:hover .react-flow__handle.graph-handle--extra::after,
.graph-editor .react-flow__handle.graph-handle--extra.connectingto::after {
  opacity: 1;
}

/* Resize grace: the corner grips are small SQUARES to look at and 16px to
 * hit, and the box's sides are a wide invisible band — the selection is
 * already drawn by the node's own halo, so the bands carry no ink, only
 * grab. Near the corner is at the corner. */
.graph-editor .react-flow__resize-control.handle {
  width: 16px;
  height: 16px;
  background: transparent;
  border: none;
  border-radius: 0;
}
.graph-editor .react-flow__resize-control.handle::after {
  content: "";
  position: absolute;
  inset: 5px;
  background: var(--accent);
  border: 1px solid var(--bg-sunken);
}
.graph-editor .react-flow__resize-control.line {
  border-color: transparent;
  border-width: 6px;
}
/* The end-grips of a line: invisible until the line is SELECTED, then a
 * soft halo at each end says "grab here to re-plug". The circle itself is
 * the hit area (its radius is the reconnect radius), so it is tinted, never
 * shrunk. Dragging from a node's dot without selecting draws a NEW line —
 * the two gestures share pixels, and selection is what tells them apart. */
.graph-editor .react-flow__edgeupdater {
  cursor: grab;
}
.graph-editor .react-flow__edge.selected .react-flow__edgeupdater {
  fill: var(--accent);
  fill-opacity: 0.22;
}
/* The label editor, on the line itself. */
.graph-edge__label-input {
  font-size: 11px;
  color: var(--fg);
  background: var(--bg-sunken);
  border: 1px solid var(--accent);
  border-radius: 4px;
  padding: 1px 5px;
  width: 8rem;
  text-align: center;
}
/* A generated picture is a door back to its source. */
.cm-md-image--sourced img {
  cursor: pointer;
}
.graph-node__rename {
  font: inherit;
  color: inherit;
  background: var(--bg-sunken);
  border: 1px solid var(--accent);
  border-radius: 4px;
  padding: 0.1rem 0.3rem;
  width: 100%;
  text-align: center;
}

/* Typeset maths.
 *
 * KaTeX brings its own stylesheet and its own fonts; everything here is about
 * how an equation sits in a document that is otherwise monospace source. The
 * colour is inherited rather than set, so an equation is the document's text
 * colour in every theme — KaTeX's own default is black, which in a dark
 * document would be an invisible equation. */
.math-panel {
  margin: 0.4rem 0 0.2rem;
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
}
.math-figure {
  display: flex;
  justify-content: center;
  /* A long equation scrolls rather than forcing the pane wider: the text
     column's width belongs to the prose. */
  overflow-x: auto;
  padding: 0.2rem 0;
}
.math-panel--empty { font-size: 0.8rem; }
/* A generated picture shown in place of the file block that writes it. The
   image is capped the same way an inline markdown picture is, so the two
   look like the same picture in two places — which they are. */
.rendered-picture {
  position: relative;
  margin: 0.35rem 0 0.5rem;
  max-width: var(--prose-wrap, 46rem);
}
.rendered-picture img {
  display: block;
  max-width: 100%;
  max-height: 24rem;
  object-fit: contain;
  object-position: left;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg-sunken);
}
/* Nothing to draw yet: the file is missing, or holds the never-run marker.
   Said in words, because a broken-image glyph names neither cause. */
.rendered-picture--empty {
  font-size: 0.78rem;
  color: var(--fg-muted);
  border: 1px dashed var(--border);
  border-radius: 6px;
  padding: 0.4rem 0.6rem;
}

.rendered-math { position: relative; }
.cm-rendered .math-panel { margin: 0; }

/* Maths rendered in place of its own source, inline or on its own lines.
   `.cm-math` is the widget; the caret reveals the LaTeX by removing it. */
.cm-math { color: var(--fg); }
.cm-math .katex { color: inherit; }
.cm-math--display {
  display: block;
  overflow-x: auto;
  padding: 0.15rem 0;
  text-align: center; /* Keep the source fallback aligned with the typeset block. */
}
/* The engine failed to LOAD (not "the LaTeX is wrong" — KaTeX draws what it
   understood for that). The source stays visible, marked as untypeset. */
.cm-math--unparsed {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  color: var(--fg-muted);
  text-decoration: underline dotted var(--fg-muted);
}

/* Executor-resolution note, inline at the end of a hick:container line.
   Faded end-of-line annotation (the inline-values pattern): every screen
   row keeps a line number, nothing wraps. */
.cm-env-inline { pointer-events: auto; }
.env-resolution {
  margin-left: 1.2em;
  font-size: 0.72rem;
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
  color: var(--fg-muted);
  opacity: 0.75;
}
.env-resolution::before { content: "· "; }
.env-resolution.warn { color: var(--diff-del); opacity: 0.95; }

/* --- output view --- */
.output-view {
  flex: 1;
  min-height: 0; display: flex; flex-direction: column; gap: 0.75rem; }

.output-tabs {
  display: flex;
  align-items: center;
  gap: 0.35rem;
}
.output-tab {
  border: 1px solid var(--border);
  border-radius: 8px 8px 0 0;
  background: var(--bg-sunken);
  color: var(--fg-muted);
  padding: 0.3rem 0.8rem;
  font-size: 0.8rem;
  cursor: pointer;
}
.output-tab.on {
  background: var(--bg-raised);
  color: var(--fg);
  border-bottom-color: var(--bg-raised);
  font-weight: 600;
}
.output-tab-spacer { flex: 1; }

.output-body {
  flex: 1;
  min-height: 0;
  display: flex;
  gap: 1rem;
  align-items: stretch;
}

/* Generated-file panes share the document file-block treatment. */
.shell-pane__body > .plain-file-pane .output-editor,
.shell-pane__body .tab-zoom > .plain-file-pane .output-editor,
.shell-pane__body .generated-pane .output-editor {
  border: 0;
  border-radius: 0;
  border-left: 2px solid var(--accent-2);
}

.recorded-authorship-status {
  flex: 0 0 auto;
  padding: 3px 8px;
  border-top: 1px solid var(--border);
  background: var(--bg-raised);
  font-size: 11px;
}

.output-editor,
.plain-file-pane .output-editor {
  flex: 1;
  min-width: 0;
  min-height: 0;
  display: flex;
  border: 1px solid var(--border);
  /* The accent rule down the left edge, exactly as a generated block has it
     inside a document. */
  border-left: 2px solid var(--accent-2);
  border-radius: 10px;
  overflow: hidden;
  background: var(--bg-sunken);
}
.output-editor .cm-editor {
  flex: 1;
  min-height: 0;
  max-height: 100%;
  font-size: calc(0.86rem * var(--tab-zoom, 1));
}

.cm-prov-active {
  background: color-mix(in srgb, var(--accent-2) 22%, transparent);
  border-radius: 2px;
}
.cm-prov-synthetic {
  background: color-mix(in srgb, var(--fg-muted) 18%, transparent);
  border-radius: 2px;
}
/* Dismissing a project-open notice is per window: the notice is a fact about
   this clone, and having dismissed it elsewhere has fixed nothing here. */
.banner__dismiss {
  flex: none;
  background: none;
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 0.1rem 0.5rem;
  font: inherit;
  font-size: 0.78rem;
  color: var(--fg-muted);
  cursor: pointer;
}
.banner__dismiss:hover {
  color: var(--fg);
}
/* The banner's verb: the fix itself, beside the sentence that names it. A
   fixable failure is a button, never a command to go and type. */
.banner__action {
  flex: none;
  background: var(--accent);
  border: 1px solid var(--accent);
  border-radius: 4px;
  padding: 0.1rem 0.6rem;
  font: inherit;
  font-size: 0.78rem;
  color: var(--bg);
  cursor: pointer;
}
.banner__action:disabled {
  opacity: 0.6;
  cursor: default;
}

/* The time slider. It sits above the columns rather than beside them: it
   changes WHICH picture you are looking at, which is not the same kind of
   control as one that changes how the picture is drawn. */
.time-slider {
  padding: 0.5rem 0.75rem;
  border-bottom: 1px solid var(--border);
}
.time-slider__control {
  display: flex;
  align-items: center;
  gap: 0.6rem;
}
.time-slider__control input[type="range"] {
  flex: 1;
  min-width: 8rem;
}
.time-slider__label {
  font-size: 0.8rem;
  color: var(--fg-muted);
}
.time-slider__stop {
  margin: 0.25rem 0 0;
  font-size: 0.82rem;
}
.time-slider__caveat {
  margin: 0.2rem 0 0;
  font-size: 0.74rem;
}
.time-slider__boundary {
  white-space: pre-wrap;
}

/* The fleet: a roster, not a presence list. A grant that is OFF is drawn as
   off rather than omitted — "this machine cannot execute" is the fact worth
   seeing, and an absent row would read as an unanswered question. */
.fleet-pane {
  padding: 0.6rem 0.8rem;
  display: flex;
  flex-direction: column;
  gap: 0.5rem;
  overflow: auto;
}
.fleet-pane__head {
  display: flex;
  align-items: baseline;
  gap: 0.6rem;
}
.fleet-pane__fp {
  font-size: 0.72rem;
}
.fleet-list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 0.3rem;
}
.fleet-machine {
  display: flex;
  align-items: center;
  gap: 0.6rem;
  flex-wrap: wrap;
  font-size: 0.84rem;
  padding: 0.25rem 0;
  border-bottom: 1px solid var(--border);
}
.fleet-machine__name {
  min-width: 8rem;
}
.fleet-machine__fp {
  font-size: 0.72rem;
}
.fleet-machine__grants {
  display: flex;
  gap: 0.3rem;
  margin-left: auto;
}
.fleet-grant {
  font-size: 0.7rem;
  padding: 0 0.35rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  color: var(--fg-muted);
  opacity: 0.5;
}
.fleet-grant--on {
  opacity: 1;
  color: var(--fg);
  border-color: color-mix(in srgb, var(--accent-2) 45%, transparent);
}

/* Pairing lives in the pane, because enrolling a machine is something you do
   standing at one — it is deliberately not reachable over the peer channel. */
.fleet-pair {
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 0.5rem 0.6rem;
  display: flex;
  flex-direction: column;
  gap: 0.4rem;
}
.fleet-pair__title {
  margin: 0;
  font-size: 0.82rem;
  font-weight: 600;
}
.fleet-pair__row {
  display: flex;
  gap: 0.4rem;
  align-items: center;
}
.fleet-pair__input {
  flex: 1;
  min-width: 0;
  font-size: 0.78rem;
  padding: 0.2rem 0.4rem;
}
.fleet-pair__hint {
  margin: 0;
  font-size: 0.74rem;
}
.fleet-pair__phrase {
  font-size: 0.9rem;
  font-weight: 600;
  letter-spacing: 0.02em;
  padding: 0.15rem 0.4rem;
  border: 1px dashed var(--border);
  border-radius: 3px;
}
.fleet-pair__fallback summary {
  font-size: 0.74rem;
  cursor: pointer;
}
.fleet-pair__invitation {
  width: 100%;
  font-size: 0.72rem;
  resize: vertical;
}
.fleet-remove {
  font-size: 0.7rem;
  padding: 0 0.35rem;
  border: 1px solid transparent;
  border-radius: 3px;
  background: none;
  color: var(--fg-muted);
  cursor: pointer;
}
.fleet-remove:hover {
  color: var(--fail);
  border-color: color-mix(in srgb, var(--fail) 40%, transparent);
}
.fleet-pane__cli {
  font-size: 0.74rem;
  border-top: 1px solid var(--border);
  padding-top: 0.4rem;
}
/* A grant is a BUTTON now, not a label: it is the thing you change. */
button.fleet-grant {
  cursor: pointer;
  background: none;
}

/* The merged view. A shared region reads as the file; a variant is visibly a
   fork in the road, because the whole point is that you can SEE where the
   sources disagree without opening two editors. */
.merged-view {
  display: flex;
  flex-direction: column;
  gap: 0.5rem;
  padding: 0.6rem 0.8rem;
  overflow: auto;
}
.merged-view__head {
  display: flex;
  align-items: baseline;
  gap: 0.6rem;
}
.merged-view__lens {
  font-size: 0.7rem;
  text-transform: uppercase;
  letter-spacing: 0.04em;
  color: var(--fg-muted);
  border: 1px dashed var(--border);
  border-radius: 3px;
  padding: 0 0.35rem;
}
.merged-view__sources {
  display: flex;
  flex-wrap: wrap;
  gap: 0.8rem;
  font-size: 0.82rem;
}
.merged-view__source {
  display: flex;
  align-items: center;
  gap: 0.3rem;
}
.merged-view__summary {
  margin: 0;
  font-size: 0.78rem;
}
.merged-view__body {
  border: 1px solid var(--border);
  border-radius: 4px;
  overflow: auto;
}
.merged-region--shared {
  margin: 0;
  padding: 0.15rem 0.6rem;
  white-space: pre-wrap;
  font-size: 0.84rem;
}
.merged-region--variant {
  margin: 0.25rem 0;
  border-top: 1px solid var(--border);
  border-bottom: 1px solid var(--border);
  background: color-mix(in srgb, var(--warn) 7%, transparent);
}
.merged-variant {
  display: grid;
  grid-template-columns: minmax(6rem, 12%) 1fr;
  gap: 0.6rem;
  padding: 0.15rem 0.6rem;
}
.merged-variant__label {
  font-size: 0.74rem;
  color: var(--fg-muted);
  align-self: start;
}
.merged-variant__text {
  margin: 0;
  white-space: pre-wrap;
  font-size: 0.84rem;
}
.merged-variant__empty {
  margin: 0;
  font-size: 0.78rem;
  font-style: italic;
}

/* The publication floor. A draft is not dimmed — it is the live end of the
   branch, and the thing worth marking is that it is still rewritable. */
.git-floor {
  margin: 0;
  padding: 0.4rem 0.7rem;
  font-size: 0.8rem;
  color: var(--fg-muted);
  border-bottom: 1px solid var(--border);
}
.git-floor__count {
  color: var(--fg);
  font-weight: 600;
}
.git-draft {
  margin-left: 0.45rem;
  padding: 0 0.35rem;
  border: 1px dashed var(--border);
  border-radius: 3px;
  font-size: 0.7rem;
  text-transform: uppercase;
  letter-spacing: 0.03em;
  color: var(--fg-muted);
}
.git-commit--draft .git-commit__sha {
  font-style: italic;
}

/* Ingested: editable, so it is highlighted rather than greyed — but its own
   hue, because these bytes came from a run and not from the person reading.
   See docs/specs/freeform/owning-what-a-scaffolder-wrote.md. */
.cm-prov-ingested {
  background: color-mix(in srgb, var(--accent-3, var(--accent-2)) 16%, transparent);
  border-bottom: 1px dashed color-mix(in srgb, var(--fg-muted) 55%, transparent);
  border-radius: 2px;
}
.cm-prov-error {
  background: color-mix(in srgb, var(--fail) 30%, transparent);
  outline: 1px solid var(--fail);
  border-radius: 2px;
}

.lineage-strip {
  overflow-y: auto;
  width: min(22rem, 32vw);
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-raised);
  padding: 0.9rem 1rem;
  font-size: 0.82rem;
}
.lineage-strip h3 {
  margin: 0 0 0.5rem;
  font-size: 0.78rem;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--fg-muted);
}
.lineage-strip ul { margin: 0; padding: 0; list-style: none; }
.lineage-strip li { margin-bottom: 0.4rem; }
.lineage-strip .btn-link { padding: 0; font-size: inherit; text-align: left; }
.prov-synthetic { color: var(--fg-muted); }

/* --- pricing --- */
.pricing-page {
  max-width: 62rem;
  margin: 0 auto;
  padding: 2.5rem 1.25rem 4rem;
  text-align: center;
}

.pricing-page h1 { margin: 0 0 0.25rem; }

.plan-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(15rem, 1fr));
  gap: 1.25rem;
  margin-top: 2rem;
  text-align: left;
}

.plan-card {
  border: 1px solid var(--border);
  border-radius: 12px;
  background: var(--bg-raised);
  padding: 1.5rem;
  display: flex;
  flex-direction: column;
  gap: 0.6rem;
  box-shadow: var(--shadow);
}

.plan-card.highlight { border-color: var(--accent); }
.plan-card h2 { margin: 0; font-size: 1.05rem; }
.plan-price { margin: 0; font-size: 1.6rem; font-weight: 650; }
.plan-desc { margin: 0; color: var(--fg-muted); font-size: 0.88rem; }

.plan-card ul {
  margin: 0;
  padding: 0 0 0 1.1rem;
  flex: 1;
  color: var(--fg-muted);
  font-size: 0.86rem;
  display: flex;
  flex-direction: column;
  gap: 0.3rem;
}

.plan-card .btn { margin-top: 0.5rem; }

.interval-toggle { margin-top: 1.5rem; }
.enterprise-note { margin-top: 2rem; font-size: 0.88rem; }
.enterprise-note a { color: var(--accent); }

/* --- folding (native CM fold framework; heights stay in the height map) ---
   The gutter's own look moved to editor/chrome.ts, as an extension every
   editor loads. It used to live here, scoped to `.document-editor`, which
   meant every OTHER editor fell through to CodeMirror's built-in light theme:
   a white gutter with dark numbers, in a dark window. Scoping the chrome to
   one editor was the mistake; the white gutter was only how it showed up. */
.cm-fold-marker {
  display: inline-block;
  cursor: pointer;
  font-size: 0.85rem;
  line-height: inherit;
  color: var(--fg-muted);
  opacity: 0.45;
  transition: transform 0.12s ease, opacity 0.12s ease;
  user-select: none;
}
.cm-fold-marker.cm-fold-open { transform: rotate(90deg); }
.cm-foldGutter .cm-gutterElement:hover .cm-fold-marker { opacity: 1; }
/* Folded-body placeholder: a quiet pill, padding-only (no margins — CM must
   be able to measure the line box exactly). */
.cm-hick-fold-placeholder {
  display: inline-block;
  padding: 0 0.55em;
  border: 1px solid var(--border);
  border-radius: 999px;
  background: var(--neutral-bg);
  color: var(--fg-muted);
  font-size: 0.8em;
  cursor: pointer;
}
.cm-hick-fold-placeholder:hover { color: var(--fg); }
/* A counted placeholder — "22 lines", "Controllers/ · 4 files, 96 lines" —
   stands for ingested bytes, so it wears the same hue as `.cm-prov-ingested`
   and the cell bar's ingest chip. One visual language for "this came from a
   run", whether the bytes are on screen or folded away. */
.cm-hick-fold-counted {
  border-color: color-mix(in srgb, var(--accent-3, var(--accent-2)) 45%, var(--border));
  background: color-mix(in srgb, var(--accent-3, var(--accent-2)) 14%, var(--neutral-bg));
  color: var(--accent-3, var(--accent-2));
  font-variant-numeric: tabular-nums;
}
.cm-hick-fold-counted:hover { color: var(--fg); }

/* --- split (lineage) view --- */

/* THE BOUNCE FIX. Every editor here wraps its lines inside a max-height box.
   When content crosses that height a vertical scrollbar appears, which narrows
   the content box, which rewraps the lines, which can drop the height back
   below the threshold — the scrollbar disappears and it starts over. That
   feedback loop is the "metastable bounce": the pane oscillates forever
   because neither state is stable. Reserving the gutter makes the content
   width identical whether or not the scrollbar is showing, so there is no
   loop to enter. */
.cm-scroller {
  scrollbar-gutter: stable;
  /* Code lines do not wrap (see .cm-code-line), so there has to be somewhere
     for a long one to go. */
  overflow-x: auto;
}

.split-view {
  position: relative;
  flex: 1;
  min-height: 0;
  display: flex;
  /* The gaps are not padding — they are the ribbon channels. Squeeze them and
     the Sankey collapses into vertical bars with nothing to follow. */
  gap: 2.75rem;
  align-items: stretch;
}
.split-pane {
  flex: 1;
  min-width: 0;
  /* Column + min-height:0 is what actually lets the editor inside shrink to
     the shell and scroll itself. Without it the pane is a block box that
     silently overflows: the editor grew to its full 12,000px and everything
     below the fold became unreachable — no scrollbar, no PageDown, nothing. */
  min-height: 0;
  display: flex;
  flex-direction: column;
}
/* The document gets the extra room; output is dense monospace. */
.split-left { flex: 1.15; }

/* ---- middle column: the file tree the ribbons pass through ---- */
.split-middle {
  flex: 0 0 12rem;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 0.6rem;
  padding-top: 0.4rem;
}
.output-tree {
  overflow-y: auto;
  scrollbar-gutter: stable;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-raised);
  padding: 0.5rem 0.35rem 0.6rem;
}
.tree-heading {
  font-size: 0.68rem;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--fg-muted);
  margin: 0 0 0.4rem 0.5rem;
  font-weight: 600;
}
.tree-list { list-style: none; margin: 0; padding: 0; }
.tree-row {
  display: flex;
  align-items: center;
  gap: 0.35rem;
  width: 100%;
  text-align: left;
  padding: 0.2rem 0.4rem;
  border-radius: 6px;
  font-size: 0.78rem;
  color: var(--fg-muted);
  background: none;
  border: none;
}
.tree-dir { cursor: default; }
.tree-icon { font-size: 0.6rem; opacity: 0.6; }
.tree-file { cursor: pointer; color: var(--fg); }
.tree-file:hover { background: var(--neutral-bg); }
/* The node a ribbon lands in: a colored spine matching its ribbons. */
.tree-file { border-left: 3px solid transparent; }
.tree-c0 { border-left-color: var(--ribbon-0); }
.tree-c1 { border-left-color: var(--ribbon-1); }
.tree-c2 { border-left-color: var(--ribbon-2); }
.tree-c3 { border-left-color: var(--ribbon-3); }
.tree-c4 { border-left-color: var(--ribbon-4); }
.tree-c5 { border-left-color: var(--ribbon-5); }
.tree-file.on {
  background: color-mix(in srgb, var(--accent) 12%, transparent);
  color: var(--fg);
  font-weight: 600;
}
.tree-name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.tree-bytes { margin-left: auto; font-size: 0.68rem; color: var(--fg-muted); }
.tree-lineage {
  font-size: 0.72rem;
  color: var(--fg-muted);
  padding: 0 0.5rem;
}
.tree-lineage p { margin: 0.15rem 0; }
.tree-lineage .prov-synthetic { opacity: 0.7; font-style: italic; }
/* Tighter inset in split so both panes fit. The MEASURE is not touched — it
   belongs to the tab now, and squeezing it here would silently disagree with
   the ruler's marker. */
.split-left .document-editor .cm-content {
  --cm-pad-x: 1.25rem;
  max-width: none;
  padding: 1.25rem var(--cm-pad-x) 2rem;
}
.split-left .document-editor .cm-editor,
.split-output-editor .cm-editor { max-height: 100%; }

.split-right {
  display: flex;
  flex-direction: column;
  gap: 0.5rem;
}
.split-file-label {
  font-size: 0.78rem;
  color: var(--fg-muted);
  padding: 0.1rem 0.2rem;
}
.split-output-editor {
  flex: 1;
  min-height: 0;
  display: flex;
  border: 1px solid var(--border);
  border-radius: 10px;
  overflow: hidden;
  background: var(--bg-raised);
}
.split-output-editor .cm-editor { font-size: calc(0.84rem * var(--tab-zoom, 1)); }
.split-output-editor .cm-editor.cm-focused { outline: none; }
.split-output-editor .cm-scroller { font-family: ui-monospace, Menlo, monospace; }

/* ---- editable output pane ---- */
.output-pane {
  display: flex;
  flex-direction: column;
  gap: 0.35rem;
  min-width: 0;
  min-height: 0;
  flex: 1;
}
.btn-sm { padding: 0.1rem 0.5rem; font-size: 0.72rem; }

/* ---- plain-file pane ----
   The output pane's shape without the ribbon rail: a plain file has no
   provenance to draw, so its bordered box holds only the CodeMirror host.
   Its slim toolbar (Make literate + the autosave readout) reuses
   .doc-tab-toolbar, so plain files and documents wear the same chrome. */
.plain-file-pane {
  display: flex;
  flex-direction: column;
  /* No gap: the toolbar is attached to the editor by a rule, not floated
     above it by a margin. Three stacked cards inside one pane is what made
     the tab look joined to the toolbar and the toolbar joined to nothing. */
  gap: 0;
  min-width: 0;
  min-height: 0;
  flex: 1;
}

/* A ribbon that stops at the file node: content flowing into a file that is
   not the one open on the right. Quieter than a full-run ribbon. */
.ribbon-stub { opacity: 0.3; }
.ribbon-stub:hover { opacity: 0.6; }

/* The ribbon overlay sits over the gap between the panes; only the paths
   take pointer events, so the editors stay fully interactive. */
.ribbon-layer {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  pointer-events: none;
  overflow: visible;
  z-index: 3;
}
.ribbon {
  pointer-events: auto;
  cursor: pointer;
  stroke: none;
  opacity: 0.55;
  transition: opacity 0.12s ease;
}
.ribbon-c0 { fill: var(--ribbon-0); }
.ribbon-c1 { fill: var(--ribbon-1); }
.ribbon-c2 { fill: var(--ribbon-2); }
.ribbon-c3 { fill: var(--ribbon-3); }
.ribbon-c4 { fill: var(--ribbon-4); }
.ribbon-c5 { fill: var(--ribbon-5); }
/* Off-screen endpoint clamped to the pane edge: dim it, but keep it legible.
   These are the ribbons telling you there is more document above or below. */
.ribbon-faded { opacity: 0.38; }
.ribbon:hover,
.ribbon-hovered { opacity: 0.85; }
.ribbon-layer.has-hover .ribbon:not(.ribbon-hovered) { opacity: 0.12; }

/* Hovered ribbon's source block / output range highlight (mark decoration —
   background only, never layout). */
.cm-ribbon-hl {
  background: color-mix(in srgb, var(--accent-2) 24%, transparent);
  border-radius: 2px;
}


/* Widget spacing CM can measure: a transparent wrapper instead of margins. */
/* Every annotation widget is inline and rides the end of the line it
   describes. It must never change the line's height — that would move the
   text a gutter number is level with — so it sits on the baseline at a
   smaller size and is allowed to overflow its row. */
.cm-inline-annotation {
  display: inline-block;
  margin-left: 0.6rem;
  vertical-align: baseline;
  line-height: 1;
  white-space: nowrap;
  /* Chips are chrome about the line, not part of its text: a click belongs
     to the button inside, and a drag-select of the line skips them. */
  user-select: none;
}
/* flow-root: children's margins stay inside the widget box (measured). */
/* flow-root: children's margins stay inside the widget box (measured). */
.cm-env-card { display: flow-root; }

/* Autosave indicator: documents persist themselves through the CRDT room, so
   this reports state rather than offering a button. */
.save-state {
  font-size: 0.75rem;
  color: var(--fg-muted);
  padding: 0 0.3rem;
  transition: color 0.2s ease;
}
.save-state-saved { color: var(--ok); }

/* The refactor baseline's verdict, beside the Run/Verify buttons. Color is
   the whole message: ok-green while every woven byte matches the pinned
   baseline, fail-red the moment one would move. */
.refactor-badge { font-size: 0.75rem; padding: 0 0.3rem; white-space: nowrap; }
.refactor-badge--clean { color: var(--ok); }
.refactor-badge--dirty { color: var(--fail); }
.refactor-badge__error { font-size: 0.72rem; }

/* ---- LSP: diagnostics, hover, references ----
   Diagnostics are background-only (a painted squiggle), never a border or a
   widget: anything that changes line height would move the ribbon geometry in
   Split view and perturb CodeMirror's height map. */
.cm-lsp-error,
.cm-lsp-warn {
  background-repeat: repeat-x;
  background-position: left bottom;
  background-size: 6px 3px;
  padding-bottom: 1px;
}
.cm-lsp-error {
  background-image: linear-gradient(
    45deg, transparent 65%, var(--danger) 65%, var(--danger) 80%, transparent 80%
  );
}
.cm-lsp-warn {
  background-image: linear-gradient(
    45deg, transparent 65%, var(--warn) 65%, var(--warn) 80%, transparent 80%
  );
}
/* Information: a quiet dotted line. Something worth finding on this line —
   a tool that refused, a command that failed, a compaction — not something
   wrong with the document, so it is never counted. */
.cm-lsp-info {
  background-repeat: repeat-x;
  background-position: left bottom;
  background-size: 4px 2px;
  padding-bottom: 1px;
  background-image: linear-gradient(90deg, var(--fg-muted) 50%, transparent 50%);
}
/* Semantic tokens from the language server.
   Mapped onto the SAME palette the local highlighter uses, so a block the
   server can colour and one it cannot look like the same editor rather than
   two. Both themes come free: the variables are already defined for each. */
.cm-st-keyword,
.cm-st-modifier { color: var(--tok-keyword); }
.cm-st-string,
.cm-st-regexp { color: var(--tok-string); }
.cm-st-comment { color: var(--tok-comment); font-style: italic; }
.cm-st-number,
.cm-st-enumMember { color: var(--tok-literal); }
.cm-st-type,
.cm-st-class,
.cm-st-struct,
.cm-st-interface,
.cm-st-enum,
.cm-st-typeParameter { color: var(--tok-type); }
.cm-st-function,
.cm-st-method,
.cm-st-macro { color: var(--tok-function); }
.cm-st-property, .cm-st-field { color: var(--tok-property); }
.cm-st-parameter { color: var(--tok-parameter); }
.cm-st-namespace,
.cm-st-decorator,
.cm-st-event { color: var(--tok-meta); }
.cm-st-operator { color: var(--tok-operator); }

/* `variable` is deliberately UNCOLOURED, and that is the whole principle
   here: a semantic token should ADD information, never repaint what the
   grammar already had right.

   The compiler distinguishes things a grammar cannot — in one small Python
   file, `lines` comes back as `parameter declaration`, then `property` (as
   `self.lines`), then `parameter` again at the use site, three readings of
   one word. Painting `variable` the same colour as `property` would throw
   exactly that distinction away and leave every identifier tinted, which is
   less signal than plain text, not more. So a plain local variable keeps the
   grammar's foreground and the colours are spent on what is genuinely new. */

/* Modifiers layer on top of the type colour rather than replacing it, and
   each one is something no parser can see. */
.cm-stm-declaration,
.cm-stm-definition { font-weight: 600; }
/* The symbol is deprecated: the single most useful thing semantic tokens
   report, and invisible to every grammar. */
.cm-stm-deprecated { text-decoration: line-through; opacity: 0.7; }
/* `readonly` means `Final`, `const`, `val` — a promise about the value. */
.cm-stm-readonly { font-style: italic; }
/* From the language's own standard library rather than this project: `sum`
   and `print` should not look like code somebody here wrote. */
.cm-stm-defaultLibrary:not(.cm-st-method, .cm-st-function, .cm-st-property, .cm-st-field) { color: var(--tok-meta); }

/* The call signature, while an argument list is being typed. Pinned to the
   editor's bottom edge: a tooltip that follows the caret covers the very
   code the signature is describing. */
.cm-lsp-signature {
  position: absolute;
  right: 0.5rem;
  bottom: 0.5rem;
  max-width: 90%;
  padding: 0.25rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg-raised);
  box-shadow: var(--shadow);
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.75rem;
  color: var(--fg-muted);
  pointer-events: none;
  z-index: 5;
}

/* --- the debugger ------------------------------------------------------- */

/* The gutter is always there, whether or not anything is in it: a strip you
   cannot see is a breakpoint you cannot set. Quiet by default, with a ghost
   dot under the pointer so the click target is obvious before the first
   click. */
.cm-breakpoint-gutter {
  background: color-mix(in srgb, var(--fg-muted) 6%, transparent);
  border-right: 1px solid color-mix(in srgb, var(--fg-muted) 12%, transparent);
}
.cm-bp-ghost {
  display: inline-block;
  width: 0.6rem;
  height: 0.6rem;
  margin-top: 0.35rem;
  border-radius: 50%;
  background: transparent;
}
.cm-breakpoint-gutter:hover .cm-bp-ghost {
  background: color-mix(in srgb, var(--danger) 30%, transparent);
}

/* The gutter has four states, not one. A breakpoint the adapter could not
   bind must not look like one that works — that difference is the whole
   reason `verified` is reported. */
.cm-bp {
  display: inline-block;
  width: 0.6rem;
  height: 0.6rem;
  margin-top: 0.35rem;
  border-radius: 50%;
  background: var(--danger);
}
/* Pending: the adapter has not confirmed this line YET. Half-filled rather
   than hollow, because hollow already means "refused" to anyone who has used
   a debugger — and for a compiled language every breakpoint passes through
   this state on the way to working. Saying "will not bind" about all of them
   for the life of a session is what this state exists to stop. */
.cm-bp-pending {
  background: linear-gradient(to right, var(--danger) 50%, transparent 50%);
  border: 1.5px solid var(--danger);
}
/* Broken: the debugger refused it. A cross rather than a colour, so it reads
   without one, and the reason is on hover — the only place it belongs. */
.cm-bp-broken {
  background: transparent;
  border: 1.5px solid var(--danger);
  position: relative;
}
.cm-bp-broken::after {
  content: "";
  position: absolute;
  left: 50%;
  top: -1px;
  width: 1.5px;
  height: calc(100% + 2px);
  background: var(--danger);
  transform: translateX(-50%) rotate(45deg);
}
.cm-bp-conditional {
  /* A wedge out of the dot: visibly a breakpoint, visibly not an ordinary
     one, and legible without colour. */
  clip-path: polygon(0 0, 100% 0, 100% 60%, 60% 100%, 0 100%);
  border-radius: 2px;
}
/* The panel behind a right-click or alt-click on the breakpoint gutter.
   Positioned by the editor at the line's own top, so it reads as belonging
   to that breakpoint rather than to the pane. */
.cm-bp-editor {
  position: absolute;
  left: 2.6rem;
  z-index: 20;
  width: 22rem;
  max-width: calc(100% - 3rem);
  padding: 0.5rem 0.6rem 0.4rem;
  border: 1px solid var(--border);
  border-radius: 5px;
  background: var(--bg);
  box-shadow: 0 6px 18px color-mix(in srgb, var(--fg) 18%, transparent);
  font-size: 0.8rem;
}
.cm-bp-editor-title {
  color: var(--fg-muted);
  font-size: 0.75rem;
  margin-bottom: 0.35rem;
}
.cm-bp-editor-row {
  display: grid;
  grid-template-columns: 7.5rem 1fr;
  align-items: center;
  gap: 0.4rem;
  margin-bottom: 0.3rem;
}
.cm-bp-editor-row span { color: var(--fg-muted); }
.cm-bp-editor-row input {
  padding: 0.15rem 0.3rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: var(--bg);
  color: var(--fg);
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.8rem;
}
.cm-bp-editor-hint {
  margin: 0.35rem 0 0;
  color: var(--fg-muted);
  font-size: 0.7rem;
  line-height: 1.35;
}
.cm-paused-arrow {
  display: inline-block;
  width: 0;
  height: 0;
  margin-top: 0.3rem;
  border-left: 0.5rem solid var(--accent-2);
  border-top: 0.35rem solid transparent;
  border-bottom: 0.35rem solid transparent;
}
/* Paused on a line that also has a breakpoint: the arrow sits over the dot,
   so neither fact is lost. Both keep their own shape — the dot still shows
   whether it is verified or conditional, and the arrow still points. */
.cm-bp-stack {
  position: relative;
  display: inline-block;
  width: 0.6rem;
  height: 0.6rem;
  margin-top: 0.35rem;
}
.cm-bp-stack .cm-bp {
  position: absolute;
  inset: 0;
  margin: 0;
}
.cm-bp-stack .cm-paused-arrow {
  position: absolute;
  left: 0.12rem;
  top: 0;
  margin: 0;
  /* Read over a red dot: the arrow keeps a hairline of the page behind it. */
  filter: drop-shadow(0 0 1px var(--bg)) drop-shadow(0 0 1px var(--bg));
}

/* A caller's line: the same arrow, hollow and quiet. It says "execution came
   through here and will come back", which is not the same claim as "execution
   is here now" — so it must not compete with the solid one. */
.cm-frame-arrow {
  display: inline-block;
  width: 0;
  height: 0;
  margin-top: 0.3rem;
  border-left: 0.4rem solid color-mix(in srgb, var(--accent-2) 45%, transparent);
  border-top: 0.28rem solid transparent;
  border-bottom: 0.28rem solid transparent;
}

/* The flash after moving to a frame. It fades, because a highlight that stays
   becomes a second paused line. */
.cm-flash-line {
  background: color-mix(in srgb, var(--accent-2) 22%, transparent);
  animation: hick-flash 900ms ease-out;
}
@keyframes hick-flash {
  from {
    background: color-mix(in srgb, var(--accent-2) 38%, transparent);
  }
  to {
    background: color-mix(in srgb, var(--accent-2) 8%, transparent);
  }
}
@media (prefers-reduced-motion: reduce) {
  .cm-flash-line {
    animation: none;
  }
}

.cm-paused-line {
  background: color-mix(in srgb, var(--accent-2) 12%, transparent);
}

/* Inline values: the biggest single thing a debugger UI does, and the one
   that must not change a line's height. */
.cm-debug-value {
  margin-left: 1.2rem;
  padding: 0 0.3rem;
  border-radius: 3px;
  background: color-mix(in srgb, var(--accent-2) 10%, transparent);
  color: var(--fg-muted);
  font-size: 0.9em;
  font-style: italic;
  white-space: pre;
}

/* Rename / code-action prompt. */
.prompt-panel {
  position: fixed;
  right: 1rem;
  bottom: 1rem;
  z-index: 40;
  min-width: 18rem;
  padding: 0.75rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg-raised);
  box-shadow: var(--shadow);
}
.prompt-panel--filtered {
  width: min(26rem, calc(100vw - 2rem));
  min-width: 0;
  max-height: 50vh;
  overflow: auto;
}
.prompt-panel__title {
  margin: 0 0 0.5rem;
  font-size: 0.8rem;
  color: var(--fg-muted);
}
.prompt-panel input {
  width: 100%;
  margin-bottom: 0.5rem;
  padding: 0.3rem 0.4rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg);
  color: var(--fg);
  font-family: ui-monospace, Menlo, monospace;
}
.prompt-panel__options {
  margin: 0;
  padding: 0;
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: 0.25rem;
}
.prompt-panel__options button {
  width: 100%;
  text-align: left;
}

/* A diagnostic inside the hover: the reason for the squiggle you are
   pointing at, above whatever the symbol is. */
.cm-lsp-hover-error,
.cm-lsp-hover-warn {
  font-weight: 600;
  white-space: pre-wrap;
}
.cm-lsp-hover-error { color: var(--danger); }
/* The runtime value, while a debugger is paused. Monospace and prominent:
   it is the answer to the question the pointer is asking. */
.cm-lsp-hover-value {
  font-family: ui-monospace, Menlo, monospace;
  font-weight: 600;
  color: var(--accent-2);
}
.cm-lsp-hover-warn { color: var(--warn); }
.cm-lsp-hover-note { color: var(--fg-muted); }
/* The type information below it, separated so two different kinds of
   statement do not read as one paragraph. */
.cm-lsp-hover-info {
  margin-top: 0.4rem;
  padding-top: 0.4rem;
  border-top: 1px solid var(--border);
  color: var(--fg-muted);
}

.cm-lsp-hover {
  max-width: 34rem;
  /* A hover has no length limit — rust-analyzer will hand over a type's whole
     doc comment — and without a ceiling it grew past the window with its own
     end unreachable. Noted while dogfooding on 2026-09-02. */
  max-height: 22rem;
  overflow-y: auto;
  overscroll-behavior: contain;
  padding: 0.4rem 0.6rem;
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.78rem;
  line-height: 1.5;
  white-space: pre-wrap;
  color: var(--fg);
}
/* Prose in a hover is prose: proportional, so the doc comment beside a
   signature reads as a sentence rather than as more code. */
.cm-lsp-hover-text {
  margin: 0 0 0.4rem;
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, "Helvetica Neue", sans-serif;
  white-space: pre-wrap;
}
.cm-lsp-hover-text:last-child { margin-bottom: 0; }
/* The fenced signature: the thing you actually hovered to see. */
.cm-lsp-hover-code {
  margin: 0 0 0.4rem;
  padding: 0.3rem 0.4rem;
  border-radius: 4px;
  background: color-mix(in srgb, var(--fg) 7%, transparent);
  font-family: ui-monospace, Menlo, monospace;
  overflow-x: auto;
  white-space: pre;
}
.cm-lsp-hover-code:last-child { margin-bottom: 0; }
.cm-lsp-hover-code code { font: inherit; }
.cm-lsp-hover hr {
  margin: 0.4rem 0;
  border: 0;
  border-top: 1px solid var(--border);
}
.cm-lsp-hover code {
  padding: 0 0.15rem;
  border-radius: 3px;
  background: color-mix(in srgb, var(--fg) 7%, transparent);
  font-family: ui-monospace, Menlo, monospace;
}
.cm-tooltip {
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  box-shadow: 0 8px 24px rgb(0 0 0 / 18%);
}

/* ---- the app's tooltip ----
   Everything that used to be `title="…"` is `data-tip="…"`, drawn by
   TooltipLayer instead of by the operating system, so a hover in a dark
   editor is not answered by a white system card in the system font. Same
   tokens as .cm-tooltip: one tooltip surface, wherever you point. */
.tip {
  position: fixed;
  z-index: 100;
  max-width: 22rem;
  padding: 0.3rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  color: var(--fg);
  box-shadow: 0 8px 24px rgb(0 0 0 / 18%);
  font-size: 0.75rem;
  line-height: 1.45;
  /* Long paths and multi-sentence hints wrap rather than run off-screen. */
  white-space: pre-wrap;
  overflow-wrap: anywhere;
  /* It follows the pointer's target; it must never become the target. */
  pointer-events: none;
}

.refs-panel {
  position: fixed;
  right: 1.25rem;
  bottom: 1.25rem;
  width: 26rem;
  max-height: 40vh;
  overflow: auto;
  z-index: 40;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-raised);
  box-shadow: 0 12px 32px rgb(0 0 0 / 22%);
}
.refs-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 0.5rem;
  padding: 0.5rem 0.7rem;
  border-bottom: 1px solid var(--border);
  font-size: 0.8rem;
}
.refs-empty { padding: 0.7rem; font-size: 0.78rem; margin: 0; }
.refs-list { list-style: none; margin: 0; padding: 0.25rem; }
.refs-item {
  display: flex;
  align-items: baseline;
  gap: 0.5rem;
  width: 100%;
  text-align: left;
  padding: 0.3rem 0.45rem;
  border: none;
  background: none;
  border-radius: 6px;
  font-size: 0.78rem;
  color: var(--fg);
  cursor: pointer;
}
.refs-item:hover { background: var(--neutral-bg); }
.refs-kind {
  font-size: 0.62rem;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  padding: 0.05rem 0.3rem;
  border-radius: 999px;
  border: 1px solid var(--border);
  color: var(--fg-muted);
}
.refs-kind-doc { color: var(--accent); border-color: color-mix(in srgb, var(--accent) 40%, var(--border)); }
.refs-where { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.refs-pos { margin-left: auto; color: var(--fg-muted); font-size: 0.7rem; }

/* ---- agent chat dock ----
   Part of the workspace rather than a mode: docked to the bottom, collapsible
   to just its composer. The document area reserves room for it so nothing is
   ever hidden underneath. */
.doc-page.with-chat .doc-main { padding-bottom: 0.5rem; }
.chat-dock { width: 100%; }

.chat-dock {
  position: relative;
  flex: none;
  z-index: 20;
  display: flex;
  flex-direction: column;
  gap: 0.4rem;
  margin-top: 0.75rem;
  padding: 0.5rem 0.75rem 0.65rem;
  border: 1px solid var(--border);
  border-radius: 12px 12px 0 0;
  background: var(--bg-raised);
  box-shadow: 0 -6px 20px rgb(0 0 0 / 10%);
}
.chat-head {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 0.6rem;
  font-size: 0.76rem;
  color: var(--fg-muted);
}
.chat-toggle {
  display: inline-flex;
  align-items: center;
  gap: 0.3rem;
  border: none;
  background: none;
  font: inherit;
  font-weight: 600;
  color: var(--fg);
  cursor: pointer;
  padding: 0;
}
.chat-identity { min-width: 0; max-width: 50%; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
/* Changed context occupies the pane gutter; the comparison floats above content. */
.agent-context-gutter { position: absolute; right: 0; top: 2.5rem; z-index: 2; font-size: .7rem; }
.agent-context-gutter button { writing-mode: vertical-rl; padding: .25rem 0; }
.agent-context-panel { position: fixed; z-index: 900; width: min(28rem, 90vw); max-height: min(32rem, 70vh); overflow: auto; padding: .75rem; background: var(--bg); color: var(--fg); border: 1px solid var(--border); border-radius: 6px; box-shadow: 0 6px 20px #0004; font-size: .8rem; }
.chat-count { color: var(--fg-muted); }
.chat-new { margin-left: auto; font-size: 0.74rem; }
.chat-stats {
  font-variant-numeric: tabular-nums;
  white-space: nowrap;
  cursor: default;
}
.chat-model {
  display: inline-flex;
  flex-wrap: wrap;
  max-width: 100%;
  align-items: center;
  gap: 0.3rem;
  margin-left: auto;
}
/* When the New-thread button is present it takes the auto push; the model
   control then sits flush after it instead of splitting the free space. */
.chat-new ~ .chat-model { margin-left: 0; }
.chat-model select,
.chat-model input {
  font: inherit;
  font-size: 0.72rem;
  color: var(--fg);
  background: var(--bg);
  border: 1px solid var(--border);
  border-radius: 6px;
  padding: 0.1rem 0.3rem;
}
.chat-model input { width: 11rem; }

.chat-log {
  max-height: 34vh;
  overflow-y: auto;
  scrollbar-gutter: stable;
  display: flex;
  flex-direction: column;
  gap: 0.6rem;
  padding-right: 0.2rem;
}
.chat-empty { font-size: 0.8rem; margin: 0.2rem 0; max-width: 46rem; }
.chat-turn { display: flex; flex-direction: column; gap: 0.45rem; }
/* Both speakers align left, with their tails at the bottom left. Colour
   and the small role caption identify the speaker. The tail is two
   blobs — one the bubble's colour, one the page's, overlapping — so it needs
   to know what it sits on: --chat-bg, set by each surface that hosts a log. */
.chat-msg {
  --chat-bg: var(--bg);
  display: flex;
  flex-direction: column;
  gap: 0.15rem;
  font-size: 0.82rem;
  min-width: 0;
}
.chat-user { align-self: flex-start; align-items: flex-start; max-width: 82%; }
.chat-agent { align-self: flex-start; align-items: flex-start; max-width: 94%; }
.chat-msg p { margin: 0; white-space: pre-wrap; overflow-wrap: anywhere; }
.chat-role {
  font-size: 0.62rem;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--fg-muted);
  padding: 0 0.55rem;
}
.chat-bubble {
  position: relative;
  max-width: 100%;
  min-width: 0;
  padding: 0.42rem 0.7rem;
  border-radius: 16px;
  background: var(--bubble);
  color: var(--fg);
}
.chat-bubble > * { position: relative; z-index: 1; }
.chat-bubble::before,
.chat-bubble::after { content: ""; position: absolute; bottom: 0; height: 18px; }
.chat-bubble::before { width: 18px; background: var(--bubble); }
.chat-bubble::after { width: 10px; background: var(--chat-bg); }
.chat-user .chat-bubble {
  --bubble: var(--accent);
  --bubble: color-mix(in srgb, var(--accent) 24%, var(--bg));
}
.chat-user .chat-bubble::before { left: -7px; border-bottom-right-radius: 15px; }
.chat-user .chat-bubble::after { left: -10px; border-bottom-right-radius: 10px; }
.chat-agent .chat-bubble { --bubble: var(--bg-raised); }
.chat-agent .chat-bubble::before { left: -7px; border-bottom-right-radius: 15px; }
.chat-agent .chat-bubble::after { left: -10px; border-bottom-right-radius: 10px; }
/* The dock itself is raised, so the agent's bubble needs a step of its own
   and the tails cut with the dock's colour, not the page's. */
.chat-dock .chat-msg { --chat-bg: var(--bg-raised); }
.chat-dock .chat-agent .chat-bubble { --bubble: var(--bg-sunken); }
.chat-dock--pane .chat-msg { --chat-bg: var(--bg); }
.chat-dock--pane .chat-agent .chat-bubble { --bubble: var(--bg-raised); }
.chat-user p { font-weight: 550; }
.chat-agent p { color: var(--fg); }
.chat-error { color: var(--danger); }
/* The user's own stop is quiet; only real failures get the red. */
.chat-stopped { font-style: italic; }
/* The stop button: visibly the danger verb while a run is live, icon beside
 * the word so it reads at a glance from across the pane. */
.chat-stop {
  display: inline-flex;
  align-items: center;
  gap: 0.35rem;
  color: var(--danger);
  border-color: var(--danger);
}
.chat-stop:not(:disabled):hover {
  background: var(--danger);
  color: var(--bg);
}
.chat-stream {
  margin: 0;
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.74rem;
  white-space: pre-wrap;
  max-height: 14rem;
  overflow-y: auto;
  color: var(--fg-muted);
}
.chat-turn-actions {
  display: flex;
  padding: 0 0.55rem;
  align-items: center;
  gap: 0.6rem;
  font-size: 0.7rem;
  color: var(--fg-muted);
}
.chat-branch { display: inline-flex; align-items: center; gap: 0.25rem; }
.chat-branch .btn-link:disabled { opacity: 0.35; cursor: default; }
.chat-rewind { font-size: 0.7rem; }

.chat-composer { display: flex; gap: 0.5rem; align-items: flex-end; }
/* The draft is the bubble you are about to have sent — same shape, same
   tail, same side — drawn around the textarea since a textarea cannot carry
   pseudo-elements of its own. */
.chat-bubble--draft {
  --chat-bg: var(--bg-raised);
  --bubble: var(--bg);
  flex: 1;
  display: flex;
  padding: 0;
  min-width: 0;
}
.chat-dock--pane .chat-bubble--draft { --chat-bg: var(--bg); --bubble: var(--bg-raised); }
.chat-bubble--draft::before { right: -8px; border-bottom-left-radius: 15px; }
.chat-bubble--draft::after { right: -10px; border-bottom-left-radius: 10px; }
/* Focused, the draft takes the colour your sent bubbles have: it is one of
   them, not yet sent. */
.chat-bubble--draft:focus-within {
  --bubble: var(--accent);
  --bubble: color-mix(in srgb, var(--accent) 24%, var(--bg));
}
.chat-composer textarea {
  flex: 1;
  width: 100%;
  resize: vertical;
  font: inherit;
  font-size: 0.85rem;
  padding: 0.4rem 0.7rem;
  border: 0;
  border-radius: 16px;
  background: transparent;
  color: var(--fg);
  outline: none;
}
/* Room for the tail: the Send button sits after it. */
.chat-composer .btn { margin-left: 0.35rem; }
.chat-note { font-size: 0.74rem; margin: 0; }

/* --- landing (discovery page at "/") ---------------------------------------
   No new colors: everything below reads the tokens declared at the top of this
   file, so the marketing page and the app cannot drift into two visual
   identities, and both dark modes come for free. When $branding produces a
   real token set, replacing the :root block restyles this page with it. */

/* The page is as wide as its widest element — the demos — and the reading
   column is a max-width on the prose inside it, not a narrower centred page
   with the demos breaking out of it. Centring two different widths gives two
   different left edges, and the ragged result reads as a layout bug on the
   one page whose job is to look deliberate. */
.landing {
  max-width: 78rem;
  margin: 0 auto;
  padding: 2.5rem 1.25rem 4rem;
}

.landing-hero,
.landing-interests,
.landing-demo > h2,
.landing-demo-lead {
  max-width: 46rem;
}

.landing-hero h1 {
  font-size: clamp(1.7rem, 4.5vw, 2.5rem);
  line-height: 1.15;
  letter-spacing: -0.015em;
  margin: 0 0 0.85rem;
}

.landing-sub {
  font-size: 1.02rem;
  color: var(--fg-muted);
  margin: 0 0 1.5rem;
  max-width: 38rem;
}

.landing-sub code {
  font-size: 0.92em;
  background: var(--bg-sunken);
  border-radius: 4px;
  padding: 0.05em 0.3em;
}

.landing-cta {
  display: flex;
  flex-wrap: wrap;
  gap: 0.6rem;
}

.landing-cta .btn {
  font-size: 0.95rem;
  padding: 0.5rem 1.1rem;
}

.landing-interests {
  margin: 3rem 0 0;
  border-top: 1px solid var(--border);
}

.landing-interests-lead {
  color: var(--fg-muted);
  font-size: 0.9rem;
  margin: 1.5rem 0 0.5rem;
}

.interest {
  border-bottom: 1px solid var(--border);
  padding: 0.9rem 0;
}

.interest h3 {
  margin: 0;
  font-size: 1rem;
}

/* The whole heading is the hit target: a caret-only toggle is a fine mouse
   affordance and a poor thumb one, and this page is opened on phones. */
.interest h3 button {
  display: flex;
  align-items: baseline;
  gap: 0.5rem;
  width: 100%;
  padding: 0;
  border: 0;
  background: none;
  font: inherit;
  font-weight: 600;
  color: var(--fg);
  text-align: left;
  cursor: pointer;
}

.interest h3 button:hover .interest-title {
  color: var(--accent);
}

.interest-caret {
  color: var(--fg-muted);
  font-size: 0.8em;
  flex: none;
}

.interest-teaser {
  margin: 0.3rem 0 0 1.15rem;
  color: var(--fg-muted);
  font-size: 0.9rem;
}

.interest-body {
  margin: 0.85rem 0 0.35rem 1.15rem;
}

.interest-body p {
  margin: 0 0 0.75rem;
  font-size: 0.94rem;
}

.interest-sample {
  background: var(--bg-sunken);
  border: 1px solid var(--border);
  border-radius: 8px;
  padding: 0.7rem 0.85rem;
  font-size: 0.82rem;
  overflow-x: auto;
}

.interest-links {
  display: flex;
  flex-wrap: wrap;
  gap: 1rem;
  margin: 0.5rem 0 0;
  font-size: 0.9rem;
}

.interest-links a {
  color: var(--accent-2);
}

.landing-anchor {
  margin: 2.5rem 0 0;
  padding: 1.1rem 1.2rem;
  background: var(--bg-sunken);
  border: 1px solid var(--border);
  border-radius: 10px;
}

.landing-anchor-q {
  margin: 0 0 0.75rem;
  font-size: 0.9rem;
  color: var(--fg-muted);
}

.landing-anchor-options {
  display: flex;
  flex-wrap: wrap;
  gap: 0.45rem;
}

/* Quiet on purpose. This question is optional and changes nothing on the
   page; styling it as a primary action would buy answers by pressure and
   make the declared-vs-revealed comparison worthless. */
.btn-quiet {
  background: var(--bg-raised);
  color: var(--fg-muted);
  font-size: 0.83rem;
}

.btn-quiet:hover {
  color: var(--fg);
  border-color: var(--accent);
}

.landing-foot {
  margin: 3rem 0 0;
  padding-top: 2rem;
  border-top: 1px solid var(--border);
  text-align: center;
}

.landing-foot .btn {
  font-size: 0.95rem;
  padding: 0.5rem 1.1rem;
}

.landing-foot .muted {
  margin: 0.8rem 0 0;
  font-size: 0.85rem;
}

/* ---------------------------------------------------------------------------
   Home-page demos
   ---------------------------------------------------------------------------
   The demos are the widest thing on the page and must be, because the gaps
   between the three columns ARE the Sankey diagram — the same rule the
   workspace's split view lives by (see .split-view, and the invariant asserted
   in styles.test.ts). The prose column stays narrow for reading; each demo
   breaks out of it.
*/

.landing-demo {
  margin: 3.5rem 0 0;
}

/* The language-intelligence demo: a document with a real compiler behind it.
   Deliberately plain — the interesting thing is what happens when you touch
   the code, so the frame stays out of its way. */
.intel-demo {
  margin: 1.25rem 0 0;
  padding: 0;
}
.intel-demo__caption {
  margin: 0 0 0.75rem;
  color: var(--fg-muted);
  font-size: 0.9rem;
  line-height: 1.6;
}
.intel-demo__caption strong {
  color: var(--fg);
}
.intel-demo__editor {
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg-raised);
  overflow: hidden;
}
/* The status line is the demo's whole feedback loop, so it holds its height:
   a line that appears and disappears would shift the editor under the
   reader's cursor exactly as they are typing into it. */
.intel-demo__status {
  min-height: 1.5rem;
  margin: 0.6rem 0 0;
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.78rem;
  color: var(--fg-muted);
}
.intel-demo__note {
  margin: 0.35rem 0 0;
  font-size: 0.8rem;
  color: var(--fg-muted);
}

.landing-demo h2 {
  font-size: clamp(1.25rem, 2.6vw, 1.6rem);
  letter-spacing: -0.01em;
  margin: 0 0 0.5rem;
}

.landing-demo-lead {
  color: var(--fg-muted);
  margin: 0 0 1.25rem;
  max-width: 42rem;
}

.demo {
  border: 1px solid var(--border);
  border-radius: 12px;
  background: var(--bg-raised);
  padding: 0.9rem;
  box-shadow: var(--shadow);
}

/* ---- walkthrough steps ---- */

.demo-steps {
  display: flex;
  flex-wrap: wrap;
  gap: 0.35rem;
  list-style: none;
  margin: 0 0 0.75rem;
  padding: 0;
  counter-reset: none;
}

.demo-step {
  display: flex;
  align-items: center;
  gap: 0.4rem;
  font-size: 0.78rem;
  text-align: left;
  padding: 0.3rem 0.6rem 0.3rem 0.35rem;
  border: 1px solid var(--border);
  border-radius: 999px;
  background: var(--bg);
  color: var(--fg-muted);
  cursor: pointer;
}

.demo-step:hover { border-color: var(--accent); color: var(--fg); }

.demo-step.on {
  border-color: var(--accent);
  background: color-mix(in srgb, var(--accent) 12%, transparent);
  color: var(--fg);
  font-weight: 600;
}

.demo-step.done { color: var(--fg); }

.demo-step-n {
  display: inline-grid;
  place-items: center;
  width: 1.25rem;
  height: 1.25rem;
  border-radius: 50%;
  background: var(--neutral-bg);
  font-size: 0.7rem;
  font-variant-numeric: tabular-nums;
}

.demo-step.on .demo-step-n { background: var(--accent); color: var(--bg-raised); }

/* ---- control bar ---- */

.demo-bar {
  display: flex;
  align-items: center;
  gap: 0.9rem;
  flex-wrap: wrap;
  margin-bottom: 0.7rem;
}

.demo-bar-nav { display: flex; gap: 0.4rem; }

.demo-hint {
  margin: 0;
  font-size: 0.85rem;
  color: var(--fg-muted);
  flex: 1 1 18rem;
}

.demo-bar-git { align-items: flex-end; }

.demo-commit-msg { display: flex; flex-direction: column; gap: 0.15rem; flex: 1 1 16rem; }
.demo-commit-msg span { font-size: 0.72rem; }
.demo-commit-msg input {
  font: inherit;
  font-size: 0.85rem;
  padding: 0.3rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg);
  color: var(--fg);
}

/* ---- agent activity, reconciliation notices, transcripts ---- */

.demo-activity {
  list-style: none;
  margin: 0 0 0.7rem;
  padding: 0.5rem 0.7rem;
  border-left: 3px solid var(--accent);
  background: var(--bg-sunken);
  border-radius: 0 8px 8px 0;
  font-size: 0.78rem;
  color: var(--fg-muted);
}

.demo-reconcile,
.demo-reject {
  margin: 0 0 0.7rem;
  padding: 0.5rem 0.7rem;
  border-radius: 8px;
  font-size: 0.85rem;
}

.demo-reconcile { background: var(--ok-bg); color: var(--fg); }
.demo-reject { background: var(--fail-bg); color: var(--fg); }

.demo-transcript {
  background: var(--term-bg);
  color: var(--term-fg);
  border-radius: 8px;
  padding: 0.6rem 0.8rem;
  margin-bottom: 0.7rem;
  font-size: 0.78rem;
  overflow-x: auto;
}

.demo-transcript p { margin: 0; }
.demo-transcript-cmd { color: var(--tok-literal); }
.demo-transcript-out { opacity: 0.9; }
/* Inside the terminal box the page's `.muted` is the wrong grey entirely —
   light-theme muted on near-black is unreadable. Tint the terminal's own
   foreground instead, in both themes. */
.demo-transcript-note {
  margin-top: 0.5rem !important;
  font-size: 0.72rem;
  color: color-mix(in srgb, var(--term-fg) 68%, var(--term-bg));
}

/* A verdict line sits under each command, inside the terminal box, so "the
   document pinned this and the run agreed" is one glance rather than a
   comparison the reader has to perform. Same tinting rule as the note above:
   the page's semantic colours are mixed toward the terminal's own ground. */
.demo-transcript-verdict {
  margin-top: 0.15rem !important;
  font-size: 0.72rem;
  color: color-mix(in srgb, var(--ok) 75%, var(--term-fg));
}

.demo-foot {
  margin: 0.75rem 0 0;
  font-size: 0.78rem;
}

/* ---- the convergence (three things become one) ---- */

/* Three cards over one wide card, with an arrow between. The shape carries
   the argument on its own, so a reader who only skims the headings still gets
   "these three, into that one" — which is the whole page in one glance. */
.converge-today {
  list-style: none;
  margin: 0;
  padding: 0;
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 0.8rem;
}

@media (max-width: 720px) {
  .converge-today {
    grid-template-columns: 1fr;
  }
}

.converge-card {
  padding: 0.8rem 0.9rem;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-sunken);
}

.converge-card h3 {
  margin: 0 0 0.4rem;
  font-size: 0.92rem;
}

.converge-card p {
  margin: 0;
  font-size: 0.84rem;
  line-height: 1.5;
  color: var(--fg-muted);
}

.converge-arrow {
  margin: 0.55rem 0;
  text-align: center;
  font-size: 1.4rem;
  line-height: 1;
  color: var(--accent);
}

/* The destination card is the only raised, accented surface in this section:
   three muted cards collapsing into one lit one is the sentence, drawn. */
.converge-into {
  padding: 1rem 1.1rem;
  border: 1px solid var(--accent);
  border-radius: 10px;
  background: var(--bg-raised);
  box-shadow: var(--shadow);
}

.converge-into h3 {
  margin: 0 0 0.5rem;
  font-size: 1.05rem;
}

.converge-into p {
  margin: 0 0 0.6rem;
  font-size: 0.9rem;
  line-height: 1.55;
  max-width: 68ch;
}

.converge-into p:last-child {
  margin-bottom: 0;
}

/* ---- the agent tool surface ---- */

.agent-surface {
  display: grid;
  gap: 1.4rem;
}

.agent-surface-step h3 {
  margin: 0 0 0.5rem;
  font-size: 1rem;
}

.agent-surface-step p {
  margin: 0 0 0.6rem;
  font-size: 0.9rem;
  line-height: 1.55;
  max-width: 62ch;
}

.agent-surface-code {
  margin: 0 0 0.6rem;
  padding: 0.55rem 0.8rem;
  border-radius: 8px;
  background: var(--term-bg);
  color: var(--term-fg);
  font-size: 0.85rem;
  overflow-x: auto;
}

/* The tool list is the densest thing on the page and the most likely to be
   skimmed, so each row is a command and its one-line job — never a paragraph
   the eye has to enter to find the command inside it. */
.agent-tools {
  margin: 0;
  display: grid;
  gap: 0.55rem;
}

.agent-tool {
  padding: 0.55rem 0.7rem;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-sunken);
}

.agent-tool dt {
  font-size: 0.78rem;
  color: var(--tok-literal);
  overflow-x: auto;
  white-space: nowrap;
}

.agent-tool dd {
  margin: 0.3rem 0 0;
  font-size: 0.82rem;
  line-height: 1.5;
  color: var(--fg-muted);
}

.agent-surface-note {
  margin: 0;
  font-size: 0.8rem;
  max-width: 62ch;
}

/* The anchors paragraph. Set quieter and indented behind a rule so it reads
   as "for the reader who was about to ask" rather than as a headline claim —
   the typography has to agree with the words, which say this part is table
   stakes. */
.agent-surface-aside {
  margin: 0.7rem 0 0 !important;
  padding-left: 0.8rem;
  border-left: 2px solid var(--border);
  font-size: 0.82rem !important;
  color: var(--fg-muted);
}

/* ---- the split itself ---- */

.demo-split {
  position: relative;
  display: flex;
  /* Ribbon channels. Same reason as .split-view: squeezed, the Sankey
     collapses into vertical bars with nothing to follow. */
  gap: 2.25rem;
  align-items: stretch;
  /* Tall enough that several fragments are on screen at once. Every anchor
     scrolled out of view becomes a faded stub clamped to the pane edge, and a
     Sankey made mostly of stubs reads as smudges rather than as flow. */
  height: 34rem;
}

.demo-split-compact { height: 20rem; gap: 1.5rem; }

/* Nothing generated yet: one document, full width, sized to what it holds.
   Two empty columns explaining their own emptiness is not a diagram, and a
   34rem box holding two lines of text is not a document — it is a hole. The
   pane grows into the full split height as the document fills up, which is
   itself the thing being demonstrated. */
.demo-split-solo { gap: 0; height: auto; }
.demo-split-solo .demo-pane-source { flex: 1; }
.demo-split-solo .demo-editor { max-height: 34rem; }
.demo-split-solo .demo-editor .cm-editor { height: auto; max-height: 34rem; }

.demo-pane {
  flex: 1;
  min-width: 0;
  /* min-height:0 + column is what lets the editor scroll itself instead of
     overflowing the box unreachably. */
  min-height: 0;
  display: flex;
  flex-direction: column;
  gap: 0.3rem;
}

.demo-pane-source { flex: 1.15; }

.demo-pane-caption {
  margin: 0;
  font-size: 0.7rem;
  color: var(--fg-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

/* Says "this one is yours to type in" without a border that shouts. */
.demo-editable-chip {
  margin-left: 0.5rem;
  padding: 0.05rem 0.4rem;
  border-radius: 999px;
  background: color-mix(in srgb, var(--accent) 18%, transparent);
  color: var(--fg);
  font-size: 0.62rem;
  text-transform: uppercase;
  letter-spacing: 0.05em;
}

.demo-editor-editable { border-color: color-mix(in srgb, var(--accent) 55%, var(--border)); }
.demo-editor-editable:focus-within { border-color: var(--accent); }

.demo-editor {
  flex: 1;
  min-height: 0;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg);
  overflow: hidden;
}

.demo-editor .cm-editor { height: 100%; font-size: 0.88rem; }

/* The document side reads as a document, exactly as it does in the app: the
   wysiwyg decorations are global classes, but the proportional type and
   measure they sit in are scoped to the workspace's own editor shell. */
.demo-editor-hick .cm-scroller {
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, "Helvetica Neue", sans-serif;
  line-height: 1.6;
}

.demo-editor .cm-scroller { scrollbar-gutter: stable; }
.demo-editor .cm-content { padding: 0.6rem 0.75rem 1.5rem; max-width: none; }
.demo-editor .cm-focused { outline: none; }

/* ---- middle column: the waypoint the ribbons pass through ---- */

.demo-nodes {
  flex: 0 0 11rem;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 0.35rem;
  padding-top: 1.1rem;
  overflow-y: auto;
  overflow-x: hidden;
  scrollbar-gutter: stable;
}

.demo-split-compact .demo-nodes { flex-basis: 9rem; }

.demo-nodes-heading {
  margin: 0 0 0.15rem;
  font-size: 0.66rem;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--fg-muted);
  font-weight: 600;
}

.demo-nodes-empty { font-size: 0.75rem; margin: 0; }
.demo-nodes-list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 0.3rem;
  /* Centred down the column, not stacked at the top: the nodes are a stage of
     the diagram, and ribbons that fan up to a huddle in the corner read as
     converging on nothing. */
  flex: 1;
  justify-content: center;
}

.demo-node {
  display: flex;
  align-items: center;
  gap: 0.35rem;
  width: 100%;
  text-align: left;
  padding: 0.35rem 0.5rem;
  font-size: 0.75rem;
  color: var(--fg);
  background: var(--bg);
  border: 1px solid var(--border);
  border-left: 3px solid transparent;
  border-radius: 7px;
  cursor: pointer;
}

.demo-node:hover { background: var(--neutral-bg); }

.demo-node.on {
  background: color-mix(in srgb, var(--accent) 12%, transparent);
  font-weight: 600;
}

.demo-node-name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.demo-node-bytes {
  margin-left: auto;
  padding-left: 0.35rem;
  font-size: 0.66rem;
  color: var(--fg-muted);
  /* "495 B" wrapping to two lines changes the node's height, and a node's
     height is its share of the diagram. */
  white-space: nowrap;
}

/* ---- collaboration: two clients, one document ---- */

/* The two clients stack rather than sit side by side. Halving the width would
   halve the ribbon channels too, and a Sankey drawn across 40px of gap is a
   worse lie than showing one editor at a time — so each client gets the full
   measure, and "two people" is carried by the presence strip and the fact
   that typing in one moves the other. */
.demo-sides { display: grid; gap: 1.1rem; }
.demo-side { min-width: 0; display: flex; flex-direction: column; gap: 0.35rem; }

.demo-side-who {
  display: flex;
  align-items: center;
  gap: 0.4rem;
  margin: 0;
  font-size: 0.78rem;
  color: var(--fg-muted);
}

.demo-dot { width: 0.6rem; height: 0.6rem; border-radius: 50%; display: inline-block; }

.demo-log {
  list-style: none;
  margin: 0 0 0.7rem;
  padding: 0;
  border: 1px solid var(--border);
  border-radius: 8px;
  overflow: hidden;
  font-size: 0.78rem;
}

.demo-log li {
  display: flex;
  align-items: center;
  gap: 0.6rem;
  padding: 0.25rem 0.6rem;
  border-top: 1px solid var(--border);
  background: var(--bg);
}

.demo-log li:first-child { border-top: none; }
.demo-log li.unpushed { background: var(--stale-bg); }
.demo-log-sha { color: var(--fg-muted); font-size: 0.72rem; }
.demo-log-msg { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.demo-log-who { margin-left: auto; font-size: 0.72rem; }
.demo-log-flag { font-size: 0.68rem; color: var(--stale); }

/* ---- narrow screens ---------------------------------------------------
   Below this width the three columns cannot hold a readable measure, and a
   Sankey drawn across 40px channels is a lie about what the product looks
   like. Stack instead, and drop the ribbon layer with them: the node list
   still says what flows where, which is the honest thing a phone can show.
*/

@media (max-width: 950px) {
  .demo-split { flex-direction: column; height: auto; gap: 0.75rem; }
  .demo-pane { height: 18rem; }
  .demo-nodes { flex: 0 0 auto; padding-top: 0; }
  .demo-nodes-list { grid-auto-flow: column; grid-auto-columns: minmax(7rem, 1fr); }
  .demo-split .ribbon-layer { display: none; }
}

/* ---- account settings (BYOK API keys) ---- */

.settings-page {
  max-width: 46rem;
  margin: 0 auto;
  padding: 1.5rem 1rem 3rem;
}

.settings-section {
  margin: 1.5rem 0;
  background: var(--bg-raised);
  border: 1px solid var(--border);
  border-radius: 10px;
  padding: 1.25rem;
}

.settings-section h2 {
  margin-top: 0;
  font-size: 1rem;
}

.settings-keys {
  width: 100%;
  border-collapse: collapse;
  margin: 1rem 0;
  font-size: 0.85rem;
}

.settings-keys th {
  text-align: left;
  font-weight: 500;
  color: var(--fg-muted);
  font-size: 0.75rem;
  padding: 0.3rem 0.5rem;
  border-bottom: 1px solid var(--border);
}

.settings-keys td {
  padding: 0.5rem;
  border-bottom: 1px solid var(--border);
  vertical-align: middle;
}

/* The active row is the answer to "whose key pays for the next run?", so it
   is marked rather than merely listed first. */
.settings-keys tr.is-active td:first-child { font-weight: 600; }

.settings-keys .chip {
  margin-left: 0.4rem;
  padding: 0.05rem 0.4rem;
  border-radius: 999px;
  font-size: 0.68rem;
  font-weight: 500;
  background: var(--ok-bg);
  color: var(--ok);
}

.settings-key-actions {
  text-align: right;
  white-space: nowrap;
}

.settings-key-form {
  display: flex;
  flex-wrap: wrap;
  align-items: flex-end;
  gap: 0.75rem;
  margin-top: 1rem;
}

.settings-key-form label {
  display: flex;
  flex-direction: column;
  gap: 0.3rem;
  font-size: 0.8rem;
  color: var(--fg-muted);
  flex: 1 1 12rem;
}

/* ---- install call to action ---- */

.install-command {
  display: inline-flex;
  align-items: center;
  gap: 0.6rem;
  padding: 0.55rem 0.6rem 0.55rem 0.9rem;
  background: var(--bg-raised);
  border: 1px solid var(--border);
  border-radius: 8px;
  max-width: 100%;
}

/* The command must stay readable and selectable on a phone: it is the product's
   front door, and a truncated one cannot be copied by hand. */
.install-command code {
  font-size: 0.85rem;
  overflow-x: auto;
  white-space: nowrap;
  scrollbar-width: none;
}

.install-command code::-webkit-scrollbar { display: none; }

.landing-cta-secondary {
  display: flex;
  gap: 0.5rem;
  flex-wrap: wrap;
  justify-content: center;
}

.landing-install-note {
  margin-top: 0.9rem;
  font-size: 0.9rem;
}

.pricing-note {
  display: flex;
  flex-direction: column;
  gap: 0.75rem;
  align-items: flex-start;
  text-align: left;
}

/* ---------------------------------------------------------------------------
 * The lineage browser: one column per stage, each the stage's files with one
 * of them open in place. See src/lineage/LineageColumns.tsx for why the shape
 * is what it is.
 * --------------------------------------------------------------------------- */

.lineage { display: flex; flex-direction: column; gap: .6rem; min-height: 0; }
.lineage-bar {
  display: flex; flex-wrap: wrap; gap: .6rem 1rem;
  align-items: center; justify-content: space-between;
}
.lineage-kinds { display: flex; align-items: center; gap: .35rem; flex-wrap: wrap; }
.lineage-kinds-label {
  font-size: .68rem; text-transform: uppercase; letter-spacing: .07em; color: var(--fg-muted);
}
/* Each link kind gets a colour, and each can be switched off. Turning off the
   kinds nothing verifies shortens the chain to what is actually computed. */
.lineage-kind {
  display: inline-flex; align-items: center; gap: .3rem;
  border: 1px solid var(--border); background: var(--bg-raised); color: var(--fg-muted);
  font: inherit; font-size: .72rem; padding: .12rem .45rem; border-radius: 6px; cursor: pointer;
}
.lineage-kind i { width: .85rem; height: 0; border-top-width: 2px; border-top-style: solid; }
.lineage-kind.k-paste i { border-top-color: var(--accent-2); }
.lineage-kind.k-asserted i { border-top-color: var(--accent); border-top-style: dashed; }
.lineage-kind[aria-pressed="true"] { color: var(--fg); border-color: var(--fg-muted); }
.lineage-kind[aria-pressed="false"] { opacity: .45; text-decoration: line-through; }
.lineage-search { display: inline-flex; align-items: center; gap: .4rem; }
.lineage-search input {
  font: inherit; font-size: .8rem; padding: .28rem .55rem; width: 15rem;
  border: 1px solid var(--border); border-radius: 7px; background: var(--bg-raised); color: var(--fg);
}
.lineage-count { font-size: .72rem; color: var(--fg-muted); font-variant-numeric: tabular-nums; }

.lineage-rail { position: relative; min-height: 0; flex: 1; }
/* The gap is structural: links are drawn in it, and with flush columns an
   edge between neighbours has nowhere to go. */
.lineage-columns {
  display: flex; align-items: stretch; gap: 3.25rem; padding-right: 3.25rem;
  overflow-x: auto; height: 100%; background: var(--bg-sunken);
  border: 1px solid var(--border); border-radius: 10px;
}
.link-layer { position: absolute; inset: 0; pointer-events: none; z-index: 3; }
.link-thread { fill: none; stroke-width: 1.3; opacity: .5; stroke-linecap: round; }
.link-thread.current { stroke-width: 2; opacity: 1; }
.link-brace { fill: none; stroke-width: 1.5; opacity: .75; stroke-linecap: round; }
.link-brace.current { stroke-width: 2; opacity: 1; }
.link-thread.k-paste, .link-brace.k-paste { stroke: var(--accent-2); }
.link-thread.k-asserted, .link-brace.k-asserted { stroke: var(--accent); stroke-dasharray: 5 3; }
.link-thread.docked, .link-brace.docked { opacity: .45; stroke-dasharray: 3 2.5; }

.stage-col {
  flex: 0 0 auto; width: 25rem; min-width: 0; display: flex; flex-direction: column;
  background: var(--bg-raised); border: 1px solid var(--border); border-top: 0; border-bottom: 0;
}
.stage-col.flash { animation: stage-flash 900ms ease-out; }
@keyframes stage-flash { from { background: var(--stale-bg); } to { background: var(--bg-raised); } }
@media (prefers-reduced-motion: reduce) {
  .stage-col.flash { animation: none; outline: 2px solid var(--stale); }
}
.stage-head {
  padding: .5rem .6rem; border-bottom: 1px solid var(--border);
  display: flex; flex-direction: column; gap: .35rem; background: var(--bg-raised);
}
.stage-title { display: flex; align-items: baseline; gap: .45rem; }
.stage-name { font-size: .95rem; font-weight: 640; letter-spacing: -.01em; }
.stage-kind {
  font-size: .6rem; text-transform: uppercase; letter-spacing: .09em; color: var(--fg-muted);
}
.stage-open {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace; font-size: .64rem;
  color: var(--fg-muted); white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  font-variant-numeric: tabular-nums;
}
.stage-search {
  font: inherit; font-size: .74rem; padding: .22rem .45rem;
  border: 1px solid var(--border); border-radius: 6px; background: var(--bg-sunken); color: var(--fg);
}
.stage-body { flex: 1; overflow: auto; padding: 0 0 1.5rem; }

.stage-file {
  display: flex; align-items: center; gap: .3rem; width: 100%; text-align: left;
  border: 0; background: transparent; cursor: pointer; color: var(--fg-muted);
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace; font-size: .68rem;
  padding: .08rem .45rem; white-space: nowrap;
}
.stage-file:hover { background: var(--bg-sunken); color: var(--fg); }
/* The open row shows the relative path and stays put while you scroll: a name
   alone is not a location. Its background reaches above the row so nothing
   shows in the seam between it and the header. */
.stage-file.open {
  position: sticky; top: 0; z-index: 2;
  color: var(--fg); background: var(--bg-raised); font-weight: 650;
  /* The background reaches 6px above the row so nothing shows in the seam
     between it and the header; the matching margin-bottom puts those 6px back
     into the flow, or the first line of the file sits under the row. */
  margin-top: -6px; padding-top: calc(.08rem + 6px); margin-bottom: 6px;
  border-bottom: 1px solid var(--border);
  box-shadow: 0 4px 8px -6px rgba(0, 0, 0, .35);
}
.sf-mark { width: .6rem; flex: 0 0 auto; opacity: .8; }
.sf-name { overflow: hidden; text-overflow: ellipsis; }
.sf-lines { margin-left: auto; opacity: .55; font-variant-numeric: tabular-nums; }
.sf-hits {
  background: var(--stale-bg); color: var(--stale); border: 1px solid var(--stale);
  border-radius: 4px; padding: 0 .2rem; font-size: .58rem; font-variant-numeric: tabular-nums;
}
.sf-runs {
  color: var(--ok); font-size: .58rem; border: 1px solid var(--ok);
  border-radius: 4px; padding: 0 .2rem; font-variant-numeric: tabular-nums; opacity: .85;
}
.sf-where { margin-left: auto; opacity: .7; }
[data-docked]::after {
  content: attr(data-docked) " ↦";
  font-family: ui-monospace, monospace; font-size: .58rem; font-weight: 700;
  color: var(--accent-2); border: 1px solid var(--accent-2); border-radius: 4px;
  padding: 0 .22rem; margin-left: .35rem;
}

.stage-file-body {
  border-left: 2px solid var(--border); margin-left: .9rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: .705rem; line-height: 1.55;
}
.lin-row { display: flex; align-items: flex-start; }
.lin-row:hover { background: var(--bg-sunken); }
.lin-gutter {
  flex: 0 0 2.6rem; text-align: right; padding-right: .5rem; color: var(--fg-muted);
  font-size: .64rem; user-select: none; cursor: ns-resize; font-variant-numeric: tabular-nums;
}
.lin-gutter:hover { background: var(--accent-soft, var(--bg-sunken)); color: var(--fg); }
.lin-text {
  flex: 1; white-space: pre-wrap; word-break: break-word; padding: 0 .5rem 0 .35rem;
  border-left: 2px solid transparent;
}
.lin-row[data-rel="up"] .lin-text { background: var(--stale-bg); border-left-color: var(--accent); }
.lin-row[data-rel="down"] .lin-text { background: var(--neutral-bg); border-left-color: var(--accent-2); }
.lin-row[data-rel="self"] .lin-text { border-left-color: var(--fg); border-left-width: 3px; }
.lin-row[data-hit="1"] .lin-text { background: var(--stale-bg); }
.lin-row[data-blockid] .lin-text { cursor: pointer; }

.hole {
  display: flex; align-items: stretch; background: var(--bg-sunken); margin: .1rem 0;
  border-top: 1px solid var(--border); border-bottom: 1px solid var(--border);
}
/* Two rows of two: the upper pair moves the hole's top edge, the lower pair
   its bottom edge, and the arrow is the direction that edge travels. */
.hole-edges { flex: 0 0 3.1rem; display: flex; flex-direction: column; border-right: 1px solid var(--border); }
.hole-edge { display: flex; flex: 1; }
.hole-edge + .hole-edge { border-top: 1px solid var(--border); }
.hole-btn {
  flex: 1; border: 0; background: transparent; color: var(--fg-muted);
  font: inherit; font-size: .6rem; line-height: 1; padding: .08rem 0; cursor: pointer;
}
.hole-btn + .hole-btn { border-left: 1px solid var(--border); }
.hole-btn:hover:not(:disabled) { background: var(--stale-bg); color: var(--fg); }
.hole-btn:disabled { opacity: .25; cursor: default; }
.hole-label {
  flex: 1; display: flex; align-items: center; justify-content: space-between; gap: .5rem;
  padding: .12rem .5rem; font-size: .64rem; color: var(--fg-muted);
  font-family: ui-monospace, monospace; font-variant-numeric: tabular-nums;
}
.hole-all {
  border: 1px solid var(--border); background: var(--bg-raised); color: var(--fg-muted);
  font: inherit; font-size: .6rem; padding: .05rem .35rem; border-radius: 5px; cursor: pointer;
}
.hole-all:hover { color: var(--fg); }

.stage-elsewhere { margin: .4rem .3rem 0; border-top: 1px dashed var(--border); padding-top: .3rem; }
.stage-elsewhere summary {
  cursor: pointer; color: var(--fg-muted);
  font-family: ui-monospace, monospace; font-size: .64rem; padding: .1rem .15rem;
}
.stage-elsewhere summary:hover { color: var(--fg); }
.stage-elsewhere-entry {
  display: flex; align-items: center; gap: .5rem; width: 100%; text-align: left;
  border: 1px solid transparent; background: transparent; color: var(--fg-muted);
  font-family: ui-monospace, monospace; font-size: .63rem;
  padding: .1rem .35rem; border-radius: 5px; cursor: pointer;
}
.stage-elsewhere-entry:hover { background: var(--bg-sunken); color: var(--fg); border-color: var(--border); }

.drive-crumbline { display: flex; align-items: baseline; justify-content: space-between; gap: 1rem; }
.lineage-view {
  display: flex; flex-direction: column; gap: .6rem; padding: .75rem;
  /* Fill whatever the shell gives it: the rail scrolls, the page does not. */
  flex: 1; min-height: 0; height: 100%;
}
.lineage-view .lineage { flex: 1; min-height: 0; }
.lineage-empty { padding: 2rem; max-width: 42rem; }
.lineage-warning {
  margin: 0; padding: .4rem .6rem; border: 1px solid var(--stale); background: var(--stale-bg);
  color: var(--fg); border-radius: 7px; font-size: .82rem;
}

.demo-modes { display: inline-flex; gap: .25rem; margin-right: .5rem; }
.demo-modes .btn[aria-pressed="true"] { background: var(--bg-raised); border-color: var(--fg-muted); color: var(--fg); }
.demo-lineage { display: flex; flex-direction: column; gap: .5rem; }
.demo-lineage .lineage-columns { height: 26rem; }

.lineage-note {
  margin: 0; padding: .4rem .6rem; border: 1px solid var(--border);
  background: var(--bg-sunken); color: var(--fg-muted); border-radius: 7px; font-size: .8rem;
}
.lineage-kind.k-structural i { border-top-color: var(--ok); border-top-style: dotted; }
.link-thread.k-structural, .link-brace.k-structural { stroke: var(--ok); stroke-dasharray: 2 3; }


/* ---------------------------------------------------------------------------
   The shell: tiles, tabs and dividers.

   Modes are gone; what is on screen is either an arrangement a person built
   (freeform) or one a document declared. See
   docs/specs/freeform/shell-layouts.md.
   --------------------------------------------------------------------------- */

.shell {
  flex: 1;
  min-height: 0;
  display: flex;
}
.shell > * { flex: 1; min-width: 0; min-height: 0; }

.shell-split {
  display: grid;
  min-width: 0;
  min-height: 0;
  flex: 1;
}
.shell-split--row { grid-auto-flow: column; }
.shell-split--column { grid-auto-flow: row; }

.shell-divider {
  /* The track (user-set channel width, default 48px — lib/channelWidth.ts)
     is a CHANNEL for ribbons/braces; the divider draws itself as a thin
     centred line so the width reads as space. The track itself is
     CLICK-THROUGH: however wide the channel, only the slim centred grip
     (and the ports) take the pointer, so bands, braces, and connector
     lines drawn through the channel stay clickable everywhere else. */
  position: relative;
  background: transparent;
  transition: opacity 120ms ease;
  pointer-events: none;
  /* Above the ribbon layer (z-index 3), so the grip and ports win where
     they actually are — and nowhere else. */
  z-index: 4;
}
.shell-divider__grip {
  position: absolute;
  pointer-events: auto;
}
.shell-divider--row .shell-divider__grip {
  top: 0;
  bottom: 0;
  left: 50%;
  width: 10px;
  margin-left: -5px;
  cursor: col-resize;
}
.shell-divider--column .shell-divider__grip {
  left: 0;
  right: 0;
  top: 50%;
  height: 10px;
  margin-top: -5px;
  cursor: row-resize;
}
.shell-divider::before {
  content: "";
  position: absolute;
  background: var(--border);
  opacity: 0.6;
  transition: background 120ms ease, opacity 120ms ease;
}
.shell-divider--row::before {
  top: 0;
  bottom: 0;
  left: 50%;
  width: 2px;
  margin-left: -1px;
}
.shell-divider--column::before {
  left: 0;
  right: 0;
  top: 50%;
  height: 2px;
  margin-top: -1px;
}
.shell-divider:hover::before,
.shell-divider:active::before { background: var(--accent); opacity: 1; }
.shell-divider--row { cursor: col-resize; }
.shell-divider--column { cursor: row-resize; }

.shell-pane {
  display: flex;
  flex-direction: column;
  min-width: 0;
  min-height: 0;
  border: 1px solid transparent;
  background: var(--bg);
}
/* The focused pane takes the next file and the keystrokes, so it has to be
   the one you can see is focused. */
.shell-pane--focus { border-color: color-mix(in srgb, var(--accent) 45%, transparent); }

.shell-tabs {
  display: flex;
  /* Tabs sit ON the strip's bottom edge, so the active one can merge into
     the content below it — a tab that floats mid-strip belongs to nothing. */
  align-items: flex-end;
  gap: 0.4rem;
  padding: 0.25rem 0.3rem 0;
  border-bottom: 1px solid var(--border);
  background: var(--bg-sunken);
  min-height: 1.9rem;
}
.shell-region {
  font-size: 0.68rem;
  text-transform: uppercase;
  letter-spacing: 0.08em;
  color: var(--fg-muted);
  padding: 0 0.35rem;
  border-right: 1px solid var(--border);
}
.shell-tabstrip {
  display: flex;
  align-items: flex-end;
  gap: 0.15rem;
  overflow-x: auto;
  flex: 1;
  scrollbar-width: none;
}
.shell-tabstrip::-webkit-scrollbar { display: none; }

.shell-tab {
  position: relative;
  display: inline-flex;
  align-items: center;
  border-radius: 6px 6px 0 0;
  border: 1px solid transparent;
  border-bottom: none;
  white-space: nowrap;
}
.shell-tab button {
  background: none;
  border: 0;
  color: var(--fg-muted);
  font: inherit;
  font-size: 0.78rem;
  padding: 0.26rem 0.1rem 0.3rem 0.45rem;
  cursor: pointer;
}
/* The file-folder connection: the active tab wears the CONTENT's background,
   carries the strip's border up its sides, and bleeds one pixel over the
   strip's bottom border — tab and pane become one surface, and the accent
   moves to the tab's top edge where a folder tab would crease. */
.shell-tab--on {
  background: var(--bg);
  border-color: var(--border);
  margin-bottom: -1px;
  padding-bottom: 1px;
  box-shadow: inset 0 2px 0 var(--accent);
  z-index: 1;
}
.shell-tab--on button { color: var(--fg); }
.shell-tab__close {
  opacity: 0;
  padding: 0.2rem 0.35rem 0.2rem 0.2rem !important;
  transition: opacity 120ms ease;
}
.shell-tab:hover .shell-tab__close,
.shell-tab--on .shell-tab__close { opacity: 0.6; }
.shell-tab__close:hover { opacity: 1 !important; }

.shell-pane__controls { display: flex; gap: 0.1rem; }
.shell-pane__controls button {
  background: none;
  border: 0;
  color: var(--fg-muted);
  cursor: pointer;
  font-size: 0.8rem;
  padding: 0.15rem 0.3rem;
  border-radius: 4px;
}
.shell-pane__controls button:hover { background: var(--bg); color: var(--fg); }

.shell-pane__body { flex: 1; min-height: 0; overflow: auto; display: flex; flex-direction: column; }
.shell-pane__body > * { flex: 1; min-height: 0; }
.shell-pane__empty {
  display: flex;
  align-items: center;
  justify-content: center;
  height: 100%;
  color: var(--fg-muted);
  font-size: 0.85rem;
  padding: 1rem;
  text-align: center;
}

/* The layout picker: quiet, and only present when there is a choice. */
.layout-picker {
  display: inline-flex;
  align-items: center;
  gap: 0.35rem;
  font-size: 0.78rem;
  color: var(--fg-muted);
}
.layout-picker__label { text-transform: uppercase; letter-spacing: 0.07em; font-size: 0.65rem; }
.layout-picker select {
  font: inherit;
  font-size: 0.8rem;
  color: var(--fg);
  background: var(--bg);
  border: 1px solid var(--border);
  border-radius: 5px;
  padding: 0.15rem 0.35rem;
}

/* A generated file in a pane, with where-it-came-from under it. */
.generated-view { display: flex; flex-direction: column; min-height: 0; flex: 1; }
.generated-view > .output-editor { flex: 1; min-height: 0; }
/* A refused save, said out loud: the server would not map the edit back into
   the document, and a pane that stayed silent about that would let the buffer
   and the document drift apart with nobody told. */
.generated-view__error {
  margin: 0;
  padding: 0.35rem 0.75rem;
  color: var(--danger);
  border-top: 1px solid var(--danger);
  font-size: 0.85rem;
}

/* The problems list: the references panel's shape, because it answers the
   same kind of question — a list of places, clicked to go there. */
.problems-panel__glyph { flex: none; }
.problems-panel__glyph--error { color: var(--danger); }
.problems-panel__glyph--warn { color: var(--warn); }
.problems-panel__message {
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

/* The one debug failure a person can fix from here. A sentence and a button,
   sitting where the wall of error text used to be truncated. */
.debug-strip__missing {
  display: inline-flex;
  align-items: center;
  gap: 0.5rem;
  color: var(--fg);
}
.debug-strip__install { white-space: nowrap; }

/* Picking a sample: a strip under a generated file, present only while lines
   are selected. Deliberately not a floating bubble over the selection — the
   caption is typed here, and a popover that moves when the selection changes
   loses what was half-written into it. */
.sample-picker {
  display: flex;
  align-items: center;
  gap: 0.5rem;
  flex-wrap: wrap;
  padding: 0.35rem 0.75rem;
  border-top: 1px solid var(--border);
  background: var(--bg-subtle, var(--bg));
  font-size: 0.85rem;
}
.sample-picker__range { color: var(--fg-muted); font-variant-numeric: tabular-nums; }
.sample-picker__caption {
  flex: 1;
  min-width: 12rem;
  background: var(--bg);
  color: var(--fg);
  border: 1px solid var(--border);
  border-radius: 5px;
  padding: 0.15rem 0.35rem;
  font-size: 0.85rem;
}
.sample-picker__landed { color: var(--fg-muted); }
.sample-picker__error { color: var(--danger); }

/* The outputs tool: a list, in a pane, not a dock. */
.outputs-tool { list-style: none; margin: 0; padding: 0.4rem; }
.outputs-tool__file {
  display: block;
  width: 100%;
  text-align: left;
  background: none;
  border: 0;
  color: var(--fg-muted);
  font-size: 0.8rem;
  padding: 0.25rem 0.4rem;
  border-radius: 4px;
  cursor: pointer;
}
.outputs-tool__file:hover { background: var(--bg-sunken); color: var(--fg); }
.outputs-tool__file.on { color: var(--accent); }
.outputs-tool__empty { padding: 1rem; }

/* The shell, and the ribbons drawn over it. The overlay is positioned against
   this box, so the two must share an origin. */
.shell-host {
  position: relative;
  flex: 1;
  min-height: 0;
  display: flex;
}

/* The start screen: no projects, no list to choose from — a blank document,
   and whatever the folder already holds. */
.start {
  flex: 1;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 2rem;
}
.start__inner { max-width: 32rem; width: 100%; }
.start__title { font-size: 1.6rem; margin: 0 0 0.35rem; }
.start__lede { color: var(--fg-muted); margin: 0 0 1.5rem; }
.start__new { margin-bottom: 2rem; }
.start__docs h2 {
  font-size: 0.7rem;
  text-transform: uppercase;
  letter-spacing: 0.09em;
  color: var(--fg-muted);
  margin: 0 0 0.5rem;
}
.start__docs ul { list-style: none; margin: 0; padding: 0; }
.start__doc {
  display: block;
  width: 100%;
  text-align: left;
  background: none;
  border: 0;
  border-radius: 5px;
  padding: 0.35rem 0.5rem;
  color: var(--fg);
  font-size: 0.85rem;
  cursor: pointer;
}
.start__doc:hover { background: var(--bg-sunken); }
.start__empty { margin-top: 0.5rem; }

/* Debug, on the file it would run. A document can generate three programs;
   "which one" has an obvious home, and it is not a toolbar. */
.cm-file-chip-debug {
  margin-left: auto;
  background: none;
  border: 1px solid var(--border);
  border-radius: 4px;
  color: var(--fg-muted);
  font: inherit;
  font-size: 0.7rem;
  padding: 0.05rem 0.4rem;
  cursor: pointer;
}
.cm-file-chip-debug:hover { color: var(--accent); border-color: var(--accent); }

/* The Files chooser: a menu, not a tab. Opening it must not cost you the view
   you were reading. */
.files-menu { position: relative; display: inline-flex; }
.files-menu__popover {
  position: absolute;
  top: calc(100% + 0.3rem);
  right: 0;
  z-index: 40;
  min-width: 14rem;
  max-height: 20rem;
  overflow: auto;
  background: var(--bg);
  border: 1px solid var(--border);
  border-radius: 6px;
  box-shadow: 0 8px 24px rgba(0, 0, 0, 0.14);
}

/* A stub: a ribbon whose other end is a file you have not opened. Dashed,
   because it is a claim about somewhere else rather than a line between two
   things you can see, and labelled with where it goes. */
.ribbon-group { cursor: pointer; }
.ribbon-stub { opacity: 0.5; }
.ribbon-group:hover .ribbon-stub { opacity: 0.85; }
.ribbon-label {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 10px;
  fill: var(--fg-muted);
  pointer-events: auto;
}
.ribbon-group:hover .ribbon-label { fill: var(--accent); }

/* Debugger controls: pressed constantly, read once. */
.debug-icon {
  background: none;
  border: 1px solid transparent;
  border-radius: 5px;
  color: var(--fg);
  font-size: 0.95rem;
  line-height: 1;
  padding: 0.25rem 0.45rem;
  cursor: pointer;
}
.debug-icon:hover:not(:disabled) { background: var(--bg-sunken); border-color: var(--border); }
.debug-icon:disabled { opacity: 0.35; cursor: default; }

/* Project search (Mod-Shift-F): an overlay, because the question "where is X
   in this folder" is asked from any arrangement and the answer must not
   rearrange anything to appear. */
.search-panel {
  position: fixed;
  top: 4.5rem;
  left: 50%;
  transform: translateX(-50%);
  z-index: 50;
  display: flex;
  flex-direction: column;
  width: min(44rem, calc(100vw - 2rem));
  max-height: min(30rem, 70vh);
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  box-shadow: 0 8px 24px rgba(0, 0, 0, 0.14);
}
.search-panel__input {
  padding: 0.6rem 0.75rem;
  border: 0;
  border-bottom: 1px solid var(--border);
  border-radius: 8px 8px 0 0;
  background: transparent;
  color: var(--fg);
  font: inherit;
  outline: none;
}
.search-panel__hint {
  margin: 0;
  padding: 0.35rem 0.75rem;
  border-bottom: 1px solid var(--border);
  color: var(--fg-muted);
  font-size: 0.72rem;
}
.search-panel__hint code {
  font-family: ui-monospace, Menlo, monospace;
}
.search-panel__status {
  margin: 0;
  padding: 0.5rem 0.75rem;
  color: var(--fg-muted);
  font-size: 0.8rem;
}
.search-panel__results {
  margin: 0;
  padding: 0.25rem;
  list-style: none;
  overflow: auto;
}
.search-panel__hit {
  display: block;
  width: 100%;
  text-align: left;
  border: 0;
  border-radius: 4px;
  background: transparent;
  color: var(--fg);
  font: inherit;
  padding: 0.35rem 0.5rem;
  cursor: pointer;
}
.search-panel__hit.on { background: color-mix(in srgb, var(--accent-2) 14%, transparent); }
/* Disabled is still an answer: the path is shown, the click goes nowhere. */
.search-panel__hit:disabled { opacity: 0.5; cursor: default; }
.search-panel__where {
  display: flex;
  align-items: baseline;
  gap: 0.5rem;
  font-size: 0.78rem;
}
.search-panel__lines { color: var(--fg-muted); font-size: 0.72rem; }
.search-panel__snippet {
  display: -webkit-box;
  -webkit-line-clamp: 3;
  -webkit-box-orient: vertical;
  overflow: hidden;
  margin-top: 0.15rem;
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.72rem;
  color: var(--fg-muted);
  white-space: pre-wrap;
}

/* the Insert menu -----------------------------------------------------------
   The language vocabulary as a two-pane picker: elements on the left,
   the chosen element's attributes and a live preview of the bytes on the
   right. Modal on purpose — it takes the caret away from the buffer and
   gives it back on insert, so a stray click behind it would be a click into
   text you were mid-sentence in. */

.insert-menu-backdrop {
  position: fixed;
  inset: 0;
  z-index: 60;
  display: flex;
  align-items: flex-start;
  justify-content: center;
  padding: 3rem 1rem 1rem;
  background: rgb(0 0 0 / 0.32);
}
.insert-menu {
  display: grid;
  grid-template-columns: minmax(15rem, 22rem) minmax(20rem, 30rem);
  /* The row is explicitly bounded: an auto row sizes to its content and
     overflows a max-height container, which clips the panel instead of
     letting either pane scroll. */
  grid-template-rows: minmax(0, 1fr);
  width: min(56rem, 100%);
  max-height: min(42rem, calc(100vh - 5rem));
  overflow: hidden;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  box-shadow: 0 12px 40px rgb(0 0 0 / 0.3);
}
.insert-menu:has(.insert-menu__form-pane:only-child) {
  display: block;
  width: min(32rem, 100%);
}
/* Narrow windows drop to one column: the form is what the person came for,
   so it goes first and the list scrolls under it. */
@media (max-width: 52rem) {
  .insert-menu {
    grid-template-columns: 1fr;
    grid-template-rows: minmax(0, 14rem) minmax(0, 1fr);
  }
}

.insert-menu__list-pane {
  display: flex;
  flex-direction: column;
  min-height: 0;
  border-right: 1px solid var(--border);
}
@media (max-width: 52rem) {
  .insert-menu__list-pane {
    border-right: 0;
    border-bottom: 1px solid var(--border);
  }
}
.insert-menu__search {
  padding: 0.6rem 0.75rem;
  border: 0;
  border-bottom: 1px solid var(--border);
  background: transparent;
  color: var(--fg);
  font: inherit;
  outline: none;
}
.insert-menu__list {
  padding: 0.25rem;
  overflow: auto;
}
.insert-menu__empty {
  margin: 0;
  padding: 0.75rem;
  color: var(--fg-muted);
  font-size: 0.78rem;
}
.insert-menu__group-title {
  margin: 0.5rem 0 0.2rem;
  padding: 0 0.5rem;
  color: var(--fg-muted);
  font-size: 0.68rem;
  font-weight: 600;
  letter-spacing: 0.06em;
  text-transform: uppercase;
}
.insert-menu__item {
  display: grid;
  grid-template-columns: 1fr auto;
  gap: 0 0.5rem;
  width: 100%;
  padding: 0.35rem 0.5rem;
  border: 0;
  border-radius: 4px;
  background: transparent;
  color: var(--fg);
  font: inherit;
  text-align: left;
  cursor: pointer;
}
.insert-menu__item:hover { background: color-mix(in srgb, var(--fg) 6%, transparent); }
.insert-menu__item.on { background: color-mix(in srgb, var(--accent-2) 16%, transparent); }
.insert-menu__item-title { font-size: 0.82rem; }
.insert-menu__item-tag { color: var(--fg-muted); font-size: 0.7rem; }
.insert-menu__item-summary {
  grid-column: 1 / -1;
  color: var(--fg-muted);
  font-size: 0.72rem;
}

/* Only the attributes scroll; the preview and the Insert button below them
   stay put, so an element with seven attributes cannot push the button a
   person is reaching for off the bottom of the panel. */
.insert-menu__form-pane {
  display: flex;
  flex-direction: column;
  min-height: 0;
  overflow: hidden;
  padding: 0.75rem 0.9rem 0.9rem;
}
.insert-menu__form-scroll {
  min-height: 0;
  overflow: auto;
}
.insert-menu__header {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 0.5rem;
}
.insert-menu__title { margin: 0; font-size: 1rem; }
.insert-menu__tag {
  color: var(--fg-muted);
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.74rem;
}
.insert-menu__summary {
  margin: 0.2rem 0 0;
  color: var(--fg-muted);
  font-size: 0.78rem;
}
.insert-menu__belongs {
  margin: 0.5rem 0 0;
  padding: 0.35rem 0.5rem;
  border-radius: 4px;
  background: color-mix(in srgb, var(--warn) 12%, transparent);
  color: var(--fg);
  font-size: 0.74rem;
}
.insert-menu__fields {
  display: flex;
  flex-direction: column;
  gap: 0.6rem;
  margin-top: 0.75rem;
}
.insert-menu__label {
  display: flex;
  align-items: baseline;
  gap: 0.4rem;
  font-size: 0.78rem;
}
.insert-menu__attr { color: var(--fg-muted); font-size: 0.7rem; }
.insert-menu__required {
  color: var(--warn);
  font-size: 0.66rem;
  letter-spacing: 0.04em;
  text-transform: uppercase;
}
.insert-menu__input {
  width: 100%;
  margin-top: 0.2rem;
  padding: 0.35rem 0.45rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg);
  color: var(--fg);
  font: inherit;
  font-size: 0.82rem;
}
.insert-menu__input:focus { outline: 1px solid var(--accent); }
.insert-menu__input.bad { border-color: var(--danger); }
.insert-menu__body {
  resize: vertical;
  white-space: pre;
  font-size: 0.76rem;
}
.insert-menu__hint {
  margin: 0.2rem 0 0;
  color: var(--fg-muted);
  font-size: 0.7rem;
}
.insert-menu__problem {
  margin: 0.2rem 0 0;
  color: var(--danger);
  font-size: 0.72rem;
}

.insert-menu__preview {
  margin-top: 0.9rem;
  padding: 0.5rem 0.6rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg-sunken);
}
.insert-menu__preview-title {
  margin: 0 0 0.3rem;
  color: var(--fg-muted);
  font-size: 0.68rem;
  font-weight: 600;
  letter-spacing: 0.06em;
  text-transform: uppercase;
}
.insert-menu__preview-text {
  margin: 0;
  overflow-x: auto;
  color: var(--fg);
  font-size: 0.74rem;
  white-space: pre;
}
.insert-menu__actions {
  display: flex;
  align-items: center;
  justify-content: flex-end;
  gap: 0.5rem;
  margin-top: 0.9rem;
}
.insert-menu__shortcut {
  margin-right: auto;
  color: var(--fg-muted);
  font-size: 0.7rem;
}

/* ribbon terminals ----------------------------------------------------------
   The redesign of where lineage ribbons END when their file has no visible
   text: on the file's tab, or on an "open here" port button the shell lays
   out in the divider between panes (edge rail when there is no divider).
   Nothing here floats over pane content, and the overlay only takes the
   pointer on painted bands. */

/* The overlay itself never takes the pointer; only painted bands do. A band
   is a filled closed path (stroke: none), so visiblePainted — the fill
   equivalent of visibleStroke — makes exactly the painted shape clickable
   and nothing around it. */
.ribbon-layer { pointer-events: none; }
.ribbon { pointer-events: visiblePainted; }

/* Bands ending on chrome are quieter than bands ending on real text, and
   brighten on hover so "this is clickable" is visible before the click. */
.ribbon-to-tab,
.ribbon-to-port { opacity: 0.3; }
.ribbon-to-tab:hover,
.ribbon-to-port:hover { opacity: 0.7; }

/* The connector under a tab a ribbon terminates on: a thin bar at the tab's
   underside, in the ribbon's colour. Decoration only — the tab beneath it is
   the click target, so the bar must never intercept the pointer. */
.ribbon-connector { pointer-events: none; opacity: 0.8; }
.ribbon-connector-c0 { fill: var(--ribbon-0); }
.ribbon-connector-c1 { fill: var(--ribbon-1); }
.ribbon-connector-c2 { fill: var(--ribbon-2); }
.ribbon-connector-c3 { fill: var(--ribbon-3); }
.ribbon-connector-c4 { fill: var(--ribbon-4); }
.ribbon-connector-c5 { fill: var(--ribbon-5); }

/* The divider hosts the port stack; positioning context, and no clipping so
   the buttons (wider than the 4px divider) stay whole. */
.shell-divider--row {
  position: relative;
  overflow: visible;
}

/* The ports, stacked vertically and centred on the divider. A vertical stack
   stays legible however many targets exist: each button is ~20px tall and
   the divider spans the full pane height. Above the ribbon layer (z-index 3)
   so the buttons are always reachable. */
.shell-ports {
  position: absolute;
  top: 50%;
  left: 50%;
  transform: translate(-50%, -50%);
  display: flex;
  flex-direction: column;
  gap: 6px;
  z-index: 4;
  /* The divider hosting this stack is click-through; the ports are not. */
  pointer-events: auto;
}

.shell-port {
  width: 20px;
  height: 20px;
  border-radius: 50%;
  border: 1px solid var(--border);
  background: var(--bg-sunken);
  color: var(--fg-muted);
  font-size: 0.62rem;
  font-weight: 600;
  line-height: 1;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  cursor: pointer;
  padding: 0;
  transition: color 120ms ease, border-color 120ms ease, background 120ms ease;
}
.shell-port:hover {
  border-color: var(--accent);
  color: var(--fg);
  background: var(--bg);
}

/* No divider to live in (single pane, or a column-split root): a thin rail
   at the shell's right edge carries the same stack. Part of the layout — a
   flex sibling of the panes — never an overlay. */
.shell > .shell-ports-rail {
  flex: 0 0 auto;
  position: relative;
  width: 10px;
  background: var(--border);
  opacity: 0.9;
}

/* inline debugging ------------------------------------------------------- */
/* The debugger dissolved into the block it debugs: a one-line strip above
   the debugged editor, the stack in the strip's combo box and in the gutter,
   watches and eval as end-of-line widgets. Nothing here may change how a
   line of code wraps: every runtime annotation is appended AFTER line end. */

/* The wrapper that stacks the strip over the editor inside a pane. */
.debug-block {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: column;
}
.debug-block > .document-editor { flex: 1; }

/* The strip itself: block chrome, one line, quiet until something happens. */
.debug-strip {
  flex: none;
  display: flex;
  align-items: center;
  gap: 0.35rem;
  flex-wrap: wrap;
  margin-bottom: 0;
  padding: 0.2rem 0.6rem;
  border: 0;
  border-bottom: 1px solid var(--border);
  border-radius: 0;
  background: var(--bg-raised);
  font-size: 0.8rem;
}
.debug-strip__dot {
  width: 0.55rem;
  height: 0.55rem;
  border-radius: 50%;
  background: var(--fg-muted);
}
.debug-strip__dot--paused { background: var(--warn); }
.debug-strip__dot--running,
.debug-strip__dot--starting { background: var(--accent-2); }
.debug-strip__dot--finished { background: var(--ok); }
.debug-strip__dot--failed { background: var(--danger); }
.debug-strip__status {
  color: var(--fg-muted);
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.72rem;
}
.debug-strip__stop { color: var(--danger); }
.debug-strip__stack {
  max-width: 16rem;
  padding: 0.15rem 0.3rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg);
  color: var(--fg);
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.72rem;
}
/* The adapter's own exception filters, as switches. Off is the resting
   state and has to look like it: a filter that reads as enabled while the
   debugger runs straight past a throw is worse than no control. */
.debug-strip__exception {
  padding: 0 0.35rem;
  border: 1px solid color-mix(in srgb, var(--fg-muted) 40%, transparent);
  border-radius: 3px;
  background: transparent;
  color: var(--fg-muted);
  font-size: 0.72rem;
  cursor: pointer;
  white-space: nowrap;
}
.debug-strip__exception:hover { color: var(--fg); }
.debug-strip__exception.on {
  border-color: var(--danger);
  background: color-mix(in srgb, var(--danger) 14%, transparent);
  color: var(--fg);
}
.debug-strip__watch-add {
  border: 1px dashed var(--border);
  border-radius: 4px;
  background: transparent;
  color: var(--fg-muted);
  font: inherit;
  font-size: 0.72rem;
  padding: 0.1rem 0.4rem;
  cursor: pointer;
}
.debug-strip__watch-add:hover { color: var(--fg); border-color: var(--fg-muted); }
.debug-strip__watch {
  display: inline-flex;
  align-items: center;
  gap: 0.2rem;
  padding: 0.05rem 0.15rem 0.05rem 0.4rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  font-size: 0.72rem;
  color: var(--fg-muted);
}
.debug-strip__watch button {
  border: 0;
  background: transparent;
  color: var(--fg-muted);
  cursor: pointer;
  padding: 0 0.2rem;
}
.debug-strip__watch button:hover { color: var(--danger); }
.debug-strip__error {
  border-left: 3px solid var(--danger);
  padding-left: 0.5rem;
  color: var(--fg);
  font-size: 0.75rem;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  max-width: 32rem;
}

/* A watched expression's value: the inline-value look, tinted apart so a
   watch reads as something you asked for rather than something offered. */
.cm-debug-watch {
  background: color-mix(in srgb, var(--accent) 10%, transparent);
}

/* The gutter's stack marks select their frame on click. */
.cm-frame-arrow { cursor: pointer; }

/* Inline eval at the paused line: appended after line end like every other
   runtime annotation, so wrapping is untouched. */
.cm-eval { margin-left: 1.2rem; white-space: nowrap; }
.cm-eval-toggle {
  border: 1px dashed color-mix(in srgb, var(--fg-muted) 40%, transparent);
  border-radius: 3px;
  background: transparent;
  color: var(--fg-muted);
  font-size: 0.75em;
  font-style: italic;
  padding: 0 0.3rem;
  cursor: pointer;
  opacity: 0.7;
}
.cm-eval-toggle:hover { opacity: 1; color: var(--fg); }
.cm-eval-input {
  width: 14rem;
  padding: 0 0.3rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: var(--bg);
  color: var(--fg);
  font-family: ui-monospace, Menlo, monospace;
  font-size: 0.8em;
}
.cm-eval-result {
  margin-left: 0.4rem;
  padding: 0 0.3rem;
  border-radius: 3px;
  background: color-mix(in srgb, var(--accent-2) 10%, transparent);
  color: var(--fg-muted);
  font-size: 0.9em;
  font-style: italic;
  white-space: pre;
}

/* rendered blocks ------------------------------------------------------------
   A cell or a diagram showing its RESULT in place of its source. This is a
   replacement decoration — it stands in for real document lines, the way a
   collapsed region does — so it may be as tall as it likes: the rows it
   occupies are rows it took away. The border marks it as standing in for
   text, so it never reads as part of the prose. */
/* A card is a solid object in the text, and the prose measure is not drawn
   through solid objects. The dotted margin line is `.cm-content::before` —
   absolutely positioned, so it paints ABOVE every in-flow block including
   this one, and a card's opaque background is not enough to hide it. Joining
   the positioned layer is: later in the DOM than the line, so later in the
   paint. Without this the wrap marker for prose runs straight down a table,
   where it measures nothing and reads as a column rule. */
/* The gap around a card lives HERE, on a wrapper CodeMirror measures, not as
   a margin on the card — see `RenderedWidget.toDOM`. A block widget's height
   is read with `getBoundingClientRect()`, so a margin is height the height map
   never sees and every line below drifts by it. */
.cm-rendered-frame { padding: 0.35rem 0; }
.cm-exec-output-frame:has(> .cm-rendered:empty) { display: none; }
.cm-rendered {
  margin: 0;
  border: 1px solid var(--border);
  border-left: 3px solid var(--accent-2);
  border-radius: 6px;
  background: var(--bg-raised);
  overflow: hidden;
  position: relative;
  z-index: 1;
}
.cm-rendered:focus-within { border-left-color: var(--accent); }

/* The fold owns the frame, and nothing inside it draws a second one.
   `.cell-panel` and `.diagram-panel` were standalone block widgets once —
   each was its own card, so each carried its own border, radius, background
   and outer margin. They are portalled INSIDE `.cm-rendered` now, which
   supplies all four, and keeping theirs drew a box within a box. Scoped
   rather than deleted: the panels are still self-contained components, and
   the rule that they lose their chrome belongs to the place that replaces
   it. */
.cm-rendered .cell-panel,
.cm-rendered .diagram-panel {
  margin: 0;
  border: none;
  border-radius: 0;
  background: none;
}

/* The commands, as a shell would echo them. The document holds the bare
   command; the `$ ` is decoration standing in for the folded source. */
.cell-command {
  margin: 0;
  padding: 0.4rem 0.6rem 0.3rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.78rem;
  white-space: pre-wrap;
  color: var(--fg);
}
.cell-command-prompt {
  color: var(--fg-muted);
  user-select: none;
}
/* Nothing floats over the picture any more — the diagram's only control is
   its rail icon, so the figure is left alone to be looked at. */
.rendered-diagram { position: relative; }

/* the action rail ----------------------------------------------------------
   One icon per card, down the outer edge of the editor, positioned by
   editor/CardRail.tsx against the same height map the number rail reads.

   This exists so the DOCUMENT contains no cards. A cell's run strip and a
   rendered diagram used to be block widgets: screen rows with no document
   line behind them, which made both gutters skip a number in the middle of a
   monospace document. Out here they cost the text nothing, and the icon
   doubles as the cell's status light. */
.cm-card-rail {
  position: relative;
  flex: 0 0 auto;
  width: 1.5rem;
  overflow: hidden;
  border-left: 1px solid var(--border);
  background: var(--bg-sunken);
}
/* Errors escape the 1.5rem rail via a body portal; wrap long host messages. */
.cm-card-action-error {
  position: fixed;
  z-index: 10000;
  inset-inline: 1rem;
  bottom: 1rem;
  width: min(40rem, calc(100vw - 2rem));
  margin-inline: auto;
  box-sizing: border-box;
  padding: 1rem;
  max-height: 50vh;
  overflow: auto;
  overflow-wrap: anywhere;
  white-space: pre-wrap;
  color: var(--fg);
  background: var(--bg);
  border: 1px solid var(--fail);
  border-radius: .5rem;
  box-shadow: 0 4px 24px #0004;
}
.cm-card-action-error p { margin-block: .5rem; }
.cm-card-rail__icon {
  position: absolute;
  left: 50%;
  transform: translateX(-50%);
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 0;
  border: 1px solid transparent;
  border-radius: 4px;
  background: transparent;
  color: var(--fg-muted);
  font-size: 0.72rem;
  line-height: 1;
  cursor: pointer;
}
.cm-card-rail__icon:hover {
  border-color: var(--border);
  background: var(--bg-raised);
  color: var(--fg);
}
.cm-card-rail__icon:focus-visible {
  outline: 1px solid var(--accent);
  outline-offset: 1px;
}
.cm-card-rail__icon.on {
  border-color: var(--accent);
  background: color-mix(in srgb, var(--accent) 18%, transparent);
  color: var(--fg);
}
/* The icon is the only place a cell's last run is visible now, so its state
   is a colour as well as a glyph. */
.cm-card-rail__icon.is-ok { color: var(--ok); }
.cm-card-rail__icon.is-failed { color: var(--fail); }
.cm-card-rail__icon.is-running { color: var(--accent); }
.cm-card-rail__icon.is-unknown { color: var(--stale); }
.cm-card-rail__fence { color: var(--accent-2); }
.cm-card-rail__diagram { color: var(--accent-2); }
/* Run is the verb that changes the world, so it is the one that reads as a
   control rather than a marker; source and replay are navigation and stay
   quiet until hovered. */
.cm-card-rail__act-source,
.cm-card-rail__act-replay { color: var(--fg-muted); }
/* `.on` is exactly the rendered state (see CardRail's `pressed`), which is
   also where the glyph is the two-character `<>`. Tightened rather than
   shrunk: a smaller face would read as a different kind of control sitting in
   the same column. */
.cm-card-rail__act-source.on {
  border-color: var(--accent-2);
  color: var(--fg);
  font-size: 0.66rem;
  letter-spacing: -0.03em;
  text-indent: -0.03em;
}
.cm-card-rail__icon:disabled {
  cursor: default;
  opacity: 0.7;
}

/* The popover a rail icon opens: beside the icon, over the text, never in it.
   Capped and scrolled internally so a long transcript cannot push its own
   buttons off the screen. */
.cm-card-popover {
  position: absolute;
  right: 2rem;
  z-index: 30;
  width: min(30rem, calc(100% - 4rem));
  max-height: 20rem;
  overflow: auto;
  padding: 0.5rem 0.6rem;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  box-shadow: 0 8px 28px rgb(0 0 0 / 0.32);
}
.cm-card-popover__close {
  position: absolute;
  top: 0.15rem;
  right: 0.3rem;
  border: 0;
  background: transparent;
  color: var(--fg-muted);
  font-size: 1rem;
  line-height: 1;
  cursor: pointer;
}
.cm-card-popover__close:hover { color: var(--fg); }
/* The buttons stay put while the preview scrolls under them — the same rule
   the Insert menu follows, and for the same reason: a long preview must not
   push the control a person is reaching for off the bottom. */
.cm-card-popover .insert-menu__actions {
  position: sticky;
  bottom: -0.5rem;
  margin-bottom: -0.5rem;
  padding: 0.5rem 0 0.4rem;
  background: var(--bg-raised);
}

/* The fence-to-cell panel, inside that popover. */
.fence-convert__header {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 0.5rem;
  padding-right: 1rem;
}
.fence-convert__title { margin: 0; font-size: 0.9rem; }
.fence-convert__lang { color: var(--fg-muted); font-size: 0.72rem; }
.fence-convert__how {
  margin: 0.25rem 0 0.6rem;
  color: var(--fg-muted);
  font-size: 0.74rem;
}
.fence-convert__label {
  display: flex;
  align-items: baseline;
  gap: 0.4rem;
  font-size: 0.78rem;
}
.fence-convert__note {
  margin: 0.5rem 0 0;
  padding: 0.35rem 0.5rem;
  border-radius: 4px;
  background: color-mix(in srgb, var(--warn) 12%, transparent);
  color: var(--fg);
  font-size: 0.72rem;
}

/* dual gutters and brace mode */

/* Each editor's bordered box now holds two children side by side: the
   CodeMirror host and the right line-number rail. The host takes the room;
   the rail is a fixed column the ribbons anchor on. */
.editor-cm-host {
  flex: 1;
  min-width: 0;
  min-height: 0;
  display: flex;
}
/* The right rail: display-only line numbers, absolutely positioned per
   viewport line by editor/RightRail.tsx. pointer-events: none — it must
   never intercept a click, a drag, or a search; the numbers are for reading
   ribbons against, nothing else. */
.cm-right-rail {
  position: relative;
  flex: 0 0 auto;
  overflow: hidden;
  border-left: 1px solid var(--border);
  font-family: ui-monospace, Menlo, monospace;
  font-size: calc(0.72rem * var(--tab-zoom, 1));
  color: var(--fg-muted);
  user-select: none;
  pointer-events: none;
}
.cm-right-rail__line {
  position: absolute;
  left: 0;
  right: 0;
  padding-left: 0.6ch;
  /* Mirror of the left gutter: numbers hug the text they number. The left
     gutter right-aligns (digits end at the code); this rail left-aligns
     (digits start at the code). */
  text-align: left;
  white-space: nowrap;
  overflow: hidden;
}

/* Hovered-ribbon line-number tint, on BOTH rails: the left gutter gets it
   through the lineNumberMarkers facet (editor/lineHighlight.ts), the right
   rail applies the same classes itself. Ribbon colour at low opacity, so the
   involved numbers read as "these lines" without shouting. */
.cm-linehl { border-radius: 3px; }
.cm-linehl-c0 { background: color-mix(in srgb, var(--ribbon-0) 22%, transparent); }
.cm-linehl-c1 { background: color-mix(in srgb, var(--ribbon-1) 22%, transparent); }
.cm-linehl-c2 { background: color-mix(in srgb, var(--ribbon-2) 22%, transparent); }
.cm-linehl-c3 { background: color-mix(in srgb, var(--ribbon-3) 22%, transparent); }
.cm-linehl-c4 { background: color-mix(in srgb, var(--ribbon-4) 22%, transparent); }
.cm-linehl-c5 { background: color-mix(in srgb, var(--ribbon-5) 22%, transparent); }

/* Brace mode: a drawn curly brace per side (stroke, never fill) and a thin
   nub-to-nub link, in the ribbon's colour at 0.75 opacity. */
.ribbon-brace {
  fill: none;
  stroke-width: 1.5;
  stroke-linecap: round;
  opacity: 0.75;
  pointer-events: none;
  transition: opacity 0.12s ease;
}
.ribbon-brace-link { stroke-width: 1.75; }
.ribbon-bc0 { stroke: var(--ribbon-0); }
.ribbon-bc1 { stroke: var(--ribbon-1); }
.ribbon-bc2 { stroke: var(--ribbon-2); }
.ribbon-bc3 { stroke: var(--ribbon-3); }
.ribbon-bc4 { stroke: var(--ribbon-4); }
.ribbon-bc5 { stroke: var(--ribbon-5); }
/* An off-screen endpoint clamped to the pane edge, same statement as the
   faded band tail: there is more document above or below. */
.ribbon-brace.ribbon-clamped { opacity: 0.4; stroke-dasharray: 3 3; }
/* The forgiving hit target over the thin strokes: invisible, but wide enough
   to hover and click the way a filled band can be. */
.ribbon-brace-hit {
  fill: none;
  stroke: transparent;
  stroke-width: 12;
  pointer-events: stroke;
  cursor: pointer;
}
/* Braces ending on chrome are quieter than braces ending on real text, the
   same statement the bands make (the :hover variants there cannot fire here
   — the strokes ignore the pointer — so the group hover below brightens). */
.ribbon-brace.ribbon-to-tab,
.ribbon-brace.ribbon-to-port { opacity: 0.35; }
.ribbon-group:hover .ribbon-brace { opacity: 1; }
.ribbon-group:hover .ribbon-brace.ribbon-clamped { opacity: 0.6; }
.ribbon-group:hover .ribbon-brace.ribbon-to-tab,
.ribbon-group:hover .ribbon-brace.ribbon-to-port { opacity: 0.8; }

/* The Ribbons / Braces toggle in the document toolbar: two labelled halves,
   the pressed one filled, so the current choice reads without a click. */
.ribbon-style-toggle {
  display: inline-flex;
  border: 1px solid var(--border);
  border-radius: 6px;
  overflow: hidden;
}
.ribbon-style-toggle button {
  border: none;
  background: transparent;
  color: var(--fg-muted);
  font-size: 0.75rem;
  padding: 0.2rem 0.55rem;
  cursor: pointer;
}
.ribbon-style-toggle button + button { border-left: 1px solid var(--border); }
.ribbon-style-toggle button[aria-pressed="true"] {
  background: var(--neutral-bg);
  color: var(--fg);
}

/* settings */
/* The LLM API keys page (#/settings), plus the app-level menu notice.
   Reuses the start page's centered column; only the rows are its own. */
.settings__head {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 0.75rem;
}
.settings__rows {
  display: flex;
  flex-direction: column;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-raised);
  overflow: hidden;
}
.settings-row {
  display: flex;
  align-items: center;
  gap: 0.75rem;
  padding: 0.65rem 0.85rem;
}
.settings-row + .settings-row { border-top: 1px solid var(--border); }
.settings-row__who {
  flex: 0 0 11rem;
  display: flex;
  flex-direction: column;
  gap: 0.15rem;
  min-width: 0;
}
.settings-row__label { font-weight: 600; font-size: 0.9rem; }
.settings-row__state {
  font-size: 0.72rem;
  color: var(--fg-muted);
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.settings-row__state.is-configured { color: var(--ok); }
.settings-row__input {
  flex: 1 1 10rem;
  min-width: 0;
  padding: 0.35rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg);
  color: var(--fg);
  font-size: 0.8rem;
}
.settings-row__actions {
  display: flex;
  gap: 0.35rem;
  flex: none;
}
.settings__saved { color: var(--ok); font-size: 0.85rem; }
.settings__note { margin-top: 1rem; font-size: 0.8rem; }

/* "Open a document first" — the transient app-level note a menu pick leaves
   when no document can answer it. */
.menu-notice {
  position: fixed;
  bottom: 1rem;
  left: 50%;
  transform: translateX(-50%);
  padding: 0.4rem 0.9rem;
  border: 1px solid var(--border);
  border-radius: 999px;
  background: var(--bg-raised);
  color: var(--fg);
  font-size: 0.8rem;
  box-shadow: 0 4px 16px rgb(0 0 0 / 0.25);
  z-index: 100;
}

/* tab drag and drop */
/* While a tab is in flight the shell root carries .shell--tab-drag: the
   cursor says "carrying", nothing is selectable, and the ribbon overlay's
   painted bands stop taking pointer events so elementFromPoint hit-testing
   (and the drop itself) can never land on a band. The overlay is the
   .shell's sibling inside .shell-host, hence the general-sibling selector. */
.shell--tab-drag { cursor: grabbing; user-select: none; }
.shell--tab-drag .shell-tab button { cursor: grabbing; }
.shell--tab-drag ~ .ribbon-layer,
.shell--tab-drag ~ .ribbon-layer * { pointer-events: none !important; }

/* The zone preview: a tinted slice of the pane body — the third that would
   become a new pane, or the whole body for "join this pane". Positioned in
   the body, so the body becomes the containing block. */
.shell-pane__body { position: relative; }
.shell-drop {
  position: absolute;
  inset: 0;
  z-index: 6;
  pointer-events: none; /* invisible to the drag's own hit-testing */
  background: color-mix(in srgb, var(--accent-2) 20%, transparent);
  border: 1px solid color-mix(in srgb, var(--accent-2) 55%, transparent);
}
.shell-drop--left { right: 66.666%; }
.shell-drop--right { left: 66.666%; }
.shell-drop--top { bottom: 66.666%; }
.shell-drop--bottom { top: 66.666%; }

/* The insertion caret when the drag is over a tab bar: a thin accent bar at
   the slot the tab would take. left is content-relative (includes the
   strip's scrollLeft), so it stays with the tabs when the strip scrolls. */
.shell-tabstrip { position: relative; }
.shell-drop-caret {
  position: absolute;
  top: 1px;
  bottom: 1px;
  width: 2px;
  margin-left: -1px;
  z-index: 6;
  pointer-events: none;
  background: var(--accent);
}

/* folder tree */
/* The open folder's files, as a pane (shell/FolderTreePane.tsx). One root
   today; each root is its own section so several can stack later. */
.folder-tree {
  flex: 1;
  min-height: 0;
  overflow: auto;
  padding: 0.25rem 0;
  font-size: 0.82rem;
}
.folder-tree__loading,
.folder-tree__error { padding: 0.5rem 0.6rem; }
.folder-tree__header {
  display: flex;
  align-items: center;
  gap: 0.35rem;
  padding: 0.2rem 0.4rem 0.3rem;
}
.folder-tree__name {
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  font-weight: 600;
  color: var(--fg);
}
/* The way to a new document lives here now — the tree replaced the old
   #/documents page, so its header carries that page's one action. */
.folder-tree__new {
  flex: none;
  width: 1.25rem;
  height: 1.25rem;
  line-height: 1;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg-raised);
  color: var(--fg-muted);
  cursor: pointer;
}
.folder-tree__new:hover { color: var(--fg); border-color: var(--accent); }
.folder-tree__truncated { padding: 0 0.6rem 0.25rem; font-size: 0.75rem; }
.folder-tree__list { list-style: none; margin: 0; padding: 0; }
/* Subtree-height branches preserve the row's existing depth and hit targets. */
.folder-tree__branch { position: relative; }
.folder-tree__branch::before, .folder-tree__branch::after {
  content: ""; position: absolute; pointer-events: none; z-index: 1;
  border-color: var(--fg-muted); opacity: .45; border-style: solid;
}
.folder-tree__branch::before {
  left: var(--tree-guide-x); top: 0; bottom: 0; border-width: 0 0 0 1px;
}
.folder-tree__branch:last-child::before { height: .8rem; bottom: auto; }
.folder-tree__branch::after {
  left: var(--tree-guide-x); top: .8rem; width: .4rem; border-width: 1px 0 0;
}
.folder-tree__dir,
.folder-tree__file {
  display: block;
  width: 100%;
  text-align: left;
  border: 0;
  background: none;
  color: var(--fg);
  padding-top: 0.14rem;
  padding-bottom: 0.14rem;
  padding-right: 0.4rem;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  cursor: pointer;
  font-size: inherit;
}
.folder-tree__dir { color: var(--fg-muted); }
.folder-tree__dir:hover,
.folder-tree__file:hover { background: var(--bg-sunken); }
.folder-tree__dir:focus,
.folder-tree__file:focus {
  background: color-mix(in srgb, var(--accent) 16%, var(--bg-sunken));
  box-shadow: inset 2px 0 var(--accent);
  outline: 1px solid var(--accent);
  outline-offset: -1px;
}
.folder-tree__disclosure {
  display: inline-block;
  width: 0.9rem;
  color: var(--fg-muted);
}
.folder-tree__file { padding-left: 0.4rem; }
.folder-tree__file.on { color: var(--accent); }
.folder-tree__notice { padding: 0 0.6rem 0.3rem; font-size: 0.75rem; }
.filesystem-editor {
  min-height: 0;
  border-top: 1px solid color-mix(in srgb, var(--border) 70%, transparent);
}
.filesystem-editor__toolbar {
  display: flex;
  justify-content: flex-end;
  gap: 0.4rem;
  padding: 0.35rem 0.45rem;
  border-bottom: 1px solid var(--border);
  background: var(--bg-sunken);
}
.filesystem-editor__toolbar button {
  min-width: 5.25rem;
  font: inherit;
}
.filesystem-editor__dry-run {
  padding: 0.45rem 0.65rem;
  border-bottom: 1px solid var(--border);
  background: var(--bg);
  font-size: 0.8rem;
}
.filesystem-editor__dry-run strong { font-weight: 600; }
.filesystem-editor__dry-run ol { margin: 0.35rem 0 0; padding-left: 1.4rem; }
.filesystem-editor__dry-run p { margin: 0.35rem 0 0; }
.filesystem-editor__code { min-height: 5rem; }
.filesystem-editor__code .cm-editor { min-height: 5rem; }
.filesystem-editor__code .cm-scroller { overflow: auto; }
.filesystem-editor__code .cm-content { padding: 0.25rem 0.35rem 0.4rem 0; }
.filesystem-editor__code .cm-activeLine {
  background: color-mix(in srgb, var(--accent) 12%, transparent);
}
.filesystem-editor__line--dirty::after { content: " •"; color: var(--accent); }
.filesystem-editor.dirty .cm-content { box-shadow: inset 2px 0 var(--accent); }
.filesystem-editor__status {
  padding: 0.2rem 0.45rem;
  border-top: 1px solid var(--border);
  color: var(--fg-muted);
  font-size: 0.7rem;
}
.filesystem-editor__confirm { display: inline-flex; gap: 0.35rem; margin-left: 0.5rem; }
.filesystem-editor__confirm button { font: inherit; }
.filesystem-editor.dirty .filesystem-editor__status { color: var(--accent); }
/* The right-click menu (shell/TreeContextMenu.tsx): fixed to the pointer, so
   it is positioned in viewport coordinates and cannot be clipped by the
   pane's own overflow. */
.tree-menu {
  position: fixed;
  z-index: 60;
  box-sizing: border-box;
  max-height: calc(100dvh - 8px);
  overflow-y: auto;
  overscroll-behavior: contain;
  padding: 5px;
  border: 1px solid color-mix(in srgb, var(--fg) 18%, transparent);
  border-radius: 9px;
  background: var(--bg-raised);
  color: var(--fg);
  box-shadow: 0 12px 36px #0004, 0 2px 6px #0003, inset 0 1px 0 #ffffff0a;
  font-family: system-ui, -apple-system, "Segoe UI", sans-serif;
  font-size: 13px;
  line-height: 18px;
  user-select: none;
}
.tree-menu__title {
  margin: 0;
  padding: 3px 9px 5px;
  color: var(--fg-muted);
  font-size: 11px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  direction: rtl;
  text-align: left;
}
.tree-menu__item {
  display: block;
  width: 100%;
  min-height: 28px;
  text-align: left;
  border: 0;
  border-radius: 4px;
  background: none;
  color: var(--fg);
  padding: 5px 9px;
  cursor: default;
  font: inherit;
}
.tree-menu__item:hover:not(:disabled),
.tree-menu__item:focus:not(:disabled) {
  background: color-mix(in srgb, var(--accent) 22%, var(--bg-raised));
  outline: none;
}
.tree-menu__item--group {
  position: relative;
  margin-top: 9px;
}
.tree-menu__item--group::before {
  content: "";
  position: absolute;
  top: -5px;
  left: 5px;
  right: 5px;
  height: 1px;
  background: var(--border);
}
.tree-menu__item--danger { color: var(--fail); }
.tree-menu__item:disabled { color: var(--fg-muted); opacity: .55; cursor: default; }
@media (forced-colors: active) {
  .tree-menu__item:focus:not(:disabled) { background: Highlight; color: HighlightText; outline: 1px solid Highlight; }
}

/* A file the app has no way to open: named, present, not pretending to be a
   link. */
.folder-tree__file--inert { color: var(--fg-muted); cursor: default; }
/* A dired mark: the row is one of the set the next verb acts on. */
.folder-tree__dir.marked,
.folder-tree__file.marked {
  background: color-mix(in srgb, var(--accent) 18%, transparent);
}
.folder-tree__mark {
  display: inline-block;
  width: 0.9em;
  color: var(--accent);
  font-weight: 600;
}
/* The one question a verb asks, drawn in the pane under the header. */
.tree-prompt {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 0.35rem;
  margin: 0.25rem 0.5rem;
  padding: 0.35rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg-sunken);
  font-size: 0.85rem;
}
.tree-prompt__label { flex: 1 1 100%; color: var(--fg-muted); }
.tree-prompt__input {
  flex: 1 1 10rem;
  min-width: 0;
  font: inherit;
  padding: 0.15rem 0.35rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: var(--bg);
  color: var(--fg);
}
.tree-prompt__error { flex: 1 1 100%; color: var(--danger); }
.tree-prompt__buttons { display: flex; gap: 0.35rem; }
.tree-prompt__buttons button {
  font: inherit;
  font-size: 0.8rem;
  padding: 0.1rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: none;
  color: var(--fg);
  cursor: pointer;
}
.tree-prompt__verb { border-color: var(--accent) !important; color: var(--accent) !important; }
.tree-rename {
  margin: 0.25rem 0.5rem;
  padding: 0.45rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg-sunken);
  font-size: 0.8rem;
}
.tree-rename__instruction { margin: 0 0 0.35rem; color: var(--fg-muted); }
.tree-rename__contexts { margin: 0 0 0.35rem; padding-left: 1.75rem; color: var(--fg-muted); }
.tree-rename__editor { min-height: 3.2rem; max-height: 14rem; overflow: auto; border: 1px solid var(--border); }
.tree-rename__editor .cm-editor { min-height: 3.2rem; }
.tree-rename__error { color: var(--danger); margin: 0.35rem 0; }
.tree-rename__outcomes { margin: 0.35rem 0; padding-left: 1.25rem; }
.tree-rename__outcomes .ok { color: var(--ok); }
.tree-rename__outcomes .failed { color: var(--danger); }
.tree-rename .tree-prompt__buttons { display: flex; margin-top: 0.4rem; }
.tree-rename .tree-prompt__buttons button {
  font: inherit;
  padding: 0.15rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: none;
  color: var(--fg);
}
.tree-rename--inline {
  z-index: 70;
  margin: 0;
  padding: 0;
  border-color: var(--accent);
  box-shadow: 0 3px 12px rgba(0, 0, 0, 0.32);
}
.tree-rename--inline .tree-rename__editor,
.tree-rename--inline .tree-rename__editor .cm-editor { min-height: 1.55rem; }
.tree-rename--inline .cm-content { padding: 0.08rem 0.35rem; }
.tree-rename--inline .cm-line { padding: 0; }
.tree-rename--inline .tree-prompt__buttons { padding: 0 0.25rem 0.25rem; }
.github-tree__node,
.github-tree__check {
  width: 100%; min-width: 0; display: flex; align-items: center; gap: 0.38rem;
  padding: 0.24rem 0.4rem; color: var(--fg); border: 0; border-radius: 3px;
  background: transparent; text-align: left;
}
.github-tree__node:hover,
.github-tree__check:hover { background: var(--hover, rgba(127,127,127,0.12)); }
.github-tree__node:focus-visible,
.github-tree__check:focus-visible { outline: 1px solid var(--accent); outline-offset: -1px; }
.github-tree__provider {
  flex: 0 0 auto; padding: 0.05rem 0.28rem; border: 1px solid var(--border);
  border-radius: 999px; color: var(--fg-muted); font-size: 0.72rem;
}
.github-tree__state { margin-left: auto; color: var(--fg-muted); font-size: 0.72rem; white-space: nowrap; }
.github-tree__children { margin: 0 0 0.35rem 1.2rem; padding-left: 0.65rem; border-left: 1px solid var(--border); }
.github-tree__facts,
.github-tree__section,
.github-tree__field,
.github-tree__notice,
.github-tree__log { padding: 0.3rem 0.4rem; color: var(--fg-muted); font-size: 0.78rem; }
.github-tree__field label,
.github-tree__new-comment label { display: grid; gap: 0.25rem; }
.github-tree__field textarea,
.github-tree__new-comment textarea {
  box-sizing: border-box; width: 100%; min-height: 5rem; resize: vertical;
  color: var(--fg); border: 1px solid var(--border); border-radius: 3px;
  background: var(--bg); font: inherit;
}
.github-tree__field button,
.github-tree__new-comment button { margin-top: 0.3rem; }
.github-tree__comments p,
.github-tree__section p { margin: 0.2rem 0 0.45rem; color: var(--fg); white-space: pre-wrap; }
.github-tree__byline { color: var(--fg-muted); font-size: 0.72rem; }
.github-tree__log pre { max-height: 22rem; overflow: auto; margin: 0; color: var(--fg); white-space: pre-wrap; }
.github-tree__notice { color: var(--danger); }
.github-tree__unread {
  flex: 0 0 auto; min-width: 1.15rem; height: 1.15rem; display: inline-grid;
  place-items: center; padding: 0 0.2rem; border-radius: 999px;
  background: var(--accent); color: var(--bg); font-size: 0.68rem; font-weight: 700;
}
.github-tree__mark-read { padding: 0.25rem 0.4rem; }
.github-tree__mark-read span { margin-left: 0.4rem; color: var(--danger); }
.folder-tree__file--inert:hover { background: none; }

/* The untitled buffer keeps the folder in view: an aside beside the editor,
   standing in for the tree pane the document shell would give it. */
.untitled-page { flex-direction: row; }
.folder-tree-aside {
  flex: none;
  width: 14rem;
  min-width: 10rem;
  display: flex;
  flex-direction: column;
  min-height: 0;
  border-right: 1px solid var(--border);
  background: var(--bg-raised);
}

/* collapse strip and side tabs */
/* A collapsed pane: the 36px icon strip that stands in its grid track
   (shell/tabStrip.ts fixes the track; the strip only dresses it). */
.shell-pane--collapsed {
  display: flex;
  flex-direction: column;
  align-items: stretch;
  overflow: hidden;
  padding: 0;
}
.shell-pane--collapsed-drop {
  border-color: var(--accent);
  background: color-mix(in srgb, var(--accent) 12%, var(--bg-raised));
}
.shell-strip__expand {
  border: none;
  border-bottom: 1px solid var(--border);
  background: none;
  color: var(--fg-muted);
  font-size: 0.85rem;
  line-height: 1;
  padding: 0.35rem 0;
  cursor: pointer;
}
.shell-strip__expand:hover { background: var(--bg); color: var(--fg); }
.shell-strip__icons {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 2px;
  padding: 4px 0;
  overflow-y: auto;
  overflow-x: hidden;
}
.shell-strip__icon {
  width: 28px;
  height: 28px;
  flex: none;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  border: none;
  border-radius: 6px;
  background: none;
  color: var(--fg-muted);
  cursor: pointer;
  padding: 0;
}
.shell-strip__icon:hover { background: var(--bg); color: var(--fg); }
.shell-strip__icon--on {
  color: var(--accent);
  box-shadow: inset 2px 0 0 var(--accent);
  background: var(--bg);
}
/* The extension monogram ("py", "md"): a tiny text badge, no icon library. */
.shell-strip__mono {
  font-family: var(--mono, ui-monospace, monospace);
  font-size: 0.58rem;
  font-weight: 600;
  letter-spacing: 0.02em;
  border: 1px solid currentColor;
  border-radius: 3px;
  padding: 1px 2px;
  line-height: 1;
  text-transform: lowercase;
}

/* Side tabs: the pane's tabs down a left sidebar, grouped by folder
   (shell/tabStrip.ts's groupTabsByFolder). The top strip becomes a spacer so
   the pane controls keep their corner. */
.shell-pane--side .shell-tabstrip--spacer { flex: 1; }
.shell-pane__row {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: row;
}
.shell-sidetabs {
  position: relative;
  flex: none;
  width: 180px;
  min-width: 0;
  display: flex;
  flex-direction: column;
  gap: 1px;
  padding: 0.25rem 0.2rem;
  overflow-y: auto;
  overflow-x: hidden;
  border-right: 1px solid var(--border);
  /* Same surface as the content beside it: the sidebar is part of the pane,
     not a separate panel — connection over compartments. */
  background: var(--bg);
}
/* A directory header: wayfinding, not a control. */
.shell-sidetabs__dir {
  padding: 0.3rem 0.3rem 0.1rem;
  font-size: 0.62rem;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--fg-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
/* A side tab is the same .shell-tab (same data attributes, same drag), laid
   out as a row instead of a top-strip cell. */
.shell-tab--side {
  display: flex;
  align-items: center;
  width: 100%;
  border-radius: 4px;
}
.shell-tab--side button {
  flex: 1;
  min-width: 0;
  text-align: left;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.shell-tab--side.shell-tab--on {
  /* On a unified surface the active row needs a fill of its own; the left
     accent bar stays as the "you are here" crease. */
  background: var(--neutral-bg);
  margin-bottom: 0;
  padding-bottom: 0;
  border: 1px solid transparent;
  border-radius: 4px;
  box-shadow: inset 2px 0 0 var(--accent);
}
/* The insertion caret while a drag hovers the side tree: the top-strip
   caret turned horizontal. */
.shell-drop-caret--side {
  left: 0.2rem;
  right: 0.2rem;
  bottom: auto;
  width: auto;
  height: 2px;
  margin-left: 0;
  margin-top: -1px;
}

/* ribbon polish -------------------------------------------------------------
   Hover-revealed chrome terminals, tree-row terminals, and the reveal hit
   strip. Connections that end on chrome (a tab, a folder-tree row, a
   divider port) are NOT drawn by default — lines over text all the time
   bury the text. Each one leaves an invisible hover strip on its source
   band's rail edge; hovering it (or the revealed shapes, kept alive by a
   short grace delay) draws the connection. Full pane-to-pane ribbons and
   braces between visible text stay always-on. */

/* The invisible hover region: the only always-present part of a hidden
   connection. Transparent fill, but it takes the pointer — the layer around
   it never does. */
.ribbon-reveal-hit {
  fill: transparent;
  stroke: none;
  pointer-events: all;
  cursor: pointer;
}

/* Revealed shapes fade in rather than pop: the eye should find a line
   growing from the block it was already reading. (Mounting starts the
   animation; the class only marks the state for the transition below.) */
.ribbon-group--revealed .ribbon,
.ribbon-group--revealed .ribbon-brace,
.ribbon-group--revealed .ribbon-connector {
  animation: ribbon-reveal-fade 140ms ease;
}
@keyframes ribbon-reveal-fade {
  from { opacity: 0; }
}

/* While revealed, a chrome-terminated connection is as legible as a hover
   already made it: the quiet resting opacity below is for the old always-on
   rendering and would read as broken now that showing IS hovering. */
.ribbon-group--revealed .ribbon-to-tab,
.ribbon-group--revealed .ribbon-to-tree,
.ribbon-group--revealed .ribbon-to-port { opacity: 0.7; }
.ribbon-group--revealed .ribbon-brace.ribbon-to-tab,
.ribbon-group--revealed .ribbon-brace.ribbon-to-tree,
.ribbon-group--revealed .ribbon-brace.ribbon-to-port { opacity: 0.8; }

/* A connection ending on a folder-tree row: same statement as one ending on
   a tab — chrome, quieter than real text, in the ribbon's colour. */
.ribbon-to-tree { opacity: 0.3; }
.ribbon-to-tree:hover { opacity: 0.7; }
.ribbon-brace.ribbon-to-tree { opacity: 0.35; }
.ribbon-group:hover .ribbon-brace.ribbon-to-tree { opacity: 0.8; }

/* workspace */
/* The untitled buffer as a workspace tab: stack the (optional) failure
   banner over the editor and let the editor take the pane, same shape as
   .debug-block for a document tab. */
.untitled-tab {
  flex: 1;
  min-height: 0;
  display: flex;
  flex-direction: column;
}
.untitled-tab > .document-editor { flex: 1; }

/* tab flash — "it's already open, HERE" (lib/flashTab.ts) */
@keyframes hickory-tab-flash {
  0%, 100% { box-shadow: none; }
  30%, 70% { box-shadow: inset 0 0 0 100px color-mix(in srgb, var(--accent) 30%, transparent); }
}
.shell-tab--flash { animation: hickory-tab-flash 0.45s ease 2; }

/* settings reorg */
/* The Appearance section on #/settings: the display toggles moved out of the
   document toolbar, dressed as ordinary settings rows. */
.settings__appearance { margin-top: 1.75rem; }
.settings__section-title {
  font-size: 1rem;
  font-weight: 600;
  margin: 0 0 0.6rem;
}
.settings-row--appearance .ribbon-style-toggle { flex: none; }
/* A disabled pane control (the collapse chevron on the last visible pane). */
.shell-pane__controls button:disabled {
  opacity: 0.35;
  cursor: default;
  background: none;
  color: var(--fg-muted);
}
/* Side tabs: titles right-aligned toward the pane they name; the close
   button keeps its slot at the row's end. */
.shell-tab--side button { text-align: right; }
.shell-tab--side .shell-tab__close { text-align: center; }

/* change flash */
/* Text that changed because of an edit somewhere else — an output edit
   resolving into the document, or a re-weave landing in a generated pane.
   The decoration is added by editor/changeFlash.ts and removed after the
   fade; the fade itself is pure CSS, running once per mount. */
@keyframes hickory-change-flash {
  from { background-color: color-mix(in srgb, var(--accent) 32%, transparent); }
  to { background-color: transparent; }
}
.cm-change-flash {
  animation: hickory-change-flash 1.2s ease-out forwards;
  border-radius: 2px;
}

/* doc toolbar */
/* Per-document actions (Run, Verify) at the top of each document tab — a
   slim strip in the debug strip's idiom: block chrome, one line, quiet.
   These moved out of the workspace toolbar so each open document can be
   run or verified on its own. */
/* Attached to the editor, not floating above it: one bottom rule and no
   margin, so the strip and the text are one surface with a line between them
   rather than two cards with a gap. */
.doc-tab-toolbar {
  flex: none;
  display: flex;
  align-items: center;
  justify-content: flex-end;
  gap: 0.35rem;
  margin-bottom: 0;
  padding: 0.2rem 0.6rem;
  border: 0;
  border-bottom: 1px solid var(--border);
  border-radius: 0;
  background: var(--bg-raised);
  font-size: 0.8rem;
}
.doc-tab-toolbar .btn:disabled {
  opacity: 0.5;
  cursor: default;
}

/* wrap markers */
/* Continuation rows of a soft-wrapped line, in BOTH gutters: the number
   renders once on the first visual row, and every further row shows a muted
   wrap mark instead of blank space — so a brace or band spanning the tall
   line reads as one logical line continuing. Left side: a display-only
   CodeMirror layer over the number gutter (editor/wrapGutter.ts). Right
   side: per-row rail entries (editor/RightRail.tsx). */
.cm-wrap-gutter-layer {
  pointer-events: none;
}
.cm-wrap-marker {
  color: var(--fg-muted);
  opacity: 0.55;
  font-size: 0.85em;
  text-align: right;
  /* Match lineNumbers(): digits end 3px from the gutter's right edge, and
     the mark sits where a number would. */
  box-sizing: border-box;
  padding-right: 3px;
  overflow: hidden;
  user-select: none;
}
.cm-right-rail__wrap {
  opacity: 0.55;
  font-size: 0.85em;
}

/* ---------------------------------------------------------------------------
   Terminals: sessions, the queue, and the dock.

   The state dot is the whole vocabulary — it appears on a session row, on a
   folded project, on the dock's chips, and on the attention card, and means
   the same thing in all four places. Colours come from the existing tokens so
   a terminal looks like part of this window in every theme.
   --------------------------------------------------------------------------- */

.terminal-pane {
  width: 100%;
  height: 100%;
  background: var(--term-bg);
  padding: 4px 6px;
  box-sizing: border-box;
  overflow: hidden;
  position: relative;
}
/* xterm.js names its root element `terminal xterm` — and `.terminal` is
   already taken in this app by a cell's transcript block
   (`<pre class="terminal">`, capped at 18rem with its own scrollbars).
   The cap silently became the emulator's height: the fit addon measured the
   pane, sized the screen to 51 rows, and 288px of box was drawn around it,
   with scrollbars over the top. Undo the transcript's box here — for the
   emulator only — rather than renaming a class either side owns. */
.terminal-pane .xterm.terminal {
  position: absolute;
  inset: 4px 6px;
  max-height: none;
  padding: 0;
  overflow: hidden;
  line-height: normal;
}

.state-dot {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  flex: none;
  background: var(--fg-muted);
}
.state-dot.state-needs-you {
  background: var(--warn);
  /* The one state that is asking for something gets the only animation. */
  box-shadow: 0 0 0 3px color-mix(in srgb, var(--warn) 25%, transparent);
}
.state-dot.state-working {
  background: var(--accent);
}
.state-dot.state-idle {
  background: var(--border);
}
.state-dot.state-finished {
  background: var(--ok);
}
.state-dot.state-failed {
  background: var(--fail);
}

/* --- the sessions pane --- */

.sessions-pane {
  padding: 8px;
  overflow: auto;
  height: 100%;
  box-sizing: border-box;
}
.sessions-actions {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  align-items: center;
  margin-bottom: 8px;
}
.turbo-toggle {
  display: inline-flex;
  align-items: center;
  gap: 4px;
  color: var(--fg-muted);
  font-size: 0.85em;
}
.worktree-form {
  display: flex;
  gap: 6px;
  align-items: center;
  margin-bottom: 8px;
}
.worktree-form input {
  flex: 1;
  min-width: 0;
}

.session-group {
  margin-bottom: 6px;
}
.session-group-head {
  display: flex;
  align-items: center;
  gap: 6px;
  width: 100%;
  background: none;
  border: 0;
  color: inherit;
  padding: 4px 2px;
  cursor: pointer;
  text-align: left;
}
.session-state {
  color: var(--fg-muted);
  font-size: 0.8em;
  margin-left: auto;
}

.session-row {
  display: flex;
  align-items: center;
  gap: 4px;
  padding-left: 12px;
}
.session-row-active {
  background: var(--bg-raised);
  border-radius: 4px;
}
.session-open {
  display: flex;
  align-items: center;
  gap: 6px;
  flex: 1;
  min-width: 0;
  background: none;
  border: 0;
  color: inherit;
  padding: 3px 2px;
  cursor: pointer;
  text-align: left;
}
.session-title {
  white-space: nowrap;
}
.session-branch {
  color: var(--fg-muted);
  font-size: 0.8em;
}
.session-dirty {
  color: var(--stale);
}
/* The preview takes whatever room is left and gives it back: a long line
   must never push the state dot or the title out of view. */
.session-preview,
.monitor-preview {
  color: var(--fg-muted);
  font-family: var(--mono, ui-monospace, monospace);
  font-size: 0.78em;
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.session-close,
.monitor-close {
  background: none;
  border: 0;
  color: var(--fg-muted);
  cursor: pointer;
  padding: 0 4px;
}

/* --- the monitor dock --- */

.monitor-dock {
  position: fixed;
  left: 0;
  right: 0;
  bottom: 0;
  display: flex;
  gap: 10px;
  align-items: center;
  padding: 4px 10px;
  background: var(--bg-sunken);
  border-top: 1px solid var(--border);
  font-size: 0.85em;
  z-index: 30;
}
/* Amber, not red, and no motion: something it was holding up has stopped,
   which is worth seeing when you look down — not worth interrupting for. */
.monitor-dock-amber {
  border-top-color: var(--warn);
  box-shadow: inset 0 2px 0 -1px var(--warn);
}
.monitor-chip {
  display: flex;
  align-items: center;
  gap: 6px;
  min-width: 0;
  max-width: 340px;
}
.monitor-name {
  background: none;
  border: 0;
  color: inherit;
  cursor: pointer;
  padding: 0;
  white-space: nowrap;
}

/* --- the attention card --- */

.attention-card {
  position: fixed;
  right: 16px;
  bottom: 48px;
  width: min(420px, calc(100vw - 32px));
  background: var(--bg-raised);
  border: 1px solid var(--border);
  border-left: 3px solid var(--warn);
  border-radius: 6px;
  box-shadow: var(--shadow);
  padding: 10px 12px;
  z-index: 40;
}
.attention-card-head {
  display: flex;
  align-items: center;
  gap: 6px;
  margin-bottom: 6px;
}
.attention-branch {
  color: var(--fg-muted);
  font-size: 0.8em;
}
.attention-dirty {
  color: var(--stale);
  font-size: 0.78em;
}
.attention-count {
  margin-left: auto;
  color: var(--fg-muted);
  font-size: 0.78em;
}
.attention-question {
  font-family: var(--mono, ui-monospace, monospace);
  font-size: 0.85em;
  white-space: pre-wrap;
  word-break: break-word;
  margin: 0 0 8px;
}
.attention-choices {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
}
.attention-reply {
  display: flex;
  gap: 6px;
  align-items: center;
  flex-wrap: wrap;
}
.attention-reply input {
  flex: 1;
  min-width: 120px;
}
.attention-card-foot {
  display: flex;
  gap: 6px;
  margin-top: 10px;
}
.attention-empty {
  position: fixed;
  right: 16px;
  bottom: 48px;
  background: var(--bg-raised);
  border: 1px solid var(--border);
  border-radius: 6px;
  padding: 6px 10px;
  color: var(--fg-muted);
  box-shadow: var(--shadow);
  z-index: 40;
}

/* ---------------------------------------------------------------------------
   Scratchpad — the typed way into a notes folder.

   Styled as a place to think rather than a form to fill in: the textarea is the
   pane, and everything else stays out of the way until there is something to
   say.
   --------------------------------------------------------------------------- */

.scratchpad-pane {
  display: flex;
  flex-direction: column;
  gap: 0.35rem;
  min-width: 0;
  min-height: 0;
  flex: 1;
  padding: 0.6rem;
}

.scratchpad-label {
  font-size: 0.8rem;
  font-weight: 600;
  color: var(--fg);
}

.scratchpad-hint {
  margin: 0;
  font-size: 0.75rem;
  color: var(--fg-muted);
}

.scratchpad-text {
  flex: 1;
  min-height: 8rem;
  resize: vertical;
  padding: 0.6rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg-sunken);
  color: var(--fg);
  font: inherit;
  line-height: 1.5;
}

.scratchpad-text:focus-visible {
  outline: 2px solid var(--accent);
  outline-offset: -1px;
}

.scratchpad-actions {
  display: flex;
  align-items: center;
  gap: 0.6rem;
}

.scratchpad-save {
  padding: 0.3rem 0.7rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg-raised);
  color: var(--fg);
  cursor: pointer;
}

.scratchpad-save:disabled {
  opacity: 0.5;
  cursor: default;
}

.scratchpad-saved {
  font-size: 0.75rem;
  color: var(--ok);
}

/* A refusal here always carries a next step, so it gets room to be read
   rather than being reduced to a red border. */
.scratchpad-refused {
  margin: 0;
  padding: 0.45rem 0.6rem;
  border-radius: 4px;
  background: var(--fail-bg);
  color: var(--fg);
  font-size: 0.78rem;
  white-space: pre-wrap;
}

/* ---------------------------------------------------------------------------
   Terminals in the folder tree.

   A session sits at the directory it is working in, so "what is running in
   here" is answered by the same pane that answers "what is in here". Styled
   quieter than a file row: these are transient, and the files are the folder.
   --------------------------------------------------------------------------- */

/* Terminals are visible child nodes beside files. They used to be tiny icons
   on a directory row, with ordinary sessions at zero opacity until hover.
   That made "terminals live in the tree" look exactly like "not built". */
.folder-tree__terminal {
  width: 100%;
  display: flex;
  align-items: center;
  gap: 0.35rem;
  min-height: 1.55rem;
  border: 0;
  background: transparent;
  color: var(--fg-muted);
  text-align: left;
  cursor: pointer;
}
.folder-tree__terminal:hover,
.folder-tree__terminal:focus-visible { color: var(--fg); background: var(--bg-raised); }
.folder-tree__terminal-mark { flex: none; font-size: 0.62rem; }
.folder-tree__terminal-title { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.folder-tree__terminal-state { margin-left: auto; padding-right: 0.45rem; font-size: 0.68rem; }

.folder-tree__terminal.state-needs-you { color: var(--warn); }
.folder-tree__terminal.state-failed { color: var(--fail); }
.folder-tree__terminal.state-working { color: var(--accent-2); }
.folder-tree__terminal.state-finished { color: var(--ok); }
.folder-tree__terminal.state-idle { color: var(--fg-muted); }

/* A monitor session watches rather than works; the ring says so without
   spending another glyph on it. */
.folder-tree__terminal--monitor .folder-tree__terminal-mark {
  outline: 1px dotted currentColor;
  outline-offset: -1px;
}

/* On a collapsed directory: how many sessions are hidden inside it, because a
   folded directory would otherwise hide the processes running in it — exactly
   the thing worth seeing. */
.folder-tree__session-count {
  margin-left: auto;
  font-size: 0.65rem;
  min-width: 1rem;
  padding: 0 0.25rem;
  border-radius: 3px;
  background: var(--neutral-bg);
  color: var(--fg-muted);
  text-align: center;
}
/* ...and if one of them is asking a question, the count says so in colour as
   well as in its tooltip. */
.folder-tree__session-count--urgent {
  background: var(--warn);
  color: var(--bg);
  font-weight: 600;
}

/* the merge view ------------------------------------------------------------
   Opened when two versions of one file both have changes worth keeping — a
   restored draft against a file that moved on while the app was closed.

   The visual job is to make "how much of this is my problem" answerable
   before any of it is read: agreed text is quiet, auto-merged regions are
   visible but plainly settled, and only a real conflict looks like a
   question. */
.merge-view {
  display: flex;
  flex-direction: column;
  min-height: 0;
  height: 100%;
  background: var(--bg);
}
.merge-view__head {
  padding: 0.9rem 1.1rem 0.7rem;
  border-bottom: 1px solid var(--border);
}
.merge-view__title { margin: 0 0 0.35rem; font-size: 0.95rem; font-weight: 600; }
.merge-view__summary { margin: 0; font-size: 0.82rem; color: var(--fg); }
.merge-view__note {
  margin: 0.4rem 0 0;
  font-size: 0.76rem;
  color: var(--fg-muted);
  max-width: 52ch;
}
.merge-view__regions {
  flex: 1;
  min-height: 0;
  overflow: auto;
  padding: 0.6rem 1.1rem 1.2rem;
}
.merge-view__actions {
  display: flex;
  justify-content: flex-end;
  gap: 0.5rem;
  padding: 0.6rem 1.1rem;
  border-top: 1px solid var(--border);
}

.merge-region pre {
  margin: 0;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.8rem;
  white-space: pre-wrap;
  overflow-x: auto;
}
/* Agreed text: present because context is what makes a conflict answerable,
   quiet because it is not the question. */
.merge-region--stable {
  color: var(--fg-muted);
  padding: 0.15rem 0;
}
.merge-region--resolved {
  margin: 0.4rem 0;
  padding: 0.35rem 0.6rem;
  border-left: 3px solid var(--ok);
  background: var(--bg-raised);
  border-radius: 0 5px 5px 0;
}
.merge-region__label {
  margin: 0 0 0.2rem;
  font-size: 0.7rem;
  text-transform: uppercase;
  letter-spacing: 0.04em;
  color: var(--fg-muted);
}
.merge-region--conflict {
  margin: 0.6rem 0;
  padding: 0.5rem 0.6rem;
  border: 1px solid var(--warn);
  border-radius: 6px;
  background: var(--bg-raised);
}
/* Answered, but still shown: the reader may want to change their mind, and a
   conflict that vanished on being answered would take its own context with
   it. */
.merge-region--answered { border-color: var(--ok); }
.merge-region__sides {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 0.6rem;
}
@media (max-width: 52rem) {
  .merge-region__sides { grid-template-columns: 1fr; }
}
.merge-side {
  padding: 0.3rem 0.45rem;
  border-radius: 5px;
  border: 1px solid transparent;
}
.merge-side--taken {
  border-color: var(--ok);
  background: color-mix(in srgb, var(--ok) 10%, transparent);
}
.merge-region__choices {
  display: flex;
  flex-wrap: wrap;
  gap: 0.35rem;
  margin-top: 0.5rem;
}
.btn-small {
  font-size: 0.74rem;
  padding: 0.15rem 0.5rem;
}

/* printing ------------------------------------------------------------------
   The printable copy is written into `.print-sheet` by lib/printing.ts and
   removed again the moment the dialog closes; it is never part of the page a
   reader sees. The rule below is what makes the rest of the app disappear
   while it is there.

   Why not print the editor itself: CodeMirror virtualises, so only the lines
   near the viewport exist in the DOM. Printing the window would print one
   screenful, silently, and the paper would look fine. */
.print-sheet { display: none; }

@media print {
  /* Everything the app draws is chrome as far as paper is concerned. */
  body > *:not(.print-sheet) { display: none !important; }
  /* The only rules in this file that do not style through var(--…), and the
     only ones that should be.
     
     The token guard exists because a raw colour in a rule is invisible to two
     of the three themes. Paper is not one of the three themes: it is white,
     the ink is black, and that is true whichever palette the reader has the
     app set to. Named colours rather than tokens, so nothing here can be
     "fixed" later by pointing it at a theme that does not apply. */
  .print-sheet {
    display: block;
    color: black;
    background: white;
  }
  .print-sheet__title {
    font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
    font-size: 14pt;
    margin: 0 0 12pt;
    padding-bottom: 4pt;
    border-bottom: 1px solid gray;
  }
  .print-sheet__body {
    font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
    font-size: 9pt;
    line-height: 1.45;
    /* Paper has a hard measure, and a printed line that runs off the right
       edge is simply gone — so here, unlike on screen, code wraps too. */
    white-space: pre-wrap;
    word-break: break-word;
    margin: 0;
  }
  @page {
    margin: 18mm 15mm;
  }
}

/* zoom ---------------------------------------------------------------------
   Two scopes, one mechanism: a font size, never a transform. A transform
   scales rendered pixels — blurry text, hit targets that no longer line up
   with what is drawn, and a scrollbar belonging to the untransformed box.
   This file sizes in `rem` almost throughout, so moving the root's font size
   re-lays-out at the new size, which is what zoom is supposed to mean.

   `--ui-zoom` is set on <html> by lib/zoom.ts; `--tab-zoom` is set per tab
   body by the workspace. A tab at 100% therefore inherits the window's level
   and nothing else, which is why the two compose instead of fighting. */
html {
  font-size: calc(100% * var(--ui-zoom, 1));
}
.tab-zoom {
  font-size: calc(1rem * var(--tab-zoom, 1));
  /* The box is a layout passthrough: it exists to carry a font size, and a
     pane's body still has to fill the pane. */
  display: flex;
  flex-direction: column;
  min-height: 0;
  min-width: 0;
  flex: 1;
}

/* The tree row a revealed ribbon is aiming at.
   
   A tree row is wide and its file name is left-aligned, so the ribbon lands on
   the row's near vertical edge — inches away from the name it means. The line
   says "one of these rows"; this says which one. The tint carries the
   ribbon's own colour, so several revealed at once stay told apart and the
   row matches the line that reaches it. */
.folder-tree__row--aimed {
  background: color-mix(in srgb, var(--ribbon-0) 22%, transparent);
  box-shadow: inset 2px 0 0 var(--ribbon-0);
  border-radius: 2px;
}
.folder-tree__row--aimed[data-ribbon-color="1"] {
  background: color-mix(in srgb, var(--ribbon-1) 22%, transparent);
  box-shadow: inset 2px 0 0 var(--ribbon-1);
}
.folder-tree__row--aimed[data-ribbon-color="2"] {
  background: color-mix(in srgb, var(--ribbon-2) 22%, transparent);
  box-shadow: inset 2px 0 0 var(--ribbon-2);
}
.folder-tree__row--aimed[data-ribbon-color="3"] {
  background: color-mix(in srgb, var(--ribbon-3) 22%, transparent);
  box-shadow: inset 2px 0 0 var(--ribbon-3);
}
.folder-tree__row--aimed[data-ribbon-color="4"] {
  background: color-mix(in srgb, var(--ribbon-4) 22%, transparent);
  box-shadow: inset 2px 0 0 var(--ribbon-4);
}
.folder-tree__row--aimed[data-ribbon-color="5"] {
  background: color-mix(in srgb, var(--ribbon-5) 22%, transparent);
  box-shadow: inset 2px 0 0 var(--ribbon-5);
}

/* find and replace across the folder ----------------------------------------
   At the top of the tree rather than in an overlay: this is a list you work
   through while the tree beneath it stays where it was. The ranked search
   overlay (⌘⇧F) is the other thing and stays — "where is the bit about
   invoices" and "rename this in 40 files" are different jobs. */
.tree-find__open {
  width: 100%;
  text-align: left;
  padding: 0.25rem 0.5rem;
  border: 0;
  border-bottom: 1px solid var(--border);
  background: none;
  color: var(--fg-muted);
  font-size: 0.74rem;
  cursor: pointer;
}
.tree-find__open:hover { color: var(--fg); background: var(--bg-raised); }

.tree-find {
  border-bottom: 1px solid var(--border);
  padding: 0.4rem 0.5rem 0.5rem;
  background: var(--bg-raised);
  max-height: 60%;
  overflow: auto;
}
.tree-find__fields { display: flex; gap: 0.3rem; align-items: center; }
.tree-find__input {
  flex: 1;
  min-width: 0;
  padding: 0.15rem 0.35rem;
  font-size: 0.76rem;
  background: var(--bg);
  color: var(--fg);
  border: 1px solid var(--border);
  border-radius: 4px;
}
.tree-find__input:focus { outline: none; border-color: var(--accent); }
.tree-find__close {
  border: 0;
  background: none;
  color: var(--fg-muted);
  cursor: pointer;
  font-size: 0.9rem;
  line-height: 1;
}
.tree-find__options { display: flex; gap: 0.2rem; margin-top: 0.3rem; }
.tree-find__toggle {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.66rem;
  padding: 0.05rem 0.3rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: var(--bg);
  color: var(--fg-muted);
  cursor: pointer;
}
.tree-find__toggle--on {
  background: var(--accent);
  border-color: var(--accent);
  color: var(--bg);
}
.tree-find__summary { margin: 0.4rem 0 0; font-size: 0.72rem; color: var(--fg-muted); }
.tree-find__error { margin: 0.4rem 0 0; font-size: 0.72rem; }
.tree-find__actions { margin-top: 0.4rem; }

.tree-find__files { list-style: none; margin: 0.5rem 0 0; padding: 0; }
.tree-find__files ul { list-style: none; margin: 0; padding: 0; }
.tree-find__path {
  margin: 0.4rem 0 0.1rem;
  font-size: 0.72rem;
  color: var(--fg);
  display: flex;
  align-items: center;
  gap: 0.35rem;
}
/* Shown, not hidden: its matches are real and worth reading. It is the WRITE
   that is refused, and the badge says why. */
.tree-find__file--generated .tree-find__path { color: var(--fg-muted); }
.tree-find__generated {
  font-size: 0.6rem;
  padding: 0 0.25rem;
  border-radius: 3px;
  background: var(--neutral-bg);
  color: var(--fg-muted);
}
.tree-find__hit {
  display: flex;
  gap: 0.45rem;
  width: 100%;
  text-align: left;
  border: 0;
  background: none;
  color: var(--fg-muted);
  font-size: 0.7rem;
  padding: 0.05rem 0.3rem;
  cursor: pointer;
}
.tree-find__hit:hover { background: var(--bg-sunken); color: var(--fg); }
.tree-find__line { flex: none; min-width: 2.2em; text-align: right; opacity: 0.7; }
.tree-find__text {
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

/* the blame column ----------------------------------------------------------
   Left of the line numbers, and off by default. The numbers stay against the
   text because they are the coordinate everything else in this app refers to —
   a stack trace, a ribbon, a collaborator saying "line 40" — so the annotation
   goes outside them.

   A run of lines from one commit is labelled once, at its first line. Every
   row here is therefore either a boundary or blank, which is what keeps the
   column readable instead of a wall of the same name. */
.cm-blame-gutter {
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.68em;
  color: var(--fg-muted);
  user-select: none;
}
.cm-blame-entry {
  display: inline-block;
  max-width: 14em;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  padding: 0 0.5em 0 0.4em;
  opacity: 0.75;
}
.cm-blame-entry:hover { opacity: 1; color: var(--fg); }
/* Uncommitted is yours and is the one state worth telling apart at a glance:
   it is the difference between "this is history" and "this is what you are
   in the middle of". */
.cm-blame-entry--mine { color: var(--accent-2); font-style: italic; }
/* CodeMirror's width-reserving spacer. Never counted as an entry. */
.cm-blame-spacer { display: inline-block; }

/* the status bar ------------------------------------------------------------
   A status bar earns its permanent row by answering questions you would
   otherwise go and look for, and loses it the moment it shows things nobody
   reads. Left is the state of the WORK — how much is wrong, what is waiting.
   Right is the state of the VIEW — where the caret is, what the file is. A
   glance to one side answers one kind of question. */
.status-bar {
  flex: 0 0 auto;
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 1rem;
  height: 1.45rem;
  padding: 0 0.6rem;
  border-top: 1px solid var(--border);
  background: var(--bg-raised);
  font-size: 0.7rem;
  color: var(--fg-muted);
  user-select: none;
}
.status-bar__left,
.status-bar__right {
  display: flex;
  align-items: center;
  gap: 0.7rem;
  min-width: 0;
}
.status-bar__item {
  display: inline-flex;
  align-items: center;
  gap: 0.2rem;
  border: 0;
  background: none;
  color: inherit;
  font: inherit;
  padding: 0 0.15rem;
  border-radius: 3px;
  cursor: default;
  white-space: nowrap;
}
button.status-bar__item { cursor: pointer; }
button.status-bar__item:hover { background: var(--bg-sunken); color: var(--fg); }
.status-bar__glyph { opacity: 0.8; }
/* Loud only when something is actually wrong. A bar that is always coloured
   is a bar whose colour means nothing. */
.status-bar__item--loud { color: var(--fail); }
.status-bar__item--attention { color: var(--warn); }
.status-bar__path {
  overflow: hidden;
  text-overflow: ellipsis;
  /* The path is the one thing here allowed to be long, and the one thing
     allowed to lose its tail: the end of a path is the file name, which the
     tab already shows. */
  direction: rtl;
  text-align: left;
  max-width: 28ch;
}

/* The agent as a PANE rather than a dock.
   
   A dock made the conversation a mode: it sat over the document it was about,
   and collapsing it was the only way to see the thing you were asking about.
   As a pane it fills its pane — no radius, no shadow, no lift — and it can be
   moved, split, resized, and closed like everything else in the shell. */
.chat-dock--pane {
  flex: 1;
  min-height: 0;
  margin-top: 0;
  padding: 0.4rem 0.55rem 0.5rem;
  border: 0;
  border-radius: 0;
  background: var(--bg);
  box-shadow: none;
  overflow: hidden;
}
.chat-toggle--static {
  font-weight: 600;
  color: var(--fg);
}
.chat-pane__empty { padding: 0.8rem; font-size: 0.8rem; }

/* the top field ------------------------------------------------------------
   One control that understands four prefixes, rather than four controls to
   learn and four places to look. */
.workspace-top {
  flex: 0 0 auto;
  display: flex;
  justify-content: center;
  padding: 0.3rem 0.6rem;
  border-bottom: 1px solid var(--border);
  background: var(--bg-raised);
}
.command-bar { position: relative; width: min(38rem, 100%); }
.command-bar__input {
  width: 100%;
  padding: 0.2rem 0.6rem;
  font-size: 0.78rem;
  background: var(--bg);
  color: var(--fg);
  border: 1px solid var(--border);
  border-radius: 5px;
  text-align: center;
}
.command-bar__input:focus { outline: none; border-color: var(--accent); text-align: left; }
.command-bar__panel {
  position: absolute;
  top: calc(100% + 0.3rem);
  left: 0;
  right: 0;
  z-index: 40;
  max-height: 22rem;
  overflow: auto;
  background: var(--bg-raised);
  border: 1px solid var(--border);
  border-radius: 6px;
  box-shadow: 0 10px 30px rgb(0 0 0 / 28%);
}
/* The hint is how the prefixes are discoverable without a help page. */
.command-bar__hint {
  margin: 0;
  padding: 0.25rem 0.55rem;
  font-size: 0.66rem;
  color: var(--fg-muted);
  border-bottom: 1px solid var(--border);
}
.command-bar__empty { margin: 0; padding: 0.5rem 0.55rem; font-size: 0.74rem; }
.command-bar__list { list-style: none; margin: 0; padding: 0.2rem 0; }
.command-bar__item {
  display: flex;
  align-items: baseline;
  gap: 0.5rem;
  width: 100%;
  text-align: left;
  border: 0;
  background: none;
  color: var(--fg);
  font: inherit;
  font-size: 0.76rem;
  padding: 0.2rem 0.55rem;
  cursor: pointer;
}
.command-bar__item--on { background: var(--accent); color: var(--bg); }
.command-bar__detail {
  flex: 1;
  min-width: 0;
  font-size: 0.68rem;
  opacity: 0.7;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

/* the welcome pane ---------------------------------------------------------
   What an empty workspace says instead of nothing. Everything on it does
   something: a row is a verb or a document, never a link to a tour. */
.welcome {
  flex: 1;
  min-height: 0;
  overflow: auto;
  display: flex;
  justify-content: center;
  padding: 2.5rem 1.5rem;
}
.welcome__inner { width: 100%; max-width: 46rem; }
.welcome__head { margin-bottom: 2rem; }
.welcome__title { margin: 0; font-size: 2rem; font-weight: 300; letter-spacing: -0.01em; }
.welcome__sub { margin: 0.2rem 0 0; color: var(--fg-muted); font-size: 0.9rem; }
.welcome__columns {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 2.5rem;
}
@media (max-width: 46rem) {
  .welcome__columns { grid-template-columns: 1fr; gap: 1.5rem; }
}
.welcome__h2 {
  margin: 0 0 0.5rem;
  font-size: 0.72rem;
  text-transform: uppercase;
  letter-spacing: 0.09em;
  color: var(--fg-muted);
  font-weight: 600;
}
.welcome__list { list-style: none; margin: 0; padding: 0; }
.welcome__action {
  display: block;
  width: 100%;
  text-align: left;
  border: 0;
  background: none;
  color: var(--accent);
  font: inherit;
  font-size: 0.86rem;
  padding: 0.22rem 0.3rem;
  border-radius: 4px;
  cursor: pointer;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.welcome__action:hover { background: var(--bg-raised); }
.welcome__empty { font-size: 0.82rem; margin: 0; }
.welcome__foot {
  margin-top: 2.5rem;
  padding-top: 0.8rem;
  border-top: 1px solid var(--border);
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 0.76rem;
  color: var(--fg-muted);
}
.welcome__toggle { display: flex; align-items: center; gap: 0.4rem; cursor: pointer; }

/* tables ---------------------------------------------------------------------
   A grid, not a list of inputs: the thing that makes a table editor worth
   having is moving around it without the mouse. A cell is a plain span until
   you enter it — a grid of a thousand live inputs scrolls badly and reads
   worse. */
.table-panel {
  display: flex;
  flex-direction: column;
  gap: 0.35rem;
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
  font-size: 0.8rem;
}
/* Past nine rows the panel pins its own height in pixels (TablePanel.tsx) and
   this cap never comes into it; it is the backstop for a table that fits,
   whose height is its content's. */
.table-panel__scroll { overflow: auto; max-height: 24rem; position: relative; }
/* The map-in-a-page rule (see components/Engaged.tsx): until the reader
 * clicks into the table, the wheel is the document's — the grid keeps its
 * height but scrolls nothing of its own. Engaged, it scrolls as before and
 * the ring says who owns the wheel. */
.engaged-gate { outline: none; }
.engaged-gate:not(.engaged-gate--on) .table-panel__scroll { overflow: hidden; }
.engaged-gate--on .table-panel__scroll { box-shadow: inset 0 0 0 1px var(--accent); }

/* The name box and the formula bar. A1 stops being a convention somebody has
   to be told about once the selected cell says its own name, and the bar is
   the only place a formula's TEXT is visible while the grid shows what it came
   to. */
.table-panel__bar {
  display: flex;
  align-items: stretch;
  gap: 0;
  border: 1px solid var(--border);
  border-radius: 4px;
  overflow: hidden;
}
.table-panel__name {
  flex: 0 0 4.5rem;
  display: flex;
  align-items: center;
  justify-content: center;
  padding: 0.16rem 0.4rem;
  background: var(--bg-sunken);
  border-right: 1px solid var(--border);
  font-size: 0.74rem;
}
.table-panel__fx {
  display: flex;
  align-items: center;
  padding: 0 0.45rem;
  background: var(--bg-sunken);
  border-right: 1px solid var(--border);
  font-style: italic;
  font-size: 0.72rem;
  opacity: 0.7;
}
.table-panel__formula {
  flex: 1;
  min-width: 0;
  padding: 0.16rem 0.45rem;
  border: 0;
  background: var(--bg);
  color: var(--fg);
  font-size: 0.78rem;
}
.table-panel__formula:focus { outline: 2px solid var(--accent); outline-offset: -2px; }
.table-panel__formula:disabled { background: var(--bg-sunken); }

/* Declared widths, not measured ones. A cell is a span until you enter it and
   an input while you are in it, and under automatic layout those two measure
   differently — so entering a cell resized the table under the pointer. */
.table-panel__grid {
  border-collapse: separate;
  border-spacing: 0;
  table-layout: fixed;
  /* TablePanel declares the sum of the column widths plus the gutter.
     A numeric width makes fixed layout honor those widths even for long text.
     A table narrower than the panel simply ends at its last column. */
}
.table-panel__grid th,
.table-panel__grid td {
  border-right: 1px solid var(--border);
  border-bottom: 1px solid var(--border);
  padding: 0;
  text-align: left;
  vertical-align: top;
  overflow: hidden;
}
/* Every row is exactly one row tall, borders included — which is what lets
   the panel say "nine rows" in pixels and be right, and what stops entering a
   cell (a span becomes an input) from changing a row's height. The numbers
   come from TablePanel.tsx so there is one of them, not two that drift. */
.table-panel__grid tbody th,
.table-panel__grid tbody td {
  height: var(--table-row-height, 24px);
  box-sizing: border-box;
}
.table-panel__grid thead th {
  height: var(--table-head-height, 22px);
  box-sizing: border-box;
}
.table-panel__grid tr > *:first-child { border-left: 1px solid var(--border); }
.table-panel__grid thead th { border-top: 1px solid var(--border); }

/* The A1 furniture: letters across the top, numbers down the side. Both are
   sticky, because a reference you have to scroll back to find is a reference
   you count out by hand instead. */
/* Scoped to the grid so these beat the plain `th`/`td` alignment above them,
   which is the body's and not the furniture's. */
.table-panel__grid .table-panel__head,
.table-panel__grid .table-panel__gutter,
.table-panel__grid .table-panel__corner {
  background: var(--bg-sunken);
  font-weight: 500;
  font-size: 0.68rem;
  text-align: center;
  vertical-align: middle;
  color: var(--muted, inherit);
  user-select: none;
  cursor: pointer;
  padding: 0.1rem 0.2rem;
}
/* `sticky` is a positioned ancestor, so the resize handle needs nothing more. */
.table-panel__head { position: sticky; top: 0; z-index: 2; }
.table-panel__gutter-col { width: 2.6rem; }
.table-panel__gutter { position: sticky; left: 0; z-index: 1; }
/* The corner takes the whole table, as every spreadsheet's does — so it is a
   target now, and says so. */
.table-panel__corner {
  position: sticky;
  top: 0;
  left: 0;
  z-index: 3;
}
/* Scoped for the same reason as the rule above: the furniture's own
   background would otherwise outrank the highlight that says which row and
   column the selected cell is in. */
.table-panel__grid .table-panel__head--active,
.table-panel__grid .table-panel__gutter--active {
  background: var(--accent);
  color: var(--bg);
}

/* The header ROW of the CSV — the first line of the file, when it names the
   columns. Distinct from the letter row above it, which is the grid's own
   furniture and is not in the file at all. */
.table-panel__names .table-panel__cell { font-weight: 600; }

/* Every grid line is a handle: the right edge of a column and the bottom edge
   of a row, in the header, in the row numbers, and in every cell — because the
   line you want to move is usually the one your pointer is already next to.
   Five pixels, and a press that does not move falls through to the cell
   underneath (see `Resizer`), so an edge is never a dead zone. */
.table-panel__resizer {
  position: absolute;
  /* Above the cell, which fills the whole box. */
  z-index: 1;
}
.table-panel__resizer--column {
  top: 0;
  right: 0;
  width: 5px;
  height: 100%;
  cursor: col-resize;
}
.table-panel__resizer--row {
  left: 0;
  bottom: 0;
  height: 5px;
  width: 100%;
  cursor: row-resize;
  /* Where the two meet, the column wins: a corner is ambiguous and column
     edges are what people reach for. */
  z-index: 0;
}
/* The handles are absolutely positioned, so every cell that holds one has to
   be their containing block. The header and the row numbers already are —
   they are sticky. */
.table-panel__grid tbody td,
.table-panel__grid tbody th { position: relative; }
.table-panel__cell {
  display: block;
  padding: 0.16rem 0.4rem;
  min-height: 1.2em;
  /* Fixed-height rows let the text box fill the cell. Prose-wrapped rows
     size it to its content and use the tallest cell to size the row. */
  height: 100%;
  box-sizing: border-box;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: var(--table-cell-white-space, pre);
  overflow-wrap: anywhere;
  cursor: cell;
}
/* A drag across the grid selects CELLS. Without this it also drags a text
   selection through them, so sweeping a rectangle leaves the prose either
   side of the table highlighted blue. Scoped to `[role="gridcell"]`, which is
   set only where the table can be edited: a read-only table is text somebody
   may well want to select and copy. */
.table-panel__cell[role="gridcell"] { user-select: none; }
/* Keep one full-cell ring for selection, keyboard focus and inline editing. */
.table-panel__grid td:has(> .table-panel__cell--selected, > .table-panel__cell:focus-visible, > .table-panel__input) {
  outline: 2px solid var(--accent);
  outline-offset: -2px;
}
.table-panel__grid .table-panel__cell:focus-visible {
  outline: none;
}
/* The rest of a range. The anchor keeps the ring — it is still the cell the
   formula bar edits — and everything swept with it gets a wash instead, so a
   selection of forty cells has one focus point rather than forty. */
.table-panel__grid .table-panel__cell--within {
  background: color-mix(in srgb, var(--accent) 18%, transparent);
}
/* A letter or a number that was CLICKED, as opposed to one merely lit because
   the anchor is in that row. The difference matters: `− Column` acts on the
   first and not on the second. */
.table-panel__grid .table-panel__head--taken,
.table-panel__grid .table-panel__gutter--taken {
  background: var(--accent);
  color: var(--bg);
  font-weight: 700;
}
/* Stepping: the cell whose turn it is, and the cells it read. Deliberately
   not the selection's colour — what is selected and what is running are two
   different facts about the same grid, and one wash for both would be a lie
   whenever they disagree. */
.table-panel__grid .table-panel__cell--stepping {
  outline: 2px solid var(--warn);
  outline-offset: -2px;
  background: color-mix(in srgb, var(--warn) 18%, transparent);
}
/* Wash the referenced rectangle with the formula color. A single cell
   also gets a dashed outline, while the editor keeps its solid focus ring. */
.table-panel__grid [data-formula-reference] :is(.table-panel__cell, .table-panel__input) {
  background: color-mix(in srgb, var(--accent-2) 24%, var(--bg-raised));
}
.table-panel__grid [data-formula-reference="cell"] .table-panel__cell--pointed {
  outline: 2px dashed var(--accent-2);
  outline-offset: -2px;
}
.table-panel__grid .table-panel__cell--read {
  background: color-mix(in srgb, var(--accent-2) 16%, transparent);
  box-shadow: inset 0 0 0 1px color-mix(in srgb, var(--accent-2) 55%, transparent);
}

.table-panel__input {
  display: block;
  width: 100%;
  /* For the same reason, and so entering a tall cell does not shrink it back
     to one line under the pointer. */
  height: 100%;
  box-sizing: border-box;
  padding: 0.16rem 0.4rem;
  border: 0;
  background: var(--bg-raised);
  color: var(--fg);
  font: inherit;
  outline: none;
}
/* Match the pane dividers while giving the table its own pointer target. */
.table-panel__height {
  position: relative;
  height: 7px;
  margin-top: -1px;
  cursor: ns-resize;
  touch-action: none;
  color: var(--fg);
  background: var(--border);
}
.table-panel__height::after {
  content: "";
  position: absolute;
  inset: 0;
  width: 15px;
  margin-inline: auto;
  background: radial-gradient(circle, currentColor 1px, transparent 1.5px) center / 5px 3px repeat-x;
  pointer-events: none;
}
.table-panel__height:hover { background: color-mix(in srgb, #1687ff 27%, var(--bg)); }
.table-panel__height[data-resizing="true"] { background: #1687ff; color: white; }
.table-panel__actions { display: flex; gap: 0.3rem; align-items: center; flex-wrap: wrap; }
.table-panel__note--bad { color: var(--fail); font-size: 0.72rem; margin: 0; }
.table-panel__readonly { margin: 0; font-size: 0.74rem; }
/* Standalone output grids can retain the secondary lane. Its spacer
   absorbs any remaining width without changing column widths. */
.rendered-table { position: relative; }
.table-panel__spacer-col { width: auto; }
.table-panel__grid .table-panel__spacer { border: 0; background: none; }
.table-panel__lane-col { width: 3.2rem; }
.table-panel__gutter--lane { position: static; }
.cm-rendered .table-panel { margin: 0; }

/* Embedded blocks can put controls over their neighboring lines. A host
   with a clipped viewport keeps the same controls inside its own edges. */
.table-panel__grid-anchor { display: flex; flex-direction: column; gap: inherit; }
[data-block-controls] { position: relative; }
/* Fixed WebView and popover bounds give the overlays two usable edges.
   Keeping this space stable also keeps the last grid row reachable. */
[data-block-controls="bounded"] { padding-block: 1.65rem; }
[data-block-controls] > [data-block-control-edge] {
  position: absolute;
  inset-inline: 0;
  z-index: 5;
  visibility: hidden;
  background: var(--bg-raised);
}
.rendered-table:focus > .table-panel > [data-block-controls] > [data-block-control-edge],
.table-panel:focus-within > [data-block-controls]:not([data-block-controls="document"]) > [data-block-control-edge],
[data-table-focused] [data-block-controls="document"] > [data-block-control-edge] { visibility: visible; }
[data-block-controls="adjacent"] > [data-block-control-edge="before"] { inset-block-end: 100%; }
[data-block-controls="adjacent"] > [data-block-control-edge="after"] { inset-block-start: 100%; }
/* The native host supplies numbered line positions relative to the
   grid. These strips cover only those lines and consume no grid height. */
.native-table-document-controls .table-panel__scroll { background: var(--bg); }
[data-block-controls="document"] > [data-block-control-edge="before"] {
  inset-block-start: var(--native-table-before-offset);
  block-size: var(--native-table-before-height);
  box-sizing: border-box;
}
[data-block-controls="document"] > [data-block-control-edge="after"] {
  inset-block-start: var(--native-table-after-offset);
  block-size: var(--native-table-after-height);
  box-sizing: border-box;
}
[data-block-controls="document"] > [data-block-control-edge="before"] :is(button, input, select) {
  padding-block: 0;
  min-block-size: 0;
  block-size: 100%;
  box-sizing: border-box;
}
.native-table-document-controls[data-no-before] [data-block-controls="document"] > [data-block-control-edge="before"],
.native-table-document-controls[data-no-after] [data-block-controls="document"] > [data-block-control-edge="after"] {
  display: none;
}
[data-block-controls="bounded"] > [data-block-control-edge="before"] { inset-block-start: 0; }
[data-block-controls="bounded"] > [data-block-control-edge="after"] { inset-block-end: 0; }
[data-block-controls="overlay"] > [data-block-control-edge="before"] {
  inset-block-start: 0;
  max-block-size: var(--table-head-height);
  box-sizing: border-box;
}
[data-block-controls="overlay"] > [data-block-control-edge="after"] { inset-block-end: 0; }
/* Let the last row scroll past the lower overlay. This overflow contributes
   to scroll range only. It leaves the grid and surrounding document in place. */
[data-block-controls="overlay"] .table-panel__scroll { scroll-padding-block-end: 1.65rem; }
[data-block-controls="overlay"] .table-panel__grid { position: relative; }
.table-panel:focus-within > [data-block-controls="overlay"] .table-panel__grid::after {
  content: "";
  position: absolute;
  inset-block-start: 100%;
  inset-inline-start: 0;
  block-size: 1.65rem;
  inline-size: 1px;
  pointer-events: none;
}
.table-panel__actions[data-block-control-edge] {
  flex-wrap: nowrap;
  overflow-x: auto;
  overflow-y: hidden;
  /* Horizontal overflow must leave the whole numbered line usable. */
  scrollbar-width: none;
  block-size: var(--native-table-after-height, 1.65rem);
  box-sizing: border-box;
  gap: 0.125rem;
  padding-inline: 0.25rem;
  border: 1px solid var(--border);
  border-radius: 4px;
}
.table-panel__actions[data-block-control-edge]::-webkit-scrollbar { display: none; }
.table-panel__actions[data-block-control-edge] > * { flex: none; white-space: nowrap; }
.table-panel__actions[data-block-control-edge] .table-number-format {
  block-size: 100%;
  gap: 0.2rem;
  font-size: 0.7rem;
}
.table-panel__actions[data-block-control-edge] :is(button, select) {
  box-sizing: border-box;
  block-size: 1.35rem;
  min-block-size: 0;
  max-block-size: 100%;
  padding: 0 0.32rem;
  border: 1px solid transparent;
  border-radius: 3px;
  background: transparent;
  font-family: inherit;
  font-size: 0.72rem;
  line-height: 1;
}
.table-panel__actions[data-block-control-edge] select {
  /* WebKit's native select skin has a minimum height above a source line.
     Keep the native picker and size its closed face with the other controls. */
  appearance: none;
  padding-inline-end: 1rem;
  border-color: var(--border);
  background:
    linear-gradient(45deg, transparent 50%, var(--fg-muted) 50%) right 0.55rem center / 0.25rem 0.25rem no-repeat,
    linear-gradient(135deg, var(--fg-muted) 50%, transparent 50%) right 0.3rem center / 0.25rem 0.25rem no-repeat,
    var(--bg);
  color: var(--fg);
}
.table-panel__actions[data-block-control-edge] :is(button, select):hover:not(:disabled),
.table-panel__actions[data-block-control-edge] [aria-pressed="true"],
.table-panel__actions[data-block-control-edge] [aria-expanded="true"] {
  border-color: var(--border);
  background-color: var(--bg-sunken);
}
.table-panel__actions[data-block-control-edge] :is(button, select):focus-visible {
  outline: 1px solid var(--accent);
  outline-offset: -1px;
}

/* The table has one contiguous number band. Row selection changes the ink
   inside the band; cell boundaries do not divide it into boxes. */
.table-panel[data-embedded-table] .table-panel__gutter-col { width: var(--table-row-gutter-width, 2.6rem); }
.table-panel[data-embedded-table] .table-panel__grid :is(.table-panel__gutter, .table-panel__corner) {
  background: color-mix(in srgb, var(--accent) 12%, var(--bg));
  border-inline: 1px solid var(--border);
  border-block-end: 0;
  font-family: ui-monospace, Menlo, monospace;
  text-align: right;
  padding-inline: 0 1px;
}
.table-panel[data-embedded-table] .table-panel__grid .table-panel__gutter--active {
  color: var(--accent);
  font-weight: 700;
}
.table-panel[data-embedded-table] .table-panel__grid tbody tr:last-child .table-panel__gutter {
  border-block-end: 1px solid var(--border);
}

/* Apple mounts the row labels in its native source gutter. Keep the DOM
   headers available to their native selection bridge while removing width. */
.native-table-external-rows { --table-row-gutter-width: 0px; }
.native-table-external-rows :is(.table-panel__gutter-col, .table-panel__gutter, .table-panel__corner) { display: none; }

.table-panel[data-embedded-table="adjacent"] .table-panel__scroll {
  margin-inline-start: calc(-1 * var(--table-gutter-offset, 0px));
}


/* A ```csv fence: the grid, and the step from "a table I pasted into my
   notes" to "the dataset this document owns". */
.fence-table { display: flex; flex-direction: column; gap: 0.5rem; }
.fence-table__promote {
  border-top: 1px solid var(--border);
  padding-top: 0.45rem;
}
.fence-table__why { margin: 0 0 0.35rem; font-size: 0.72rem; max-width: 40ch; }
.fence-table__row { display: flex; gap: 0.35rem; }
.fence-table__path {
  flex: 1;
  min-width: 0;
  padding: 0.15rem 0.35rem;
  font-size: 0.74rem;
  background: var(--bg);
  color: var(--fg);
  border: 1px solid var(--border);
  border-radius: 4px;
}

/* A computed cell shows its value; its formula is one hover (or one click)
   away. That is what every spreadsheet does, and the only arrangement in
   which a table of formulas is readable at all. */
.table-panel__cell--computed { color: var(--accent-2); }
.table-panel__cell--bad {
  color: var(--fail);
  text-decoration: underline wavy var(--fail);
  text-underline-offset: 2px;
}
.table-panel__lang {
  font-size: 0.68rem;
  padding: 0 0.3rem;
  border: 1px solid var(--border);
  border-radius: 3px;
}
.table-panel__note { margin: 0; font-size: 0.7rem; }

/* "3 × 2", typed. The number that reports the size is the number you edit to
   change it — pressing "+ Row" eleven times is how somebody ends up writing
   the CSV by hand instead. */
.table-panel__size {
  margin-left: auto;
  font-size: 0.7rem;
  background: none;
  border: 1px solid transparent;
  border-radius: 3px;
  padding: 0 0.3rem;
  color: inherit;
  font-family: inherit;
  cursor: pointer;
}
.table-panel__size:hover,
.table-panel__size[aria-expanded="true"] {
  border-color: var(--border);
  background: var(--bg-sunken);
}
.table-size {
  display: flex;
  flex-direction: column;
  gap: 0.3rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 0.4rem 0.5rem;
  background: var(--bg-sunken);
}
.table-size__form { display: flex; align-items: end; gap: 0.4rem; flex-wrap: wrap; }
.table-size__field {
  display: flex;
  flex-direction: column;
  gap: 0.1rem;
  font-size: 0.68rem;
  color: var(--muted, inherit);
}
.table-size__number {
  width: 5rem;
  padding: 0.12rem 0.3rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: var(--bg);
  color: var(--fg);
  font: inherit;
  font-size: 0.78rem;
}
.table-size__by { padding-bottom: 0.2rem; opacity: 0.6; }
.table-size__note { margin: 0; font-size: 0.7rem; max-width: 46ch; }
/* Shrinking is destructive and says so while the number is still being typed,
   rather than as a confirm step that trains people to click through. */
.table-size__note--warn { color: var(--warn); }
.table-size__note--bad { color: var(--fail); }

/* Stepping through the formulas.
   What is being debugged is the ORDER — which cell went when and what it read
   when its turn came. That is the host's contribution to a formula and the
   part a person cannot see by looking at the grid; stepping INSIDE an
   expression belongs to the language's own debugger. */
.formula-debug {
  display: flex;
  flex-direction: column;
  gap: 0.35rem;
  border: 1px solid var(--border);
  border-left: 3px solid var(--warn);
  border-radius: 4px;
  padding: 0.4rem 0.5rem;
  background: var(--bg-sunken);
  font-size: 0.75rem;
}
.formula-debug__bar { display: flex; gap: 0.3rem; align-items: center; flex-wrap: wrap; }
.formula-debug__where { font-size: 0.7rem; }
/* The Close button sits at the far end rather than beside the transport, so
   "stop" is never one pixel from "step". */
.formula-debug__bar > :last-child { margin-left: auto; }
.formula-debug__body { display: flex; flex-direction: column; gap: 0.3rem; }
.formula-debug__expression { margin: 0; font-size: 0.76rem; }
.formula-debug__cell {
  padding: 0 0.3rem;
  margin-right: 0.3rem;
  border-radius: 3px;
  background: color-mix(in srgb, var(--warn) 25%, transparent);
}
.formula-debug__eq { opacity: 0.6; margin-right: 0.3rem; }
.formula-debug__reads { border-collapse: collapse; font-size: 0.72rem; }
.formula-debug__reads th,
.formula-debug__reads td {
  border: 1px solid var(--border);
  padding: 0.08rem 0.4rem;
  text-align: left;
  font-weight: 400;
}
.formula-debug__reads thead th { color: var(--muted, inherit); font-size: 0.66rem; }
.formula-debug__reads tbody th { background: color-mix(in srgb, var(--accent-2) 16%, transparent); }
/* A blank cell is not the empty string — `sum` skips one and not the other —
   so it is named rather than drawn as nothing at all. */
.formula-debug__empty { opacity: 0.6; font-style: italic; }
.formula-debug__reads-none { margin: 0; font-size: 0.72rem; }
.formula-debug__result { margin: 0; font-size: 0.76rem; color: var(--accent-2); }
.formula-debug__result--bad { color: var(--fail); }
.formula-debug__note { margin: 0; font-size: 0.7rem; }

/* autocompletion -----------------------------------------------------------
   Two sources in one list, and the mark is the point. A language server's
   answer is authoritative — it is in scope and it has a type. The project
   index's is a guess drawn from what this codebase happens to say a lot.
   Both are worth showing; a list that mixed them silently would make the
   guesses look like facts. */
.cm-completion-origin {
  display: inline-block;
  width: 1.1em;
  text-align: center;
  font-size: 0.8em;
  opacity: 0.85;
  flex: none;
}
/* In scope: the accent, because it is the answer to defer to. */
.cm-completion-origin--lsp { color: var(--accent); }
/* From this project: quieter, and a different glyph. Colour alone would fail
   for a reader who cannot tell these two apart. */
.cm-completion-origin--project { color: var(--fg-muted); }

.cm-tooltip-autocomplete ul li {
  display: flex;
  align-items: baseline;
  gap: 0.35rem;
  padding: 0.1rem 0.4rem;
}
.cm-tooltip-autocomplete .cm-completionLabel { flex: 0 1 auto; }
.cm-tooltip-autocomplete :is(.hick-completion-method,.hick-completion-function,.hick-completion-constructor) .cm-completionLabel { color: var(--editor-function,var(--tok-function)); }
.cm-tooltip-autocomplete :is(.hick-completion-property,.hick-completion-field,.hick-completion-variable) .cm-completionLabel { color: var(--editor-property,var(--tok-property)); }
.cm-tooltip-autocomplete :is(.hick-completion-class,.hick-completion-interface,.hick-completion-type,.hick-completion-enum) .cm-completionLabel { color: var(--editor-type,var(--tok-type)); }
.cm-tooltip-autocomplete .cm-completionIcon-field::after { content: "▪"; }
.cm-tooltip-autocomplete .cm-completionIcon-constructor::after { content: "+"; }
.cm-tooltip-autocomplete .cm-completionIcon-module::after { content: "▦"; }
.cm-tooltip-autocomplete li[aria-selected="true"] .cm-completionLabel { color: inherit; }
.cm-tooltip-autocomplete ul { overflow-x: auto; }
.cm-tooltip-autocomplete .cm-completionDetail {
  flex: 1 0 auto;
  min-width: 0;
  white-space: nowrap;
  font-style: normal;
  font-size: 0.9em;
  opacity: 0.6;
}
/* The section headers ("In scope", "This project") are how the two groups
   read as two groups at a glance. */
.cm-tooltip-autocomplete .cm-completionSection {
  font-size: 0.66rem;
  text-transform: uppercase;
  letter-spacing: 0.07em;
  color: var(--fg-muted);
  padding: 0.2rem 0.4rem 0.05rem;
  border-top: 1px solid var(--border);
}
.cm-completion-info { font-size: 0.74rem; max-width: 26rem; }

/* the commit graph ---------------------------------------------------------
   The lanes are real, computed by lib/gitGraph.ts, because "what came from
   where" is the question a graph answers and a decorative bullet per line
   does not answer it. Row height and lane width are shared between the SVG
   and the list — that sharing is the only way the nodes line up with the text
   beside them. */
.git-pane {
  flex: 1;
  min-height: 0;
  overflow: auto;
  padding: 0.3rem 0 1rem;
}
.git-pane--none { padding: 1.2rem; max-width: 42rem; }
.git-pane--none p { margin: 0 0 0.5rem; font-size: 0.84rem; }
.git-pane__loading,
.git-pane__error { padding: 1rem; font-size: 0.84rem; }
.git-pane__more { margin: 0.5rem 1rem; }

.git-log { list-style: none; margin: 0; padding: 0; }
.git-commit__line { display: flex; align-items: stretch; }
.git-commit__graph { flex: none; display: block; }

.git-edge {
  fill: none;
  stroke-width: 1.6;
  stroke: var(--ribbon-0);
}
.git-edge--c1 { stroke: var(--ribbon-1); }
.git-edge--c2 { stroke: var(--ribbon-2); }
.git-edge--c3 { stroke: var(--ribbon-3); }
.git-edge--c4 { stroke: var(--ribbon-4); }
.git-edge--c5 { stroke: var(--ribbon-5); }

.git-node {
  fill: var(--bg);
  stroke: var(--ribbon-0);
  stroke-width: 2.2;
}
.git-node--c1 { stroke: var(--ribbon-1); }
.git-node--c2 { stroke: var(--ribbon-2); }
.git-node--c3 { stroke: var(--ribbon-3); }
.git-node--c4 { stroke: var(--ribbon-4); }
.git-node--c5 { stroke: var(--ribbon-5); }
/* A merge is filled: two parents is a different kind of event, and it should
   be visible without counting the lines going into it. */
.git-node--merge { fill: currentColor; stroke-width: 1.6; }

.git-commit__summary {
  flex: 1;
  min-width: 0;
  display: flex;
  align-items: center;
  gap: 0.6rem;
  padding: 0 0.7rem;
  border: 0;
  background: none;
  color: var(--fg);
  font: inherit;
  font-size: 0.82rem;
  text-align: left;
  cursor: pointer;
}
.git-commit__summary:hover { background: var(--bg-raised); }
.git-commit__subject {
  flex: 1;
  min-width: 0;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.git-commit__meta {
  flex: none;
  display: flex;
  align-items: center;
  gap: 0.55rem;
  font-size: 0.72rem;
  color: var(--fg-muted);
}
.git-ref {
  padding: 0 0.3rem;
  border: 1px solid var(--accent);
  border-radius: 3px;
  color: var(--accent);
  font-size: 0.66rem;
}
.git-commit__sha { opacity: 0.75; }

.git-churn { display: inline-flex; gap: 0.3rem; font-size: 0.7rem; }
.git-churn__files { opacity: 0.6; }
.git-churn__added { color: var(--ok); }
.git-churn__removed { color: var(--fail); }
.git-churn--binary { color: var(--fg-muted); font-style: italic; }

.git-commit__detail {
  margin-left: var(--git-graph, 2rem);
  padding: 0.2rem 0.7rem 0.6rem;
  border-left: 1px solid var(--border);
}
.git-commit__body {
  margin: 0 0 0.5rem;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.74rem;
  white-space: pre-wrap;
  color: var(--fg-muted);
}
.git-commit__nofiles { margin: 0; font-size: 0.76rem; }
.git-files { list-style: none; margin: 0; padding: 0; }
.git-file {
  display: flex;
  align-items: baseline;
  gap: 0.45rem;
  width: 100%;
  text-align: left;
  border: 0;
  background: none;
  color: var(--fg-muted);
  font: inherit;
  font-size: 0.74rem;
  padding: 0.08rem 0.2rem;
  cursor: pointer;
}
.git-file:hover { background: var(--bg-sunken); color: var(--fg); }
.git-file__status {
  flex: none;
  width: 1em;
  text-align: center;
  font-weight: 700;
  font-size: 0.68rem;
}
.git-file__status--A { color: var(--ok); }
.git-file__status--D { color: var(--fail); }
.git-file__status--M { color: var(--accent-2); }
.git-file__status--R { color: var(--warn); }
.git-file__path { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; }
.git-file__from { opacity: 0.6; }

/* The branch, leftmost in the status bar, the way every editor puts it. */
.status-bar__dirty {
  margin-left: 0.15rem;
  padding: 0 0.25rem;
  border-radius: 3px;
  background: var(--warn);
  color: var(--bg);
  font-size: 0.62rem;
}

/* ---- provenance families ------------------------------------------------
   Lineage keeps the palette. Context is dotted and amber; declared is dashed
   and grey. Different hue AND different stroke, so colour-blind readers and
   monochrome prints still tell them apart. */
.ribbon-brace.ribbon-family-context,
.ribbon-brace-link.ribbon-family-context { stroke: var(--ribbon-context); stroke-dasharray: 1.5 3.5; stroke-linecap: round; }
.ribbon.ribbon-family-context { fill: var(--ribbon-context); opacity: 0.35; }
.ribbon-group--context .ribbon-connector { fill: var(--ribbon-context); }
.ribbon-brace.ribbon-family-declared,
.ribbon-brace-link.ribbon-family-declared { stroke: var(--ribbon-declared); stroke-dasharray: 6 4; }
.ribbon.ribbon-family-declared { fill: var(--ribbon-declared); opacity: 0.3; }
.ribbon-group--declared .ribbon-connector { fill: var(--ribbon-declared); }

.provenance-toggles { display: inline-flex; gap: 2px; margin-right: 6px; }
.provenance-toggle { opacity: 0.55; }
.provenance-toggle--on { opacity: 1; }
.provenance-toggle__swatch {
  display: inline-block; width: 14px; height: 0; margin-right: 5px; vertical-align: middle;
  border-top: 2px solid var(--ribbon-0);
}
.provenance-toggle--context .provenance-toggle__swatch { border-top-color: var(--ribbon-context); border-top-style: dotted; }
.provenance-toggle--declared .provenance-toggle__swatch { border-top-color: var(--ribbon-declared); border-top-style: dashed; }

/* ---- the conversation, drawn: dock and session file alike --------------- */
.chat-reasoning { margin: 0.15rem 0 0.35rem; font-size: 0.9em; }
.chat-reasoning > summary { cursor: pointer; color: var(--muted); font-style: italic; }
.chat-reasoning__text { white-space: pre-wrap; opacity: 0.75; margin: 0.25rem 0 0; max-height: 18em; overflow: auto; }
.chat-work-toggle { font-size: 0.85em; }
.chat-work { display: flex; flex-direction: column; gap: 0.25rem; margin: 0.25rem 0 0.5rem; padding-left: 0.5rem; border-left: 2px solid var(--ribbon-context); min-width: 0; }
.chat-step { margin: 0; font-size: 0.9em; }
.chat-step > summary { cursor: pointer; }
.chat-step pre { white-space: pre-wrap; margin: 0.2rem 0 0; max-height: 16em; overflow: auto; }
.chat-step--failed > summary { color: var(--danger); }
.chat-step--read, .chat-step--wrote { font-size: 0.85em; }
.chat-step__arg { opacity: 0.8; }
.chat-answer { margin: 0; white-space: pre-wrap; }
.chat-open-session { font-size: 0.85em; }
.chat-log--session { max-height: none; }

.chat-tree { list-style: none; margin: 0; padding: 0.25rem 0; }
.chat-tree__row { display: flex; align-items: center; gap: 0.5rem; min-height: 30px; }
.chat-tree__row--on .chat-tree__prompt { font-weight: 600; }
.chat-tree__row--tip .chat-tree__turn { outline: 1px solid var(--ribbon-0); border-radius: 4px; }
.chat-tree__graph { flex: 0 0 var(--chat-graph, 28px); }
.chat-tree__turn { flex: 1; display: flex; justify-content: space-between; gap: 0.75rem; background: none; border: 0; color: inherit; text-align: left; padding: 0.2rem 0.4rem; cursor: pointer; font: inherit; }
.chat-tree__turn:hover { background: var(--hover, rgba(127,127,127,0.12)); border-radius: 4px; }
.chat-tree__node--tip { stroke: var(--fg); stroke-width: 1.5; }
.chat-tree-toggle--on { text-decoration: underline; }

/* The build that had to happen before there was a program to launch.
   `docs/specs/freeform/launching-what-a-document-builds.md`: the spinner is
   the wrong answer — a build that fails says why in its own output, and a
   `Building…` label replaces all of that with the one fact the person
   already knew. So it is a terminal, and it is read-only. */
.debug-build {
  border: 1px solid var(--border);
  border-top: none;
  border-radius: 0 0 8px 8px;
  overflow: hidden;
}
.debug-build__title {
  padding: 0.35rem 0.9rem;
  font-size: 0.72rem;
  color: var(--fg-muted);
  background: var(--bg-raised);
  border-bottom: 1px solid var(--border);
}

/* A terminal that is writing into a document says so, for as long as it is.
   `a-terminal-that-writes-the-document.md`: the difference between "this
   disappears" and "this is being committed" is the most important thing on
   the screen, so this is a strip rather than a toast. */
.anchor-bar {
  display: flex;
  align-items: center;
  gap: 0.6rem;
  padding: 0.3rem 0.7rem;
  font-size: 0.75rem;
  background: color-mix(in srgb, var(--accent) 14%, var(--bg-raised));
  border-bottom: 1px solid var(--border);
  flex-wrap: wrap;
}
.anchor-bar-suspended {
  background: color-mix(in srgb, var(--warn) 18%, var(--bg-raised));
}
.anchor-bar code {
  font-family: var(--mono);
}
.anchor-bar-count {
  color: var(--fg-muted);
}
.anchor-bar-why {
  display: flex;
  flex-direction: column;
  min-width: 0;
}
.anchor-bar-why-tail {
  color: var(--fg-muted);
}
.anchor-bar-actions {
  margin-left: auto;
  display: flex;
  gap: 0.4rem;
}
.anchor-bar-actions button {
  font-size: 0.72rem;
  padding: 0.15rem 0.5rem;
}

/* The terminal tab: the anchor strip, then the emulator filling the rest.
   The emulator is absolutely positioned inside `.terminal-pane`, so the pane
   needs a box of its own to fill rather than growing to its content. */
.terminal-tab {
  display: flex;
  flex-direction: column;
  height: 100%;
  min-height: 0;
}
.terminal-tab .terminal-pane {
  flex: 1 1 auto;
  min-height: 0;
}
/* Something else is reading the keys. Not a suspension — nothing has to be
   resumed — so it reads as waiting rather than as stopped. */
.anchor-bar-foreign {
  background: color-mix(in srgb, var(--fg-muted) 12%, var(--bg-raised));
}

/* New Project — File → New Project.
   Shares the Insert panel's furniture on purpose: the list/form/preview shape
   is the same gesture, and a second visual language for it would be a second
   thing to learn. Only the frame differs, because a template's options are
   taller than an element's attributes. */
.new-project {
  display: flex;
  flex-direction: column;
  width: min(64rem, 100%);
  max-height: min(46rem, calc(100vh - 5rem));
  overflow: hidden;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  box-shadow: 0 12px 40px rgb(0 0 0 / 0.3);
}
.new-project__body {
  display: grid;
  grid-template-columns: minmax(15rem, 22rem) minmax(22rem, 1fr);
  grid-template-rows: minmax(0, 1fr);
  min-height: 0;
}
@media (max-width: 52rem) {
  .new-project__body {
    grid-template-columns: 1fr;
    grid-template-rows: minmax(0, 12rem) minmax(0, 1fr);
  }
}
.new-project__message {
  padding: 1.25rem;
}
.new-project__message h2 {
  margin: 0 0 0.5rem;
  font-size: 1rem;
}
.new-project__error {
  color: var(--fg-muted);
  font-size: 0.82rem;
  white-space: pre-wrap;
}
/* Which SDK is being offered, pinned under the list: the answer to "why is
   this template here and that one not" is the version, and it should not
   need looking for. */
/* Which scaffolder, above the template list, because it decides what that
   list means. Drawn only when this machine has more than one. */
.new-project__toolchains {
  display: flex;
  gap: 0.25rem;
  margin-bottom: 0.5rem;
}
.new-project__toolchain {
  flex: 1;
  padding: 0.25rem 0.4rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: transparent;
  color: var(--fg-muted);
  font-size: 0.78rem;
  cursor: pointer;
}
.new-project__toolchain:hover { color: var(--fg); }
.new-project__toolchain.on {
  border-color: var(--accent-2);
  background: color-mix(in srgb, var(--accent-2) 12%, transparent);
  color: var(--fg);
}
.new-project__sdk {
  margin: 0;
  padding: 0.4rem 0.75rem;
  border-top: 1px solid var(--border);
  color: var(--fg-muted);
  font-size: 0.72rem;
}
.new-project__run {
  padding: 0.6rem 0.9rem;
  border-top: 1px solid var(--border);
}
.new-project__check {
  display: flex;
  gap: 0.45rem;
  align-items: flex-start;
  font-size: 0.82rem;
  line-height: 1.35;
}
.new-project__check input {
  margin-top: 0.15rem;
}
/* The location, and the ellipsis that opens the platform's own chooser. */
.new-project__path {
  display: flex;
  gap: 0.4rem;
  align-items: stretch;
}
.new-project__path .insert-menu__input {
  flex: 1;
  min-width: 0;
}
.new-project__browse {
  flex: none;
  padding: 0 0.7rem;
  line-height: 1;
}

/* A checkbox whose label carries its own explanation under it. The hint is a
   span rather than a <p> because it sits inside the <label>: clicking any of
   it should still toggle the box. */
.new-project__check span {
  display: block;
}
.new-project__check .insert-menu__hint {
  margin: 0.15rem 0 0;
}
/* "in a new window", under the checkbox that decides whether it applies. */
.new-project__check--nested {
  margin-left: 1.3rem;
}
.new-project__check--nested input:disabled + span {
  opacity: 0.55;
}
/* Where the Location and the folder name land, together. The two fields are
   separate because they are edited separately; the answer they add up to is
   one string, and a person should read it rather than assemble it. */
.new-project__resolved {
  overflow-wrap: anywhere;
  color: var(--fg);
  opacity: 0.75;
}
/* "That location is not in a repository", said while there is still time to
   do something about it — and with the something next to it. */
.new-project__no-repo {
  display: flex;
  flex-direction: column;
  gap: 0.4rem;
  align-items: flex-start;
  margin: 0.5rem 0;
  padding: 0.5rem 0.6rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  font-size: 0.8rem;
  line-height: 1.4;
}
.new-project__no-repo p {
  margin: 0;
}

/* --- the git pane's working tree ----------------------------------------- */
.git-work {
  border-bottom: 1px solid var(--border);
  padding: 0.6rem 0.9rem 0.8rem;
  font-size: 0.82rem;
}
.git-work__head {
  display: flex;
  align-items: center;
  gap: 0.6rem;
  flex-wrap: wrap;
  margin-bottom: 0.5rem;
}
.git-branch {
  display: inline-flex;
  align-items: center;
  gap: 0.35rem;
  padding: 0.2rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg-raised);
  color: var(--fg);
  font: inherit;
  cursor: pointer;
}
.git-branch:hover { background: var(--bg-sunken); }
.git-branch__icon { opacity: 0.7; }
.git-work__upstream { display: inline-flex; gap: 0.4rem; align-items: center; font-size: 0.76rem; }
.git-count { font-variant-numeric: tabular-nums; color: var(--fg); }
.git-work__actions { margin-left: auto; display: inline-flex; gap: 0.35rem; }
.git-branches {
  margin: 0 0 0.6rem;
  padding: 0.5rem 0.6rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg-raised);
}
.git-branches__list { list-style: none; margin: 0 0 0.4rem; padding: 0; max-height: 12rem; overflow: auto; }
.git-branches__item {
  display: block;
  width: 100%;
  text-align: left;
  padding: 0.2rem 0.4rem;
  border: none;
  border-radius: 4px;
  background: transparent;
  color: var(--fg);
  font: inherit;
  cursor: pointer;
}
.git-branches__item:hover:not(:disabled) { background: var(--bg-sunken); }
.git-branches__item.is-current { font-weight: 600; cursor: default; }
.git-branches__new { display: flex; gap: 0.4rem; }
.git-branches__input {
  flex: 1;
  min-width: 0;
  padding: 0.2rem 0.4rem;
  border: 1px solid var(--border);
  border-radius: 4px;
  background: var(--bg);
  color: var(--fg);
  font-size: 0.8rem;
}
.git-notice {
  margin: 0 0 0.5rem;
  padding: 0.35rem 0.5rem;
  border-radius: 4px;
  font-size: 0.78rem;
  white-space: pre-wrap;
}
.git-notice--ok { background: color-mix(in srgb, var(--ok) 14%, transparent); }
.git-notice--fail { background: color-mix(in srgb, var(--fail) 14%, transparent); }
.git-work__lists { display: grid; grid-template-columns: 1fr 1fr; gap: 0.8rem; }
@media (max-width: 720px) { .git-work__lists { grid-template-columns: 1fr; } }
.git-side__head {
  display: flex;
  justify-content: space-between;
  align-items: baseline;
  margin-bottom: 0.25rem;
}
.git-side__title { font-weight: 600; font-size: 0.78rem; text-transform: uppercase; letter-spacing: 0.04em; }
.git-side__empty { margin: 0.2rem 0 0.4rem; font-size: 0.76rem; }
.git-side__row { display: flex; align-items: center; gap: 0.3rem; border-radius: 4px; }
.git-side__row.is-selected { background: var(--bg-sunken); }
.git-side__row .git-file { flex: 1; min-width: 0; }
.git-side__verbs { display: inline-flex; gap: 0.5rem; padding-right: 0.4rem; font-size: 0.74rem; white-space: nowrap; }
.git-side__discard.is-armed { color: var(--fail); font-weight: 600; }
.git-commit-form { margin-top: 0.7rem; display: flex; flex-direction: column; gap: 0.4rem; }
.git-commit-form__message {
  width: 100%;
  box-sizing: border-box;
  padding: 0.4rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg);
  color: var(--fg);
  font: inherit;
  font-size: 0.82rem;
  resize: vertical;
}
.git-commit-form__row { display: flex; align-items: center; justify-content: space-between; gap: 0.6rem; }
.git-commit-form__amend { font-size: 0.76rem; color: var(--fg-muted); }

/* --- a diff, as git prints it -------------------------------------------- */
.diff-view { margin-top: 0.8rem; border: 1px solid var(--border); border-radius: 6px; overflow: hidden; }
.diff-view__head {
  display: flex;
  justify-content: space-between;
  padding: 0.3rem 0.6rem;
  background: var(--bg-raised);
  border-bottom: 1px solid var(--border);
  font-size: 0.76rem;
}
.diff-view__binary { margin: 0; padding: 0.5rem 0.6rem; font-size: 0.78rem; }
.diff-view__body {
  margin: 0;
  padding: 0.4rem 0;
  max-height: 60vh;
  overflow: auto;
  font-family: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  font-size: 0.76rem;
  line-height: 1.45;
}
.diff-line { display: block; padding: 0 0.6rem; white-space: pre; }
.diff-line--meta { color: var(--fg-muted); }
.diff-line--hunk { color: var(--accent-2); background: color-mix(in srgb, var(--accent-2) 8%, transparent); }
.diff-line--add { color: var(--ok); background: color-mix(in srgb, var(--ok) 10%, transparent); }
.diff-line--del { color: var(--fail); background: color-mix(in srgb, var(--fail) 10%, transparent); }

/* --- a held generated file --------------------------------------------- */
.folder-tree__diverged {
  margin-left: 0.4rem;
  padding: 0 0.3rem;
  border-radius: 3px;
  font-size: 0.65rem;
  font-family: system-ui, sans-serif;
  background: color-mix(in srgb, var(--warn) 22%, transparent);
  color: var(--warn);
}
.banner-warn { background: color-mix(in srgb, var(--warn) 14%, transparent); }
.diverged { display: flex; flex-wrap: wrap; align-items: center; gap: 0.5rem; margin: 0 0 0.4rem; font-size: 0.8rem; }
.diverged__text { flex: 1 1 24rem; }
.diverged__ways { display: inline-flex; gap: 0.4rem; align-items: center; }

/* The history lens: the repository read as a story, oldest first, with the
   cards a document uses. A lens — no save path — so the banner says so.
   docs/specs/freeform/lenses.md */
.story {
  flex: 1;
  min-height: 0;
  overflow: auto;
  padding: 0.6rem 1rem 2rem;
  max-width: 64rem;
}
.story--none { padding: 1.2rem; }
.story__banner { margin: 0 0 0.8rem; font-size: 0.8rem; }
.story__fold { margin: 0 0 0.8rem; }
.story__floor {
  margin: 0.4rem 0 0.8rem;
  padding: 0.3rem 0.6rem;
  border-top: 1px dashed var(--border);
  border-bottom: 1px dashed var(--border);
  font-size: 0.78rem;
  color: var(--fg-muted);
}
.story-card {
  border: 1px solid var(--border);
  border-left: 2px solid var(--border);
  border-radius: 8px;
  background: var(--bg-raised);
  padding: 0.6rem 0.9rem 0.7rem;
  margin-bottom: 0.75rem;
  font-size: 0.85rem;
}
.story-card--recipe { border-left-color: var(--accent); }
.story-card--draft { border-style: dashed; }
.story-card--tail { border-left-color: var(--fg-muted); }
.story-card__head {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 0.8rem;
  flex-wrap: wrap;
}
.story-card__subject { margin: 0; font-size: 0.95rem; font-weight: 600; }
.story-card__meta {
  display: flex;
  align-items: center;
  gap: 0.55rem;
  font-size: 0.72rem;
  color: var(--fg-muted);
}
.story-card__body {
  margin: 0.45rem 0 0;
  white-space: pre-wrap;
  color: var(--fg);
}
.story-card__toggle { margin-top: 0.55rem; font-size: 0.76rem; }
.story-card__detail { margin-top: 0.5rem; }
.story-card__edited { margin: 0 0 0.5rem; font-size: 0.78rem; }
.story-cell {
  margin-top: 0.5rem;
  border: 1px solid var(--border);
  border-left: 2px solid var(--accent);
  border-radius: 0 6px 6px 0;
  background: var(--bg);
  padding: 0.4rem 0.7rem 0.5rem;
}
.story-cell__bar {
  display: flex;
  align-items: center;
  gap: 0.6rem;
  font-size: 0.72rem;
  color: var(--fg-muted);
}
.story-cell__verb { text-transform: uppercase; letter-spacing: 0.04em; font-weight: 600; }
.story-cell__command { margin: 0.35rem 0 0; white-space: pre-wrap; font-size: 0.8rem; }
.story-chip {
  padding: 0 0.35rem;
  border: 1px dashed var(--border);
  border-radius: 3px;
  font-size: 0.7rem;
}
.git-pane__story { margin: 0.2rem 0.7rem 0.4rem; }
.story-chip--matches { border-style: solid; border-color: var(--accent); color: var(--fg); }
.story-chip--edited { border-style: solid; border-color: var(--danger); color: var(--danger); }
.story-chip--same { border-style: solid; border-color: var(--accent); }
.story-chip--differs { border-style: solid; border-color: var(--fg); color: var(--fg); }
.story__notice {
  margin: 0 0 0.8rem;
  padding: 0.4rem 0.7rem;
  border: 1px solid var(--border);
  border-left: 3px solid var(--accent);
  border-radius: 6px;
  background: var(--bg-raised);
  font-size: 0.82rem;
  white-space: pre-wrap;
}
.story-card__foot { display: flex; align-items: center; justify-content: space-between; gap: 0.6rem; margin-top: 0.55rem; }
.story-card__verbs { display: inline-flex; gap: 0.35rem; align-items: center; }
.story-cell__verbs { margin-top: 0.45rem; }
.story-card__textarea {
  width: 100%;
  box-sizing: border-box;
  margin-top: 0.45rem;
  padding: 0.4rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 6px;
  background: var(--bg);
  color: var(--fg);
  font-size: 0.82rem;
  resize: vertical;
}
.story-card__reword .story-card__verbs { margin-top: 0.4rem; }
.story-tail__form { display: flex; flex-direction: column; gap: 0.4rem; margin-top: 0.5rem; }
.story-tail__recipe { border-top: 1px dashed var(--border); padding-top: 0.5rem; }

/* Settings → Keyboard. A table of actions and the key each is on; a key is a
   button that records the next keystroke when pressed. */
.keymap-scope { margin: 0.75rem 0; }
.keymap-scope__title { font-size: 0.9rem; margin: 0.25rem 0; }
.keymap-scope__note { font-weight: 400; color: var(--fg-muted); }
.keymap-table { border-collapse: collapse; width: 100%; font-size: 0.85rem; }
.keymap-table td { padding: 0.2rem 0.4rem; border-top: 1px solid var(--border); }
.keymap-table__label { width: 45%; }
.keymap-table__actions button {
  font: inherit;
  font-size: 0.78rem;
  margin-right: 0.3rem;
  padding: 0.05rem 0.4rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: none;
  color: var(--fg-muted);
  cursor: pointer;
}
.keymap-key {
  font: inherit;
  font-family: var(--mono, monospace);
  font-size: 0.8rem;
  min-width: 8rem;
  padding: 0.1rem 0.5rem;
  border: 1px solid var(--border);
  border-radius: 3px;
  background: var(--bg-sunken);
  color: var(--fg);
  cursor: pointer;
  text-align: left;
}
.keymap-key--recording { border-color: var(--accent); color: var(--accent); }
.keymap-row--clash .keymap-key { border-color: var(--danger); }
.settings__warning { color: var(--danger); font-size: 0.85rem; }

/* The agent pane's history as a lens over the session document. The cards
   sit in place of their source; the numbers beside them are the file's. */
.session-lens { margin: 0 0 0.5rem; }
.session-lens .cm-editor { background: transparent; }
.session-lens .chat-msg { margin: 0.25rem 0; }
.chat-turn-strip {
  display: flex;
  flex-wrap: wrap;
  gap: 0.5rem 1rem;
  padding: 0.25rem 0.5rem;
  font-size: 0.8rem;
  border-top: 1px solid var(--border);
}
.chat-turn-strip__turn { display: inline-flex; gap: 0.4rem; align-items: baseline; }

/* The lens reads as a conversation: wrapped prose, the file's chrome folded
   to nothing, the record's bookkeeping drawn as nothing. */
.session-lens .cm-content { max-width: 60rem; }
/* The lens grows to its conversation and the pane's log scrolls, the way
   the cards always scrolled — never a second scrollbar inside the pane. The
   editor still virtualises against the log, so a long record stays cheap. */
.session-lens .editor-cm-host { display: block; flex: none; min-height: 0; }
.session-lens .cm-editor { height: auto; max-height: none; }
.session-lens .cm-scroller { overflow: visible; height: auto; scrollbar-gutter: auto; }
/* The record's bookkeeping is drawn as nothing — not as an empty card. */
.session-lens .cm-rendered-frame:has(> .cm-rendered-session-meta) { display: none; }
.session-lens__chrome, .session-meta { display: inline-block; height: 0; }
.session-lens .chat-agent--silent { display: none; }
.session-lens .chat-step, .session-lens .chat-reasoning { margin-left: 0.5rem; }
.session-lens details > pre { white-space: pre-wrap; word-break: break-word; max-height: 24em; overflow: auto; }
/* What an answer rests on: the three families, in words, under the bubble. */
.chat-sources { display: flex; flex-wrap: wrap; gap: 0.3rem; margin-top: 0.4rem; }
.chat-source {
  font: inherit;
  font-size: 0.78rem;
  padding: 0.05rem 0.45rem;
  border: 1px solid var(--border);
  border-radius: 999px;
  background: none;
  color: var(--fg);
  cursor: pointer;
}
.chat-source:hover { background: var(--bg-sunken); }
.chat-source__verb { color: var(--fg-muted); }
.chat-source--context { border-color: var(--ribbon-context, var(--border)); }
.chat-source--declared { border-style: dashed; }
.chat-source--lineage { border-color: var(--accent); }
.chat-source__lines { color: var(--fg-muted); }

/* In the lens the cards are the conversation, not cells: no frame around
   a bubble, no clipping (the tails hang outside the bubble), and the page
   colour behind them so a tail is cut with the right colour. Two voices,
   two colours, two tails: yours on the left in the accent, the agent's on
   the left in the second accent, the way a messages app tells who spoke —
   and nothing else in the conversation (reasoning, a tool call, a result)
   is a bubble at all. */
.session-lens .cm-rendered-frame:has(> .cm-rendered[class*="cm-rendered-session-"]) { padding: 0.15rem 0; }
.session-lens .cm-rendered[class*="cm-rendered-session-"] {
  border: 0;
  border-radius: 0;
  background: transparent;
  overflow: visible;
}
.session-lens .chat-msg { --chat-bg: var(--bg); }
.session-lens .chat-agent .chat-bubble {
  --bubble: color-mix(in srgb, var(--accent-2) 22%, var(--bg));
  border-bottom-left-radius: 4px;
}
.session-lens .chat-user .chat-bubble { border-bottom-left-radius: 4px; }
.session-lens .chat-agent .chat-answer { color: var(--fg); }
/* The agent's work above its bubble: folds, muted, no tail, no box. */
.session-lens .chat-agent .chat-work { align-self: stretch; padding: 0 0.55rem; color: var(--fg-muted); }

/* ACP controls use the same pane width and readable tool output as sessions. */
.acp-controls { padding: .5rem .75rem; border-bottom: 1px solid var(--border); overflow: auto; }
.acp-settings { display: flex; flex-wrap: wrap; align-items: center; gap: .5rem; }
.acp-settings label { display: flex; align-items: center; gap: .35rem; font-size: .85rem; }
.acp-settings select { max-width: 16rem; }
.acp-permission { padding: .75rem; margin-top: .5rem; border: 1px solid var(--border); border-radius: .35rem; }
.acp-tool { margin-top: .4rem; }
.acp-tool-details pre { white-space: pre-wrap; overflow-wrap: anywhere; max-height: 18rem; overflow: auto; }
.acp-commands { font-size: .85rem; margin-top: .35rem; }
.acp-diff { border-left: 2px solid var(--accent); padding-left: .6rem; }

.chat-model input, .chat-model select, .acp-settings select { min-width: 0; max-width: 100%; }

/* The current buffer keeps its coordinates while comparison evidence sits beside it. */
.representation-pane { display: flex; flex-direction: column; height: 100%; min-height: 0; }
.representation-pane > .document-editor { flex: 1; min-height: 16rem; }
.representation-comparison, .representation-file-tools { display: flex; gap: .6rem; align-items: center; flex-wrap: wrap; padding: .45rem .7rem; border-bottom: 1px solid var(--border); }
.representation-comparison label { display: flex; gap: .4rem; align-items: center; }
.representation-comparison input { width: 12rem; }
.representation-library { padding: 1rem; }
.representation-library textarea { display: block; width: min(38rem, 100%); margin: .5rem 0; }
.comparison-added { background: color-mix(in srgb, var(--diff-ins) 16%, transparent); box-shadow: inset 3px 0 var(--diff-ins); }
.comparison-removed { padding: .35rem .75rem; background: color-mix(in srgb, var(--diff-del) 14%, transparent); border-left: 3px solid var(--diff-del); color: var(--fg); font-family: var(--font-mono, monospace); }
.comparison-removed pre { white-space: pre-wrap; overflow-wrap: anywhere; margin: .5rem 0; }
.comparison-removed summary { cursor: pointer; font-size: .85rem; }
.bisect-pane { padding: .7rem; border-top: 1px solid var(--border); }
.bisect-pane form { display: flex; gap: .5rem; flex-wrap: wrap; }
.bisect-pane label { display: grid; gap: .25rem; }
.bisect-pane section { margin-top: .75rem; }
.bisect-evidence { white-space: pre-wrap; max-height: 12rem; overflow: auto; }
.bisect-graph { list-style: none; padding: 0; max-height: 24rem; overflow: auto; }
.bisect-graph li { display: flex; align-items: center; gap: .5rem; }
.bisect-graph li[aria-current="step"] { background: var(--select-bg); }
.bisect-graph strong { margin-left: auto; font-size: .8rem; }
.bisect-graph svg { flex-shrink: 0; }

/* Prose tables share the draggable reading measure. Dataset grids opt in. */
.table-panel--fit-prose {
  width: 100%;
  max-width: var(--prose-wrap, 46rem);
}
.table-panel--fit-prose .table-panel__grid { width: 100%; }
.table-panel--fit-prose .table-panel__spacer-col { width: 0; }
.table-panel--fit-prose .table-panel__cell {
  white-space: pre-wrap;
  height: auto;
  overflow-wrap: anywhere;
}
.table-panel__link {
  display: inline;
  padding: 0;
  border: 0;
  font: inherit;
  color: var(--accent);
  background: transparent;
  text-decoration: underline;
  cursor: pointer;
}
.table-panel__link:focus-visible {
  outline: 2px solid currentColor;
  outline-offset: 1px;
}

/* Every view identifies its write destination; action feedback stays local. */
.action-notice { display: flex; align-items: center; flex-wrap: wrap; gap: .5rem; }
.action-notice > span { flex: 1; }
.diverged__effects { flex-basis: 100%; margin: .25rem 0; }
.more-actions { position: relative; }
.more-actions > summary { cursor: pointer; list-style: none; padding: .25rem .65rem; }
.more-actions > summary::-webkit-details-marker { display: none; }
.more-actions__items { position: absolute; right: 0; top: 100%; z-index: 40; min-width: 15rem; display: flex; flex-direction: column; gap: .3rem; padding: .5rem; background: var(--bg-raised); border: 1px solid var(--border); border-radius: .35rem; box-shadow: var(--shadow); }
.change-preview > summary { cursor: pointer; padding: .5rem; }
.change-preview > .document-reading, .change-preview > section { max-height: 20rem; overflow: auto; }

.cm-card-rail__icon.is-stale { color: var(--stale); }

/* Secondary editor controls use the existing header and floating previews. */
.pane-header-actions .debug-strip { flex-wrap: nowrap; border: 0; padding: 0; background: transparent; max-width: 100%; }
.debug-strip__stack { max-width: 12rem; }
.debug-block, .plain-file-pane { position: relative; }
.debug-build { position: absolute; inset: 2rem 0.5rem auto; z-index: 30; max-height: 45%; overflow: auto; background: var(--bg-raised); box-shadow: var(--shadow); }
.cm-debug-start, .comparison-deletion { border: 0; padding: 0 3px; background: transparent; color: var(--accent); cursor: pointer; font: inherit; line-height: inherit; }
.comparison-deletion { color: var(--diff-del); }
.comparison-removed { max-width: min(40rem, 80vw); max-height: 24rem; overflow: auto; }
.comparison-removed > button { margin-left: .75rem; }
.debug-strip .more-actions__items { max-width: min(24rem, 80vw); white-space: normal; }
.debug-strip .more-actions__items .debug-strip__stack { width: 100%; max-width: none; }
.representation-versions { position: relative; font-size: .8rem; }
.representation-versions > summary { cursor: pointer; list-style: none; white-space: nowrap; }
.representation-versions[open] { z-index: 35; }
.representation-versions__menu { position: absolute; right: 0; top: 100%; width: min(27rem, 80vw); padding: .75rem; background: var(--bg-raised); border: 1px solid var(--border); box-shadow: var(--shadow); }
.representation-versions__menu .representation-comparison { padding: 0; border: 0; }
.representation-versions__menu p { white-space: normal; }
.pane-header-actions .debug-strip__status { max-width: 14rem; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }

/* Debugging is a right-gutter activity, level with the script or paused line. */
.with-right-rail > .editor-cm-host { order: 0; }
.with-right-rail > .cm-right-rail { order: 1; }
.with-right-rail > .cm-debug-rail { order: 2; }
.with-right-rail > .cm-card-rail { order: 3; }
.cm-debug-rail { position: relative; flex: 0 0 24px; width: 24px; min-height: 0; background: var(--bg-sunken); border-left: 1px solid var(--border); z-index: 8; }
.cm-debug-rail:empty { display: none; }
.generated-view--debug-rail .cm-debug-rail:empty { display: block; visibility: hidden; }
.cm-debug-rail__group { position: absolute; left: 0; width: 24px; }
.cm-debug-rail:has(.is-active) > .cm-debug-rail__group:not(.is-active) { display: none; }
.cm-debug-rail .debug-strip { display: flex; flex-direction: column; flex-wrap: nowrap; gap: 2px; padding: 0; border: 0; background: transparent; }
.cm-debug-rail .debug-icon, .cm-debug-rail .more-actions > summary { box-sizing: border-box; display: grid; place-items: center; width: 24px; height: 22px; padding: 0; font-size: 14px; }
.cm-debug-rail .debug-strip__dot { display: none; }
.cm-debug-rail .debug-strip__status { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%); white-space: nowrap; }
.cm-debug-rail .more-actions { position: static; }
.cm-debug-rail .more-actions__items { top: var(--debug-menu-top, 0px); right: calc(100% + 6px); max-height: var(--debug-available, 60vh); overflow: auto; }
.cm-debug-rail .debug-strip > .debug-strip__error, .cm-debug-rail .debug-strip__missing { position: absolute; top: var(--debug-menu-top, 0px); right: calc(100% + 6px); width: min(22rem, 65vw); max-height: var(--debug-available, 60vh); overflow: auto; padding: .6rem; white-space: normal; background: var(--bg-raised); border: 1px solid var(--border); box-shadow: var(--shadow); }

.cm-debug-rail .debug-strip__stop { order: -1; }
.comparison-deleted { background: color-mix(in srgb, var(--diff-del) 16%, transparent); box-shadow: inset 3px 0 var(--diff-del); }
.comparison-side { position: relative; }
.comparison-code { display: flex; position: relative; min-width: 0; min-height: 4rem; }
.comparison-code .editor-cm-host { display: flex; }
.captured-code-reading { display: flex; flex-direction: column; height: 100%; min-height: 0; }
.captured-code-reading > .comparison-side { flex: 1; min-height: 0; display: flex; flex-direction: column; }
.captured-code-reading .comparison-code { flex: 1; min-height: 0; }
.captured-code-reading .comparison-code .cm-editor { height: 100%; min-height: 0; }
.code-references { position: absolute; right: 1.5rem; top: 1.5rem; z-index: 30; display: flex; flex-direction: column; max-width: 75%; max-height: 60vh; overflow: auto; background: var(--bg-raised); border: 1px solid var(--border); box-shadow: var(--shadow); padding: .5rem; }

.launch-profile-backdrop { position: fixed; inset: 0; z-index: 2000; }
.launch-profile-picker { position: fixed; width: min(400px, calc(100vw - 16px)); max-height: min(70vh, 600px); overflow: auto; padding: .75rem; background: var(--bg-raised); color: var(--fg); border: 1px solid var(--border); box-shadow: var(--shadow); border-radius: .35rem; }
.launch-profile-picker header { display: flex; justify-content: space-between; align-items: center; }
.launch-profile-picker p { font-size: .8rem; overflow-wrap: anywhere; }
.launch-profile-option { display: flex; flex-direction: column; gap: .3rem; padding: .6rem 0; border-top: 1px solid var(--border); }
.launch-profile-option code { white-space: pre-wrap; overflow-wrap: anywhere; }
.launch-profile-option > span:last-child { display: flex; gap: .5rem; flex-wrap: wrap; }

/* Both external datasets and cell outputs use the same read-only grid. */
.dataset-panel, .notebook-outputs { padding: .75rem; min-width: 0; }
.notebook-table-scroll { max-height: 32rem; overflow: auto; margin: .5rem 0; }
.notebook-table table { border-collapse: collapse; width: 100%; font-variant-numeric: tabular-nums; }
.notebook-table th, .notebook-table td { border: 1px solid var(--border); padding: .3rem .6rem; text-align: left; white-space: pre-wrap; max-width: 28rem; overflow-wrap: anywhere; }
.notebook-table th { position: sticky; top: 0; background: var(--bg); }
.notebook-table th small { display: block; opacity: .65; font-weight: normal; }
.notebook-outputs img, .cell-figure img { max-width: 100%; }

.debug-observations {
  margin: .5rem;
  padding: .5rem;
  border: 1px solid var(--border, #8886);
  border-radius: .25rem;
  overflow: auto;
  max-height: 24rem;
}
.debug-observations summary { cursor: pointer; }
.debug-observations [data-location] { margin-block: .5rem; }
.debug-observations [data-evidence] { padding-inline-start: 1rem; }
.debug-observations code { white-space: pre-wrap; overflow-wrap: anywhere; }
.debug-observations small { opacity: .7; }
</storycode:entry>

</storycode:doc>
