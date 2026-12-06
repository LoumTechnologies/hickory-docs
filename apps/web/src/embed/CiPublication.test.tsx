import { afterEach, expect, it, vi } from "vitest";
import { cleanup, fireEvent, render, screen } from "@testing-library/react";
import { CiPublicationView, decodeCiPublication, type CiPublication } from "./CiPublication";
vi.mock("./DocumentEmbed", () => ({ DocumentEmbed: ({ source, readOnly, onChange }: { source: string; readOnly: boolean; onChange: (change: { source: string }) => void }) => <textarea aria-label="Document" value={source} readOnly={readOnly} onChange={event => onChange({ source: event.target.value })} /> }));
vi.mock("../lib/reviews", () => ({ sha256: vi.fn(async (source: string) => source === "original" ? "a".repeat(64) : "b".repeat(64)) }));
afterEach(cleanup);
const publication: CiPublication = { format: "hickory-ci-publication", version: 1, title: "Local run", captured_at: "2026-10-26T00:00:00Z", base_revision: "a".repeat(40), tested_revision: null, scope: "Historical only", checks: [
  { id: "first", owner: "behavior/contract.md", source: "original", source_hash: "a".repeat(64), status: "failed", argv: ["python3", "test.py"], needs: [], assertion: "exit-zero", exit_code: 1, elapsed_seconds: 0.1, logs: { stderr: "actual failure" } },
  { id: "second", owner: "another/contract.md", source: "original", source_hash: "a".repeat(64), status: "passed", argv: ["python3"], needs: [], assertion: "exit-zero", exit_code: 0, elapsed_seconds: 0.1, logs: {} },
] };
it("rejects tampered source and duplicate check identities", async () => {
  await expect(decodeCiPublication(publication)).resolves.toBe(publication);
  await expect(decodeCiPublication({ ...publication, checks: [{ ...publication.checks[0], source: "changed" }] })).rejects.toThrow("hash");
  await expect(decodeCiPublication({ ...publication, checks: [publication.checks[0], publication.checks[0]] })).rejects.toThrow("Invalid");
});
it("refuses old or unmatched evidence for an exact GitHub check link", async () => {
  const revision = "c".repeat(40);
  const target = { repository: "customer/repo", pr: "12", revision, run: "81", attempt: "1" };
  const github = { repository: target.repository, pr: target.pr, run: target.run, attempt: target.attempt,
    head_revision: "d".repeat(40), base_revision: "e".repeat(40) };
  const evidence = { ...publication, github, base_revision: revision, tested_revision: revision };
  await expect(decodeCiPublication(evidence, target)).resolves.toBe(evidence);
  await expect(decodeCiPublication(publication, target)).rejects.toThrow("requested PR");
  await expect(decodeCiPublication(evidence, { ...target, revision: "f".repeat(40) })).rejects.toThrow("requested PR");
  await expect(decodeCiPublication(evidence, { ...target, attempt: "2" })).rejects.toThrow("requested PR");
});

it("keeps historical results separate from a disposable draft", () => {
  render(<CiPublicationView publication={publication} />);
  const document = screen.getByLabelText("Document") as HTMLTextAreaElement;
  expect(document.readOnly).toBe(true);
  expect(screen.getByText("actual failure")).toBeTruthy();
  fireEvent.click(screen.getByRole("button", { name: "Try editing a local draft" }));
  const draft = screen.getByLabelText("Document") as HTMLTextAreaElement;
  expect(draft.readOnly).toBe(false);
  fireEvent.change(draft, { target: { value: "my draft" } });
  expect(screen.getByRole("status").textContent).toContain("have not been tested");
  fireEvent.click(screen.getByRole("button", { name: /passed.*second/ }));
  expect((screen.getByLabelText("Document") as HTMLTextAreaElement).value).toBe("original");
  expect((screen.getByLabelText("Document") as HTMLTextAreaElement).readOnly).toBe(true);
});
