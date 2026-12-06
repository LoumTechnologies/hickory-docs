<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/vite.site.config.ts

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-2cea88e563a6"></a>
## `apps/web/vite.site.config.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [A Drawn Diagram Is Document Text](../../../guarantees/authoring/a-drawn-diagram-is-document-text/contract.md), [A viewer snapshot keeps recorded results historical](../../../guarantees/embedding/a-viewer-snapshot-keeps-recorded-results-historical/contract.md).

<a id="f-2cea88e563a6-revision"></a>
### `revision`

Build config for the **static marketing site**.
A second config rather than a multi-page build, because the two outputs go
to different places and are deployed by different things: this one to
hickorydocs.com, the editor build to the Simple workspace hosts. Sharing a source tree
is deliberate — the demos on the site are live demos of the editor, so they
legitimately import the same CodeMirror and ribbon code the app does. What
is NOT shared is what each build reaches for at runtime: the site has no API
client at all.

<storycode:copy id="f-2cea88e563a6-revision">
// Build config for the **static marketing site**.
//
// A second config rather than a multi-page build, because the two outputs go
// to different places and are deployed by different things: this one to
// hickorydocs.com, the default one into the desktop app. Sharing a source tree
// is deliberate — the demos on the site are live demos of the editor, so they
// legitimately import the same CodeMirror and ribbon code the app does. What
// is NOT shared is what each build reaches for at runtime: the site has no API
// client at all.
import { defineConfig, type Plugin } from "vite";
import react from "@vitejs/plugin-react";
import { resolve } from "node:path";
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import type { PublishedSiteDeployment } from "./src/config";
function revision(): string {
  try { return process.env.GITHUB_SHA ?? execFileSync("git", ["rev-parse", "HEAD"], { encoding: "utf8" }).trim(); }
  catch { return ""; }
}

</storycode:copy>
### Name the deployed build

The deployment job supplies the canonical site origin and its environment.
The Actions run and attempt distinguish builds of the same source commit. A
local build has no deployment label. The emitted observation manifest binds
that label to the generated landing page and the exact bytes served at `/site`.

<storycode:copy id="site-observation-deployment">
function publishedDeployment(sourceRevision: string): PublishedSiteDeployment | null {
  const { HICKORY_SITE_DEPLOYMENT_ORIGIN: configuredOrigin, HICKORY_SITE_DEPLOYMENT_ENVIRONMENT: environment,
    GITHUB_RUN_ID: run, GITHUB_RUN_ATTEMPT: attempt } = process.env;
  if (!configuredOrigin) return null;
  const origin = new URL(configuredOrigin);
  if (origin.protocol !== "https:" || origin.href !== `${origin.origin}/`
    || (environment !== "production" && environment !== "staging")
    || !run || !/^[1-9][0-9]*$/.test(run) || !attempt || !/^[1-9][0-9]*$/.test(attempt)
    || !/^[a-f0-9]{40}$/.test(sourceRevision)) {
    throw new Error("Site deployment observation requires an HTTPS origin, environment, Actions attempt and source commit.");
  }
  return { origin: origin.origin, environment, release: `pages-${run}-${attempt}`, revision: sourceRevision,
    path: "/site", event: "landing_viewed" };
}

const sourceRevision = revision();
const siteDeployment = publishedDeployment(sourceRevision);

</storycode:copy>
<a id="f-2cea88e563a6-emitAsIndex"></a>
### `emitAsIndex`

Serve the read-only workspace entry as `index.html`. The source `index.html`
belongs to the live workspace build. The analytics landing page stays separate
as `site.html`, served at `/site` by Cloudflare Pages.

<storycode:copy id="f-2cea88e563a6-emitAsIndex">
// Publish the read-only Simple Browser entry at the static host's root.
// Keep index.html in the source tree as the live workspace entry.
function emitAsIndex(): Plugin {
  return {
    name: "hickory:emit-as-index",
    enforce: "post",
    generateBundle(_options, bundle) {
      const home = bundle["home.html"];
      if (home) {
        delete bundle["home.html"];
        home.fileName = "index.html";
        bundle[home.fileName] = home;
      }
      if (!siteDeployment) return;
      const landing = bundle["site.html"];
      if (!landing || landing.type !== "asset") this.error("Expected the built analytics landing page.");
      const artifactSha256 = createHash("sha256").update(landing.source).digest("hex");
      const { path, event, ...deployment } = siteDeployment;
      this.emitFile({
        type: "asset", fileName: "release-observation.json",
        source: JSON.stringify({ schema_version: 1, deployment, artifact: { path, sha256: artifactSha256 }, event }) + "\n",
      });
    },
  };
}

</storycode:copy>
<a id="f-2cea88e563a6-export_statement"></a>
### `export_statement`

<storycode:copy id="f-2cea88e563a6-export_statement">
export default defineConfig({
  plugins: [react(), emitAsIndex()],
  define: {
    "import.meta.env.VITE_SOURCE_REVISION": JSON.stringify(sourceRevision),
    __HICKORY_SITE_DEPLOYMENT__: JSON.stringify(siteDeployment),
  },
  base: "./",
  worker: { format: "iife" },
  build: {
    outDir: "dist-site",
    emptyOutDir: true,
    rollupOptions: {
      input: { home: resolve(import.meta.dirname, "home.html"), source: resolve(import.meta.dirname, "source.html"), ci: resolve(import.meta.dirname, "ci.html"), snapshot: resolve(import.meta.dirname, "snapshot.html"), site: resolve(import.meta.dirname, "site.html"), ...(process.env.HICKORY_SITE_ONLY === "1" ? {} : {
        embed: resolve(import.meta.dirname, "embed.html"), iframe: resolve(import.meta.dirname, "iframe.html"),
      }) },
    },
  },
});
</storycode:copy>

### Assemble `apps/web/vite.site.config.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/vite.site.config.ts"><storycode:paste select="#f-2cea88e563a6-revision"/><storycode:paste select="#site-observation-deployment"/><storycode:paste select="#f-2cea88e563a6-emitAsIndex"/><storycode:paste select="#f-2cea88e563a6-export_statement"/></storycode:file>

</storycode:doc>
