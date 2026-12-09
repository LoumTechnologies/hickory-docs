<maintain:doc xmlns:maintain="http://www.hickorydocs.com/1.0">
# Inventory Hickory's Git workflow

For the maintainer evaluating what a replacement VCS would need to support.
This entry publishes the inventory at `docs/git-usage.md`. The linked
implementations and workflow guides carry the operational detail.

<maintain:entry path="docs/git-usage.md">
# What Hickory Docs adds to Git

Hickory keeps literate source and buildable output in the same commit, moves
work in progress between development machines, and uses Git revisions to
drive checks, previews, and releases. Each item records the workflow and the
extra work Git leaves to Hickory or the maintainer.

## Source and generated files

- **Commit literate source and its woven or entangled output together.**
  A clone contains ordinary files that Cargo and other tools can use
  immediately. Editing a source page without regenerating leaves stale output.
  A formatter, IDE, or agent can take the opposite route and change an output
  without carrying the change back to the owning Markdown. One logical change
  can show up twice in a diff or cause conflicts in both forms. Resolve changes
  in the source, regenerate, and stage the matching files as a unit.
  [Project entry](../project.md) · [Maintainer workflow](developers/literate-workflow.md)
- **Journal edits made directly to generated files.** Hickory records the
  last agreeing source and output in an ignored local journal, captures
  external output edits, and holds generation until pending edits are
  resolved. A pull or revision switch can update both tracked forms while
  leaving the journal at the old revision. Run `just literate-sync` before
  editing. It adopts the checkout only when reconstruction agrees with disk
  and keeps capture history. The journal travels separately from Git history.
  [Capture and synchronization workflow](developers/literate-workflow.md)
- **Generate code from existing code and retain the result in literate
  source.** For example, a TypeScript code model reads the API route
  declarations and generates browser adapters. The repo keeps both the
  generator's recorded result and the materialized adapter. Offline
  reconstruction can reproduce an old recording perfectly while the current
  routes or generator disagree with it. Refresh the recording, materialize
  again, and rerun the model-based check. It catches stale recordings and
  hand-edited adapter output.
  [API adapter workflow](developers/literate-workflow.md#regenerate-the-api-adapters)
- **Commit other reproducible build products.** Language lookup tables come
  from the LSP routing table, Rust and Python protocol types come from a
  shared schema, and the browser editor ships a compiled parser and its
  bindings. CI rebuilds and compares these products. The WASM build even
  remaps compiler dependency paths so a machine's Cargo directory does not
  change the committed bytes. Git attributes separately preserve exact line
  endings for the captured Blazor scaffold.
  [Code generation check](../scripts/check-codegen.sh) · [Git attributes](../.gitattributes)
- **Keep construction and ownership records with the files.** A new
  maintained output needs a reachable construction and a constructor-map
  entry. Named source fragments also need ownership records. Adding the file
  to Git alone leaves an incomplete project, even when the file builds.
  [Ownership audit](../hickory-dogfood/tools/behavior.py) · [Maintainer workflow](developers/literate-workflow.md)

## Project creation

- **Offer Git initialization with new projects.** Standalone scaffolders can
  initialize an opted-in project in its own folder. Connected scaffolders
  record the command and generated tree as a recipe commit, so they require a
  containing repository and can initialize the parent folder with approval.
  Git initialization and project creation can fail independently. Hickory checks
  for an existing repository before initializing, including linked worktrees
  where Git stores a pointer file instead of a directory.
  [Scaffolding workflow](../.hickory-source/frontends/project-scaffolding.md)

## Candidate commits, builds, and releases

- **Verify the exact staged tree before Git accepts it.** The pre-commit hook
  reconstructs from the index and compares staged output paths, bytes, file
  kinds, and executable bits. A correct working tree can still produce a bad
  candidate commit when only half of a paired change is staged. A fresh clone
  has the hook files but needs `just literate-bootstrap` to activate them and
  set the local entry and absolute verifier path. A moved or removed
  verifier can block commits until bootstrap repairs that configuration. CI
  checks agreement again.
  [Pre-commit hook](../.githooks/pre-commit) · [Literate CI job](../.github/workflows/ci.yml)
- **Build uncommitted work across the dev fleet.** We transfer in-progress
  repository state to another development machine so it can run the compile
  steps for that host without a checkpoint commit. Push and pull move Git
  history. The transfer also needs the edits that the build depends on,
  including both literate source and generated files when they changed
  together. A build of transferred edits needs to identify its input
  separately from the base commit. The transfer tool and its treatment of
  staged, untracked, and ignored files are unverified in this inventory.
- **Run detached checks with revision-specific results.** A post-commit hook
  hands off work and returns promptly. The default local runner uses a
  disposable detached worktree for a clean revision and records the result
  by commit. It inspects the checkout when the runner starts. A dirty run
  uses live files and has no commit verdict. The optional local-ci hook mode
  captures the exact commit before detaching and submits its exported tree.
  An isolated build can still hold the shared Cargo target lock and delay
  an interactive build. Use `just checks-status` for the default runner or
  `just checks-provider-status` for local-ci.
  [Post-commit hook](../.githooks/post-commit) · [Checks guide](developers/checks.md)
- **Keep some check definitions and evidence with the literate source.**
  The literate CI pilot materializes definitions authored beside their
  implementation and selects checks by stable IDs. It records the tested
  revision for clean runs and leaves it unset for dirty runs. A receipt can
  be published as a standalone viewer with selected source and logs.
  [Literate CI workflow](developers/literate-workflow.md#try-the-literate-ci-pilot)
- **Use worktree revisions as development events and build labels.**
  `just dev` rebuilds and relaunches when that worktree's HEAD changes,
  including on amend. The macOS Codex Stop hook can also refresh a preview
  from the turn's linked or dirty worktree before it has a new commit.
  Development binaries carry a commit and dirty marker, which help diagnose
  whether a different Hickory version produced different woven bytes.
  [Development workflow](developers/developer-environment.md) · [Build stamp](../crates/hickory-cli/build.rs)
- **Publish by commit and channel.** A push to `master` builds an unstable
  release named for the CI run and commit. The rolling `unstable` release
  points installers to a completed build. A manual stable release pins a
  version tag to the selected commit and builds signed installers. The release
  workflows manage the build identity and channel pointer in addition to tags.
  [Unstable release](../.github/workflows/unstable-release.yml) · [Stable release](../.github/workflows/stable-release.yml)

## Git behavior Hickory implements in the editor

These product features rely on Git history, worktrees, or local configuration.

- **Distinguish unsaved, saved, and staged changes in the workspace.**
  Files and source tabs show uncommitted Git changes, unsaved editor drafts
  and reported problems independently. Git's index is separate from editor
  drafts: a file can have a staged version, different saved bytes and an
  unsaved draft simultaneously.
- **Review and commit the whole repository from the editor.** File → Commit
  opens a staged-file checklist with separate staged and working-tree diffs,
  an editable message, amend, commit and push. AI drafts summarize the staged
  patch using the Agent's credentials and provider. A subfolder can show its
  changed paths, but a commit may include files anywhere in the repository;
  open the root to review the complete index. Commit and push are separate:
  a failed push can leave a valid local commit awaiting publication.
- **Read history and conflicts through literate source.** Repository review
  exposes immutable commit readings, saved-file history, attribution and
  conflict stages. Literate readings map generated changes back to the
  authored source. The publication floor protects shared commits from in-app
  rewriting.
- **Custom merge drivers.** The tracked attributes name a Markdown driver
  which does a text merge with a parse check, and a generated-file driver
  which keeps the current side so the output can be regenerated from the
  resolved source. Only the listed output paths get that generated-file
  behavior. Driver commands live in local Git configuration, and Git can
  silently fall back to its ordinary merge if the definitions are missing.
  The attributes are present in this repo. The inspected clone had neither
  driver configured.
  [Git attributes](../.gitattributes) · [Driver implementation](../crates/hickory-cli/src/merge_driver.rs)
- **Record executable recipes in commit history.** Hickory can store a
  scaffold or generation command and its output subtree hash in commit
  trailers. Replay runs from a detached checkout and assembles a new commit
  through a temporary index. The history editor uses a publication boundary
  to distinguish draft commits it can rebase from published commits it must
  preserve. Replay and provenance depend on retaining the command, output
  identity, and ancestry together.
  [Recipe implementation](../crates/hickory-cli/src/recipe.rs) · [History editing contract](../.hickory-source/guarantees/lenses/the-past-is-edited-by-rebase-above-the-floor/contract.md)
- **Treat linked worktrees as independent live sources.** The merged view
  aligns versions of a file from actual worktrees, including their local
  edits. Visual bisect uses a private search worktree and a separate detached
  inspection worktree per candidate, allowing earlier candidates and the
  active checkout to stay open at their own states. This requires multiple
  independent working trees and indexes sharing one history.
  [Merged view implementation](../crates/hickory-cli/src/serve/merged.rs) · [Bisect contract](../.hickory-source/guarantees/git/bisect-keeps-candidates-isolated/contract.md)
</maintain:entry>
</maintain:doc>
