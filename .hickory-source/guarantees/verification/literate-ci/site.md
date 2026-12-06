<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Read a local CI run without a runner

For: maintainers sharing a selected run as a static website.

For a new run and export in one command, use
`python3 scripts/literate-ci.py --execute --site-output target/ci-site`.

You can also run the policy with `python3 scripts/literate-ci.py --execute`. The receipt
captures each owning document before execution. Then run
`python3 scripts/export-ci-site.py --run target/literate-ci/RUN-ID --output target/ci-site`.
The exporter builds the shared editor viewer and writes an independent directory
that can be served over HTTP at any path. It never executes the checks again.
Failed checks remain visible and do not prevent exporting their evidence.

Only check IDs selected in `ci/public-preview.json` are exported. Selection is an
explicit public-content decision: review those owners and their command logs
before hosting the bundle. This pilot has no publishing service or access-control
implementation. Private hosting must protect the entire exported directory.
Arbitrary environment variables, unselected documents, filesystem assets and the
raw receipt are not copied. Captured documents and log text are still real source
and output; the exporter does not promise automatic secret redaction.

## Capture the source that the run actually saw

The runner stores original source bytes with their hashes before launching checks.
If an owner no longer matches the planned hash, execution refuses. The exporter
uses this capture, never the current checkout's version. Edits in the viewer create
a local draft and explicitly cease to represent tested source. Downloading the
draft changes no repository and launches no commands.

## Open a PR result from the Actions check

Open **Literate PR evidence** in the PR checks and use its job summary.
Download the selected JSON artifact with the repository's existing access
controls and open it in the linked Hickory reader. The reader checks the
repository, PR, run attempt, and tested merge revision in the link before
opening the document. The PR head and base remain separately inspectable.
An earlier bundle cannot open under a link for another attempt or revision.

The workflow exports only the selected check's captured document, bound input
hashes, logs and explicitly selected PNG. It grants read-only repository
permissions and retains the selected evidence when the named command fails.
This is recorded CI evidence. Promotion still needs independent acceptance.
The artifact and its links stay on infrastructure chosen by the repository.

## Export selected evidence and static assets

Validate IDs, owner hashes and log paths before writing the destination. Refuse
missing captures and escaping symlinks. Omitted logs remain omitted. The preview
normalizes host-specific executable paths; it makes no new assertion about a
commit when the original receipt has no tested revision.

Build a portable data model solely from explicitly selected captured material.

<book:copy id="ci-export-selection">
#!/usr/bin/env python3
"""Export selected CI evidence for the Hickory browser reader."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile


def digest(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def contained_file(root, relative):
    if not isinstance(relative, str) or Path(relative).is_absolute():
        raise ValueError("Expected a relative captured artifact path")
    path = (root / relative).resolve()
    if not path.is_relative_to(root.resolve()) or not path.is_file():
        raise ValueError("Captured artifact is missing or escapes the run")
    return path


def github_context(report, arguments):
    repository, run_id, attempt, revision, event_file = arguments
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repository):
        raise ValueError("Invalid GitHub repository")
    if not all(re.fullmatch(r"[1-9][0-9]*", identifier) for identifier in (run_id, attempt)):
        raise ValueError("Invalid GitHub run identity")
    if not re.fullmatch(r"[a-f0-9]{40}", revision):
        raise ValueError("Invalid tested GitHub commit")
    clean = {"head": revision, "dirty": False}
    if report.get("tested_revision") != revision or report.get("base_revision") != revision or report.get("before") != clean or report.get("after") != clean:
        raise ValueError("Captured run does not match the clean tested GitHub commit")
    event = json.loads(Path(event_file).read_text(encoding="utf-8"))
    pr = event.get("pull_request")
    if not isinstance(pr, dict) or pr.get("base", {}).get("repo", {}).get("full_name") != repository:
        raise ValueError("GitHub event does not identify a pull request for this repository")
    if type(pr.get("number")) is not int or pr["number"] < 1:
        raise ValueError("Invalid GitHub pull request number")
    head = pr.get("head", {}).get("sha", "")
    base = pr.get("base", {}).get("sha", "")
    if not all(re.fullmatch(r"[a-f0-9]{40}", commit) for commit in (head, base)):
        raise ValueError("Invalid GitHub PR head or base")
    return dict(repository=repository, pr=str(pr["number"]), run=run_id, attempt=attempt,
                head_revision=head, base_revision=base)


def selected_screenshot(run, relative):
    path = contained_file(run, relative)
    if path.stat().st_size > 1024 * 1024:
        raise ValueError("Selected PNG exceeds the 1 MiB preview limit")
    data = path.read_bytes()
    if not data.startswith(b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR") or len(data) < 33:
        raise ValueError("Selected screenshot is not a PNG")
    width, height = struct.unpack(">II", data[16:24])
    if not (0 < width <= 4096 and 0 < height <= 4096):
        raise ValueError("Selected PNG dimensions exceed the preview limit")
    return dict(media_type="image/png", sha256=hashlib.sha256(data).hexdigest(),
                base64=base64.b64encode(data).decode("ascii"))


def bundle(run, selection, github=None):
    report = json.loads((run / "report.json").read_text())
    if report.get("version") != 1 or selection.get("version") != 1:
        raise ValueError("Unsupported run or selection version")
    selected = selection.get("checks")
    if not isinstance(selected, list) or not selected or len(set(selected)) != len(selected):
        raise ValueError("Select unique public check IDs")
    hosted = github_context(report, github) if github else None
    captured = report.get("documents", {})
    checks = {c["id"]: c for c in report["checks"]}
    if len(checks) != len(report["checks"]):
        raise ValueError("Duplicate captured check IDs")
    published = []
    for identity in selected:
        if not isinstance(identity, str) or not re.fullmatch(r"[a-z][a-z0-9-]*", identity) or identity not in checks:
            raise ValueError("Selected check is absent from the receipt")
        check = checks[identity]
        if check["status"] not in ("passed", "failed", "blocked", "timed_out", "unavailable"):
            raise ValueError("Incomplete check outcome")
        document = captured.get(check["owner"])
        if not document or digest(document["source"]) != document["source_hash"] or report["definition_hashes"].get(check["owner"]) != document["source_hash"]:
            raise ValueError("Missing or changed captured owner")
        logs = {}
        for kind in ("stdout", "stderr"):
            if selection.get("include_logs") is True and check.get(kind):
                data = contained_file(run, check[kind]).read_bytes()
                if len(data) > 1024 * 1024:
                    raise ValueError("Selected log exceeds the 1 MiB preview limit")
                logs[kind] = data.decode("utf-8", errors="replace")
        argv = list(check.get("declared_argv", check["argv"]))
        if argv and Path(argv[0]).is_absolute():
            argv[0] = Path(argv[0]).name
        row = dict(id=identity, owner=check["owner"], source=document["source"],
            source_hash=document["source_hash"], status=check["status"], argv=argv,
            needs=check.get("needs", []), assertion=check["assertion"],
            exit_code=check.get("exit_code"), elapsed_seconds=check.get("elapsed_seconds"), logs=logs)
        if "inputs" in check:
            row["inputs"] = check["inputs"]
        if "definition_sha256" in check:
            row["definition_sha256"] = check["definition_sha256"]
        if selection.get("include_screenshot") is True and check.get("screenshot"):
            row["screenshot"] = selected_screenshot(run, check["screenshot"])
        published.append(row)
    value = dict(format="hickory-ci-publication", version=1,
                title="Literate PR evidence" if hosted else "Literate CI, run locally",
                captured_at=report["finished_at"], base_revision=report["base_revision"],
                tested_revision=report.get("tested_revision"), checks=published,
                scope="Selected historical command outcomes; opening this page executes no checks.")
    if hosted:
        value["github"] = hosted
    return value


</book:copy>

The build includes only the CI entry and its imported assets. A new destination prevents accidental replacement of an existing publication.

<book:copy id="ci-export-package">
def retained_publication(path, expected):
    with path.open("rb") as source:
        content = source.read(8 * 1024 * 1024 + 1)
    if len(content) > 8 * 1024 * 1024:
        raise ValueError("Selected bundle exceeds the 8 MiB reader limit")
    value = json.loads(content)
    repository, pr, run, attempt, head, tested = expected
    captured = value.get("github", {})
    if (value.get("format") != "hickory-ci-publication" or value.get("version") != 1
            or any(captured.get(field) != wanted for field, wanted in (
                ("repository", repository), ("pr", pr), ("run", run), ("attempt", attempt),
                ("head_revision", head),
            ))
            or value.get("tested_revision") != tested or value.get("base_revision") != tested):
        raise ValueError("Selected bundle does not match this GitHub run, attempt and revision")
    return value


def portable_page(build, publication):
    """Inline the trusted reader assets; captured input is JSON data only."""
    html = (build / "ci.html").read_text(encoding="utf-8")
    asset = r'\./assets/[A-Za-z0-9_.-]+'

    def inline_script(match):
        data = contained_file(build, match[1]).read_bytes()
        encoded = base64.b64encode(data).decode("ascii")
        return f'<script type="module" src="data:text/javascript;base64,{encoded}"></script>'

    def inline_css(match):
        data = contained_file(build, match[1]).read_bytes()
        encoded = base64.b64encode(data).decode("ascii")
        return f'<link rel="stylesheet" href="data:text/css;base64,{encoded}">'

    html, scripts = re.subn(
        f'<script type="module" crossorigin src="({asset})"></script>', inline_script, html)
    html, styles = re.subn(f'<link rel="stylesheet" crossorigin href="({asset})">', inline_css, html)
    if scripts != 1 or styles != 1 or "./assets/" in html or "modulepreload" in html:
        raise ValueError("Portable reader has unresolved build assets")
    data = json.dumps(publication, ensure_ascii=True).replace("<", "\\u003c")
    return html.replace("</body>", f'<script type="application/json" id="ci-capture">{data}</script></body>', 1)


def build_portable(root, publication, output):
    with tempfile.TemporaryDirectory(prefix="hickory-ci-reader-") as temporary:
        build = Path(temporary) / "build"
        subprocess.run(["npm", "exec", "--", "vite", "build", "--config", "vite.ci.config.ts",
                        "--mode", "portable", "--outDir", str(build)],
                       cwd=root / "apps/web", check=True)
        html = portable_page(build, publication)
    with output.open("x", encoding="utf-8") as target:
        target.write(html)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sources = parser.add_mutually_exclusive_group(required=True)
    sources.add_argument("--run", type=Path)
    sources.add_argument("--portable-input", type=Path)
    parser.add_argument("--expect-github", nargs=6,
                        metavar=("REPOSITORY", "PR", "RUN", "ATTEMPT", "HEAD", "TESTED"))
    destination_options = parser.add_mutually_exclusive_group(required=True)
    destination_options.add_argument("--output", type=Path)
    destination_options.add_argument("--bundle-output", type=Path)
    destination_options.add_argument("--portable-output", type=Path)
    parser.add_argument("--github-pr", nargs=5, metavar=("REPOSITORY", "RUN", "ATTEMPT", "REVISION", "EVENT_FILE"))
    parser.add_argument("--selection", type=Path, default=Path("ci/public-preview.json"))
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    if args.portable_input:
        if not args.portable_output or not args.expect_github:
            raise ValueError("Packaging selected GitHub evidence needs an output and expected run identity")
        value = retained_publication(args.portable_input, args.expect_github)
        build_portable(root, value, args.portable_output)
        return
    if args.portable_output or args.expect_github:
        raise ValueError("Pass an existing selected GitHub bundle to package it")
    value = bundle(args.run.resolve(), json.loads(args.selection.read_text()), args.github_pr)
    encoded = json.dumps(value, indent=2) + "\n"
    if args.bundle_output:
        with args.bundle_output.open("x", encoding="utf-8") as output:
            output.write(encoded)
        return
    destination = args.output.resolve()
    if destination.exists():
        raise ValueError("Use a fresh output directory")
    subprocess.run(["npm", "exec", "--", "vite", "build", "--config", "vite.ci.config.ts"], cwd=root / "apps/web", check=True)
    shutil.copytree(root / "apps/web/dist-ci", destination)
    (destination / "index.html").write_bytes((destination / "ci.html").read_bytes())
    data = destination / "ci-preview/bundle.json"
    data.parent.mkdir()
    data.write_text(encoded, encoding="utf-8")
    print("Static CI site: " + str(destination))
    print("Serve this directory over HTTP, or upload it to your static host.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
        print("Export refused: " + str(error), file=sys.stderr)
        sys.exit(1)
</book:copy>

This reviewed pilot selects the runner safety tests and one publication refusal test. Logs are explicitly included; adding another check requires a public-content decision here.

<book:copy id="ci-public-selection">
{
  "version": 1,
  "checks": [
    "ci-runner-safety",
    "publication-input-safety"
  ],
  "include_logs": true
}
</book:copy>

Relative asset URLs support hosting under a subdirectory. Excluding the public directory prevents unrelated site content from entering standalone exports.

<book:copy id="ci-portable-build">
import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import { resolve } from "node:path";

export default defineConfig(({ mode }) => {
  const portable = mode === "portable";
  return {
    plugins: [react()],
    base: "./",
    publicDir: false,
    build: {
      outDir: "dist-ci",
      assetsInlineLimit: portable ? Number.MAX_SAFE_INTEGER : undefined,
      modulePreload: !portable,
      cssCodeSplit: !portable,
      rollupOptions: {
        input: resolve(import.meta.dirname, "ci.html"),
        output: { inlineDynamicImports: portable },
      },
    },
  };
});
</book:copy>

The static entry loads the same React document surface used by embeds. There is no engine connection or browser-triggered CI execution.

<book:copy id="ci-page-entry">
<!doctype html>
<html lang="en" data-theme="dark"><head><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1"><meta name="color-scheme" content="dark"><title>Literate CI · Hickory Docs</title></head><body><div id="root"></div><script type="module" src="./src/embed/ci.tsx"></script></body></html>
</book:copy>

Reuse the static UI session for the editor’s commands without attaching a native host.

<book:copy id="ci-page-mount">
import { createRoot } from "react-dom/client";
import { CiPublicationPage } from "./CiPublication";
import { StaticUiSurface } from "./StaticUiSurface";
import "../styles.css";
import "./ci.css";
createRoot(document.getElementById("root")!).render(<StaticUiSurface><CiPublicationPage /></StaticUiSurface>);
</book:copy>

Downloaded evidence is untrusted data. Validate its shape and source hashes before handing it to the shared editor. Text logs render as text, never as HTML.

<book:copy id="ci-publication-decoder">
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

</book:copy>

A check opens its captured owner beside its outcome. Editing is a disposable local draft: results stay historical, resetting restores the captured bytes, and downloading uses a browser blob without a server save.

<book:copy id="ci-publication-view">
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
</book:copy>

Keep navigation and outcomes scannable while the actual document receives the reading space. A single column on narrow screens preserves all controls and log text.

<book:copy id="ci-publication-layout">
body { margin:0; }
.ci-publication { --ci-border:#343c45; --ci-muted:#a4afbb; background:#171b20; color:#e4eaf0; min-height:100vh; font:15px/1.6 system-ui,sans-serif; }
.ci-publication a { color:#80c6ff; }
.ci-masthead { display:flex; justify-content:space-between; gap:1rem; padding:1rem 3vw; border-bottom:1px solid var(--ci-border); color:var(--ci-muted); }
.ci-masthead a { color:inherit; text-decoration:none; font-weight:700; }
.ci-intro { max-width:74rem; margin:0 auto; padding:3rem 3vw 2rem; }
.ci-intro h1 { font-size:clamp(2rem,5vw,3.5rem); letter-spacing:-.04em; line-height:1.1; margin:.5rem 0 1rem; }
.ci-intro > p { max-width:48rem; }
.ci-eyebrow { color:#72d4c5; font-size:.75rem; letter-spacing:.13em; text-transform:uppercase; margin:0; }
.ci-summary { display:flex; gap:1.5rem; align-items:center; flex-wrap:wrap; margin-top:1.5rem; }
.ci-summary strong { color:#9fdfa9; }
.ci-muted { color:var(--ci-muted); font-size:.85rem; }
.ci-workspace { display:grid; grid-template-columns:16rem minmax(0,1fr); gap:2rem; max-width:92rem; padding:0 3vw; margin:auto; }
.ci-workspace aside { align-self:start; position:sticky; top:1rem; }
.ci-workspace aside h2 { font-size:.9rem; }
.ci-workspace aside button { display:flex; flex-direction:column; align-items:flex-start; gap:.5rem; width:100%; padding:1rem; margin-bottom:.75rem; text-align:left; background:#20262d; color:inherit; border:1px solid var(--ci-border); border-radius:.5rem; cursor:pointer; overflow-wrap:anywhere; }
.ci-workspace aside button[aria-pressed=true] { border-color:#72d4c5; background:#23332f; }
.ci-workspace aside small { color:var(--ci-muted); }
.ci-status { display:inline-block; font:600 .75rem/1.5 system-ui,sans-serif; padding:.15rem .5rem; border:1px solid #727b86; border-radius:1rem; color:#d4dbe3; }
.ci-status-passed { color:#a6e7b1; border-color:#537a5b; }
.ci-status-failed,.ci-status-timed_out { color:#ffb6b6; border-color:#a46c6c; }
.ci-result { border:1px solid var(--ci-border); padding:1.25rem; border-radius:.5rem; background:#20262d; margin-bottom:2rem; }
.ci-result > div { display:flex; gap:.75rem; align-items:center; }
.ci-result h2 { margin:0; font-size:1.1rem; }
.ci-result code { display:block; margin-top:1rem; overflow-wrap:anywhere; white-space:pre-wrap; }
.ci-result p { color:var(--ci-muted); font-size:.85rem; }
.ci-result summary { cursor:pointer; }
.ci-result pre { white-space:pre-wrap; overflow-wrap:anywhere; max-height:24rem; overflow:auto; font-size:.8rem; }
.ci-document-heading { display:flex; justify-content:space-between; align-items:center; gap:1rem; flex-wrap:wrap; margin-bottom:1rem; }
.ci-document-heading h2 { font-size:1rem; margin:.2rem 0; overflow-wrap:anywhere; }
.ci-actions { display:flex; gap:.5rem; flex-wrap:wrap; }
.ci-actions button { cursor:pointer; border:1px solid var(--ci-border); border-radius:.3rem; background:#252d36; color:inherit; padding:.5rem .75rem; }
.ci-draft { background:#3e331e; color:#f3d8a0; padding:.75rem; border-radius:.3rem; }
.ci-hash { overflow-wrap:anywhere; }
.ci-publication footer { text-align:center; padding:3rem 1rem; color:var(--ci-muted); font-size:.85rem; }
.ci-loading { padding:3rem; }
@media(max-width:800px) { .ci-workspace { grid-template-columns:minmax(0,1fr); } .ci-workspace aside { position:static; } .ci-masthead { flex-wrap:wrap; } .ci-intro { padding-top:2rem; } }
</book:copy>

## Package the trusted reader with the selected evidence

The PR command runs in the candidate workflow. Its artifact supplies data to
the reader. Build the downloadable HTML in a subsequent default-branch
workflow to keep the browser code under the customer's approved revision.
Compare the selected bundle's GitHub identity with the triggering run and the
tested revision in its artifact name. Embed the JSON as inert data, and use
the same browser decoder to validate the captured source and screenshot.
The result opens directly from disk, with no site deployment or web server.

<book:copy id="ci-portable-reader-workflow">
name: Package literate PR evidence

on:
  workflow_run:
    workflows: ["Literate CI pilot"]
    types: [completed]

permissions: {}

jobs:
  portable-reader:
    name: Package the approved browser reader
    if: >-
      github.event.workflow_run.event == 'pull_request' &&
      github.event.workflow_run.path == '.github/workflows/literate-ci.yml' &&
      github.event.workflow_run.head_repository.id == github.event.repository.id &&
      github.event.workflow_run.pull_requests[0].number != null
    permissions:
      actions: read
      contents: read
    runs-on: ubuntu-latest
    timeout-minutes: 6
    steps:
      - uses: actions/checkout@v4
        with:
          ref: ${{ github.sha }}
          persist-credentials: false
      - uses: actions/setup-node@v4
        with:
          node-version: "22"
          cache: npm
          cache-dependency-path: apps/web/package-lock.json
      - run: npm ci --prefix apps/web
      - name: Select the matching evidence and package the reader
        env:
          GH_TOKEN: ${{ github.token }}
          SOURCE_RUN: ${{ github.event.workflow_run.id }}
          SOURCE_ATTEMPT: ${{ github.event.workflow_run.run_attempt }}
          SOURCE_HEAD: ${{ github.event.workflow_run.head_sha }}
          PR_NUMBER: ${{ github.event.workflow_run.pull_requests[0].number }}
        run: |
          set -euo pipefail
          name=$(gh api "repos/$GITHUB_REPOSITORY/actions/runs/$SOURCE_RUN/artifacts" |
            jq -er --arg attempt "$SOURCE_ATTEMPT" '
              .artifacts | map(select(.expired == false and
                (.name | test("^literate-pr-[a-f0-9]{40}-" + $attempt + "$"))))
              | if length == 1 then .[0].name else error("Expected one selected evidence artifact") end')
          tested=${name#literate-pr-}
          tested=${tested%-"$SOURCE_ATTEMPT"}
          gh run download "$SOURCE_RUN" --repo "$GITHUB_REPOSITORY" --name "$name" --dir "$RUNNER_TEMP/literate-evidence"
          python3 scripts/export-ci-site.py --portable-input "$RUNNER_TEMP/literate-evidence/hickory-pr-evidence.json" \
            --portable-output "$RUNNER_TEMP/hickory-pr-reader.html" --expect-github \
            "$GITHUB_REPOSITORY" "$PR_NUMBER" "$SOURCE_RUN" "$SOURCE_ATTEMPT" "$SOURCE_HEAD" "$tested"
      - uses: actions/upload-artifact@v4
        id: portable
        with:
          name: readable-pr-${{ github.event.workflow_run.head_sha }}-${{ github.event.workflow_run.run_attempt }}
          path: ${{ runner.temp }}/hickory-pr-reader.html
          if-no-files-found: error
      - name: Link the offline evidence
        env:
          ARTIFACT_URL: ${{ steps.portable.outputs.artifact-url }}
        run: |
          printf '[Download the packaged Hickory reader](%s). Extract and open the HTML in your browser.\n' "$ARTIFACT_URL" >> "$GITHUB_STEP_SUMMARY"
</book:copy>

<book:file path=".github/workflows/literate-evidence-reader.yml"><book:paste select="#ci-portable-reader-workflow"/></book:file>

### Assemble `scripts/export-ci-site.py`

<book:file path="scripts/export-ci-site.py"><book:paste select="#ci-export-selection"/><book:paste select="#ci-export-package"/></book:file>

### Assemble `ci/public-preview.json`

<book:file path="ci/public-preview.json"><book:paste select="#ci-public-selection"/></book:file>

### Assemble `apps/web/vite.ci.config.ts`

<book:file path="apps/web/vite.ci.config.ts"><book:paste select="#ci-portable-build"/></book:file>

### Assemble `apps/web/ci.html`

<book:file path="apps/web/ci.html"><book:paste select="#ci-page-entry"/></book:file>

### Assemble `apps/web/src/embed/ci.tsx`

<book:file path="apps/web/src/embed/ci.tsx"><book:paste select="#ci-page-mount"/></book:file>

### Assemble `apps/web/src/embed/CiPublication.tsx`

<book:file path="apps/web/src/embed/CiPublication.tsx"><book:paste select="#ci-publication-decoder"/><book:paste select="#ci-publication-view"/></book:file>

### Assemble `apps/web/src/embed/ci.css`

<book:file path="apps/web/src/embed/ci.css"><book:paste select="#ci-publication-layout"/></book:file>


Focused fixtures prove export uses captured bytes, preserves failures, excludes unselected content, and refuses a changed owner hash or an escaping log.

<book:copy id="ci-export-tests">
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("export_ci", Path(__file__).with_name("export-ci-site.py"))
export = importlib.util.module_from_spec(spec)
spec.loader.exec_module(export)


class ExportTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.run = Path(temporary.name)
        self.source = "# Captured, not the current checkout\n"
        self.report = dict(version=1, finished_at="2026-10-26T00:00:00Z", base_revision="a"*40, tested_revision=None,
            documents={"owner.md": dict(source=self.source, source_hash=export.digest(self.source))},
            definition_hashes={"owner.md": export.digest(self.source)},
            checks=[dict(id="selected", owner="owner.md", status="failed", argv=["/host/python3", "-c", "exit(1)"], needs=[], assertion="exit-zero", exit_code=1, stdout="out.log"),
                    dict(id="private", owner="private.md", status="passed")])
        (self.run / "out.log").write_text("failure evidence")
        self.selection = dict(version=1, checks=["selected"], include_logs=True)

    def bundle(self):
        (self.run / "report.json").write_text(json.dumps(self.report))
        return export.bundle(self.run, self.selection)

    def test_export_keeps_captured_failure_and_excludes_unselected_content(self):
        value = self.bundle()
        self.assertEqual(len(value["checks"]), 1)
        self.assertEqual(value["checks"][0]["source"], self.source)
        self.assertEqual(value["checks"][0]["status"], "failed")
        self.assertEqual(value["checks"][0]["logs"]["stdout"], "failure evidence")
        self.assertEqual(value["checks"][0]["argv"][0], "python3")
        self.assertIsNone(value["tested_revision"])
        self.assertNotIn("private.md", json.dumps(value))
        self.selection["include_logs"] = False
        self.assertEqual(self.bundle()["checks"][0]["logs"], {})

    def test_changed_or_missing_capture_is_refused(self):
        self.report["documents"]["owner.md"]["source"] = "changed"
        with self.assertRaises(ValueError): self.bundle()
        self.report["documents"] = {}
        with self.assertRaises(ValueError): self.bundle()

    def test_escape_and_duplicate_selection_are_refused(self):
        self.report["checks"][0]["stdout"] = "../outside.log"
        with self.assertRaises(ValueError): self.bundle()
        self.selection["checks"] *= 2
        with self.assertRaises(ValueError): self.bundle()


    def test_github_bundle_binds_clean_revision_and_only_selected_png(self):
        self.report["tested_revision"] = "a" * 40
        self.report["before"] = self.report["after"] = dict(head="a" * 40, dirty=False)
        event = self.run / "event.json"
        event.write_text(json.dumps({"pull_request": {
            "number": 41, "head": {"sha": "b" * 40},
            "base": {"sha": "c" * 40, "repo": {"full_name": "customer/repo"}},
        }}))
        arguments = ["customer/repo", "228", "2", "a" * 40, event]
        image = export.base64.b64decode("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAACklEQVQYV2NgAAAAAgABP4y1aAAAAABJRU5ErkJggg==")
        (self.run / "failure.png").write_bytes(image)
        self.report["checks"][0]["screenshot"] = "failure.png"
        self.report["checks"][0]["inputs"] = {"fixture.txt": "d" * 64}
        (self.run / "report.json").write_text(json.dumps(self.report))

        self.assertNotIn("screenshot", export.bundle(self.run, self.selection, arguments)["checks"][0])
        self.selection["include_screenshot"] = True
        value = export.bundle(self.run, self.selection, arguments)
        self.assertEqual(value["tested_revision"], "a" * 40)
        self.assertEqual(value["github"], dict(repository="customer/repo", pr="41", run="228",
            attempt="2", head_revision="b" * 40, base_revision="c" * 40))
        self.assertEqual(value["checks"][0]["inputs"], {"fixture.txt": "d" * 64})
        self.assertEqual(value["checks"][0]["screenshot"]["sha256"], export.hashlib.sha256(image).hexdigest())
        (self.run / "failure.png").write_text("<svg>not an image/png</svg>")
        with self.assertRaisesRegex(ValueError, "not a PNG"):
            export.bundle(self.run, self.selection, arguments)
        with self.assertRaisesRegex(ValueError, "clean tested"):
            export.bundle(self.run, self.selection, [*arguments[:3], "e" * 40, event])
    def test_packaged_reader_embeds_untrusted_content_as_data_and_refuses_other_revisions(self):
        value = self.bundle()
        value["github"] = {
            "repository": "customer/repo", "pr": "13", "run": "1", "attempt": "2",
            "head_revision": "b" * 40,
        }
        value["tested_revision"] = value["base_revision"]
        captured = '</script><script>not a renderer</script>'
        value["checks"][0]["source"] = captured
        incoming = self.run / "selected.json"
        incoming.write_text(json.dumps(value))
        arguments = ["customer/repo", "13", "1", "2", "b" * 40, value["tested_revision"]]
        self.assertEqual(export.retained_publication(incoming, arguments), value)
        with self.assertRaises(ValueError):
            export.retained_publication(incoming, [*arguments[:-1], "e" * 40])

        (self.run / "assets").mkdir()
        (self.run / "assets/reader.js").write_text("approvedScript();")
        (self.run / "assets/reader.css").write_text("body { color: black; }")
        (self.run / "ci.html").write_text('<html><head>'
            '<script type="module" crossorigin src="./assets/reader.js"></script>'
            '<link rel="stylesheet" crossorigin href="./assets/reader.css"></head><body></body></html>')
        packed = export.portable_page(self.run, value)
        self.assertNotIn(captured, packed)
        self.assertNotIn("./assets/", packed)
        data = packed.split('id="ci-capture">', 1)[1].split("</script>", 1)[0]
        self.assertEqual(json.loads(data)["checks"][0]["source"], captured)


if __name__ == "__main__":
    unittest.main()
</book:copy>
<book:file path="scripts/test-export-ci-site.py"><book:paste select="#ci-export-tests"/></book:file>

The view must preserve failed outcomes, show actual log text, and label drafts separately from historical evidence. Mock only the editor to test host interactions without duplicating its existing tests.

<book:copy id="ci-view-tests">
import { afterEach, expect, it, vi } from "vitest";
import { cleanup, fireEvent, render, screen } from "@testing-library/react";
import { CiPublicationView, decodeCiPublication, type CiPublication } from "./CiPublication";
vi.mock("./DocumentEmbed", () => ({ DocumentEmbed: ({ source, readOnly, onChange }: { source: string; readOnly: boolean; onChange: (change: { source: string }) => void }) => <textarea aria-label="Document" value={source} readOnly={readOnly} onChange={event => onChange({ source: event.target.value })} /> }));
vi.mock("../lib/reviews", () => ({ sha256: vi.fn(async (source: string) => source === "original" ? "a".repeat(64) : "b".repeat(64)) }));
afterEach(cleanup);
const publication: CiPublication = { format: "hickory-ci-publication", version: 1, title: "Local run", captured_at: "2026-10-26T00:00:00Z", base_revision: "a".repeat(40), tested_revision: null, scope: "Historical only", checks: [
  { id: "first", owner: "behavior/contract.md", source: "original", source_hash: "a".repeat(64), status: "failed", argv: ["python3", "test.py"], needs: [], assertion: "exit-zero", exit_code: 1, elapsed_seconds: 0.1, logs: { stderr: "actual failure" } },
  { id: "second", owner: "another/contract.md", source: "original", source_hash: "a".repeat(64), status: "passed", argv: ["python3"], needs: [], assertion: "exit-zero", exit_code: 0, elapsed_seconds: 0.1, logs: {} },
] };
it("rejects tampered source and duplicate check identities", async () => {
  await expect(decodeCiPublication(publication)).resolves.toBe(publication);
  await expect(decodeCiPublication({ ...publication, checks: [{ ...publication.checks[0], source: "changed" }] })).rejects.toThrow("hash");
  await expect(decodeCiPublication({ ...publication, checks: [publication.checks[0], publication.checks[0]] })).rejects.toThrow("Invalid");
});
it("refuses old or unmatched evidence for an exact GitHub check link", async () => {
  const revision = "c".repeat(40);
  const target = { repository: "customer/repo", pr: "12", revision, run: "81", attempt: "1" };
  const github = { repository: target.repository, pr: target.pr, run: target.run, attempt: target.attempt,
    head_revision: "d".repeat(40), base_revision: "e".repeat(40) };
  const evidence = { ...publication, github, base_revision: revision, tested_revision: revision };
  await expect(decodeCiPublication(evidence, target)).resolves.toBe(evidence);
  await expect(decodeCiPublication(publication, target)).rejects.toThrow("requested PR");
  await expect(decodeCiPublication(evidence, { ...target, revision: "f".repeat(40) })).rejects.toThrow("requested PR");
  await expect(decodeCiPublication(evidence, { ...target, attempt: "2" })).rejects.toThrow("requested PR");
});

it("keeps historical results separate from a disposable draft", () => {
  render(<CiPublicationView publication={publication} />);
  const document = screen.getByLabelText("Document") as HTMLTextAreaElement;
  expect(document.readOnly).toBe(true);
  expect(screen.getByText("actual failure")).toBeTruthy();
  fireEvent.click(screen.getByRole("button", { name: "Try editing a local draft" }));
  const draft = screen.getByLabelText("Document") as HTMLTextAreaElement;
  expect(draft.readOnly).toBe(false);
  fireEvent.change(draft, { target: { value: "my draft" } });
  expect(screen.getByRole("status").textContent).toContain("have not been tested");
  fireEvent.click(screen.getByRole("button", { name: /passed.*second/ }));
  expect((screen.getByLabelText("Document") as HTMLTextAreaElement).value).toBe("original");
  expect((screen.getByLabelText("Document") as HTMLTextAreaElement).readOnly).toBe(true);
});
</book:copy>
<book:file path="apps/web/src/embed/CiPublication.test.tsx"><book:paste select="#ci-view-tests"/></book:file>


## Exercise the exported site in a browser

This focused flow loads the production bundle and its real WASM parser, reads
logs, edits and downloads a draft, restores captured source, changes documents,
and checks the narrow layout. It also refuses accidental API requests.

<book:copy id="ci-static-browser-test">
import { test, expect } from "@playwright/test";
import { readFile } from "node:fs/promises";
import { pathToFileURL } from "node:url";
import type { CiPublication } from "../src/embed/CiPublication";

test("a static CI publication renders the real document and keeps edits local", async ({ page }) => {
  test.skip(!process.env.HICKORY_CI_PREVIEW, "Requires the exported local CI site");
  const apiRequests: string[] = [];
  page.on("request", request => { if (new URL(request.url()).pathname.startsWith("/api/")) apiRequests.push(request.url()); });
  await page.goto("/ci.html");
  await expect(page.getByRole("heading", { name: "Literate CI, run locally" })).toBeVisible();
  await expect(page.locator(".cm-editor")).toBeVisible();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "false");
  await page.getByText("Captured command logs", { exact: true }).click();
  await expect(page.getByText(/Ran 6 tests/)).toBeVisible();
  await page.getByRole("button", { name: "Try editing a local draft" }).click();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "true");
  await page.locator(".cm-content").press("Control+Home");
  await page.locator(".cm-content").pressSequentially("Local draft ");
  await expect(page.getByRole("status")).toContainText("have not been tested");
  const download = page.waitForEvent("download");
  await page.getByRole("button", { name: "Download draft" }).click();
  await expect((await download).suggestedFilename()).toBe("contract.md");
  await page.getByRole("button", { name: "Return to captured source" }).click();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "false");
  await page.getByRole("button", { name: /publication-input-safety/ }).click();
  await expect(page.getByRole("region", { name: "Check result" }).getByRole("heading", { level: 2 })).toHaveText("publication-input-safety");
  await expect(page.locator(".cm-editor")).toBeVisible();
  expect(apiRequests).toEqual([]);
  await page.setViewportSize({ width: 390, height: 844 });
  await expect(page.getByRole("heading", { name: "Literate CI, run locally" })).toBeVisible();
  expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
});

test("PR evidence keeps the captured failure and refuses it at the repaired revision", async ({ page }) => {
  const failedPath = process.env.HICKORY_CI_PR_FAILED;
  const passedPath = process.env.HICKORY_CI_PR_PASSED;
  test.skip(!failedPath || !passedPath, "Requires the two selected PR evidence files");

  const failed = JSON.parse(await readFile(failedPath!, "utf8")) as CiPublication;
  const passed = JSON.parse(await readFile(passedPath!, "utf8")) as CiPublication;
  const reviewLink = (publication: CiPublication) => {
    const run = publication.github!;
    const query = new URLSearchParams({
      repository: run.repository, pr: run.pr, run: run.run, attempt: run.attempt,
      revision: publication.tested_revision!,
    });
    return "/ci.html?" + query;
  };
  expect(failed.github?.pr).toBe(passed.github?.pr);
  expect(failed.tested_revision).not.toBe(passed.tested_revision);
  expect(failed.checks[0].status).toBe("failed");
  expect(passed.checks[0].status).toBe("passed");

  await page.goto(reviewLink(failed));
  await page.getByLabel("Selected evidence JSON").setInputFiles(failedPath!);
  await expect(page.getByText("Tested commit " + failed.tested_revision, { exact: true })).toBeVisible();
  await expect(page.getByRole("link", { name: "Pull request #" + failed.github!.pr })).toBeVisible();
  await expect(page.locator(".cm-content")).toBeVisible();
  const screenshot = page.getByRole("img", { name: "Captured verifier failure" });
  await expect(screenshot).toBeVisible();
  await expect.poll(() => screenshot.evaluate(element => (element as HTMLImageElement).naturalWidth)).toBeGreaterThan(0);
  await page.getByText("Bound inputs", { exact: true }).click();
  await expect(page.getByText("ci/pr-export-rows.txt", { exact: false }).last()).toBeVisible();
  await page.getByText("Captured command logs", { exact: true }).click();
  await expect(page.getByText("Expected 3 exported rows. Observed 2.", { exact: true })).toBeVisible();

  await page.goto(reviewLink(passed));
  await page.getByLabel("Selected evidence JSON").setInputFiles(failedPath!);
  await expect(page.getByRole("alert")).toContainText("does not match the requested PR, revision and run attempt");
  await expect(page.getByRole("heading", { name: "Literate PR evidence" })).toHaveCount(0);
  await page.getByLabel("Selected evidence JSON").setInputFiles(passedPath!);
  await expect(page.getByText("Tested commit " + passed.tested_revision, { exact: true })).toBeVisible();
  await expect(screenshot).toHaveCount(0);
  await page.getByText("Captured command logs", { exact: true }).click();
  await expect(page.getByText("Expected 3 exported rows. Observed 3.", { exact: true })).toBeVisible();
});

test("packaged PR evidence opens the captured document and screenshot offline", async ({ page, context }) => {
  const html = process.env.HICKORY_CI_OFFLINE_HTML;
  test.skip(!html, "Requires the packaged failed GitHub publication");
  const httpRequests: string[] = [];
  page.on("request", request => {
    if (/^https?:/.test(request.url())) httpRequests.push(request.url());
  });
  await context.setOffline(true);
  await page.goto(pathToFileURL(html!).href);
  await expect(page.getByRole("heading", { name: "Literate PR evidence" })).toBeVisible();
  await expect(page.getByText(/^Tested commit [a-f0-9]{40}$/)).toBeVisible();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "false");
  const screenshot = page.getByRole("img", { name: "Captured verifier failure" });
  await expect(screenshot).toBeVisible();
  await expect.poll(() => screenshot.evaluate(element => (element as HTMLImageElement).naturalWidth)).toBeGreaterThan(0);
  expect(httpRequests).toEqual([]);
});
</book:copy>
<book:file path="apps/web/e2e/ciPublication.spec.ts"><book:paste select="#ci-static-browser-test"/></book:file>


## Evidence from this implementation

Local validation on 2026-10-26 passed the six runner tests, the named publication
input-refusal test, three exporter boundary tests and two viewer tests. A focused
Chromium flow exercised the exported production bundle with the real WASM parser,
read-only viewing, logs, document switching, draft download and a 390px layout.
Frontend type checking and both build configurations were checked separately.
These observations do not certify all editor behavior or private hosting.

The [preserved public preview](preview.md) records its own original scope.
<book:include file="preview.md" />
</book:doc>
