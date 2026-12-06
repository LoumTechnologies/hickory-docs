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
