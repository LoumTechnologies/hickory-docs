// Debug availability comes from the same language plugins as the native host.
import { DECLARATION_FILE_EXTENSIONS, DEBUGGABLE_LANGUAGE_IDS, RUN_ONLY_SCRIPT_EXTENSIONS, TEST_DEBUGGABLE_LANGUAGE_IDS } from "../editor/generated/languages";

export const DEBUGGABLE_LANGUAGES = new Set(DEBUGGABLE_LANGUAGE_IDS);
const TEST_DEBUGGABLE_LANGUAGES = new Set(TEST_DEBUGGABLE_LANGUAGE_IDS);

const declarationExtensions = new Set(DECLARATION_FILE_EXTENSIONS);

const runOnlyScripts = new Set(RUN_ONLY_SCRIPT_EXTENSIONS);

function fileExtension(path?: string): string {
  const name = path?.split(/[\\/]/).pop() ?? "";
  const dot = name.lastIndexOf(".");
  return dot < 0 ? "" : name.slice(dot + 1).toLowerCase();
}

export function isRunOnlyScript(path?: string): boolean {
  return runOnlyScripts.has(fileExtension(path));
}

function canDebugSource(path?: string): boolean {
  const extension = fileExtension(path);
  return !declarationExtensions.has(extension) && !runOnlyScripts.has(extension);
}

export function isDebuggable(language: string | null | undefined, path?: string): boolean {
  return !!language && DEBUGGABLE_LANGUAGES.has(language) && canDebugSource(path);
}

export function supportsBreakpoints(language: string | null | undefined, path?: string): boolean {
  return !!language && canDebugSource(path) && (DEBUGGABLE_LANGUAGES.has(language) || TEST_DEBUGGABLE_LANGUAGES.has(language));
}
