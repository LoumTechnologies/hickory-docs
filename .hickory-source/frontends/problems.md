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
against the destination. Each row also offers file navigation when the
coordinate cannot be applied.

Use the same report for the editor's right gutter. Compare the source hash
asynchronously, then check the buffer revision, authored editor text and
reported column before placing a marker. A marker opens Problems. The
rail's existing overflow behavior keeps neighboring line centers stable.

<ui:copy id="simple-browser-workspace-problems">
import { createContext, useContext, useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import type { EditorView } from "@codemirror/view";
import { sourceDigest } from "../lsp/diagnosticRevision";
import { authoredSource } from "./SourceText";
import { createPortal } from "react-dom";
import type { Buffer, Buffers } from "./buffers";
import { nextWorkspaceProblem, type SemanticLocation, type WorkspaceProblem } from "./Intelligence";
import { useWorkspaceLanguageLookup, useWorkspaceProblems } from "./WorkspaceLanguages";
import { openLocation } from "../lib/revealLine";
import { api, request } from "../api/client";

export interface BuildProblemsInput {
  workspace_id: string;
  manifest: string;
  terminal: string;
}
interface BuildDiagnostic {
  path: string;
  line: number;
  column: number;
  severity: string;
  code: string;
  message: string;
  source_hash?: string | null;
}

const BuildProblems = createContext<{
  build?: BuildProblemsInput;
  rows: readonly BuildDiagnostic[];
  setVisible: (visible: boolean) => void;
}>({rows: [], setVisible: () => {}});
const noBuildRows: readonly BuildDiagnostic[] = [];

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
  const reported = useMemo(() => rows.filter(row => row.path === path && !!row.source_hash), [rows, path]);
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
  return reported.flatMap(row => {
    if (row.source_hash !== proved.hash || row.line < 1 || row.line > view.state.doc.lines) return [];
    const line = view.state.doc.line(row.line);
    if (row.column < 1 || row.column > line.length + 1) return [];
    return [{
      at: line.from,
      glyph: "!",
      label: `Build ${row.severity} ${row.code} at ${row.line}:${row.column}: ${row.message}`,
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
export function WorkspaceProblems({ buffers, source, visible, setVisible, current, focusCurrent }: { buffers: Buffers; source?: Buffer; visible: boolean; setVisible: (value: boolean) => void; current: () => SemanticLocation | null; focusCurrent: () => void }) {
  const close = () => { setVisible(false); focusCurrent(); };
  const problems = useWorkspaceProblems(buffers), panel = useRef<HTMLDivElement>(null);
  const language = useWorkspaceLanguageLookup();
  const session = source ? language(source) : null;
  const {build, rows: buildRows} = useContext(BuildProblems);
  const [query, setQuery] = useState(""), [page, setPage] = useState(0), [notice, setNotice] = useState("");
  const navigation = useRef({build, visible, serial: 0});
  navigation.current.build = build;
  navigation.current.visible = visible;
  async function openBuild(row: BuildDiagnostic) {
    const owner = build;
    if (!owner || !row.source_hash) return;
    const serial = ++navigation.current.serial;
    const current = () => navigation.current.serial === serial && navigation.current.build === owner
      && navigation.current.visible && buffers.workspaceId === owner.workspace_id;
    try {
      const saved = await api.file(row.path);
      const editor = buffers.values.get(row.path);
      if (!current()) return;
      const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(saved.content));
      const hash = [...new Uint8Array(digest)].map(byte => byte.toString(16).padStart(2, "0")).join("");
      if (!current()) return;
      const lines = saved.content.split("\n");
      const target = lines[row.line - 1]?.replace(/\r$/, "");
      if (saved.path !== row.path || hash !== row.source_hash || target === undefined
          || row.column < 1 || row.column > target.length + 1
          || editor && (buffers.values.get(row.path) !== editor || editor.text !== saved.content)) {
        setNotice("Build source changed. Run the build again for a current location.");
        return;
      }
      openLocation(row.path, row.line, row.column - 1, true, saved.content);
      setVisible(false);
    } catch (error) {
      if (current()) setNotice(String(error));
    }
  }
  const matching = problems.filter(problem => `${problem.path} ${problem.message}`.toLowerCase().includes(query.toLowerCase()));
  const last = Math.max(0, Math.ceil(matching.length / 100) - 1), selectedPage = Math.min(page, last);
  const open = (problem: WorkspaceProblem) => {
    const location = problem.location;
    if (!problem.current || !location || problem.source === null || buffers.values.get(problem.path)?.text !== problem.source) { setNotice("Problem source changed or its location is unversioned. Refresh diagnostics."); return; }
    openLocation(problem.path, location.range.start.line + 1, location.range.start.character, true, problem.source); setVisible(false);
  };
  useEffect(() => { if (visible) panel.current?.focus(); }, [visible]);
  useEffect(() => {
    const move = (event: Event) => {
      const direction = (event as CustomEvent).detail;
      if (direction !== -1 && direction !== 1) return;
      const target = nextWorkspaceProblem(problems, current(), direction);
      if (target) open(target); else { setNotice("No current source locations. Provider messages remain available below."); setVisible(true); }
    };
    window.addEventListener(NEXT_PROBLEM, move); return () => window.removeEventListener(NEXT_PROBLEM, move);
  }, [problems, current]);
  const matchingBuild = buildRows.filter(row => `${row.path} ${row.code} ${row.message}`.toLowerCase().includes(query.toLowerCase()));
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
        <summary>Solution build reports ({matchingBuild.length})</summary>
        {matchingBuild.map((row, index) => <div key={index}>
          {row.source_hash && <button type="button" onClick={() => void openBuild(row)}>
            Go to {row.path}:{row.line}
          </button>}
          <button type="button" onClick={() => { openLocation(row.path, 1); setVisible(false); }}>
            Open {row.path}
          </button>
          <div>{row.line}:{row.column} · {row.severity} {row.code} · {row.message}</div>
        </div>)}
      </details>}
      {last > 0 && <div><button type="button" disabled={selectedPage === 0} title={selectedPage === 0 ? "You’re on the first page." : undefined} onClick={() => setPage(selectedPage - 1)}>Previous results</button><span>{selectedPage + 1}/{last + 1}</span><button type="button" disabled={selectedPage === last} title={selectedPage === last ? "You’re on the last page." : undefined} onClick={() => setPage(selectedPage + 1)}>Next results</button></div>}
    </div>, document.body)}</>;
}
</ui:copy>

<ui:file path="apps/web/src/simple/Problems.tsx"><ui:paste select="#simple-browser-workspace-problems"/></ui:file>
</ui:doc>
