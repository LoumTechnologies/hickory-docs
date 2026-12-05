<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/init.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-a329ec22d0b8"></a>
## `crates/hickory-cli/src/init.rs`

`hick init` — set up a plain local git repository for hick's
local mode.
Everything here is idempotent: running `hick init` twice produces the
same files as running it once. Managed content lives between sentinel
markers so user edits outside the blocks survive refreshes.

Related contracts: [Use the same document tools from an external coding agent](../../../../guarantees/agent/byo-agent-tool-surface/contract.md), [`.md` Documents Merge Through Hick, And A Clone That Cannot Is Told](../../../../guarantees/collaboration/hick-documents-merge-through-hick/contract.md), [A Language Server Is Found Without Being Configured](../../../../guarantees/editor-intelligence/a-language-server-is-found-without-being-configured/contract.md), [Every Claim On The Home Page Is True Of The Downloaded Binary](../../../../guarantees/landing/home-page-claims-are-true-of-the-binary/contract.md), [An Unwatched Edit Leaves Its Correspondence Behind Before It Is Committed](../../../../guarantees/lineage/an-unwatched-edit-is-repaired-not-refused/contract.md), [A Download Runs Without A Rust Toolchain](../../../../guarantees/release/a-download-runs-without-a-rust-toolchain/contract.md), [A Recording A Document Keeps Lives In The Document](../../../../guarantees/verification/a-recording-a-document-keeps-lives-in-the-document/contract.md), [The Pre-Commit Hook `hick init` Installs Names Which Outcome Blocked The Commit](../../../../guarantees/verification/the-installed-hook-names-the-outcome/contract.md).

For a declared project, `hick project install-hook` installs only the staged
consistency gate. It honors Git's effective hooks directory and preserves custom
shell hook commands, placing verification before a custom early exit. Hooks with
other interpreters are refused before editing rather than corrupted by injected
shell commands. The local Git
configuration records the running verifier's path; the shared script refuses if
that tool disappears. Unlike the broader `hick init`, this path does not configure
editors, execute cells, repair outputs or add agent instructions.

The literal construction preserves embedded document syntax. Existing unrelated
initialization logic still has the explanation gaps recorded in the narrative map.

An auditor can opt in to a single root-level cache exclusion with
`hick init --ignore-local-cache`. Git resolves the repository's private
exclude file, including in linked worktrees. The command preserves other
rules and checks whether Git already ignores the cache. Tracked cache files
and an explicit worktree rule that keeps the cache visible require the
maintainer to resolve the conflict. This setup never runs on open.

<storycode:entry path="crates/hickory-cli/src/init.rs">
//! `hick init` — set up a plain local git repository for hick's
//! local mode.
//!
//! Everything here is idempotent: running `hick init` twice produces the
//! same files as running it once. Managed content lives between sentinel
//! markers so user edits outside the blocks survive refreshes.

use std::path::{Path, PathBuf};
use std::process::Command;

use anyhow::{Context as _, Result, bail};

/// Start sentinel of the managed block in the pre-commit hook.
pub const HOOK_BLOCK_START: &str = "### HICKORY ###";
/// End sentinel of the managed block in the pre-commit hook.
pub const HOOK_BLOCK_END: &str = "### END HICKORY ###";
/// Start sentinel of the managed section in AGENTS.md.
pub const AGENTS_BLOCK_START: &str = "<!-- HICKORY -->";
/// End sentinel of the managed section in AGENTS.md.
pub const AGENTS_BLOCK_END: &str = "<!-- END HICKORY -->";

/// The managed body installed inside the pre-commit hook sentinels.
///
/// Discovers tracked `*.md` documents at commit time (so newly added docs
/// are covered without re-running `hick init`), skips cleanly when there
/// are none, and blocks the commit if `hick test` reports a failure.
///
/// The message names which of the four outcomes actually happened. "Drift"
/// used to be printed for every non-zero exit, which was wrong for two of
/// them: an unverifiable cell was never checked against anything, and a
/// failed expectation is a false claim that must NOT be regenerated away.
/// Those need different fixes, so they get different sentences.
///
/// Exit codes are ranked by number, which is the same order the CLI ranks
/// outcomes in: verified(0) < drifted(1) < unverifiable(2) < expectation(3).
const HOOK_BODY: &str = include_str!("init_hook.sh");

/// The managed body installed inside the AGENTS.md sentinels.
const AGENTS_BODY: &str = r#"## Hickory executable documents

This repository contains `.md` documents: reproducible, verifiable,
executable documents. Every example in a `.md` file actually runs, and
drift between the document and reality fails `hick test`, and misspelled
element attributes fail `hick lint` (the pre-commit hook enforces both).

### Grammar essentials

A `.md` file is Markdown with one unusual rule: **only tags carrying the
`hick:` namespace prefix are structure; every other byte is raw text** —
no escaping, no CDATA, no entities. Shell one-liners, generics, and heredocs
paste in verbatim.

- Optional root: `hick:doc`, binding `xmlns:hick` to
  `http://www.hickorydocs.com/1.0`. Prose between tags is Markdown.
- `hick:container` with `name` and `image` declares an execution container.
- `hick:exec` with `container` holds commands, run in that container.
- `hick:expect` with `match="exact"` (or `match="regex-lines"`) inside an
  exec pins the expected output; mismatch fails `hick test`.
- `hick:file` with `path` declares a generated file, written on run.
- Execution order is the dependency DAG (containers, volumes, copy/paste
  references) — not source order.

### Golden rules for coding agents

1. Edit `.md` sources; generated outputs (`hick:file` products) are
   overwritten on every run. The one exception is a change made through lineage, which maps back into the
   document byte-exactly: `hick doc edit-output` (below), or any editor
   while `hick up` is running. A generated file edited any other way loses
   the edit on the next run.
2. After editing a document, run `hick run <doc>` to regenerate outputs,
   then `hick lint <doc>` and `hick test <doc>` and fix whatever fails before committing. `hick up`
   does the regenerating half continuously while you work; it does not
   replace `hick test`.
3. Agent sessions live in `sessions/*.md` (`hick:session` documents);
   `hick ingest --from session <session>` compacts one into a clean pipeline doc.

### The document tools — prefer these over editing files by hand

`hick` exposes the same five tools its own agent uses. Use them: they
anchor on **content hashes**, so an edit against a line that changed since
you read it is refused instead of landing in the wrong place, and an edit
made through a generated output is mapped back into the document
byte-exactly.

```sh
hick doc read <doc>                       # source, each line prefixed hhhh|
hick doc read-output <doc> --path f --lineage   # a generated file + provenance
hick doc edit-output <doc> --path f --run aa12..bb34 < new.txt   # edit CODE
hick doc edit <doc> --run aa12 < new.txt        # edit STRUCTURE or PROSE
hick doc verify <doc>                     # execute for real; do this before done
```

The order that works: read the surface, edit against the hashes you just
read, verify. Code goes through `edit-output`; structure and prose go
through `edit`. A refusal from `edit-output` is routing — it names the
document location to use with `edit` instead.

If your harness speaks MCP, `hick mcp` serves the same five tools over
stdio and keeps the edit session open between calls, which is strictly
better than the per-command path. This repo's `.mcp.json` registers it.

Set `HICKORY_SESSION=sessions/<name>.md` and every tool call you make is
appended to a replayable `hick:session` document — the same artifact the
built-in agent produces. (Your own reasoning is not captured there; only
what you did to the document.)
"#;

/// Everything `hick init` did (or verified), for reporting.
#[derive(Debug, Default)]
pub struct InitReport {
    /// Path of the pre-commit hook that now contains the managed block.
    pub hook_path: PathBuf,
    /// True if the hook file was created or its managed block changed.
    pub hook_changed: bool,
    /// True if the `.hick-cache` lines were added to or changed in .gitignore.
    pub gitignore_changed: bool,
    /// True if AGENTS.md was created or its managed section changed.
    pub agents_md_changed: bool,
    /// True if `@AGENTS.md` was prepended to an existing CLAUDE.md.
    pub claude_md_changed: bool,
    /// True if `.mcp.json` was created or its `hick` entry changed.
    pub mcp_json_changed: bool,
    /// `.gitattributes` gained `*.md merge=hick`, or its managed list of
    /// generated paths changed.
    pub gitattributes_changed: bool,
    /// How many generated paths are marked in `.gitattributes`.
    pub generated_paths: usize,
    /// This clone's `merge.hick.driver` was defined or corrected. Never
    /// committed — git will not let a repository hand a clone an executable
    /// command — so every clone runs `hick init` for this half.
    pub merge_driver_changed: bool,
    /// Per language: what discovery found, or `None` if nothing is installed.
    pub language_servers: Vec<(&'static str, &'static str, Option<String>)>,
    /// What the editor half of init found, wrote, and could not write.
    pub editors: crate::editor_lsp::EditorSetup,
}

/// Run `hick init` against `dir` (any directory inside a git work tree).
pub fn run_init(dir: &Path) -> Result<InitReport> {
    let root = git_toplevel(dir)?;
    let mut report = InitReport::default();

    let hooks_dir = hooks_dir(&root)?;
    report.hook_path = hooks_dir.join("pre-commit");
    report.hook_changed = install_hook_block(&report.hook_path)?;
    // The cache is a cache: evictable, never cited, this machine's. A
    // recording a document keeps lives IN the document (`hick ingest --from
    // recording`), so nothing under `.hick-cache/` needs to travel. An init
    // from the one day (2026-09-02) that committed transcripts wrote two
    // other lines; they fold back into the one.
    report.gitignore_changed =
        remove_gitignore_line(&root.join(".gitignore"), "!.hick-cache/transcripts/")?;
    report.gitignore_changed |=
        replace_gitignore_line(&root.join(".gitignore"), ".hick-cache/*", ".hick-cache/")?;
    report.gitignore_changed |= ensure_gitignore_line(&root.join(".gitignore"), ".hick-cache/")?;
    // Sessions are the user's own record — every prompt, every tool result,
    // every file the model was shown. They are read locally (context
    // provenance derives from them) and are not for the shared repository.
    report.gitignore_changed |= ensure_gitignore_line(&root.join(".gitignore"), "sessions/")?;
    // The correspondence journal is a RECORD, not a cache — it exists because
    // what it holds cannot be recomputed once both sides are gone — so it MAY
    // be committed, and whether CI can check continuity is exactly this line
    // in `.gitignore` rather than a property of the design. The default is
    // private, matching continuity being off by default: a project that wants
    // CI to check it deletes this line.
    report.gitignore_changed |= ensure_gitignore_line(
        &root.join(".gitignore"),
        &format!("{}/", crate::continuity::JOURNAL_DIR),
    )?;
    // Merges of `.md` documents go through one path, and both halves are
    // needed: the routing (committed, so it reaches everyone) and the driver
    // definition (per clone, because git will not carry an executable
    // command). An undefined driver makes git SILENTLY fall back to its line
    // merge, which is why `hick test` and the app check for it — see
    // `crate::merge_driver`.
    report.gitattributes_changed =
        crate::merge_driver::ensure_attributes(&crate::merge_driver::attributes_path(&root))?;
    // Files a document writes get marked too. `linguist-generated=true`
    // collapses them in a pull request, and `merge=hick-generated` stops git
    // producing a conflict in derived text that no person should resolve by
    // hand — see `merge_driver::GENERATED_DRIVER`.
    let generated = generated_patterns(&root);
    report.generated_paths = generated.len();
    if crate::merge_driver::ensure_generated_attributes(
        &crate::merge_driver::attributes_path(&root),
        &generated,
    )? {
        report.gitattributes_changed = true;
    }
    report.merge_driver_changed = crate::merge_driver::ensure_driver_config(&root)?;
    if crate::merge_driver::ensure_generated_driver_config(&root)? {
        report.merge_driver_changed = true;
    }
    report.agents_md_changed = write_agents_section(&root.join("AGENTS.md"))?;
    report.claude_md_changed = ensure_claude_md_include(&root.join("CLAUDE.md"))?;
    report.mcp_json_changed = ensure_mcp_registration(&root.join(".mcp.json"))?;
    report.language_servers = discovered_language_servers(&root);
    report.editors = crate::editor_lsp::configure_editors(&root)?;

    Ok(report)
}

/// Resolve the git work-tree root for `dir`.
fn git_toplevel(dir: &Path) -> Result<PathBuf> {
    let out = Command::new("git")
        .arg("-C")
        .arg(dir)
        .args(["rev-parse", "--show-toplevel"])
        .output()
        .context("failed to run git (is git installed?)")?;
    if !out.status.success() {
        bail!(
            "{} is not inside a git repository — `hick init` sets up local git-repo mode. \
             Run `git init` first, or use a cloud workspace instead.",
            dir.display()
        );
    }
    Ok(PathBuf::from(
        String::from_utf8_lossy(&out.stdout).trim().to_string(),
    ))
}

/// Keep Hickory's operational state out of this local repository's untracked inventory.
pub fn ignore_local_cache(dir: &Path) -> Result<bool> {
    use std::io::{Read as _, Write as _};

    const CACHE: &str = ".hick-cache/";
    let root = git_toplevel(dir)?;
    let cache_path = CACHE.trim_end_matches('/');
    let git = |args: &[&str]| {
        Command::new("git")
            .arg("-C")
            .arg(&root)
            .args(args)
            .output()
            .context("failed to run git")
    };
    let cached = git(&["ls-files", "-z", "--", cache_path])?;
    if !cached.status.success() {
        bail!("Git could not check tracked Hickory cache paths.");
    }
    if !cached.stdout.is_empty() {
        bail!("Git already tracks paths in .hick-cache/. Review those paths before excluding local state.");
    }
    match std::fs::symlink_metadata(root.join(cache_path)) {
        Ok(metadata) if !metadata.is_dir() => {
            bail!("The workspace's .hick-cache path is not an ordinary directory. Review it first.");
        }
        Ok(_) => {}
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
        Err(error) => return Err(error.into()),
    }

    let check = || -> Result<bool> {
        let ignored = git(&["check-ignore", "-q", "--no-index", "--", CACHE])?;
        match ignored.status.code() {
            Some(0) => Ok(true),
            Some(1) => Ok(false),
            _ => bail!("Git could not check ignore rules for .hick-cache/."),
        }
    };
    if check()? {
        return Ok(false);
    }

    let resolved = git(&["rev-parse", "--git-path", "info/exclude"])?;
    if !resolved.status.success() {
        bail!("Git could not locate the local exclude file.");
    }
    let path = root.join(std::str::from_utf8(&resolved.stdout)?.trim_end_matches(['\r', '\n']));
    let info = path.parent().context("Git returned an invalid exclude path.")?;
    std::fs::create_dir_all(info)?;
    if std::fs::symlink_metadata(info)?.file_type().is_symlink() {
        bail!("Git's local exclude directory is a symbolic link. Review it before making changes.");
    }
    match std::fs::symlink_metadata(&path) {
        Ok(metadata) if !metadata.is_file() => {
            bail!("Git's local exclude path is not an ordinary file. Review it before making changes.");
        }
        Ok(_) => {}
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
        Err(error) => return Err(error.into()),
    }
    let mut exclude = std::fs::OpenOptions::new()
        .read(true)
        .append(true)
        .create(true)
        .open(path)?;
    fs2::FileExt::lock_exclusive(&exclude)?;
    let mut existing = Vec::new();
    exclude.read_to_end(&mut existing)?;
    let current = existing.strip_suffix(b"\n").unwrap_or(&existing);
    let added = current.rsplit(|byte| *byte == b'\n').next() != Some(b"/.hick-cache/");
    if added {
        let rule = if existing.is_empty() || existing.ends_with(b"\n") {
            b"/.hick-cache/\n".as_slice()
        } else {
            b"\n/.hick-cache/\n".as_slice()
        };
        exclude.write_all(rule)?;
        exclude.sync_all()?;
    }
    drop(exclude);
    if !check()? {
        bail!("Git still shows .hick-cache/ with the local exclude rule present. Review the worktree's .gitignore.");
    }
    Ok(added)
}

/// The directory where the pre-commit hook belongs, honouring `core.hooksPath`.
fn hooks_dir(root: &Path) -> Result<PathBuf> {
    let cfg = Command::new("git")
        .arg("-C")
        .arg(root)
        .args(["config", "--get", "core.hooksPath"])
        .output()
        .context("failed to run git")?;
    if cfg.status.success() {
        let raw = String::from_utf8_lossy(&cfg.stdout).trim().to_string();
        if !raw.is_empty() {
            let path = PathBuf::from(&raw);
            return Ok(if path.is_absolute() {
                path
            } else {
                root.join(path)
            });
        }
    }
    // `--git-path` resolves worktrees and gitdir files correctly.
    let out = Command::new("git")
        .arg("-C")
        .arg(root)
        .args(["rev-parse", "--git-path", "hooks"])
        .output()
        .context("failed to run git")?;
    let raw = String::from_utf8_lossy(&out.stdout).trim().to_string();
    let path = PathBuf::from(&raw);
    Ok(if path.is_absolute() {
        path
    } else {
        root.join(path)
    })
}

/// Create or refresh the sentinel-delimited managed block in the pre-commit
/// hook at `hook_path`. Returns true if the file changed.
fn install_hook_block(hook_path: &Path) -> Result<bool> {
    install_hook_body(hook_path, HOOK_BODY)
}

/// A project-only gate checks the candidate index without executing cells,
/// repairing files, updating the index or relying on unstaged working bytes.
/// The executable is clone-local: reinstall after moving/removing the binary.
pub fn install_project_hook(dir: &Path, entry: &str) -> Result<PathBuf> {
    hick_lang::validate_project_path(entry).map_err(anyhow::Error::msg)?;
    let root = git_toplevel(dir)?;
    let hook = hooks_dir(&root)?.join("pre-commit");
    let executable = std::env::current_exe()?;
    let status = Command::new("git")
        .arg("-C")
        .arg(&root)
        .args(["config", "--local", "hickory.projectVerifier"])
        .arg(executable)
        .status()?;
    anyhow::ensure!(status.success(), "could not configure the project verifier");
    let status = Command::new("git")
        .arg("-C")
        .arg(&root)
        .args(["config", "--local", "hickory.projectEntry", entry])
        .status()?;
    anyhow::ensure!(status.success(), "could not configure the project entry");
    install_hook_body(&hook, PROJECT_HOOK_BODY)?;
    Ok(hook)
}

// A missing tool is a refusal, never a silent bypass. Resolve it from local
// configuration so the committed script contains no machine-specific path.
const PROJECT_HOOK_BODY: &str = include_str!("project_hook.sh");

fn install_hook_body(hook_path: &Path, body: &str) -> Result<bool> {
    let block = format!("{HOOK_BLOCK_START}\n{body}\n{HOOK_BLOCK_END}\n");
    let existing = match std::fs::read_to_string(hook_path) {
        Ok(s) => Some(s),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => None,
        Err(e) => {
            return Err(e).with_context(|| format!("failed to read {}", hook_path.display()));
        }
    };

    // Managed bodies are shell commands. Refuse other hook interpreters rather
    // than corrupting a Python/Ruby hook by inserting shell into its program.
    if let Some(header) = existing
        .as_deref()
        .and_then(|s| s.lines().next())
        .and_then(|line| line.strip_prefix("#!"))
    {
        let mut words = header.split_whitespace();
        let program = words.next().unwrap_or("");
        let program = if Path::new(program).file_name().is_some_and(|n| n == "env") {
            words.find(|word| !word.starts_with('-')).unwrap_or("")
        } else {
            program
        };
        let name = Path::new(program)
            .file_name()
            .and_then(|n| n.to_str())
            .unwrap_or("");
        anyhow::ensure!(
            matches!(name, "sh" | "bash" | "dash" | "ksh" | "zsh"),
            "Cannot add shell verification to a {name} hook; preserve it behind a shell wrapper first"
        );
    }

    let new_content = match &existing {
        None => format!("#!/bin/sh\n{block}"),
        Some(content) => {
            match replace_between(content, HOOK_BLOCK_START, HOOK_BLOCK_END, &block)? {
                Some(replaced) => replaced,
                None => {
                    // Check first: a user's existing `exit 0` must not hide
                    // our gate. Preserve its shebang and remaining commands.
                    if content.starts_with("#!") {
                        let (shebang, rest) = content.split_once('\n').unwrap_or((content, ""));
                        format!("{shebang}\n{block}\n{rest}")
                    } else {
                        format!("#!/bin/sh\n{block}\n{content}")
                    }
                }
            }
        }
    };

    let changed = existing.as_deref() != Some(new_content.as_str());
    if changed {
        if let Some(parent) = hook_path.parent() {
            std::fs::create_dir_all(parent)
                .with_context(|| format!("failed to create {}", parent.display()))?;
        }
        std::fs::write(hook_path, &new_content)
            .with_context(|| format!("failed to write {}", hook_path.display()))?;
    }
    // Always ensure the hook is executable, even when content was current.
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt as _;
        let mut perms = std::fs::metadata(hook_path)?.permissions();
        if perms.mode() & 0o111 != 0o111 {
            perms.set_mode(perms.mode() | 0o755);
            std::fs::set_permissions(hook_path, perms)?;
        }
    }
    Ok(changed)
}

/// Replace the sentinel-delimited region (inclusive) in `content` with
/// `block`. Returns `Ok(None)` if no start sentinel is present, an error if
/// the block is malformed (start without end).
pub(crate) fn replace_between(
    content: &str,
    start: &str,
    end: &str,
    block: &str,
) -> Result<Option<String>> {
    let Some(start_idx) = content.find(start) else {
        return Ok(None);
    };
    let after_start = &content[start_idx..];
    let Some(end_rel) = after_start.find(end) else {
        bail!(
            "found `{start}` without a matching `{end}` — refusing to touch the file; \
             remove the stale block and re-run `hick init`"
        );
    };
    let mut end_idx = start_idx + end_rel + end.len();
    // Swallow one trailing newline so the replacement block (which ends in
    // one) does not accumulate blank lines run over run.
    if content[end_idx..].starts_with('\n') {
        end_idx += 1;
    }
    let mut out = String::with_capacity(content.len());
    out.push_str(&content[..start_idx]);
    out.push_str(block);
    out.push_str(&content[end_idx..]);
    Ok(Some(out))
}

/// Append `line` to the file if no line equals it yet. Returns true if the
/// file changed.
/// Remove an exact line, when present. Returns whether anything changed.
fn remove_gitignore_line(path: &Path, line: &str) -> Result<bool> {
    let existing = match std::fs::read_to_string(path) {
        Ok(s) => s,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(false),
        Err(e) => return Err(e).with_context(|| format!("failed to read {}", path.display())),
    };
    if !existing.lines().any(|l| l.trim() == line) {
        return Ok(false);
    }
    let kept: Vec<&str> = existing.lines().filter(|l| l.trim() != line).collect();
    let mut text = kept.join("\n");
    text.push('\n');
    std::fs::write(path, text).with_context(|| format!("failed to write {}", path.display()))?;
    Ok(true)
}

/// Replace an exact line, when present. Returns whether anything changed.
fn replace_gitignore_line(path: &Path, from: &str, to: &str) -> Result<bool> {
    let existing = match std::fs::read_to_string(path) {
        Ok(s) => s,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(false),
        Err(e) => return Err(e).with_context(|| format!("failed to read {}", path.display())),
    };
    if !existing.lines().any(|l| l.trim() == from) {
        return Ok(false);
    }
    let out: Vec<&str> = existing
        .lines()
        .map(|l| if l.trim() == from { to } else { l })
        .collect();
    let mut text = out.join("\n");
    text.push('\n');
    std::fs::write(path, text).with_context(|| format!("failed to write {}", path.display()))?;
    Ok(true)
}

fn ensure_gitignore_line(path: &Path, line: &str) -> Result<bool> {
    let existing = match std::fs::read_to_string(path) {
        Ok(s) => s,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => String::new(),
        Err(e) => return Err(e).with_context(|| format!("failed to read {}", path.display())),
    };
    if existing.lines().any(|l| l.trim() == line) {
        return Ok(false);
    }
    let mut out = existing;
    if !out.is_empty() && !out.ends_with('\n') {
        out.push('\n');
    }
    out.push_str(line);
    out.push('\n');
    std::fs::write(path, out).with_context(|| format!("failed to write {}", path.display()))?;
    Ok(true)
}

/// Create AGENTS.md, or refresh its managed section. Returns true if the
/// file changed.
fn write_agents_section(path: &Path) -> Result<bool> {
    let block = format!("{AGENTS_BLOCK_START}\n{AGENTS_BODY}{AGENTS_BLOCK_END}\n");
    let existing = match std::fs::read_to_string(path) {
        Ok(s) => Some(s),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => None,
        Err(e) => return Err(e).with_context(|| format!("failed to read {}", path.display())),
    };
    let new_content = match &existing {
        None => block,
        Some(content) => {
            match replace_between(content, AGENTS_BLOCK_START, AGENTS_BLOCK_END, &block)? {
                Some(replaced) => replaced,
                None => {
                    let mut s = content.clone();
                    if !s.ends_with('\n') {
                        s.push('\n');
                    }
                    s.push('\n');
                    s.push_str(&block);
                    s
                }
            }
        }
    };
    let changed = existing.as_deref() != Some(new_content.as_str());
    if changed {
        std::fs::write(path, &new_content)
            .with_context(|| format!("failed to write {}", path.display()))?;
    }
    Ok(changed)
}

/// If CLAUDE.md exists and does not reference `@AGENTS.md`, prepend the
/// include so Claude Code picks up the managed section. Returns true if the
/// file changed. A missing CLAUDE.md is left missing (Claude Code reads
/// AGENTS.md natively).
fn ensure_claude_md_include(path: &Path) -> Result<bool> {
    let existing = match std::fs::read_to_string(path) {
        Ok(s) => s,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(false),
        Err(e) => return Err(e).with_context(|| format!("failed to read {}", path.display())),
    };
    if existing.contains("@AGENTS.md") {
        return Ok(false);
    }
    let new_content = format!("@AGENTS.md\n\n{existing}");
    std::fs::write(path, new_content)
        .with_context(|| format!("failed to write {}", path.display()))?;
    Ok(true)
}

/// Register `hick mcp` in the project's `.mcp.json`.
///
/// `.mcp.json` is the project-scoped MCP configuration Claude Code reads (and
/// which several other MCP clients accept). It is checked in, so registering
/// it once covers everyone who clones the repo rather than every developer
/// configuring their own harness by hand.
///
/// Only the `hick` entry is managed. Another server already listed there
/// belongs to whoever put it there, and an init that clobbered it would make
/// re-running `hick init` a destructive act — which it must never be.
///
/// Harnesses that keep MCP configuration elsewhere (Codex and Grok CLI read
/// their own global config files) are covered by the printed instructions in
/// [`print_init_report`] rather than by writing files this tool has no
/// business guessing the shape of.
fn ensure_mcp_registration(path: &Path) -> Result<bool> {
    use serde_json::{Map, Value, json};

    let managed = json!({
        "command": "hick",
        "args": ["mcp"],
    });

    let existing = match std::fs::read_to_string(path) {
        Ok(s) => Some(s),
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => None,
        Err(e) => return Err(e).with_context(|| format!("failed to read {}", path.display())),
    };

    let mut root: Value = match &existing {
        None => json!({ "mcpServers": {} }),
        Some(content) => serde_json::from_str(content).with_context(|| {
            format!(
                "{} is not valid JSON — fix or remove it, then re-run `hick init` \
                 (it will not overwrite a file it cannot understand)",
                path.display()
            )
        })?,
    };
    if !root.is_object() {
        bail!(
            "{} does not contain a JSON object; refusing to overwrite it",
            path.display()
        );
    }
    let obj = root.as_object_mut().expect("checked above");
    let servers = obj
        .entry("mcpServers")
        .or_insert_with(|| Value::Object(Map::new()));
    if !servers.is_object() {
        bail!(
            "{}: \"mcpServers\" is not an object; refusing to overwrite it",
            path.display()
        );
    }
    let servers = servers.as_object_mut().expect("checked above");
    if servers.get("hick") == Some(&managed) {
        return Ok(false);
    }
    servers.insert("hick".to_string(), managed);

    let rendered = format!("{}\n", serde_json::to_string_pretty(&root)?);
    let changed = existing.as_deref() != Some(rendered.as_str());
    if changed {
        std::fs::write(path, &rendered)
            .with_context(|| format!("failed to write {}", path.display()))?;
    }
    Ok(changed)
}

/// Every path this project's documents generate, as `.gitattributes`
/// patterns.
///
/// Derived by reading each document's declared outputs — never by weaving,
/// which would run nothing but would cost a full parse of every document to
/// answer a question about file names. A volume's output is a directory, so
/// it becomes `dir/**`: the files inside are named by the program that wrote
/// them, not by the document, and there is nothing else to match them with.
fn generated_patterns(root: &Path) -> Vec<String> {
    let mut out = Vec::new();
    for entry in ignore::WalkBuilder::new(root).build().flatten() {
        let path = entry.path();
        if path.extension().is_none_or(|e| e != "md") {
            continue;
        }
        let Ok(rel) = path.strip_prefix(root) else {
            continue;
        };
        let rel = rel.display().to_string().replace('\\', "/");
        let Ok(source) = std::fs::read_to_string(path) else {
            continue;
        };
        for declared in crate::serve::api::declared_outputs(&rel, &source) {
            out.push(match declared.strip_suffix('/') {
                Some(dir) => format!("{dir}/**"),
                None => declared,
            });
        }
    }
    out.sort();
    out.dedup();
    out
}

/// The languages a `hick:file` block most often holds, for the report.
///
/// Reported rather than required: a document runs and checks fine with no
/// language server at all. What is worth telling somebody is which languages
/// will light up in an editor and which will not — and that answer comes from
/// discovery, not from a fixed list of binaries, because a server pinned in a
/// project or installed somewhere off `PATH` counts just as much.
const REPORTED_LANGUAGES: &[(&str, &str)] = &[
    ("rust", "Rust"),
    ("python", "Python"),
    ("typescript", "TypeScript/JavaScript"),
    ("csharp", "C#"),
    ("fsharp", "F#"),
    ("vb", "Visual Basic"),
    ("go", "Go"),
    ("java", "Java"),
    ("json", "JSON"),
    ("yaml", "YAML"),
];

/// What discovery finds for each reported language, in this project.
fn discovered_language_servers(root: &Path) -> Vec<(&'static str, &'static str, Option<String>)> {
    REPORTED_LANGUAGES
        .iter()
        .map(|(language, label)| {
            let found = hick_lsp::discovery::discover(language, root)
                .map(|d| format!("{} ({})", d.command.join(" "), d.origin));
            (*language, *label, found)
        })
        .collect()
}

/// Print the human-readable summary for an [`InitReport`].
pub fn print_init_report(report: &InitReport) {
    let describe = |changed: bool| if changed { "updated" } else { "ok" };
    eprintln!(
        "pre-commit hook ({}): {}",
        report.hook_path.display(),
        describe(report.hook_changed)
    );
    eprintln!(
        ".gitignore (.hick-cache/, sessions/, .hick-journal/): {}",
        describe(report.gitignore_changed)
    );
    eprintln!(
        ".gitattributes ({}): {}",
        crate::merge_driver::ATTRIBUTES_LINE,
        describe(report.gitattributes_changed)
    );
    eprintln!(
        "  and {} generated path(s) marked `{}`",
        report.generated_paths,
        crate::merge_driver::GENERATED_ATTRS
    );
    if report.generated_paths > 0 {
        eprintln!(
            "  A file a document writes is not merged: the merge belongs in the document, \n                        and the output follows from running it. Re-run `hick init` after adding a \n                        document, or the new one merges the old way."
        );
    }
    eprintln!(
        "merge.hick.driver (this clone only): {}",
        describe(report.merge_driver_changed)
    );
    // Said plainly, because the consequence of not knowing it is silent: a
    // clone that never runs `hick init` merges `.md` files with git's line
    // merge and is told nothing.
    eprintln!(
        "  The routing above is committed; the driver definition is not — git 
         \x20 will not let a repository hand a clone an executable command. Every 
         \x20 clone runs `hick init` once. `hick test` reports it if one has not."
    );
    eprintln!(
        "AGENTS.md managed section: {}",
        describe(report.agents_md_changed)
    );
    eprintln!(
        "CLAUDE.md @AGENTS.md include: {}",
        describe(report.claude_md_changed)
    );
    eprintln!(
        ".mcp.json (hick server): {}",
        describe(report.mcp_json_changed)
    );
    // Named rather than implied: a user whose harness is not the one we can
    // configure from here should not have to discover that by finding the
    // tools missing.
    eprintln!(
        "  Claude Code picks this up from the repo. For a harness that keeps MCP config \n\
         \x20 elsewhere (Codex, Grok CLI), add a server named `hick` running `hick mcp`, \n\
         \x20 or skip MCP entirely — `hick doc read|read-output|edit|edit-output|verify` \n\
         \x20 gives the same tools to anything that can run a command."
    );
    print_editor_report(&report.editors);

    // Discovery, not configuration: this says what will actually be used, so
    // nobody has to wonder whether a setting took effect.
    let found: Vec<_> = report
        .language_servers
        .iter()
        .filter(|(_, _, command)| command.is_some())
        .collect();
    if found.is_empty() {
        eprintln!(
            "language servers: none found. Documents still run and `hick test` still \n\
             \x20 checks them; you just get no in-editor diagnostics until one is installed."
        );
    } else {
        eprintln!("language servers (found automatically — nothing to configure):");
        for (_, label, command) in found {
            eprintln!("  {label}: {}", command.as_deref().unwrap_or(""));
        }
    }
    let missing: Vec<&str> = report
        .language_servers
        .iter()
        .filter(|(_, _, command)| command.is_none())
        .map(|(_, label, _)| *label)
        .collect();
    if !missing.is_empty() {
        eprintln!(
            "  not installed: {} — non-fatal, and nothing to configure if you add one later.",
            missing.join(", ")
        );
    }
}

/// Print the editor-integration half of an [`InitReport`].
fn print_editor_report(setup: &crate::editor_lsp::EditorSetup) {
    if setup.adopted.is_empty() {
        eprintln!(".hick-lsp.json (child language servers): none to adopt");
    } else {
        eprintln!(
            ".hick-lsp.json (child language servers): {}",
            if setup.hick_lsp_json_changed {
                "updated"
            } else {
                "ok"
            }
        );
        for server in &setup.adopted {
            eprintln!(
                "  {} → {} (from {})",
                server.language,
                server.command.join(" "),
                server.source
            );
        }
        eprintln!(
            "  Code inside hick:file blocks is now checked by the same servers as the \n\
             \x20 files it generates. Edit .hick-lsp.json to change one; `hick init` \n\
             \x20 never overwrites an entry that is already there."
        );
    }

    if setup.editors.is_empty() {
        eprintln!("editors: none detected (nothing to configure)");
    }
    for outcome in &setup.editors {
        match (&outcome.wrote, outcome.changed) {
            (Some(path), true) => eprintln!("{} ({}): updated", outcome.editor, path),
            (Some(path), false) => eprintln!("{} ({}): ok", outcome.editor, path),
            (None, _) => eprintln!("{}: detected", outcome.editor),
        }
        if let Some(manual) = &outcome.manual {
            eprintln!("  {manual}");
        }
    }

    if !setup.editors.is_empty() && !setup.hick_lsp_on_path {
        eprintln!(
            "warning: `hick-lsp` is not on your PATH, so the editor configuration above \n\
             \x20 will not start anything. It ships in the same release archive as \n\
             \x20 `hick` — re-run the installer, or `cargo install --path \n\
             \x20 crates/hick-lsp` from a checkout."
        );
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn git(dir: &Path, args: &[&str]) {
        let out = Command::new("git")
            .arg("-C")
            .arg(dir)
            .args(args)
            .output()
            .unwrap();
        assert!(out.status.success(), "git {args:?} failed: {out:?}");
    }

    fn init_repo() -> tempfile::TempDir {
        let dir = tempfile::tempdir().unwrap();
        git(dir.path(), &["init", "-q"]);
        dir
    }

    #[test]
    fn local_cache_exclusion_preserves_worktree_inventory_and_other_rules() {
        let repo = init_repo();
        let root = repo.path();
        std::fs::write(root.join(".gitignore"), "*.tmp\n").unwrap();
        git(root, &["add", ".gitignore"]);
        git(root, &["-c", "user.name=Audit", "-c", "user.email=audit@example.test",
            "-c", "commit.gpgSign=false", "commit", "-qm", "Initial worktree"]);
        let checkout = tempfile::tempdir().unwrap();
        let checkout = checkout.path().join("review");
        git(root, &["worktree", "add", "--detach", checkout.to_str().unwrap()]);
        let exclude = root.join(".git/info/exclude");
        std::fs::write(&exclude, b"# keep this comment\r\n/private/").unwrap();
        let status = || Command::new("git").arg("-C").arg(&checkout)
            .args(["status", "--porcelain"]).output().unwrap().stdout;
        let baseline = status();
        let search = checkout.join(".hick-cache/search");
        std::fs::create_dir_all(&search).unwrap();
        std::fs::write(search.join("index.json"), "{}").unwrap();
        assert_ne!(status(), baseline);
        assert!(ignore_local_cache(&checkout).unwrap());
        assert!(!ignore_local_cache(&checkout).unwrap());
        assert_eq!(status(), baseline);
        assert_eq!(std::fs::read(&exclude).unwrap(), b"# keep this comment\r\n/private/\n/.hick-cache/\n");
        assert_eq!(std::fs::read_to_string(checkout.join(".gitignore")).unwrap(), "*.tmp\n");
        assert!(search.join("index.json").exists());
    }

    #[test]
    fn local_cache_exclusion_respects_tracked_paths_and_worktree_precedence() {
        let repo = init_repo();
        let root = repo.path();
        let exclude = root.join(".git/info/exclude");
        let before = std::fs::read(&exclude).unwrap();
        let search = root.join(".hick-cache/search");
        std::fs::create_dir_all(&search).unwrap();
        std::fs::write(search.join("index.json"), "{}").unwrap();
        git(root, &["add", "-f", "--", ".hick-cache/search/index.json"]);
        assert!(ignore_local_cache(root).unwrap_err().to_string().contains("already tracks"));
        assert_eq!(std::fs::read(&exclude).unwrap(), before);

        git(root, &["rm", "--cached", "--", ".hick-cache/search/index.json"]);
        let worktree_rule = "!/.hick-cache/\n";
        std::fs::write(root.join(".gitignore"), worktree_rule).unwrap();
        let conflict = ignore_local_cache(root).unwrap_err().to_string();
        assert!(conflict.contains("local exclude rule present"), "{conflict}");
        let with_rule = std::fs::read(&exclude).unwrap();
        assert!(with_rule.ends_with(b"/.hick-cache/\n"));
        assert!(ignore_local_cache(root).is_err());
        assert_eq!(std::fs::read(exclude).unwrap(), with_rule);
        assert_eq!(std::fs::read_to_string(root.join(".gitignore")).unwrap(), worktree_rule);
    }

    #[test]
    fn init_is_idempotent() {
        let repo = init_repo();
        let first = run_init(repo.path()).unwrap();
        assert!(first.hook_changed);
        assert!(first.gitignore_changed);
        assert!(first.agents_md_changed);
        let hook = std::fs::read_to_string(&first.hook_path).unwrap();
        let gitignore = std::fs::read_to_string(repo.path().join(".gitignore")).unwrap();
        let agents = std::fs::read_to_string(repo.path().join("AGENTS.md")).unwrap();

        let second = run_init(repo.path()).unwrap();
        assert!(!second.hook_changed);
        assert!(!second.gitignore_changed);
        assert!(!second.agents_md_changed);
        assert!(!second.claude_md_changed);
        assert_eq!(hook, std::fs::read_to_string(&second.hook_path).unwrap());
        assert_eq!(
            gitignore,
            std::fs::read_to_string(repo.path().join(".gitignore")).unwrap()
        );
        assert_eq!(
            agents,
            std::fs::read_to_string(repo.path().join("AGENTS.md")).unwrap()
        );
    }

    #[test]
    fn hook_block_appends_to_existing_hook_and_refreshes_in_place() {
        let repo = init_repo();
        let hooks = super::hooks_dir(&repo.path().canonicalize().unwrap()).unwrap();
        std::fs::create_dir_all(&hooks).unwrap();
        let hook_path = hooks.join("pre-commit");
        std::fs::write(&hook_path, "#!/bin/sh\necho user hook\n").unwrap();

        run_init(repo.path()).unwrap();
        let content = std::fs::read_to_string(&hook_path).unwrap();
        assert!(content.starts_with("#!/bin/sh\necho user hook\n"));
        assert_eq!(content.matches(HOOK_BLOCK_START).count(), 1);
        assert_eq!(content.matches(HOOK_BLOCK_END).count(), 1);

        // Tamper inside the block; re-init must restore it without
        // duplicating and without touching the user's line.
        let tampered = content.replace("hick test", "hick tset");
        std::fs::write(&hook_path, tampered).unwrap();
        run_init(repo.path()).unwrap();
        let refreshed = std::fs::read_to_string(&hook_path).unwrap();
        assert_eq!(content, refreshed);
    }

    /// Unix only: Windows has no executable bit, so there is nothing here to
    /// assert. Gating the whole test rather than its body, because the inner
    /// `cfg` left `report` bound and unused on Windows — which `-D warnings`
    /// rejects.
    #[cfg(unix)]
    #[test]
    fn hook_is_executable() {
        use std::os::unix::fs::PermissionsExt as _;
        let repo = init_repo();
        let report = run_init(repo.path()).unwrap();
        let mode = std::fs::metadata(&report.hook_path)
            .unwrap()
            .permissions()
            .mode();
        assert_eq!(mode & 0o111, 0o111, "hook not executable: {mode:o}");
    }

    #[test]
    fn respects_core_hooks_path() {
        let repo = init_repo();
        git(repo.path(), &["config", "core.hooksPath", ".githooks"]);
        let report = run_init(repo.path()).unwrap();
        assert!(report.hook_path.ends_with(".githooks/pre-commit"));
        assert!(report.hook_path.exists());
    }

    #[test]
    fn gitignore_line_added_once_and_preserved() {
        let repo = init_repo();
        std::fs::write(repo.path().join(".gitignore"), "target/\n").unwrap();
        run_init(repo.path()).unwrap();
        run_init(repo.path()).unwrap();
        let content = std::fs::read_to_string(repo.path().join(".gitignore")).unwrap();
        // The user's own line first and unchanged, then ours, each exactly
        // once however many times init runs. `.hick-journal/` is the
        // correspondence journal — a RECORD rather than a cache, so it MAY be
        // committed, and this line is the only thing deciding whether CI can
        // check continuity. The default is private, matching continuity being
        // off by default; a project deletes the line to opt in.
        assert_eq!(
            content,
            "target/\n.hick-cache/\nsessions/\n.hick-journal/\n"
        );
    }

    /// Protects docs/guarantees/verification/a-recording-a-document-keeps-lives-in-the-document.md
    #[test]
    fn the_one_day_of_committed_transcripts_folds_back_into_the_cache_line() {
        let repo = init_repo();
        std::fs::write(
            repo.path().join(".gitignore"),
            "target/\n.hick-cache/*\n!.hick-cache/transcripts/\n",
        )
        .unwrap();
        run_init(repo.path()).unwrap();
        let content = std::fs::read_to_string(repo.path().join(".gitignore")).unwrap();
        assert_eq!(
            content,
            "target/\n.hick-cache/\nsessions/\n.hick-journal/\n"
        );
    }

    #[test]
    fn claude_md_prepended_only_when_present_and_missing_include() {
        let repo = init_repo();
        // No CLAUDE.md: nothing created.
        let report = run_init(repo.path()).unwrap();
        assert!(!report.claude_md_changed);
        assert!(!repo.path().join("CLAUDE.md").exists());

        // CLAUDE.md without the include: prepended once.
        std::fs::write(repo.path().join("CLAUDE.md"), "# Project notes\n").unwrap();
        let report = run_init(repo.path()).unwrap();
        assert!(report.claude_md_changed);
        let content = std::fs::read_to_string(repo.path().join("CLAUDE.md")).unwrap();
        assert_eq!(content, "@AGENTS.md\n\n# Project notes\n");

        // Already present: untouched.
        let report = run_init(repo.path()).unwrap();
        assert!(!report.claude_md_changed);
    }

    #[test]
    fn agents_md_section_appended_to_existing_and_refreshed() {
        let repo = init_repo();
        std::fs::write(
            repo.path().join("AGENTS.md"),
            "# My repo\n\nHand-written.\n",
        )
        .unwrap();
        run_init(repo.path()).unwrap();
        let content = std::fs::read_to_string(repo.path().join("AGENTS.md")).unwrap();
        assert!(content.starts_with("# My repo\n\nHand-written.\n"));
        assert_eq!(content.matches(AGENTS_BLOCK_START).count(), 1);
        run_init(repo.path()).unwrap();
        assert_eq!(
            content,
            std::fs::read_to_string(repo.path().join("AGENTS.md")).unwrap()
        );
    }

    /// Every language `hick lsp install` can fetch must appear in the report
    /// `hick init` prints.
    ///
    /// This table drifted once already, in exactly the way
    /// `hick_lsp::lang_detect` did: C# support landed — catalogue, installer,
    /// discovery candidates, a DAP adapter and a real debug session — and this
    /// hand-maintained parallel list never gained the row, so `hick init` in a
    /// C# project reported on Go and YAML and stayed silent about the one
    /// language that project is written in. Deriving the assertion from the
    /// catalogue is what stops the next language landing the same way.
    #[test]
    fn every_installable_language_server_is_reported_by_init() {
        for installer in crate::lsp_install::CATALOGUE.installers {
            assert!(
                super::REPORTED_LANGUAGES
                    .iter()
                    .any(|(language, _)| *language == installer.language),
                "`hick lsp install {}` can fetch a server, but `hick init` never \
                 mentions the language — add it to REPORTED_LANGUAGES",
                installer.language
            );
        }
    }

    #[test]
    fn init_outside_git_repo_fails() {
        let dir = tempfile::tempdir().unwrap();
        // Guard against the tempdir living under some enclosing repo.
        let err = match run_init(&dir.path().join("definitely-not-a-repo")) {
            Err(e) => e,
            Ok(_) => {
                // tempdir may itself be inside a repo on exotic setups; skip.
                return;
            }
        };
        assert!(err.to_string().contains("not inside a git repository"));
    }
}
</storycode:entry>

</storycode:doc>
