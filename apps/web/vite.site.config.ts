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
