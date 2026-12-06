import { test, expect } from "@playwright/test";
import { readFile } from "node:fs/promises";
import { pathToFileURL } from "node:url";
import type { CiPublication } from "../src/embed/CiPublication";

test("a static CI publication renders the real document and keeps edits local", async ({ page }) => {
  test.skip(!process.env.HICKORY_CI_PREVIEW, "Requires the exported local CI site");
  const apiRequests: string[] = [];
  page.on("request", request => { if (new URL(request.url()).pathname.startsWith("/api/")) apiRequests.push(request.url()); });
  await page.goto("/ci.html");
  await expect(page.getByRole("heading", { name: "Literate CI, run locally" })).toBeVisible();
  await expect(page.locator(".cm-editor")).toBeVisible();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "false");
  await page.getByText("Captured command logs", { exact: true }).click();
  await expect(page.getByText(/Ran 6 tests/)).toBeVisible();
  await page.getByRole("button", { name: "Try editing a local draft" }).click();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "true");
  await page.locator(".cm-content").press("Control+Home");
  await page.locator(".cm-content").pressSequentially("Local draft ");
  await expect(page.getByRole("status")).toContainText("have not been tested");
  const download = page.waitForEvent("download");
  await page.getByRole("button", { name: "Download draft" }).click();
  await expect((await download).suggestedFilename()).toBe("contract.md");
  await page.getByRole("button", { name: "Return to captured source" }).click();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "false");
  await page.getByRole("button", { name: /publication-input-safety/ }).click();
  await expect(page.getByRole("region", { name: "Check result" }).getByRole("heading", { level: 2 })).toHaveText("publication-input-safety");
  await expect(page.locator(".cm-editor")).toBeVisible();
  expect(apiRequests).toEqual([]);
  await page.setViewportSize({ width: 390, height: 844 });
  await expect(page.getByRole("heading", { name: "Literate CI, run locally" })).toBeVisible();
  expect(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth)).toBe(true);
});

test("PR evidence keeps the captured failure and refuses it at the repaired revision", async ({ page }) => {
  const failedPath = process.env.HICKORY_CI_PR_FAILED;
  const passedPath = process.env.HICKORY_CI_PR_PASSED;
  test.skip(!failedPath || !passedPath, "Requires the two selected PR evidence files");

  const failed = JSON.parse(await readFile(failedPath!, "utf8")) as CiPublication;
  const passed = JSON.parse(await readFile(passedPath!, "utf8")) as CiPublication;
  const reviewLink = (publication: CiPublication) => {
    const run = publication.github!;
    const query = new URLSearchParams({
      repository: run.repository, pr: run.pr, run: run.run, attempt: run.attempt,
      revision: publication.tested_revision!,
    });
    return "/ci.html?" + query;
  };
  expect(failed.github?.pr).toBe(passed.github?.pr);
  expect(failed.tested_revision).not.toBe(passed.tested_revision);
  expect(failed.checks[0].status).toBe("failed");
  expect(passed.checks[0].status).toBe("passed");

  await page.goto(reviewLink(failed));
  await page.getByLabel("Selected evidence JSON").setInputFiles(failedPath!);
  await expect(page.getByText("Tested commit " + failed.tested_revision, { exact: true })).toBeVisible();
  await expect(page.getByRole("link", { name: "Pull request #" + failed.github!.pr })).toBeVisible();
  await expect(page.locator(".cm-content")).toBeVisible();
  const screenshot = page.getByRole("img", { name: "Captured verifier failure" });
  await expect(screenshot).toBeVisible();
  await expect.poll(() => screenshot.evaluate(element => (element as HTMLImageElement).naturalWidth)).toBeGreaterThan(0);
  await page.getByText("Bound inputs", { exact: true }).click();
  await expect(page.getByText("ci/pr-export-rows.txt", { exact: false }).last()).toBeVisible();
  await page.getByText("Captured command logs", { exact: true }).click();
  await expect(page.getByText("Expected 3 exported rows. Observed 2.", { exact: true })).toBeVisible();

  await page.goto(reviewLink(passed));
  await page.getByLabel("Selected evidence JSON").setInputFiles(failedPath!);
  await expect(page.getByRole("alert")).toContainText("does not match the requested PR, revision and run attempt");
  await expect(page.getByRole("heading", { name: "Literate PR evidence" })).toHaveCount(0);
  await page.getByLabel("Selected evidence JSON").setInputFiles(passedPath!);
  await expect(page.getByText("Tested commit " + passed.tested_revision, { exact: true })).toBeVisible();
  await expect(screenshot).toHaveCount(0);
  await page.getByText("Captured command logs", { exact: true }).click();
  await expect(page.getByText("Expected 3 exported rows. Observed 3.", { exact: true })).toBeVisible();
});

test("packaged PR evidence opens the captured document and screenshot offline", async ({ page, context }) => {
  const html = process.env.HICKORY_CI_OFFLINE_HTML;
  test.skip(!html, "Requires the packaged failed GitHub publication");
  const httpRequests: string[] = [];
  page.on("request", request => {
    if (/^https?:/.test(request.url())) httpRequests.push(request.url());
  });
  await context.setOffline(true);
  await page.goto(pathToFileURL(html!).href);
  await expect(page.getByRole("heading", { name: "Literate PR evidence" })).toBeVisible();
  await expect(page.getByText(/^Tested commit [a-f0-9]{40}$/)).toBeVisible();
  await expect(page.locator(".cm-content")).toHaveAttribute("contenteditable", "false");
  const screenshot = page.getByRole("img", { name: "Captured verifier failure" });
  await expect(screenshot).toBeVisible();
  await expect.poll(() => screenshot.evaluate(element => (element as HTMLImageElement).naturalWidth)).toBeGreaterThan(0);
  expect(httpRequests).toEqual([]);
});
