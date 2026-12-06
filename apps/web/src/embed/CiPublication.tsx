import { useEffect, useRef, useState } from "react";
import { DocumentEmbed } from "./DocumentEmbed";
import { sha256 } from "../lib/reviews";

type GithubTarget = {
  repository: string; pr: string; revision: string; run: string; attempt: string;
};
type GithubRun = Omit<GithubTarget, "revision"> & { head_revision: string; base_revision: string };
type CapturedScreenshot = { media_type: "image/png"; sha256: string; base64: string };

const githubRepo = /^[A-Za-z0-9_.-]+\/[A-Za-z0-9_.-]+$/;
const githubNumber = /^[1-9][0-9]*$/;
const commitSha = /^[a-f0-9]{40}$/;
const contentSha = /^[a-f0-9]{64}$/;

function prTarget(query: URLSearchParams): GithubTarget | undefined {
  const fields = ["repository", "pr", "revision", "run", "attempt"] as const;
  if (!fields.some(name => query.has(name))) return;
  const [repository, pr, revision, run, attempt] = fields.map(name => query.get(name) ?? "");
  return { repository, pr, revision, run, attempt };
}

function validGithubRun(run: GithubRun): boolean {
  return typeof run.repository === "string" && githubRepo.test(run.repository)
    && [run.pr, run.run, run.attempt].every(value => typeof value === "string" && githubNumber.test(value))
    && [run.head_revision, run.base_revision].every(value => typeof value === "string" && commitSha.test(value));
}

async function validateScreenshot(screenshot: CapturedScreenshot) {
  if (screenshot.media_type !== "image/png" || !contentSha.test(screenshot.sha256)
    || typeof screenshot.base64 !== "string" || screenshot.base64.length > 1_398_104) {
    throw Error("Invalid captured screenshot");
  }
  const bytes = Uint8Array.from(atob(screenshot.base64), char => char.charCodeAt(0));
  const signature = "89504e470d0a1a0a0000000d49484452";
  const hex = (values: Uint8Array) => Array.from(values, byte => byte.toString(16).padStart(2, "0")).join("");
  if (bytes.length < 33 || bytes.length > 1024 * 1024 || hex(bytes.slice(0, 16)) !== signature) {
    throw Error("Invalid captured PNG");
  }
  const header = new DataView(bytes.buffer);
  const dimensions = [header.getUint32(16), header.getUint32(20)];
  if (dimensions.some(size => !size || size > 4096)) throw Error("Invalid screenshot dimensions");
  if (hex(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes))) !== screenshot.sha256) {
    throw Error("Captured screenshot hash differs");
  }
}

export interface CiCheck {
  id: string; owner: string; source: string; source_hash: string;
  status: "passed" | "failed" | "blocked" | "timed_out" | "unavailable";
  argv: string[]; needs: string[]; assertion: string; exit_code: number | null;
  elapsed_seconds: number | null; logs: { stdout?: string; stderr?: string };
  inputs?: Record<string, string>; definition_sha256?: string; screenshot?: CapturedScreenshot;
}
export interface CiPublication {
  format: "hickory-ci-publication"; version: 1; title: string; captured_at: string;
  base_revision: string; tested_revision: string | null; scope: string; checks: CiCheck[];
  github?: GithubRun;
}
export async function decodeCiPublication(value: unknown, target?: GithubTarget): Promise<CiPublication> {
  const v = value as CiPublication;
  if (!v || v.format !== "hickory-ci-publication" || v.version !== 1 || typeof v.title !== "string" || typeof v.scope !== "string" || typeof v.captured_at !== "string" || !/^[a-f0-9]{40}$/.test(v.base_revision) || v.tested_revision !== null && !/^[a-f0-9]{40}$/.test(v.tested_revision) || !Array.isArray(v.checks) || !v.checks.length) throw Error("Unsupported CI publication");
  if (v.github && (!validGithubRun(v.github) || !v.tested_revision || v.base_revision !== v.tested_revision)) {
    throw Error("Invalid GitHub run evidence");
  }
  if (target && (!commitSha.test(target.revision) || target.revision !== v.tested_revision
    || !v.github || target.repository !== v.github.repository || target.pr !== v.github.pr
    || target.run !== v.github.run || target.attempt !== v.github.attempt)) {
    throw Error("Evidence does not match the requested PR, revision and run attempt");
  }
  const ids = new Set<string>();
  for (const c of v.checks) {
    if (!c || typeof c.id !== "string" || !/^[a-z][a-z0-9-]*$/.test(c.id) || ids.has(c.id) || typeof c.owner !== "string" || typeof c.source !== "string" || !/^[a-f0-9]{64}$/.test(c.source_hash) || !["passed", "failed", "blocked", "timed_out", "unavailable"].includes(c.status) || !Array.isArray(c.argv) || c.argv.some(a => typeof a !== "string") || !Array.isArray(c.needs) || c.needs.some(n => typeof n !== "string") || c.assertion !== "exit-zero" || c.exit_code !== null && !Number.isInteger(c.exit_code) || c.elapsed_seconds !== null && (typeof c.elapsed_seconds !== "number" || !Number.isFinite(c.elapsed_seconds) || c.elapsed_seconds < 0) || !c.logs || [c.logs.stdout, c.logs.stderr].some(log => log !== undefined && typeof log !== "string")) throw Error("Invalid CI check");
    if (await sha256(c.source) !== c.source_hash) throw Error("Captured source hash differs");
    if (c.inputs !== undefined && (!c.inputs || typeof c.inputs !== "object" || Array.isArray(c.inputs)
      || Object.values(c.inputs).some(hash => typeof hash !== "string" || !contentSha.test(hash)))) {
      throw Error("Invalid declared input hashes");
    }
    if (c.definition_sha256 !== undefined && !contentSha.test(c.definition_sha256)) throw Error("Invalid check definition hash");
    if (c.screenshot) await validateScreenshot(c.screenshot);
    ids.add(c.id);
  }
  return v;
}

export function CiPublicationView({ publication }: { publication: CiPublication }) {
  const [selected, setSelected] = useState(publication.checks[0].id);
  const check = publication.checks.find(c => c.id === selected)!;
  const [draft, setDraft] = useState<string | null>(null);
  const [editing, setEditing] = useState(false);
  const passed = publication.checks.filter(c => c.status === "passed").length;
  const github = publication.github;
  const repositoryUrl = github ? `https://github.com/${github.repository}` : "";
  function choose(id: string) { setSelected(id); setDraft(null); setEditing(false); }
  function download() {
    const url = URL.createObjectURL(new Blob([draft ?? check.source], { type: "text/markdown;charset=utf-8" }));
    const link = document.createElement("a"); link.href = url; link.download = check.owner.split("/").pop() ?? "document.md"; link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  }
  return <div className="ci-publication">
    <header className="ci-masthead"><a href="https://hickorydocs.com">Hickory Docs</a><span>{github ? "GitHub Actions evidence" : "Local execution · static evidence"}</span></header>
    <section className="ci-intro"><h1>{publication.title}</h1>
      {github && <p><a href={`${repositoryUrl}/pull/${github.pr}`}>Pull request #{github.pr}</a> · <a href={`${repositoryUrl}/actions/runs/${github.run}/attempts/${github.attempt}`}>GitHub run, attempt {github.attempt}</a></p>}

      <div className="ci-summary"><strong>{passed} / {publication.checks.length} checks passed</strong><span>Captured {new Date(publication.captured_at).toLocaleString()}</span></div>
      <p className="ci-muted">{publication.tested_revision ? `Tested commit ${publication.tested_revision}` : `Working-tree run based on ${publication.base_revision.slice(0, 12)} · no tested commit associated`}</p>
      {github && <p className="ci-muted">PR head <code>{github.head_revision}</code> · PR base <code>{github.base_revision}</code></p>}
    </section>
    <div className="ci-workspace"><aside aria-label="Checks"><h2>Checks and their documents</h2>{publication.checks.map(c => <button key={c.id} aria-pressed={selected === c.id} onClick={() => choose(c.id)}><span className={`ci-status ci-status-${c.status}`}>{c.status.replaceAll("_", " ")}</span><strong>{c.id}</strong><small>{c.owner.split("/").slice(-2).join("/")}</small></button>)}<p className="ci-muted">{publication.scope}</p></aside>
    <main><section className="ci-result" aria-label="Check result"><div><span className={`ci-status ci-status-${check.status}`}>{check.status.replaceAll("_", " ")}</span><h2>{check.id}</h2></div><code>{check.argv.join(" ")}</code><p>Assertion: command exits with zero · observed exit {check.exit_code ?? "unavailable"} · {check.elapsed_seconds ?? "—"} seconds</p>
      {check.needs.length > 0 && <p>Depends on: {check.needs.join(", ")}</p>}
      {check.screenshot && <figure>
        <img style={{ maxWidth: "100%", height: "auto" }} alt="Captured verifier failure"
          src={`data:image/png;base64,${check.screenshot.base64}`} />
        <figcaption>Captured failure screenshot</figcaption>
      </figure>}
      {(check.definition_sha256 || Object.keys(check.inputs ?? {}).length > 0) && <details>
        <summary>Bound inputs</summary>
        {check.definition_sha256 && <p>Check definition <code>{check.definition_sha256}</code></p>}
        <ul>{Object.entries(check.inputs ?? {}).map(([path, hash]) => <li key={path}>{path} <code>{hash}</code></li>)}</ul>
      </details>}
      <details><summary>Captured command logs</summary><h3>Standard output</h3><pre>{check.logs.stdout || "No output captured."}</pre><h3>Standard error</h3><pre>{check.logs.stderr || "No error output captured."}</pre></details>
    </section><section aria-label="Owning document"><div className="ci-document-heading"><div><p className="ci-eyebrow">The document behind this check</p><h2>{check.owner.split("/").slice(-2).join("/")}</h2></div><div className="ci-actions"><button onClick={() => { setEditing(!editing); if (editing) setDraft(null); }}>{editing ? "Return to captured source" : "Try editing a local draft"}</button><button onClick={download}>Download {editing ? "draft" : "source"}</button></div></div>
      {editing && <p className="ci-draft" role="status">Local draft · these edits have not been tested or saved. Switching checks discards this draft; download it to keep it.</p>}
      <DocumentEmbed key={`${check.id}:${editing}`} path={check.owner} revision={check.source_hash} source={draft ?? check.source} readOnly={!editing} onChange={change => setDraft(change.source)} />
      <p className="ci-muted ci-hash">Captured source SHA-256: {check.source_hash}</p>
    </section></main></div><footer>Built with Hickory’s document editor. Reading and editing here run no CI commands.</footer>
  </div>;
}

export function CiPublicationPage() {
  const [publication, setPublication] = useState<CiPublication | null>(null);
  const [error, setError] = useState("");
  const [target] = useState(() => prTarget(new URLSearchParams(location.search)));
  const importTicket = useRef(0);
  useEffect(() => {
    if (target) return;
    const controller = new AbortController();
    const packaged = document.getElementById("ci-capture");
    const loaded = packaged
      ? Promise.resolve().then(() => JSON.parse(packaged.textContent ?? ""))
      : fetch(new URL("ci-preview/bundle.json", location.href), { signal: controller.signal })
        .then(response => { if (!response.ok) throw Error(`Publication unavailable (${response.status})`); return response.json(); });
    void loaded.then(value => decodeCiPublication(value))
      .then(value => { if (!controller.signal.aborted) setPublication(value); })
      .catch(failure => { if (!controller.signal.aborted) setError(String(failure)); });
    return () => controller.abort();
  }, [target]);

  async function open(file: File) {
    const ticket = ++importTicket.current;
    setPublication(null);
    setError("");
    try {
      if (file.size > 8 * 1024 * 1024) throw Error("Evidence file exceeds the 8 MiB import limit");
      const value = await decodeCiPublication(JSON.parse(await file.text()), target);
      if (ticket === importTicket.current) setPublication(value);
    } catch (failure) {
      if (ticket === importTicket.current) setError(String(failure));
    }
  }

  if (publication) return <CiPublicationView publication={publication} />;
  if (target || error) return <main className="ci-loading">
    <h1>Open CI evidence</h1>
    {target && <p>Tested revision <code>{target.revision}</code></p>}
    {error && <p role="alert">{error}</p>}
    <label>Selected evidence JSON <input type="file" accept=".json,application/json"
      onChange={event => { const file = event.currentTarget.files?.[0]; if (file) void open(file); }} /></label>
  </main>;
  return <p className="ci-loading" role="status">Loading captured checks and documents…</p>;
}
