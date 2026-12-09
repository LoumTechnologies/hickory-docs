<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Read provider reports without shrinking code

For maintainers changing workspace services independently of the editor renderer.

The Edit menu shows the report count and opens a floating, paged Problems view. Messages remain readable when their positions are stale; only matching source snapshots enable precise navigation. Next/previous consume the same model as the list. An explicit source expectation survives asynchronous file opening and is checked again by the workspace.

The workspace total counts received messages. Show the active file's language
and report state separately. An absent session and a missing source-bound
report explain different gaps. Only a version-bound empty publication can say
that the provider reported zero problems for the current file text.

Solution compiler reports come from the owned build terminal. Read them in
the background while the process publishes output. The provider decodes
reported coordinates and the engine checks each path against the workspace.
The build binds coordinates only when the saved source matches snapshots
taken before and after its terminal output. Navigation rechecks those bytes
against the destination. When a provider supplies an exclusive end, use the
same saved bytes to validate it and select the full span. A line-only
Markdown mapping retains the verified span on the generated destination.
Each row also offers file navigation when the
coordinate cannot be applied. A mapped jump requires the generated file and
its Markdown source to match the report. The browser also displays the
compiler’s generated location so readers can identify the file it checked.
An explicit generated jump checks only the compiler destination’s own proof.
The usual jump and Next or Previous still favor the authored location.
Next and Previous use one file-and-position order for provider and compiler
reports. A keyboard or menu request verifies saved compiler source as needed
and skips unusable locations. Each request yields when a newer navigation or
editor interaction takes precedence.
Android uses the same ordering and source checks for both Edit commands.
A loopback witness traverses provider and compiler reports, then verifies
that a changed saved file is skipped without replacing the retained editor.
Apple routes the same commands through its native source reveal. The
XCTest fixture supplies both kinds of report, then replaces the saved bytes
and checks that traversal preserves the editor text and caret.

Use the same report for the editor's right gutter. Select the authored or
generated location by the open file. Each marker needs that location's own
hash and valid column. A changed generated buffer loses its compiler marker
even when the authored buffer still matches. The browser compares the hash
asynchronously and checks the buffer revision and authored editor text. A marker opens Problems. The
rail's existing overflow behavior keeps neighboring line centers stable.

Files rows and file tabs use the same document glyph and read the same set
of paths with current provider problems or source-bound build reports. Editing a file retires its saved build decoration.
The filename itself carries the underline so it does not compete with the
separate indicators for editor drafts and saved Git changes.

<ui:copy id="simple-browser-workspace-problems">
import { createContext, useContext, useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import type { EditorView } from "@codemirror/view";
import { sourceDigest } from "../lsp/diagnosticRevision";
import { authoredSource } from "./SourceText";
import { createPortal } from "react-dom";
import type { Buffer, Buffers } from "./buffers";
import { workspaceProblemNavigationOrder, type SemanticLocation, type WorkspaceProblem } from "./Intelligence";
import { documentUri } from "../lsp/documentUri";
import { validProblemPosition } from "../shell/nextWorkspaceProblem";
import { useWorkspaceLanguageLookup, useWorkspaceProblems } from "./WorkspaceLanguages";
import { openLocation } from "../lib/revealLine";
import { api, request } from "../api/client";
import type { FileNode } from "../api/types";

export interface BuildProblemsInput {
  workspace_id: string;
  manifest: string;
  terminal: string;
}
interface BuildLocation {
  path: string;
  line: number;
  column: number;
  source_hash?: string | null;
  end?: {line: number; column: number};
}
interface BuildDiagnostic extends BuildLocation {
  severity: string;
  code: string;
  message: string;
  generated_location?: BuildLocation;
}

const BuildProblems = createContext<{
  build?: BuildProblemsInput;
  rows: readonly BuildDiagnostic[];
  setVisible: (visible: boolean) => void;
}>({rows: [], setVisible: () => {}});
const noBuildRows: readonly BuildDiagnostic[] = [];
const ProblemFilePaths = createContext<ReadonlySet<string>>(new Set());

export function FileProblemNames({buffers, children}: {buffers: Buffers; children: ReactNode}) {
  const reports = useWorkspaceProblems(buffers);
  const {rows} = useContext(BuildProblems);
  const paths = new Set(reports.filter(report => report.current).map(report => report.path));
  for (const report of rows) {
    for (const location of [report, report.generated_location]) {
      if (!location?.source_hash) continue;
      const buffer = buffers.values.get(location.path);
      if (!buffer || (!buffer.dirty && (!buffer.hash || buffer.hash.replace(/^sha256:/, "") === location.source_hash))) {
        paths.add(location.path);
      }
    }
  }
  return <ProblemFilePaths.Provider value={paths}>{children}</ProblemFilePaths.Provider>;
}

export function FileName({name, path, dirty, gitPaths}: {
  name: string; path?: string; dirty?: boolean; gitPaths?: ReadonlySet<string>;
}) {
  const problems = useContext(ProblemFilePaths);
  const problem = path !== undefined && problems.has(path);
  const changed = path !== undefined && gitPaths?.has(path);
  return <span className="simple-file-name" data-git={changed ? "uncommitted" : undefined}>
    <span className="simple-file-icon" aria-hidden="true">▤ </span>
    <span className={problem ? "simple-file-problem" : undefined}>{name}</span>
    {problem && <span className="simple-status-description"> · Problems reported</span>}
    {dirty && <span className="simple-file-unsaved" role="img" aria-label="Unsaved changes" title="Unsaved changes"> *</span>}
    {changed && <span className="simple-status-description" role="img" aria-label="Uncommitted changes"> · Uncommitted changes</span>}
  </span>;
}

export function BuildProblemsProvider({buffers, build, setVisible, children}: {
  buffers: Buffers;
  build?: BuildProblemsInput;
  setVisible: (visible: boolean) => void;
  children: ReactNode;
}) {
  const [buildReport, setBuildReport] = useState<{owner: BuildProblemsInput; diagnostics: BuildDiagnostic[]}>();
  useEffect(() => {
    if (!build) return;
    let active = true;
    let timer: number | undefined;
    async function read() {
      if (!build) return;
      try {
        const result = await request<{diagnostics: BuildDiagnostic[]; done: boolean}>(
          "GET", "/api/project-members/build-diagnostics?" + new URLSearchParams({ ...build }),
        );
        if (!active || buffers.workspaceId !== build.workspace_id) return;
        setBuildReport({owner: build, diagnostics: result.diagnostics});
        if (!result.done) timer = window.setTimeout(() => void read(), 750);
      } catch {
        if (active) setBuildReport(undefined);
      }
    }
    void read();
    return () => { active = false; if (timer !== undefined) clearTimeout(timer); };
  }, [build, buffers]);
  const rows = build && buildReport?.owner === build ? buildReport.diagnostics : noBuildRows;

  const value = useMemo(() => ({build, rows, setVisible}), [build, rows, setVisible]);
  return <BuildProblems.Provider value={value}>{children}</BuildProblems.Provider>;
}

export function useBuildProblemLineActions(buffer: Buffer, view: EditorView | null) {
  const {build, rows, setVisible} = useContext(BuildProblems);
  const text = buffer.text, path = buffer.file.path, revision = buffer.sourceRevision;
  const reported = useMemo(() => rows.flatMap(row => {
    const location = row.path === path ? row : row.generated_location;
    return location?.path === path && location.source_hash ? [{row, location}] : [];
  }), [rows, path]);
  const [proved, setProved] = useState<{text: string; revision: number; hash: string}>();
  useEffect(() => {
    if (!reported.length || buffer.transient || buffer.resourceDeleted) return;
    let current = true;
    void sourceDigest(text).then(hash => {
      if (current && buffer.text === text && buffer.sourceRevision === revision) {
        setProved({text, revision, hash: hash.slice("sha256:".length)});
      }
    }).catch(() => {});
    return () => { current = false; };
  }, [buffer, text, revision, reported, buffer.resourceDeleted]);

  if (!view || !build || buffer.transient || buffer.resourceDeleted || proved?.text !== text
      || proved.revision !== revision || authoredSource(view.state) !== text) return [];
  const lines = text.split("\n");
  return reported.flatMap(({row, location}) => {
    if (location.source_hash !== proved.hash ||
        !validProblemPosition(lines, {line: location.line - 1, character: location.column - 1})) return [];
    const line = view.state.doc.line(location.line);
    return [{
      at: line.from,
      glyph: "!",
      label: `Build ${row.severity} ${row.code} at ${location.line}:${location.column}: ${row.message}`,
      tone: row.severity === "error" ? "#d35c54" : "#a47a26",
      run: () => {
        if (buffer.sourceRevision === revision && buffer.text === text && authoredSource(view.state) === text) {
          setVisible(true);
        }
      },
    }];
  });
}

const NEXT_PROBLEM = "hickory:simple:next-problem";
export function requestProblemNavigation(direction: -1 | 1) { window.dispatchEvent(new CustomEvent(NEXT_PROBLEM, { detail: direction })); }
type ProblemNavigationTarget =
  | { current: boolean; location: SemanticLocation | null; problem: WorkspaceProblem }
  | { current: true; location: SemanticLocation; buildRow: BuildDiagnostic };

async function readBuildSource(file: FileNode) {
  const saved = file.doc_id
    ? await api.doc(file.doc_id).then(doc => ({ path: doc.path, content: doc.source }))
    : await api.file(file.path);
  const hash = (await sourceDigest(saved.content)).slice("sha256:".length);
  return { saved, hash };
}

export function WorkspaceProblems({ buffers, source, visible, setVisible, current, focusCurrent, captureOrigin, findFile, revealBuildProblem }: {
  buffers: Buffers;
  source?: Buffer;
  visible: boolean;
  setVisible: (value: boolean) => void;
  current: () => SemanticLocation | null;
  focusCurrent: () => void;
  captureOrigin: () => { current: () => boolean; editorCurrent: () => boolean };
  findFile: (path: string) => FileNode | undefined;
  revealBuildProblem: (path: string, line: number, character: number, source: string,
    current: () => boolean, originCurrent: () => boolean,
    selectionEnd?: {line: number; character: number}) => Promise<boolean>;
}) {
  const problems = useWorkspaceProblems(buffers), panel = useRef<HTMLDivElement>(null);
  const language = useWorkspaceLanguageLookup();
  const session = source ? language(source) : null;
  const {build, rows: buildRows} = useContext(BuildProblems);
  const [query, setQuery] = useState(""), [page, setPage] = useState(0), [notice, setNotice] = useState("");
  const navigation = useRef({build, visible, serial: 0});
  navigation.current.build = build;
  navigation.current.visible = visible;
  const close = () => { navigation.current.serial++; setVisible(false); focusCurrent(); };

  function beginNavigation(requirePanel: boolean) {
    const serial = ++navigation.current.serial, owner = build, workspace = buffers.workspaceId;
    const {current: origin, editorCurrent} = captureOrigin();
    let needsPanel = requirePanel;
    const current = () => navigation.current.serial === serial && navigation.current.build === owner
      && (!needsPanel || navigation.current.visible) && buffers.workspaceId === workspace;
    return { current, origin, editorCurrent, admit: () => { needsPanel = false; } };
  }

  function cleanBuildDestination(path: string, expected?: string): boolean {
    const buffer = buffers.values.get(path);
    return !buffer || (!buffer.dirty && !buffer.saving && !buffer.resourceDeleted && !buffer.transient
      && (expected === undefined || buffer.text === expected));
  }

  async function verifiedBuildSource(row: BuildLocation, cache: Map<string, ReturnType<typeof readBuildSource>>) {
    if (!row.source_hash || !cleanBuildDestination(row.path)) return null;
    let pending = cache.get(row.path);
    if (!pending) {
      const file = findFile(row.path);
      if (!file || file.dir) return null;
      pending = readBuildSource(file);
      cache.set(row.path, pending);
    }
    const {saved, hash} = await pending;
    if (saved.path !== row.path || hash !== row.source_hash || !cleanBuildDestination(row.path, saved.content)
        || !validProblemPosition(saved.content.split("\n"), {line: row.line - 1, character: row.column - 1})) return null;
    return saved;
  }

  async function openBuild(
    row: BuildDiagnostic, navigation: ReturnType<typeof beginNavigation>,
    cache: Map<string, ReturnType<typeof readBuildSource>> = new Map(),
  ) {
    if (!build || build.workspace_id !== buffers.workspaceId || !navigation.current() || !navigation.origin()) return false;
    if (row.generated_location && !await verifiedBuildSource(row.generated_location, cache)) return false;
    if (!navigation.current() || !navigation.origin()) return false;
    const saved = await verifiedBuildSource(row, cache);
    if (!saved || !navigation.current() || !navigation.origin()) return false;
    const end = row.end && {line: row.end.line, character: row.end.column - 1};
    const selectionEnd = end && (end.line > row.line || end.line === row.line && end.character > row.column - 1)
      && validProblemPosition(saved.content.split("\n"), {line: end.line - 1, character: end.character}) ? end : undefined;
    const revealed = await revealBuildProblem(row.path, row.line, row.column - 1, saved.content,
      navigation.current, navigation.editorCurrent, selectionEnd);
    if (revealed && navigation.current()) {
      navigation.admit();
      setVisible(false);
    }
    return revealed;
  }

  async function openBuildFromList(row: BuildDiagnostic) {
    const navigation = beginNavigation(true);
    setNotice("");
    try {
      if (!await openBuild(row, navigation) && navigation.current() && navigation.origin()) {
        setNotice("Build source changed. Run the build again for a current location.");
      }
    } catch (error) {
      if (navigation.current() && navigation.origin()) setNotice(String(error));
    }
  }

  async function moveProblem(direction: -1 | 1) {
    const navigation = beginNavigation(false);
    const candidates: ProblemNavigationTarget[] = problems.map(problem => ({current: problem.current, location: problem.location, problem}));
    for (const row of buildRows) {
      if (!row.source_hash || !cleanBuildDestination(row.path)) continue;
      const start = {line: row.line - 1, character: row.column - 1};
      candidates.push({current: true, location: {uri: documentUri(row.path), range: {start, end: start}}, buildRow: row});
    }
    const cache = new Map<string, ReturnType<typeof readBuildSource>>();
    for (const candidate of workspaceProblemNavigationOrder(candidates, current(), direction)) {
      if (!navigation.current() || !navigation.origin()) return;
      if ("problem" in candidate) {
        if (open(candidate.problem)) return;
      } else {
        try {
          if (await openBuild(candidate.buildRow, navigation, cache)) return;
        } catch {
          // An unreadable target is still reported in Problems.
        }
      }
    }
    if (navigation.current() && navigation.origin()) {
      setNotice("No current source locations. Reports remain available below.");
      setVisible(true);
    }
  }
  const matching = problems.filter(problem => `${problem.path} ${problem.message}`.toLowerCase().includes(query.toLowerCase()));
  const last = Math.max(0, Math.ceil(matching.length / 100) - 1), selectedPage = Math.min(page, last);
  function open(problem: WorkspaceProblem) {
    const location = problem.location;
    if (!problem.current || !location || problem.source === null || buffers.values.get(problem.path)?.text !== problem.source) {
      setNotice("Problem source changed or its location is unversioned. Refresh diagnostics.");
      return false;
    }
    navigation.current.serial++;
    openLocation(problem.path, location.range.start.line + 1, location.range.start.character, true, problem.source);
    setVisible(false);
    return true;
  }
  useEffect(() => { if (visible) panel.current?.focus(); }, [visible]);
  useEffect(() => {
    const move = (event: Event) => {
      const direction = (event as CustomEvent).detail;
      if (direction !== -1 && direction !== 1) return;
      void moveProblem(direction);
    };
    window.addEventListener(NEXT_PROBLEM, move); return () => window.removeEventListener(NEXT_PROBLEM, move);
  });
  const matchingBuild = buildRows.filter(row => `${row.path} ${row.generated_location?.path ?? ""} ${row.code} ${row.message}`.toLowerCase().includes(query.toLowerCase()));
  const count = problems.length + buildRows.length;
  return <><button type="button" onClick={() => { if (visible) close(); else setVisible(true); }} aria-label={`Problems: ${count} reported`}>Problems ({count})</button>{visible && createPortal(
    <div ref={panel} tabIndex={-1} className="simple-workspace-problems" role="dialog" aria-label="Workspace Problems" onKeyDown={event => { if (event.key === "Escape") { event.preventDefault(); close(); } }}>
      <button type="button" aria-label="Close Problems" onClick={close}>×</button>
      <strong>Problems</strong><p>Language-provider reports · {problems.filter(problem => problem.current).length} current locations</p>
      {source ? <p>
        <strong>{source.file.name} · {source.file.language ?? "Unclassified source"}</strong><br />
        {!session?.client || !session.ready ? "No language session is attached to this file."
          : problems.some(problem => problem.path === source.file.path && problem.current) ? "Provider locations match the current file text."
          : session.diagnostics.length === 0 && session.diagnosticSource === source.text ? "The provider reported zero problems for the current file text."
          : "No source-bound diagnostic report for the current file text."}
      </p> : <p>Open a source file to see its diagnostic status.</p>}
      <input aria-label="Filter problems" value={query} onChange={event => { setQuery(event.target.value); setPage(0); }} />
      {notice && <p role="status">{notice}</p>}
      {!matching.length && !matchingBuild.length && <p>{query ? "No received reports match the filter." : "No workspace problems have been reported."}</p>}
      {matching.slice(selectedPage * 100, (selectedPage + 1) * 100).map(problem => <div key={problem.id}>
        <button type="button" disabled={!problem.current} title={!problem.current ? "The diagnostic is stale. Refresh workspace problems before navigating." : undefined} onClick={() => open(problem)}>{problem.path}{problem.location ? `:${problem.location.range.start.line + 1}` : ""} · {problem.message}</button>
        {!problem.current && <small>Source location stale or unversioned. <button type="button" onClick={() => { openLocation(problem.path, 1); setVisible(false); }}>Open file</button></small>}
      </div>)}
      {!!matchingBuild.length && <details open>
        <summary>Build reports ({matchingBuild.length})</summary>
        {matchingBuild.map((row, index) => <div key={index}>
          {row.source_hash && <button type="button" onClick={() => void openBuildFromList(row)}>
            Go to {row.path}:{row.line}
          </button>}
          <button type="button" onClick={() => { openLocation(row.path, 1); setVisible(false); }}>
            Open {row.path}
          </button>
          {row.generated_location && <button type="button" disabled={!row.generated_location.source_hash}
            onClick={() => void openBuildFromList({...row, ...row.generated_location, end: row.generated_location?.end, generated_location: undefined})}>
            Generated at {row.generated_location.path}:{row.generated_location.line}:{row.generated_location.column}
          </button>}
          <div>{row.line}:{row.column} · {row.severity} {row.code} · {row.message}</div>
        </div>)}
      </details>}
      {last > 0 && <div><button type="button" disabled={selectedPage === 0} title={selectedPage === 0 ? "You’re on the first page." : undefined} onClick={() => setPage(selectedPage - 1)}>Previous results</button><span>{selectedPage + 1}/{last + 1}</span><button type="button" disabled={selectedPage === last} title={selectedPage === last ? "You’re on the last page." : undefined} onClick={() => setPage(selectedPage + 1)}>Next results</button></div>}
    </div>, document.body)}</>;
}
</ui:copy>

<ui:file path="apps/web/src/simple/Problems.tsx"><ui:paste select="#simple-browser-workspace-problems"/></ui:file>
</ui:doc>
