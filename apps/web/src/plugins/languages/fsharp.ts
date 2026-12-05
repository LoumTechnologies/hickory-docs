import { fSharp } from "@codemirror/legacy-modes/mode/mllike";
import { StreamLanguage } from "@codemirror/language";
import type { LanguageUiPlugin } from "./types";
export const plugin: LanguageUiPlugin = { id: "fsharp", grammar: () => StreamLanguage.define(fSharp), aliases: ["f#"], tests: { definition: /^\s*let\s+(?:inline\s+|private\s+|internal\s+)*([A-Za-z_][A-Za-z0-9_]*)\s*\(/, group: 1, attribute: /^\s*\[<\s*(?:[\w]+\.)*(?:Fact|Theory|Test|TestMethod|TestCase)\b[^>]*>\]/ }, comment: ["// ", ""] };
