<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/views/DocumentReading.css

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-7d50666f5822"></a>
## `apps/web/src/views/DocumentReading.css`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

The conversation uses plain assistant messages, a restrained user bubble and a
sticky draft. Keep the composer in the same editor tree so streaming and opening
review details preserve selection and undo. Bound long drafts to leave room for
history. Existing document/comparison styles below retain their own behavior;
this presentation change does not establish explanatory coverage of those tools.

Composer icons share a compact 28-pixel hit target with transparent borders, hover feedback and a visible keyboard-focus outline. Their row is inset inside the draft card rather than touching its rounded edge.

Recorded user and assistant cards reserve their debugger gutter with the
initial text. Showing an action or paused controls leaves the editor's width
and transcript positions intact.

<storycode:entry path="apps/web/src/views/DocumentReading.css">
.document-reading { height: 100%; overflow: auto; }
.document-reading > .doc-tab-toolbar { position: sticky; top: 0; z-index: 4; background: var(--bg); }
.commit-reading__file { margin: 1rem 0; }
.commit-reading__file > h2 { font-size: 1rem; padding: 0.5rem 1rem; }
.conversation-document { min-height: 100%; flex-shrink: 0; }
.conversation-document .cm-editor { min-height: 0; }
.conversation-document .cm-content { padding-bottom: 1rem; }
.document-reading .document-editor .cm-content,
.conversation-document .document-editor .cm-content { --cm-pad-x: 1rem; padding-top: 0.75rem; }
.chat-dock--pane > :not(.chat-log) { flex-shrink: 0; }
.chat-dock--pane > .chat-log { flex: 1; min-height: 0; max-height: none; }
.chat-composer > .muted { flex: 1; min-width: 0; font-size: 0.72rem; }
.chat-composer > .btn { flex-shrink: 0; }
.document-reading .editor-cm-host { display: block; min-width: 0; }
.document-reading .document-editor .cm-editor { height: auto; min-height: 0; max-height: none; }
.document-reading .document-editor .cm-scroller { overflow: visible; height: auto; }
.document-reading .document-editor .cm-content { padding-bottom: 1rem; min-height: 0; }
.document-editor .comparison-removed .cm-editor { flex: none; height: auto; min-height: 0; max-height: none; }
.document-editor .comparison-removed .cm-scroller { overflow: visible; height: auto; }
.document-editor .comparison-removed .cm-content { padding: 0.5rem; min-height: 0; }

/* Quiet messages retain native document tools; the draft stays within reach. */
.conversation-document { display: flex; flex-direction: column; padding: 1rem; gap: 1rem; }
.conversation-turn { display: flex; flex-direction: column; gap: 0.75rem; }
.conversation-card { min-width: 0; background: var(--bg); }
.conversation-card > header { padding: 0.4rem 1rem 0; font-size: 0.72rem; font-weight: 600; color: var(--fg-muted); }
.conversation-card--user { margin-left: min(12%, 3rem); border-radius: 1rem; background: var(--bg-raised); border: 1px solid var(--border); }
.conversation-card--assistant { margin-right: 0; }
.conversation-card--composer { position: sticky; bottom: 0; z-index: 3; margin-top: auto; border: 1px solid var(--border); border-radius: 1rem; box-shadow: 0 3px 16px rgb(0 0 0 / 8%); }
.conversation-card--composer:focus-within { border-color: var(--accent); }
.conversation-card--composer .cm-editor { min-height: 5rem; }
.conversation-card--composer .cm-scroller { max-height: 35vh; overflow-y: auto !important; }
.conversation-welcome { margin: auto; padding: 2.5rem 0.5rem; max-width: 24rem; text-align: center; }
.conversation-welcome__mark { color: var(--accent); font-size: 2rem; }
.conversation-welcome h2 { font-size: 1.25rem; font-weight: 500; line-height: 1.4; margin: 0.75rem 0; }
.conversation-welcome p { font-size: 0.85rem; color: var(--fg-muted); line-height: 1.6; }
.conversation-reasoning, .conversation-review, .chat-history { color: var(--fg-muted); font-size: 0.78rem; }
.conversation-reasoning > summary, .conversation-review > summary, .chat-history > summary { cursor: pointer; padding: 0.5rem; }
.conversation-review { border: 1px solid var(--border); border-radius: 0.6rem; }
.conversation-review[open] { padding-bottom: 0.75rem; }
.conversation-reasoning .conversation-card > header { display: none; }
.chat-head { min-height: 2.25rem; flex-wrap: nowrap; border-bottom: 1px solid var(--border); padding-bottom: 0.4rem; }
.chat-head > .chat-toggle { margin-right: auto; }
.chat-composer { padding: 0.25rem 0.5rem; }
@media (max-width: 600px) { .conversation-document { padding: 0.5rem; } }

/* One scrollbar owns history; the sticky response keeps its independent editor. */
.conversation-document .document-editor .cm-editor { height: auto; max-height: none; }
.conversation-document .document-editor .cm-scroller { overflow: visible; height: auto; }
.conversation-send { display: block; margin: 0.6rem 0; }

/* Session framing belongs to the stored document, not the chat's visual chrome.
   Retain the number rail's geometry for provenance endpoints, without its labels.
   Project review disclosures keep the full editor furniture. */
.conversation-card:not(.conversation-card--final) > .editor-ruler { display: none; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-right-rail__line { visibility: hidden; }
.conversation-card:not(.conversation-card--final, .conversation-card--user, .conversation-card--assistant, .conversation-card--composer) > .document-editor .cm-debug-rail { display: none; }
.conversation-card:is(.conversation-card--user, .conversation-card--assistant, .conversation-card--composer) > .document-editor .cm-debug-rail { display: block; background: transparent; border: 0; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-doc-frame-line { display: none; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-bubble { background: transparent; max-width: 100%; padding-left: 0; padding-right: 0; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-bubble-last::before,
.conversation-card:not(.conversation-card--final) > .document-editor .cm-bubble-last::after { display: none; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-hick-banner-turn-user,
.conversation-card:not(.conversation-card--final) > .document-editor .cm-hick-banner-turn-assistant,
.conversation-card:not(.conversation-card--final) > .document-editor .cm-hick-banner-turn-reasoning { display: none; }

/* Keep native actions discoverable on hover/focus without a permanent tool grid. */
.conversation-card:not(.conversation-card--final) > .document-editor { background: transparent; border: 0; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-right-rail,
.conversation-card:not(.conversation-card--final) > .document-editor .cm-card-rail { border: 0; background: transparent; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-card-rail { opacity: 0; }
.conversation-card:hover > .document-editor .cm-card-rail,
.conversation-card:focus-within > .document-editor .cm-card-rail { opacity: 1; }
.conversation-card:not(.conversation-card--final) > .document-editor .cm-content::before { display: none; }
.conversation-card--user .cm-turn-context .cm-hick-chrome { display: none; }

/* A shell pane shares the workspace's ribbon layer; only a floating dock is raised. */
.chat-dock.chat-dock--pane { z-index: auto; }

.comparison-panes { display: grid; min-width: 0; }
.comparison-panes--side-by-side { grid-template-columns: minmax(0, 1fr) minmax(0, 1fr); }
.comparison-side { min-width: 0; border: 1px solid var(--border); }
.comparison-side h3 { font-size: 0.8rem; padding: 0.5rem; margin: 0; }
.comparison-side .cm-editor { min-height: 4rem; height: auto; }
.comparison-side .cm-scroller { overflow: auto; }
@media (max-width: 600px) { .comparison-panes--side-by-side { grid-template-columns: 1fr; } }

/* Draft tools are icon controls, with stable hit targets and contextual feedback. */
.conversation-card--composer > [aria-label="Chat input tools"] { padding: 6px 12px 0; gap: 4px !important; }
.conversation-card--composer [aria-label="Chat input tools"] button[title] { display: inline-flex; align-items: center; justify-content: center; width: 28px; height: 28px; padding: 5px; border: 0; border-radius: 6px; background: transparent; color: var(--fg-muted); cursor: pointer; }
.conversation-card--composer [aria-label="Chat input tools"] button[title]:hover,
.conversation-card--composer [aria-label="Chat input tools"] button[aria-pressed="true"] { background: var(--bg-raised); color: var(--fg); }
.conversation-card--composer [aria-label="Chat input tools"] button[title]:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
.conversation-card--composer [aria-label="Chat input tools"] button[title]:disabled { opacity: .45; cursor: default; }
</storycode:entry>

</storycode:doc>
