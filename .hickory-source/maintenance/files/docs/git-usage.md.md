<doc:doc xmlns:doc="http://www.hickorydocs.com/1.0">
# Document how Hickory extends Git

Update this entry when Git gains a project-specific workflow or limitation
that should inform a future version-control design.

<doc:entry path="docs/git-usage.md">
# Git in Hickory Docs

## Features Hickory adds

- Files and source tabs show uncommitted Git changes, unsaved editor drafts
  and reported problems as three independent signals.
- File → Commit opens a staged-file checklist with separate staged and
  working-tree diffs, an editable message, amend, commit and push. AI drafts
  summarize the staged patch using the Agent's credentials and provider.
- Project verification reads the staged literate source and staged outputs
  together. It checks paths, bytes, types and modes without regenerating files.
- Repository review exposes immutable commit readings, saved-file history,
  attribution and conflict stages. Literate readings map generated changes
  back to the authored source. Hickory's publication floor protects shared
  commits from in-app rewriting.
- This repository's post-commit hook can start detached local checks.
  `just checks-status` shows their result for HEAD and the latest local run.

## Friction

- A literate source edit and its regenerated outputs need to be staged
  together. Ordinary Git index entries have no way to express that dependency.
- Git stores the index on disk separately from editor drafts. One file can
  have a staged version, a different saved version and an unsaved draft.
- Git does not activate a tracked hooks directory in a new checkout.
  `just literate-bootstrap` installs the local hook configuration. After
  switching revisions, `just literate-sync` reconciles the local journal.
- A subfolder can show its changed paths, while a commit may include files
  from anywhere in the repository. Open the root to review the complete index.
- Git commits and pushes are separate operations. A failed push can leave a
  valid local commit that still needs publication.
</doc:entry>
</doc:doc>
