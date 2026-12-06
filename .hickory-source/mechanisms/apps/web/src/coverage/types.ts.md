<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/coverage/types.ts

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-f19aeadf1793"></a>
## `apps/web/src/coverage/types.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

<a id="f-f19aeadf1793-CoverageFile"></a>
### `CoverageFile`

<storycode:copy id="f-f19aeadf1793-CoverageFile">
export interface CoverageFile { line_counts: boolean; branch_totals: Record<string, [number, number]>; lines: Record<string, number>; branches: { id: string; line: number; count: number | null; covered: boolean }[] | null; excluded: number[] }
</storycode:copy>
<a id="f-f19aeadf1793-CoverageIdentity"></a>
### `CoverageIdentity`

<storycode:copy id="f-f19aeadf1793-CoverageIdentity">
export interface CoverageIdentity { collector: string; version: string; configuration: string; scope: string; source_hashes: Record<string, string> }
</storycode:copy>
<a id="f-f19aeadf1793-CoverageRun"></a>
### `CoverageRun`

<storycode:copy id="f-f19aeadf1793-CoverageRun">
export interface CoverageRun {
  id: string; mode: string; status: string; started_ms: number; project: string; manifest?: string; language: string;
  labels: string[]; group: string | null; source_state: "current" | "historical" | "unknown";
  identity: CoverageIdentity; argv: string[]; output: string; error: string | null; exit_code: number | null;
  tests: { id: string; runner_name?: string | null; failure_location?: {path: string; line: number}; duration_ms?: number; status: string; output: string; path: string | null; line: number | null; labels: string[] }[];
  evidence: { identity: CoverageIdentity; report: { format: string; files: Record<string, CoverageFile>; raw: string }; attribution: string; labels: string[]; tests: string[] } | null;
  metadata: { groups: Record<string, { selectors: string[]; labels: string[] }>; manual: Record<string, unknown>; tests: Record<string, string[]> };
  source_changed_during_run: boolean; manual_verdict: string | null; notes: string; checkpoints: string[];
  parent: string | null;
  replay?: {run_id: string; case_ids: string[]};
  mappings: Record<string, Record<string, { path: string; line: number }>>;
}
</storycode:copy>
<a id="f-f19aeadf1793-CoverageComparison"></a>
### `CoverageComparison`

<storycode:copy id="f-f19aeadf1793-CoverageComparison">
export type CoverageComparisonGroup = "shared" | "left_only" | "right_only" | "missed";
export interface CoverageComparisonLocation { path: string; line: number; branch: string | null }
export interface CoverageComparison {
  shared: string[];
  left_only: string[];
  right_only: string[];
  missed: string[];
  denominator: number;
  locations?: Partial<Record<CoverageComparisonGroup, CoverageComparisonLocation[]>>;
}
export interface CoverageTestComparison {
  kind: "tests"; unchanged: number; same_source: boolean; outside_selection?: number;
  timings?: { measured: number; changes: {id: string; name: string; selected_ms: number; other_ms: number}[] };
  changes: {id: string; name: string; selected: string | null; other: string | null; other_has_source?: boolean; other_has_failure_location?: boolean}[];
}
</storycode:copy>

### Assemble `apps/web/src/coverage/types.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

## Keep runner listings separate from completed test evidence

A versioned listing retains the saved hashes captured before runner discovery, and reports whether those files changed while it ran. Positive provider locations still require an exact current-buffer check before precise navigation. Older unversioned listings may remain readable but cannot claim this source binding.

<storycode:copy id="runner-discovery-protocol">
export interface CoverageDiscovery {
  version:1;tests:CoverageRun["tests"];output:string;metadata:CoverageRun["metadata"];project:string;manifest?:string|null;language:string;discovery:"runner"|"source";can_run_cases?:boolean;case_selection?:"mtp-uid"|null;
  mappings?:CoverageRun["mappings"];
  source_hashes:Record<string,string>;source_state:"current"|"historical"|"unknown";source_changed_during_discovery:boolean;source_frozen:false;workspace_id:string;fingerprint:string;
}
</storycode:copy>

<storycode:file path="apps/web/src/coverage/types.ts"><storycode:paste select="#f-f19aeadf1793-CoverageFile"/><storycode:paste select="#f-f19aeadf1793-CoverageIdentity"/><storycode:paste select="#f-f19aeadf1793-CoverageRun"/><storycode:paste select="#f-f19aeadf1793-CoverageComparison"/><storycode:paste select="#runner-discovery-protocol"/></storycode:file>

</storycode:doc>
