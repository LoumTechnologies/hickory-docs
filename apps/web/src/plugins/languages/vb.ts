import { vb } from "@codemirror/legacy-modes/mode/vb";
import { StreamLanguage } from "@codemirror/language";
import type { LanguageUiPlugin } from "./types";
export const plugin: LanguageUiPlugin = { id: "vb", grammar: () => StreamLanguage.define(vb), aliases: ["visual-basic", "vbnet"], tests: { definition: /^\s*(?:(?:Public|Friend|Private|Protected|Shared|Async|Overloads|Overrides)\s+)*(?:Sub|Function)\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(/i, group: 1, attribute: /^\s*<\s*(?:[\w]+\.)*(?:Fact|Theory|Test|TestMethod|TestCase)\b[^>]*>/i }, comment: ["// ", ""] };
