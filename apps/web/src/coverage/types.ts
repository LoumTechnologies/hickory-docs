export interface CoverageFile { line_counts: boolean; branch_totals: Record<string, [number, number]>; lines: Record<string, number>; branches: { id: string; line: number; count: number | null; covered: boolean }[] | null; excluded: number[] }
export interface CoverageIdentity { collector: string; version: string; configuration: string; scope: string; source_hashes: Record<string, string> }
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
export interface CoverageDiscovery {
  version:1;tests:CoverageRun["tests"];output:string;metadata:CoverageRun["metadata"];project:string;manifest?:string|null;language:string;discovery:"runner"|"source";can_run_cases?:boolean;case_selection?:"mtp-uid"|null;
  mappings?:CoverageRun["mappings"];
  source_hashes:Record<string,string>;source_state:"current"|"historical"|"unknown";source_changed_during_discovery:boolean;source_frozen:false;workspace_id:string;fingerprint:string;
}
