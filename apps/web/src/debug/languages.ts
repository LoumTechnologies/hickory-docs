// Debug availability comes from the same language plugins as the native host.
import { DECLARATION_FILE_EXTENSIONS, DEBUGGABLE_LANGUAGE_IDS, TEST_DEBUGGABLE_LANGUAGE_IDS } from "../editor/generated/languages";

export const DEBUGGABLE_LANGUAGES = new Set(DEBUGGABLE_LANGUAGE_IDS);
const TEST_DEBUGGABLE_LANGUAGES = new Set(TEST_DEBUGGABLE_LANGUAGE_IDS);

const declarationExtensions = new Set(DECLARATION_FILE_EXTENSIONS);

function canExecuteSource(path?: string): boolean {
  const name = path?.split(/[\\/]/).pop() ?? "";
  const dot = name.lastIndexOf(".");
  return dot < 0 || !declarationExtensions.has(name.slice(dot + 1).toLowerCase());
}

export function isDebuggable(language: string | null | undefined, path?: string): boolean {
  return !!language && DEBUGGABLE_LANGUAGES.has(language) && canExecuteSource(path);
}

export function supportsBreakpoints(language: string | null | undefined, path?: string): boolean {
  return !!language && canExecuteSource(path) && (DEBUGGABLE_LANGUAGES.has(language) || TEST_DEBUGGABLE_LANGUAGES.has(language));
}
