<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Compose only files, documents and agent panes

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Workspace debugger hosts remain mounted above tab content, so stepping into another file or moving the launch tab cannot destroy its session. Cross-file stop requests open the existing tree entry and queue the adapter line for the mounted editor.

The shell owns layout and commands. Documents remain in the buffer store when
hidden or moved. A new file request or explicit tab selection retires an older
request for the same pane. A completed read may warm the buffer store. Opening
the tab, recording a visit, and revealing a line require the same current
request. A provider result also carries its originating source and caret check
while the destination loads. A successful tab change can detach its origin,
so the destination uses the admitted pane request to reveal the result.
Other panes can finish their own reads independently. Once focus
moves away, their late replies can only update their own tab layout.

Coverage and Git Review keep their own component identities within the
workspace. Scope each model to the workspace path and ID so a refresh of the
same workspace preserves live panel state, while a different checkout with
the same display name gets fresh state. Hold that scope through navigation.

Pane content classifies internal tab drags before embedded text controls can consume their payload. An edge drop invokes docking; the center appends the existing tab to this group without adding a split. The half-pane preview is pointer-transparent and never reflows the content. Recompute the edge at drop time rather than trusting an old hover position.

A context menu stays bound to the selected file even when another tab is
active. Rename and Delete submit resource proposals with the exact source
preimage so review and publication use the same guards as other workspace
changes. A deleted tab with unsaved changes retains its editor under a private
address so Save As can recover the draft without recreating the original file. The Git read can finish independently of the Files listing.

Compact navigation is a view of the split tree. Pane selection still goes
through the owning group, so navigation and close guards use the same state
in both layouts. The Files drawer overlays the workspace without displacing
the current editor. Pinned headers share a fixed region beside the scroller,
which keeps them reachable while revealing the selected unpinned header.

Pane content mounts by group ID. When a split replaces the group's outer
layout node, move its portal host into the new rectangle. The source editor
and a recorded-fence debugger keep their mounted state during the split.
Pane drag targets listen on the physical panel so events from portal content
reach the same drop handling as events over the rest of the panel.

Each tab accepts a drop before itself; the surrounding strip remains the append target. Stop tab-drop bubbling so its parent cannot append the same tab afterward. An absolutely positioned insertion mark does not change tab widths or move editor content. Only layout identities change.

Use the existing Edit menu entries to show the live Problems count and analysis
progress. Keep their views mounted so command-palette requests and background
analysis work while the menu is closed. View reads the active buffer directly
so position and save state follow the editor without a workspace footer.

Open File uses a workspace-relative path. Open Directory uses the desktop host’s
native picker when present. In a browser, the picker browses the server’s tree
and adjusts the folder shown in Files. Only confirmation changes the scope.
New Tab (Ctrl+N or Cmd+N) keeps an unnamed buffer. Save As exclusively creates
a new destination before a hash-checked write. Save All visits each named buffer.
Unnamed drafts ask for a path and failed saves retain their original edits.
Refresh updates the tree and checks the active source. Returning to the app
checks the active source as well. These reads keep the same editor and report
disk divergence when the active editor holds a draft.

The browser may enter this same workspace at `simple.html?path=<encoded-path>`.
Request raw text and the file tree independently. While the tree and guarded
reader resolve the exact file, put the read-only observation in its normal
tab. Reveal its containing folder under the single workspace root in Files;
search and Open Directory still use the same full tree. Refresh updates the
listing while retaining the selected folder identity. A folder menu opens an
anchored name prompt; capture its workspace identity and refuse an obsolete
parent before sending the selected template identifier to the engine. If the initial authority read failed, Refresh completes it
against the same observed buffer, preserving its selection and viewport. A
reply to an older tree request cannot replace the latest tree or authority.
A startup file read applies only while the initial layout is still current, so
a slow request cannot replace a tab the user opened in the meantime.

For a directory launch, use the first successful listing to find the root's
immediate README. A confirmed directory picker searches its own children instead.
Both use the ordinary editor open and yield to newer foreground navigation.
Refresh keeps its role as a tree update after the startup choice is made.

An ordinary source link can be requested while the startup document is
readable and the file listing is still pending. Keep the latest request and
admit it after the listing arrives only if the same workspace, buffer text
and editor interaction still own it.
When Files and the guarded reader deliver readable text first, the same
startup lease owns that buffer until a matching reply confirms the save guard.
Record the provisional owner before activating its tab so a later Refresh can
confirm it without reopening the editor.

A document component belongs to one buffer path. Switching tabs mounts the next component around its already cached editor; it does not reuse React state that still points to the previous file's editor. Without that identity boundary, a queued cross-file reveal can be consumed by the detached old editor before the destination mounts. The cache retains selection and undo when the original tab returns.

Browser source navigation and provider requests translate retained display selection offsets into authored UTF-16 positions. Construction reveals translate the returned authored offset back into the same retained editor; neither operation rewrites source bytes.

Hover explanations use the same workspace-command availability reason that
guards activation. The connection form explains whether a request is already
in flight or the address is still blank. The tooltip layer draws these messages
over the workspace without changing any control’s dimensions.

The browser lets its own origin open an already configured workspace. The
welcome screen appears when that initial lookup fails or a window is opened
explicitly with New Window. That command names a blank launch so it can show
workspace choices without requesting a listing or agent history. A connection
must hold the engine’s window socket before this app mounts the editor. Losing
that socket returns to the same folder choices. Keep the editor mounted behind
Welcome so opening the same session can restore a draft. A failed listing in
an active session leaves the user's source visible.

The right-hand appearance control changes the root color scheme and sends the
same effective mode to attached Qt and WinForms editors. It changes neither
the workspace layout tree nor the retained editor state.

Each document pane reads recorded authorship independently of mounting its editor. The status bar and editor share one reading, and a private draft can continue to edit while the saved-source evidence is unavailable.

A creation button on welcome acquires the same window lease as Open Folder.
Carry the requested action through that connection and consume it after the
file tree establishes workspace authority. In Files, capture the chosen
parent when the user opens the dialog so later navigation cannot retarget it.

<ui:copy id="simple-e8a50a27b2-0">
import { assetUrl, mediaKind } from "../editor/mdLinks";
import { MediaPreview } from "../components/AgentMedia";
import { canAuthorElements, insertDocumentElement } from './ElementAuthoring';
import { useHickLangStatus } from "../editor/hickLang";
import {isAgentTab} from './layout';
import {authoredSource,editorOffset} from './SourceText';
import { SourceTestGutterProvider, SOURCE_TEST_INSPECTION, type SourceTestInspection } from "./SourceTestGutters";
import {SourceCoverageProvider,SOURCE_COVERAGE_INSPECTION} from "./SourceCoverage";
import {SimpleCoverageView} from "./SimpleCoverageView";
import { createPortal } from "react-dom";
import { ContextMenu } from "../components/ContextMenu";
import { TreePrompt } from "../shell/TreePrompt";
import type { FileTemplate } from "../api/types";
import { copyText } from "../shell/treeMenu";
import { fileRenameError } from "../shell/TreeRenameEditor";
import { PerformancePanel, PerformanceTools, usePerformanceToggle } from "../performance/PerformanceTools";
import type {CoverageSourceNavigation} from "../coverage/CoverageSurface";
import { TestSourcesView } from "./TestSourcesView";
import { SourceTemplatesView } from "./SourceTemplatesView";
import type { ScaffoldCatalog, ScaffoldPreview, ScaffoldSpec, ScaffoldStarted, ScaffoldTemplateDetail } from "../api/types";
import type { TestSourcePoint } from "../api/testSources";
import { workspaceCommands, type CommandContext } from "./WorkspaceCommands";
import { SearchEverywhereView } from "./SearchEverywhereView";
import { WorkspaceAnalysis as WorkspaceAnalysisModel } from "./WorkspaceAnalysis";
import { captureSourceNavigationView, focusSourceEditor, onDesktopHistoryRequest, releaseDesktopFocusAnchor, restoreSourceNavigationView, runEditorCommand,
  sourceEditorActivity, sourceEditorPosition, sourceSnippetContext, type SourceNavigationView } from "./Document";
import { WorkspaceChanges, requestWorkspaceChange, requestWorkspaceProposal } from "./WorkspaceChanges";
import { WorkspaceAnalysisView, requestWorkspaceAnalysis } from "./WorkspaceAnalysisView";
import { WorkspaceSearch } from "./WorkspaceSearch";
import {SourceRecoveryView} from "./SourceRecovery";
import {SourceHistoryView} from "./SourceHistoryView";
import {WorkspaceChangeHistory} from "./ChangePlan";
import {captureResourceRoster,resourceLayout,RetainedResourceTabs,retireCopiedBuffer,type ResourceEditorRoute} from "./ResourceEditors";
import {ConstructionReadingView,constructionPointOffset} from "./ConstructionReading";
import {GitAttributionView} from "./GitAttribution";
import {GitHistoryView,type GitHistoryRequest} from "./GitHistory";
import {GitReviewView} from "./GitReview";
import { SimpleLanguages } from "./WorkspaceLanguages";
import { WorkspaceProblems, BuildProblemsProvider, FileProblemNames, FileName, requestProblemNavigation, type BuildProblemsInput } from "./Problems";
import { NavigationTrail, semanticColorSlots, semanticPath, type SemanticLocation } from "./Intelligence";
import { matchesWorkspaceSymbol } from "../lib/workspaceSearch";
import { documentUri } from "../lsp/documentUri";
import { utf16ToPosition } from "../lsp/positions";
import { editorForBuffer } from "./Document";
import { TooltipLayer } from "../components/TooltipLayer";
import { useEffect, useLayoutEffect, useMemo, useRef, useState, useSyncExternalStore, type MouseEvent as ReactMouseEvent } from "react";
import buildStamp from "virtual:hickory-dev-build";
import {EditorRecoveryModel} from "./EditorRecovery";
import {captureEditorRecovery,editorRecoveryLease,restoreEditorRecovery} from "./EditorRecoveryAdapter";
import {EditorRecoveryView,editorRecoveryTransport} from "./EditorRecoveryView";
import { api,request } from "../api/client";
import { AuthorshipLegend, matchesRecordedPrompt, readRecordedAuthorship, useRecordedAuthorship, type RecordedInstructionTrace, type RecordedPrompt } from "../lib/attribution";
import { PlainDebugHosts,hasActivePlainDebugSession,retirePlainDebugIdentity } from "../debug/plainDebugHosts";
import { onOpenLocation, onShowTerminal, revealLine, showTerminalRequest } from "../lib/revealLine";
import type { OpenLocation } from "../lib/revealLine";
import type { FileNode } from "../api/types";
import { Buffer, Buffers, createSourceCopy,adoptCreatedDraft } from "./buffers";
import { RichOwners } from "./RichInline";
import { enterMode, type EnterMode } from "./SmartEnter";
import { Document, semanticQueries, openSemanticQuery, openFind, wordNavigationMode, type WordNavigationMode } from "./Document";
import { Terminal, TerminalSession } from "./Terminal";
import { Agent, AgentHistory, AgentHistoryPane, AgentSession, AgentTabTitle } from "./Agent";
import {AgentProposalReview} from "./AgentProposalView";
import {prepareRecordedPatch,proposalEditorContext,type ProposalSelection,type ReviewRecordedPatch} from "./AgentProposalAdapter";
import { sourceTab, tabIdentity, activate, groups, initialLayout, isGroup, move, remove, split, update, dock, dropEdge, openAdjacent, type Edge, type Axis, type Layout } from "./layout";
import { applyStoredProseFont, ProseFontSetting } from "../components/FeatureSettings";

const editorPaletteKey = "editor.palette";
const editorInlayHintsKey = "editor.inlayHints";
type EditorPaletteFamily = "classic" | "studio";
type NativePaletteBridge = {
  setMarkdownProseFont?: (choice: "serif" | "sans") => void;
  setEditorPalette?: (palette: EditorPaletteFamily, dark: boolean) => void;
  setEditorPaletteWithSemantic?: (palette: EditorPaletteFamily, dark: boolean, semantic: number[]) => void;
};
const host = window as Window & {
  hickoryQtSource?: Promise<NativePaletteBridge | null>;
  hickoryWinFormsSource?: Promise<NativePaletteBridge | null>;
};
const systemDark = window.matchMedia?.("(prefers-color-scheme: dark)");
const appearanceKey = "workspace.appearance";
const appearanceModes = ["system", "light", "dark"] as const;
type WorkspaceAppearance = typeof appearanceModes[number];
const appearanceLabels = { system: "System", light: "Light", dark: "Dark" };
const appearanceListeners = new Set<() => void>();
let editorPalette: EditorPaletteFamily = "classic";
let appearance: WorkspaceAppearance = "system";

function effectiveDark() {
  return appearance === "system" ? systemDark?.matches ?? false : appearance === "dark";
}

function applyEditorPalette(palette: EditorPaletteFamily) {
  editorPalette = palette;
  document.documentElement.dataset.editorPalette = palette;
  const bridge = host.hickoryQtSource ?? host.hickoryWinFormsSource;
  void bridge?.then(native => {
    if (!native) return;
    const dark = effectiveDark();
    if (!native.setEditorPaletteWithSemantic) { native.setEditorPalette?.(editorPalette, dark); return; }
    const sample = document.createElement("span");
    sample.hidden = true;
    document.documentElement.append(sample);
    try {
      const semantic = semanticColorSlots.map(slot => {
        const name = "--editor-" + slot;
        const pair = /^light-dark\(\s*#([0-9a-f]{6}),\s*#([0-9a-f]{6})\s*\)$/i.exec(getComputedStyle(sample).getPropertyValue(name).trim());
        // Qt distributions can ship an engine that recognizes custom properties before light-dark().
        if (pair) return Number.parseInt(pair[dark ? 2 : 1], 16);
        sample.style.color = `var(${name})`;
        const value = /^rgb\((\d+),\s*(\d+),\s*(\d+)\)$/.exec(getComputedStyle(sample).color);
        return value ? Number(value[1]) * 65536 + Number(value[2]) * 256 + Number(value[3]) : -1;
      });
      native.setEditorPaletteWithSemantic(editorPalette, dark, semantic);
    } finally { sample.remove(); }
  })
    .catch(() => { /* CSS still styles the browser fallback. */ });
}

function applyNativeProseFont(choice: "serif" | "sans") {
  const bridge = host.hickoryQtSource ?? host.hickoryWinFormsSource;
  void bridge?.then(native => native?.setMarkdownProseFont?.(choice)).catch(() => {});
}

applyNativeProseFont(applyStoredProseFont());

function applyAppearance(value: string | null) {
  appearance = value === "light" || value === "dark" ? value : "system";
  document.documentElement.dataset.appearance = appearance;
  applyEditorPalette(editorPalette);
  for (const listener of appearanceListeners) listener();
}

try {
  editorPalette = localStorage.getItem(editorPaletteKey) === "studio" ? "studio" : "classic";
  document.documentElement.dataset.editorInlayHints = localStorage.getItem(editorInlayHintsKey) === "off" ? "off" : "on";
  applyAppearance(localStorage.getItem(appearanceKey));
} catch {
  // The workspace can still use the system mode if storage is disabled.
  applyAppearance(null);
}
systemDark?.addEventListener("change", () => {
  if (appearance === "system") applyEditorPalette(editorPalette);
});
window.addEventListener("storage", event => {
  if (event.storageArea === localStorage && (event.key === appearanceKey || event.key === null)) {
    applyAppearance(event.key === null ? null : event.newValue);
  }
});

function subscribeAppearance(listener: () => void) {
  appearanceListeners.add(listener);
  return () => { appearanceListeners.delete(listener); };
}

function AppearanceMenu() {
  const current = useSyncExternalStore(subscribeAppearance, () => appearance);
  const menu = useRef<HTMLDetailsElement>(null);
  return <details ref={menu} className="appearance-menu" onKeyDown={event => {
    if (event.key === "Escape" && event.currentTarget.open) {
      event.currentTarget.open = false;
      event.currentTarget.querySelector("summary")?.focus();
      event.stopPropagation();
    }
  }}>
    <summary title={`Appearance · ${appearanceLabels[current]}`} aria-label="Appearance">
      <span aria-hidden="true">◐</span>
    </summary>
    <div className="menu" role="group" aria-label="Appearance mode">
      {appearanceModes.map(mode => <button key={mode} type="button" aria-pressed={current === mode} onClick={() => {
        applyAppearance(mode);
        try { localStorage.setItem(appearanceKey, mode); }
        catch { /* Retain the choice for the current browser session. */ }
        if (menu.current) {
          menu.current.open = false;
          menu.current.querySelector("summary")?.focus();
        }
      }}>{appearanceLabels[mode]}{current === mode && <span aria-hidden="true">✓</span>}</button>)}
    </div>
  </details>;
}

function EditorSettings() {
  const [error, setError] = useState("");
  const [palette, setPalette] = useState(() => editorPalette);
  const [enter, setEnter] = useState(enterMode);
  const [inlayHints, setInlayHints] = useState(() => document.documentElement.dataset.editorInlayHints !== "off");
  const [modes, setModes] = useState(() => ({ control: wordNavigationMode("control"), alt: wordNavigationMode("alt") }));
  return <fieldset><legend>Editor settings</legend>
    <ProseFontSetting onChange={applyNativeProseFont} />
    <label><input type="checkbox" checked={inlayHints} onChange={event => {
      const enabled = event.target.checked;
      const value = enabled ? "on" : "off";
      try {
        localStorage.setItem(editorInlayHintsKey, value);
        document.documentElement.dataset.editorInlayHints = value;
        setInlayHints(enabled);
        setError("");
      } catch { setError("Cannot save editor settings. Allow local storage in this browser, then try again."); }
    }} /> Show inlay hints</label>
    <label>Color theme<select value={palette} onChange={event => {
      const value = event.target.value === "studio" ? "studio" : "classic";
      try {
        localStorage.setItem(editorPaletteKey, value);
        applyEditorPalette(value);
        setPalette(value);
        setError("");
      } catch {
        setError("Cannot save editor settings. Allow local storage in this browser, then try again.");
      }
    }}><option value="classic">Classic</option><option value="studio">Studio</option></select></label>
    <label>Enter indentation<select aria-label="Enter indentation" value={enter} onChange={event => {
      const value = event.target.value as EnterMode;
      try { localStorage.setItem("editor.enterIndent", value); setEnter(value); setError(""); }
      catch { setError("Cannot save editor settings. Allow local storage in this browser, then try again."); }
    }}><option value="smart">Smart (language rules)</option><option value="copy">Match current line</option><option value="none">None</option></select></label>{(["control", "alt"] as const).map(modifier => <label key={modifier}>
    {modifier === "control" ? "Ctrl" : "Alt/Option"} + Left/Right
    <select aria-label={`${modifier === "control" ? "Ctrl" : "Alt/Option"} + Left/Right`} value={modes[modifier]} onChange={event => {
      const value = event.target.value as WordNavigationMode;
      try { localStorage.setItem(`editor.${modifier}Arrow`, value); setModes(current => ({ ...current, [modifier]: value })); setError(""); }
      catch { setError("Cannot save editor settings. Allow local storage in this browser, then try again."); }
    }}>
      <option value="native">Platform default</option><option value="word">Whole identifier</option><option value="pieces">Word pieces</option>
    </select>
  </label>)}{error && <p role="status">{error}</p>}</fieldset>;
}
type OpenFileOptions = {
  startup?: { observe: (buffer: Buffer) => void; refuse: (message: string) => void };
  current?: () => boolean;
  originCurrent?: () => boolean;
  foregroundOnly?: boolean;
  observed?: Buffer;
  verify?: (buffer: Buffer) => Promise<void>;
};
type OpenedFile = {buffer: Buffer; current: () => boolean};
type NavigationPoint = SemanticLocation & { view?: SourceNavigationView };
const compactViewport = window.matchMedia?.("(max-width: 700px), (hover: none) and (pointer: coarse)");
const desktopLayoutPreference = "hickory.workspace.desktopLayout";
function subscribeCompactViewport(onChange: () => void) {
  compactViewport?.addEventListener("change", onChange);
  return () => compactViewport?.removeEventListener("change", onChange);
}
function desktopLayoutRequested() {
  try { return localStorage.getItem(desktopLayoutPreference) === "true"; }
  catch { return false; }
}

const newFileActions = [
  ["file.new", "New Tab"], ["file.newProject", "New Project…"], ["file.window", "New Window"],
] as const;
type NewFileAction = typeof newFileActions[number][0];

function openBlankWindow() {
  window.open(new URL("/simple.html?blank-window", location.href), "_blank", "noopener");
}

export function App() {
  const [connection, setConnection] = useState<"opening" | "welcome" | "opened">(() =>
    new URLSearchParams(location.search).has("blank-window") ? "welcome" : "opening");
  const [failure, setFailure] = useState("");
  const [mounted, setMounted] = useState(false);
  const claim = useRef<WebSocket | null>(null);
  const workspaceEpoch = useRef<string | null>(null);

  async function connect() {
    if (claim.current) return null;
    setFailure("");
    const url = new URL("/api/simple-window", location.href);
    url.protocol = url.protocol === "https:" ? "wss:" : "ws:";
    const socket = new WebSocket(url);
    claim.current = socket;
    return new Promise<string | null>(resolve => {
      let admitted = false;
      const timer = window.setTimeout(() => socket.close(), 5000);
      socket.addEventListener("message", event => {
        if (claim.current !== socket || admitted) return;
        const epoch = typeof event.data === "string" && event.data.startsWith("opened:")
          ? event.data.slice("opened:".length) : "";
        if (epoch && (!workspaceEpoch.current || workspaceEpoch.current === epoch)) {
          clearTimeout(timer);
          admitted = true;
          workspaceEpoch.current = epoch;
          const address = new URL(location.href);
          if (address.searchParams.has("blank-window")) {
            address.searchParams.delete("blank-window");
            history.replaceState(history.state, "", address);
          }
          setMounted(true);
          setConnection("opened");
          resolve(null);
          return;
        }
        const message = event.data === "already-open" ? "That workspace is already open in another window." :
          "This folder is no longer available in this session. Open it in a new window.";
        claim.current = null;
        setFailure(message);
        setConnection("welcome");
        resolve(message);
        socket.close();
      });
      socket.addEventListener("close", () => {
        clearTimeout(timer);
        if (claim.current !== socket) { resolve(null); return; }
        claim.current = null;
        const message = admitted ? "The folder closed. Open it again to continue." :
          "Could not open the folder. Try again or choose a remote folder.";
        setFailure(message);
        setConnection("welcome");
        resolve(message);
      }, {once: true});
    });
  }

  useEffect(() => {
    if (connection === "opening") void connect();
    return () => {
      const socket = claim.current;
      claim.current = null;
      socket?.close();
    };
  }, []);

  return <>
    {mounted && <div hidden={connection !== "opened"} ref={element => { if (element) element.inert = connection !== "opened"; }}>
      <WorkspaceApp connected={connection === "opened"}
        initialAction={new URLSearchParams(location.search).get("new") as NewFileAction | null}
        sendDecision={change => reviewOnWorkspaceWindow(claim.current, change)} />
    </div>}
    {connection === "opening" && <main className="workspace-welcome"><p role="status">Opening folder…</p></main>}
    {connection === "welcome" && <WorkspaceWelcome initialError={failure} retry={connect} />}
  </>;
}

export function WorkspaceApp({ connected = true, sendDecision, initialAction }: {
  connected?: boolean;
  initialAction?: NewFileAction | null;
  sendDecision?: (change: DecisionCommand) => Promise<void>;
}) {
  const connectedNow = useRef(connected);
  connectedNow.current = connected;
  const [layout, setLayout] = useState<Layout>(() => initialLayout(true));
  const narrow = useSyncExternalStore(subscribeCompactViewport, () => compactViewport?.matches ?? false);
  const [desktopLayout, setDesktopLayout] = useState(desktopLayoutRequested);
  const offersCompactLayout = narrow && !("hickoryDesktopFolderPicker" in window);
  const compact = offersCompactLayout && !desktopLayout;
  const [drawerOpen, setDrawerOpen] = useState(false);
  const filesButton = useRef<HTMLButtonElement>(null);
  const drawerClose = useRef<HTMLButtonElement>(null);
  const [pins, setPins] = useState<ReadonlySet<string>>(() => new Set());
  function togglePin(tab: string) {
    setPins(current => {
      const next = new Set(current);
      if (!next.delete(tab)) next.add(tab);
      return next;
    });
  }
  function toggleDesktopLayout() {
    const next = !desktopLayout;
    setDesktopLayout(next);
    try { localStorage.setItem(desktopLayoutPreference, String(next)); } catch { /* apply for this window */ }
  }
  function dismissFiles(restoreFocus = true) {
    setDrawerOpen(false);
    if (restoreFocus) filesButton.current?.focus();
  }
  useEffect(() => {
    if (!compact) setDrawerOpen(false);
    else if (drawerOpen) drawerClose.current?.focus();
  }, [compact, drawerOpen]);
  const [hiddenFilesPane, setHiddenFilesPane] = useState<string | null>(null);
  const paneHosts = useRef(new Map<string, HTMLDivElement>());
  function paneHost(group: string): HTMLDivElement {
    let host = paneHosts.current.get(group);
    if (!host) {
      host = document.createElement("div");
      host.style.display = "contents";
      paneHosts.current.set(group, host);
    }
    return host;
  }
  useLayoutEffect(() => {
    const live = new Set(groups(layout).map(group => group.id));
    for (const id of paneHosts.current.keys()) {
      if (!live.has(id)) paneHosts.current.delete(id);
    }
  }, [layout]);

  const liveLayout=useRef(layout);liveLayout.current=layout;
  const [focused, updateFocused] = useState("document-group");
  const [terminal] = useState(() => new TerminalSession());
  const [debugTerminal] = useState(() => new TerminalSession());
  const [filesFolder, setFilesFolder] = useState("");
  const [directoryPicker, setDirectoryPicker] = useState<string | null>(null);
  const [workspaceFiles, setWorkspaceFiles] = useState<FileNode[]>([]);
  const [fileTemplates, setFileTemplates] = useState<FileTemplate[]>([]);
  const [folderCreate, setFolderCreate] = useState<{scope: string; workspace: string; folder: string; kind: "create" | "mkdir"; template?: FileTemplate; x: number; y: number; opener: HTMLElement}>();
  const [folderCreateError, setFolderCreateError] = useState("");
  const liveFiles = useRef(workspaceFiles);
  liveFiles.current = workspaceFiles;
  const [coverageMeasure, setCoverageMeasure] = useState<CoverageMeasure>("requirements");
  const [coverageVisit, setCoverageVisit] = useState("");
  const [workspaceCoverage, setWorkspaceCoverage] = useState<{ mount: string; graph?: CoverageGraph }>();
  const [notice, setNotice] = useState("");
  const [analysis] = useState(() => new WorkspaceAnalysisModel());
  const [coverageRequest, setCoverageRequest] = useState<{ scope: string; target?: ProjectCoverageTarget; opener?: HTMLButtonElement | null } | null>(null);
  const [showTests,setShowTests]=useState(false);
  const [performanceScope, setPerformanceScope] = useState<string | null>(null);
  const [newProject, setNewProject] = useState<{scope: string; folder: string} | null>(null);
  const startupAction = useRef(initialAction);
  const [scaffoldSessions, setScaffoldSessions] = useState<{id: string; scope: string}[]>([]);
  const [showTemplates,setShowTemplates]=useState(false);
  const [showRecovery,setShowRecovery]=useState(false);
  const [showEditorRecovery,setShowEditorRecovery]=useState(false);
  const [showConstruction,setShowConstruction]=useState(false);
  const [showAgentProposals,setShowAgentProposals]=useState(false);
  const [proposalSelection, setProposalSelection] = useState<ProposalSelection | null>(null);
  const proposalRequest = useRef(0);
  const [showReview,setShowReview]=useState(false);
  const [commitPane, setCommitPane] = useState<HTMLDivElement | null>(null);
  const [attributionPath,setAttributionPath]=useState<string|null>(null);
  const [showSourceHistory,setShowSourceHistory]=useState(false);
  const [showHistory,setShowHistory]=useState(false),[historyRequest,setHistoryRequest]=useState<GitHistoryRequest>({kind:'log',path:null});
  const [testInspection,setTestInspection]=useState<SourceTestInspection|null>(null);
  const [workspaceRoot,setWorkspaceRoot]=useState("");
  const [workspaceLookup, setWorkspaceLookup] = useState<"opening" | "welcome" | "opened">("opening");
  const [requestedPath] = useState(() => new URLSearchParams(window.location.search).get("path"));
  const workspaceIdentity=useRef(workspaceRoot);workspaceIdentity.current=workspaceRoot;
  const [showEverywhere, setShowEverywhere] = useState(false);
  const [profileMemberSearch, setProfileMemberSearch] = useState<{ name: string; scope: string } | null>(null);
  const [showProblems, setShowProblems] = useState(false);
  const [fileMenu, setFileMenu] = useState<{scope: string; file: FileNode; tab?: string; x: number; y: number; opener: HTMLElement}>();
  const [fileRename, setFileRename] = useState<{scope: string; file: FileNode}>();
  const [gitFiles, setGitFiles] = useState<{scope: string; paths: ReadonlySet<string>}>();
  const [buildProblems, setBuildProblems] = useState<BuildProblemsInput>();
  const [showWorkspaceSearch, setShowWorkspaceSearch] = useState(false);
  const [, refreshTrail] = useState(0);
  const [status, setStatus] = useState("Choose a file");
  const [, refresh] = useState(0);
  const [changeHistory]=useState(()=>new WorkspaceChangeHistory());
  const [buffers] = useState(() => new Buffers(() => refresh(value => value + 1)));
  const trail = useMemo(() => new NavigationTrail<NavigationPoint>(), [buffers.workspace, buffers.workspaceId]);
  const coverageMount = JSON.stringify([buffers.workspace, buffers.workspaceId]);
  const coverageTree = useMemo(() => workspaceCoverage?.mount === coverageMount
    ? projectCoverage(workspaceCoverage.graph, coverageMeasure).tree : new Map<string, number>(),
    [workspaceCoverage, coverageMount, coverageMeasure]);
  const overlayWorkspace = () => JSON.stringify([buffers.workspace || workspaceIdentity.current, buffers.workspaceId]);
  const overlayScope = overlayWorkspace();
  useEffect(() => { setDirectoryPicker(null); setPerformanceScope(null); }, [connected, overlayScope]);
  // Learning initial workspace authority attaches capabilities to the existing
  // composers. Only a confirmed workspace change replaces their sessions.
  const agentOwner = useRef<{root: string; id: string; session: AgentSession} | null>(null);
  const agentRoot = buffers.workspace, agentWorkspace = buffers.workspaceId;
  if (!agentOwner.current || (agentOwner.current.root && agentRoot && agentOwner.current.root !== agentRoot)
      || (agentOwner.current.id && agentWorkspace && agentOwner.current.id !== agentWorkspace)) {
    agentOwner.current = {root: agentRoot, id: agentWorkspace, session: new AgentSession()};
  } else {
    if (agentRoot) agentOwner.current.root = agentRoot;
    if (agentWorkspace) agentOwner.current.id = agentWorkspace;
  }
  const owner = agentOwner.current, agent = owner.session;
  const agentCurrent = () => connectedNow.current && agentOwner.current === owner;
  const overlayCurrent = () => connectedNow.current && overlayWorkspace() === overlayScope;
  function openProject(folder: string) {
    if (overlayCurrent() && (folder === "" || findPath(folder)?.dir)) {
      setNewProject({scope: overlayScope, folder});
    }
  }
  useEffect(() => {
    if (!connected || !buffers.workspaceId) return;
    let stopped = false, reading = false;
    let timer: ReturnType<typeof setTimeout>;
    async function read() {
      if (stopped || reading || document.hidden) return;
      reading = true;
      clearTimeout(timer);
      try {
        const result = await api.gitChanges();
        if (!stopped && overlayCurrent()) {
          const paths = new Set(result.files.map(file => file.path));
          setGitFiles(previous => previous?.scope === overlayScope && previous.paths.size === paths.size &&
            [...paths].every(path => previous.paths.has(path)) ? previous : {scope: overlayScope, paths});
        }
      } catch {
        if (!stopped && overlayCurrent()) setGitFiles(undefined);
      } finally {
        reading = false;
        if (!stopped) timer = setTimeout(read, 5000);
      }
    }
    void read();
    window.addEventListener("focus", read);
    document.addEventListener("visibilitychange", read);
    return () => {
      stopped = true;
      clearTimeout(timer);
      window.removeEventListener("focus", read);
      document.removeEventListener("visibilitychange", read);
    };
  }, [connected, overlayScope, workspaceFiles]);

  const searchProfileMember = (name: string) => {
    if (!overlayCurrent()) return;
    setProfileMemberSearch({ name, scope: overlayScope });
    setShowEverywhere(true);
  };
  const performanceOpen = performanceScope === overlayScope && overlayCurrent();
  const togglePerformance = usePerformanceToggle(
    performanceOpen, open => setPerformanceScope(open ? overlayScope : null),
    null, !overlayCurrent(), overlayScope,
  );
  useEffect(() => {
    const pending = scaffoldSessions.filter(session => session.scope === overlayScope);
    if (!pending.length) return;
    let active = true;
    let timer: ReturnType<typeof setTimeout>;
    async function readResults() {
      const results = await Promise.all(pending.map(async ({id}) => ({
        id, state: await api.scaffoldResult(id).then(result => result.state, () => "unavailable"),
      })));
      if (!active || !overlayCurrent()) return;
      const completed = new Set(results.filter(result => result.state !== "running").map(result => result.id));
      if (!completed.size) {
        timer = setTimeout(() => void readResults(), 750);
        return;
      }
      if (results.some(result => result.state === "committed")) void loadFiles();
      if (results.some(result => result.state === "unavailable")) setNotice("Could not read a project creation result. See Terminal.");
      setScaffoldSessions(previous => previous.filter(session =>
        session.scope !== overlayScope || !completed.has(session.id)));
    }
    timer = setTimeout(() => void readResults(), 750);
    return () => { active = false; clearTimeout(timer); };
  }, [scaffoldSessions, overlayScope]);
  agent.workspaceCurrent = agentCurrent;
  const conversations = useMemo(() => {
    const sessions = new Map<string, AgentSession>([['agent', agent]]);
    // A retained layout address never aliases another conversation after the
    // workspace authority changes. Reinitialize each route as a separate draft.
    for (const group of groups(layout)) for (const address of group.tabs) {
      if (isAgentTab(address) && !sessions.has(address)) {
        const session = new AgentSession(); session.selection = {id: null}; sessions.set(address, session);
      }
    }
    return sessions;
  }, [agent]);
  const [, refreshConversations] = useState(0);
  for (const session of conversations.values()) {
    session.workspaceCurrent = agentCurrent;
    if (session !== agent) session.captureContext = () => agent.captureContext?.()!;
  }
  function openConversation(id: string | null = null, fork?: 'user' | 'assistant', origin: AgentSession = agent) {
    if (id && !fork) {
      const existing = [...conversations].find(([address, session]) =>
        (address !== "agent" || groups(liveLayout.current).some(group => group.tabs.includes(address))) && session.sameConversation(id));
      if (existing) { openTab(existing[0]); return; }
    }
    const session = new AgentSession();
    session.openedTip = id;
    session.setTurns(origin.turns);
    session.messageForks = origin.messageForks;
    session.selection = {id, fork};
    if (!fork) session.conversationKey = origin.turns.find(turn => turn.id === id)?.session;
    if (fork && id) {
      const turn = origin.turns.find(row => row.id === id);
      if (!turn || fork === 'assistant' && turn.answer == null) return;
      session.branchEdit = {turn: id, side: fork, source: fork === 'user' ? turn.prompt : turn.answer!, request: crypto.randomUUID().replaceAll('-', '')};
      session.prompt = session.branchEdit.source;
      if (fork === 'user') session.selection = {id: turn.parent_id, ...(turn.parent_is_user ? {fork: 'user' as const} : turn.parent_id && origin.turns.find(row => row.id === turn.parent_id)?.answer != null ? {fork: 'assistant' as const} : {})};
    }
    session.provider = origin.provider; session.model = origin.model; session.effort = origin.effort;
    const address = '\0agent:' + crypto.randomUUID();
    conversations.set(address, session);
    refreshConversations(value => value + 1);
    openTab(address);
  }
  const requested = useRef(new Map<string, {path: string}>());
  const filesGeneration = useRef(0);
  const listingFailure = useRef<string | null>(null);
  const [filesReading, setFilesReading] = useState<"idle" | "refreshing" | "failed">("idle");
  const acceptStartupFiles = useRef<((response: Awaited<ReturnType<typeof api.files>>) => void) | null>(null);
  const pendingLinkLookup = useRef(0);
  const pendingStartupLocation = useRef<{
    location: OpenLocation;
    origin: Buffer;
    text: string;
    interaction: number;
    workspace: string | null;
  } | null>(null);
  const [retainedTabs]=useState(()=>new RetainedResourceTabs());
  const recoveryFocus=useRef(focused), focusEpoch=useRef(0);
  function setFocused(group: string) {
    if (recoveryFocus.current !== group) {
      recoveryFocus.current = group;
      focusEpoch.current++;
    }
    updateFocused(group);
  }
  const editorRecovery=useMemo(()=>new EditorRecoveryModel(editorRecoveryTransport),[buffers.workspaceId,buffers.workspace]);
  useEffect(()=>{let living=true;const workspace=buffers.workspaceId,namespace=buffers.workspace;const current=()=>living&&buffers.workspaceId===workspace&&buffers.workspace===namespace;const timer=window.setInterval(()=>{if(!current()||!workspace||!namespace)return;try{const snapshot=captureEditorRecovery(buffers,liveLayout.current,recoveryFocus.current,retainedTabs.buffers.values(),tab=>{const id=tabIdentity(tab);return id.kind==='source'?(retainedTabs.buffers.get(id.key)??buffers.values.get(id.key)):undefined;});void editorRecovery.checkpoint(workspace,namespace,snapshot,current);}catch(e){editorRecovery.notice=String(e);}},1500);return()=>{living=false;window.clearInterval(timer);};},[buffers,editorRecovery,retainedTabs]);

  const bufferForTab=(tab:string)=>{const identity=tabIdentity(tab);return identity.kind==='source'?(retainedTabs.buffers.get(identity.key)??buffers.values.get(identity.key)):undefined;};
  const tabRoutes=(routes:ResourceEditorRoute<Buffer>[])=>retainedTabs.routes(routes, source => source.dirty || hasActivePlainDebugSession(source)).map(route=>({...route,from:route.from===null?null:sourceTab(route.from),to:route.to===null?null:sourceTab(route.to)}));
  const resourcePlacements=useRef(new Map<Buffer,{group:string;index:number;active:boolean}>());
  function newTab() {
    const path = `Untitled-${crypto.randomUUID()}`;
    const draft=new Buffer({ name: `Untitled ${[...buffers.values.values()].filter(value=>value.isUntitledDraft).length + 1}`, path, dir: false }, "", "", () => refresh(value => value + 1));draft.isUntitledDraft=true;buffers.values.set(path,draft);
    openTab(sourceTab(path));
  }
  function findPath(path: string, nodes = workspaceFiles): FileNode | undefined {
    for (const node of nodes) { if (node.path === path) return node; const found = findPath(path, node.children ?? []); if (found) return found; }
  }
  function showContainingFolder(path: string) {
    setFilesFolder(path.slice(0, Math.max(0, path.lastIndexOf("/"))));
  }
  async function openPath() {
    const path = window.prompt("Open File — path in this workspace");
    if (path === null) return;
    const node = findPath(path);
    if (!node || node.dir) { setNotice("Path not found. Refresh and choose a path in this workspace."); return; }
    showContainingFolder(node.path);
    await openFileVisit(node);
  }
  function openDirectory() {
    if (!connected || openDesktopDirectory()) return;
    setDirectoryPicker(findPath(filesFolder)?.dir ? filesFolder : "");
  }
  function openFolderReadme(children: FileNode[], current: () => boolean) {
    const readme = children.find(file => !file.dir && file.name === "README.md");
    if (readme) void open(readme, {current, foregroundOnly: true});
  }
  async function saveAs(source = buffer) {
    if (!source || source.saving) return;
    const path = window.prompt("Save As — new path in this workspace", source.isUntitledDraft ? "" : source.file.path);
    if (!path) return;
    if (path === source.file.path) { if(source.resourceDeleted)setNotice("This source was deleted. Choose a new unused path to save its retained text.");else await source.save(); return; }
    const text = source.text,editor=editorForBuffer(source),interaction=editor?.interaction,placement=liveLayout.current;
    const current=()=>liveLayout.current===placement&&!!editor&&editorForBuffer(source)===editor&&editor.view.dom.isConnected&&!editor.view.composing&&editor.interaction===interaction&&authoredSource(editor.view.state)===text;
    source.saving = true; source.publish();
    try {
      const copy=await createSourceCopy(buffers,source,path,request,current);
      if((source.resourceDeleted||source.isUntitledDraft)&&!hasActivePlainDebugSession(source)){
        const tabs=groups(liveLayout.current).flatMap(group=>group.tabs).filter(tab=>bufferForTab(tab)===source);
        adoptCreatedDraft(buffers,source,copy,current);retirePlainDebugIdentity(source);retainedTabs.retire(source);
        const routes=tabs.map(from=>({identity:source.sourceId,from,to:sourceTab(source.file.path),before:text,after:text,editor:source}));
        requested.current.clear();const next=resourceLayout(liveLayout.current,routes,resourcePlacements.current);liveLayout.current=next;setLayout(next);await open(source.file);
      }else{
        await open(copy.file);
        if(source.resourceDeleted||source.isUntitledDraft){retainedTabs.noteCopy(source,text);setNotice("Copy saved. The original launch source remains readable until its debugger closes.");}
      }
      void loadFiles();

    } catch (error) { setNotice(`${String(error)} Original edits and the exact copy request are retained. Inspect local history before changing the destination; retry only while the captured editors remain current.`); }
    finally { source.saving = false; source.publish(); refresh(value => value + 1); }
  }
  async function saveCurrent() { if (buffer?.isUntitledDraft||buffer?.resourceDeleted) await saveAs(); else await buffer?.save(); }
  async function saveAll() {
    for (const item of [...buffers.values.values()]) {
      if (item.isUntitledDraft) { if (item.dirty) await saveAs(item); }
      else await item.save();
    }
  }
  async function loadFiles() {
    const ticket = ++filesGeneration.current;
    setFilesReading("refreshing");
    try {
      const response = await api.files();
      if (ticket !== filesGeneration.current) return;
      if (typeof response.root !== "string" || !Array.isArray(response.tree)) {
        throw new Error("The server did not return a Hickory workspace.");
      }
      setWorkspaceLookup("opened");
      const previousFailure = listingFailure.current;
      if (previousFailure) setNotice(current => current === previousFailure ? "" : current);
      listingFailure.current = null;
      setFilesReading("idle");
      buffers.workspace = response.root_path ?? "";
      buffers.workspaceId = response.workspace_id ?? "";
      setWorkspaceFiles(response.tree);
      setFileTemplates(response.file_templates ?? []);
      setWorkspaceRoot(response.root);
      setStatus(response.root);
      acceptStartupFiles.current?.(response);
    } catch (error) {
      if (ticket !== filesGeneration.current) return;
      listingFailure.current = `${String(error)} Check the Hickory backend and choose File → Refresh.`;
      setFilesReading("failed");
      setNotice(listingFailure.current);
      setWorkspaceLookup(current => current === "opened" ? current : "welcome");
    }
  }
  useEffect(() => {
    const path = requestedPath;
    const initial = liveLayout.current;
    let attached = true;
    let resolved = false;
    let authorityFailure: string | null = null;
    let observed: Buffer | undefined;
    const current = () => {
      const held = observed;
      return attached && !resolved && (liveLayout.current === initial || !!held
        && buffers.values.get(held.file.path) === held
        && groups(liveLayout.current).some(group => group.id === "document-group" && group.active === sourceTab(held.file.path)));
    };
    const reportAuthorityFailure = (message: string) => {
      authorityFailure = `${message} Choose File → Refresh to check ownership again.`;
      setNotice(authorityFailure);
    };
    if (path && mediaKind(path)) {
      showContainingFolder(path);
    }
    if (path && !mediaKind(path)) void api.startupSource(path).then(snapshot => {
      if (!current() || snapshot?.version !== 1 || snapshot.path !== path || typeof snapshot.content !== "string" || !snapshot.root_path) return;
      const preview = buffers.observeStartup(snapshot);
      if (preview) {
        observed = preview;
        showContainingFolder(path);
        void open(preview.file, {current, observed: preview});
      }
    }).catch(() => { /* The authoritative tree reader can still open this file. */ });
    // Refresh uses the same lease after an unavailable listing or guarded
    // read. Promote the mounted owner without activating its tab again.
    acceptStartupFiles.current = response => {
      if (!current()) return;
      if (path === null) {
        resolved = true;
        if (!startupAction.current) {
          openFolderReadme(response.tree, () => attached && connectedNow.current && liveLayout.current === initial);
        }
        return;
      }
      const file = findPath(path, response.tree);
      if (!file || file.dir) { setNotice(`Requested file ${path || "(empty path)"} is unavailable. Choose a file from the workspace tree.`); return; }
      if (observed) {
        void buffers.open(file).then(() => {
          if (!current()) return;
          resolved = true;
          if (authorityFailure) setNotice(notice => notice === authorityFailure ? "" : notice);
        }, error => {
          if (!current()) return;
          reportAuthorityFailure(String(error));
        });
      } else {
        showContainingFolder(file.path);
        if (mediaKind(file.path)) {
          void openFileVisit(file, {current});
          resolved = true;
          return;
        }
        void open(file, {current, startup: {
          observe: owner => {
            if (owner.startupWorkspace === undefined) return;
            observed = owner;
            if (owner.saveGuardReason) reportAuthorityFailure(owner.saveGuardReason);
          },
          refuse: reportAuthorityFailure,
        }});
      }
    };
    void loadFiles();
    return () => { attached = false; filesGeneration.current++; acceptStartupFiles.current = null; };
  }, []);
  useEffect(() => {
    const warn = (event: BeforeUnloadEvent) => { if ([...conversations.values()].some(session => session.prompt.length > 0 || session.running) || buffers.hasUnsavedChanges) event.preventDefault(); };
    window.addEventListener("beforeunload", warn); return () => window.removeEventListener("beforeunload", warn);
  }, [buffers, agent, terminal]);
  const currentGroup = groups(layout).find(group => group.id === focused) ?? groups(layout)[0];
  const active = currentGroup.active;
  const buffer = active ? bufferForTab(active) : undefined;
  const elementParserReady = useHickLangStatus() === "ready";
  async function refreshCurrentSource() {
    if (!buffer) return;
    const current = () => {
      const group = groups(liveLayout.current).find(item => item.id === recoveryFocus.current);
      return !!group?.active && bufferForTab(group.active) === buffer && !editorForBuffer(buffer)?.view.composing;
    };
    if (!current()) return;
    const message = await buffers.refreshSavedSource(buffer, current);
    if (message && current()) setStatus(message);
  }
  useEffect(() => {
    const refresh = () => { void refreshCurrentSource(); };
    window.addEventListener("focus", refresh);
    return () => window.removeEventListener("focus", refresh);
  }, [buffer, buffers]);
  agent.captureContext=()=>proposalEditorContext(buffers,buffer);
  function openAgentProposals(selection: ProposalSelection | null = null) {
    proposalRequest.current++;
    setProposalSelection(selection);
    setShowAgentProposals(true);
  }
  const reviewRecordedPatch: ReviewRecordedPatch = async (turn, fence, alive) => {
    const ticket = ++proposalRequest.current;
    const current = () => ticket === proposalRequest.current && alive();
    const selection = await prepareRecordedPatch(buffers, turn, fence, current, buffer);
    if (current()) openAgentProposals(selection);
  };
  async function openTerminal() { openTab("terminal"); await terminal.open(); }
  function activateTab(group: string, tab: string) {
    requested.current.delete(group);
    setLayout(current => activate(current, group, tab));
    setFocused(group);
  }
  function openTab(tab: string) {
    if (compact && tab === "files") { setDrawerOpen(true); return; }
    if (tab === "files" || tab === "agent-history") setHiddenFilesPane(null);
    const panes = groups(liveLayout.current);
    const owner = panes.find(group => group.tabs.includes(tab));
    const sidebar = (group: typeof currentGroup) => group.tabs.includes("files") || group.tabs.includes("agent-history");
    const fallback = tab === "agent-history" ? panes.find(sidebar) ?? panes[0]
      : isAgentTab(tab) && sidebar(currentGroup) ? panes.find(group => !sidebar(group)) : undefined;
    activateTab(owner?.id ?? fallback?.id ?? currentGroup.id, tab);
  }
  function openCommitPane() {
    setShowReview(false);
    setShowHistory(false);
    setAttributionPath(null);
    const current = liveLayout.current;
    const panes = groups(current);
    const existing = panes.find(group => group.tabs.includes("commit"));
    if (existing) {
      activateTab(existing.id, "commit");
      return;
    }
    const separate = panes.filter(group => !group.tabs.includes("files") && !group.tabs.includes("agent-history") && !(group.tabs.length === 1 && group.tabs[0] === "commit"));
    const anchor = separate.find(group => group.id === focused) ?? separate[0] ?? currentGroup;
    const destination = crypto.randomUUID();
    setLayout(activate(split(current, anchor.id, "vertical", destination), destination, "commit"));
    setFocused(destination);
  }
  function placeDebugTerminal(sourcePath?: string, sourceGroup?: string) {
    const tab = "debug-terminal";
    const current = liveLayout.current;
    const panes = groups(current);
    const anchor = panes.find(pane => pane.id === sourceGroup)
      ?? (sourcePath && panes.find(pane => pane.tabs.some(address =>
        address === sourceTab(sourcePath) || bufferForTab(address)?.file.path === sourcePath)));
    const placement = anchor && openAdjacent(current, tab, anchor.id, "bottom", crypto.randomUUID());
    if (placement) {
      const next = groups(placement.layout);
      for (const id of requested.current.keys()) {
        if (id === placement.group || !next.some(pane => pane.id === id && pane.active === panes.find(old => old.id === id)?.active)) {
          requested.current.delete(id);
        }
      }
      liveLayout.current = placement.layout;
      setLayout(placement.layout);
      setFocused(placement.group);
      return;
    }
    const existing = panes.find(pane => pane.tabs.includes(tab));
    const documents = panes.filter(pane => !pane.tabs.includes("files") && !pane.tabs.includes("agent-history"));
    activateTab((existing ?? documents.find(pane => pane.id === recoveryFocus.current) ?? documents[0] ?? currentGroup).id, tab);
  }

  useEffect(() => onShowTerminal(({ id, kind, browserOnListen, sourcePath, sourceGroup }) => {
    if (!/^term-[0-9a-f]{32}$/.test(id)) return;
    const debug = kind === "debug";
    const session = debug ? debugTerminal : terminal;
    session.id = id;
    session.browserOnListen = browserOnListen;
    session.error = "";
    session.publish();
    if (debug) placeDebugTerminal(sourcePath, sourceGroup);
    else openTab("terminal");
  }), [terminal, debugTerminal, currentGroup.id, hiddenFilesPane, compact]);
  async function open(file: FileNode, {current: isCurrent = () => true, originCurrent = () => true, foregroundOnly = false, observed, verify, startup}: OpenFileOptions = {}): Promise<OpenedFile | null> {
    if (!isCurrent() || !originCurrent()) return null;
    const path = file.path, tab = sourceTab(path), panes = groups(liveLayout.current);
    const documents = panes.filter(group => !group.tabs.includes("files") && !group.tabs.includes("agent-history") && !(group.tabs.length === 1 && group.tabs[0] === "commit"));
    const target = panes.find(group => group.tabs.includes(tab))?.id
      ?? documents.find(group => group.id === focused)?.id
      ?? documents[0]?.id ?? currentGroup.id;
    const ticket = {path};
    const namespace = buffers.workspace, workspace = buffers.workspaceId;
    const pending = () => {
      if (requested.current.get(target) !== ticket || !isCurrent()
        || (foregroundOnly && !foreground())
        || !observed && (buffers.workspace !== namespace || buffers.workspaceId !== workspace)) return false;
      const live = groups(liveLayout.current);
      const owner = live.find(group => group.tabs.includes(tab));
      return owner ? owner.id === target : live.some(group => group.id === target);
    };
    requested.current.set(target, ticket);
    setFocused(target);
    const focus = focusEpoch.current;
    const foreground = () => recoveryFocus.current === target && focusEpoch.current === focus;
    try {
      const owner = observed ?? await buffers.open(file, startup !== undefined);
      if (!pending() || !originCurrent()) return null;
      const revision = owner.sourceRevision;
      if (verify) await verify(owner);
      const admitted = () => pending() && buffers.values.get(path) === owner
        && owner.file.path === path && (!verify || owner.sourceRevision === revision);
      // Admit the origin before handing the reveal to its destination.
      if (!admitted() || !originCurrent()) return null;
      startup?.observe(owner);
      // Releasing a native pane may briefly return focus to the WebView.
      // Clear its old focus anchor before replacing that pane.
      if (buffer && owner !== buffer && foreground()) releaseDesktopFocusAnchor(buffer);
      setLayout(layout => admitted() ? activate(layout, target, tab) : layout);
      const current = () => admitted() && foreground();
      if (current()) setStatus(status => current() ? owner.file.generated_by ? "Generated file · read-only" : path : status);
      return {buffer: owner, current};
    } catch (error) {
      if (!pending() || !foreground() || !originCurrent()) return null;
      if (verify) throw error;
      if (startup) startup.refuse(String(error));
      else setNotice(notice => pending() && foreground() && originCurrent() ? `${String(error)} Refresh files and try opening ${path} again.` : notice);
      return null;
    }
  }
  function currentLocation(): NavigationPoint | null {
    const start = buffer && sourceEditorPosition(buffer);
    if (!buffer || !start) return null;
    return { uri: documentUri(buffer.file.path), range: { start, end: start }, view: captureSourceNavigationView(buffer) };
  }
  function captureProblemOrigin() {
    const focus = focusEpoch.current, layout = liveLayout.current;
    const activity = buffer && sourceEditorActivity(buffer), interaction = activity?.interaction;
    const revision = buffer?.sourceRevision;
    const editorCurrent = () => liveLayout.current === layout && buffer?.sourceRevision === revision
      && (buffer && sourceEditorActivity(buffer)) === activity && activity?.interaction === interaction;
    return {current: () => focusEpoch.current === focus && editorCurrent(), editorCurrent};
  }
  async function revealBuildProblem(path: string, line: number, character: number, source: string,
    current: () => boolean, originCurrent: () => boolean, selectionEnd?: {line: number; character: number},
  ) {
    const file = findPath(path);
    if (!file || file.dir) return false;
    return openLine(file, line, character, { current, originCurrent, foregroundOnly: true, verify: async target => {
      if (target.text !== source || target.dirty || target.saving || target.resourceDeleted) {
        throw new Error("Build source changed. Run the build again for a current location.");
      }
    } }, selectionEnd);
  }
  function recordVisit(departed: NavigationPoint | null, path: string, start: {line: number; character: number}) {
    trail.record(departed, {uri: documentUri(path), range: {start, end: start}});
    refreshTrail(value => value + 1);
  }
  function revealVisit(opened: OpenedFile, departed: NavigationPoint | null, line: number, character?: number, record = true,
    selectionEnd?: {line: number; character: number}) {
    if (!opened.current()) return;
    const {text: source, file: {path}} = opened.buffer;
    if (record) recordVisit(departed, path, {line: line - 1, character: character ?? 0});
    revealLine(path, line, character, {source, current: opened.current, selectionEnd});
  }
  async function openLine(file: FileNode, line: number, character: number, options: OpenFileOptions,
    selectionEnd?: {line: number; character: number}) {
    const departed = currentLocation(), opened = await open(file, options);
    if (!opened?.current()) return false;
    revealVisit(opened, departed, line, character, true, selectionEnd);
    return true;
  }
  // Admit the recorded source before changing the trail. The mounted pane
  // advances Back or Forward only after delivering the point or exact view.
  async function navigateHistory(direction: -1 | 1) {
    const move = trail.prepareStep(direction, currentLocation());
    if (!move) return;
    const { location } = move, path = semanticPath(location.uri);
    const file = path && (buffers.values.get(path)?.file ?? findPath(path));
    if (!file || file.dir) { setNotice("The recorded source is no longer available."); return; }
    const original = captureProblemOrigin();
    const saved = location.view;
    const fits = (target: Buffer) => !saved || (target.sourceId === saved.sourceId && target.sourceRevision === saved.revision);
    const refuse = () => setNotice("The recorded editor source changed. Navigate from its current source again.");
    try {
      const opened = await open(file, { current: move.current, originCurrent: original.editorCurrent,
        verify: saved ? async target => { if (!fits(target)) throw new Error("The recorded editor source changed."); } : undefined });
      if (!opened?.current() || !fits(opened.buffer)) return;
      const { text: source, sourceRevision: revision } = opened.buffer;
      const current = () => opened.current() && move.current() && opened.buffer.sourceRevision === revision;
      const { line, character } = location.range.start;
      revealLine(file.path, line + 1, character, { source, current,
        restoreView: saved ? async () => {
          if (await restoreSourceNavigationView(opened.buffer, saved)) return true;
          refuse();
          return false;
        } : undefined,
        onRevealed: () => { if (current() && move.accept()) refreshTrail(value => value + 1); },
      });
    } catch {
      if (move.current() && original.editorCurrent()) refuse();
    }
  }
  useEffect(() => {
    if (buffer) return onDesktopHistoryRequest(buffer, direction => { void navigateHistory(direction); });
  });
  useEffect(() => {
    async function navigate(location: OpenLocation) {
      const lookup = ++pendingLinkLookup.current;
      if (workspaceLookup === "opening" && buffer && buffer.startupWorkspace !== undefined &&
          !location.capture && !location.providerName) {
        pendingStartupLocation.current = {
          location, origin: buffer, text: buffer.text,
          interaction: editorForBuffer(buffer)?.interaction ?? 0,
          workspace: buffer.startupWorkspace,
        };
        return;
      }
      const departed = currentLocation();
      const workspace = workspaceIdentity.current;
      const origin = buffer && sourceEditorActivity(buffer);
      const originInteraction = origin?.interaction ?? 0;
      const current = () => workspaceIdentity.current === workspace && (!location.capture || location.capture.current()
        && (!origin || !!buffer && sourceEditorActivity(buffer) === origin && origin.interaction === originInteraction));
      if (!current() || location.originCurrent && !location.originCurrent()) return;
      const find = (nodes: FileNode[]): FileNode | undefined => {
        for (const node of nodes) { if (node.path === location.path) return node; const child = find(node.children ?? []); if (child) return child; }
      };
      let file = buffers.values.get(location.path)?.file ?? find(workspaceFiles);
      let originCurrent = location.originCurrent;
      if (!file && location.fileLink) {
        const requestIsCurrent = captureProblemOrigin().editorCurrent;
        const stillCurrent = () => current() && lookup === pendingLinkLookup.current
          && requestIsCurrent() && location.originCurrent?.() !== false;
        originCurrent = stillCurrent;
        try {
          const entry = await request<FileNode>("GET", "/api/files/entry?path=" + encodeURIComponent(location.path));
          if (!stillCurrent()) return;
          if (entry.path !== location.path || entry.dir) throw new Error("The link must name an exact workspace file.");
          file = entry;
        } catch (error) {
          if (stillCurrent()) setNotice(`Could not open ${location.path}. ${error instanceof Error ? error.message : String(error)}`);
          return;
        }
      }
      let accepted: OpenedFile | null = null;
      const name = location.providerName;
      const verify = name && file?.path !== buffer?.file.path ? async (target: Buffer) => {
        const row = target.text.split("\n")[location.line - 1];
        if (!matchesWorkspaceSymbol(row, location.character ?? -1, name)) {
          throw new Error("The reported symbol has moved or changed. Query the location again.");
        }
      } : undefined;
      if (file && mediaKind(file.path) && !verify && !location.capture && location.expectedSource === undefined) {
        await openFileVisit(file, {current, originCurrent});
        return;
      }
      if (file) { void open(file, {current, originCurrent, verify}).then(async opened => {
        if (!opened?.current()) return;
        accepted = opened;
        const target = opened.buffer;
        if(location.capture){
          if(!location.capture.hash){setNotice(location.capture.sourceReference&&location.capture.sourceReference>0?"Adapter-owned source bytes have not been read; opened workspace text without a precise position.":location.capture.positionKnown===false?"Frame position is unavailable; opened readable source text only.":"Opened source text only; the debugger has no captured mapping identity for this frame.");return;}
          const source=target.text,destination=sourceEditorActivity(target),interaction=destination?.interaction??0;
          for(const character of source)if(character.length===1&&character.charCodeAt(0)>=0xD800&&character.charCodeAt(0)<=0xDFFF){setNotice("Source text has an incomplete Unicode scalar; opened without a debugger position.");return;}
          const digest=await crypto.subtle.digest("SHA-256",new TextEncoder().encode(source)),hash=[...new Uint8Array(digest)].map(byte=>byte.toString(16).padStart(2,"0")).join("");
          if (!opened.current()) return;
          const exact=()=>{
            const active=sourceEditorActivity(target);
            return opened.current()&&target.text===source&&(!destination||active===destination)&&(active?.interaction??0)===interaction;
          };
          if(!exact()){setNotice("Debugger position or editor interaction changed while checking source. Select the frame again.");return;}
          if(hash!==location.capture.hash){setNotice("Source differs from the captured debugger mapping; opened without a precise position.");return;}
          if(!Number.isInteger(location.line)||location.line<1||location.line>source.split("\n").length){setNotice("Captured debugger line does not fit this source; opened text only.");return;}
          revealLine(file.path,location.line,0,{source,current:exact});return;
        }
        if (location.expectedSource !== undefined && target.text !== location.expectedSource) { setNotice("Source changed. Refresh the query before navigating."); return; }
        if (location.expectedSource === undefined && location.recordHistory !== false && location.character !== undefined && target.dirty && file.path !== buffer?.file.path) { setNotice(`Save ${file.path} and query again before using a cross-file source position.`); return; }
        revealVisit(opened, departed, location.line, location.character, location.recordHistory !== false);
      }).catch(error => {
        if (accepted?.current()) {
          setNotice(String(error) + " Source text remains available; no precise location was applied.");
        } else if (verify && current() && location.originCurrent?.()) {
          setNotice(error instanceof Error ? error.message : String(error));
        }
      }); } else setNotice(location.capture?.sourceReference&&location.capture.sourceReference>0?"This frame uses adapter-owned source; no matching workspace text is available.":`Location not found: ${location.path}. Refresh files and query again.`);
    }
    const stop = onOpenLocation(navigate, true);
    const pending = pendingStartupLocation.current;
    if (pending && workspaceLookup !== "opening") {
      pendingStartupLocation.current = null;
      if (workspaceLookup === "opened" && buffer === pending.origin && buffer.text === pending.text &&
          (editorForBuffer(buffer)?.interaction ?? 0) === pending.interaction && buffer.namespace === buffers.workspace &&
          (!pending.workspace || pending.workspace === buffers.workspaceId)) {
        navigate(pending.location);
      }
    }
    return stop;
  }, [workspaceFiles, layout, focused, workspaceLookup]);
  useEffect(()=>{const inspect=(event:Event)=>{const path=(event as CustomEvent<{path:string}>).detail.path,file=buffers.values.get(path)?.file??findPath(path);if(!file||!overlayCurrent())return;void open(file,{current:overlayCurrent}).then(opened=>{if(opened?.current())setCoverageRequest({scope:overlayScope});});};window.addEventListener(SOURCE_COVERAGE_INSPECTION,inspect);return()=>window.removeEventListener(SOURCE_COVERAGE_INSPECTION,inspect);},[workspaceFiles,layout,focused,overlayScope]);
  useEffect(()=>{const inspect=(event:Event)=>{const request=(event as CustomEvent<SourceTestInspection>).detail,owner=request.owner??buffers.values.get(request.path),namespace=buffers.workspace;const current=()=>!!owner&&!owner.resourceDeleted&&buffers.values.get(request.path)===owner&&owner.file.path===request.path&&owner.namespace===namespace&&buffers.workspace===namespace&&(request.revision===undefined||owner.sourceRevision===request.revision);const file=owner?.file;if(!file||!current())return;void open(file,{current}).then(opened=>{if(opened?.current()){setTestInspection(request);setShowTests(true);}});};window.addEventListener(SOURCE_TEST_INSPECTION,inspect);return()=>window.removeEventListener(SOURCE_TEST_INSPECTION,inspect);},[workspaceFiles,layout,focused]);
  async function openFileVisit(file: FileNode, options?: OpenFileOptions) {
    if (!file.dir && mediaKind(file.path)) {
      if (options?.current?.() === false || options?.originCurrent?.() === false || options?.verify) return false;
      const tab = sourceTab(file.path), panes = groups(liveLayout.current);
      const content = panes.filter(group => !group.tabs.includes("files") && !group.tabs.includes("agent-history") && !(group.tabs.length === 1 && group.tabs[0] === "commit"));
      const target = panes.find(group => group.tabs.includes(tab)) ?? content.find(group => group.id === focused) ?? content[0] ?? currentGroup;
      if (buffer) releaseDesktopFocusAnchor(buffer);
      activateTab(target.id, tab);
      setStatus(file.path);
      return true;
    }
    const departed = currentLocation(), opened = await open(file, options);
    if (!opened?.current()) return false;
    const start = sourceEditorPosition(opened.buffer) ?? { line: 0, character: 0 };
    recordVisit(departed, file.path, start);
    return true;
  }
  function close(tab: string) {
    const session = conversations.get(tab);
    if (session && (session.prompt.length || session.attachments.length || session.preparingMedia || session.busy || session.canStop)) {
      session.error = session.canStop ? "Stop this request or wait for it to finish before closing its tab." : "Send or clear this conversation's draft before closing its tab.";
      session.publish(); return;
    }
    const candidate = bufferForTab(tab);
    if(candidate?.resourceDeleted&&hasActivePlainDebugSession(candidate)){setNotice("Stop the debugger before closing its retained deleted source. Its existing controls remain available here.");return;}
    if (candidate?.saving || candidate?.dirty&&!retainedTabs.copied(candidate)) { setNotice("Unsaved edits retained. Save this document before closing its tab."); return; }
    candidate?.liveRoom?.close();
    if (candidate?.startupWorkspace !== undefined && buffers.values.get(candidate.file.path) === candidate) buffers.values.delete(candidate.file.path);
    if(candidate?.resourceDeleted&&retainedTabs.copied(candidate)&&!hasActivePlainDebugSession(candidate)){retireCopiedBuffer(buffers,candidate,candidate.text);retirePlainDebugIdentity(candidate);retainedTabs.retire(candidate);}
    if (candidate) buffers.closeSavedPlainSource(candidate);
    const activePane = groups(liveLayout.current).find(pane => pane.active === tab);
    for (const [group, ticket] of requested.current) {
      if (sourceTab(ticket.path) === tab || activePane?.id === group) requested.current.delete(group);
    }
    setLayout(current => remove(current, tab));
    if (tab !== 'agent') conversations.delete(tab);
  }
  function retireTabMove(tab: string, target: string) {
    requested.current.delete(target);
    const previous = groups(liveLayout.current).find(group => group.tabs.includes(tab));
    if (previous) requested.current.delete(previous.id);
  }
  function divide(axis: Axis) { setLayout(current => split(current, currentGroup.id, axis, crypto.randomUUID())); }
  function nextGroup() {
    if (!active) return;
    const leaves = groups(layout), index = leaves.findIndex(group => group.id === focused), target = leaves[(index + 1) % leaves.length].id;
    retireTabMove(active, target);
    setLayout(current => move(current, active, target)); setFocused(target);
  }
  useEffect(() => {
    const command = (event: KeyboardEvent) => {
      if (requestedPath === null && workspaceLookup !== "opened") return;
      if (!connectedNow.current) return;
      // Terminal control keys belong to the PTY, including Ctrl+N and Ctrl+S.
      if (event.defaultPrevented || (event.target instanceof Element && event.target.closest(".terminal-screen"))) return;
      if (!(event.metaKey || event.ctrlKey)) return;
      if (!event.shiftKey && !event.altKey && event.key.toLowerCase() === "n") {
        event.preventDefault(); newTab();
      } else if (event.key === "s") { event.preventDefault(); void saveCurrent(); }
    };
    window.addEventListener("keydown", command); return () => window.removeEventListener("keydown", command);
  }, [buffer, layout, focused, requestedPath, workspaceLookup]);
</ui:copy>

The window keyboard handler consumes Ctrl/Cmd+N before the browser default and uses the current layout and focused group so the draft opens beside the active document. Shift and Alt combinations remain available for other commands.

Menu and tab-strip commands expose the same operations as native menus. Empty leaves accept drops. Recursive splits retain arbitrary arrangements; resizing updates only their proportions.

Place the folder and document strips inside the selected tab’s pane. The
folder label follows the displayed tree scope. During a listing refresh, keep
the tree and let only the latest request settle the status. A document strip
subscribes to that document’s buffer so focus in another pane cannot replace
its cursor position or save state.

Use the same Performance profiles command in View and Search Everywhere so
workspaces without a recognized project manifest can import recordings and
inspect retained runs. Mount the
existing panel for the current workspace so a workspace switch closes it.
Project rows still open the same panel with their project path selected.

Opening a solution's members uses the Files row as its anchor. The browser
keeps the floating popover outside the workspace layout. Only a reply for
the current open popover and workspace can publish its list. Opening a member
reuses the current Files entry and the ordinary editor path.

<ui:copy id="simple-e8a50a27b2-1">
  function showFileMenu(event: ReactMouseEvent<HTMLElement>, file: FileNode, tab?: string) {
    event.preventDefault();
    const opener = event.currentTarget;
    const rect = opener.getBoundingClientRect();
    const keyboard = event.clientX === 0 && event.clientY === 0;
    setFileMenu({scope: overlayScope, file, tab, opener, x: keyboard ? rect.left : event.clientX, y: keyboard ? rect.bottom : event.clientY});
  }
  function menuTabFile(tab: string) {
    const owner = bufferForTab(tab);
    return owner && !owner.isUntitledDraft && !owner.resourceDeleted && !owner.transient ? findPath(owner.file.path) : undefined;
  }
  const fileActionAllowed = (file: FileNode) => {
    const owner = buffers.values.get(file.path);
    return overlayCurrent() && !!buffers.workspaceId && findPath(file.path, liveFiles.current) === file &&
      !file.dir && !file.generated_by && !owner?.readonly && !owner?.saving;
  };
  async function reviewFileAction(file: FileNode, name?: string) {
    try {
      if (!fileActionAllowed(file)) throw Error("The selected file changed. Open its menu again.");
      const roster = captureResourceRoster(buffers);
      const held = buffers.values.get(file.path);
      const source = held ?? await buffers.open(file);
      if (!fileActionAllowed(file) || !source.saveGuard || source.readonly ||
          buffers.values.get(file.path) !== source || (!held && (source.sourceRevision !== 0 || source.dirty))) {
        throw Error("The selected file has no current writable source. Refresh Files and try again.");
      }
      roster.retain(file.path, source);
      const uri = documentUri(file.path);
      const destination = file.path.slice(0, file.path.lastIndexOf("/") + 1) + name;
      const change = name === undefined ? {kind: "delete", uri} :
        {kind: "rename", oldUri: uri, newUri: documentUri(destination)};
      requestWorkspaceProposal(name === undefined ? `Delete ${file.path}` : `Rename ${file.path} to ${name}`,
        {documentChanges: [change]}, new Map([[file.path, source.text]]));
    } catch (error) { setNotice(String(error)); }
  }
  const gitPaths = gitFiles?.scope === overlayScope ? gitFiles.paths : undefined;
  const label = (tab: string) => tab === "files" ? "Files" : isAgentTab(tab) ? "Conversation" : tab === "agent-history" ? "Agent History" : tab === "commit" ? "Commit" : tab === "terminal" ? "Terminal" : tab === "debug-terminal" ? "Debug Terminal" : `${bufferForTab(tab)?.file.name ?? tab.split("/").at(-1)}${bufferForTab(tab)?.resourceDeleted?" (deleted source)":""}${bufferForTab(tab)?.dirty ? " •" : ""}`;
  function content(tab: string) {
    if (tab === "files") {
      const root = filesFolder || workspaceRoot || "Workspace";
      const reading = filesReading === "failed" ? "Couldn’t refresh" : filesReading === "refreshing" ? "Refreshing…" : "";
      return <div className="pane-with-status">
        <div className="file-tree" aria-label="Files"><Tree key={overlayScope} nodes={[{name: workspaceRoot || "Workspace", path: "", dir: true, children: workspaceFiles}]} expandedPath={filesFolder}
          open={file => {
            if (compact && !file.dir) dismissFiles();
            void openFileVisit(file);
          }} coverage={coverageTree} menu={showFileMenu} buffers={buffers} gitPaths={gitPaths} projectActions={{ workspace: buffers.workspaceId, current: overlayCurrent, find: findPath,
            acquire: file => buffers.open(file),
            built: setBuildProblems,
            openCoverage: (target, opener) => setCoverageRequest({scope:overlayScope,target,opener}),
            searchProfileMember,
            saved: path => {
              const project = buffers.values.get(path);
              return !project || (!project.dirty && !project.saving && !project.resourceDeleted);
            } }} /></div>
        <footer className="pane-status" aria-label="Files status">
          <span className="pane-status-label" title={root}>{root}</span>
          <button onClick={() => openProject(filesFolder)}>New Project Here…</button>
          {reading && <span role="status" title={listingFailure.current ?? undefined}>{reading}</span>}
          {filesReading === "failed" && <button aria-label="Retry Files refresh" onClick={() => void loadFiles()}>Retry</button>}
        </footer>
      </div>;
    }
    if (tab === "commit") return <div className="commit-pane-host" ref={setCommitPane} />;
    if (tab === "agent-history") return <AgentHistoryPane key={overlayScope} session={agent} open={openConversation} />;
    if (tab === "terminal") return <Terminal session={terminal} />;
    if (tab === "debug-terminal") return <Terminal session={debugTerminal} />;
    if (isAgentTab(tab)) {
      const session = conversations.get(tab) ?? agent;
      return <Agent key={tab} session={session} newConversation={(id = null, fork) => openConversation(id, fork, session)} reviewProposals={() => openAgentProposals()} reviewRecordedPatch={reviewRecordedPatch} />;
    }
    const identity = tabIdentity(tab);
    const kind = identity.kind === "source" ? mediaKind(identity.key) : null;
    if (identity.kind === "source" && kind) return <div className="workspace-media-pane" key={identity.key}>
      <MediaPreview name={identity.key} src={assetUrl(identity.key)} video={kind === "video"} />
    </div>;
    const document = bufferForTab(tab);
    return document ? <AuthoredDocumentPane key={document.sourceId} buffer={document} sendDecision={sendDecision}
      onNativeFocus={() => {
        const group = groups(liveLayout.current).find(candidate => candidate.active === tab);
        if (group && bufferForTab(tab) === document) setFocused(group.id);
      }}
      metric={coverageMeasure} selectMetric={metric => { setCoverageMeasure(metric); setCoverageVisit(""); }}
      visited={coverageVisit} visit={setCoverageVisit}
      publishCoverage={graph => setWorkspaceCoverage({ mount: coverageMount, graph })}
      current={() => !document.resourceDeleted && document.namespace === buffers.workspace && buffers.values.get(document.file.path) === document}
      navigateEvidence={async (anchor, originCurrent) => {
        const path = anchor.type === "prompt" ? anchor.prompt.session : anchor.path;
        const line = anchor.type === "prompt" ? anchor.prompt.session_line : anchor.lines[0];
        let file = buffers.values.get(path)?.file ?? findPath(path);
        if (!file && anchor.type === "passage") {
          const workspace = buffers.workspaceId, root = buffers.workspace;
          const saved = await api.startupSource(path);
          if (!originCurrent()) return false;
          const doc = "doc_id" in saved && typeof saved.doc_id === "string" ? saved.doc_id : undefined;
          if (workspace && workspace === buffers.workspaceId && root === buffers.workspace
            && saved.workspace_id === workspace && saved.root_path === root && saved.path === path && doc) {
            file = { path, name: path.split("/").at(-1) ?? path, dir: false, doc_id: doc };
          }
        }
        if (!file || file.dir) throw new Error("The evidence file is unavailable in this workspace.");
        return openLine(file, line, 0, {
          originCurrent,
          verify: async target => {
            if (!await matchesCoverageAnchor(target.text, anchor)) {
              throw new Error("The evidence passage changed. Reopen coverage to refresh it.");
            }
          },
        });
      }}
      navigatePrompt={async (session, prompt, originCurrent) => {
        const file = buffers.values.get(session)?.file ?? findPath(session);
        if (!file || file.dir) throw new Error("The recorded session is no longer listed in Files.");
        return openLine(file, prompt.session_line, 0, {
          originCurrent,
          verify: async target => {
            if (!await matchesRecordedPrompt(target.text, prompt)) {
              throw new Error("The recorded instruction changed. Reopen the inspection to refresh it.");
            }
          },
        });
      }} /> : null;
  }
  // Keep the scroll recipient while the pointer rests. Scrolling content under
  // a stationary cursor must not silently transfer the next wheel to a grid.
  useEffect(() => {
    let owner: HTMLElement | null = null;
    let pointer: { x: number; y: number } | null = null;
    const moved = (event: MouseEvent) => {
      if (pointer && (event.clientX !== pointer.x || event.clientY !== pointer.y)) owner = null;
      pointer = { x: event.clientX, y: event.clientY };
    };
    const wheel = (event: WheelEvent) => {
      if (event.ctrlKey) return;
      moved(event);
      const path = event.composedPath();
      const target = path.find(node => node instanceof HTMLElement &&
        (node.dataset.wheelOwner === "true" || /(auto|scroll)/.test(getComputedStyle(node).overflow + getComputedStyle(node).overflowY + getComputedStyle(node).overflowX) &&
        (node.scrollHeight > node.clientHeight || node.scrollWidth > node.clientWidth))) as HTMLElement | undefined;
      if (!owner?.isConnected) owner = target ?? null;
      if (owner && target && owner !== target && path.includes(owner)) {
        event.preventDefault();
        event.stopImmediatePropagation();
        const scale = event.deltaMode === 1 ? 16 : event.deltaMode === 2 ? owner.clientHeight : 1;
        owner.scrollBy(event.deltaX * scale, event.deltaY * scale);
      }
    };
    const release = () => { owner = null; };
    document.addEventListener("pointermove", moved, true);
    document.addEventListener("pointerdown", release, true);
    document.addEventListener("wheel", wheel, { capture: true, passive: false });
    return () => {
      document.removeEventListener("pointermove", moved, true);
      document.removeEventListener("pointerdown", release, true);
      document.removeEventListener("wheel", wheel, true);
    };
  }, []);
  const visibleDocumentPane = groups(layout).find(pane => pane.active && bufferForTab(pane.active));
  const separateFilesPane = visibleDocumentPane
    ? groups(layout).find(pane => pane.tabs.includes("files") && pane.tabs.every(tab => tab === "files" || tab === "agent-history"))?.id
    : undefined;
  const collapsedFilesPane = hiddenFilesPane === separateFilesPane ? hiddenFilesPane : null;
  function toggleFilesPane() {
    if (compact) {
      if (drawerOpen) dismissFiles();
      else setDrawerOpen(true);
      return;
    }
    if (!separateFilesPane) return;
    setHiddenFilesPane(collapsedFilesPane ? null : separateFilesPane);
    if (!collapsedFilesPane && focused === separateFilesPane && visibleDocumentPane) setFocused(visibleDocumentPane.id);
  }
  const compactGroup = active === "files"
    ? groups(layout).find(group => group.active && group.active !== "files")?.id ?? currentGroup.id
    : currentGroup.id;
  useEffect(() => {
    if (compact && active === "files" && compactGroup !== focused) setFocused(compactGroup);
  }, [compact, active, compactGroup, focused]);
  const selectionTarget = buffer ?? (active && isAgentTab(active) ? (conversations.get(active) ?? agent).draft : undefined);
  const context:CommandContext={separateFiles:compact || !!separateFilesPane,...sourceSnippetContext(buffer),editor:!!buffer,selectionEditor:!!selectionTarget,commentEditor:!!selectionTarget&&!selectionTarget.readonly&&!selectionTarget.resourceDeleted&&!selectionTarget.saving,writable:!!buffer&&!buffer.readonly&&!buffer.resourceDeleted,dirty:buffer?.dirty??false,saving:buffer?.saving??false,back:trail.canBack,forward:trail.canForward,tab:!!active,groups:groups(layout).length};
  const contextRef=useRef(context);contextRef.current=context;
  useEffect(() => {
    if (initialAction) startupAction.current = initialAction;
  }, [initialAction]);
  useEffect(() => {
    if (!connected || workspaceLookup !== "opened" || !startupAction.current) return;
    const action = startupAction.current;
    startupAction.current = null;
    const url = new URL(location.href);
    url.searchParams.delete("new");
    history.replaceState(history.state, "", url);
    if (action === "file.new") newTab();
    if (action === "file.newProject") openProject("");
  }, [connected, workspaceLookup, initialAction]);

  const handlers:Record<string,()=>void>={
    "file.open":()=>{void openPath();},"file.directory":openDirectory,"file.new":newTab,"file.newProject":()=>openProject(filesFolder),"file.window":openBlankWindow,
    "file.save":()=>{void saveCurrent();},"file.saveAs":()=>{void saveAs();},"file.saveAll":()=>{void saveAll();},"file.refresh":()=>{const recheck = buffer?.startupWorkspace === undefined; void loadFiles().then(() => { if (recheck) return refreshCurrentSource(); });},"file.close":()=>{if(active)close(active);},
    "shell.search":()=>setShowEverywhere(true),"edit.find":()=>{if(buffer)openFind(buffer);},"workspace.find":()=>setShowWorkspaceSearch(true),
    "symbol.rename":()=>requestWorkspaceChange("rename"),"symbol.fixAll":()=>requestWorkspaceChange("fixAll"),"symbol.sourceActions":()=>requestWorkspaceChange("sourceActions"),"symbol.organizeImports":()=>requestWorkspaceChange("organizeImports"),"symbol.actions":()=>requestWorkspaceChange("actions"),"document.format":()=>requestWorkspaceChange("format"),"document.cleanup":()=>requestWorkspaceChange("cleanup"),"workspace.moveEntry":()=>requestWorkspaceChange("entryMove"),"workspace.undo":()=>requestWorkspaceChange("undo"),"workspace.redo":()=>requestWorkspaceChange("redo"),
    "document.attribution":()=>{if(buffer){setShowReview(false);setShowHistory(false);setAttributionPath(buffer.file.path);}},"workspace.commit":openCommitPane,"workspace.review":()=>{setAttributionPath(null);setShowHistory(false);setShowReview(true);},"workspace.history":()=>{setAttributionPath(null);setHistoryRequest({kind:'log',path:null});setShowReview(false);setShowHistory(true);},"document.history":()=>{setAttributionPath(null);setHistoryRequest({kind:'log',path:buffer?.file.path??null});setShowReview(false);setShowHistory(true);},"workspace.coverage":()=>setCoverageRequest({scope:overlayScope}),"workspace.recovery":()=>setShowRecovery(true),"workspace.construction":()=>setShowConstruction(true),"agent.proposals":()=>setShowAgentProposals(true),"workspace.tests":()=>setShowTests(true),"source.templates":()=>setShowTemplates(true),"source.history":()=>setShowSourceHistory(true),"workspace.problems":()=>setShowProblems(true),"workspace.analysis":requestWorkspaceAnalysis,"problem.next":()=>requestProblemNavigation(1),"problem.previous":()=>requestProblemNavigation(-1),"navigation.back":()=>navigateHistory(-1),"navigation.forward":()=>navigateHistory(1),
    "view.performance": () => {
      if (!overlayCurrent()) setNotice("Reconnect to the workspace to open performance profiles.");
      else if (!performanceOpen) void togglePerformance();
    },
    "view.files":()=>openTab("files"),"view.toggleFiles":toggleFilesPane,"view.agent":()=>openConversation(),"view.agentHistory":()=>openTab("agent-history"),"view.terminal":()=>{void openTerminal();},"view.splitRight":()=>divide("horizontal"),"view.splitBelow":()=>divide("vertical"),"view.move":nextGroup,
  };
  for(const query of semanticQueries)handlers[`semantic.${query.kind}`]=()=>{if(buffer){const text=query.kind==="symbols"?window.prompt("Search workspace symbols",""):"";if(text!==null)openSemanticQuery(buffer,query.kind,text);}};
  for(const command of ["tools","undo","redo","rectangle","cursorBelow","cursorAbove","snippetNext","snippetPrevious","snippetChoices","snippetFinish","moveLinesUp","moveLinesDown","duplicateLines","deleteLines"] as const)handlers[`editor.${command}`]=()=>{if(buffer&&!runEditorCommand(buffer,command))setNotice("Editor command unavailable. Wait for the editor or language service, then retry.");};
  handlers["editor.toggleLineComment"] = () => { if (selectionTarget) runEditorCommand(selectionTarget, "toggleLineComment"); };
  for (const command of ["expandSelection", "shrinkSelection"] as const) handlers[`editor.${command}`] = () => {
    if (selectionTarget && !runEditorCommand(selectionTarget, command)) setNotice("Selection command unavailable. Focus the editor, then retry.");
  };
  const handlersRef=useRef(handlers);handlersRef.current=handlers;
  const commands=workspaceCommands(()=>contextRef.current,Object.fromEntries(Object.keys(handlers).map(id=>[id,()=>handlersRef.current[id]?.()])))
    .filter(command => !compact || !["view.splitRight", "view.splitBelow", "view.move"].includes(command.id));
  const focusCurrent = () => { if (buffer) focusSourceEditor(buffer); };
  const commandMenu = (group: string, include = (_id: string) => true) => commands
    .filter(command => command.group === group && command.id in handlers && include(command.id)).map(command => {
    if (command.id === "workspace.analysis") {
      return <WorkspaceAnalysisView key={command.id} buffers={buffers} files={workspaceFiles} model={analysis} focusCurrent={focusCurrent} />;
    }
    if (command.id === "workspace.problems") {
      return <WorkspaceProblems key={command.id} buffers={buffers} source={buffer ?? undefined} visible={showProblems} setVisible={setShowProblems} current={currentLocation} focusCurrent={focusCurrent}
        captureOrigin={captureProblemOrigin} findFile={findPath} revealBuildProblem={revealBuildProblem} />;
    }
    return <button key={command.id} disabled={command.reason!==null} data-tip={command.reason??command.label} aria-description={command.reason??undefined} onClick={command.run}>{command.label}</button>;
  });
  if (requestedPath === null && workspaceLookup !== "opened") {
    if (workspaceLookup === "opening") {
      return <main className="workspace-welcome"><p role="status">Opening folder…</p></main>;
    }
    return <WorkspaceWelcome retry={async action => {
      startupAction.current = action;
      await loadFiles();
      return listingFailure.current && "Could not open the folder. Try again or choose a remote folder.";
    }} />;
  }
  return <SimpleLanguages buffers={buffers}><SourceTestGutterProvider workspace={workspaceRoot}><SourceCoverageProvider workspace={overlayScope}><BuildProblemsProvider buffers={buffers}
    build={buildProblems?.workspace_id === buffers.workspaceId ? buildProblems : undefined} setVisible={setShowProblems}><FileProblemNames buffers={buffers}><main className={compact ? "compact-workspace" : undefined}>
    {/* Shared gutter controls declare data-tip; mount their delegated reader here. */}
    <TooltipLayer />
    {[...conversations].map(([address, session]) => <AgentHistory key={address} session={session} visible={connected && (address === 'agent' || groups(layout).some(group => group.active === address))} />)}
    <PlainDebugHosts />
    <RichOwners buffers={buffers} />
    <nav aria-label="Menu" onClick={event => { if ((event.target as HTMLElement).closest("button")) event.currentTarget.querySelectorAll("details[open]").forEach(menu => menu.removeAttribute("open")); }}><details><summary>File</summary><div className="menu">
      {commandMenu("File", id => newFileActions.some(([action]) => action === id))}
      <hr />
      {commandMenu("File", id => !newFileActions.some(([action]) => action === id))}
    </div></details><details><summary>Edit</summary><div className="menu">
      {commandMenu("Edit")}
      <button type="button" disabled={!elementParserReady || !canAuthorElements(buffer)}
        onClick={() => { if (buffer && !insertDocumentElement(buffer)) setNotice("Choose a single selection in the editable document, then reopen Insert element."); }}>Insert element…</button>
      <EditorSettings />
    </div></details><details><summary>View</summary><div className="menu">
      {commandMenu("View")}
      {active && (!compact || active !== "files") && <button onClick={() => togglePin(active)}>{pins.has(active) ? "Unpin active tab" : "Pin active tab"}</button>}
      {offersCompactLayout && <button role="menuitemcheckbox" aria-checked={desktopLayout} onClick={toggleDesktopLayout}>Desktop layout</button>}
      <div className="workspace-menu-status" role="status" aria-label="Workspace status">
        {buffer ? <EditorStatus buffer={buffer} notice={notice} /> : [notice, status].filter(Boolean).join(" · ")}
      </div>
      {buildStamp && <DevBuildStatus ui={buildStamp} />}
    </div></details><span className="app-name">Hickory Simple</span><AppearanceMenu /></nav>
    <div className="workspace"><LayoutView node={layout} compact={compact} compactGroup={compactGroup} pins={pins}
      collapsedFilesPane={compact ? null : collapsedFilesPane} focused={focused} focus={setFocused} label={label} title={tab => isAgentTab(tab) ? <AgentTabTitle session={conversations.get(tab) ?? agent} history={agent} /> : (() => {
        if (tabIdentity(tab).kind !== "source") return label(tab);
        const source = bufferForTab(tab);
        return <FileName name={source ? source.file.name + (source.resourceDeleted ? " (deleted source)" : "") : label(tab)}
          path={source && !source.resourceDeleted && !source.isUntitledDraft ? source.file.path : undefined}
          dirty={source?.dirty} gitPaths={gitPaths} />;
      })()} paneHost={paneHost} close={close} fileMenu={(event, tab) => {
        const file = menuTabFile(tab);
        if (file) showFileMenu(event, file, tab);
      }}
      drop={(tab, target, before) => { retireTabMove(tab, target); setLayout(current => move(current, tab, target, before)); setFocused(target); }}
      activate={activateTab}
      dock={(tab, target, edge) => {
        const id = crypto.randomUUID(), next = dock(layout, tab, target, edge, id);
        if (next !== layout) { retireTabMove(tab, target); setLayout(next); setFocused(id); }
      }}
      resize={(id, ratio) => setLayout(current => update(current, id, node => isGroup(node) ? node : { ...node, ratio }))} />
      {groups(layout).map(pane => pane.active && !(compact && pane.active === "files") && createPortal(
        <div style={{ display: "contents" }} onFocusCapture={() => setFocused(pane.id)} onPointerDown={() => setFocused(pane.id)}>
          {content(pane.active)}
        </div>, paneHost(pane.id), pane.id))}

      {compact && <>
        <div className="mobile-navigation">
          <button ref={filesButton} aria-expanded={drawerOpen} aria-controls="mobile-files" onClick={toggleFilesPane}>Files</button>
          <MobileTabs layout={layout} active={active} pins={pins} label={label}
            activate={(group, tab) => { dismissFiles(false); activateTab(group, tab); }} />
        </div>
        <div className="mobile-files-layer" data-open={drawerOpen}
          onKeyDown={event => { if (event.key === "Escape") { event.stopPropagation(); dismissFiles(); } }}>
          <button className="mobile-files-backdrop" aria-label="Dismiss Files" tabIndex={-1} onClick={() => dismissFiles()} />
          <aside id="mobile-files" aria-labelledby="mobile-files-title">
            <header><h2 id="mobile-files-title">Files</h2>
              <button ref={drawerClose} aria-label="Close Files" onClick={() => dismissFiles()}>×</button>
            </header>
            {content("files")}
          </aside>
        </div>
      </>}
    </div>
    {folderCreate && folderCreate.scope === overlayScope && <div className="simple-file-menu simple-folder-create"
      style={{left: Math.max(4, Math.min(folderCreate.x, window.innerWidth - 324)), top: Math.max(4, Math.min(folderCreate.y, window.innerHeight - 180))}}>
      <TreePrompt label={`New ${folderCreate.kind === "mkdir" ? "folder" : folderCreate.template?.label ?? "file"} in ${folderCreate.folder || workspaceRoot}`}
        verb="Create" initial={folderCreate.template?.name ?? ""} error={folderCreateError}
        onCancel={() => { setFolderCreate(undefined); folderCreate.opener.focus({preventScroll: true}); }} onSubmit={async name => {
          try {
            if (!overlayCurrent() || buffers.workspaceId !== folderCreate.workspace ||
              (folderCreate.folder && !findPath(folderCreate.folder, liveFiles.current)?.dir)) throw Error("The selected workspace folder changed. Open its menu again.");
            if (!name?.trim() || name === "." || name === ".." || /[/\\]/.test(name)) throw Error("Enter a single file or folder name.");
            const path = folderCreate.folder ? folderCreate.folder + "/" + name : name;
            await api.fileOp({op: folderCreate.kind, path, workspace_id: folderCreate.workspace,
              ...(folderCreate.template ? {template: folderCreate.template.id} : {})});
            if (overlayCurrent()) {
              if (folderCreate.opener.parentElement instanceof HTMLDetailsElement) folderCreate.opener.parentElement.open = true;
              setFolderCreate(undefined); folderCreate.opener.focus({preventScroll: true}); await loadFiles();
            }
            return true;
          } catch (error) { setFolderCreateError(String(error)); return false; }
        }} />
    </div>}
    {fileMenu && fileMenu.scope === overlayScope && <ContextMenu className="simple-file-menu"
      x={fileMenu.x} y={fileMenu.y} subject={fileMenu.file.path || fileMenu.file.name}
      items={fileMenu.file.dir ? [
        {id: "new-file", label: "New file…", disabled: !buffers.workspaceId},
        {id: "new-folder", label: "New folder…", disabled: !buffers.workspaceId},
        ...fileTemplates.map(template => ({id: "template-" + template.id, label: "New " + template.label + "…", disabled: !buffers.workspaceId})),
        {id: "new-project", label: "New Project Here…"},
      ] : [
        {id: "open", label: fileMenu.tab ? "Close tab" : "Open file"},
        {id: "copy", label: "Copy relative path"},
        {id: "history", label: "File history"},
        {id: "rename", label: "Rename…", group: true, disabled: !fileActionAllowed(fileMenu.file), tip: "Requires a current writable file."},
        {id: "delete", label: "Delete…", danger: true, disabled: !fileActionAllowed(fileMenu.file), tip: "Review deletion before saving it."},
      ]}
      onClose={() => { setFileMenu(undefined); fileMenu.opener.focus({preventScroll: true}); }}
      onPick={async id => {
        if (id === "copy") await copyText(fileMenu.file.path);
        setFileMenu(undefined);
        if (id === "new-project") openProject(fileMenu.file.path);
        if (id === "new-file" || id === "new-folder" || id.startsWith("template-")) {
          if (!overlayCurrent() || !buffers.workspaceId || (fileMenu.file.path && findPath(fileMenu.file.path, liveFiles.current) !== fileMenu.file)) return;
          setFolderCreateError("");
          setFolderCreate({scope: overlayScope, workspace: buffers.workspaceId, folder: fileMenu.file.path, x: fileMenu.x, y: fileMenu.y, opener: fileMenu.opener,
            kind: id === "new-folder" ? "mkdir" : "create", template: fileTemplates.find(template => id === "template-" + template.id)});
        }
        if (id === "open") {
          if (fileMenu.tab) close(fileMenu.tab);
          else if (findPath(fileMenu.file.path) === fileMenu.file) void openFileVisit(fileMenu.file);
        }
        if (id === "history") {
          setShowReview(false); setAttributionPath(null);
          setHistoryRequest({kind: "log", path: fileMenu.file.path}); setShowHistory(true);
        }
        if (id === "rename") setFileRename(fileMenu);
        if (id === "delete") await reviewFileAction(fileMenu.file);
        if (id === "copy") fileMenu.opener.focus({preventScroll: true});
      }} />}
    {fileRename?.scope === overlayScope && <FileRenameDialog file={fileRename.file}
      close={() => setFileRename(undefined)} review={name => { setFileRename(undefined); void reviewFileAction(fileRename.file, name); }} />}
    {performanceOpen && createPortal(
      <PerformancePanel key={overlayScope} searchMember={searchProfileMember} close={() => setPerformanceScope(null)} />, document.body)}
    <SimpleCoverageView key={`coverage:${overlayScope}`} visible={coverageRequest?.scope===overlayScope} workspace={overlayScope}
      path={coverageRequest?.target?.path??buffer?.file.path??null} language={coverageRequest?.target?.language??buffer?.file.language??"unsupported"}
      restoreSelection={!coverageRequest?.target} close={navigated=>{
        setCoverageRequest(null);
        if (navigated || !overlayCurrent()) return;
        if (coverageRequest?.opener?.isConnected) coverageRequest.opener.focus();
        else if (buffer) editorForBuffer(buffer)?.view.focus();
      }}
      navigate={async(location:CoverageSourceNavigation,current)=>{
      const originCurrent = () => overlayCurrent() && current();
      if (!originCurrent()) return false;
      const file=buffers.values.get(location.path)?.file??findPath(location.path);if(!file)throw new Error("Source no longer listed. Refresh the workspace.");
      const line=location.line;
      if (line===null) return openFileVisit(file,{originCurrent});
      return openLine(file,line,0,{originCurrent,verify:async target=>{
        const source=target.text,digest=await crypto.subtle.digest("SHA-256",new TextEncoder().encode(source)),hash=[...new Uint8Array(digest)].map(byte=>byte.toString(16).padStart(2,"0")).join("");
        if(target.text!==source||hash!==location.sourceHash||line<1||line>source.split("\n").length)throw new Error("Source changed or report position is unavailable. Refresh coverage before navigating.");
      }});
    }}/>
    <SourceTemplatesView visible={showTemplates} close={()=>{setShowTemplates(false);if(buffer)editorForBuffer(buffer)?.view.focus();}} editor={()=>{const owner=buffer,held=owner?editorForBuffer(owner):undefined;if(!owner||!held)return null;const mount=held.mount;return {buffer:owner,buffers,view:held.view,mounted:()=>editorForBuffer(owner)===held&&held.mount===mount,interaction:()=>held.interaction};}} />
    <TestSourcesView inspectDebugger={owner=>{if(owner.namespace!==buffers.workspace)throw Error('The original debugger belongs to a different workspace namespace. Its record remains readable.');const tab=[...buffers.values,...retainedTabs.buffers].find(([,held])=>held===owner)?.[0];if(!tab)throw Error('The original debugger editor is no longer retained. No replacement path was opened.');openTab(sourceTab(tab));setShowTests(false);}} inspection={testInspection} buffers={buffers} visible={showTests} close={()=>{setShowTests(false);if(buffer)editorForBuffer(buffer)?.view.focus();}} current={entry=>buffer?{workspace:workspaceRoot,owner:buffer,namespace:buffers.workspace,revision:buffer.sourceRevision,executionCurrent:!buffer.dirty&&!buffer.saving&&!buffer.resourceDeleted&&buffer.namespace===buffers.workspace&&buffers.values.get(buffer.file.path)===buffer,request:{path:buffer.file.path,source:buffer.text,...(entry?{project_entry:entry}:{}),sources:Object.fromEntries([...buffers.values].filter(([,item])=>!item.readonly).map(([path,item])=>[path,item.text]))}}:null} navigate={async(point:TestSourcePoint)=>{
      const file=buffers.values.get(point.path)?.file??findPath(point.path);if(!file)throw new Error("Source no longer listed. Refresh files and candidates.");
      if (await openLine(file,point.line,point.character,{verify:async target=>{
        const source=target.text,bytes=await crypto.subtle.digest("SHA-256",new TextEncoder().encode(source));
        const hash=[...new Uint8Array(bytes)].map(byte=>byte.toString(16).padStart(2,"0")).join("");
        if(target.text!==source||hash!==point.hash.toLowerCase())throw new Error("Source changed. Refresh candidates before navigating.");
      }})) setShowTests(false);
    }} terminal={id=>{terminal.id=id;terminal.error="";terminal.publish();openTab("terminal");setShowTests(false);}} />
    {connected && directoryPicker !== null && <DirectoryPicker
      folder={directoryPicker}
      children={directoryPicker ? findPath(directoryPicker)?.children ?? [] : workspaceFiles}
      available={directoryPicker === "" || findPath(directoryPicker)?.dir === true}
      browse={setDirectoryPicker}
      cancel={() => { setDirectoryPicker(null); focusCurrent(); }}
      open={() => {
        setDirectoryPicker(null);
        if (!overlayCurrent()) return;
        const folder = directoryPicker ? findPath(directoryPicker) : null;
        if (directoryPicker && !folder?.dir) return;
        setFilesFolder(directoryPicker);
        openTab("files");
        openFolderReadme(folder ? folder.children ?? [] : workspaceFiles, overlayCurrent);
      }}
    />}
    <SearchEverywhereView memberRequest={profileMemberSearch?.scope === overlayScope ? profileMemberSearch : undefined} visible={showEverywhere} setVisible={setShowEverywhere} buffers={buffers} files={workspaceFiles} analysis={analysis} commands={commands} openFile={path=>{const file=buffers.values.get(path)?.file??findPath(path);if(file)void openFileVisit(file);else setNotice("File no longer listed. Refresh the workspace.");}} focusCurrent={()=>{if(buffer)editorForBuffer(buffer)?.view.focus();}} />
    <WorkspaceChanges history={changeHistory} adoptResources={routes=>{requested.current.clear();const next=resourceLayout(liveLayout.current,tabRoutes(routes),resourcePlacements.current);liveLayout.current=next;setLayout(next);void loadFiles();}} files={workspaceFiles} buffers={buffers} current={() => buffer} focus={() => { if (buffer) focusSourceEditor(buffer); }} />
    {newProject?.scope === overlayScope && <NewProjectDialog
      key={newProject.scope} openFolder={newProject.folder} current={overlayCurrent}
      close={() => { setNewProject(null); focusCurrent(); }}
      started={({ session }) => {
        setNewProject(null);
        setScaffoldSessions(previous => [...previous.filter(item => item.scope === overlayScope), {id: session.id, scope: overlayScope}]);
        showTerminalRequest(session.id, session.title);
      }}/>}
    <WorkspaceSearch key={`workspace-search:${overlayScope}`} workspaceCurrent={overlayCurrent} visible={showWorkspaceSearch} close={restoreFocus => { setShowWorkspaceSearch(false); if (restoreFocus && buffer) editorForBuffer(buffer)?.view.focus(); }} buffers={buffers} files={workspaceFiles}
      navigate={(file,line,character,current,verify)=>openLine(file,line,character,{current,verify})} />
    <AgentProposalReview key={"agent-proposals:"+buffers.workspaceId} open={showAgentProposals} initialSelection={proposalSelection} close={()=>{proposalRequest.current++;setShowAgentProposals(false);setProposalSelection(null);if(buffer)editorForBuffer(buffer)?.view.focus();}} buffers={buffers} history={changeHistory} acquire={async path=>{const namespace=buffers.workspace,workspace=buffers.workspaceId,response=await api.files();if(response.root_path!==namespace||response.workspace_id!==workspace||buffers.workspace!==namespace||buffers.workspaceId!==workspace)throw Error('Proposal workspace changed while acquiring a target.');const file=findPath(path,response.tree);if(!file||file.dir)throw Error('Reviewed source is not available in this workspace: '+path);const target=await buffers.open(file);if(buffers.workspace!==namespace||buffers.workspaceId!==workspace)throw Error('Proposal workspace changed.');return target;}} adopt={routes=>{requested.current.clear();const next=resourceLayout(liveLayout.current,tabRoutes(routes),resourcePlacements.current);liveLayout.current=next;setLayout(next);void loadFiles();}} />
    {showSourceHistory&&buffer&&<SourceHistoryView key={buffers.workspace+":"+buffer.file.path} buffer={buffer} buffers={buffers} history={changeHistory} alive={()=>workspaceIdentity.current===workspaceRoot} close={()=>{setShowSourceHistory(false);editorForBuffer(buffer)?.view.focus();}} />}
    {showEditorRecovery&&<EditorRecoveryView model={editorRecovery} workspace={buffers.workspaceId} namespace={buffers.workspace} lease={()=>editorRecoveryLease(buffers,()=>liveLayout.current,()=>recoveryFocus.current,()=>retainedTabs.buffers.values())} restore={snapshot=>{const next=restoreEditorRecovery(buffers,snapshot,liveLayout.current);requested.current.clear();liveLayout.current=next.tree;setLayout(next.tree);setFocused(next.focused);}} close={()=>setShowEditorRecovery(false)}/>}
    {showRecovery&&<SourceRecoveryView editorSessions={()=>{setShowRecovery(false);setShowEditorRecovery(true);}} key={"recovery:"+workspaceRoot} buffers={buffers} epoch={()=>changeHistory.stamp()} alive={()=>workspaceIdentity.current===workspaceRoot} acquire={async path=>{
      const identity=workspaceIdentity.current,response=await api.files();if(workspaceIdentity.current!==identity||response.root!==identity)throw new Error("Workspace changed. Read recovery again.");
      const find=(nodes:FileNode[]):FileNode|undefined=>{for(const file of nodes){if(file.path===path&&!file.dir)return file;const nested=find(file.children??[]);if(nested)return nested;}};
      const file=buffers.values.get(path)?.file??find(response.tree);if(!file)throw new Error("Recovery source is not available in the current workspace: "+path);return await buffers.open(file);
    }} adopt={(routes:ResourceEditorRoute<Buffer>[],inverse:string|null)=>{if(inverse)changeHistory.record({kind:"resource",recovery:inverse});requested.current.clear();const next=resourceLayout(liveLayout.current,tabRoutes(routes),resourcePlacements.current);liveLayout.current=next;setLayout(next);void loadFiles();setNotice("Saved baselines and drafts are retained separately.");}} close={()=>{setShowRecovery(false);if(buffer)editorForBuffer(buffer)?.view.focus();}}/>}
    {showConstruction&&<ConstructionReadingView key={"construction:"+workspaceRoot} workspace={buffers.workspace} engineWorkspace={buffers.workspaceId} capture={()=>{const namespace=buffers.workspace,engine=buffers.workspaceId;try{const roster=captureResourceRoster(buffers);return ()=>!!namespace&&buffers.workspace===namespace&&buffers.workspaceId===engine&&workspaceIdentity.current===workspaceRoot&&roster.current();}catch{return ()=>false;}}} terminal={id=>{terminal.id=id;terminal.error="";terminal.publish();openTab("terminal");setShowConstruction(false);}} retainedSources={()=>{const roster=captureResourceRoster(buffers);return {sources:roster.ownership_sources,unaddressed_sources:roster.unaddressed_sources,saved_guards:Object.fromEntries(roster.captures.filter(row=>Object.hasOwn(roster.ownership_sources,row.path)&&!!row.guard).map(row=>[row.path,row.guard!])),missing_sources:roster.captures.filter(row=>row.deleted&&!row.readonly&&!row.transient&&!row.path.startsWith('/')&&!row.buffer.isUntitledDraft).map(row=>row.path)};}} sources={()=>captureResourceRoster(buffers).ownership_sources} navigate={async(point,current)=>{
      const file=buffers.values.get(point.path)?.file??findPath(point.path);if(!file)throw new Error("Source no longer listed. Refresh the construction reading.");
      const departed=currentLocation();
      const location: {offset: number | null} = {offset: null};
      const opened=await open(file,{current,verify:async target=>{
        const source=target.text;
        const hash=[...new Uint8Array(await crypto.subtle.digest("SHA-256",new TextEncoder().encode(source)))].map(byte=>byte.toString(16).padStart(2,"0")).join("");
        location.offset=constructionPointOffset(source,point,hash);
        if(target.text!==source||location.offset===null)throw new Error("Source changed or position is unavailable. Refresh the construction reading.");
      }});
      if(!opened?.current()||location.offset===null)return;
      const offset=location.offset,target=opened.buffer,source=target.text;
      for(let attempt=0;attempt<20;attempt++){if(!opened.current()||target.text!==source)return;const view=editorForBuffer(target)?.view;if(view?.dom.isConnected){if(authoredSource(view.state)!==source)throw new Error("Editor source changed. Refresh the construction reading.");view.dispatch({selection:{anchor:editorOffset(view.state,offset)},scrollIntoView:true});view.focus();recordVisit(departed,point.path,{line:point.line-1,character:point.character});setShowConstruction(false);return;}await new Promise<void>(resolve=>requestAnimationFrame(()=>resolve()));}
      throw new Error("Source opened but its editor is not ready. Try the source link again.");
    }} close={()=>{setShowConstruction(false);if(buffer)editorForBuffer(buffer)?.view.focus();}} />}
    {attributionPath!==null&&<GitAttributionView key={"attribution:"+workspaceRoot} workspace={workspaceRoot} path={attributionPath} close={()=>{setAttributionPath(null);if(buffer)editorForBuffer(buffer)?.view.focus();}} readCommit={(sha,title)=>{setAttributionPath(null);setShowReview(false);setHistoryRequest({kind:'commit',sha,title});setShowHistory(true);}} />}
    <GitHistoryView key={"history:"+workspaceRoot} workspace={workspaceRoot} visible={showHistory} request={historyRequest} openComparison={async (comparison,current)=>{
      const namespace=workspaceIdentity.current,file=buffers.values.get(comparison.path)?.file??findPath(comparison.path);
      if(!file||file.dir)return false;
      const opened=await open(file,{current:()=>current()&&workspaceIdentity.current===namespace});
      if(!opened?.current()||!current()||opened.buffer.file.path!==comparison.path)return false;
      opened.buffer.setGitComparison(comparison);return true;
    }} close={()=>{setShowHistory(false);if(buffer)editorForBuffer(buffer)?.view.focus();}} />
    <GitReviewView agentChoice={()=>({provider:agent.provider,model:agent.model,effort:agent.effort})} key={`git-review:${overlayScope}`} workspace={overlayScope} buffers={buffers} history={changeHistory} alive={overlayCurrent} adopt={routes=>{requested.current.clear();const next=resourceLayout(liveLayout.current,tabRoutes(routes),resourcePlacements.current);liveLayout.current=next;setLayout(next);void loadFiles();}} acquire={async path=>{if(!overlayCurrent())throw new Error("Workspace changed. Prepare the conflict again.");const file=buffers.values.get(path)?.file??findPath(path);if(!file||file.dir)throw new Error("Conflict source is no longer listed. Refresh files and try again.");const target=await buffers.open(file);if(!overlayCurrent())throw new Error("Workspace changed. Prepare the conflict again.");return target;}} visible={showReview || commitPane !== null} pane={showReview ? null : commitPane} close={()=>{if (!showReview) { close("commit"); return; } setShowReview(false);if(buffer)editorForBuffer(buffer)?.view.focus();}} />
  </main></FileProblemNames></BuildProblemsProvider></SourceCoverageProvider></SourceTestGutterProvider></SimpleLanguages>;
}
function openDesktopDirectory() {
  if (!("hickoryDesktopFolderPicker" in window)) return false;
  window.open(new URL("/simple.html?open-directory", location.href), "_blank", "noopener");
  return true;
}

function DirectoryPicker({ folder, children, available, browse, cancel, open }: {
  folder: string; children: FileNode[]; available: boolean;
  browse: (folder: string) => void; cancel: () => void; open: () => void;
}) {
  const dialog = useRef<HTMLDialogElement>(null);
  useEffect(() => { if (!dialog.current?.open) dialog.current?.showModal(); }, []);
  const folders = children.filter(node => node.dir);
  return <dialog ref={dialog} className="workspace-folder-picker" aria-label="Open Directory"
    onCancel={event => { event.preventDefault(); dialog.current?.close(); cancel(); }}>
    <h2>Open Directory</h2>
    <p>{folder || "Workspace root"}</p>
    <button type="button" disabled={!folder} onClick={() => browse(folder.slice(0, Math.max(0, folder.lastIndexOf("/"))))}>Up one folder</button>
    <ul key={folder} aria-label="Folders">{folders.map(node =>
      <li key={node.path}><button type="button" onClick={() => browse(node.path)}>{node.name}</button></li>
    )}</ul>
    {!available && <p role="status">This folder is no longer listed. Choose another folder.</p>}
    <div className="workspace-welcome-actions">
      <button type="button" disabled={!available} onClick={() => { dialog.current?.close(); open(); }}>Open this folder</button>
      <button type="button" onClick={() => { dialog.current?.close(); cancel(); }}>Cancel</button>
    </div>
  </dialog>;
}

function WorkspaceWelcome({ retry, initialError = "" }: { retry: (action: NewFileAction | null) => Promise<string | null>; initialError?: string }) {
  const [connecting, setConnecting] = useState(false);
  const [action, setAction] = useState<NewFileAction | null>(null);
  const [address, setAddress] = useState("");
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  async function retryCurrent(next: NewFileAction | null = null) {
    const url = new URL(location.href);
    if (next) url.searchParams.set("new", next);
    else url.searchParams.delete("new");
    history.replaceState(history.state, "", url);
    setBusy(true);
    setError("");
    const failure = await retry(next);
    if (failure) {
      setError(failure);
      setBusy(false);
      if (next) { setAction(next); setConnecting(true); }
    }
  }
  function connect() {
    let url: URL;
    try {
      url = new URL(address.trim());
      if (!["http:", "https:"].includes(url.protocol) || url.username || url.password ||
          url.pathname !== "/" || url.href.includes("?") || url.href.includes("#") || url.port === "0") {
        throw new Error();
      }
    } catch {
      setError("Enter the server’s HTTP or HTTPS address, without a path or credentials.");
      return;
    }
    if (url.origin === window.location.origin) void retryCurrent(action);
    else {
      const destination = new URL("/simple.html", url);
      if (action) destination.searchParams.set("new", action);
      window.location.assign(destination);
    }
  }
  const pendingReason = busy ? "A connection attempt is in progress." : undefined;
  const connectReason = pendingReason ?? (!address.trim() ? "Enter the workspace server address." : undefined);
  return <main className="workspace-welcome"><AppearanceMenu /><TooltipLayer /><section aria-labelledby="workspace-welcome-title">
    <h1 id="workspace-welcome-title">Welcome to Hickory Docs</h1>
    {connecting ? <form onSubmit={event => { event.preventDefault(); connect(); }}>
      <label htmlFor="workspace-server-address">Workspace server address</label>
      <input id="workspace-server-address" autoFocus required disabled={busy} data-tip={pendingReason} aria-description={pendingReason} value={address}
        placeholder="https://server:port" onChange={event => setAddress(event.target.value)} />
      <div className="workspace-welcome-actions">
        <button type="submit" disabled={!!connectReason} data-tip={connectReason} aria-description={connectReason}>{busy ? "Connecting…" : "Connect"}</button>
        <button type="button" disabled={busy} data-tip={pendingReason} aria-description={pendingReason} onClick={() => { setConnecting(false); setError(""); }}>Back</button>
      </div>
    </form> : <div className="workspace-welcome-actions">
      <button type="button" disabled={busy} data-tip={pendingReason} aria-description={pendingReason} onClick={() => {
        if (!openDesktopDirectory()) void retryCurrent();
      }}>{"hickoryDesktopFolderPicker" in window ? "Open Folder…" : "Open Folder"}</button>
      <button type="button" disabled={busy} onClick={() => { setAction(null); setConnecting(true); setError(""); }}>Open Remote Folder…</button>
      {newFileActions.map(([id, label]) => <button key={id} type="button" disabled={busy} onClick={() => {
        if (id === "file.window") openBlankWindow();
        else void retryCurrent(id);
      }}>{label}</button>)}
    </div>}
    {(error || initialError) && <p role="alert">{error || initialError}</p>}
  </section></main>;
}

type ProjectCoverageTarget = { path: string; language: string };

type ProjectTreeActions = {
  workspace: string;
  current: () => boolean;
  find: (path: string) => FileNode | undefined;
  saved: (path: string) => boolean;
  acquire: (file: FileNode) => Promise<Buffer>;
  built: (input: BuildProblemsInput) => void;
  openCoverage: (target: ProjectCoverageTarget, opener: HTMLButtonElement | null) => void;
  searchProfileMember: (name: string) => void;
};

type ProjectPackage = { name: string; requirement: string | null; conditions: string[] };
type ResolvedPackageDependency = { name: string; requirement: string | null; version: string | null; source?: string };
type ResolvedPackage = { direct?: boolean; name: string; version: string; target: string | null; source?: string; dependencies?: ResolvedPackageDependency[] };
type RestoreReading = { state: "available"; source?: string; packages: ResolvedPackage[] }
  | { state: "missing" }
  | { state: "unavailable"; reason: string };
type ProjectReading = {
  workspace_id: string;
  members?: string[];
  packages?: ProjectPackage[];
  restore?: RestoreReading | null;
  manifest_hash?: string;
  can_restore?: boolean;
  can_resolve?: boolean;
  can_check_updates?: boolean;
  can_read_updates?: boolean;
  can_build?: boolean;
  can_rebuild?: boolean;
  can_clean?: boolean;
  can_publish?: boolean;
  can_pack?: boolean;
  can_test?: boolean;
  coverage?: ProjectCoverageTarget | null;
  can_analyze?: boolean;
  analyze_configurations?: { configuration: string; platform: string; framework?: string }[] | null;
  last_test?: { terminal: string; title: string; exit_code: number | null } | null;
  test_configurations?: { configuration: string; platform: string; framework?: string }[] | null;
  pack_configurations?: { configuration: string; platform: string; framework?: string }[] | null;
  can_edit_members?: boolean;
  configurations?: {configuration: string; platform: string; framework?: string}[];
  can_edit?: boolean;
  shared_versions?: string | null;
};

const resolvedPackageKey = (target: string | null, name: string, version: string, source?: string) =>
  JSON.stringify([target, name, version, source]);

// Keep navigation in the existing popover so following a dependency leaves
// the package search and target filter available for the next inspection.
export function RestorePackages({ reading }: { reading: RestoreReading }) {
  const [shown, setShown] = useState(100);
  const [search, setSearch] = useState("");
  const [target, setTarget] = useState("");
  const [trail, setTrail] = useState<string[]>([]);
  const [relationshipsShown, setRelationshipsShown] = useState(100);
  const details = useRef<HTMLElement>(null);
  const selectedKey = trail.at(-1);
  useEffect(() => {
    const section = details.current;
    if (!section) return;
    section.focus({ preventScroll: true });
    const popover = section.closest<HTMLElement>(".file-project-members");
    if (!popover) return;
    const top = section.getBoundingClientRect().top;
    const bounds = popover.getBoundingClientRect();
    if (top < bounds.top || top > bounds.bottom) popover.scrollTop += top - bounds.top;
  }, [selectedKey]);
  const { packagesById, requiredBy, targets } = useMemo(() => {
    const packagesById = new Map<string, ResolvedPackage>();
    const requiredBy = new Map<string, ResolvedPackage[]>();
    const targets = new Set<string>();
    if (reading.state === "available") for (const item of reading.packages) {
      packagesById.set(resolvedPackageKey(item.target, item.name, item.version, item.source), item);
      if (item.target) targets.add(item.target);
      for (const dependency of item.dependencies ?? []) {
        if (dependency.version === null) continue;
        const key = resolvedPackageKey(item.target, dependency.name, dependency.version, dependency.source);
        const rows = requiredBy.get(key);
        if (rows) rows.push(item);
        else requiredBy.set(key, [item]);
      }
    }
    return { packagesById, requiredBy, targets: [...targets].sort() };
  }, [reading]);

  if (reading.state === "missing") return <p>No saved restore output found.</p>;
  if (reading.state === "unavailable") return <p role="status">{reading.reason}</p>;

  const selected = selectedKey === undefined ? undefined : packagesById.get(selectedKey);
  const requires = selected?.dependencies ?? [];
  const parents = selectedKey === undefined ? [] : requiredBy.get(selectedKey) ?? [];
  const term = search.trim().toLowerCase();
  const matches = reading.packages.filter(item => (!target || item.target === target) &&
    (!term || [item.name, item.version, item.source].some(value => value?.toLowerCase().includes(term))));
  const navigate = (key: string) => {
    setTrail(current => [...current.slice(-99), key]);
    setRelationshipsShown(100);
  };

  return <details>
    <summary>Resolved packages from saved restore output ({reading.packages.length})</summary>
    {reading.source && <p>{reading.source}</p>}
    <label>Search resolved packages <input type="search" value={search} onChange={event => {
      setSearch(event.target.value);
      setShown(100);
    }} /></label>
    {targets.length > 1 && <label>Restore target <select value={target} onChange={event => {
      setTarget(event.target.value);
      setShown(100);
    }}>
      <option value="">All targets</option>
      {targets.map(value => <option key={value}>{value}</option>)}
    </select></label>}
    {selected && <section ref={details} tabIndex={-1} aria-label="Selected package dependencies">
      <strong>{selected.name}</strong> {selected.version}
      {selected.direct !== undefined && <> · {selected.direct ? "Top-level" : "Transitive"}</>}{selected.target && <> · {selected.target}</>}
      {selected.source && <> · {selected.source}</>}
      {" "}{trail.length > 1 && <button type="button" onClick={() => {
        setTrail(current => current.slice(0, -1));
        setRelationshipsShown(100);
      }}>Back to previous package</button>}
      <button type="button" onClick={() => setTrail([])}>Close dependencies</button>
      {!!requires.length && <div><strong>Requires</strong><ul>{requires.slice(0, relationshipsShown).map(dependency => {
        const key = dependency.version === null ? null :
          resolvedPackageKey(selected.target, dependency.name, dependency.version, dependency.source);
        const label = dependency.version ? `${dependency.name} ${dependency.version}` : dependency.name;
        return <li key={JSON.stringify(dependency)}>
          {key !== null && packagesById.has(key) ?
            <button type="button" onClick={() => navigate(key)}>{label}</button> : <>{label} · no matching package in this target</>}
          {dependency.requirement && <> · requires {dependency.requirement}</>}
          {dependency.source && <> · {dependency.source}</>}
        </li>;
      })}</ul></div>}
      {!!parents.length && <div><strong>Required by</strong><ul>{parents.slice(0, relationshipsShown).map(parent => {
        const key = resolvedPackageKey(parent.target, parent.name, parent.version, parent.source);
        return <li key={key}><button type="button" onClick={() => navigate(key)}>{parent.name} {parent.version}{parent.direct !== undefined &&
            (parent.direct ? " · Top-level" : " · Transitive")}</button>
          {parent.source && <> · {parent.source}</>}</li>;
      })}</ul></div>}
      {Math.max(requires.length, parents.length) > relationshipsShown &&
        <button type="button" onClick={() => setRelationshipsShown(count => count + 100)}>Show more dependencies</button>}
    </section>}
    {matches.length === 0 && <p role="status">No resolved packages match.</p>}
    <ul>{matches.slice(0, shown).map(item => {
      const key = resolvedPackageKey(item.target, item.name, item.version, item.source);
      return <li key={key}>
        <strong>{item.name}</strong> {item.version}
        {item.direct !== undefined && <> · {item.direct ? "Top-level" : "Transitive"}</>}{item.target && <> · {item.target}</>}{item.source && <> · {item.source}</>}
        {(item.dependencies?.length || requiredBy.has(key)) ? <>
          {" "}<button type="button" aria-expanded={selectedKey === key}
            aria-label={`Dependencies for ${item.name} ${item.version}${item.target ? ` on ${item.target}` : ""}${item.source ? ` from ${item.source}` : ""}`}
            onClick={() => {
              setTrail(selectedKey === key ? [] : [key]);
              setRelationshipsShown(100);
            }}>Dependencies</button>
        </> : null}
      </li>;
    })}</ul>
    {shown < matches.length && <button type="button" onClick={() => setShown(count => count + 100)}>
      Show more resolved packages
    </button>}
  </details>;
}

type PackageReviewManifest = {path: string; manifest_hash: string};
type PackageUpdate = {name: string; resolved: string; latest: string; target: string;
  review_name?: string; review_manifest?: PackageReviewManifest};

function ProjectFileReading({ file, kind, actions, open }: {
  file: FileNode;
  kind: "projects" | "packages";
  actions: ProjectTreeActions;
  open: (file: FileNode) => void;
}) {
  const opener = useRef<HTMLButtonElement>(null);
  const panel = useRef<HTMLDivElement>(null);
  const sequence = useRef(0);
  const [reading, setReading] = useState<ProjectReading | null>(null);
  const [error, setError] = useState("");
  const restorePending = useRef(false);
  const [restoring, setRestoring] = useState(false);
  const [restoreError, setRestoreError] = useState("");
  const [packageUpdates, setPackageUpdates] = useState<PackageUpdate[] | null>(null);
  const [checkingUpdates, setCheckingUpdates] = useState(false);
  const [packageName, setPackageName] = useState("");
  const [memberPath, setMemberPath] = useState("");
  const [packageVersion, setPackageVersion] = useState("");
  const packageVersionInput = useRef<HTMLInputElement>(null);
  const [planning, setPlanning] = useState(false);
  const [buildChoice, setBuildChoice] = useState("");
  const [packChoice, setPackChoice] = useState("");
  const [testChoice, setTestChoice] = useState("");
  const [analyzeChoice, setAnalyzeChoice] = useState("");
  useEffect(() => { panel.current?.setAttribute("popover", "auto"); }, []);

  async function inspect(anchor: HTMLButtonElement) {
    const popover = panel.current;
    if (!popover || !actions.current()) return;
    if (popover.matches(":popover-open")) {
      sequence.current++;
      popover.hidePopover();
      return;
    }
    const bounds = anchor.getBoundingClientRect();
    popover.style.left = Math.max(8, Math.min(bounds.left, window.innerWidth - 328)) + "px";
    popover.style.top = Math.max(8, Math.min(bounds.bottom + 4, window.innerHeight - 220)) + "px";
    setReading(null);
    setError("");
    setRestoreError("");
    setMemberPath("");
    setPackageUpdates(null);
    setPackageName("");
    setPackageVersion("");
    setBuildChoice("");
    setPackChoice("");
    setTestChoice("");
    setAnalyzeChoice("");
    popover.showPopover();
    const choice = ++sequence.current;
    const current = () => panel.current === popover && popover.matches(":popover-open")
      && choice === sequence.current && actions.current();
    try {
      const query = new URLSearchParams({ manifest: file.path, workspace_id: actions.workspace });
      const route = kind === "projects" ? "/api/project-members" : "/api/project-packages";
      const result = await request<ProjectReading>("GET", route + "?" + query);
      if (current() && result.workspace_id === actions.workspace) setReading(result);
    } catch (cause) {
      if (current()) setError(String(cause));
    }
  }

  async function startManifestCommand(result: ProjectReading, action: "build" | "rebuild" | "clean" | "publish" | "pack" | "test" | "analyze" | "restore" | "resolve" | "check-updates" | "update-report", repeatTest?: string) {
    const popover = panel.current;
    const choice = sequence.current;
    if (!popover?.matches(":popover-open") || !actions.current() || !actions.saved(file.path)
      || !result.manifest_hash || restorePending.current || (action === "build" && !result.can_build)
      || (action === "rebuild" && !result.can_rebuild)
      || (action === "clean" && !result.can_clean)
      || (action === "publish" && !result.can_publish)
      || (action === "pack" && !result.can_pack)
      || (action === "test" && !result.can_test)
      || (action === "analyze" && !result.can_analyze)
      || (action === "resolve" && !result.can_resolve)
      || (action === "check-updates" && !result.can_check_updates)
      || (action === "update-report" && !result.can_read_updates)) return;
    restorePending.current = true;
    setRestoring(true);
    setRestoreError("");
    const current = () => panel.current === popover && popover.matches(":popover-open")
      && choice === sequence.current && actions.current();
    try {
      if (action === "update-report") {
        setCheckingUpdates(true);
        setPackageUpdates(null);
        const report = await request<{workspace_id: string; updates: PackageUpdate[]}>("POST", "/api/project-packages/update-report", {
          manifest: file.path, workspace_id: actions.workspace, manifest_hash: result.manifest_hash,
        });
        if (current() && actions.saved(file.path) && report.workspace_id === actions.workspace) {
          setPackageUpdates(report.updates);
        }
        return;
      }
      const projectCommand = action === "build" || action === "rebuild" || action === "clean" || action === "publish" || action === "pack" || action === "test" || action === "analyze";
      const actionConfigurations = action === "pack" ? result.pack_configurations
        : action === "test" ? result.test_configurations : action === "analyze" ? result.analyze_configurations : null;
      const selected = actionConfigurations ? (action === "pack" ? packChoice : action === "test" ? testChoice : analyzeChoice) : buildChoice;
      const configurations = actionConfigurations ?? result.configurations;
      const route = projectCommand ? "/api/project-members/build" : `/api/project-packages/${action}`;
      const terminal = await request<{ id: string; title: string }>("POST", route, {
        manifest: file.path,
        workspace_id: actions.workspace,
        manifest_hash: result.manifest_hash,
        ...(projectCommand && repeatTest == null && selected !== "" ? {configuration: configurations?.[Number(selected)]} : {}),
        ...(repeatTest != null ? {repeat_test: repeatTest} : {}),
        ...(projectCommand && action !== "build" ? {operation: action} : {}),
      });
      if (current()) {
        popover.hidePopover();
        if (projectCommand && action !== "clean") actions.built({workspace_id: actions.workspace, manifest: file.path, terminal: terminal.id});
        showTerminalRequest(terminal.id, terminal.title);
      }
    } catch (cause) {
      if (current()) setRestoreError(String(cause));
    } finally {
      restorePending.current = false;
      setRestoring(false);
      setCheckingUpdates(false);
    }
  }

  function selectPackage(name: string) {
    const input = packageVersionInput.current;
    const editor = input?.closest("details");
    if (!actions.current() || !input || !editor) return;
    if (packageName !== name) {
      setPackageName(name);
      setPackageVersion("");
    }
    editor.open = true;
    input.focus();
  }

  async function reviewPackage(result: ProjectReading, kind: "set" | "remove",
    update?: {name: string; version: string; manifest?: PackageReviewManifest}) {
    const target = update?.manifest ? actions.find(update.manifest.path) : file;
    const manifestHash = update?.manifest?.manifest_hash ?? result.manifest_hash;
    if (!target || target.dir || (update?.manifest && result.shared_versions !== target.path)) return;
    const name = (update?.name ?? packageName).trim();
    const version = (update?.version ?? packageVersion).trim();
    if (!name || (kind === "set" && !version)) return;
    const change = kind === "set" ? {kind, name, version} : {kind, name};
    await reviewManifestChange(target, manifestHash, "/api/project-packages/plan", {change},
      kind === "set" ? `Set ${name} to ${version}` : `Remove ${name}`);
  }

  async function reviewMember(result: ProjectReading, member: string, operation: "add" | "remove") {
    if (!result.can_edit_members || !member) return;
    if (operation === "add") {
      const listed = actions.find(member);
      if (!listed || listed.dir) return;
    }
    await reviewManifestChange(file, result.manifest_hash, "/api/project-members/plan", {member, operation},
      `${operation === "add" ? "Add" : "Remove"} ${member} ${operation === "add" ? "to" : "from"} ${file.name}`);
  }

  async function reviewManifestChange(target: FileNode, manifestHash: string | undefined, route: string,
    operation: Record<string, unknown>, title: string) {
    const popover = panel.current;
    const choice = sequence.current;
    if (!popover?.matches(":popover-open") || !actions.current() || !actions.saved(file.path)
      || !actions.saved(target.path) || !manifestHash || restorePending.current) return;
    restorePending.current = true;
    setPlanning(true);
    setRestoreError("");
    const current = () => panel.current === popover && popover.matches(":popover-open")
      && choice === sequence.current && actions.current() && actions.saved(file.path) && actions.saved(target.path);
    try {
      const proposal = await request<{ workspace_id: string; before: string; after: string }>("POST", route, {
        manifest: target.path,
        workspace_id: actions.workspace,
        manifest_hash: manifestHash,
        ...operation,
      });
      if (!current() || proposal.workspace_id !== actions.workspace) return;
      const buffer = await actions.acquire(target);
      if (!current() || buffer.text !== proposal.before || buffer.readonly || buffer.resourceDeleted)
        throw new Error("The project changed or is read-only. Reopen the package list before editing.");
      requestWorkspaceProposal(title, {
        changes: {[documentUri(target.path)]: [{
          range: {start: {line: 0, character: 0}, end: utf16ToPosition(proposal.before, proposal.before.length)},
          newText: proposal.after,
        }]},
      }, new Map([[target.path, proposal.before]]));
      popover.hidePopover();
    } catch (cause) {
      if (current()) setRestoreError(String(cause));
    } finally {
      restorePending.current = false;
      setPlanning(false);
    }
  }

  function list(result: ProjectReading) {
    if (kind === "packages") {
      const packages = result.packages ?? [];
      const shared = result.shared_versions ? actions.find(result.shared_versions) : undefined;
      return <>
        {packages.length === 0 ? <p>No package references declared in this file.</p>
          : <><p>Declared package references</p><ul>{packages.map((item, index) =>
            <li key={index}>
              {result.can_edit ? <button type="button" disabled={restoring || planning || !actions.saved(file.path)}
                aria-label={`Edit ${item.name}`} onClick={() => selectPackage(item.name)}>{item.name}</button>
                : <strong>{item.name}</strong>}{item.requirement && <> {item.requirement}</>}
              {item.conditions.map((condition, conditionIndex) => <div key={conditionIndex}>{condition}</div>)}
            </li>)}</ul></>}
        {result.shared_versions && <button type="button" disabled={!shared || shared.dir}
          title={result.shared_versions} onClick={() => {
            const central = result.shared_versions && actions.find(result.shared_versions);
            if (central && !central.dir && actions.current()) {
              panel.current?.hidePopover();
              open(central);
            }
          }}>Open shared package versions</button>}
        {result.restore && <RestorePackages reading={result.restore} />}
        {result.can_restore && <button type="button" disabled={restoring || planning || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the project before restoring packages"}
          onClick={() => void startManifestCommand(result, "restore")}>Restore packages</button>}
        {result.can_resolve && <button type="button" disabled={restoring || planning || !actions.saved(file.path)}
          title={actions.saved(file.path) ? "Update the lockfile and installed packages from saved requirements" : "Save the project before resolving packages"}
          onClick={() => void startManifestCommand(result, "resolve")}>Resolve packages</button>}
        {result.can_check_updates && <button type="button" disabled={restoring || planning || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the project before checking for updates"}
          onClick={() => void startManifestCommand(result, "check-updates")}>{result.can_read_updates ? "Check in Terminal" : "Check for package updates"}</button>}
        {result.can_read_updates && <button type="button" disabled={restoring || planning || !actions.saved(file.path)}
          onClick={() => void startManifestCommand(result, "update-report")}>Check for package updates</button>}
        {checkingUpdates && <p role="status">Checking package updates…</p>}
        {packageUpdates && actions.saved(file.path) && <section aria-label="Package updates">
          {packageUpdates.length === 0 ? <p>No package updates reported.</p> : <ul>{packageUpdates.map((update, index) => {
            const reviewName = update.review_name;
            return <li key={index}>
              <strong>{update.name}</strong> {update.resolved} → {update.latest} · {update.target}
              {result.can_edit && reviewName && <button type="button"
                disabled={restoring || planning || (!!update.review_manifest
                  && (!shared || shared.dir || !actions.saved(shared.path)))}
                onClick={() => void reviewPackage(result, "set", {name: reviewName, version: update.latest, manifest: update.review_manifest})}>
                Review {update.name} {update.latest}{update.review_manifest && ` in ${update.review_manifest.path}`}
              </button>}
            </li>;
          })}</ul>}
        </section>}
        {result.can_edit && <details>
          <summary>Edit package references</summary>
          <label>Package ID <input value={packageName} onChange={event => setPackageName(event.target.value)} disabled={planning} /></label>
          <label>Version <input ref={packageVersionInput} value={packageVersion} onChange={event => setPackageVersion(event.target.value)} disabled={planning} /></label>
          <button type="button" disabled={planning || restoring || !actions.saved(file.path) || !packageName.trim() || !packageVersion.trim()}
            onClick={() => void reviewPackage(result, "set")}>Review add or update</button>
          <button type="button" disabled={planning || restoring || !actions.saved(file.path) || !packageName.trim()}
            onClick={() => void reviewPackage(result, "remove")}>Review removal</button>
        </details>}
        {restoreError && <p role="status">{restoreError}</p>}
      </>;
    }

    const members = result.members ?? [];
    const editingDisabled = restoring || planning || !actions.saved(file.path);
    const candidatePath = memberPath.trim();
    const candidate = candidatePath ? actions.find(candidatePath) : undefined;
    return <>{!members.length && <p role="status">This manifest declares no projects.</p>}
    {members.map(path => {
      const available = actions.find(path);
      return <div key={path}><button type="button" disabled={!available || available.dir}
        title={available && !available.dir ? path : "Project file is absent from Files"}
        onClick={() => {
          if (!actions.current()) return;
          const member = actions.find(path);
          if (member && !member.dir) {
            panel.current?.hidePopover();
            open(member);
          }
        }}>{path}</button>
        {result.can_edit_members && <button type="button" disabled={editingDisabled}
          aria-label={`Review removal of ${path}`} onClick={() => void reviewMember(result, path, "remove")}>Remove…</button>}
      </div>;
    })}
      {result.can_edit_members && <div>
        <label>Existing project path <input value={memberPath} disabled={editingDisabled}
          onChange={event => setMemberPath(event.target.value)} /></label>
        <button type="button" disabled={editingDisabled || !candidate || candidate.dir || members.includes(candidatePath)}
          onClick={() => void reviewMember(result, candidatePath, "add")}>Review add project</button>
      </div>}
      {result.last_test && <button type="button" onClick={() => {
        if (!result.last_test || !actions.current()) return;
        panel.current?.hidePopover();
        showTerminalRequest(result.last_test.terminal, result.last_test.title);
      }}>{result.last_test.exit_code == null ? "Last test terminal" : `Last test terminal · exit ${result.last_test.exit_code}`}</button>}
      {result.coverage && <button type="button"
        disabled={restoring || !actions.saved(file.path)}
        title={actions.saved(file.path) ? undefined : "Save the manifest before opening its test coverage"}
        onClick={() => {
          if (!actions.current() || !result.coverage) return;
          panel.current?.hidePopover();
          actions.openCoverage(result.coverage, opener.current);
        }}>Tests and coverage</button>}
      {result.can_test && result.last_test?.exit_code != null && <button type="button"
        disabled={restoring || !actions.saved(file.path)}
        onClick={() => void startManifestCommand(result, "test", result.last_test?.terminal)}>Rerun last test</button>}
      {(result.can_build || result.can_rebuild || result.can_clean || result.can_publish || result.can_pack || result.can_test || result.can_analyze) && <>
        {!!result.configurations?.length && <label>Build configuration <select aria-label="Build configuration" value={buildChoice} disabled={restoring}
          onChange={event => setBuildChoice(event.target.value)}>
          <option value="">Default</option>
          {result.configurations.map((choice, index) => <option key={index} value={index}>
            {[choice.configuration, choice.platform, choice.framework].filter(Boolean).join(" · ")}
          </option>)}
        </select></label>}
        {result.can_build && <button type="button" disabled={restoring || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the manifest before building"}
          onClick={() => void startManifestCommand(result, "build")}>{restoring ? "Starting build…" : "Build"}</button>}
        {result.can_rebuild && <button type="button" disabled={restoring || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the manifest before rebuilding"}
          onClick={() => void startManifestCommand(result, "rebuild")}>Rebuild</button>}
        {result.can_clean && <button type="button" disabled={restoring || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the manifest before cleaning"}
          onClick={() => void startManifestCommand(result, "clean")}>Clean</button>}
        {result.can_publish && <button type="button" disabled={restoring || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the manifest before publishing"}
          onClick={() => void startManifestCommand(result, "publish")}>Publish</button>}
        {result.can_pack && !!result.pack_configurations?.length && <label>Pack configuration <select aria-label="Pack configuration" value={packChoice} disabled={restoring}
          onChange={event => setPackChoice(event.target.value)}>
          <option value="">Default</option>
          {result.pack_configurations.map((choice, index) => <option key={index} value={index}>
            {[choice.configuration, choice.platform, choice.framework].filter(Boolean).join(" · ")}
          </option>)}
        </select></label>}
        {result.can_pack && <button type="button" disabled={restoring || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the manifest before packing"}
          onClick={() => void startManifestCommand(result, "pack")}>Pack</button>}
        {result.can_test && !!result.test_configurations?.length && <label>Test configuration <select aria-label="Test configuration" value={testChoice} disabled={restoring}
          onChange={event => setTestChoice(event.target.value)}>
          <option value="">Default</option>
          {result.test_configurations.map((choice, index) => <option key={index} value={index}>
            {[choice.configuration, choice.platform, choice.framework].filter(Boolean).join(" · ")}
          </option>)}
        </select></label>}
        {result.can_test && <button type="button" disabled={restoring || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the manifest before testing"}
          onClick={() => void startManifestCommand(result, "test")}>Test</button>}
        {result.can_analyze && !!result.analyze_configurations?.length && <label>Analyze configuration <select aria-label="Analyze configuration" value={analyzeChoice} disabled={restoring}
          onChange={event => setAnalyzeChoice(event.target.value)}>
          <option value="">Default</option>
          {result.analyze_configurations.map((choice, index) => <option key={index} value={index}>
            {[choice.configuration, choice.platform, choice.framework].filter(Boolean).join(" · ")}
          </option>)}
        </select></label>}
        {result.can_analyze && <button type="button" disabled={restoring || !actions.saved(file.path)}
          title={actions.saved(file.path) ? undefined : "Save the manifest before analysis"}
          onClick={() => void startManifestCommand(result, "analyze")}>Analyze</button>}
      </>}
      {restoreError && <p role="status">{restoreError}</p>}
    </>;
  }

  return <>
    <button ref={opener} type="button" aria-label={`Show ${kind} in ${file.name}`} aria-haspopup="dialog"
      onClick={event => void inspect(event.currentTarget)} disabled={!actions.workspace}>⋯</button>
    <div ref={panel} role="dialog" aria-label={`${kind === "projects" ? "Projects" : "Packages"} in ${file.name}`}
      className="file-project-members">
      {error ? <p role="status">{error}</p> : reading === null
        ? <p role="status">Reading {kind}…</p> : list(reading)}
    </div>
  </>;
}

function FileRenameDialog({file, close, review}: {file: FileNode; close: () => void; review: (name: string) => void}) {
  const dialog = useRef<HTMLDialogElement>(null);
  const [name, setName] = useState(file.name);
  const error = fileRenameError(name);
  useEffect(() => { dialog.current?.showModal(); }, []);
  return <dialog ref={dialog} className="workspace-folder-picker" aria-label={`Rename ${file.path}`}
    onCancel={close}>
    <form onSubmit={event => { event.preventDefault(); if (name.trim() && name !== file.name && !error) review(name); }}>
      <label>New name <input autoFocus value={name} onChange={event => setName(event.target.value)} /></label>
      {error && <p role="alert">{error}</p>}
      <button type="button" onClick={close}>Cancel</button>
      <button disabled={!name.trim() || name === file.name || !!error}>Review rename</button>
    </form>
  </dialog>;
}

function Tree({ nodes, open, projectActions, coverage, menu, buffers, gitPaths, expandedPath }: {
  expandedPath?: string;
  nodes: FileNode[];
  open: (file: FileNode) => void;
  projectActions: ProjectTreeActions;
  coverage: Map<string, number>;
  menu: (event: ReactMouseEvent<HTMLElement>, file: FileNode) => void;
  buffers: Buffers;
  gitPaths?: ReadonlySet<string>;
}) {
  return <ul>{nodes.map(node => {
    const count = coverage.get(node.path);
    const badge = count ? <span className="spec-tree-count" aria-hidden="true">{count}</span> : null;
    const description = count ? `${count} matching coverage ${count === 1 ? "entry" : "entries"}` : undefined;
    return <li key={node.path}>{node.dir
    ? <details open={node.path === "" || expandedPath === node.path || expandedPath?.startsWith(node.path + "/") || undefined}><summary aria-description={description} onContextMenu={event => menu(event, node)}>{node.name}{badge}</summary><Tree nodes={node.children ?? []} expandedPath={expandedPath} open={open} projectActions={projectActions} coverage={coverage} menu={menu} buffers={buffers} gitPaths={gitPaths} /></details>
    : <span className={node.project_members || node.project_packages || node.project_profile ? "file-project-row" : undefined}>
      <button title={node.path} aria-description={description} onClick={() => open(node)} onContextMenu={event => menu(event, node)}>
        <FileName name={node.name} path={node.path} dirty={buffers.values.get(node.path)?.dirty} gitPaths={gitPaths} />{badge}
      </button>
      {node.project_members && <ProjectFileReading file={node} kind="projects" actions={projectActions} open={open} />}
      {node.project_packages && <ProjectFileReading file={node} kind="packages" actions={projectActions} open={open} />}
      {node.project_profile && <PerformanceTools key={projectActions.workspace}
        path={node.path} searchMember={projectActions.searchProfileMember} contextual disabled={!projectActions.workspace || !projectActions.saved(node.path)} />}
    </span>}</li>;
  })}</ul>;
}
interface LayoutProps {
  node: Layout; compact: boolean; compactGroup: string | undefined; pins: ReadonlySet<string>;
  collapsedFilesPane: string | null; focused: string; focus: (id: string) => void; label: (tab: string) => string; title: (tab: string) => import("react").ReactNode;
  paneHost: (group: string) => HTMLDivElement; close: (tab: string) => void;
  fileMenu: (event: ReactMouseEvent<HTMLElement>, tab: string) => void;
  drop: (tab: string, target: string, before?: string) => void; activate: (group: string, tab: string) => void;
  dock: (tab: string, target: string, edge: Edge) => void;
  resize: (id: string, ratio: number) => void;
}
function useRevealTab(layout: Layout, active: string | null, pins: ReadonlySet<string>) {
  const tabStrip = useRef<HTMLDivElement>(null);
  useEffect(() => {
    const strip = tabStrip.current;
    if (!strip) return;
    const reveal = () => {
      const tab = strip.querySelector<HTMLElement>('[role="tab"][aria-selected="true"]')?.parentElement;
      if (!tab) return;
      const bounds = strip.getBoundingClientRect(), item = tab.getBoundingClientRect();
      if (item.left < bounds.left) strip.scrollLeft -= bounds.left - item.left;
      else if (item.right > bounds.right) strip.scrollLeft += item.right - bounds.right;
    };
    reveal();
    const observer = new ResizeObserver(reveal); observer.observe(strip);
    const selected = strip.querySelector('[role="tab"][aria-selected="true"]')?.parentElement; if (selected) observer.observe(selected);
    return () => observer.disconnect();
  }, [layout, active, pins]);
  return tabStrip;
}

function MobileTabs({ layout, active, pins, label, activate }: {
  layout: Layout; active: string | null; pins: ReadonlySet<string>; label: LayoutProps["label"]; activate: LayoutProps["activate"];
}) {
  const scroll = useRevealTab(layout, active, pins);
  const tabs = groups(layout).flatMap(group => group.tabs.filter(tab => tab !== "files").map(tab => ({ tab, group: group.id })));
  const header = ({ tab, group }: typeof tabs[number]) =>
    <div className="tab" key={tab} data-active={tab === active}>
      <button role="tab" title={label(tab)} aria-selected={tab === active} onClick={() => activate(group, tab)}>{label(tab)}</button>
    </div>;
  return <div className="tabs" role="tablist" aria-label="Pane tabs">
    <div className="pinned-tabs">{tabs.filter(({ tab }) => pins.has(tab)).map(header)}</div>
    <div className="scrolling-tabs" ref={scroll}>{tabs.filter(({ tab }) => !pins.has(tab)).map(header)}</div>
  </div>;
}

function LayoutView(props: LayoutProps) {
  const { node } = props;
  const host = useRef<HTMLDivElement>(null);
  const panel = useRef<HTMLDivElement | null>(null);
  const splitDrag = useRef<{ pointer: number; position: number; ratio: number; length: number } | null>(null);
  const [edge, setEdge] = useState<Edge | null>(null);
  const [overPane, setOverPane] = useState(false);
  const [dropBefore, setDropBefore] = useState<string | null>(null);
  useEffect(() => {
    const clear = () => { setEdge(null); setOverPane(false); setDropBefore(null); };
    window.addEventListener("dragend", clear);
    return () => window.removeEventListener("dragend", clear);
  }, []);
  const tabStrip = useRevealTab(node, isGroup(node) ? node.active : null, props.pins);
  useLayoutEffect(() => {
    const element = panel.current;
    if (!element || !isGroup(node)) return;
    const dragOver = (event: DragEvent) => {
      if (!event.dataTransfer?.types.includes("application/x-hickory-tab")) return;
      event.preventDefault();
      event.stopPropagation();
      setOverPane(true);
      const rect = element.getBoundingClientRect();
      setEdge(dropEdge((event.clientX - rect.left) / rect.width, (event.clientY - rect.top) / rect.height));
      event.dataTransfer.dropEffect = "move";
    };
    const dragLeave = (event: DragEvent) => {
      if (!(event.relatedTarget instanceof Node) || !element.contains(event.relatedTarget)) {
        setEdge(null);
        setOverPane(false);
      }
    };
    const dropTab = (event: DragEvent) => {
      if (!event.dataTransfer?.types.includes("application/x-hickory-tab")) return;
      event.preventDefault();
      event.stopPropagation();
      setEdge(null);
      setOverPane(false);
      const rect = element.getBoundingClientRect();
      const selected = dropEdge((event.clientX - rect.left) / rect.width, (event.clientY - rect.top) / rect.height);
      const tab = event.dataTransfer.getData("application/x-hickory-tab");
      if (selected) props.dock(tab, node.id, selected);
      else props.drop(tab, node.id);
    };
    element.addEventListener("dragover", dragOver, true);
    element.addEventListener("dragleave", dragLeave);
    element.addEventListener("drop", dropTab, true);
    return () => {
      element.removeEventListener("dragover", dragOver, true);
      element.removeEventListener("dragleave", dragLeave);
      element.removeEventListener("drop", dropTab, true);
    };
  });

  const tabHeader = (tab: string, group: string, active: boolean) => <div className="tab" data-active={active}
    data-drop-before={dropBefore === tab} key={tab} draggable
    onContextMenu={event => props.fileMenu(event, tab)}
    onDragStart={event => { event.dataTransfer.effectAllowed = "move"; event.dataTransfer.setData("application/x-hickory-tab", tab); }}
    onDragEnd={() => setDropBefore(null)}
    onDragLeave={() => setDropBefore(current => current === tab ? null : current)}
    onDragOver={event => {
      if (event.dataTransfer.types.includes("application/x-hickory-tab")) {
        event.preventDefault(); event.stopPropagation(); event.dataTransfer.dropEffect = "move"; setDropBefore(tab);
      }
    }}
    onDrop={event => {
      event.preventDefault(); event.stopPropagation(); setDropBefore(null);
      props.drop(event.dataTransfer.getData("application/x-hickory-tab"), group, tab);
    }}>
    <button role="tab" title={props.label(tab)} aria-selected={active} onClick={() => props.activate(group, tab)}>{props.title(tab)}</button>
    <button aria-label={`Close ${props.label(tab)}`} onClick={() => props.close(tab)}>×</button>
  </div>;

  if (isGroup(node)) return <section className={`group ${props.focused === node.id ? "focused" : ""}`}
    data-pane-group={node.id} data-compact-visible={props.compactGroup === node.id}
    style={props.collapsedFilesPane === node.id ? {visibility: "hidden"} : undefined} onFocusCapture={() => props.focus(node.id)}>
    <div className="tabs" role="tablist" aria-label="Pane tabs"
      onDragOver={event => { if (event.dataTransfer.types.includes("application/x-hickory-tab")) { event.preventDefault(); event.dataTransfer.dropEffect = "move"; } }}
      onDrop={event => { event.preventDefault(); setDropBefore(null); props.drop(event.dataTransfer.getData("application/x-hickory-tab"), node.id); }}>

      <div className="pinned-tabs">{node.tabs.filter(tab => props.pins.has(tab)).map(tab => tabHeader(tab, node.id, tab === node.active))}</div>
      <div ref={tabStrip} className="scrolling-tabs">{node.tabs.filter(tab => !props.pins.has(tab)).map(tab => tabHeader(tab, node.id, tab === node.active))}</div>
    </div>
    <div className="pane" role="tabpanel" ref={element => {
      panel.current = element;
      if (element) {
        const content = props.paneHost(node.id);
        if (content.parentElement !== element) element.prepend(content);
      }
    }} data-drop-edge={overPane ? edge ?? "center" : undefined} onPointerDown={() => props.focus(node.id)}>
      {(!node.active || (props.compact && node.active === "files")) && <div className="pane-with-status">
        <p className="empty">{props.compact ? "Open a file from Files" : "Open a file or move a tab here"}</p><div className="pane-status" />
      </div>}
      {overPane && <div className={`pane-drop-preview ${edge ?? "center"}`} aria-hidden="true" />}
    </div>
  </section>;
  const horizontal = node.axis === "horizontal";
  const ratio = node.ratio;
  const at = (event: React.PointerEvent) => horizontal ? event.clientX : event.clientY;
  // Capture a baseline so pressing anywhere on the grip keeps the split still
  // until the pointer moves. Pointer capture follows the drag across panes.
  function beginSplitResize(event: React.PointerEvent<HTMLDivElement>) {
    if (event.button !== 0 || splitDrag.current || !host.current) return;
    const rect = host.current.getBoundingClientRect();
    const length = (horizontal ? rect.width : rect.height) - 6;
    if (length <= 0) return;
    event.preventDefault();
    splitDrag.current = { pointer: event.pointerId, position: at(event), ratio, length };
    event.currentTarget.setPointerCapture(event.pointerId);
    event.currentTarget.dataset.resizing = "true";
  }
  function moveSplitResize(event: React.PointerEvent<HTMLDivElement>) {
    const drag = splitDrag.current;
    if (drag?.pointer !== event.pointerId) return;
    props.resize(node.id, Math.max(.1, Math.min(.9, drag.ratio + (at(event) - drag.position) / drag.length)));
  }
  function endSplitResize(event: React.PointerEvent<HTMLDivElement>) {
    if (splitDrag.current?.pointer !== event.pointerId) return;
    splitDrag.current = null;
    delete event.currentTarget.dataset.resizing;
  }
  const firstHidden = props.collapsedFilesPane === node.first.id;
  const secondHidden = props.collapsedFilesPane === node.second.id;
  const collapsed = firstHidden || secondHidden;
  const tracks = firstHidden ? "0px 0px minmax(0,1fr)" : secondHidden ? "minmax(0,1fr) 0px 0px"
    : `minmax(0,${node.ratio}fr) 6px minmax(0,${1 - node.ratio}fr)`;
  return <div ref={host} className={`split ${node.axis}`} style={{ gridTemplateColumns: horizontal ? tracks : undefined, gridTemplateRows: horizontal ? undefined : tracks }}>
    <LayoutView {...props} node={node.first} />
    <div className="resize workspace-resize-grip" role="separator" style={collapsed ? {visibility: "hidden"} : undefined} tabIndex={collapsed ? -1 : 0} aria-label="Resize panes" aria-orientation={horizontal ? "vertical" : "horizontal"} aria-valuenow={Math.round(node.ratio * 100)}
      onPointerDown={beginSplitResize} onPointerMove={moveSplitResize}
      onLostPointerCapture={endSplitResize} onPointerUp={endSplitResize} onPointerCancel={endSplitResize} onKeyDown={event => { const delta = ["ArrowRight", "ArrowDown"].includes(event.key) ? .05 : ["ArrowLeft", "ArrowUp"].includes(event.key) ? -.05 : 0; if (delta) { event.preventDefault(); props.resize(node.id, Math.max(.1, Math.min(.9, node.ratio + delta))); } }} />
    <LayoutView {...props} node={node.second} />
  </div>;
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

The browser shows its own stamp before the first engine reply. Poll outside
the editor lifecycle and abort on unmount. A failed read replaces a previous
verdict so a disconnected browser cannot keep claiming Latest. Read the details
in View, including in the Linux and Windows webviews.

Recorded instruction inspection opens from the document status bar and loads
only on demand. The current editor revision owns the request, and a guarded
session reveal checks the exact prompt element before navigating. Neither
operation remounts the editor to insert analysis.

Review the immediate instruction and the originating goal independently by
selecting their evidence. A review writes to history with the prompt anchor
and the latest event the reader saw. A pending read or write cannot replace
the view after the reader switches prompts or changes the source.

Keep the Specification Coverage reading in one floating inspector. A status-bar
click opens the file-wide reading. A gutter click opens the selected passage
beside the source line, using the existing overflow trigger when the icon came
from its grid. Include the passage's verification evidence even when another
metric supplies the current inline marks. A click from an obsolete source
revision cannot move the reading to a different document.

<ui:copy id="dev-browser-status-view">

type DevBuildReading = { backend: string; checkout: string; verdict: string };

function AuthoredDocumentPane({ buffer, current, onNativeFocus, navigatePrompt, navigateEvidence, sendDecision, metric, selectMetric, visited, visit, publishCoverage }: {
  buffer: Buffer;
  current: () => boolean;
  onNativeFocus: () => void;
  navigatePrompt: (session: string, prompt: RecordedPrompt, current: () => boolean) => Promise<boolean>;
  navigateEvidence: (anchor: CoverageAnchor, current: () => boolean) => Promise<boolean>;
  sendDecision?: (change: DecisionCommand) => Promise<void>;
  metric: CoverageMeasure; selectMetric: (metric: CoverageMeasure) => void;
  visited: string; visit: (id: string) => void; publishCoverage: (graph: CoverageGraph | undefined) => void;
}) {
  useSyncExternalStore(buffer.subscribe, buffer.snapshot);
  const mountedPath = current() && !buffer.transient && !buffer.isUntitledDraft && buffer.startupWorkspace === undefined
    ? buffer.file.path : null;
  const path = buffer.dirty ? null : mountedPath;
  const reading = useRecordedAuthorship(path, buffer.text, buffer.hash);
  const { graph, notice, refresh } = useSpecificationCoverage(buffer, mountedPath, current, publishCoverage);
  const projection = useMemo(() => projectCoverage(graph, metric), [graph, metric]);
  const [inspectAt, setInspectAt] = useState<PassageInspection>();
  const passages = useMemo(() => projection.passages.filter(row => row.anchor.path === path && graph?.passage_sources?.[path] === graph?.source_sha256),
    [projection, path, graph]);
  return <div className="pane-with-status">
    <Document buffer={buffer} current={current} onNativeFocus={onNativeFocus} authorship={reading} specificationPassages={passages}
      inspectSpecification={(id, anchor) => setInspectAt({ id, anchor, revision: buffer.sourceRevision })} />
    <footer className="pane-status document-pane-status" aria-label="Document status">
      <EditorStatus buffer={buffer} />
      <AuthorshipLegend source={buffer.text} reading={reading} />
      <RecordedInstructionInspection buffer={buffer} path={path} current={current} navigate={navigatePrompt} />
      <SpecificationCoverageInspection buffer={buffer} path={path} current={current} navigate={navigateEvidence} sendDecision={sendDecision}
        graph={graph} notice={notice} refresh={refresh} metric={metric} selectMetric={selectMetric}
        passages={projection.passages} visited={visited} visit={visit} inspectAt={inspectAt} />
    </footer>
  </div>;
}

</ui:copy>

### Open saved coverage from document status

Use the metric to select an entry, then follow incoming and outgoing graph
links beside the text. For decision actions, show the affected artifacts
before the reviewer records a choice over the existing exclusive workspace
connection. Validate both the editor revision and the target
passage when navigating. The status action and floating surface borrow the
existing document buffer. The saved reading refreshes even when the inspector
is closed. File counts deduplicate logical entries, including when a generated
copy is in the same folder. Navigation retains the selected metric as it opens
a file and verifies the passage again at the destination. For a literate
owner omitted from Files, resolve the indexed document at its exact path
through the existing confined source read and confirm the mounted workspace
identity before opening its editing room.

The selected Coverage passage can show its recorded stages beside its existing
named-test results. Show the relationship to the current revision before the
original outcome, and keep older attempts available in their own rows. Open a
verifier through the existing passage navigation only when the graph resolved
its saved revision.

<ui:copy id="browser-recorded-verification">
type RecordedRevision = { id: string; revision: string };
type RecordedCandidate = { kind: "source"; commit: RecordedRevision } |
  { kind: "deployment"; deployment: RecordedRevision; artifact_sha256: string };
type RecordedArtifact = { uri: string; revision: string; visibility: "selected_for_publication" | "restricted" };
type RecordedObservation = { kind: "measurement"; value: unknown } |
  { kind: "signal"; value: unknown; reason: string } |
  { kind: "unknown" | "unrun" | "blocked"; reason: string };
type VerificationStageReading = {
  target: string;
  correspondence: "current_revision" | "stale" | "unknown" | "historical" | "deployment";
  stage: {
    binding: {
      stage: RecordedRevision;
      verifier: RecordedRevision;
      candidate: RecordedCandidate;
      environment: RecordedRevision;
      inputs_sha256: string;
      scope: { resource: string; window_unix_ms?: { start: number; end: number } };
    };
    expectation: unknown;
    status: "passed" | "failed" | "unrun" | "blocked" | "stale" | "unknown";
    reason: string;
    receipt?: { id: string; sha256: string } | null;
  };
  policy: RecordedRevision;
  at_unix_ms: number;
  receipt?: { observer: { id: string; kind: string }; run: RecordedRevision;
    observation: RecordedObservation; artifacts: RecordedArtifact[] } | null;
  verifier_node?: string | null;
};

const verificationStageStatus = {
  passed: "Passed", failed: "Failed", unrun: "Unrun", blocked: "Blocked", stale: "Stale", unknown: "Unknown",
};
const verificationCorrespondence = {
  current_revision: "Current revision", stale: "Stale revision", unknown: "Revision unconfirmed", historical: "Earlier attempt", deployment: "Mapped deployment",
};

function verificationArtifactLink(uri: string): URL | undefined {
  try {
    const link = new URL(uri);
    if (link.protocol === "https:" && !link.username && !link.password) return link;
  } catch {
    // Unrecognized locations remain text. Opening evidence never executes it.
  }
}

function VerificationStageDetails({ row, openVerifier }: { row: VerificationStageReading; openVerifier?: () => void }) {
  const { stage, receipt } = row;
  const { binding } = stage;
  const candidate = binding.candidate.kind === "source" ? binding.candidate.commit : binding.candidate.deployment;
  const requiresReceipt = stage.receipt || stage.status === "passed" || stage.status === "failed";
  const missingEvidence = requiresReceipt && !receipt;
  const label = missingEvidence ? "Evidence unavailable" : verificationStageStatus[stage.status];
  const window = binding.scope.window_unix_ms;
  const release = binding.candidate.kind === "deployment" && row.policy.id === "release-telemetry-review";
  const stageLabel = release && receipt?.observation.kind === "signal" ? "Provider observation" : `Recorded result ${label}`;
  const revision = (ref: RecordedRevision) => `${ref.id} @ ${ref.revision}`;
  return <details>
    <summary>{binding.stage.id} · {verificationCorrespondence[row.correspondence]} · {stageLabel}</summary>
    <dl>
      <dt>Candidate</dt><dd>{revision(candidate)}{binding.candidate.kind === "deployment" && ` · ${binding.candidate.artifact_sha256}`}</dd>
      <dt>Stage and policy</dt><dd>{binding.stage.revision} · {revision(row.policy)}</dd>
      <dt>Verifier</dt><dd>{revision(binding.verifier)}
        {openVerifier && <button type="button" onClick={openVerifier}>{release ? "Open saved query" : "Open verifier"}</button>}</dd>
      <dt>Environment</dt><dd>{revision(binding.environment)}</dd>
      <dt>Inputs</dt><dd>{binding.inputs_sha256}</dd>
      <dt>Measured scope</dt><dd>{binding.scope.resource}{window && ` · ${window.start} to ${window.end} Unix ms`}</dd>
      {!release && <><dt>Expected</dt><dd><pre>{JSON.stringify(stage.expectation, null, 2)}</pre></dd></>}
      <dt>Reason</dt><dd>{stage.reason.replaceAll("_", " ")}</dd>
      {receipt && <>
        <dt>Observed</dt><dd>
          {"value" in receipt.observation && <pre>{JSON.stringify(receipt.observation.value, null, 2)}</pre>}
          {"reason" in receipt.observation && <p>{receipt.observation.reason}</p>}
        </dd>
        <dt>Observer</dt><dd>{receipt.observer.id} · {receipt.observer.kind}</dd>
        <dt>Run</dt><dd>{revision(receipt.run)}</dd>
      </>}
      {stage.receipt && <><dt>Receipt</dt><dd>{stage.receipt.id} · {stage.receipt.sha256}</dd></>}
      {missingEvidence && <><dt>Recorded result</dt><dd>{verificationStageStatus[stage.status]}</dd></>}
      <dt>Decision time</dt><dd>{new Date(row.at_unix_ms).toLocaleString()}</dd>
    </dl>
    {!!receipt?.artifacts.length && <ul aria-label="Run artifacts">{receipt.artifacts.map((artifact, index) => {
      const link = verificationArtifactLink(artifact.uri);
      return <li key={index}>
        {link ? <a href={link.href} rel="noreferrer" target="_blank">{link.host}{link.pathname}</a> : artifact.uri}
        {" · "}{artifact.visibility.replaceAll("_", " ")}{" · "}{artifact.revision}
      </li>;
    })}</ul>}
  </details>;
}

</ui:copy>

Use the criterion's Verification reading to open an explicitly linked release
query before the runner has produced a receipt. Open it in the same guarded
source editor as an ordinary query file. Once an observation links to these
exact query bytes, that observation provides the same navigation.

<ui:copy id="browser-specification-coverage">

type PassageAnchor = { type: "passage"; path: string; lines: [number, number]; sha256: string };
type CoverageAnchor = PassageAnchor | { type: "prompt"; prompt: RecordedPrompt };
type CoverageNode = { node: { id: string; title: string; kind: string; anchor: CoverageAnchor | null }; anchor_state: string };
type CoverageMetric = { covered: string[]; uncovered: string[]; unknown: string[] };
type VerificationEvidence = {
  target: string; status: string;
  checks: { test: string; status: string; receipt?: {
    id: string; case: string; collector: string; compared_inputs: string[]; uncompared_inputs: number;
  } }[];
};
type ProvenanceEvidence = {
  target: string; status: string;
  passages: { implementation: string; evidence: { status: string; receipts: RecordedInstructionTrace[] } }[];
};
const coverageMetrics = {
  requirements: ["Requirements", "Implemented requests out of declared requirements with resolved status."],
  specification: ["Specification", "Justified behaviors out of declared implementations with resolved status."],
  human_review: ["Human review", "Current approvals out of decisions with resolved evidence."],
  verification: ["Verification", "Passing declared checks for requirements and implemented behaviors with resolved evidence."],
  provenance: ["Provenance", "Implemented behaviors with fully traced recorded goals. The total includes behaviors with unknown provenance."],
} as const;
type CoverageMeasure = keyof typeof coverageMetrics;
const releaseProviders = { posthog: "PostHog", sentry: "Sentry", datadog: "Datadog", newrelic: "New Relic" };
type CoverageReading = { path: string; source_sha256: string; freshness_token?: string | null } & (
  { state: "undeclared" | "unchanged" } | {
    state: "declared";
    passage_sources: Record<string, string>;
    nodes: CoverageNode[];
    edges: { edge: { from: string; to: string; relationship: string; claim: string; reason: string }; anchor_state: string }[];
    requirements: CoverageMetric;
    specification: CoverageMetric;
    human_review: CoverageMetric;
    decisions: CoverageDecision[];
    verification?: CoverageMetric;
    provenance?: CoverageMetric;
    verification_evidence?: VerificationEvidence[];
    verification_review?: { state: "recorded" | "unavailable"; stages: VerificationStageReading[] } | null;
    release_queries?: { target: string; query: string; provider: keyof typeof releaseProviders }[] | null;
    release_review?: { state: "recorded" | "unavailable"; stages: VerificationStageReading[];
      notices: { target: string; query: string; message: string }[] } | null;
    provenance_evidence?: ProvenanceEvidence[];
  }
);

type CoverageGraph = Extract<CoverageReading, { state: "declared" }>;
type CoveragePassage = { id: string; key: string; anchor: PassageAnchor; status: "covered" | "uncovered" | "unknown" };

function projectCoverage(graph: CoverageGraph | undefined, metric: CoverageMeasure) {
  const passages: CoveragePassage[] = [];
  const tree = new Map<string, number>();
  const measure = graph?.[metric];
  if (!graph || !measure) return { passages, tree };

  const nodes = new Map(graph.nodes.map(item => [item.node.id, item]));
  const links = new Map<string, typeof graph.edges>();
  for (const item of graph.edges) {
    const { edge } = item;
    if (!["explicit", "derived"].includes(edge.claim)) continue;
    if (edge.claim === "derived" && edge.relationship !== "derives-from") continue;
    const parent = edge.relationship === "specifies" ? edge.from : edge.to;
    const next = links.get(parent) ?? [];
    next.push(item);
    links.set(parent, next);
  }
  const scopes = new Map(graph.decisions.map(decision => [decision.id, decision.affected]));
  for (const status of ["uncovered", "unknown", "covered"] as const) {
    for (const id of measure[status]) {
      const ids = new Set(metric === "human_review" ? scopes.get(id) : []);
      ids.add(id);
      const seen = new Set<string>();
      const files = new Set<string>();
      for (const nodeId of ids) {
        const item = nodes.get(nodeId);
        const anchor = item?.node.anchor;
        if (item?.anchor_state === "current" && anchor?.type === "passage" && graph.passage_sources?.[anchor.path]) {
          const location = JSON.stringify([anchor.path, anchor.lines]);
          if (!seen.has(location)) passages.push({ id, key: JSON.stringify([id, location]), anchor, status });
          seen.add(location);
          const segments = anchor.path.split("/");
          for (let i = 1; i <= segments.length; i++) files.add(segments.slice(0, i).join("/"));
        }
        for (const { edge, anchor_state } of links.get(nodeId) ?? []) {
          if (anchor_state !== "current" && !(status === "unknown" && edge.claim === "explicit")) continue;
          if (edge.relationship === "specifies" && item?.node.kind === "requirement") ids.add(edge.to);
          if (edge.relationship === "implements" || (metric === "verification" && edge.relationship === "verifies")) ids.add(edge.from);
          if (edge.relationship === "derives-from" && nodes.get(edge.from)?.node.kind === "implementation"
            && item?.node.kind === "implementation") ids.add(edge.from);
        }
      }
      for (const path of files) tree.set(path, (tree.get(path) ?? 0) + 1);
    }
  }
  return { passages, tree };
}


const decisionActions = [
  ["approve", "Approve"], ["revise", "Revise"], ["reject", "Reject"],
  ["request-justification", "Request justification"], ["defer", "Defer"],
] as const;
type DecisionAction = typeof decisionActions[number][0];
type DecisionChange = {
  request_id: string; decision: string; fingerprint: string; action: DecisionAction;
  rationale: string; revision: string | null;
};
type DecisionCommand = { change: DecisionChange; expected_head: string | null };
type CoverageDecision = {
  id: string; title: string; status: string; fingerprint: string; head: string | null;
  eligible: boolean; anchor_current: boolean; affected: string[]; impact: number;
  delegation: number; evidence_risk: boolean;
  history: { id: string; review: DecisionChange }[];
};

function reviewOnWorkspaceWindow(socket: WebSocket | null, decision: DecisionCommand): Promise<void> {
  if (!socket || socket.readyState !== WebSocket.OPEN) {
    return Promise.reject(new Error("Reconnect this workspace before recording a decision."));
  }
  const kind = "specification-decision", id = decision.change.request_id;
  return new Promise<void>((resolve, reject) => {
    function cleanup() {
      clearTimeout(timer);
      socket!.removeEventListener("message", receive);
      socket!.removeEventListener("close", closed);
    }
    function closed() {
      cleanup();
      reject(new Error("The workspace connection ended. Reopen review history before retrying."));
    }
    function receive(event: MessageEvent) {
      if (typeof event.data !== "string" || !event.data.startsWith("{")) return;
      let reply: { kind?: string; id?: string; error?: string; result?: { event?: string } };
      try { reply = JSON.parse(event.data); } catch { return; }
      if (reply.kind !== kind || reply.id !== id) return;
      cleanup();
      if (reply.result?.event) resolve();
      else reject(new Error(reply.error ?? "The review receipt is unavailable. Reopen review history."));
    }
    const timer = window.setTimeout(closed, 15000);
    socket.addEventListener("message", receive);
    socket.addEventListener("close", closed);
    try { socket.send(JSON.stringify({ kind, id, decision })); }
    catch { closed(); }
  });
}

function DecisionInspector({ decision, nodes, open, submit }: {
  decision: CoverageDecision;
  nodes: Map<string, CoverageNode>;
  open: (node: CoverageNode) => Promise<void>;
  submit?: (command: DecisionCommand) => Promise<void>;
}) {
  const [action, setAction] = useState<DecisionAction>("request-justification");
  const [rationale, setRationale] = useState("");
  const [revision, setRevision] = useState("");
  const [busy, setBusy] = useState(false);
  const unavailable = (choice: DecisionAction) => (choice === "approve" && !decision.eligible)
    || (["revise", "reject"].includes(choice) && !decision.anchor_current);

  async function save() {
    if (!submit || busy || unavailable(action) || !rationale.trim() || (action === "revise" && !revision.trim())) return;
    setBusy(true);
    try {
      await submit({ expected_head: decision.head, change: {
        request_id: crypto.randomUUID(), decision: decision.id, fingerprint: decision.fingerprint,
        action, rationale, revision: action === "revise" ? revision : null,
      } });
    } finally {
      setBusy(false);
    }
  }

  return <section aria-label="Decision review">
    <p>{decision.status.replaceAll("-", " ")} · {decision.impact} affected {decision.impact === 1 ? "artifact" : "artifacts"}.</p>
    <p>{decision.delegation ? `Recorded delegation: ${["", "Exact", "Constrained", "Directed", "Open-ended", "Exploratory"][decision.delegation]}.` : "Delegation is unknown."}{" "}
      {decision.evidence_risk ? "Some supporting evidence needs review." : "Connected evidence is current and explicit."}</p>
    <details open>
      <summary>Affected artifacts</summary>
      <ul>{decision.affected.filter(id => id !== decision.id).map(id => {
        const node = nodes.get(id);
        if (!node) return null;
        return <li key={id}>{node.node.kind} · {node.node.title} · {node.anchor_state}
          {node.anchor_state === "current" && <button type="button" onClick={() => void open(node)}>Open {node.node.title}</button>}
        </li>;
      })}</ul>
    </details>
    {submit && <fieldset aria-busy={busy}>
      <legend>Record a decision review</legend>
      <label>Review action <select value={action} onChange={event => setAction(event.target.value as DecisionAction)}>
        {decisionActions.map(([key, label]) => <option key={key} value={key} disabled={unavailable(key)}>{label}</option>)}
      </select></label>
      <label>Review reason <textarea value={rationale} maxLength={2000} onChange={event => setRationale(event.target.value)} /></label>
      {action === "revise" && <label>Proposed decision <textarea value={revision} maxLength={2000} onChange={event => setRevision(event.target.value)} /></label>}
      <button type="button" onClick={event => { if (event.nativeEvent.isTrusted) void save(); }}
        aria-disabled={busy || !rationale.trim() || (action === "revise" && !revision.trim()) || unavailable(action)}>Record review</button>
    </fieldset>}
    {decision.history.length > 0 && <details>
      <summary>Decision review history</summary>
      <ol>{decision.history.map(({ id, review }) => <li key={id}>
        <strong>{decisionActions.find(([key]) => key === review.action)?.[1]}</strong>
        <p>{review.rationale}</p>{review.revision && <p>{review.revision}</p>}
      </li>)}</ol>
    </details>}
  </section>;
}

async function coverageDigest(source: string): Promise<string> {
  const bytes = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(source)));
  return Array.from(bytes, byte => byte.toString(16).padStart(2, "0")).join("");
}

async function matchesCoverageAnchor(source: string, anchor: CoverageAnchor): Promise<boolean> {
  if (anchor.type === "prompt") return matchesRecordedPrompt(source, anchor.prompt);
  const [first, last] = anchor.lines;
  const lines = source.match(/[^\n]*\n|[^\n]+$/g) ?? [];
  return first > 0 && last >= first && last <= lines.length
    && await coverageDigest(lines.slice(first - 1, last).join("")) === anchor.sha256;
}

function useSpecificationCoverage(buffer: Buffer, path: string | null, current: () => boolean,
  publish: (graph: CoverageGraph | undefined) => void) {
  const baseline = buffer.base;
  const [reading, setReading] = useState<{ path: string; source: string; value: CoverageReading }>();
  const [status, setStatus] = useState<{ path: string; source: string; message: string }>();
  const reload = useRef<() => Promise<void>>(async () => {});
  const callbacks = useRef({ current, publish });
  callbacks.current = { current, publish };

  useEffect(() => {
    if (path === null) return;
    const savedPath = path;
    const hash = coverageDigest(baseline).catch(() => undefined);
    let retired = false;
    let timer = 0;
    let sequence = 0;
    let token: string | null | undefined;
    const live = (id: number) => !retired && id === sequence && callbacks.current.current()
      && buffer.base === baseline && buffer.file.path === savedPath;

    async function read(conditional: boolean) {
      const id = ++sequence;
      clearTimeout(timer);
      const query = new URLSearchParams({ path: savedPath });
      if (conditional && token) query.set("since", token);
      try {
        const [value, digest] = await Promise.all([request<CoverageReading>("GET", "/api/specification-coverage?" + query), hash]);
        if (!live(id)) return;
        if (value.path !== path || value.source_sha256 !== digest) throw new Error("Coverage is unavailable for this source revision.");
        if (value.state === "unchanged") return;
        token = value.freshness_token;
        setReading({ path: savedPath, source: baseline, value });
        setStatus({ path: savedPath, source: baseline, message: value.state === "undeclared" ? "This workspace has no coverage declaration." : "" });
        callbacks.current.publish(value.state === "declared" ? value : undefined);
      } catch (error) {
        if (!live(id)) return;
        token = undefined;
        setReading(undefined);
        setStatus({ path: savedPath, source: baseline, message: error instanceof Error ? error.message : "Coverage is unavailable." });
        callbacks.current.publish(undefined);
      } finally {
        if (live(id)) timer = window.setTimeout(() => void read(true), 1500);
      }
    }
    reload.current = () => read(false);
    void read(false);
    return () => {
      retired = true;
      clearTimeout(timer);
      reload.current = async () => {};
    };
  }, [buffer, path, baseline]);

  return {
    graph: !buffer.dirty && reading?.path === path && reading.source === baseline && reading.value.state === "declared" ? reading.value : undefined,
    notice: path === null || buffer.dirty ? "Source changed. Reopen coverage on the saved revision."
      : status?.path === path && status.source === baseline ? status.message : "Reading coverage…",
    refresh: () => reload.current(),
  };
}

type PassageInspection = { id: string; anchor: HTMLElement; revision: Buffer["sourceRevision"] };

function SpecificationCoverageInspection({ buffer, path, current, navigate, sendDecision, graph, notice, refresh,
  metric, selectMetric, passages, visited, visit, inspectAt }: {
  buffer: Buffer; path: string | null; current: () => boolean;
  navigate: (anchor: CoverageAnchor, current: () => boolean) => Promise<boolean>;
  sendDecision?: (change: DecisionCommand) => Promise<void>;
  graph?: CoverageGraph; notice: string; refresh: () => Promise<void>;
  metric: CoverageMeasure; selectMetric: (metric: CoverageMeasure) => void;
  passages: CoveragePassage[]; visited: string; visit: (id: string) => void; inspectAt?: PassageInspection;
}) {
  const trigger = useRef<HTMLButtonElement>(null);
  const popover = useRef<HTMLElement>(null);
  const ticket = useRef(0);
  const returnFocus = useRef<HTMLElement | null>(null);
  const revision = buffer.sourceRevision;
  const [actionNotice, setNotice] = useState("");
  const [selection, setSelection] = useState("");
  const [openedPassage, setOpenedPassage] = useState("");
  const [page, setPage] = useState(0);
  const active = (request: number) => ticket.current === request && current() && !buffer.dirty
    && buffer.sourceRevision === revision && popover.current?.matches(":popover-open") === true;

  useEffect(() => {
    const surface = popover.current;
    if (!surface) return;
    function restoreFocus() {
      if (!surface?.matches(":popover-open") && document.activeElement === document.body && current()) focusOrigin();
    }
    surface.addEventListener("toggle", restoreFocus);
    return () => surface.removeEventListener("toggle", restoreFocus);
  }, [current]);

  function focusOrigin() {
    const origin = returnFocus.current;
    (origin?.isConnected && origin.tabIndex >= 0 ? origin : trigger.current)?.focus({ preventScroll: true });
  }

  function close() {
    ticket.current++;
    popover.current?.hidePopover();
    focusOrigin();
    requestAnimationFrame(() => {
      if (current() && !popover.current?.matches(":popover-open")) focusOrigin();
    });
  }
  function inspect(passage?: PassageInspection) {
    const anchor = passage?.anchor ?? trigger.current;
    const surface = popover.current;
    if (!anchor?.isConnected || !surface || path === null || !current()
      || (passage && passage.revision !== buffer.sourceRevision)) return;
    const bounds = anchor.getBoundingClientRect();
    const below = !!passage && window.innerHeight - bounds.bottom > bounds.top;
    const space = below ? window.innerHeight - bounds.bottom : bounds.top;
    ticket.current++;
    returnFocus.current = anchor;
    surface.style.top = below ? `${bounds.bottom + 4}px` : "auto";
    surface.style.bottom = below ? "auto" : `${window.innerHeight - bounds.top + 4}px`;
    surface.style.right = `${Math.max(8, window.innerWidth - bounds.right)}px`;
    surface.style.maxHeight = `${Math.max(0, space - 12)}px`;
    surface.showPopover();
    surface.focus({ preventScroll: true });
    setNotice("");
    setSelection(passage?.id ?? "");
    setOpenedPassage(passage?.id ?? "");
    setPage(0);
  }
  const inspectLatest = useRef(inspect);
  inspectLatest.current = inspect;
  useLayoutEffect(() => { if (inspectAt) inspectLatest.current(inspectAt); }, [inspectAt]);

  async function openAnchor(anchor: CoverageAnchor | null, key?: string) {
    const requestId = ticket.current;
    if (!anchor || !active(requestId)) return;
    try {
      const opening = graph;
      if (await navigate(anchor, () => active(requestId) && displayedGraph.current === opening)) {
        if (key) visit(key);
        popover.current?.hidePopover();
      }
    } catch (error) {
      if (active(requestId)) setNotice(error instanceof Error ? error.message : "The evidence passage is unavailable.");
    }
  }

  function open(node: CoverageNode) { return openAnchor(node.node.anchor); }

  async function submit(command: DecisionCommand) {
    const id = ticket.current;
    if (!sendDecision || !active(id)) return;
    try {
      await sendDecision(command);
      if (active(id)) await refresh();
    } catch (error) {
      if (active(id)) setNotice(error instanceof Error ? error.message : "The decision review is unavailable.");
    }
  }

  const displayedGraph = useRef(graph);
  displayedGraph.current = graph;
  const nodes = new Map(graph?.nodes.map(item => [item.node.id, item]));
  const selected = nodes.get(selection);
  const reviewedDecision = graph?.decisions?.find(row => row.id === selection);
  const value = graph?.[metric];
  const verification = graph?.verification_evidence?.find(row => row.target === selection);
  const stageRows = [...(graph?.verification_review?.stages ?? []), ...(graph?.release_review?.stages ?? [])]
    .filter(row => row.target === selection);
  const releaseQueries = (graph?.release_queries ?? []).filter(item => item.target === selection);
  const queryLinks = releaseQueries.filter(item => !stageRows.some(row => row.verifier_node === item.query));
  const releaseNotices = graph?.release_review?.notices.filter(item => item.target === selection) ?? [];
  const inspectVerification = metric === "verification" || openedPassage === selection;
  const provenance = graph?.provenance_evidence?.find(row => row.target === selection);
  const entries = metric === "human_review"
    ? graph?.decisions?.map(row => ({ id: row.id, status: row.status.replaceAll("-", " ") })) ?? []
    : value ? (["uncovered", "unknown", "covered"] as const).flatMap(status =>
    value[status].map(id => ({ id, status }))) : [];
  const index = passages.findIndex(row => row.key === visited);
  function navigatePassage(direction: 1 | -1) {
    const start = index === -1 ? (direction === 1 ? -1 : 0) : index;
    const passage = passages[(start + direction + passages.length) % passages.length];
    if (passage) void openAnchor(passage.anchor, passage.key);
  }
  const counts = value ? `${value.covered.length}/${value.covered.length + value.uncovered.length + (metric === "provenance" ? value.unknown.length : 0)}` : "";
  return <>
    <button ref={trigger} type="button" className="spec-status-button" aria-haspopup="dialog" disabled={path === null}
      aria-label="Coverage" aria-description={value ? `${coverageMetrics[metric][0]} ${counts}, ${value.unknown.length} unknown` : undefined}
      onClick={() => inspect()}>Coverage <span aria-hidden="true">{counts}</span></button>
    <section ref={popover} {...{ popover: "auto" }} role="dialog" aria-label="Specification coverage" tabIndex={-1}
      className="simple-workspace-problems simple-source-tests"
      style={{ top: "auto", left: "auto", margin: 0, whiteSpace: "normal", overflow: "auto" }}
      onKeyDownCapture={event => { if (event.key === "Escape") { event.preventDefault(); event.stopPropagation(); close(); } }}>
      <header><strong>Specification coverage</strong><button type="button" onClick={close}>Close</button></header>
      <p role="status">{actionNotice || notice}</p>
      {metric === "verification" && graph?.verification_review?.state === "unavailable" &&
        <p>Recorded stages are unavailable.</p>}
      {metric === "verification" && graph?.release_review?.state === "unavailable" &&
        <p>Release observations are unavailable.</p>}
      {graph && value && <>
        {(Object.keys(coverageMetrics) as CoverageMeasure[]).map(key => {
          const entry = graph[key];
          if (!entry) return null;
          const { covered, uncovered, unknown } = entry;
          return <button key={key} type="button" aria-pressed={metric === key} onClick={() => {
            selectMetric(key); setSelection(""); setPage(0);
          }}>
            {coverageMetrics[key][0]} {covered.length}/{covered.length + uncovered.length + (key === "provenance" ? unknown.length : 0)}
            {unknown.length ? ` · ${unknown.length} unknown` : ""}
          </button>;
        })}
        <p>{coverageMetrics[metric][1]} Unknown evidence is shown separately.</p>
        {passages.length > 0 && <nav aria-label="Matching passages">
          <button type="button" onClick={() => navigatePassage(-1)}>Previous passage</button>
          <button type="button" onClick={() => navigatePassage(1)}>Next passage</button>
          <span> {index >= 0 ? `${index + 1}/` : ""}{passages.length} {passages.length === 1 ? "passage" : "passages"}</span>
        </nav>}
        {entries.slice(page * 8, (page + 1) * 8).map(({ id, status }) =>
          <div key={id}><button type="button" aria-pressed={selection === id} onClick={() => setSelection(id)}>
            {nodes.get(id)?.node.title ?? id} · {status}
          </button></div>)}
        {entries.length > 8 && <nav aria-label="Coverage pages">
          <button type="button" disabled={page === 0} onClick={() => setPage(page - 1)}>Previous</button>
          <button type="button" disabled={(page + 1) * 8 >= entries.length} onClick={() => setPage(page + 1)}>Next</button>
        </nav>}
        {selected && <section aria-label="Relationship evidence">
          <h3>{selected.node.title}</h3>
          {reviewedDecision && <DecisionInspector key={reviewedDecision.id + ":" + reviewedDecision.head + ":" + reviewedDecision.fingerprint}
            decision={reviewedDecision} nodes={nodes} open={open} submit={sendDecision ? submit : undefined} />}
          {selected.anchor_state === "current" && <button type="button" onClick={() => void open(selected)}>Open passage</button>}
          {inspectVerification && queryLinks.map(item => {
            const query = nodes.get(item.query);
            return query?.anchor_state === "current" && <div key={item.query}>
              <span>{query.node.title} · {releaseProviders[item.provider]}</span>{" "}
              <button type="button" onClick={() => void open(query)}>Open saved query</button>
            </div>;
          })}
          {inspectVerification && !!releaseNotices.length && <ul aria-label="Unavailable release observations">
            {releaseNotices.map(item => <li key={item.query}>{item.query} · {item.message}</li>)}
          </ul>}
          {inspectVerification && !!stageRows.length && <section aria-label="Verification stages">
            {stageRows.map((row, index) => {
              const verifier = row.verifier_node ? nodes.get(row.verifier_node) : undefined;
              return <VerificationStageDetails key={index} row={row}
                openVerifier={verifier ? () => void open(verifier) : undefined} />;
            })}
          </section>}
          {inspectVerification && verification && <section aria-label="Verification evidence">
            <p>{verification.status.replaceAll("-", " ")}</p>
            {verification.checks.map(check => {
              const test = nodes.get(check.test);
              return <div key={check.test}>
                <strong>{test?.node.title ?? check.test} · {check.status.replaceAll("-", " ")}</strong>
                {check.receipt && <p>Run {check.receipt.id} · {check.receipt.collector} · {check.receipt.case}. Compared {check.receipt.compared_inputs.join(", ")}. {check.receipt.uncompared_inputs} other captured inputs.</p>}
                {test?.anchor_state === "current" && !releaseQueries.some(item => item.query === check.test) &&
                  <button type="button" onClick={() => void open(test)}>Open test</button>}
              </div>;
            })}
          </section>}
          {metric === "provenance" && provenance && <section aria-label="Provenance evidence">
            {provenance.passages.map(({ implementation, evidence }) => {
              const artifact = nodes.get(implementation);
              return <div key={implementation}>
                <strong>{artifact?.node.title ?? implementation} · {evidence.status.replaceAll("-", " ")}</strong>
                {artifact?.anchor_state === "current" && <button type="button" onClick={() => void open(artifact)}>Open implementation</button>}
                {evidence.receipts.map(receipt => <div key={receipt.session + ":" + receipt.write_line}>
                  <p>{receipt.session} · recorded write line {receipt.write_line}{receipt.ambiguous ? " · ambiguous" : ""}</p>
                  {!receipt.ambiguous && receipt.immediate_prompt &&
                    <button type="button" onClick={() => void openAnchor({ type: "prompt", prompt: receipt.immediate_prompt! })}>Open recorded instruction</button>}
                  {!receipt.ambiguous && receipt.originating_goal &&
                    <button type="button" onClick={() => void openAnchor({ type: "prompt", prompt: receipt.originating_goal! })}>Open originating goal</button>}
                </div>)}
              </div>;
            })}
          </section>}
          <ul>{graph.edges.filter(({ edge }) => edge.from === selection || edge.to === selection).map(({ edge, anchor_state }) => {
            const outgoing = edge.from === selection;
            const neighbor = nodes.get(outgoing ? edge.to : edge.from);
            return <li key={JSON.stringify([edge.from, edge.to, edge.relationship])}>
              <strong>{outgoing ? "Outgoing" : "Incoming"} · {edge.relationship} · {neighbor?.node.title}</strong>
              <p>{edge.claim} evidence · {anchor_state} anchor. {edge.reason}</p>
              {neighbor?.anchor_state === "current" && <button type="button" onClick={() => void open(neighbor)}>Open {neighbor.node.title}</button>}
              {neighbor && <button type="button" onClick={() => setSelection(neighbor.node.id)}>Inspect relationships</button>}
            </li>;
          })}</ul>
        </section>}
      </>}
    </section>
  </>;
}


</ui:copy>

<ui:copy id="dev-browser-instruction-view">
// The status action loads evidence on demand. It never owns the editor or
// attaches a stale result to a new draft, even if the path is unchanged.
function RecordedInstructionInspection({ buffer, path, current, navigate }: {
  buffer: Buffer;
  path: string | null;
  current: () => boolean;
  navigate: (session: string, prompt: RecordedPrompt, current: () => boolean) => Promise<boolean>;
}) {
  const trigger = useRef<HTMLButtonElement>(null);
  const panel = useRef<HTMLElement>(null);
  const ticket = useRef(0);
  const revision = buffer.sourceRevision;
  const [result, setResult] = useState<{ revision: typeof revision; traces: RecordedInstructionTrace[] }>();
  const [notice, setNotice] = useState("");
  const [page, setPage] = useState(0);
  const [assessment, setAssessment] = useState<{ prompt: RecordedPrompt; label: string; request: number; revision: typeof revision }>();
  const active = (request: number, sourceRevision: typeof revision) => ticket.current === request
    && panel.current?.matches(":popover-open") === true && current()
    && buffer.sourceRevision === sourceRevision && !buffer.dirty;
  function close() {
    ticket.current++;
    panel.current?.hidePopover();
    trigger.current?.focus();
  }
  async function inspect() {
    const anchor = trigger.current, surface = panel.current;
    if (!anchor || !surface || path === null || !current()) return;
    const bounds = anchor.getBoundingClientRect();
    surface.style.bottom = `${window.innerHeight - bounds.top + 4}px`;
    surface.style.right = `${Math.max(8, window.innerWidth - bounds.right)}px`;
    surface.showPopover();
    surface.focus();
    const request = ++ticket.current;
    setAssessment(undefined);
    setResult(undefined);
    setPage(0);
    setNotice("Reading the saved instruction trace…");
    try {
      const reading = await readRecordedAuthorship(path, buffer.text, true);
      if (!active(request, revision)) return;
      if (!reading?.instruction_trace) throw new Error("Instruction trace unavailable for this revision.");
      setResult({ revision, traces: reading.instruction_trace });
      setNotice(reading.instruction_trace.length ? "" : "No matching recorded instruction is available.");
    } catch (error) {
      if (active(request, revision)) setNotice(error instanceof Error ? error.message : "Instruction trace unavailable.");
    }
  }
  async function openPrompt(prompt: RecordedPrompt) {
    const request = ticket.current;
    const originCurrent = () => active(request, revision);
    try {
      if (await navigate(prompt.session, prompt, originCurrent)) panel.current?.hidePopover();
    } catch (error) {
      if (originCurrent()) setNotice(error instanceof Error ? error.message : "The recorded instruction is unavailable.");
    }
  }
  const traces = path !== null && result?.revision === revision ? result.traces : [];
  return <>
    <button ref={trigger} type="button" disabled={path === null} aria-haspopup="dialog" onClick={() => void inspect()}>Inspect instructions</button>
    <section ref={panel} {...{ popover: "auto" }} role="dialog" aria-label="Recorded instructions" tabIndex={-1}
      className="simple-workspace-problems simple-source-tests" style={{ top: "auto", left: "auto", margin: 0, whiteSpace: "normal", overflow: "auto" }}
      onKeyDown={event => { if (event.key === "Escape") { event.preventDefault(); close(); } }}>
      <header><strong>Recorded instructions</strong><button type="button" onClick={close}>Close</button></header>
      <p role="status">{path === null || result && result.revision !== revision ? "Source changed. Reopen inspection on the saved revision." : notice}</p>
      {assessment && active(assessment.request, assessment.revision)
        ? <GoalSpecificityReview key={assessment.prompt.element_sha256 + assessment.label}
            prompt={assessment.prompt} label={assessment.label}
            current={() => active(assessment.request, assessment.revision)}
            back={() => setAssessment(undefined)} />
        : traces.slice(page * 10, page * 10 + 10).map((trace, index) => <div key={index}>
        <strong>{trace.lines[0] === trace.lines[1] ? `Line ${trace.lines[0]}` : `Lines ${trace.lines.join("–")}`}</strong>
        {trace.ambiguous && <p>Overlapping write receipts. Instruction attribution is unknown.</p>}
        {trace.immediate_prompt ? <button type="button" onClick={() => void openPrompt(trace.immediate_prompt!)}>Open recorded instruction</button>
          : <p>Immediate instruction unknown.</p>}
        {trace.immediate_prompt && <button type="button" onClick={() => setAssessment({
          prompt: trace.immediate_prompt!, label: "Immediate specificity", request: ticket.current, revision,
        })}>Immediate specificity</button>}
        {trace.branch_prompt && <button type="button" onClick={() => void openPrompt(trace.branch_prompt!)}>Open branch opening prompt</button>}
        {trace.originating_goal ? <button type="button" onClick={() => void openPrompt(trace.originating_goal!)}>Open originating goal</button>
          : <p>Originating goal unknown.</p>}
        {trace.originating_goal && <button type="button" onClick={() => setAssessment({
          prompt: trace.originating_goal!, label: "Originating goal specificity", request: ticket.current, revision,
        })}>Originating goal specificity</button>}
      </div>)}
      {!assessment && traces.length > 10 && <nav aria-label="Recorded instruction pages">
        <button type="button" disabled={page === 0} onClick={() => setPage(page - 1)}>Previous</button>
        <button type="button" disabled={(page + 1) * 10 >= traces.length} onClick={() => setPage(page + 1)}>Next</button>
      </nav>}
    </section>
  </>;
}

const specificityFields = [
  ["decision", "Decision authority evidence"], ["outcome", "Desired outcome"],
  ["reference", "Reference artifacts"], ["criteria", "Acceptance criteria"],
  ["scope", "Scope"], ["evaluation", "Independent evaluation evidence"],
] as const;
type SpecificityEvidence = Record<typeof specificityFields[number][0], string> & { authority: string };
type SpecificityChange = { action: "assess"; evidence: SpecificityEvidence } | { action: "challenge"; reason: string };
type AutomaticSpecificity = { provider: string; model: string; rubric_version: number };
type SpecificityReading = {
  prompt_text: string;
  head: string | null;
  specificity: string;
  rationale: string;
  challenged: boolean;
  evidence: SpecificityEvidence | null;
  automatic?: AutomaticSpecificity | null;
  history: { id: string; change: SpecificityChange | ({ action: "automatic"; evidence: SpecificityEvidence } & AutomaticSpecificity) }[];
};

function GoalSpecificityReview({ prompt, label, current, back }: {
  prompt: RecordedPrompt; label: string; current: () => boolean; back: () => void;
}) {
  const [reading, setReading] = useState<SpecificityReading>();
  const [evidence, setEvidence] = useState<SpecificityEvidence>({
    authority: "unknown", decision: "", outcome: "", reference: "", criteria: "", scope: "", evaluation: "",
  });
  const [reason, setReason] = useState("");
  const [notice, setNotice] = useState("Reading specificity evidence…");
  const [busy, setBusy] = useState(true);
  const lifetime = useRef(0);
  async function exchange(change?: SpecificityChange) {
    if (!current() || (change && (busy || !reading))) return;
    const requestId = ++lifetime.current;
    setBusy(true);
    setNotice(change ? "Saving review…" : "Reading specificity evidence…");
    const active = () => lifetime.current === requestId && current();
    try {
      const result = await request<SpecificityReading>("POST", "/api/goal-specificity", {
        prompt, expected_head: reading?.head ?? null, change,
      });
      if (!active()) return;
      setReading(result);
      if (result.evidence) setEvidence(result.evidence);
      if (change?.action === "challenge") setReason("");
      setNotice("");
    } catch (error) {
      if (active()) setNotice(error instanceof Error ? error.message : "Specificity review unavailable.");
    } finally {
      if (active()) setBusy(false);
    }
  }
  useEffect(() => {
    void exchange();
    return () => { lifetime.current++; };
  }, [prompt]);
  return <div aria-label={label}>
    <button type="button" onClick={back}>Back to instructions</button>
    <h3>{label}</h3>
    <p role="status">{notice}</p>
    {reading && <>
      <blockquote>{reading.prompt_text}</blockquote>
      <p><strong>{reading.specificity}</strong>{reading.challenged && " · Challenged"}</p>
      <p>{reading.rationale}</p>
      {reading.automatic && <p>Automatic assessment · {reading.automatic.model}</p>}
      <details>
        <summary>Review specificity evidence</summary>
        <label>Decisions delegated by the prompt
          <select value={evidence.authority} onChange={event => setEvidence({ ...evidence, authority: event.target.value })}>
            <option value="unknown">Unknown</option>
            <option value="reproduce">Reproduce a defined result</option>
            <option value="satisfy-criteria">Match behavior or satisfy explicit criteria</option>
            <option value="choose-solution">Choose how to reach a defined outcome</option>
            <option value="define-outcome">Choose a result and solution for a broad problem</option>
            <option value="choose-problem-and-solution">Choose the problem and solution</option>
          </select>
        </label>
        {specificityFields.map(([key, title]) => <label key={key}>{title}
          <textarea value={evidence[key]} onChange={event => setEvidence({ ...evidence, [key]: event.target.value })} rows={2} />
        </label>)}
        <button type="button" disabled={busy || !specificityFields.some(([key]) => evidence[key].trim())}
          onClick={() => void exchange({ action: "assess", evidence })}>Save assessment</button>
      </details>
      {reading.head && <details>
        <summary>Challenge assessment</summary>
        <label>Reason for challenge<textarea value={reason} onChange={event => setReason(event.target.value)} rows={2} /></label>
        <button type="button" disabled={busy || !reason.trim()} onClick={() => void exchange({ action: "challenge", reason })}>Record challenge</button>
      </details>}
      {reading.history.length > 0 && <details>
        <summary>Review history</summary>
        {reading.history.map(({ id, change }) => <p key={id}>{change.action === "challenge"
          ? change.reason : `${change.action === "automatic" ? "Automatic assessment" : "Assessment"} · ${change.evidence.decision}`}</p>)}
      </details>}
    </>}
  </div>;
}

function EditorStatus({ buffer, notice }: { buffer: Buffer; notice?: string }) {
  useSyncExternalStore(buffer.subscribe, buffer.snapshot);
  const { line, character } = sourceEditorPosition(buffer)
    ?? utf16ToPosition(buffer.text, Math.min(buffer.caretOffset, buffer.text.length));
  const state = buffer.resourceDeleted ? "Deleted source · retained snapshot"
    : buffer.liveRoom?.status ?? (buffer.readonly ? "Read-only" : buffer.saving ? "Saving…" : buffer.dirty ? "Modified" : "Saved");
  if (notice === undefined) return <>
    <span className="pane-status-label" aria-label="Editor position">Ln {line + 1}, Col {character + 1}</span>
    <span title={state}>{state}</span>
  </>;
  return <>
    {[notice, buffer.completionNotice, buffer.inlineRenderNotice].filter(Boolean).map((message, index) => <div key={index}>{message}</div>)}
    <div>{buffer.file.name} · {state}</div>
    <div aria-label="Editor position">Ln {line + 1}, Col {character + 1}</div>
  </>;
}

function DevBuildStatus({ ui }: { ui: string }) {
  const [reading, setReading] = useState<DevBuildReading | null>();
  useEffect(() => {
    const lifetime = new AbortController();
    const url = "/api/dev-build?" + new URLSearchParams({ ui: ui.replace("+", "~") });
    let timer: ReturnType<typeof setTimeout>;
    async function observe() {
      try {
        const response = await fetch(url, {
          cache: "no-store",
          signal: AbortSignal.any([lifetime.signal, AbortSignal.timeout(4000)]),
        });
        if (!response.ok) throw new Error("Build status unavailable");
        const value = await response.json() as DevBuildReading;
        if (typeof value.backend !== "string" || typeof value.checkout !== "string" || typeof value.verdict !== "string") {
          throw new Error("Invalid build status");
        }
        if (lifetime.signal.aborted) return;
        setReading(value);
      } catch {
        if (lifetime.signal.aborted) return;
        setReading(null);
      }
      timer = setTimeout(observe, 5000);
    }
    void observe();
    return () => { lifetime.abort(); clearTimeout(timer); };
  }, [ui]);
  const short = ui === "unknown" ? "?" : ui.slice(0, 8) + (ui.endsWith("+") ? "+" : "");
  const describe = (stamp = "unknown") => stamp === "unknown" ? stamp
    : stamp.endsWith("+") ? stamp.slice(0, -1) + " · uncommitted changes" : stamp + " · clean";
  const label = `${reading?.verdict ?? (reading === null ? "Backend unknown" : "Checking")} · ${short}`;
  return <details className="simple-build-details">
    <summary>Development build · {label}</summary>
    <div>UI · {describe(ui)}</div>
    <div>Backend · {describe(reading?.backend)}</div>
    <div>Engine checkout · {describe(reading?.checkout)}</div>
  </details>;
}
</ui:copy>

## Review a language provider's project scaffold

The dialog reads one toolchain catalogue and loads option metadata only after
a template and language are selected. The catalog resolves the Files folder on
the server and supplies the initial location. Once filled in, the field keeps
its value across toolchain changes. Field changes discard the preview.
Creation submits the reviewed parameters once, then hands the command to
Terminal. Files refreshes after the scaffold service reports its commit.

<ui:copy id="browser-project-scaffold-dialog">
function NewProjectDialog({ openFolder, current, close, started }: {
  openFolder: string; current: () => boolean; close: () => void; started: (session: ScaffoldStarted) => void;
}) {
  const dialog = useRef<HTMLDialogElement>(null);
  const mounted = useRef(false);
  const inFlight = useRef(false);
  const [catalog, setCatalog] = useState<ScaffoldCatalog | null>(null);
  const [tool, setTool] = useState("");
  const [template, setTemplate] = useState("");
  const [language, setLanguage] = useState("");
  const [detail, setDetail] = useState<ScaffoldTemplateDetail | null>(null);
  const [name, setName] = useState("");
  const [folder, setFolder] = useState("");
  const [location, setLocation] = useState("");
  const [values, setValues] = useState<Record<string, string>>({});
  const [initialize, setInitialize] = useState(false);
  const [preview, setPreview] = useState<{ spec: ScaffoldSpec; report: ScaffoldPreview } | null>(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");

  useEffect(() => {
    mounted.current = true;
    if (!dialog.current?.open) dialog.current?.showModal();
    return () => { mounted.current = false; };
  }, []);

  useEffect(() => {
    let live = true;
    setCatalog(null);
    setDetail(null);
    setError("");
    void api.scaffoldTemplates(tool, openFolder).then(result => {
      if (!live) return;
      setCatalog(result);
      setLocation(previous => previous || result.location);
      const first = result.templates[0];
      setTemplate(first?.short_names[0] ?? "");
      setLanguage(first?.default_language ?? first?.languages[0] ?? "");
    }).catch(cause => {
      if (live) setError(String(cause));
    });
    return () => { live = false; };
  }, [tool, openFolder]);

  const selected = catalog?.templates.find(row => row.short_names[0] === template);
  useEffect(() => {
    setDetail(null);
    setValues({});
    if (!catalog || !template) return;
    let live = true;
    setError("");
    void api.scaffoldOptions(template, language || null, catalog.kind).then(result => {
      if (live) setDetail(result);
    }).catch(cause => { if (live) setError(String(cause)); });
    return () => { live = false; };
  }, [catalog, template, language]);

  function revise(change: () => void) {
    setPreview(null);
    setError("");
    change();
  }

  const output = (catalog?.separate_output ? folder : name).trim();
  async function run() {
    if (!catalog || !selected || !detail || !name.trim() || !output || !location.trim() || inFlight.current || !current()) return;
    const spec: ScaffoldSpec = {
      toolchain: catalog.kind, title: selected.name, template, language: language || null,
      name: name.trim(), output, location: location.trim(),
      image: catalog.image, open: "none", init_repository: false,
      options: detail.options.flatMap(option => {
        const value = values[option.flag];
        return !value ? [] : option.kind === "bool" && value === "true" ? [{flag: option.flag}]
          : [{flag: option.flag, value}];
      }),
    };
    inFlight.current = true;
    setBusy(true);
    setError("");
    try {
      if (preview && canCreate) {
        const session = await api.scaffoldCreate({...preview.spec,
          init_repository: !!preview.report.needs_repository && initialize});
        if (mounted.current && current()) { dialog.current?.close(); started(session); }
      } else {
        const report = await api.scaffoldPreview(spec);
        if (mounted.current && current()) setPreview({spec, report});
      }
    } catch (cause) {
      if (mounted.current && current()) { setError(String(cause)); setPreview(null); }
    } finally {
      inFlight.current = false;
      if (mounted.current) setBusy(false);
    }
  }

  function dismiss() {
    dialog.current?.close();
    close();
  }

  const canCreate = !!(preview && (preview.report.repository || preview.report.needs_repository && initialize));
  return <dialog ref={dialog} className="workspace-folder-picker" aria-label="New Project"
    onCancel={event => { event.preventDefault(); if (!inFlight.current) dismiss(); }}>
    <h2>New Project</h2>
    {!catalog && !error && <p role="status">Reading project templates…</p>}
    {error && <p role="alert">{error}</p>}
    {catalog && <form onSubmit={event => { event.preventDefault(); void run(); }}>
      <fieldset disabled={busy}>
        {catalog.toolchains.length > 1 && <p><label>Toolchain <select aria-label="Toolchain" value={catalog.kind} onChange={event => event.target.value !== catalog.kind && revise(() => {
          setTool(event.target.value);
          setCatalog(null);
          setDetail(null);
        })}>{catalog.toolchains.map(item => <option key={item.id} value={item.id}>{item.label}</option>)}</select></label></p>}
        <p><label>Template <select aria-label="Template" value={template} onChange={event => event.target.value !== template && revise(() => {
          const next = catalog.templates.find(item => item.short_names[0] === event.target.value);
          setDetail(null);
          setTemplate(event.target.value);
          setLanguage(next?.default_language ?? next?.languages[0] ?? "");
        })}>{catalog.templates.filter(item => item.short_names.length > 0).map(item =>
          <option key={item.short_names[0]} value={item.short_names[0]}>{item.name} ({item.short_names[0]})</option>
        )}</select></label></p>
        {!!selected?.languages.length && <p><label>Language <select aria-label="Language" value={language} onChange={event => event.target.value !== language && revise(() => {
          setDetail(null);
          setLanguage(event.target.value);
        })}>{selected.languages.map(item => <option key={item}>{item}</option>)}</select></label></p>}
        <p><label>{catalog.name_label ?? "Project name"} <input required value={name}
          onChange={event => revise(() => setName(event.target.value))}/></label></p>
        {catalog.separate_output && <p><label>Project folder <input required value={folder}
          onChange={event => revise(() => setFolder(event.target.value))}/></label></p>}
        <p><label>Parent folder <input required value={location} onChange={event => revise(() => { setInitialize(false); setLocation(event.target.value); })}/></label></p>
        {!detail && !error && <p role="status">Reading template options…</p>}
        {!!detail?.options.length && <details><summary>Template options</summary>
          {detail.options.map(option => {
            const value = values[option.flag] ?? "";
            const change = (next: string) => revise(() => setValues(previous => ({...previous, [option.flag]: next})));
            const title = [option.description, option.enabled_if].filter(Boolean).join(" ");
            return <p key={option.flag}><label title={title}>{option.flag}{" "}
              {option.kind === "choice" || option.kind === "bool"
                ? <select value={value} onChange={event => change(event.target.value)}>
                    <option value="">Default{option.default !== null ? ` (${option.default})` : ""}</option>
                    {option.kind === "bool"
                      ? (catalog.kind === "dotnet" ? ["true", "false"] : ["true"]).map(choice => <option key={choice}>{choice}</option>)
                      : option.choices.map(choice => <option key={choice.value} value={choice.value}>{choice.value}</option>)}
                  </select>
                : <input value={value} placeholder={option.default ?? undefined} onChange={event => change(event.target.value)}/>}
            </label></p>;
          })}
        </details>}
        {preview?.report.needs_repository && <p><label>
          <input type="checkbox" checked={initialize} onChange={event => setInitialize(event.target.checked)}/>
          Initialize a Git repository in the parent folder
        </label></p>}
        {preview && <section aria-label="Project creation preview">
          {preview.report.problem && <p role="status">{preview.report.problem}</p>}
          <p>{preview.report.folder ?? preview.report.output}</p>
          <pre style={{ whiteSpace: "pre-wrap", overflowWrap: "anywhere" }}>{preview.report.command}</pre>
          <details><summary>Commit message</summary><pre style={{ whiteSpace: "pre-wrap" }}>{preview.report.message}</pre></details>
        </section>}
        <button type="submit" disabled={!detail || !name.trim() || !output || !location.trim() || (!!preview && !canCreate)}>
          {canCreate ? "Create and commit" : "Preview project"}
        </button>
      </fieldset>
    </form>}
    <button type="button" disabled={busy} onClick={dismiss}>Cancel</button>
  </dialog>;
}
</ui:copy>

<ui:file path="apps/web/src/simple/App.tsx"><ui:paste select="#simple-e8a50a27b2-0"/><ui:paste select="#simple-e8a50a27b2-1"/><ui:paste select="#dev-browser-status-view"/><ui:paste select="#browser-recorded-verification"/><ui:paste select="#browser-specification-coverage"/><ui:paste select="#dev-browser-instruction-view"/><ui:paste select="#browser-project-scaffold-dialog"/></ui:file>

</ui:doc>
