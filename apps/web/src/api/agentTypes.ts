/** Four-way token usage, split the way providers bill it. */
export interface AgentUsage {
  input_tokens: number;
  cache_creation_input_tokens: number;
  cache_read_input_tokens: number;
  output_tokens: number;
}

export interface AgentCommand {
  id: string;
  argv: string[];
  cwd: string;
  state: string;
  approval?: string;
  exit_status?: number | null;
  signal?: number;
  reason?: string;
  stdout?: string;
  stderr?: string;
  stdout_truncated?: boolean;
  stderr_truncated?: boolean;
}

export interface AgentMedia {
  name: string;
  media_type: string;
  index: number;
}

export interface AgentTurn {
  attachments?: AgentMedia[];
  commands?: AgentCommand[];
  backend?: string;
  id: string;
  parent_id: string | null;
  parent_is_user?: boolean;
  prompt: string;
  /** Generated display title on the first turn of a conversation file. */
  title?: string;
  answer: string | null;
  status: "running" | "ok" | "error" | string;
  error: string | null;
  created_at: string;
  /** Newest recorded message time, with the session start as a legacy fallback. */
  last_message_at_ms?: number;
  /** Provider selector this turn ran on ("anthropic", "openai", …). */
  provider: string;
  /** Model id this turn ran on — recorded per turn, so a mid-conversation
   * model change stays visible. */
  model: string;
  /** The turn's final token usage; null while running or after a failure. */
  usage: AgentUsage | null;
  /** The session file this turn is recorded in, relative to the folder. */
  session?: string;
}

export function agentTurnLabel(turn: AgentTurn) {
  if (turn.title) return turn.title;
  const line = turn.prompt.trim().split(/[\r\n]/, 1)[0].trim();
  const characters = Array.from(line.slice(0, 122));
  return characters.length > 60 ? characters.slice(0, 59).join("").trimEnd() + "…" : line || "Conversation";
}

/** Session-wide spend across a document's turns, each turn priced on the
 * model it ran on. `usd` is null when any turn's model has no known price. */
export interface AgentTotals {
  subscription?: boolean;
  cache_write_available?: boolean;
  mixed?: boolean;
  usd: number | null;
  input: number;
  output: number;
  cache_read: number;
  cache_write: number;
}

export interface AgentTurnsResponse {
  turns: AgentTurn[];
  message_forks?: boolean;
  /** The provider the next turn would run on, defaults resolved. */
  provider: string;
  /** The model the next turn would run on, defaults resolved. */
  model: string;
  totals: AgentTotals;
  backend?: string;
}


/** A snapshot of what the user has open, taken when Send is pressed. */
export interface AgentEditorContext {
  attachments?: { name: string; media_type: string; data: string }[];
  ui_window?: string;
  live?: boolean;
  projection?: import("../lib/contextProjection").ReadingProjection;
  buffers: { save_guard?: string | null; observations?: ({ kind: "editor_revision"; version: 1; source_revision: string } | ReturnType<typeof import("../debug/observations").observationContext>[number] | ReturnType<typeof import("../debug/providerObservations").providerObservationContext>[number])[]; provenance_uri?: string; id?: string; kind?: string; document?: string; name: string; path: string | null; content: string; focused: boolean }[];
}
