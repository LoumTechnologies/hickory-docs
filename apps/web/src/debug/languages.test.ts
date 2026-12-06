import { describe, expect, it } from "vitest";
import { LANGUAGE_CAPABILITIES } from "../editor/generated/languages";
import { isDebuggable, isRunOnlyScript, supportsBreakpoints } from "./languages";

describe("plugin debug capabilities", () => {
  it("offers debugging for every native debug provider", () => {
    for (const [language, capabilities] of Object.entries(LANGUAGE_CAPABILITIES)) {
      expect(isDebuggable(language), language).toBe(capabilities.includes("Dap"));
    }
  });
  it("keeps declaration files out of launch and breakpoint controls", () => {
    expect(isDebuggable("fsharp", "Library.fs")).toBe(true);
    expect(supportsBreakpoints("fsharp", "Library.fs")).toBe(true);
    expect(isDebuggable("fsharp", "Source/Library.FSI")).toBe(false);
    expect(supportsBreakpoints("fsharp", "Source/Library.FSI")).toBe(false);
  });
  it("offers Run without debugger controls for F# scripts", () => {
    expect(isRunOnlyScript("scripts/Make.FSX")).toBe(true);
    expect(isDebuggable("fsharp", "scripts/Make.FSX")).toBe(false);
    expect(supportsBreakpoints("fsharp", "scripts/Make.FSX")).toBe(false);
  });
  it("keeps unknown languages out of standalone debugging", () => {
    for (const language of ["unknown", null, undefined]) {
      expect(isDebuggable(language)).toBe(false);
    }
  });
});
