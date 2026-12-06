// Debug availability comes from the same language plugins as the native host.
import { DEBUGGABLE_LANGUAGE_IDS, TEST_DEBUGGABLE_LANGUAGE_IDS } from "../editor/generated/languages";

export const DEBUGGABLE_LANGUAGES = new Set(DEBUGGABLE_LANGUAGE_IDS);
const TEST_DEBUGGABLE_LANGUAGES = new Set(TEST_DEBUGGABLE_LANGUAGE_IDS);

export function isDebuggable(language: string | null | undefined): boolean {
  return !!language && DEBUGGABLE_LANGUAGES.has(language);
}

export function supportsBreakpoints(language: string | null | undefined): boolean {
  return !!language && (DEBUGGABLE_LANGUAGES.has(language) || TEST_DEBUGGABLE_LANGUAGES.has(language));
}
