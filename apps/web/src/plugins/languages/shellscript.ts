import { shell } from "@codemirror/legacy-modes/mode/shell";
import { StreamLanguage } from "@codemirror/language";
import type { LanguageUiPlugin } from "./types";
export const plugin: LanguageUiPlugin = { id: "shellscript", grammar: () => StreamLanguage.define(shell), aliases: ["bash", "sh", "shell", "zsh", "console"], comment: ["# ", ""] };
export const bats: LanguageUiPlugin = { id: "bats", grammar: plugin.grammar, aliases: [], comment: plugin.comment };
