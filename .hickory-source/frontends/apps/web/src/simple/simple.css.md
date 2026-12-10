<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Keep chrome compact and content stationary

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Form fields use the platform UI font alongside buttons rather than falling back
to the browser’s smaller default font. Menu and status separators use a quiet
system-color blend so they remain visible without drawing a dark frame around
a light workspace.

The welcome screen uses the disconnected window and system colors. Keep its
controls sized for narrow browser windows.

Use one fixed menu row and let the workspace fill the remaining height. The Agent pane sizes its own status row. Tabs and gutter widths remain stable when actions appear. Narrow screens retain all commands and allow scrolling the workspace rather than dropping capabilities.

Draw quiet parent-to-child elbows inside the existing tree indentation. Each branch continues through expanded descendants until its last sibling, where it stops at the first text line. Pseudo-elements stay outside hit testing and use system colors, including high-contrast themes. Windows WebView2 and the simple desktop/browser hosts share these rules.

Keep full file and folder names readable within their pane. A long label
wraps inside its own row so the editor and split keep their width.

Keep the text close to the left edge: line numbers grow only with their digits,
fold controls use a narrow slot, and the breakpoint column fits its nine-pixel dot.
Use a four-pixel text inset rather than a separate reading margin. These rules
are scoped to the simple editor so other editor surfaces retain their own layout.

Markdown styling stays scoped to decorated prose and conversation elements; terminal output and fenced code retain literal text. Heading sizes distinguish levels while inline emphasis changes only the relevant spans.

Reserve a small blank slot at the end of the strip even when tabs overflow, so append remains reachable by horizontal scrolling. It is always present and does not resize during a drag.

The document rail owns its width even after shared rendering styles load lazily. Scope its width rule to the editor row so a late generic debugger stylesheet cannot shrink the gutter or invalidate overflow placement.

Bind the gutter, caret, selection and token colors to the workspace palette.
Native-colored menus and floating panels continue to follow the system.
The CSS repaint preserves the mounted editor across appearance changes.

Recorded messages keep a compact action column from first render. The draft
composer has no recorded fence actions and keeps the whole row for text.

Reserve a fixed row at the bottom of the pane, outside each scrollable body.
Shared surface and border styles align adjacent strips. Labels can truncate
before compact actions, so resizing a pane does not wrap the strip.

<ui:copy id="simple-35d92a1eac-0">
/* Each family has an OS-selected light and dark palette. Changing families
   updates the retained editors through CSS without a document transaction. */
:root {
  --editor-font: Menlo, Consolas, "Liberation Mono", monospace;
  --editor-background: light-dark(#ffffff, #1e1e1e);
  --editor-foreground: light-dark(#202020, #d4d4d4);
  --editor-gutter: light-dark(#666666, #a0a0a0);
  --editor-selection: light-dark(#add6ff, #264f78);
  --editor-keyword: light-dark(#0000b8, #569cd6);
  --editor-string: light-dark(#a31515, #ce9178);
  --editor-number: light-dark(#08785b, #b5cea8);
  --editor-comment: light-dark(#387033, #83a672);
  --editor-function: light-dark(#795e26, #dcdcaa);
  --editor-type: light-dark(#267269, #4ec9b0);
  --editor-property: light-dark(#005a88, #9cdcfe);
}
:root[data-editor-palette="studio"] {
  --editor-background: light-dark(#f6f8fa, #202632);
  --editor-foreground: light-dark(#24292f, #e2e8f0);
  --editor-gutter: light-dark(#57606a, #a5b1c2);
  --editor-selection: light-dark(#c7dbf4, #3d4d70);
  --editor-keyword: light-dark(#8125a1, #d8a8fc);
  --editor-string: light-dark(#174c8c, #a5d6ff);
  --editor-number: light-dark(#15613b, #8bdab0);
  --editor-comment: light-dark(#57606a, #a5b1c2);
  --editor-function: light-dark(#634390, #c4b5fd);
  --editor-type: light-dark(#185f79, #7dd3fc);
  --editor-property: light-dark(#0757a1, #a3befa);
}
* { box-sizing: border-box; }
:root { color-scheme: light dark; font: 13px system-ui, sans-serif; background: Canvas; color: CanvasText; }
:root[data-appearance="light"] { color-scheme: light; }
:root[data-appearance="dark"] { color-scheme: dark; }
body { margin: 0; }
button, input, select, textarea { font: inherit; color: inherit; }
input, select, textarea { accent-color: Highlight; }
button { border: 0; background: transparent; padding: 4px 8px; text-align: left; cursor: pointer; }
button:disabled { opacity: .45; cursor: default; }
button:hover:not(:disabled), summary:hover { background: color-mix(in srgb, CanvasText 8%, Canvas); }
button:focus-visible, summary:focus-visible, .resize:focus-visible { outline: 2px solid Highlight; outline-offset: -2px; }
main { height: 100dvh; display: grid; grid-template-rows: 29px minmax(0,1fr); }
main.workspace-welcome { grid-template-rows: 1fr; place-items: center; overflow: auto; padding: 24px; }
.workspace-welcome section { width: min(100%, 420px); }
.workspace-welcome h1 { margin: 0 0 18px; font-size: 24px; }
.workspace-welcome form { display: grid; gap: 8px; }
.workspace-welcome input { width: 100%; padding: 8px; }
.workspace-welcome-actions { display: flex; flex-wrap: wrap; gap: 8px; }
.workspace-welcome-actions button { padding: 8px 12px; border: 1px solid GrayText; border-radius: 5px; }
.workspace-welcome-actions button:first-child { background: Highlight; color: HighlightText; border-color: Highlight; }
.workspace-welcome-actions button:first-child:hover:not(:disabled) { background: color-mix(in srgb, Highlight 88%, CanvasText); }
.workspace-folder-picker { width: min(420px, calc(100% - 32px)); max-height: calc(100% - 32px); border: 1px solid GrayText; border-radius: 6px; color: CanvasText; background: Canvas; }
.workspace-folder-picker h2 { margin: 0; font-size: 18px; }
.workspace-folder-picker p { overflow-wrap: anywhere; }
.workspace-folder-picker ul { list-style: none; padding: 0; max-height: 35dvh; overflow: auto; }
.workspace-folder-picker li button { display: block; width: 100%; overflow-wrap: anywhere; }
nav { display: flex; align-items: center; border-bottom: 1px solid color-mix(in srgb, CanvasText 22%, Canvas); padding: 0 8px; gap: 14px; }
nav details { position: relative; }
nav summary { list-style: none; cursor: pointer; padding: 3px; }
.menu { max-height: calc(100dvh - 32px); overflow: auto; position: absolute; z-index: 20; top: 23px; left: 0; min-width: 190px; padding: 4px; background: Canvas; border: 1px solid GrayText; box-shadow: 0 4px 12px #0003; }
.menu button { display: block; width: 100%; white-space: nowrap; }
.appearance-menu { position: relative; }
.appearance-menu summary { list-style: none; cursor: pointer; font-size: 19px; line-height: 22px; padding: 0 6px; }
.appearance-menu summary::-webkit-details-marker { display: none; }
.appearance-menu summary:focus-visible { outline: 2px solid Highlight; outline-offset: -2px; }
.appearance-menu .menu { inset-inline-end: 0; inset-block-start: 100%; min-width: 106px; }
.appearance-menu .menu button { display: flex; justify-content: space-between; gap: 12px; }
.workspace-welcome > .appearance-menu { position: absolute; inset-block-start: 6px; inset-inline-end: 8px; }
.app-name { margin-left: auto; color: GrayText; font-size: 11px; }
.workspace { min-height: 0; overflow: auto; }
.split { display: grid; width: 100%; height: 100%; min-width: 0; min-height: 0; }
.group { display: grid; grid-template-rows: 29px minmax(0,1fr); min-width: 0; min-height: 0; overflow: hidden; }
.tabs { display: flex; min-width: 0; overflow: hidden; background: color-mix(in srgb, CanvasText 4%, Canvas); border-bottom: 1px solid color-mix(in srgb, CanvasText 20%, Canvas); min-height: 29px; }
.scrolling-tabs { display: flex; min-width: 0; flex: 1; overflow-x: auto; scrollbar-width: thin; }
.pinned-tabs { display: flex; min-width: 0; max-width: 60%; flex: 0 1 auto; background: color-mix(in srgb, Highlight 8%, Canvas); }
.pinned-tabs > .tab { min-width: 0; flex: 0 1 auto; }
.pinned-tabs > .tab > [role="tab"] { min-width: 0; overflow: hidden; text-overflow: ellipsis; }
.pinned-tabs > .tab > [role="tab"] > * { overflow: hidden; text-overflow: ellipsis; }
.tab { position: relative; display: flex; flex: 0 0 auto; border-right: 1px solid color-mix(in srgb, CanvasText 15%, Canvas); }
.tab button { white-space: nowrap; padding: 3px 7px; }
.tab[data-active=true] { background: Canvas; }
.tab[data-active=true]::after { content: ""; position: absolute; top: 0; left: 0; right: 0; height: 2px; background: Highlight; pointer-events: none; z-index: 1; }
.tab button { background: transparent; }
.compact-workspace { grid-template-rows: 44px minmax(0, 1fr); }
.compact-workspace > nav summary { display: flex; align-items: center; min-height: 44px; }
.compact-workspace > nav { position: relative; }
.compact-workspace > nav details:not(.appearance-menu) { position: static; }
.compact-workspace > nav .menu { top: 100%; max-width: calc(100vw - 16px); }
.compact-workspace > nav .menu button { white-space: normal; }
.compact-workspace .workspace { position: relative; display: grid; grid-template-rows: minmax(0, 1fr) auto; overflow: hidden; }
.compact-workspace .workspace .split { display: contents; }
.compact-workspace .workspace .resize, .compact-workspace .group > .tabs { display: none; }
.compact-workspace .workspace .group { display: none; }
.compact-workspace .workspace .group[data-compact-visible=true] { display: block; }
.mobile-navigation { display: flex; grid-row: 2; min-width: 0; padding-bottom: env(safe-area-inset-bottom); border-top: 1px solid GrayText; }
.mobile-navigation > button { min-width: 52px; text-align: center; border-inline-end: 1px solid GrayText; }
.mobile-navigation .tabs { flex: 1; border-bottom: 0; }
.mobile-navigation .scrolling-tabs { scrollbar-width: none; }
.mobile-navigation .tab button { min-height: 48px; max-width: 10rem; overflow: hidden; text-overflow: ellipsis; padding-inline: 12px; }
.mobile-files-layer { position: absolute; inset: 0; z-index: 10; pointer-events: none; visibility: hidden; transition: visibility 160ms; }
.mobile-files-layer[data-open=true] { pointer-events: auto; visibility: visible; transition: none; }
.mobile-files-backdrop { position: absolute; inset: 0; width: 100%; background: #0006; opacity: 0; transition: opacity 160ms; }
.mobile-files-backdrop:hover:not(:disabled) { background: #0006; }
.mobile-files-layer aside { position: absolute; inset: 0 auto 0 0; width: min(85%, 22rem); background: Canvas;
  display: grid; grid-template-rows: 48px minmax(0, 1fr); transform: translateX(-100%); transition: transform 160ms ease-out; }
.mobile-files-layer[data-open=true] .mobile-files-backdrop { opacity: 1; }
.mobile-files-layer[data-open=true] aside { transform: translateX(0); }
.mobile-files-layer header { display: flex; align-items: center; justify-content: space-between; padding-inline: 12px 4px; border-bottom: 1px solid GrayText; }
.mobile-files-layer h2 { margin: 0; font-size: 1rem; }
.mobile-files-layer header button { min-width: 44px; min-height: 44px; text-align: center; font-size: 20px; }
.mobile-files-layer .file-tree button { min-height: 40px; }
@media (prefers-reduced-motion: reduce) {
  .mobile-files-layer, .mobile-files-backdrop, .mobile-files-layer aside { transition: none; }
}
.pane, .document-body, .editor-host { min-height: 0; height: 100%; overflow: hidden; }
.document-body { display: flex; flex-direction: column; position: relative; }
.simple-semantic-results { position: absolute; z-index: 30; top: 4px; right: 46px; max-width: min(440px, calc(100% - 50px)); max-height: 65%; overflow: auto; padding: 6px; border: 1px solid GrayText; background: Canvas; box-shadow: 0 4px 12px #0003; }
.simple-semantic-results > button { display: block; }
.simple-semantic-results button { overflow-wrap: anywhere; }
.simple-semantic-results pre { white-space: pre-wrap; overflow-wrap: anywhere; }
.simple-semantic-results > p { margin: 4px; }
.editor-host { flex: 1; }
.editor-cm-host .cm-editor { background: var(--editor-background); color: var(--editor-foreground); }
.editor-cm-host .cm-math { color: var(--editor-foreground); }
.editor-cm-host .cm-rendered-math { background: var(--editor-background); }
.editor-cm-host .cm-editor .cm-scroller { font: 13px/18px var(--editor-font); }
.editor-cm-host .cm-content { padding-left: 0; padding-right: 0; caret-color: var(--editor-foreground); }
.editor-cm-host .cm-editor .cm-gutters { background: var(--editor-background); color: var(--editor-gutter); border-right: 1px solid color-mix(in srgb, var(--editor-gutter) 24%, transparent); }
.editor-cm-host .cm-editor .cm-cursor { border-left-color: var(--editor-foreground); }
.editor-cm-host .cm-editor .cm-selectionBackground, .editor-cm-host .cm-editor.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground { background: var(--editor-selection); }
.editor-cm-host .cm-editor .cm-tooltip, .editor-cm-host .cm-editor .cm-panels { background: Canvas; color: CanvasText; border-color: color-mix(in srgb, CanvasText 22%, Canvas); }
.editor-cm-host .cm-editor .cm-tooltip-autocomplete > ul > li[aria-selected="true"] { background: Highlight; color: HighlightText; }
.editor-cm-host .cm-editor .cm-searchMatch { background: color-mix(in srgb, Highlight 20%, Canvas); }
.editor-cm-host .cm-editor .cm-searchMatch-selected { background: color-mix(in srgb, Highlight 40%, Canvas); }
.editor-cm-host .cm-line { padding-left: 4px; padding-right: 4px; }
.editor-cm-host .cm-lineNumbers .cm-gutterElement { min-width: 0; padding: 0 2px; }
.editor-cm-host .cm-foldGutter .cm-gutterElement { padding: 0 1px; }
.editor-cm-host .cm-breakpoint-gutter { width: 11px; }
.workspace-resize-grip {
  position: relative;
  background: color-mix(in srgb, CanvasText 13%, Canvas);
  color: color-mix(in srgb, CanvasText 66%, Canvas);
  touch-action: none;
}
.workspace-resize-grip::after {
  content: "";
  position: absolute;
  left: 50%;
  top: 50%;
  translate: -50% -50%;
  width: 3px;
  height: 15px;
  background: radial-gradient(circle, currentColor 1px, transparent 1.5px) center / 3px 5px repeat-y;
  pointer-events: none;
}
.horizontal > .resize, .simple-rail-resize { cursor: ew-resize; }
.vertical > .resize { cursor: ns-resize; }
.vertical > .resize::after { rotate: 90deg; }
.workspace-resize-grip:hover { background: color-mix(in srgb, #1687ff 27%, Canvas); }
.workspace-resize-grip[data-resizing="true"] { background: #1687ff; color: white; }
.simple-file-problem { text-decoration: underline wavy #dc4545; text-underline-offset: .2em; }
.simple-file-unsaved { color: CanvasText; white-space: pre; }
.simple-file-name[data-git="uncommitted"] { color: light-dark(#825000, #efbd6e); }
.commit-pane-host { height: 100%; min-height: 0; overflow: auto; }
.workspace-commit-pane { padding: .6rem; overflow-wrap: anywhere; }
.workspace-commit-pane > header, .workspace-commit-pane > nav { display: flex; align-items: center; flex-wrap: wrap; gap: .45rem; }
.workspace-commit-pane [aria-label="Changed files"] > div { display: flex; align-items: center; flex-wrap: wrap; gap: .35rem; }
.simple-commit { min-inline-size: 0; margin-block: .75em; }
.simple-commit textarea { display: block; box-sizing: border-box; width: 100%; margin-block: .3em .5em; resize: vertical; }
.simple-commit-actions { display: flex; flex-wrap: wrap; gap: .4em; margin-block-start: .5em; }
.simple-status-description { position: absolute; width: 1px; height: 1px; clip-path: inset(50%); overflow: hidden; white-space: nowrap; }
.simple-file-menu {
  position: fixed; z-index: 60; max-height: calc(100dvh - 8px); overflow: auto;
  background: Canvas; color: CanvasText; padding: 5px; border: 1px solid GrayText;
  border-radius: 8px; box-shadow: 0 8px 22px #0004; font: 13px system-ui;
}
.simple-file-menu .tree-menu__title { margin: 0; padding: 4px 8px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.simple-file-menu .tree-menu__item { display: block; width: 100%; height: 28px; text-align: start; }
.simple-file-menu .tree-menu__item--group { margin-block-start: 8px; }
.simple-file-menu .tree-menu__item--danger { color: light-dark(#a32121, #ff9c9c); }
.simple-folder-create { width: min(320px, calc(100vw - 8px)); padding: 10px; }
.simple-folder-create .tree-prompt { display: grid; gap: 8px; }
.simple-folder-create .tree-prompt__input { min-width: 0; width: 100%; padding: 5px; }
.simple-folder-create .tree-prompt__buttons { display: flex; justify-content: flex-end; gap: 4px; }
.simple-folder-create .tree-prompt__verb { background: Highlight; color: HighlightText; border-radius: 4px; }
.simple-folder-create .tree-prompt__error { color: light-dark(#a32121, #ff9c9c); overflow-wrap: anywhere; }
.file-tree { height: 100%; overflow: auto; padding: 5px; }
.file-tree ul { list-style: none; padding-left: 12px; margin: 0; }
.file-tree > ul { padding-left: 0; }
/* Paint in the existing indentation; connectors never capture a click. */
.file-tree ul ul > li { position: relative; }
.file-tree ul ul > li::before, .file-tree ul ul > li::after {
  content: ""; position: absolute; pointer-events: none;
  border-color: color-mix(in srgb, CanvasText 30%, Canvas); border-style: solid;
}
.file-tree ul ul > li::before {
  left: -8px; top: 0; bottom: 0; border-width: 0 0 0 1px;
}
.file-tree ul ul > li:last-child::before { height: .9em; bottom: auto; }
.file-tree ul ul > li::after {
  left: -8px; top: .9em; width: 7px; border-width: 1px 0 0;
}
.file-tree button, .file-tree summary {
  max-width: 100%; white-space: normal; overflow-wrap: anywhere; text-align: start;
  line-height: 22px; padding: 0 4px;
}
.file-tree button, .file-tree summary { position: relative; width: 100%; padding-inline-end: 5ch; }
.spec-tree-count { position: absolute; inset-inline-end: 4px; inset-block-start: 0; font-variant-numeric: tabular-nums; color: GrayText; }
.spec-status-button span { display: inline-block; width: 8ch; text-align: end; font-variant-numeric: tabular-nums; }
.cm-editor .cm-line.spec-passage-warmth { background-image: linear-gradient(#bd7b2413, #bd7b2413); }
.cm-lineNumbers .spec-line-number { font-weight: 700; text-decoration: underline; text-underline-offset: 2px; }
.cm-lineNumbers .spec-line-unknown { text-decoration-style: dotted; }
.cm-lineNumbers .spec-line-uncovered { text-decoration-style: double; }
.file-project-row { display: inline-flex; align-items: start; max-width: 100%; }
.file-project-row > button:first-child { min-width: 0; }
.file-project-row > button[aria-haspopup="dialog"] { flex: none; }
.file-project-members { position: fixed; inset: auto; margin: 0; width: min(320px, calc(100dvw - 16px)); max-height: min(210px, calc(100dvh - 16px)); padding: 6px; background: Canvas; color: CanvasText; border: 1px solid GrayText; overflow: auto; }
.file-project-members > button { display: block; width: 100%; }
.file-project-members ul { padding-left: 4px; overflow-wrap: anywhere; }
.file-project-members ul > li { padding: 3px 0; }
.file-project-members ul > li::before, .file-project-members ul > li::after { display: none; }
 .file-project-row > button[aria-haspopup="dialog"] { width: auto; padding-inline-end: 4px; }
.empty { margin: 16px; color: GrayText; }
.simple-workspace-problems { position: fixed; z-index: 40; right: 8px; top: 32px; width: min(420px, calc(100dvw - 16px)); max-height: calc(100dvh - 64px); overflow: auto; padding: 8px; background: Canvas; color: CanvasText; border: 1px solid GrayText; box-shadow: 0 4px 12px #0003; }
.simple-workspace-problems > div > button { display: block; width: 100%; overflow-wrap: anywhere; }
.simple-workspace-problems input { width: 100%; }
.simple-search-everywhere [role="listbox"] { max-height: 45dvh; overflow: auto; }
.simple-search-everywhere [role="option"] { display: block; width: 100%; text-align: left; overflow-wrap: anywhere; }
.simple-search-everywhere [role="option"] small { display: block; font-size: 11px; }
.simple-search-everywhere [role="option"][aria-selected="true"] { outline: 1px solid Highlight; outline-offset: -1px; }
.simple-workspace-problems input[type="checkbox"] { width: auto; }
.simple-workspace-problems pre { overflow: auto; max-height: 240px; font-size: 11px; }
.simple-workspace-problems select { max-width: 100%; }
.workspace-menu-status, .simple-build-details > div {
  max-width: min(28rem, calc(100dvw - 7rem));
  padding: 4px 8px;
  overflow-wrap: anywhere;
}
.workspace-menu-status { border-top: 1px solid color-mix(in srgb, CanvasText 22%, Canvas); }
.simple-build-details > summary { padding: 4px 8px; }
.conversation-history-row { display: flex; align-items: start; gap: 3px; }
.conversation-history-title { flex: 1; min-width: 0; }
.conversation-history-actions { position: relative; }
.conversation-history-actions > summary { list-style: none; cursor: pointer; }
.conversation-history-actions > summary::-webkit-details-marker { display: none; }
.conversation-history-actions > div {
  position: absolute; z-index: 2; inset-inline-end: 0; display: grid; min-width: max-content;
  padding: 4px; border: 1px solid GrayText; border-radius: 4px; background: Canvas; color: CanvasText;
}
.new-conversation-button { border: 1px solid GrayText; border-radius: 5px; min-width: 30px; min-height: 28px; text-align: center; background: color-mix(in srgb, CanvasText 5%, Canvas); }
.agent-activity-icon { display: inline-block; width: 1em; text-align: center; }
.agent-body { height: 100%; min-width: 0; display: flex; flex-direction: column; }
/* Each pane reserves the same bottom row. Content above it scrolls independently. */
.pane-with-status { display: grid; grid-template-rows: minmax(0, 1fr) auto; height: 100%; min-width: 0; }
.pane-status { display: flex; align-items: center; gap: 8px; height: 26px; flex: 0 0 26px; padding: 0 8px; border-top: 1px solid color-mix(in srgb, CanvasText 16%, Canvas); background: color-mix(in srgb, CanvasText 4%, Canvas); font-size: 11px; white-space: nowrap; }
.pane-status-label { flex: 1; }
.document-pane-status { height: auto; min-height: 26px; flex-basis: auto; flex-wrap: wrap; gap: 2px 8px; }
.document-pane-status [aria-label="Recorded authorship"] { white-space: normal; }
.pane-status > * { min-width: 0; overflow: hidden; text-overflow: ellipsis; }
.pane-status > button { padding: 3px 4px; }
.pane-status > button:not(.agent-status-trigger) { flex-shrink: 0; }
.pane-status .agent-status-trigger { margin-inline: 0; }
.conversation { overflow: auto; flex: 1; padding: 0 12px; }
.message { white-space: pre-wrap; overflow-wrap: anywhere; }
.agent-body form { display: flex; gap: 4px; padding: 6px; border-top: 1px solid GrayText; }
.agent-body textarea { flex: 1; min-width: 0; resize: vertical; background: Canvas; border: 1px solid GrayText; }
.notice { padding: 6px; color: #b33; background: Canvas; max-height: 100px; overflow: auto; }
.terminal-body { height: 100%; display: flex; flex-direction: column; }
.terminal-screen { flex: 1; min-height: 0; position: relative; overflow: hidden; background: #10151d; }
.terminal-screen > .xterm { position: absolute; inset: 6px; }
.editor-row { flex: 1; min-height: 0; display: flex; overflow: hidden; }
.editor-row .editor-host { min-width: 0; }
.minimap { flex: 0 0 40px; width: 40px; height: 100%; color: GrayText; cursor: pointer; touch-action: none; border-left: 1px solid color-mix(in srgb, CanvasText 12%, Canvas); }
.cm-lsp-signature, .cm-lsp-hover { background: Canvas; color: CanvasText; padding: 6px; border: 1px solid GrayText; max-width: min(400px, 80vw); }
/* The CodeMirror renderer appends call hints beside its scroller. Float
   them over the existing viewport so a provider reply cannot shorten it. */
.editor-cm-host .cm-editor > .cm-lsp-signature {
  position: absolute; inset-inline-end: 8px; inset-block-end: 8px;
  z-index: 5; pointer-events: none;
}
:root { --text-muted: GrayText; --lsp-highlight: #8090b02d; }
.tab[data-drop-before=true]::before { content: ""; position: absolute; inset: 0 auto 0 0; width: 2px; background: Highlight; pointer-events: none; z-index: 2; }
.tabs::after { content: ""; flex: 1 0 20px; min-height: 28px; }
.pane { position: relative; }
.pane-drop-preview { position: absolute; pointer-events: none; z-index: 30; background: color-mix(in srgb, Highlight 18%, transparent); border: 2px solid Highlight; }
.pane-drop-preview.left { inset: 0 50% 0 0; }
.pane-drop-preview.right { inset: 0 0 0 50%; }
.pane-drop-preview.top { inset: 0 0 50% 0; }
.pane-drop-preview.bottom { inset: 50% 0 0 0; }
.pane-drop-preview.center { inset: 0; }
.cm-md-heading { font-weight: 650; line-height: 1.3; }
.cm-md-h1 { font-size: 1.8em; }
.cm-md-h2 { font-size: 1.45em; }
.cm-md-h3 { font-size: 1.2em; }
.cm-md-h4, .cm-md-h5, .cm-md-h6 { font-size: 1.05em; }
/* Borrow the surrounding empty rows without changing their source coordinates. */
.cm-md-compact-heading { padding-top: 0; padding-bottom: 0; }
.cm-md-h1.cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.3846153846) / 1.8); }
.cm-md-h2.cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.3846153846) / 1.45); }
.cm-md-h3.cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.3846153846) / 1.2); }
:is(.cm-md-h4, .cm-md-h5, .cm-md-h6).cm-md-compact-heading { line-height: calc(var(--editor-document-leading, 1.3846153846) / 1.05); }
.cm-md-mark { opacity: .55; font-weight: 400; }
.cm-md-strong { font-weight: 700; }
.cm-md-em { font-style: italic; }
.cm-md-code, .markdown-message code { font-family: ui-monospace, monospace; background: color-mix(in srgb, CanvasText 6%, Canvas); }
.markdown-message { white-space: normal; font-family: var(--markdown-prose-font, Georgia, ui-serif, serif); }
.markdown-message p { white-space: pre-wrap; margin: .5em 0; }
.markdown-message pre { white-space: pre; overflow: auto; padding: 8px; }
.markdown-message h1 { font-size: 1.8em; }
.markdown-message h2 { font-size: 1.45em; }
.markdown-message h3 { font-size: 1.2em; }
.markdown-message h4, .markdown-message h5, .markdown-message h6 { font-size: 1.05em; }
.markdown-message :is(h1,h2,h3,h4,h5,h6) { margin: .6em 0 .3em; line-height: 1.3; }

.cm-lsp-error, .cm-lsp-warn, .cm-lsp-info { text-decoration: underline wavy; text-underline-offset: 3px; }
.cm-lsp-error { text-decoration-color: light-dark(#cf222e, #ff7b72); }
.cm-lsp-warn { text-decoration-color: light-dark(#9a6700, #d29922); }
.cm-lsp-info { text-decoration-color: GrayText; }
/* Semantic token categories arrive asynchronously from the workspace server. */
.cm-st-keyword, .cm-st-modifier { color: var(--editor-keyword); }
.cm-st-type, .cm-st-class, .cm-st-interface, .cm-st-enum, .cm-st-typeParameter { color: var(--editor-type); }
.cm-st-function, .cm-st-method { color: var(--editor-function); }
.cm-st-variable, .cm-st-property, .cm-st-field, .cm-st-parameter { color: var(--editor-property); }
.cm-st-string { color: var(--editor-string); }
.cm-st-number, .cm-st-enumMember { color: var(--editor-number); }
.cm-st-comment { color: var(--editor-comment); }
/* A fixed right column keeps debugger controls out of the text layout. */
.editor-row > .cm-debug-rail { position: relative; flex: 0 0 min(var(--simple-rail-width, 24px), var(--simple-rail-maximum, 24px)); z-index: 8; border-left: 1px solid GrayText; background: Canvas; }
.simple-source-toggle { border: 1px solid GrayText; border-radius: 4px; margin: 3px; align-self: flex-start; background: color-mix(in srgb, CanvasText 5%, Canvas); }
.simple-rail-resize { flex: 0 0 6px; z-index: 9; }
.simple-rail-resize:focus-visible { outline: 2px solid Highlight; outline-offset: -2px; }
.editor-cm-host { position: relative; }
.simple-render-tables { position: absolute; right: 4px; top: 0; z-index: 10; border: 1px solid GrayText; border-radius: 3px; background: Canvas; color: CanvasText; cursor: pointer; }
.cm-debug-rail__group { position: absolute; left: 0; width: 24px; }
.cm-debug-rail:has(.is-active) > .cm-debug-rail__group:not(.is-active) { display: none; }
.cm-debug-rail .cm-gutter-more, .cm-debug-rail .cm-gutter-overflow { --bg-raised: Canvas; --fg: CanvasText; --border: GrayText; }
.cm-debug-rail .debug-strip { display: flex; flex-direction: column; gap: 2px; }
.cm-debug-rail .debug-icon, .cm-debug-rail summary { display: grid; place-items: center; width: 24px; height: 22px; padding: 0; cursor: pointer; }
.cm-debug-rail summary { list-style: none; }
.cm-debug-rail .debug-strip__dot { display: none; }
.cm-debug-rail .debug-strip__status { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%); }
.cm-debug-rail .more-actions__items, .cm-debug-rail .debug-strip__error, .cm-debug-rail .debug-strip__missing {
  position: absolute; right: calc(100% + 6px); top: var(--debug-menu-top, 0px); z-index: 30;
  width: min(22rem, 65vw); max-height: var(--debug-available, 60vh); overflow: auto;
  padding: 8px; border: 1px solid GrayText; background: Canvas; box-shadow: 0 4px 12px #0003;
}
.cm-debug-rail .more-actions__items { display: grid; gap: 4px; }
.cm-debug-rail .more-actions__items .debug-strip__error { position: static; width: auto; }
.tip { position: fixed; z-index: 1000; max-width: 22rem; padding: 4px 8px; border: 1px solid GrayText; border-radius: 4px; background: Canvas; color: CanvasText; box-shadow: 0 4px 12px #0003; font-size: 12px; white-space: pre-wrap; pointer-events: none; }
.cm-run-output { margin: 4px 0; border-radius: 6px; overflow: hidden; border: 1px solid #354152; background: #10151d; color: #e6edf3; }
.cm-run-output > pre { margin: 0; padding: 8px; max-height: 300px; overflow: auto; font: 12px ui-monospace, monospace; }
.inline-terminal-heading { padding: 5px 9px; background: #1d2633; border-bottom: 1px solid #354152; font: 11px ui-monospace, monospace; }
.inline-output-terminal .watch-terminal { position: relative; min-height: 18px; }
.inline-output-terminal .watch-terminal .xterm { position: absolute; inset: 0; }
.inline-output-terminal .xterm-cursor-layer { display: none; }
.cm-debug-value { color: GrayText; margin-left: 12px; font-style: italic; white-space: pre; }
.cm-paused-line { background: color-mix(in srgb, Highlight 15%, Canvas); }
.cm-paused-arrow { color: Highlight; }
.cm-bp, .cm-bp-ghost { display: inline-block; width: 9px; height: 9px; margin-top: 5px; border-radius: 50%; }
.cm-bp { background: #d33; }
.cm-bp-pending { opacity: .5; }
.cm-bp-broken { background: transparent; border: 1px solid #d33; }
.cm-breakpoint-gutter:hover .cm-bp-ghost { background: #a66; }
.cm-bp-editor, .cm-inline-eval { padding: 6px; background: Canvas; border: 1px solid GrayText; }
.cm-bp-editor-row { display: flex; gap: 6px; }
.launch-profile-backdrop { position: fixed; inset: 0; z-index: 100; }
.launch-profile-picker { position: absolute; width: min(400px, calc(100vw - 16px)); max-height: 80vh; overflow: auto; padding: 12px; background: Canvas; border: 1px solid GrayText; box-shadow: 0 4px 12px #0003; }
.launch-profile-picker header { display: flex; justify-content: space-between; }
.launch-profile-option { display: grid; gap: 4px; padding: 8px 0; border-top: 1px solid GrayText; }
/* Find floats above text. Set its actual CodeMirror controls to Canvas colors;
   the widget's built-in input fill and button gradient otherwise stay light. */
.editor-cm-host .cm-editor { position: relative; }
.editor-cm-host .cm-panels-top { position: absolute; top: 0; right: 0; z-index: 20; max-width: 100%; border: 1px solid GrayText; box-shadow: 0 4px 12px #0003; }
.editor-cm-host .cm-search { max-width: 360px; padding: 6px; background: Canvas; color: CanvasText; }
.editor-cm-host .cm-search .cm-textfield,
.editor-cm-host .cm-search .cm-button {
  max-width: 100%; font: inherit; color: CanvasText;
  border: 1px solid color-mix(in srgb, CanvasText 35%, Canvas); border-radius: 4px;
  background: Canvas;
}
.editor-cm-host .cm-search .cm-textfield { width: min(10em, 40%); }
.editor-cm-host .cm-search .cm-button { padding: 2px 6px; background: color-mix(in srgb, CanvasText 6%, Canvas); }
.editor-cm-host .cm-search .cm-button:hover:not(:disabled) { background: color-mix(in srgb, CanvasText 12%, Canvas); }
.editor-cm-host .cm-search .cm-button:disabled { color: GrayText; opacity: 1; }
.editor-cm-host .cm-search input::placeholder { color: GrayText; }
.simple-rust-source-host :is(.rust-editor, .rust-editor-field) { background: var(--editor-background); color: var(--editor-foreground); }
.simple-rust-source-host :is(.rust-editor-field, .rust-editor-caret-measure) { font-family: var(--editor-font); }
.simple-rust-source-host[data-markdown] :is(.rust-editor-field, .rust-editor-caret-measure),
.simple-rust-source-host[data-markdown] > pre {
  font-family: var(--markdown-prose-font, Georgia, ui-serif, serif);
}
.simple-rust-source-host .rust-editor-field::selection { background: var(--editor-selection); }
.simple-rust-source-host { position: relative; flex: 1; min-height: 0; min-width: 0; background: var(--editor-background); --rust-editor-font-size: 13px; }
.simple-rust-opening-preview {
  position: absolute; inset: 0; margin: 0; padding: 2px 8px; overflow: hidden;
  font: 13px/18px var(--editor-font); color: var(--editor-foreground); background: var(--editor-background);
}
.simple-rust-occurrences {
  position: absolute; inset: 0; z-index: 11; overflow: hidden; pointer-events: none;
  color: var(--editor-foreground);
}
.simple-rust-occurrences > span { position: absolute; background: var(--lsp-highlight); }
.simple-rust-occurrences > [data-kind="write"] { box-shadow: inset 0 -2px currentColor; }
.simple-rust-delimiters { position: absolute; inset: 0; z-index: 11; pointer-events: none; overflow: hidden; }
.simple-rust-delimiter { position: absolute; box-sizing: border-box; border: 1px solid var(--editor-property); }
.simple-rust-delimiter[data-match="false"] { border-color: light-dark(#af2336, #ff8794); }
.simple-rust-inline-language { position: absolute; inset: 0; z-index: 12; overflow: hidden; pointer-events: none; }
.simple-rust-inline-language > span { position: absolute; box-sizing: border-box; white-space: pre; }
.simple-rust-semantic { font: var(--rust-editor-font-size, 13px)/18px var(--editor-font); color: transparent; }
.simple-rust-semantic:is([data-type="keyword"], [data-type="modifier"]) { color: var(--editor-keyword); }
.simple-rust-semantic:is([data-type="string"], [data-type="regexp"]) { color: var(--editor-string); }
.simple-rust-semantic:is([data-type="number"], [data-type="enumMember"]) { color: var(--editor-number); }
.simple-rust-semantic[data-type="comment"] { color: var(--editor-comment); }
.simple-rust-semantic:is([data-type="function"], [data-type="method"], [data-type="macro"]) { color: var(--editor-function); }
.simple-rust-semantic:is([data-type="class"], [data-type="struct"], [data-type="type"], [data-type="interface"], [data-type="enum"], [data-type="typeParameter"]) { color: var(--editor-type); }
.simple-rust-semantic:is([data-type="property"], [data-type="field"], [data-type="parameter"]) { color: var(--editor-property); }
.simple-rust-semantic:is([data-type="namespace"], [data-type="decorator"], [data-standard-library]:not([data-type="method"], [data-type="function"], [data-type="property"], [data-type="field"])) { color: var(--editor-type); }
.simple-rust-inlay { overflow: hidden; text-overflow: ellipsis; color: var(--editor-gutter); font: 12px/18px var(--editor-font); }
[data-editor-inlay-hints="off"] :is(.simple-rust-inlay, .cm-lsp-inlay) { display: none; }
.simple-rust-diagnostic { border-block-end: 2px dotted light-dark(#af2336, #ff8794); }
.simple-rust-diagnostic[data-severity="2"] { border-color: light-dark(#895800, #ffd17d); }
.simple-rust-diagnostic:is([data-severity="3"], [data-severity="4"]) { border-color: var(--editor-property); }
.simple-rust-hover {
  position: absolute; z-index: 14; box-sizing: border-box; width: max-content;
  max-width: min(340px, 100%); overflow: auto; overflow-wrap: anywhere;
  border-radius: 4px; box-shadow: 0 2px 8px #0003;
}
.simple-rust-hover[data-above="true"] { transform: translateY(-100%); }
.simple-rust-hover button { margin-inline-start: 6px; }
.simple-rust-completion {
  position: absolute; z-index: 13; width: min(340px, 100%);
  background: Canvas; color: CanvasText; border: 1px solid GrayText; border-radius: 4px;
  box-shadow: 0 2px 8px #0003; font-size: 13px;
}
.simple-rust-completion[data-above="true"] { transform: translateY(-100%); }
.simple-rust-completion [role="listbox"] { max-height: 150px; overflow: auto; position: relative; }
.simple-rust-completion [role="option"] { display: flex; gap: 8px; padding: 3px 6px; cursor: default; }
.simple-rust-completion [aria-selected="true"] { background: Highlight; color: HighlightText; }
.simple-rust-completion small { overflow-wrap: anywhere; }
.simple-rust-completion :is(.hick-completion-method,.hick-completion-function,.hick-completion-constructor) { color: var(--editor-function); }
.simple-rust-completion :is(.hick-completion-property,.hick-completion-field,.hick-completion-variable) { color: var(--editor-property); }
.simple-rust-completion :is(.hick-completion-class,.hick-completion-interface,.hick-completion-enum,.hick-completion-type) { color: var(--editor-type); }
.simple-rust-completion [aria-selected="true"] span { color: HighlightText; }
.simple-rust-completion-info { max-height: 70px; overflow: auto; white-space: pre-wrap; padding: 4px 6px; border-top: 1px solid GrayText; }
.simple-rust-signature { position: absolute; z-index: 13; inset-inline-end: 16px; inset-block-end: 8px; }
.simple-rust-equation-rail {
  position: absolute; inset: 0; z-index: 10; pointer-events: none;
}
.simple-rust-mark {
  position: absolute; overflow: hidden; pointer-events: none; white-space: pre;
  color: var(--editor-foreground); background: var(--editor-background); font: 13px/18px var(--editor-font);
}
.simple-rust-mark[data-style="link"] { color: LinkText; text-decoration: underline; }
.simple-rust-mark[data-style="strong"] { font-weight: bold; }
.simple-rust-mark[data-style="em"] { font-style: italic; }
.simple-rust-mark[data-style="code"] { background: color-mix(in srgb, FieldText 10%, Field); }
.simple-rust-inline-equation,
.simple-rust-block-equation {
  position: absolute; display: grid; place-items: center;
  overflow: hidden; pointer-events: none;
  background: var(--editor-background); color: var(--editor-foreground); font: 12px/1 monospace;
}
.simple-rust-inline-equation > span,
.simple-rust-block-equation > span { width: max-content; height: max-content; }
.simple-rust-block-equation .katex-display { margin: 0; }
.simple-rust-equation-row {
  position: absolute; inset-inline-end: 16px; pointer-events: auto;
}
.simple-rust-equation-row > button {
  display: block; width: 22px; height: 18px; padding: 0;
  font: 13px/16px system-ui; color: CanvasText; background: Canvas;
  border: 1px solid color-mix(in srgb, CanvasText 28%, Canvas); border-radius: 3px;
}
.simple-rust-equation-popover {
  position: absolute; inset-block-start: 0; inset-inline-end: 26px;
  display: grid; gap: 8px; width: max-content; max-width: min(24rem, calc(100vw - 64px));
  max-height: 45vh; overflow: auto; padding: 8px; color: CanvasText; background: Canvas;
  border: 1px solid GrayText; box-shadow: 0 4px 12px #0003;
}
.simple-rust-equation-popover[data-above="true"] { inset-block: auto 0; }
.simple-rust-equation-choices { display: grid; grid-template-columns: repeat(4, max-content); gap: 4px; }
.simple-rust-table-popover {
  width: min(38rem, calc(100vw - 64px)); max-width: none;
}
.simple-rust-table-popover > p { margin: 0; }
.simple-rust-find {
  position: absolute; inset-block-start: 0; inset-inline-end: 0; z-index: 20;
  display: grid; gap: 4px; max-width: 100%; padding: 6px; box-sizing: border-box;
  color: CanvasText; background: Canvas; border: 1px solid GrayText; box-shadow: 0 4px 12px #0003;
}
.simple-rust-find > div { display: flex; flex-wrap: wrap; align-items: center; gap: 4px; }
.simple-rust-find input:not([type="checkbox"]) { width: min(10em, 100%); min-width: 0; }
.simple-rust-find label { display: inline-flex; align-items: center; gap: 4px; }
.simple-rust-find :is(input, button) { font: inherit; }
/* Local grammar tokens remain visible before an LSP connects. */
.tok-keyword, .tok-tag { color: var(--editor-keyword); }
.tok-type, .tok-typeName, .tok-className { color: var(--editor-type); }
.tok-string, .tok-regexp { color: var(--editor-string); }
.tok-number, .tok-literal, .tok-bool, .tok-null { color: var(--editor-number); }
.tok-comment { color: var(--editor-comment); }
.tok-function { color: var(--editor-function); }
.tok-property, .tok-propertyName { color: var(--editor-property); }
</ui:copy>

The workspace family controls both lexical and semantic colors. CSS resolves the
operating system mode on the mounted editor, so the editor can repaint without
replacing its text state or dispatching a document change.

## Add motion without moving the editor

Use the same 80 ms feedback, 100 ms tab emphasis and 120 ms reveal as native
chrome. Keep editor text, pane dimensions and gutter anchors steady. Reduced
motion sets the timings to zero.

The attachment menu floats above the existing composer, leaving the draft and
conversation scroll in place. Media tabs use the same document pane as text tabs.

<ui:copy id="simple-browser-motion">
/* Motion affects paint only: content, anchors and hit targets stay stationary. */
:root {
  --simple-motion-feedback: 80ms;
  --simple-motion-emphasis: 100ms;
  --simple-motion-reveal: 120ms;
  --simple-motion-easing: cubic-bezier(0, 0, .2, 1);
}
button, summary {
  transition: background-color var(--simple-motion-feedback) var(--simple-motion-easing),
    color var(--simple-motion-feedback) var(--simple-motion-easing),
    opacity var(--simple-motion-feedback) var(--simple-motion-easing);
}
button:active:not(:disabled), summary:active {
  background: color-mix(in srgb, CanvasText 12%, Canvas);
}
.tab { transition: background-color var(--simple-motion-emphasis) var(--simple-motion-easing); }
@keyframes simple-reveal { from { opacity: 0; } to { opacity: 1; } }
.menu, .tip, .cm-lsp-hover, .cm-lsp-signature,
.cm-debug-rail .more-actions__items, .cm-debug-rail .debug-strip__error,
.cm-debug-rail .debug-strip__missing, .launch-profile-picker,
.editor-cm-host .cm-panels-top {
  animation: simple-reveal var(--simple-motion-reveal) var(--simple-motion-easing);
}
.pane-drop-preview { animation: simple-reveal var(--simple-motion-feedback) var(--simple-motion-easing); }
/* Remove just our motion; embedded editors retain their own accessibility policy. */
@media (prefers-reduced-motion: reduce) {
  :root {
    --simple-motion-feedback: 0ms;
    --simple-motion-emphasis: 0ms;
    --simple-motion-reveal: 0ms;
  }
}

.agent-heading { display: flex; align-items: center; justify-content: space-between; gap: 12px; padding: 12px 18px; border-bottom: 1px solid color-mix(in srgb, CanvasText 12%, transparent); }
.agent-heading span, .message-label, .agent-composer small { color: GrayText; font-size: 12px; }
.agent-body .conversation { padding: 18px max(12px, calc((100% - 820px) / 2)); scroll-behavior: smooth; }
.agent-empty { padding: 40px 12px; text-align: center; color: GrayText; }
.agent-empty h2 { color: CanvasText; font-size: 22px; }
.agent-message { margin-bottom: 24px; }
.agent-message.user-message { margin-left: 32px; padding: 10px 14px; border-radius: 14px; background: color-mix(in srgb, CanvasText 4%, Canvas); }
.agent-composer .cm-debug-rail { display: none; }
.agent-message .editor-row > .cm-debug-rail, .agent-composer .editor-row > .cm-debug-rail { display: block; flex-basis: 24px; width: 24px; border: 0; background: transparent; }
.agent-message .cm-gutters { background: transparent; border: 0; }
.agent-message .cm-lineNumbers { opacity: 0; }
.agent-message:hover .cm-lineNumbers, .agent-message:focus-within .cm-lineNumbers { opacity: .55; }
.agent-message .document-body { height: auto; min-height: 60px; max-height: 480px; }
.agent-message .cm-editor { height: auto !important; max-height: 480px; }
.agent-message .cm-scroller { max-height: 480px; }
.agent-message .editor-row, .agent-composer .editor-row { min-height: 0; }
.agent-message .simple-rail-resize, .agent-message .simple-debug-rail, .agent-composer .simple-rail-resize, .agent-composer .simple-debug-rail { display: none; }
.agent-body .agent-composer { display: flex; flex-direction: column; gap: 8px; margin: 0 auto; width: min(820px, 100%); box-sizing: border-box; padding: 12px; border: 1px solid color-mix(in srgb, CanvasText 18%, transparent); border-radius: 16px 16px 0 0; background: color-mix(in srgb, CanvasText 3%, Canvas); }
.agent-composer > .document-body { height: clamp(100px, 20vh, 250px); flex: none; }
.agent-send { display: flex; justify-content: flex-end; }
.agent-send button { width: 34px; height: 34px; border-radius: 50%; font-size: 18px; padding: 0; background: CanvasText; color: Canvas; }
.agent-send button:disabled { opacity: .4; }
.agent-progress { display: flex; align-items: center; gap: 8px; font-size: 12px; color: GrayText; }
.agent-progress span { width: 12px; height: 12px; border: 2px solid currentColor; border-right-color: transparent; border-radius: 50%; animation: agent-spin .8s linear infinite; }
@keyframes agent-spin { to { transform: rotate(360deg); } }
@media (prefers-reduced-motion: reduce) { .agent-progress span { animation: none; } }
.agent-tool-calls { font-size: 12px; margin-bottom: 8px; }
.agent-tool-calls details { padding-left: 12px; }
.agent-tool-calls pre { overflow: auto; max-height: 160px; white-space: pre-wrap; }
.agent-status-trigger { margin-inline: 4px; font: inherit; max-width: 45vw; overflow: hidden; text-overflow: ellipsis; }
.agent-settings { position: fixed; z-index: 100; width: min(288px, calc(100vw - 16px)); box-sizing: border-box; background: Canvas; color: CanvasText; box-shadow: 0 4px 20px #0003; border: 1px solid GrayText; border-radius: 10px; padding: 12px; display: grid; gap: 8px; }
.agent-settings label { display: grid; grid-template-columns: 85px minmax(0, 1fr); align-items: center; gap: 6px; font-size: 12px; }
.workspace-media-embeds { display: flex; flex: 0 0 auto; gap: 8px; align-items: center; padding: 6px 12px; overflow: auto; max-height: 25%; }
.workspace-media-pane { display: grid; place-items: center; height: 100%; overflow: auto; padding: 12px; box-sizing: border-box; }
.agent-attachments { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; }
.agent-attachments:empty { display: none; }
.agent-attachments > div { display: grid; grid-template-columns: minmax(0, 1fr) auto; align-items: center; gap: 4px; }
.agent-attachments > div > :is(img, video) { grid-column: span 2; }
.agent-attachment-menu { position: absolute; z-index: 4; bottom: calc(100% + 4px); inset-inline-start: 0; padding: 4px; display: grid; white-space: nowrap; background: Canvas; border: 1px solid GrayText; border-radius: 6px; }

.agent-composer small { line-height: 1.4; }
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/web/src/simple/simple.css"><ui:paste select="#simple-35d92a1eac-0"/><ui:paste select="#simple-browser-motion"/></ui:file>

</ui:doc>
