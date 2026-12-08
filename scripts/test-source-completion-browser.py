"""Exercise the completion popup through the actual engine and child providers."""
from contextlib import contextmanager
import importlib.util
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.parse
import xml.etree.ElementTree as ET
ROOT=Path(__file__).resolve().parents[1]

INSTALLED_COMPLETION_LANGUAGES = ("python", "swift", "typescriptreact", "csharp", "cpp")

TYPESCRIPT_PATH = "main.ts"
TYPESCRIPT_FRAGMENT = "export const result = hickUniqueAn\n"
TYPESCRIPT_GROUP_FRAGMENT = TYPESCRIPT_FRAGMENT + "export const second = hickUniqueAn\n"
TYPESCRIPT_MODULE = "export function hickUniqueAnswer() { return 42; }\n"
TYPESCRIPT_COMPLETION = (
    'import { hickUniqueAnswer } from "./answers";\n\n'
    "export const result = hickUniqueAnswer\n"
)

def member_fixtures(root, mode, *, only=None):
    if mode == "--tsx":
        provider = Path(os.environ["HICKORY_SIMPLE_TEST_TYPESCRIPT_PROVIDER"]).resolve(strict=True)
        (root / "tsconfig.json").write_text(json.dumps({"compilerOptions": {"jsx": "preserve"}}))
        sources = {"view.tsx": "function PriceBadge() { return null; }\nexport const rendered = <PriceBadge />;\n"}
        servers = {"typescriptreact": {"command": ["node", str(provider), "--stdio"]}}
    elif mode == "--css":
        provider = Path(os.environ["HICKORY_SIMPLE_TEST_CSS_PROVIDER"]).resolve(strict=True)
        sources = {"badge.css": ".badge { color:azure; }\n"}
        servers = {"css": {"command": ["node", str(provider), "--stdio"]}}
    elif mode == "--csharp":
        provider = Path(os.environ["HICKORY_SIMPLE_TEST_CSHARP_PROVIDER"]).resolve(strict=True)
        (root / "Reader.csproj").write_text('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><TargetFramework>net10.0</TargetFramework><OutputType>Exe</OutputType></PropertyGroup>
</Project>
''')
        sources = {"Program.cs": '''class Book {
    public int priceCents = 799;
    public int checkout(int amount, int currency) => currency;

    static int Main() {
        var book = new Book();
        book.checkout(11, 22);
        return book.priceCents;
    }
}
'''}
        servers = {"csharp": {"command": [str(provider)]}}
    else:
        (root / "Package.swift").write_text('''// swift-tools-version: 6.0
import PackageDescription
let package = Package(name: "Reader", targets: [.executableTarget(name: "Reader")])
''')
        (root / "compile_flags.txt").write_text("-std=c++20\n")
        sources = {"Sources/Reader/main.swift": '''struct Book {
    /// The unit price, measured in cents.
    var priceCents: Int = 799
    func checkout(amount: Int, currency: String) -> String { currency }
}
let book = Book()
let _ = book.priceCents
''', "reader.cpp": '''struct Book {
  /// The unit price, measured in cents.
  int priceCents = 799;
  int checkout(int amount, int currency) { return currency; }
};
int main() {
  Book book;
  return book.priceCents;
}
''', "scope.cpp": '''namespace Prices { constexpr int priceCents = 799; }
int main() { return Prices::priceCents; }
'''}
        if only:
            suffix = {"swift": ".swift", "cpp": ".cpp"}[only]
            sources = {path: source for path, source in sources.items() if path.endswith(suffix)}
        servers = {language: {"command": [subprocess.check_output(["xcrun", "--find", binary], text=True).strip()]}
                   for language, binary in [("swift", "sourcekit-lsp"), ("cpp", "clangd")]
                   if only is None or language == only}
    for path, source in sources.items():
        (root / path).parent.mkdir(parents=True, exist_ok=True)
        (root / path).write_bytes(source.encode())
    if "swift" in servers:
        subprocess.run(["swift", "build", "--package-path", str(root), "--scratch-path", str(root.parent / "swift-build")],
                       check=True, timeout=120)
    return sources, servers


PROVIDER_TRACE = r'''
import json, signal, subprocess, sys, time
from pathlib import Path
from threading import Lock, Thread

event_file = Path(sys.argv[1])
methods = set(sys.argv[2].split(","))
with event_file.with_suffix('.stderr.log').open('wb') as stderr:
    provider = subprocess.Popen(sys.argv[3:], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=stderr)
requests = set()
guard = Lock()

def terminate(*_):
    raise SystemExit

signal.signal(signal.SIGTERM, terminate)

def forward(source, target, outgoing):
    try:
        while True:
            headers = []
            length = None
            while line := source.readline():
                headers.append(line)
                if not line.strip():
                    break
                key, value = line.split(b':', 1)
                if key.strip().lower() == b'content-length':
                    length = int(value.strip())
            if length is None:
                return
            body = source.read(length)
            if len(body) != length:
                return
            message = json.loads(body)
            with guard:
                identifier = message.get('id')
                if outgoing and message.get('method') in methods:
                    requests.add(identifier)
                    event = 'request'
                elif not outgoing and identifier in requests and 'method' not in message:
                    requests.remove(identifier)
                    event = 'response'
                else:
                    event = None
                if event:
                    with event_file.open('a') as receipt:
                        receipt.write(json.dumps({'event': event, 'time': time.time(), 'message': message})+'\n')
            target.write(b''.join(headers)+body)
            target.flush()
    except BrokenPipeError:
        return

reader = Thread(target=forward, args=(provider.stdout, sys.stdout.buffer, False), daemon=True)
reader.start()
try:
    forward(sys.stdin.buffer, provider.stdin, True)
finally:
    provider.stdin.close()
    if provider.poll() is None:
        provider.terminate()
    try:
        provider.wait(timeout=4)
    except subprocess.TimeoutExpired:
        provider.kill()
        provider.wait()
'''

ROUTED_CASES = {
    "bats": ("smoke.bats", '@test "message" {\n  run echo ready\n}\n', "echo", ""),
    "c": ("reader.c", "struct Book { int priceCents; };\nint read_price(struct Book *book) { return book->priceCents; }\n", "priceCents", "->"),
    "cpp": ("prices.cpp", "namespace Prices { int cents = 42; }\nint price() { return Prices::cents; }\n", "cents", "::"),
    "csharp": ("Reader.cs", "Console.WriteLine(book.PriceCents);\n", "PriceCents", "."),
    "css": ("badge.css", ".badge { color:azure; }\n", "azure", ":"),
    "dart": ("reader.dart", "int readPrice(Book book) => book.priceCents;\n", "priceCents", "."),
    "dockerfile": ("Dockerfile", "FROM alpine:3\nWORKDIR /app\n", "WORKDIR", ""),
    "elixir": ("reader.ex", "defmodule Reader do\n  def first(items), do: Enum.at(items, 0)\nend\n", "at", "."),
    "fsharp": ("Reader.fs", "module Reader\nlet prices = List.map ((*) 2) [1; 2]\n", "map", "."),
    "go": ("reader.go", 'package reader\nimport "fmt"\nfunc show() { fmt.Println("ready") }\n', "Println", "."),
    "groovy": ("reader.groovy", 'def name = "Hickory"\nprintln name.toUpperCase()\n', "toUpperCase", "."),
    "haskell": ("Reader.hs", 'module Reader where\nname = take 4 "Hickory"\n', "take", ""),
    "html": ("reader.html", "<main><article>Ready</article></main>\n", "article", "<"),
    "java": ("Reader.java", 'class Reader { void run() { System.out.println("ready"); } }\n', "println", "."),
    "javascript": ("reader.js", "const names = words.map(word => word.trim());\n", "trim", "."),
    "javascriptreact": ("reader.jsx", "const view = <PriceBadge />;\n", "PriceBadge", "<"),
    "json": ("settings.json", '{"ready":true}\n', "true", ":"),
    "kotlin": ("Reader.kt", "fun readPrice(book: Book) = book.priceCents\n", "priceCents", "."),
    "less": ("reader.less", "@accent: #036;\n.badge { color: @accent; }\n", "accent", "@"),
    "lua": ("reader.lua", "local count = math.floor(4.2)\n", "floor", "."),
    "markdown": ("README.md", "# Reader\n\nSee the [guide](guide.md).\n", "guide.md", ""),
    "nix": ("reader.nix", "{ inherit (builtins) attrNames; }\n", "attrNames", ""),
    "php": ("reader.php", "<?php\nfunction readPrice($book) { return $book->priceCents; }\n", "priceCents", "->"),
    "python": ("reader.py", "book = Book()\nprice = book.priceCents\n", "priceCents", "."),
    "r": ("reader.r", "answer <- stats::median(c(3, 4, 9))\n", "median", "::"),
    "ruby": ("reader.rb", "message = words.join(', ')\n", "join", "."),
    "rust": ("reader.rs", "fn price() -> u32 { Prices::DEFAULT_CENTS }\n", "DEFAULT_CENTS", "::"),
    "scala": ("Reader.scala", "val names = items.map(_.name)\n", "name", "."),
    "scss": ("reader.scss", "$accent: #036;\n.badge { color: $accent; }\n", "accent", "$"),
    "shellscript": ("reader.sh", 'printf "%s\\n" "$HOME"\n', "HOME", "$"),
    "sql": ("reader.sql", "SELECT price_cents FROM books WHERE id = 42;\n", "WHERE", ""),
    "swift": ("Reader.swift", "let price: Int = book.priceCents\n", "priceCents", "."),
    "terraform": ("main.tf", 'variable "price" { default = 42 }\noutput "price" { value = var.price }\n', "price", "."),
    "toml": ("reader.toml", '[package]\nname = "reader"\nversion = "0.1.0"\n', "version", ""),
    "typescript": ("reader.ts", "const price: number = book.priceCents;\n", "priceCents", "."),
    "typescriptreact": ("reader.tsx", "export const view = <PriceBadge />;\n", "PriceBadge", "<"),
    "vb": ("Reader.vb", "Module Reader\n  Sub Main()\n    Console.WriteLine(42)\n  End Sub\nEnd Module\n", "WriteLine", "."),
    "xml": ("reader.xml", "<book><price>42</price></book>\n", "price", "<"),
    "yaml": ("reader.yaml", "book:\n  price_cents: 42\n  available: true\n", "available", ""),
    "zig": ("reader.zig", 'const std = @import("std");\nconst maximum = std.math.maxInt(u32);\n', "maxInt", "."),
}


def routed_fixtures(root, folder, *, languages=None):
    generated = (ROOT / "apps/web/src/editor/generated/languages.ts").read_text()
    names = generated.split("export const ROUTED_LANGUAGE_IDS:", 1)[1].split("];", 1)[0]
    routed = set(re.findall(r'"([a-z]+)"', names))
    assert set(ROUTED_CASES) == routed, (routed - ROUTED_CASES.keys(), ROUTED_CASES.keys() - routed)
    selected = os.environ.get("HICKORY_SIMPLE_TEST_ROUTED_IDS")
    requested = set(languages) if languages is not None else set(selected.split(",")) if selected else routed
    assert requested <= routed, requested - routed
    cases = {}
    for language in sorted(requested):
        path, source, label, trigger = ROUTED_CASES[language]
        before, match, _ = source.rpartition(label)
        # Closing names and repeated declarations can share the same spelling.
        if trigger and not before.endswith(trigger):
            index = source.index(trigger + label) + len(trigger)
            before, match = source[:index], label
        assert match == label and before.endswith(trigger), (language, before)
        cases[language] = {
            "path": path, "source": source, "label": label, "trigger": trigger,
            "prefix": label[:min(2, len(label) - 1)], "anchor": len(before.encode("utf-16-le")) // 2,
            "line": before.count("\n"), "character": len(before.rsplit("\n", 1)[-1].encode("utf-16-le")) // 2,
        }
        (root / path).write_bytes(source.encode())
    profiles = folder / "routes.json"
    profiles.write_text(json.dumps(cases))
    events = folder / "routes.jsonl"
    provider = ROOT / "scripts/controlled-action-provider.py"
    servers = {language: {"command": [sys.executable, str(provider), language, str(events),
                                       str(folder / "routed-release"), str(profiles)]} for language in cases}
    return cases, servers, events


def completion_selection_fixtures(root, folder):
    cases, servers, events = routed_fixtures(root, folder, languages=("python",))
    cases["python"].update({
        "alternateLabels": ["pricePerItem", "priceBeforeTax", "priceAfterTax", "priceDisplay"],
        "deferredDocumentation": {"priceBeforeTax": "Price before tax is applied.", "priceCents": "Unit price in cents."},
        "heldDocumentation": "priceBeforeTax",
    })
    (folder / "routes.json").write_text(json.dumps(cases))
    return cases, servers, events


def authored_completion_fixtures(root, folder, layout, *, ascii_only=False, call=False):
    cases, servers, events = completion_selection_fixtures(root, folder)
    case = cases["python"]
    if call:
        case["callParameters"] = {"first": "amount", "second": "currency", "typed": "11, "}
        (folder / "routes.json").write_text(json.dumps(cases))
    output = case["path"]
    body = case["source"]
    # Only the Markdown owns these bytes. The engine opens an in-memory child.
    (root / output).unlink()
    title = "Notebook" if ascii_only else "Café 🐝"
    heading = f'<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# {title}\n\nRead about priceCents.\n\n'
    if layout == "nested":
        source = (heading + '<h:file path="outer.txt">\nOuter text.\n'
                  + f'<h:file path="{output}">\n' + body + '</h:file>\n'
                  + 'More outer text.\n</h:file>\n</h:doc>\n')
    else:
        fragment = '<h:copy id="members">' + body + '</h:copy>\n'
        product = f'<h:file path="{output}"><h:paste select="#members"/></h:file>\n</h:doc>\n'
        if layout == "contributor":
            contributor = "chapter%#.md"
            entry = (heading + f'<h:project sources="{contributor}"/>\n' + product)
            (root / "project.md").write_bytes(entry.encode())
            source = heading + fragment + '</h:doc>\n'
        else:
            source = heading + '<h:project/>\n' + fragment + product
    path = {"assembled": "project.md", "contributor": "chapter%#.md"}.get(layout, "chapter.md")
    (root / path).write_bytes(source.encode())
    line_before = source[:source.index("book." + case["label"]) + len("book.")]
    cases["python"] = {
        **case, "path": path, "source": source, "layout": layout, "projectedPath": output,
        **({"projectPath": "project.md", "projectSource": entry} if layout == "contributor" else {}),
        "anchor": len(line_before.encode("utf-16-le")) // 2,
        "line": line_before.count("\n"),
        "character": len(line_before.rsplit("\n", 1)[-1].encode("utf-16-le")) // 2,
        "projectedLine": case["line"], "projectedCharacter": case["character"],
    }
    (folder / "authored-routes.json").write_text(json.dumps(cases))
    return cases, servers, events


def completion_profiles_path(folder):
    authored = folder / "authored-routes.json"
    return authored if authored.exists() else folder / "routes.json"


def verify_documentation_reply_order(observed):
    replies = [event["documentation_returned"] for event in observed if "documentation_returned" in event]
    assert replies[:2] == ["priceCents", "priceBeforeTax"], replies
    return replies


def verify_routed_receipt(root, language, case, observed):
    opened = [event for event in observed if event.get("route_open") == language]
    offered = [event for event in observed if event.get("route_completion") == language]
    assert opened and all(event["languageId"] == language for event in opened), opened
    assert any(event["prefix"] == case["prefix"] for event in offered), offered
    if case["trigger"]:
        assert any(event["context"].get("triggerCharacter") == case["trigger"][-1]
                   for event in offered if event["context"]), offered
    assert (root / case["path"]).read_bytes() == case["source"].encode()
    if output := case.get("projectedPath"):
        reached_member = [event for event in offered if event["prefix"] == case["prefix"]]
        assert any(urllib.parse.urlsplit(event["uri"]).path.endswith("/" + output)
                   and event["position"] == {"line": case["projectedLine"],
                                             "character": case["projectedCharacter"] + len(case["prefix"])}
                   for event in reached_member), reached_member
        assert not (root / output).exists()
    if call := case.get("callParameters"):
        signatures = [row for row in observed if row.get("route_signature") == language]
        first = case["projectedCharacter"] + len("checkout(")
        for active, column in enumerate((first, first + len(call["typed"]))):
            assert any(event["activeParameter"] == active
                       and event["position"] == {"line": case["projectedLine"], "character": column}
                       and urllib.parse.urlsplit(event["uri"]).path.endswith("/" + case["projectedPath"])
                       for event in signatures), signatures
    if project := case.get("projectPath"):
        assert (root / project).read_bytes() == case["projectSource"].encode()
    return opened


def verify_agent_draft_snippet(root, draft_file, events):
    observed = [json.loads(line) for line in events.read_text().splitlines()]
    scopes = [row["uri"] for row in observed if row.get("route_root") == "python"]
    completions = [row["uri"] for row in observed if row.get("route_completion") == "python" and row["prefix"] == "inv"]
    assert len(scopes) == 1 and scopes[0].startswith("file:///"), observed
    scope = scopes[0].rstrip("/")
    assert not scope.startswith(root.as_uri().rstrip("/") + "/") and scope != root.as_uri(), observed
    assert completions and all(uri.rsplit("/", 1)[0] == scope for uri in completions), observed
    assert draft_file.read_bytes() == b"Saved document stays separate.\r\n"
    assert not list(root.rglob("*.py"))


def mac_routed_acceptance(root, folder, cases, events, origin, *, rust, installed=None):
    receipt_path = folder / "appkit.json"
    host = "Rust-backed AppKit" if rust else "AppKit"
    environment = {**os.environ, "HICKORY_RUST_EDITOR": "1" if rust else "0",
                   "HICKORY_EDITOR_COLLABORATION": "0",
                   "HICKORY_MAC_ROUTED_INSTALLED": str(int(installed is not None)),
                   "HICKORY_MAC_ROUTED_ENGINE": origin,
                   "HICKORY_MAC_ROUTED_CASES": str(completion_profiles_path(folder)),
                   "HICKORY_MAC_ROUTED_RECEIPT": str(receipt_path)}
    if not environment.get("DEVELOPER_DIR"):
        environment["DEVELOPER_DIR"] = subprocess.check_output(
            ["just", "_xcode-developer-dir"], cwd=ROOT, text=True,
        ).strip()
    options = ["--filter", "MacCaretCompletionTests/testLiveRoutedCompletions"]
    command = ["just", "_apple-simple-swift", "test"] if rust else [
        "swift", "test", "--package-path", "apps/apple-simple",
        "--scratch-path", "target/apple-simple-appkit-spm",
    ]
    if bundle := environment.get("HICKORY_MAC_ROUTED_TEST_BUNDLE"):
        command = ["xcrun", "xctest", "-XCTest", "HickorySimpleTests.MacCaretCompletionTests/testLiveRoutedCompletions"]
        options = [str(Path(bundle).resolve(strict=True))]
    completed = subprocess.run(command + options, cwd=ROOT, env=environment, timeout=420)
    if not receipt_path.exists() or (installed is None and not events.exists()):
        raise RuntimeError(f"AppKit replay exited {completed.returncode} without a mounted provider receipt.")
    receipts = json.loads(receipt_path.read_text())
    observed = [json.loads(line) for line in events.read_text().splitlines()] if installed is None else None
    failed = []
    for language, case in cases.items():
        try:
            receipt = receipts[language]
            if "error" in receipt:
                raise AssertionError(receipt["error"])
            if installed is None:
                provider = {"provider": "controlled child LSP",
                            "opened": verify_routed_receipt(root, language, case, observed)}
            else:
                provider = {"provider": check_installed_completion(root, language, case, installed[language])}
            if "heldDocumentation" in case:
                provider["documentationReplyOrder"] = verify_documentation_reply_order(observed)
            print(json.dumps({"language": language, "host": host, **provider,
                              "trigger": case["trigger"] or "Complete", **receipt}), flush=True)
        except (AssertionError, KeyError, OSError) as error:
            failed.append(language)
            print(json.dumps({"language": language, "host": host, "error": str(error)}), flush=True)
    artifacts = os.environ.get("HICKORY_MAC_COMPLETION_ARTIFACTS")
    if artifacts and any("heldDocumentation" in case for case in cases.values()):
        destination = Path(artifacts)
        destination.mkdir(parents=True, exist_ok=True)
        for image in folder.glob("completion-*.png"):
            shutil.copyfile(image, destination / image.name)
    assert completed.returncode == 0 and not failed, f"Unverified {host} completions: " + ", ".join(failed)


def routed_acceptance(driver, root, cases, events, *, rust):
    failed = []
    for language, case in cases.items():
        offset = events.stat().st_size if events.exists() else 0
        try:
            selection = "heldDocumentation" in case
            documentation_gate = {"documentationGate": str(root.parent / "routed-release")} if selection else {}
            receipt = driver.act("routed-language-completion", url=driver.url, rust=rust,
                                 detail="Controlled " + language, **documentation_gate, **case)
            with events.open() as wire:
                wire.seek(offset)
                observed = [json.loads(line) for line in wire]
            opened = verify_routed_receipt(root, language, case, observed)
            if selection:
                receipt["documentationReplyOrder"] = verify_documentation_reply_order(observed)
            print(json.dumps({"language": language, "rust": rust, "provider": "controlled child LSP",
                              "layout": case.get("layout", "plain"),
                              "entry": driver.url, "trigger": case["trigger"] or "Control+Space",
                              "opened": opened, **receipt}), flush=True)
        except (AssertionError, OSError) as error:
            failed.append(language)
            wire = ([json.loads(line) for line in events.read_text().splitlines() if line]
                    if events.exists() else [])
            print(json.dumps({"language": language, "rust": rust, "error": str(error),
                              "providerEvents": wire[-16:]}), flush=True)
    assert not failed, "Unverified routed completions: " + ", ".join(failed)


def member_acceptance(driver, root, saved, *, rust=False):
    for path, source in saved.items():
        swift = path.endswith(".swift")
        parameters = None
        if path == "view.tsx":
            label, trigger, prefix = "PriceBadge", "<", "PB"
        elif path == "scope.cpp":
            label, trigger, prefix = "priceCents", "::", "pr"
        elif path == "badge.css":
            label, trigger, prefix = "azure", ":", "az"
        else:
            label, trigger, prefix = "priceCents", ".", "pr"
            parameters = {
                "typed": "amount: 1, " if swift else "1, ",
                "first": "amount: Int" if swift else "int amount",
                "second": "currency: String" if swift else "int currency",
            }
            if path.endswith(".cs"):
                arguments = source.index("checkout(11, 22)") + len("checkout(")
                parameters["existing"] = [arguments + 1, arguments + len("11, 2")]
        receipt = driver.act("member-and-call-completion", url=driver.url, path=path,
                             label=label, trigger=trigger, prefix=prefix, callParameters=parameters, rust=rust)
        assert (root / path).read_bytes() == source.encode()
        print(json.dumps({"path": path, **receipt}))


def typescript_fixture(root, grouped):
    provider = Path(os.environ["HICKORY_SIMPLE_TEST_TYPESCRIPT_PROVIDER"]).resolve(strict=True)
    if not provider.is_file():
        raise RuntimeError("The installed TypeScript language server entry point must be a file.")
    fragment = TYPESCRIPT_GROUP_FRAGMENT if grouped else TYPESCRIPT_FRAGMENT
    saved = {TYPESCRIPT_PATH: fragment, "answers.ts": TYPESCRIPT_MODULE}
    for path, source in saved.items():
        (root / path).write_bytes(source.encode())
    (root / "tsconfig.json").write_text(json.dumps({
        "compilerOptions": {"target": "ES2022"}, "include": ["*.ts"],
    }))
    return saved, {"typescript": {"command": ["node", str(provider), "--stdio"]}}


def typescript_acceptance(driver, root, saved, size, grouped):
    def carets(source, identifier):
        return [{"from": match.end(), "to": match.end()} for match in re.finditer(rf"\b{identifier}$", source, re.MULTILINE)]

    path = TYPESCRIPT_PATH
    before = saved[path]
    after = TYPESCRIPT_COMPLETION
    if grouped:
        after = after.replace(";", "", 1) + "export const second = hickUniqueAnswer\n"
    before_carets = carets(before, "hickUniqueAn")
    after_carets = carets(after, "hickUniqueAnswer")
    primary = 1 if grouped else 0
    if grouped:
        assert driver.act("editor-selections", path=path, ranges=before_carets, primary=primary) == {
            "ranges": before_carets, "primary": primary,
        }
    assert not any("answers.ts" in label for label in driver.act("tabs"))
    deadline = time.monotonic() + 20
    while True:
        choices = driver.act("completion-open", path=path, offset=before_carets[primary]["to"], keepSelection=grouped)
        if any("hickUniqueAnswer" in choice and "./answers" in choice for choice in choices):
            break
        assert time.monotonic() < deadline, choices
    assert driver.act("search-source", path=path) == before
    notice = driver.act("completion-choose", title="hickUniqueAnswer")
    assert "Completion applied" in notice, notice
    assert driver.act("search-source", path=path) == after
    assert driver.act("editor-selections", path=path) == {"ranges": after_carets, "primary": primary}
    driver.act("undo", path=path)
    assert driver.act("search-source", path=path) == before
    assert driver.act("editor-selections", path=path) == {"ranges": before_carets, "primary": primary}
    driver.act("redo", path=path)
    assert driver.act("search-source", path=path) == after
    assert driver.act("editor-selections", path=path) == {"ranges": after_carets, "primary": primary}
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert not any("answers.ts" in label for label in driver.act("tabs"))
    for name, source in saved.items():
        assert (root / name).read_bytes() == source.encode()
    print("PASS: installed TypeScript provider resolved one shared import, with one Undo/Redo and unchanged saved bytes")


def grouped_snippet_acceptance(driver, root, path, source, size, events):
    original = {"ranges": [{"from": 3, "to": 3}, {"from": 13, "to": 13}], "primary": 1}
    driver.act("editor-selections", path=path, **original)
    deadline = time.monotonic() + 20
    while True:
        choices = driver.act("completion-open", path=path, keepSelection=True)
        if any("python completion" in choice for choice in choices):
            break
        assert time.monotonic() < deadline, choices
    notice = driver.act("completion-choose", title="python completion")
    assert "Completion applied" in notice, notice
    after = "1:😀 + 1:😀 = 1\n2:😀 + 2:😀 = 2\n# imported\n"
    fields = {"ranges": [{"from": 0, "to": 4}, {"from": 16, "to": 20}], "primary": 1}
    assert driver.act("source-text-state", path=path)["source"] == after
    assert driver.act("editor-selections", path=path) == fields
    driver.act("undo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == source
    assert driver.act("editor-selections", path=path) == original
    driver.act("redo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == after
    assert driver.act("editor-selections", path=path) == fields
    driver.act("type-source-selection", path=path, text="linked")
    assert driver.act("source-text-state", path=path)["source"] == "linked + linked = 1\nlinked + linked = 2\n# imported\n"
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert (root / path).read_bytes() == source.encode()
    observed = [json.loads(line) for line in events.read_text().splitlines()]
    assert sum("completion_resolved" in row for row in observed) == 2, observed
    print("PASS: grouped snippets retained both ordinal fields and mirrors through one Undo/Redo with one shared import")


def fenced_python_source(body, kind, *, heading="# Notebook 🐝"):
    attributes = ' exec="true" id="book"' if kind == "runnable" else ""
    return (
        heading + "\n\n  ```python" + attributes + "\n"
        + "".join("  " + line for line in body.splitlines(keepends=True))
        + "  ```\n\n```python\nneighbor = 1\n```\n"
    )


def installed_member_fixture(root, folder, language, *, fence=None, ascii_only=False):
    if language == "python":
        name = "basedpyright"
        server = Path(os.environ["HICKORY_SIMPLE_TEST_PYTHON_PROVIDER"]).resolve(strict=True)
        path, label, trigger, prefix = "reader.py", "priceCents", ".", "pC"
        source = (
            "class Book:\n"
            "    priceCents: int = 799\n"
            "    def checkout(self, amount: int, currency: str) -> str:\n"
            "        return currency\n"
            "\n"
            "book = Book()\n"
            "price = book.priceCents\n"
        )
        if fence:
            path = "reader.md"
            heading = "# Notebook" if ascii_only else "# Notebook 🐝"
            source = fenced_python_source(source, fence, heading=heading)
        (root / path).write_bytes(source.encode())
    elif language == "typescriptreact":
        name = "typescript-language-server"
        sources, servers = member_fixtures(root, "--tsx")
        path, label, trigger, prefix = "view.tsx", "PriceBadge", "<", "PB"
        source = sources[path]
        server = Path(servers[language]["command"][1])
        compiler = server.parent.parent.parent / "typescript"
        assert (compiler / "lib" / "tsserver.js").is_file(), compiler
        (root / "node_modules").mkdir()
        (root / "node_modules" / "typescript").symlink_to(compiler, target_is_directory=True)
    else:
        if language == "csharp":
            name, path = "csharp-ls", "Program.cs"
            sources, servers = member_fixtures(root, "--csharp")
        else:
            name, path = {"swift": ("SourceKit-LSP", "Sources/Reader/main.swift"),
                          "cpp": ("clangd", "reader.cpp")}[language]
            sources, servers = member_fixtures(root, "--swift-cpp", only=language)
        source = sources[path]
        label, trigger, prefix = "priceCents", ".", "pr"
        provider = servers[language]["command"]
        server = Path(provider[0]).resolve(strict=True)
        version_command = ["xcrun", "swift"] if language == "swift" else provider
        version = subprocess.check_output([*version_command, "--version"], text=True, timeout=10).splitlines()[0]

    if language in {"python", "typescriptreact"}:
        manifest = server.parent / "package.json"
        if not manifest.is_file():
            manifest = server.parent.parent / "package.json"
        package = json.loads(manifest.read_text())
        assert package["name"] == name, package["name"]
        version = package["version"]
        provider = ["node", str(server), "--stdio"]

    anchor = source.rindex(label)
    preceding = source[:anchor]
    case = {
        "path": path, "source": source, "label": label, "trigger": trigger, "prefix": prefix,
        "anchor": len(preceding.encode("utf-16-le")) // 2,
        "line": preceding.count("\n"), "character": len(preceding.rsplit("\n", 1)[-1].encode("utf-16-le")) // 2,
    }
    if fence:
        case.update(fence=fence, projectedLine=case["line"] - 3, projectedCharacter=case["character"] - 2)
    launch = folder / f"{language}-provider-launch"
    command = [
        sys.executable, "-c",
        "import os, sys; from pathlib import Path; "
        "Path(sys.argv[1]).write_text(sys.argv[2]); os.execvp(sys.argv[3], sys.argv[3:])",
        str(launch), str(server), *provider,
    ]
    return {language: case}, {language: {"command": command}}, launch, {
        "name": name, "version": version, "server": str(server),
    }


def traced_provider_command(folder, name, command, method='textDocument/definition'):
    bridge = folder/f'{name}-trace.py'
    bridge.write_text(PROVIDER_TRACE)
    return [sys.executable, str(bridge), str(folder/f'{name}-provider.jsonl'), method, *command]

def provider_uri_path(uri):
    address = urllib.parse.urlsplit(uri)
    assert address.scheme == 'file' and not address.netloc, uri
    return Path(urllib.parse.unquote(address.path)).resolve()

def check_installed_completion(workspace, language, case, installed):
    provider = {name: value for name, value in installed.items() if name != 'launch'}
    assert Path(installed['launch']).read_text() == provider['server'], provider
    trace = workspace.parent/f'{language}-provider.jsonl'
    source_path = (workspace/case['path']).resolve()
    requests, replies = {}, {}
    for line in trace.read_text().splitlines():
        row = json.loads(line)
        message = row['message']
        if row['event'] == 'request':
            if message['method'] != 'textDocument/completion':
                continue
            params = message['params']
            child = provider_uri_path(params['textDocument']['uri'])
            if case.get("fence"):
                if child.suffix == ".py" and child.parent.parent.name.startswith("hick-inspection-"):
                    assert not child.exists(), child
                    requests[message['id']] = params
            elif child == source_path:
                requests[message['id']] = params
        else:
            result = message.get('result')
            replies[message['id']] = result.get('items', []) if isinstance(result, dict) else result or []
    trigger, offer = None, None
    line = case.get("projectedLine", case["line"])
    character = case.get("projectedCharacter", case["character"])
    for identifier, params in requests.items():
        position = params['position']
        if position['line'] != line:
            continue
        context = params.get('context') or {}
        if position['character'] == character and context.get('triggerCharacter') == case['trigger']:
            trigger = position
        if position['character'] == character + len(case['prefix']):
            if any(item['label'].strip() == case['label'] for item in replies.get(identifier, [])):
                offer = position
    assert trigger is not None and offer is not None, (language, case, requests, trace)
    assert source_path.read_bytes() == case['source'].encode()
    if case.get("fence"):
        assert not list(workspace.glob("*.py"))
    return {**provider, 'trigger_position': trigger, 'offer_position': offer}

def installed_completion_fixtures(root, folder, languages, *, fence=None, ascii_only=False):
    cases, servers, providers = {}, {}, {}
    for language in languages:
        profile, server, launch, provider = installed_member_fixture(
            root, folder, language, fence=fence, ascii_only=ascii_only,
        )
        cases.update(profile)
        entry = server[language]
        methods = "textDocument/completion,textDocument/signatureHelp" if fence else "textDocument/completion"
        entry["command"] = traced_provider_command(folder, language, entry["command"], methods)
        servers[language] = entry
        providers[language] = {**provider, "launch": str(launch)}
    if "csharp" in languages:
        subprocess.run(["dotnet", "build", "--nologo", str(root / "Reader.csproj")],
                       check=True, cwd=root, timeout=90)
    (folder / "routes.json").write_text(json.dumps(cases))
    return cases, servers, providers


def check_installed_fence_signature(workspace, language, case, entered, active_index):
    trace = workspace.parent / f'{language}-provider.jsonl'
    position = {
        'line': case['projectedLine'],
        'character': case['projectedCharacter'] + len(entered),
    }
    matching = set()
    for line in trace.read_text().splitlines():
        row = json.loads(line)
        message = row['message']
        if row['event'] == 'request' and message['method'] == 'textDocument/signatureHelp':
            params = message['params']
            child = provider_uri_path(params['textDocument']['uri'])
            if params['position'] == position and child.parent.parent.name.startswith("hick-inspection-"):
                matching.add(message['id'])
        elif row['event'] == 'response' and message['id'] in matching:
            result = message.get('result') or {}
            signatures = result.get('signatures') or []
            if signatures:
                signature = signatures[result.get('activeSignature', 0)]
                if signature.get('activeParameter', result.get('activeParameter')) == active_index:
                    return True
    return False


def android_routed_acceptance(root, cases, events, engine_origin, *, rust, installed_provider=None,
                              occurrence_only=False, organize_case=None):
    serial = os.environ["HICKORY_ANDROID_TEST_SERIAL"]
    assert re.fullmatch(r"emulator-[0-9]+", serial), "Use an owned Android emulator."
    adb = os.environ.get("HICKORY_ANDROID_TEST_ADB", "adb")
    app = "com.hickorydocs.simple"
    dump = f"/sdcard/hickory-completion-{os.getpid()}.xml"

    def device(*args):
        return subprocess.check_output([adb, "-s", serial, *args], timeout=25)

    def shell(*args):
        return device("shell", shlex.join(args))

    def tree():
        last_failure = None
        for _ in range(3):
            try:
                if b"dumped to" in shell("uiautomator", "dump", dump):
                    return list(ET.fromstring(device("exec-out", "cat", dump)).iter("node"))
            except subprocess.TimeoutExpired as error:
                last_failure = error
            except subprocess.CalledProcessError as error:
                # A killed accessibility dump has no tree to read. Run
                # the dump again before inspecting its output file.
                if error.returncode != 137:
                    raise
                last_failure = error
            time.sleep(.2)
        raise AssertionError("Could not read the mounted Android editor") from last_failure

    def editor(nodes):
        return next((node for node in nodes if node.get("class") == "android.widget.EditText"
                     and (node.get("content-desc") == "Source editor" if rust else node.get("text"))), None)

    def bounds(node):
        return tuple(map(int, re.findall(r"[0-9]+", node.attrib["bounds"])))

    def tap(node):
        left, top, right, bottom = bounds(node)
        shell("input", "tap", str((left + right) // 2), str((top + bottom) // 2))

    def command(label):
        edit = next((node for node in tree() if node.get("text") == "Edit"), None)
        assert edit is not None, "The source workspace did not expose its Edit menu"
        tap(edit)
        for _ in range(12):
            nodes = tree()
            item = next((node for node in nodes if node.get("text") == label), None)
            if item is not None:
                tap(item)
                return
            menus = [node for node in nodes if node.get("scrollable") == "true"]
            if menus:
                left, top, right, bottom = max(map(bounds, menus), key=lambda b: (b[2] - b[0]) * (b[3] - b[1]))
                x = str((left + right) // 2)
                shell("input", "swipe", x, str((top + 3 * bottom) // 4), x, str((3 * top + bottom) // 4), "240")
        raise AssertionError(f"Edit did not expose {label}")

    def visible(source, row, column=None):
        expected = (source,) if isinstance(source, str) else source
        for _ in range(8):
            nodes = tree()
            mounted = editor(nodes)
            caret = f"Ln {row + 1}, Col {column + 1}" if column is not None else None
            if mounted is not None and mounted.get("text") in expected and (
                caret is None or any(node.get("text") == caret for node in nodes)
            ):
                return mounted
        raise AssertionError({"expected": source, "caret": caret,
                              "editor": mounted.attrib if mounted is not None else None,
                              "visible_labels": [n.get("text") or n.get("content-desc") for n in nodes
                                                 if n.get("text") or n.get("content-desc")][:24]})

    def keys(key, count=1):
        for begin in range(0, count, 16):
            shell("input", "keyevent", *([key] * min(16, count - begin)))

    def chord(key):
        shell("input", "keycombination", "KEYCODE_CTRL_LEFT", key)

    def focus_at(mounted, source, target):
        def position_in(nodes):
            return next((match for node in nodes
                         if (match := re.fullmatch(r"Ln ([0-9]+), Col ([0-9]+)", node.get("text", "")))), None)

        left, top, right, bottom = bounds(mounted)
        for y in ((top + bottom) // 2, min(top + 42, bottom - 1), min(top + 84, bottom - 1)):
            shell("input", "tap", str((left + right) // 2), str(y))
            nodes = tree()
            field = editor(nodes)
            if field is not None and field.get("focused") == "true":
                position = position_in(nodes)
                # Physical keys can use the focused editor after dismissing an
                # onscreen keyboard that covers the caret status.
                if position is None and b"mInputShown=true" in shell("dumpsys", "input_method"):
                    keys("KEYCODE_BACK")
                    nodes = tree()
                    field = editor(nodes)
                    if field is None or field.get("focused") != "true":
                        continue
                    position = position_in(nodes)
                if position is None:
                    continue
                row, column = int(position[1]) - 1, int(position[2]) - 1
                offset = sum(len(line) for line in source.splitlines(keepends=True)[:row]) + column
                delta = target - offset
                keys("KEYCODE_DPAD_LEFT" if delta < 0 else "KEYCODE_DPAD_RIGHT", abs(delta))
                return
        raise AssertionError("The source field did not report a focused caret")

    def observed():
        return [json.loads(line) for line in events.read_text().splitlines()] if events.exists() else []

    def popup_frame(expected=True, *, timeout=12, taller_than=0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            windows = shell("dumpsys", "window", "windows").decode()
            for window in re.split(r"^  Window #", windows, flags=re.M)[1:]:
                if ("Pop-Up Window" not in window.splitlines()[0] or "package=" + app not in window
                        or not all(state in window for state in ("NOT_FOCUSABLE", "HAS_DRAWN", "isVisible=true"))):
                    continue
                frame = re.search(r" frame=\[(\d+),(\d+)\]\[(\d+),(\d+)\]", window)
                if frame:
                    bounds = tuple(map(int, frame.groups()))
                    if expected and bounds[3] - bounds[1] > taller_than:
                        return bounds
                    break
            else:
                if not expected:
                    return None
            time.sleep(.15)
        raise AssertionError("The completion popup did not " + ("open" if expected else "dismiss"))

    gate = root.parent / "routed-release"

    def await_gate(stage):
        marker = gate.with_suffix("." + stage)
        deadline = time.monotonic() + 7
        while not marker.exists() and time.monotonic() < deadline:
            time.sleep(.05)
        assert marker.exists(), (stage, observed())

    def pixels(frame):
        # API 36 screencap returns an RGBA8888 display buffer with a 16-byte header.
        from struct import unpack_from

        raw = device("exec-out", "screencap")
        width, height, format, _ = unpack_from("<4I", raw)
        left, top, right, bottom = frame
        assert format == 1 and len(raw) == 16 + 4 * width * height
        assert 0 <= left < right <= width and 0 <= top < bottom <= height
        return b"".join(raw[16 + 4 * (y * width + left):16 + 4 * (y * width + right)]
                        for y in range(top, bottom))

    def replay_selected_documentation(initial_popup):
        def save(stage):
            if folder := os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS"):
                destination = Path(folder)
                destination.mkdir(parents=True, exist_ok=True)
                variant = "rust" if rust else "compose"
                (destination / f"{variant}-completion-{stage}.png").write_bytes(device("exec-out", "screencap", "-p"))

        keys("KEYCODE_DPAD_DOWN")
        await_gate("held")
        height = initial_popup[3] - initial_popup[1]
        deadline = time.monotonic() + 3
        held = popup_frame()
        while held[3] - held[1] >= height and time.monotonic() < deadline:
            time.sleep(.05)
            held = popup_frame()
        held_height = held[3] - held[1]
        assert held_height < height, (initial_popup, held)
        keys("KEYCODE_DPAD_UP", 2)  # Wrap past the first offer to priceCents.
        await_gate("selected")
        selected = popup_frame(taller_than=held_height)
        time.sleep(.2)
        selected_pixels = pixels(selected)
        gate.touch()
        await_gate("finished")
        time.sleep(.4)
        assert popup_frame() == selected
        assert pixels(selected) == selected_pixels, "The late reply changed the selected popup."
        save("after-late-reply")
        return {"documentation_reply_order": verify_documentation_reply_order(observed()),
                "held_popup": held, "selected_popup": selected, "late_reply_left_popup_intact": True}

    def await_editor_window_focus():
        deadline = time.monotonic() + 10
        marker = app + "/" + app + ".MainActivity"
        while time.monotonic() < deadline:
            displays = shell("dumpsys", "window", "displays").decode()
            if any(marker in line for line in displays.splitlines() if "mCurrentFocus=" in line):
                return
            time.sleep(.15)
        raise AssertionError("The editor window did not regain keyboard focus")

    def await_offer(language, prefix, trigger=None, since=0):
        if installed_provider is not None:
            return  # The exact accepted text and the mounted popup prove the offer below.
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            if any(row.get("route_completion") == language and row["prefix"] == prefix and
                   (trigger is None or (row.get("context") or {}).get("triggerCharacter") == trigger)
                   for row in observed()[since:]):
                return
            time.sleep(.1)
        raise AssertionError({"language": language, "prefix": prefix, "trigger": trigger, "wire": observed()})

    def replay_signature(language, case, source, after):
        # Continue from the accepted member in the mounted editor. Provider
        # receipts establish the active parameter and screen pixels establish
        # whether the late reply changes the visible choice.
        at, row, column = case["anchor"], case["line"], case["character"]
        end = at + len(case["label"])
        call = case["callParameters"]
        opening = "checkout("
        second = opening + call["typed"]
        closer = ""

        def enter(value):
            shell("input", "text", value.replace(" ", "%s"))

        def await_second_argument(entered, since):
            position = {"line": case["projectedLine"], "character": case["projectedCharacter"] + len(entered)}
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                if any(entry.get("route_signature") == language and entry["position"] == position and
                       entry["activeParameter"] == 1 for entry in observed()[since:]):
                    return
                time.sleep(.05)
            raise AssertionError({"signature_position": position, "wire": observed()[since:]})

        def read(entered, name, *, allow_pair=False):
            caret = at + len(entered)
            draft = source[:at] + entered + ")" + source[end:]
            if allow_pair:
                expected = (draft, source[:at] + entered + source[end:])
            else:
                expected = source[:at] + entered + closer + source[end:]
            field = visible(expected, row, column + len(entered))
            assert field.get("focused") == "true" and field.get("bounds") == after.get("bounds")
            return {"source": field.get("text"), "selection": [caret, caret], "active_parameter": name,
                    "popup_bounds": popup_frame()}

        keys("KEYCODE_DEL", len(case["label"]))
        enter("checkout")
        keys("KEYCODE_ESCAPE")
        popup_frame(expected=False)
        enter("(")
        first = read(opening, call["first"], allow_pair=True)
        closer = ")" if first["source"][at + len(opening)] == ")" else ""
        enter(call["typed"])
        current = read(second, call["second"])
        offset = len(observed())
        command("Show Parameter Hints")
        await_editor_window_focus()
        await_second_argument(second, offset)
        assert read(second, call["second"]) == current

        gate.with_suffix(".signature-armed").touch()
        keys("KEYCODE_DPAD_LEFT", len(call["typed"]))
        await_gate("signature-held")
        keys("KEYCODE_DPAD_RIGHT", len(call["typed"]))
        offset = len(observed())
        enter("2")
        changed = second + "2"
        await_second_argument(changed, offset)
        frame = popup_frame()
        before_release = pixels(frame)
        gate.with_suffix(".signature").touch()
        await_gate("signature-returned")
        latest = read(changed, call["second"])
        assert latest["popup_bounds"] == frame
        assert pixels(frame) == before_release, "The obsolete argument changed the current popup."
        return {"signatures": [first, current, latest], "late_signature_left_popup_intact": True}

    def open_android_source(origin, path):
        guest_origin = origin.replace("http://127.0.0.1:", "http://10.0.2.2:", 1)
        shell("am", "force-stop", app)
        shell("am", "start", "-W", "-n", app + "/.MainActivity",
              "--es", "hickory_api_origin", guest_origin, "--es", "hickory_open_file", path)

    def replay_imports(case, origin):
        path, source = case["path"], case["source"]
        open_android_source(origin, path)
        mounted = visible(source, 0)
        hierarchy = shell("dumpsys", "activity", "top")
        assert (b"org.hickorydocs.editor.RustEditorView" in hierarchy) == rust
        tap(mounted)
        chord("KEYCODE_MOVE_END")
        suffix = "// retained dirty"
        shell("input", "text", suffix.replace(" ", "%s"))
        keys("KEYCODE_ENTER")
        draft = source + suffix + "\n"
        organized = draft.replace("import { zebra, unused, useful }", case["expected"])
        row = draft.count("\n")
        visible(draft, row, 0)
        if b"mInputShown=true" in shell("dumpsys", "input_method"):
            keys("KEYCODE_BACK")
        frame = bounds(visible(draft, row, 0))

        def control(label, *, contains=False, scroll=False):
            for _ in range(12):
                nodes = tree()
                for node in nodes:
                    text = node.get("text", "")
                    if (label in text if contains else label == text):
                        return node
                if scroll:
                    scrollable = next((item for item in nodes if item.get("scrollable") == "true"), None)
                    if scrollable is not None:
                        left, top, right, bottom = bounds(scrollable)
                        x = str((left + right) // 2)
                        shell("input", "swipe", x, str((top + 3 * bottom) // 4), x, str((3 * top + bottom) // 4), "240")
            raise AssertionError(f"The import review did not show {label!r}")

        def retained(text):
            field = visible(text, row, 0)
            assert bounds(field) == frame, (bounds(field), frame)
            assert (root / path).read_bytes() == source.encode()
            return field.get("text")

        def history(direction, expected):
            command(f"{direction} workspace change")
            control(f"Workspace {direction.lower()} applied", contains=True)
            tap(control("Close"))
            retained(expected)

        command(case["menu"])
        for attempt in range(4):
            tap(control(case["prepare"]))
            try:
                tap(control(case["title"]))
                break
            except AssertionError:
                if attempt == 3:
                    raise
        control("import { zebra, unused, useful }", contains=True)
        control(case["expected"], contains=True, scroll=True)
        if folder := os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS"):
            destination = Path(folder)
            destination.mkdir(parents=True, exist_ok=True)
            (destination / "organize-imports-preview.png").write_bytes(device("exec-out", "screencap", "-p"))
        tap(control("Apply to source drafts", scroll=True))
        control("Applied 1 source drafts", contains=True)
        tap(control("Close"))
        applied = retained(organized)
        history("Undo", draft)
        history("Redo", organized)
        print(json.dumps({"provider": "typescript-language-server 6.1.0 / typescript 6.0.3",
                          "rust": rust, "source": source, "draft": draft, "organized": organized,
                          "editor_bounds": frame, "caret_line": row + 1, "caret_column": 1,
                          "saved_bytes_preserved": True}), flush=True)
        return applied

    def replay_occurrences(case, origin):
        path, source = case["path"], case["source"]
        open_android_source(origin, path)
        mounted = visible(source, 0)
        hierarchy = shell("dumpsys", "activity", "top")
        assert (b"org.hickorydocs.editor.RustEditorView" in hierarchy) == rust
        captures = []

        def observe(offset, screenshot=None):
            leading = source[:offset]
            row, column = leading.count("\n"), len(leading.rsplit("\n", 1)[-1])
            previous = None
            # The keyboard flag and accessibility bounds come from separate
            # reads. Wait for two matching samples after the menu closes so
            # an IME transition cannot pair old bounds with new visibility.
            for _ in range(5):
                field = visible(source, row, column)
                keyboard = b"mInputShown=true" in shell("dumpsys", "input_method")
                reading = (bounds(field), keyboard)
                if field.get("focused") != "true":
                    previous = None
                elif reading == previous:
                    break
                else:
                    previous = reading
            else:
                raise AssertionError(f"The Android viewport did not settle at offset {offset}.")
            capture = {"caret": offset, "bounds": reading[0], "keyboard_open": reading[1]}
            if screenshot and (artifacts := os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS")):
                folder = Path(artifacts)
                folder.mkdir(parents=True, exist_ok=True)
                variant = "rust" if rust else "compose"
                image_path = folder / f"{variant}-occurrences-{screenshot}.png"
                image_path.write_bytes(device("exec-out", "screencap", "-p"))
                capture["screenshot"] = str(image_path)
            captures.append(capture)

        focus_at(mounted, source, 17)
        observe(17, "outer")
        command("Next Occurrence")
        observe(31)
        command("Previous Occurrence")
        observe(17)
        keys("KEYCODE_DPAD_RIGHT", 95 - 17)
        observe(95, "inner")
        command("Next Occurrence")
        observe(120)
        assert (root / path).read_bytes() == source.encode()
        for keyboard in (False, True):
            viewports = {row["bounds"] for row in captures if row["keyboard_open"] == keyboard}
            assert len(viewports) <= 1, captures
        print(json.dumps({"provider": "basedpyright", "rust": rust, "source": source, "touch_occurrences": captures}), flush=True)

    def replay_case(language, case, origin):
        source, label, trigger, prefix = (case[key] for key in ("source", "label", "trigger", "prefix"))
        at, row, column = case["anchor"], case["line"], case["character"]
        assert source.isascii()  # One native Right Arrow per fixture offset.
        start, end = at - len(trigger), at + len(label)

        open_android_source(origin, case.get("projectPath", case["path"]))
        if case.get("projectPath"):
            visible(case["projectSource"], 0)
            contributor = next((node for node in tree() if node.get("text") == case["path"]), None)
            assert contributor is not None, "The file tree did not show the separate contributor"
            tap(contributor)
        mounted = visible(source, row)
        hierarchy = shell("dumpsys", "activity", "top")
        assert (b"org.hickorydocs.editor.RustEditorView" in hierarchy) == rust
        focus_at(mounted, source, start)
        visible(source, row, column - len(trigger))
        keys("KEYCODE_FORWARD_DEL", end - start)
        visible(source[:start] + source[end:], row, column - len(trigger))
        if trigger:
            shell("input", "text", trigger)
            visible(source[:at] + source[end:], row, column)
            await_offer(language, "", trigger[-1])
            popup_frame(timeout=35 if installed_provider is not None and language == "swift" else 12)
        shell("input", "text", prefix)
        typed = source[:at] + prefix + source[end:]
        before = visible(typed, row, column + len(prefix))
        await_offer(language, prefix)
        popup = popup_frame()
        if not trigger:
            keys("KEYCODE_ESCAPE")
            popup_frame(expected=False)
            offset = len(observed())
            command("Show Completions")
            await_offer(language, prefix, since=offset)
            await_editor_window_focus()
            popup = popup_frame()
        documentation = replay_selected_documentation(popup) if "heldDocumentation" in case else {}
        key = "KEYCODE_TAB" if trigger else "KEYCODE_ENTER"
        keys(key)
        after = visible(source, row, column + len(label))
        chord("KEYCODE_Z")
        visible(typed, row, column + len(prefix))
        chord("KEYCODE_Y")
        visible(source, row, column + len(label))
        assert before.get("bounds") == after.get("bounds") and after.get("focused") == "true"
        signature = replay_signature(language, case, source, after) if "callParameters" in case else {}
        if installed_provider is None:
            provider = {"opened": verify_routed_receipt(root, language, case, observed())}
        elif case.get("fence"):
            provider = {"provider": check_installed_completion(root, language, case, installed_provider)}
        else:
            assert events.read_text() == installed_provider["server"]
            assert (root / case["path"]).read_bytes() == source.encode()
            provider = {"provider": installed_provider}
        print(json.dumps({"language": language, "rust": rust, "key": key,
                          "layout": case.get("fence") or case.get("layout", "plain"), **provider, **documentation, **signature,
                          "typed": typed, "accepted": source, "selection": [end, end],
                          "bounds": after.get("bounds"), "popup_bounds": popup}), flush=True)
        if installed_provider is not None and language == "python" and not case.get("fence"):
            call = "book.checkout(1, "
            keys("KEYCODE_DPAD_RIGHT", len(source) - end)
            shell("input", "text", call.replace(" ", "%s"))
            draft = source + call + ")"
            field = visible(draft, source.count("\n"), len(call))
            assert field.get("focused") == "true" and field.get("bounds") == after.get("bounds")
            caret = len(source) + len(call)
            frame = popup_frame()
            assert (root / case["path"]).read_bytes() == source.encode()
            receipt = {"call": call, "source": draft, "selection": [caret, caret], "signature_frame": frame}
            artifacts = os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS")
            if artifacts:
                folder = Path(artifacts)
                folder.mkdir(parents=True, exist_ok=True)
                variant = "rust" if rust else "compose"
                screenshot = folder / f"issue137-{variant}-python-signature.png"
                screenshot.write_bytes(device("exec-out", "screencap", "-p"))
                receipt["screenshot"] = str(screenshot)
            print(json.dumps(receipt), flush=True)
        if installed_provider is not None and (language in {"swift", "cpp"} or case.get("fence")):
            keys("KEYCODE_DEL", len(label))
            shell("input", "text", "checkout")
            keys("KEYCODE_ESCAPE")
            popup_frame(expected=False)
            shell("input", "text", "(")
            first_argument = "amount: 1, " if language == "swift" else "1, "
            artifacts = os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS")
            signatures = []
            for active_index, (position, arguments) in enumerate((("first", ""), ("second", first_argument))):
                if arguments:
                    shell("input", "text", arguments.replace(" ", "%s"))
                entered = "checkout(" + arguments
                draft = source[:at] + entered + ")" + source[end:]
                field = visible(draft, row, column + len(entered))
                assert field.get("focused") == "true" and field.get("bounds") == after.get("bounds")
                caret = at + len(entered)
                signature = {"source": draft, "selection": [caret, caret], "popup_bounds": popup_frame()}
                if case.get("fence"):
                    deadline = time.monotonic() + 6
                    while not check_installed_fence_signature(root, language, case, entered, active_index):
                        assert time.monotonic() < deadline, f"No provider signature at {entered!r} for {case['path']}"
                        time.sleep(.05)
                    signature["active_parameter_index"] = active_index
                if artifacts:
                    folder = Path(artifacts)
                    folder.mkdir(parents=True, exist_ok=True)
                    variant = "rust" if rust else "compose"
                    screenshot = folder / f"{variant}-{language}-signature-{position}.png"
                    screenshot.write_bytes(device("exec-out", "screencap", "-p"))
                    signature["screenshot"] = str(screenshot)
                signatures.append(signature)
            assert (root / case["path"]).read_bytes() == source.encode()
            print(json.dumps({"language": language, "rust": rust, "signatures": signatures}), flush=True)

    fixture_ime = "org.hickorydocs.editor/.fixture.FixtureKeyboard"
    previous_ime = None
    previous_soft_keyboard = None
    disable_fixture = False
    try:
        if os.environ.get("HICKORY_ANDROID_TEST_KEYBOARD_FIXTURE") == "1":
            selected = shell("settings", "get", "secure", "default_input_method").decode().strip()
            if selected != fixture_ime:
                assert "/" in selected, "The emulator needs an input method to restore after the replay"
                previous_ime = selected
                enabled = shell("ime", "list", "-s").decode().splitlines()
                disable_fixture = fixture_ime not in enabled
                shell("ime", "enable", fixture_ime)
                shell("ime", "set", fixture_ime)
                assert shell("settings", "get", "secure", "default_input_method").decode().strip() == fixture_ime
        if organize_case is not None:
            # This replay sends hardware keys. Keep the software keyboard
            # from reopening between injected keys on the owned emulator.
            previous_soft_keyboard = shell("settings", "get", "secure", "show_ime_with_hard_keyboard").decode().strip()
            shell("settings", "put", "secure", "show_ime_with_hard_keyboard", "0")
            with engine_origin() as origin:
                return replay_imports(organize_case, origin)
        failed = []
        for language, case in cases.items():
            try:
                with engine_origin() as origin:
                    if occurrence_only:
                        replay_occurrences(case, origin)
                    else:
                        replay_case(language, case, origin)
            except (AssertionError, ET.ParseError, subprocess.TimeoutExpired) as error:
                failed.append(language)
                print(json.dumps({"language": language, "rust": rust, "error": str(error)}), flush=True)
        behavior = "occurrences" if occurrence_only else "completions"
        assert not failed, f"Unverified Android {behavior}: " + ", ".join(failed)
    finally:
        try:
            shell("am", "force-stop", app)
            shell("rm", "-f", dump)
        finally:
            if previous_soft_keyboard == "null":
                shell("settings", "delete", "secure", "show_ime_with_hard_keyboard")
            elif previous_soft_keyboard is not None:
                shell("settings", "put", "secure", "show_ime_with_hard_keyboard", previous_soft_keyboard)
            if previous_ime is not None:
                shell("ime", "set", previous_ime)
                if disable_fixture:
                    shell("ime", "disable", fixture_ime)


def main():
    spec=importlib.util.spec_from_file_location("simple_fixture",ROOT/"scripts/test-simple-browser.py")
    fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
    with tempfile.TemporaryDirectory(prefix="hickory-source-completion-") as temporary:
        folder = Path(temporary)
        root = folder / "workspace"
        root.mkdir()
        grouped = "--typescript-group" in sys.argv
        snippet_group = "--snippet-group" in sys.argv
        rust_snippet = "--rust-snippet" in sys.argv
        rust_python = "--rust-python" in sys.argv
        draft_python = "--agent-draft-python" in sys.argv
        mac_draft_snippet = "--mac-agent-draft-snippet" in sys.argv
        android_draft_snippet = "--android-agent-draft-snippet" in sys.argv
        draft_snippet = "--agent-draft-snippet" in sys.argv or mac_draft_snippet or android_draft_snippet
        fence_python = "ordinary" if draft_python else next((kind for kind, flag in (
            ("ordinary", "--fence-python"), ("runnable", "--runnable-fence-python")
        ) if flag in sys.argv), None)
        fence_rust = bool(fence_python) and "--rust-editor" in sys.argv
        root_entry = "--browser-root" in sys.argv
        contributor_call = "--contributor-signature" in sys.argv
        authored_layout = "contributor" if contributor_call else next(
            (layout for layout in ("nested", "assembled", "contributor")
             if f"--{layout}-completion" in sys.argv), None,
        )
        browser_selection = bool(authored_layout) or "--browser-completion-selection" in sys.argv
        rust_routed = "--rust-routed" in sys.argv or (browser_selection and "--rust-editor" in sys.argv)
        mac_fence = next((kind for kind, flag in (
            ("ordinary", "--mac-fence-python"), ("runnable", "--mac-runnable-fence-python")
        ) if flag in sys.argv), None)
        mac_installed = bool(mac_fence) or any(option in sys.argv for option in ("--mac-installed", "--mac-rust-installed"))
        mac_selection = any(option in sys.argv for option in ("--mac-completion-selection", "--mac-rust-completion-selection"))
        mac_rust_routed = (bool(mac_fence) and "--rust-editor" in sys.argv) or any(option in sys.argv for option in
                             ("--mac-rust-routed", "--mac-rust-installed", "--mac-rust-completion-selection"))
        mac_routed = mac_installed or mac_selection or mac_rust_routed or "--mac-routed" in sys.argv
        root_routed = "--root-routed" in sys.argv
        android_languages = {"python": "python", "tsx": "typescriptreact", "swift": "swift", "cpp": "cpp", "csharp": "csharp"}
        android_providers = {
            f"--android-{'rust-' if rust else ''}{option}": (language, rust)
            for option, language in android_languages.items() for rust in (False, True)
        }
        android_language, android_rust_provider = next(
            (provider for option, provider in android_providers.items() if option in sys.argv), (None, False)
        )
        android_fences = {
            f"--android-{'rust-' if rust else ''}{kind}-fence-python": (kind, rust)
            for kind in ("ordinary", "runnable") for rust in (False, True)
        }
        android_fence, android_rust_fence = next(
            (fixture for option, fixture in android_fences.items() if option in sys.argv), (None, False)
        )
        if android_fence:
            android_language, android_rust_provider = "python", android_rust_fence
        android_rust_selection = "--android-rust-completion-selection" in sys.argv
        android_selection = android_rust_selection or "--android-completion-selection" in sys.argv
        android_rust_occurrences = "--android-rust-occurrences" in sys.argv
        android_occurrences = android_rust_occurrences or "--android-occurrences" in sys.argv
        android_rust_routed = android_rust_provider or android_rust_selection or android_rust_occurrences or "--android-rust-routed" in sys.argv
        android_routed = bool(android_language) or android_selection or android_occurrences or android_rust_routed or "--android-routed" in sys.argv
        routed = android_routed or mac_routed or root_routed or rust_routed or browser_selection or "--routed" in sys.argv
        typescript = grouped or "--typescript" in sys.argv
        members = next((mode for mode in ("--swift-cpp", "--csharp", "--tsx", "--css") if mode in sys.argv), None)
        installed_provider = None
        mac_providers = None
        events = None
        if draft_snippet:
            source = "Example 🐝\n\n```python\ninv\n```\n\nAfter code"
            draft_file = root / "conversation/draft.md"
            draft_file.parent.mkdir()
            draft_file.write_bytes(b"Saved document stays separate.\r\n")
            routes = folder / "draft-snippet-routes.json"
            routes.write_text(json.dumps({"python": {
                "path": "0.py", "label": "invoke", "trigger": "", "line": 0, "character": 0,
                "snippet": "${1:${TM_FILENAME:message}} = print($1)$0",
            }}))
            events = folder / "draft-snippet-provider.jsonl"
            command = [sys.executable, str(ROOT / "scripts/controlled-action-provider.py"),
                       "python", str(events), str(folder / "unused-gate"), str(routes)]
            servers = {"python": {"command": command}}
        elif android_occurrences:
            path = "shadowed.py"
            source = '''def outer():
    total = 0
    total += 1
    note = "total"  # total
    def inner():
        total = 2
        return total
    return total
'''
            (root / path).write_bytes(source.encode())
            provider = Path(os.environ["HICKORY_SIMPLE_TEST_PYTHON_PROVIDER"]).resolve(strict=True)
            cases = {"python": {"source": source, "path": path}}
            servers = {"python": {"command": ["node", str(provider), "--stdio"]}}
        elif authored_layout:
            cases, servers, events = authored_completion_fixtures(root, folder, authored_layout,
                                                               ascii_only=android_routed, call=contributor_call)
        elif mac_selection or android_selection or browser_selection:
            cases, servers, events = completion_selection_fixtures(root, folder)
        elif mac_installed:
            cases, servers, mac_providers = installed_completion_fixtures(
                root, folder, ("python",) if mac_fence else INSTALLED_COMPLETION_LANGUAGES, fence=mac_fence,
            )
        elif android_fence:
            cases, servers, providers = installed_completion_fixtures(
                root, folder, ("python",), fence=android_fence, ascii_only=True,
            )
            installed_provider = providers["python"]
            events = Path(installed_provider["launch"])
        elif android_language:
            cases, servers, events, installed_provider = installed_member_fixture(root, folder, android_language)
        elif routed:
            cases, servers, events = routed_fixtures(root, folder)
        elif members:
            saved, servers = member_fixtures(root, members)
        elif typescript:
            path = TYPESCRIPT_PATH
            saved, servers = typescript_fixture(root, grouped)
        elif rust_python or fence_python:
            path = "book.md" if fence_python else "book.py"
            source = '''class Book:
    priceCents: int = 799

    def checkout(self, amount: int, currency: str) -> str:
        return currency

book = Book()
book
'''
            if fence_python:
                body = source.removesuffix("book\n") + "book.priceCents\n"
                source = fenced_python_source(body, fence_python)
            (root / path).write_bytes(source.encode())
            provider = Path(os.environ["HICKORY_SIMPLE_TEST_PYTHON_PROVIDER"]).resolve(strict=True)
            command = ["node", str(provider), "--stdio"]
            if draft_python:
                command = traced_provider_command(folder, "draft", command, "initialize,textDocument/didOpen")
            servers = {"python": {"command": command}}
        else:
            nested = "--nested" in sys.argv
            snippet = "--snippet" in sys.argv or nested or rust_snippet
            path = "grouped_snippet.py" if snippet_group else "nested.py" if nested else "snippet.py" if snippet else "a.py"
            source = "value = 1\nvalue = 2\n" if snippet_group else "value = 1\n"
            (root / path).write_text(source)
            events = folder / "events.jsonl"
            gate = folder / "release"
            command = [sys.executable, str(ROOT / "scripts/controlled-action-provider.py"), "python", str(events), str(gate)]
            servers = {"python": {"command": command}}
        (root / ".hick-lsp.json").write_text(json.dumps({"servers": servers}))
        environment={**os.environ,"HICKORY_STATE_DIR":str(folder/"state")};processes=[];driver=None

        def start_engine(*ui):
            engine_path = os.environ.get("HICKORY_SIMPLE_TEST_ENGINE", str(ROOT / "target/debug/examples/engine_client"))
            return fixture.start([engine_path, str(root), "window", *ui], env=environment)

        @contextmanager
        def android_engine_origin():
            engine = start_engine()
            try:
                yield fixture.origin(engine)
            finally:
                fixture.stop(engine)

        try:
            if android_routed:
                android_routed_acceptance(root, cases, events, android_engine_origin, rust=android_rust_routed,
                                          installed_provider=installed_provider, occurrence_only=android_occurrences)
                return
            with socket.socket() as reservation:reservation.bind(("127.0.0.1",0));port=reservation.getsockname()[1]
            ui=f"http://127.0.0.1:{port}"
            engine = start_engine(ui)
            processes.append(engine)
            backend = fixture.origin(engine)
            if android_draft_snippet:
                launcher = ROOT / "target/simple-android-gradle"
                launcher.parent.mkdir(exist_ok=True)
                if not launcher.is_file():
                    subprocess.run(["rustc", "--edition=2021", "scripts/simple-android-gradle.rs",
                                    "-o", str(launcher)], cwd=ROOT, check=True)
                env = {**os.environ, "HICKORY_ANDROID_DRAFT_ORIGIN": backend,
                       "HICKORY_ANDROID_DRAFT_SOURCE": source}
                args = [str(launcher), ":app:testDebugUnitTest", "--tests",
                        "com.hickorydocs.simple.CompletionAcceptanceTest.privateAgentDraftUsesProviderAndNativeHistory"]
                if build_dir := env.get("HICKORY_ANDROID_DRAFT_BUILD_DIR"):
                    args.append("-PeditorBuildDir=" + build_dir)
                if jni_dir := env.get("HICKORY_ANDROID_DRAFT_JNI_DIR"):
                    args.append("-PeditorJniDir=" + jni_dir)
                if "--offline" in sys.argv:
                    args.append("--offline")
                subprocess.run(args, cwd=ROOT, env=env, check=True, timeout=420)
                verify_agent_draft_snippet(root, draft_file, events)
                return
            if mac_draft_snippet:
                env = {**os.environ, "HICKORY_MAC_DRAFT_ENGINE": backend,
                       "HICKORY_MAC_DRAFT_SOURCE": source, "HICKORY_RUST_EDITOR": "0"}
                test = "MacCaretCompletionTests/testMountedAgentDraftCompletion"
                if bundle := env.get("HICKORY_MAC_DRAFT_TEST_BUNDLE"):
                    args = ["xcrun", "xctest", "-XCTest", "HickorySimpleTests." + test, bundle]
                else:
                    args = ["swift", "test", "--package-path", "apps/apple-simple",
                            "--scratch-path", "target/apple-simple-appkit-spm", "--filter", test]
                subprocess.run(args, cwd=ROOT, env=env, check=True, timeout=420)
                verify_agent_draft_snippet(root, draft_file, events)
                return
            if mac_routed:
                mac_routed_acceptance(root, folder, cases, events, backend, rust=mac_rust_routed, installed=mac_providers)
                return
            main_vite = (root_routed and not rust_routed) or (root_entry and not fence_rust)
            config = "vite.config.ts" if main_vite else "vite.simple.config.ts"
            mode = ["--mode", "test"] if main_vite else []
            vite = fixture.start(
                ["node", "node_modules/vite/bin/vite.js", "--config", config,
                 "--host", "127.0.0.1", "--port", str(port), "--strictPort", *mode],
                cwd=ROOT / "apps/web", env={**environment, "HICKORY_API_ORIGIN": backend},
            )
            processes.append(vite)
            page = "/" if root_routed or root_entry else "/simple.html"
            driver=fixture.BrowserDriver(fixture.origin(vite)+page, navigate=not (members or rust_snippet or rust_python or fence_python or routed))
            if draft_snippet:
                receipt = driver.act("agent-draft-snippet", source=source)
                verify_agent_draft_snippet(root, draft_file, events)
                print(json.dumps({"entry": driver.url, **receipt}, ensure_ascii=False))
                return
            if routed:
                routed_acceptance(driver, root, cases, events, rust=rust_routed)
                return
            if members:
                member_acceptance(driver, root, saved, rust="--rust-editor" in sys.argv)
                return
            if fence_python:
                draft_path = root / "conversation/draft.md"
                if draft_python:
                    draft_path.parent.mkdir()
                    draft_path.write_bytes(b"Saved document stays separate.\r\n")
                receipt = driver.act("member-and-call-completion", url=driver.url,
                                     path="conversation/draft.md" if draft_python else path,
                                     draftSource=source if draft_python else None,
                                     label="priceCents", trigger=".", prefix="pC", rust=fence_rust,
                                     revealSource=fence_python == "runnable" and not fence_rust,
                                     callParameters={"typed": "1, ", "first": "amount: int", "second": "currency: str"})
                assert (root / path).read_bytes() == source.encode()
                assert not list(root.glob("*.py"))
                if draft_python:
                    assert draft_path.read_bytes() == b"Saved document stays separate.\r\n"
                    trace = [json.loads(line)["message"] for line in (folder / "draft-provider.jsonl").read_text().splitlines()]
                    opened = [frame["params"]["textDocument"] for frame in trace if frame.get("method") == "textDocument/didOpen"]
                    assert any("class Book:" in item["text"] for item in opened), opened
                    assert all("Notebook" not in item["text"] for item in opened), opened
                    assert all(not provider_uri_path(item["uri"]).is_relative_to(root) for item in opened), opened
                print(json.dumps({"entry": driver.url, "kind": "composer" if draft_python else fence_python, "provider": "basedpyright", **receipt}))
                return
            if rust_snippet or rust_python:
                reading = driver.act("rust-provider-completion", url=driver.url, path=path, source=source, snippet=rust_snippet)
                assert (root / path).read_bytes() == source.encode()
                print(json.dumps(reading, ensure_ascii=False))
                return
            driver.act("open",path=path);driver.act("remember-editor",path=path);size=driver.act("editor-size",path=path);deadline=time.monotonic()+20
            if typescript:
                typescript_acceptance(driver, root, saved, size, grouped)
                return
            if snippet_group:
                grouped_snippet_acceptance(driver, root, path, source, size, events)
                return
            while True:
                options=driver.act("completion-open",path=path,offset=3)
                if any("python completion" in value for value in options):break
                assert time.monotonic()<deadline,options;time.sleep(.1)
            assert driver.act("editor-size",path=path)==size;assert driver.act("search-source",path=path)==source
            notice=driver.act("completion-choose",title="python completion");assert "Completion applied" in notice,notice
            after=("value + value = 1\n# imported\n" if nested else "😀 value + 😀 value = 1\n# imported\n" if snippet else "python_completed = 1\n# imported\n");caret=0 if snippet else 16;assert driver.act("search-source",path=path)==after,{"expected":after,"actual":driver.act("search-source",path=path)};assert driver.act("caret-offset",path=path)==caret,{"caret":driver.act("caret-offset",path=path)}
            if snippet:assert driver.act("selected-source-text",path=path)==("value" if nested else "😀 value")
            assert driver.act("editor-is-retained",path=path);assert driver.act("editor-size",path=path)==size;assert (root/path).read_text()==source
            driver.act("undo",path=path);assert driver.act("search-source",path=path)==source
            driver.act("redo",path=path);assert driver.act("search-source",path=path)==after,{"redo_source":driver.act("search-source",path=path)};assert driver.act("caret-offset",path=path)==caret,{"redo_caret":driver.act("caret-offset",path=path),"selected":driver.act("selected-source-text",path=path)};assert (root/path).read_text()==source
            initial_after=after
            if nested:
                options=driver.act("completion-open",path=path,offset=3);assert any("python completion" in value for value in options),options
                notice=driver.act("completion-choose",title="python completion");assert "Completion applied" in notice,notice
                after="value + value + value + value = 1\n# imported\n# imported\n";assert driver.act("search-source",path=path)==after;assert driver.act("selected-source-text",path=path)=="value"
                driver.act("undo",path=path);assert driver.act("search-source",path=path)==initial_after
                driver.act("redo",path=path);assert driver.act("search-source",path=path)==after;assert driver.act("selected-source-text",path=path)=="value"
            if snippet:
                assert driver.act("selected-source-text",path=path)==("value" if nested else "😀 value")
                driver.act("type-source-selection",path=path,text="renamed")
                typed="renamed + renamed + renamed + renamed = 1\n# imported\n# imported\n" if nested else "renamed + renamed = 1\n# imported\n";assert driver.act("search-source",path=path)==typed;assert driver.act("caret-offset",path=path)==7
                driver.act("undo",path=path);assert driver.act("search-source",path=path)==after
                driver.act("redo",path=path);assert driver.act("search-source",path=path)==typed;assert driver.act("caret-offset",path=path)==7
                driver.act("template-next",path=path);assert driver.act("caret-offset",path=path)==17
                if nested:driver.act("template-next",path=path);assert driver.act("caret-offset",path=path)==37
                assert driver.act("editor-is-retained",path=path);assert driver.act("editor-size",path=path)==size;assert (root/path).read_text()==source
                driver.act("undo",path=path);assert driver.act("search-source",path=path)==after
            if nested:driver.act("undo",path=path);assert driver.act("search-source",path=path)==initial_after
            driver.act("undo",path=path);assert driver.act("search-source",path=path)==source
            options=driver.act("completion-open",path=path,offset=2);assert any("python completion" in value for value in options),options
            driver.act("completion-pick",title="python completion");deadline=time.monotonic()+3
            while True:
                observed=[json.loads(line) for line in events.read_text().splitlines()]
                if any(item.get("slow_completion") for item in observed):break
                assert time.monotonic()<deadline,observed;time.sleep(.01)
            driver.act("completion-cancel",path=path);gate.write_text("release");deadline=time.monotonic()+3
            while True:
                observed=[json.loads(line) for line in events.read_text().splitlines()]
                if any("completion_released" in item for item in observed):break
                assert time.monotonic()<deadline,observed;time.sleep(.01)
            driver.act("completion-drain");assert driver.act("search-source",path=path)==source;assert driver.act("editor-is-retained",path=path);assert driver.act("editor-size",path=path)==size;assert (root/path).read_text()==source
            observed=[json.loads(line) for line in events.read_text().splitlines()];assert [item["completion_resolved"] for item in observed if "completion_resolved" in item]==(["python"]*3 if nested else ["python","python"]),observed
            print("PASS: native completion popup, actual lazy resolution, primary and import edits, "+("nested snippet mirrors, outer-scope return, imports and retained field history, " if nested else "expanded snippet, linked typing, menu traversal and retained field history, " if snippet else "precise caret, ")+"one undo/redo, Escape refusal of a held late reply, retained editor geometry and unchanged disk")
        finally:
            if driver:driver.close()
            for process in reversed(processes):fixture.stop(process)
if __name__=="__main__":main()
