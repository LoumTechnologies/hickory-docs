<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/config.ts

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-741c8df412c9"></a>
## `apps/web/src/config.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

<a id="f-741c8df412c9-PROJECT_KEY_PREFIX"></a>
### `PROJECT_KEY_PREFIX`

The one place `import.meta.env` is read.
Vite inlines these at BUILD time, so a value here is baked into the bundle
and is public by definition — never put a secret behind a `VITE_` name. The
module validates once at import and exports a frozen object, so a component
can never silently receive `undefined` from a typo'd variable name
(.instructions/config-and-environments.md).
One source tree, two builds:
- **the static site** (`site.html`): the marketing page and its in-browser
demos. No API client, no accounts, nothing to buy. Deployed to
hickorydocs.com.
- **the desktop app** (`index.html`): the editor, bundled by Tauri and
talking only to the local server in its own process.
There is no third. See `docs/specs/freeform/local-only.md`.
PostHog project write keys are `phc_…`.

<storycode:copy id="f-741c8df412c9-PROJECT_KEY_PREFIX">
// The one place `import.meta.env` is read.
//
// Vite inlines these at BUILD time, so a value here is baked into the bundle
// and is public by definition — never put a secret behind a `VITE_` name. The
// module validates once at import and exports a frozen object, so a component
// can never silently receive `undefined` from a typo'd variable name
// (.instructions/config-and-environments.md).
//
// One source tree, two builds:
//
// - **the static site** (`site.html`): the marketing page and its in-browser
//   demos. No API client, no accounts, nothing to buy. Deployed to
//   hickorydocs.com.
// - **the Simple workspace** (`index.html`): the editor, built separately and
//   talking only to the local server in its own process.
//
// There is no third. See `docs/specs/freeform/local-only.md`.

/** PostHog project write keys are `phc_…`. */
const PROJECT_KEY_PREFIX = "phc_";

</storycode:copy>
<a id="f-741c8df412c9-readPosthogKey"></a>
### `readPosthogKey`

<storycode:copy id="f-741c8df412c9-readPosthogKey">
function readPosthogKey(): string | null {
  const raw = (import.meta.env.VITE_POSTHOG_KEY ?? "").trim();
  if (!raw) return null;
  if (!raw.startsWith(PROJECT_KEY_PREFIX)) {
    // The mistake this catches is easy to make and expensive: PostHog's
    // *personal* API key (`phx_…`) can create and destroy projects, and a
    // build that inlined one would publish it to every visitor.
    //
    // Refuse the key, but do NOT throw. This module is imported by the app's
    // entry point, so throwing here would white-screen the marketing site over
    // a misconfigured analytics variable — trading a data problem for an
    // outage. The build-time gate that *does* fail loudly is in `just site`;
    // this is the last line of defence, and its job is to ship a working page
    // with no analytics rather than a broken one.
    console.error(
      `VITE_POSTHOG_KEY must be a PostHog project write key (${PROJECT_KEY_PREFIX}…); ` +
        `got "${raw.slice(0, 4)}…". Analytics is disabled for this build. A personal ` +
        `API key (phx_…) must never reach the browser — see docs/operators/analytics.md.`,
    );
    return null;
  }
  return raw;
}

</storycode:copy>
<a id="f-741c8df412c9-WebConfig"></a>
### `WebConfig`

<storycode:copy id="f-741c8df412c9-WebConfig">
export interface PublishedSiteDeployment {
  readonly origin: string;
  readonly environment: "production" | "staging";
  readonly release: string;
  readonly revision: string;
  readonly path: "/site";
  readonly event: "landing_viewed";
}

declare const __HICKORY_SITE_DEPLOYMENT__: PublishedSiteDeployment | null;

export interface WebConfig {
  /** Demo profile: no network at all (`npm run dev:mock`). */
  readonly mock: boolean;
  /** PostHog project write key; `null` disables browser-side capture. */
  readonly posthogKey: string | null;
  readonly posthogHost: string;
  /** The one-line installer shown as the primary call to action. */
  readonly installCommand: string;
  readonly sourceRevision: string | null;
  readonly siteDeployment: PublishedSiteDeployment | null;
}

</storycode:copy>
<a id="f-741c8df412c9-config"></a>
### `config`

<storycode:copy id="f-741c8df412c9-config">
export const config: WebConfig = Object.freeze({
  mock: import.meta.env.VITE_MOCK === "1",
  siteDeployment: typeof __HICKORY_SITE_DEPLOYMENT__ === "undefined" ? null : __HICKORY_SITE_DEPLOYMENT__,
  sourceRevision: /^[a-f0-9]{40}$/.test(import.meta.env.VITE_SOURCE_REVISION ?? "") ? import.meta.env.VITE_SOURCE_REVISION! : null,
  posthogKey: readPosthogKey(),
  posthogHost: (import.meta.env.VITE_POSTHOG_HOST ?? "https://us.i.posthog.com").replace(
    /\/+$/,
    "",
  ),
  installCommand:
    import.meta.env.VITE_INSTALL_COMMAND ??
    "curl -fsSL https://hickorydocs.com/install.sh | sh",
});
</storycode:copy>

### Assemble `apps/web/src/config.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/config.ts"><storycode:paste select="#f-741c8df412c9-PROJECT_KEY_PREFIX"/><storycode:paste select="#f-741c8df412c9-readPosthogKey"/><storycode:paste select="#f-741c8df412c9-WebConfig"/><storycode:paste select="#f-741c8df412c9-config"/></storycode:file>

</storycode:doc>
