<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Select the first literate CI checks

For: maintainers deciding what the experimental CI invocation must check.

The [runner contract](guarantees/verification/literate-ci/contract.md) explains
host execution and evidence limits. The publication behavior owns its own check;
the project selects it alongside the runner's safety checks. These are independent
and need no artificial dependency. Definition order is not an implied prerequisite.
To add a check, construct a definition beside its owning explanation, list its
file here, and select its ID (or depend on it). `needs` names check IDs.

The original policy is opt-in locally and via the GitHub Actions **Literate CI
pilot** workflow's Run workflow button. Pull requests touching the export fixture
run a separate selection of the same runner. These checks leave merge policy
with the repository owner. After regeneration, plan with `python3 scripts/literate-ci.py`
and run with `--execute`. Review the printed receipt directory; commands inherit
the environment and run as trusted host code. Never use this runner on untrusted
code with secrets or privileges you would not give that code directly.

## Select checks without duplicating their commands

<book:copy id="ci-project-policy">
{
  "version": 1,
  "definitions": [
    "ci/checks/runner.json",
    "ci/checks/publication.json"
  ],
  "required": [
    "ci-runner-safety",
    "publication-input-safety"
  ]
}
</book:copy>
<book:file path="ci/policy.json"><book:paste select="#ci-project-policy"/></book:file>

## Share a local result as static files

Run and export with `python3 scripts/literate-ci.py --execute --site-output target/ci-site`.
To export an existing run instead, use its printed run directory with
`python3 scripts/export-ci-site.py --run target/literate-ci/RUN-ID --output target/ci-site`.
The [export contract](guarantees/verification/literate-ci/site.md) explains the
explicit public selection, captured-source identity and draft-only editing.
The output directory includes its own editor assets and can be hosted at any
HTTP path. The homepage links a preserved preview; publishing another run is
still a manual content decision, not an automatic CI upload.

## Let GitHub launch the same local runner

The host provisions Python and preserves the logs even after failure. It grants
read-only repository access and selects no secrets. Local and hosted execution
use the same policy and command; no broad regression suite runs in this pilot.

<book:copy id="ci-host-workflow">
name: Literate CI pilot
on:
  workflow_dispatch:
  pull_request:
    paths:
      - .github/workflows/literate-ci.yml
      - ci/pr-export-rows.txt
      - ci/protected-export.py
      - ci/checks/pr-preview.json
      - ci/pr-policy.json
      - ci/pr-preview.json
      - scripts/ci-pr-preview.py
      - scripts/literate-ci.py
      - scripts/export-ci-site.py
permissions:
  contents: read
jobs:
  selected-checks:
    if: github.event_name == 'workflow_dispatch'
    runs-on: ubuntu-latest
    timeout-minutes: 5
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-python@v5
        with:
          python-version: '3.12'
      - name: Execute the project policy
        run: python3 scripts/literate-ci.py --execute
      - uses: actions/upload-artifact@v4
        if: always()
        with:
          name: literate-ci-${{ github.sha }}-${{ github.run_attempt }}
          path: target/literate-ci/
          if-no-files-found: error
  pr-preview:
    name: Literate PR evidence
    if: github.event_name == 'pull_request'
    runs-on: ubuntu-latest
    timeout-minutes: 5
    steps:
      - uses: actions/checkout@v4
        with:
          persist-credentials: false
      - uses: actions/setup-python@v5
        with:
          python-version: '3.12'
      - name: Execute the named PR verifier
        id: verifier
        run: |
          python3 scripts/literate-ci.py --execute --policy ci/pr-policy.json --receipt-output "$RUNNER_TEMP/hickory-pr-run"
      - name: Select the revision-bound preview
        if: always()
        run: |
          python3 scripts/export-ci-site.py --run "$RUNNER_TEMP/hickory-pr-run" \
            --selection ci/pr-preview.json --bundle-output "$RUNNER_TEMP/hickory-pr-evidence.json" \
            --github-pr "$GITHUB_REPOSITORY" "$GITHUB_RUN_ID" "$GITHUB_RUN_ATTEMPT" "$GITHUB_SHA" "$GITHUB_EVENT_PATH"
      - uses: actions/upload-artifact@v4
        id: artifact
        if: always()
        with:
          name: literate-pr-${{ github.sha }}-${{ github.run_attempt }}
          path: ${{ runner.temp }}/hickory-pr-evidence.json
          if-no-files-found: error
      - name: Link the check to its evidence
        if: always() && steps.artifact.outcome == 'success'
        env:
          ARTIFACT_URL: ${{ steps.artifact.outputs.artifact-url }}
          PR_NUMBER: ${{ github.event.pull_request.number }}
        run: |
          {
            printf '## Literate PR evidence\n\n'
            printf 'Tested merge candidate: `%s`\n\n' "$GITHUB_SHA"
            printf '1. [Download selected evidence](%s) and extract the JSON.\n' "$ARTIFACT_URL"
            printf '2. [Open the Hickory reader](https://hickorydocs.com/ci.html?repository=%s&pr=%s&revision=%s&run=%s&attempt=%s) and select the JSON.\n' "$GITHUB_REPOSITORY" "$PR_NUMBER" "$GITHUB_SHA" "$GITHUB_RUN_ID" "$GITHUB_RUN_ATTEMPT"
            printf '\nThe [portable reader workflow](%s/%s/actions/workflows/literate-evidence-reader.yml) also packages the selected evidence for this candidate.\n' "$GITHUB_SERVER_URL" "$GITHUB_REPOSITORY"
          } >> "$GITHUB_STEP_SUMMARY"
</book:copy>
<book:file path=".github/workflows/literate-ci.yml"><book:paste select="#ci-host-workflow"/></book:file>
## Record the PR export preview on the repository runner

The preview fixture expects the export to contain all three selected rows.
The verifier reads the saved fixture, compares the row count, and captures the
expected and observed counts in Chrome on failure. This check is deliberately
small so a reviewer can follow the GitHub handoff. Its verdict is the command
outcome. Independent promotion evidence lives in the protected-check policy.

<book:copy id="ci-pr-preview-check">
{
  "version": 1,
  "checks": [
    {
      "id": "pr-export-preview",
      "owner": ".hickory-source/ci.md",
      "cwd": ".",
      "argv": ["{python}", "scripts/ci-pr-preview.py", "ci/pr-export-rows.txt", "{artifacts}"],
      "inputs": ["scripts/ci-pr-preview.py", "ci/pr-export-rows.txt"],
      "failure_screenshot": "failure.png",
      "needs": [],
      "assertion": "exit-zero",
      "timeout_seconds": 30
    }
  ]
}
</book:copy>

Use a separate policy and selection so the PR check can finish and publish
its one synthetic fixture without opening any other check or log.

<book:copy id="ci-pr-preview-policy">
{
  "version": 1,
  "definitions": ["ci/checks/pr-preview.json"],
  "required": ["pr-export-preview"]
}
</book:copy>

<book:copy id="ci-pr-preview-selection">
{
  "version": 1,
  "checks": ["pr-export-preview"],
  "include_logs": true,
  "include_screenshot": true
}
</book:copy>

The candidate supplies the fixture rows. The named check counts nonempty
records and renders numbers from its own comparison. It gives Chrome a
temporary profile, creates no remote requests, and saves the PNG under the
check's run directory.

<book:copy id="ci-pr-preview-verifier">
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile


def capture(directory, expected, observed):
    chrome = shutil.which("google-chrome") or shutil.which("chromium")
    if not chrome:
        app = Path("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
        if app.is_file():
            chrome = str(app)
    if not chrome:
        raise ValueError("Chrome is unavailable for the failure capture")
    with tempfile.TemporaryDirectory(prefix="hickory-pr-preview-") as temporary:
        scratch = Path(temporary)
        page = scratch / "result.html"
        page.write_text(
            '<!doctype html><meta charset="utf-8"><title>Export preview</title>'
            '<style>body{font:20px system-ui,sans-serif;margin:54px;color:#242b35;background:#fafafa}'
            'h1{font-size:32px}p{margin:16px 0}</style>'
            '<h1>Export preview failed</h1>'
            f'<p>Expected rows: {expected}</p><p>Observed rows: {observed}</p>',
            encoding="utf-8",
        )
        subprocess.run(
            [chrome, "--headless", "--disable-gpu", "--disable-background-networking",
             "--no-first-run", f"--user-data-dir={scratch / 'profile'}",
             "--window-size=720,330", f"--screenshot={directory / 'failure.png'}", page.as_uri()],
            check=True, capture_output=True, timeout=20,
        )


def main():
    parser = argparse.ArgumentParser(description="Check the PR export fixture")
    parser.add_argument("rows", type=Path)
    parser.add_argument("artifacts", type=Path)
    args = parser.parse_args()
    observed = sum(bool(row.strip()) for row in args.rows.read_text(encoding="utf-8").splitlines())
    expected = 3
    print(f"Expected {expected} exported rows. Observed {observed}.", flush=True)
    if observed == expected:
        return 0
    capture(args.artifacts, expected, observed)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
</book:copy>

<book:copy id="ci-pr-preview-rows">
order-101
order-102
order-103
</book:copy>

<book:file path="ci/checks/pr-preview.json"><book:paste select="#ci-pr-preview-check"/></book:file>
<book:file path="ci/pr-policy.json"><book:paste select="#ci-pr-preview-policy"/></book:file>
<book:file path="ci/pr-preview.json"><book:paste select="#ci-pr-preview-selection"/></book:file>
<book:file path="scripts/ci-pr-preview.py"><book:paste select="#ci-pr-preview-verifier"/></book:file>
<book:file path="ci/pr-export-rows.txt"><book:paste select="#ci-pr-preview-rows"/></book:file>

</book:doc>
