<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain scripts/check-codegen.sh

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-44e824684c22"></a>
## `scripts/check-codegen.sh`

Related contracts: [Context protocol validates declared byte lineage before integration](../../guarantees/agent/context-protocol-validates-lineage/contract.md), [The Editor Reads A Document With The Parser The Server Uses](../../guarantees/language/the-editor-reads-with-the-parser-the-server-uses/contract.md).

This literal construction preserves embedded document syntax and exact file bytes. Its internal reasoning boundaries still need editorial review.

<storycode:entry path="scripts/check-codegen.sh" executable="true">
#!/usr/bin/env bash
# Fail if anything generated is out of date with the source it came from.
#
# Called identically by `just check-codegen`, the pre-commit hook, and CI, so
# the three can never disagree about what counts as stale — the rule in
# .instructions/pre-commit-ci-parity.md, and the reason `scripts/dist.sh`
# names this file as the pattern to follow.
#
# Pass --write to regenerate instead of checking; that is `just codegen`.
#
# Three things are generated:
#
# 1. The web and native language tables, emitted from `hick-lsp`'s routing table.
#    It exists because the two were once written down separately and drifted
#    apart in BOTH directions at once — nineteen file extensions' worth —
#    which made `hick lang` report languages as highlighted that opened as
#    grey text, and highlight languages that were routed nowhere at all.
#
# 2. The parser the editor runs: `hick-lang` compiled to WebAssembly
#    (`crates/hick-lang-wasm`), so the editor draws a document's structure
#    with the same parser `hick run` reads it with. The editor used to carry
#    a parser of its own and disagreed on rebound prefixes, verbatim
#    elements and documents about hick's own syntax. The build is
#    reproducible byte for byte on the pinned toolchain, which is what lets
#    the artifact be committed and checked like any other generated file.
#    Needs the `wasm32-unknown-unknown` target and `wasm-pack`
#    (docs/developers/developer-environment.md).
#
# 3. The context protocol Rust/Python types and packaged schema, from
#    protocols/context-v1/schema.json. This part needs only Python and rustfmt.
set -euo pipefail

cd "$(dirname "$0")/.."

langs=apps/web/src/editor/generated/languages.ts
wasm_dir=apps/web/src/editor/generated/hick-lang
write=false
[ "${1:-}" = "--write" ] && write=true

# Shared context wire schema/types are generated without compiling the workspace.
if $write; then
  python3 scripts/generate-context-protocol.py
else
  python3 scripts/generate-context-protocol.py --check
fi

# Build the parser into `dir`, leaving only the four files the app imports.
build_wasm() {
  local dir="$1"
  if ! command -v wasm-pack >/dev/null 2>&1; then
    echo "wasm-pack is not installed; it builds the editor's parser." >&2
    echo "  cargo install wasm-pack --version 0.15.0 --locked" >&2
    echo "  rustup target add wasm32-unknown-unknown" >&2
    exit 1
  fi
  # Dependency panic locations otherwise embed the builder's home directory.
  # Keep those bytes identical on macOS and Linux, including newly used itoa.
  local registry="${CARGO_HOME:-$HOME/.cargo}/registry/src"
  local compiler_flags="${RUSTFLAGS:-} --remap-path-prefix=$registry=/cargo/registry/src"
  RUSTFLAGS="$compiler_flags" wasm-pack build crates/hick-lang-wasm --target web --release \
    --out-dir "$dir" --out-name hick_lang >/dev/null 2>&1 \
    || RUSTFLAGS="$compiler_flags" wasm-pack build crates/hick-lang-wasm --target web --release \
      --out-dir "$dir" --out-name hick_lang
  rm -f "$dir/.gitignore" "$dir/package.json" "$dir/README.md"
}

tmp="$(mktemp)"
tmpdir="$(mktemp -d)"
trap 'rm -rf "$tmp" "$tmpdir"' EXIT

status=0

language_table() {
  local destination="$1"
  shift
  cargo run --locked -q -p hick-lsp --bin emit-languages -- "$@" > "$tmp"
  if $write; then
    cp "$tmp" "$destination"
    echo "wrote $destination"
  elif ! diff -u "$destination" "$tmp"; then
    echo "$destination is stale. Run just codegen and commit the result." >&2
    status=1
  fi
}

language_table "$langs"
language_table apps/apple-simple/Sources/NativeDebugExtensions.swift --swift-debug
language_table apps/android-simple/app/src/main/java/com/hickorydocs/simple/NativeDebugExtensions.kt --kotlin-debug

if $write; then
  build_wasm "$tmpdir"
  mkdir -p "$wasm_dir"
  cp "$tmpdir"/* "$wasm_dir/"
  echo "wrote $wasm_dir"
  exit 0
fi

build_wasm "$tmpdir"
if ! diff -rq "$wasm_dir" "$tmpdir"; then
  echo >&2
  echo "$wasm_dir is stale. Run \`just codegen\` and commit the result." >&2
  status=1
fi

exit "$status"
</storycode:entry>

</storycode:doc>
