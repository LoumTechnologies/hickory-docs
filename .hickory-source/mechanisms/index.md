<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Complete the implementation by layer

For engineers extending a component after following the [construction story](../../project.md).

The opening chapters bring the workspace, core evaluator, scaffold ingestion,
editors and persistence into a useful reading order. This reference includes the
remaining maintained modules by their role in that system. A component index
links directly to its code owners and tests; files already included by an opening
chapter retain their links here without a second construction.

The [explanation ledger](../../hickory-dogfood/narrative-map.json) still records
unresolved rationale. Neither a layer assignment nor an include establishes a
product guarantee. Use the related current contracts when changing behavior.

## Parse and construct the document

The language is shared across hosts. Conditional construction, reusable handlers and reactive flow support the core project model.

- [crates/hick-lang](crates/hick-lang/index.md)
<storycode:include file="crates/hick-lang/index.md" />

- [crates/hick-lang-wasm](crates/hick-lang-wasm/index.md)
<storycode:include file="crates/hick-lang-wasm/index.md" />

- [crates/hick-xml](crates/hick-xml/index.md)
<storycode:include file="crates/hick-xml/index.md" />

- [crates/hick-blocks](crates/hick-blocks/index.md)
<storycode:include file="crates/hick-blocks/index.md" />

- [crates/hick-handlers](crates/hick-handlers/index.md)
<storycode:include file="crates/hick-handlers/index.md" />

- [crates/hick-feature](crates/hick-feature/index.md)
<storycode:include file="crates/hick-feature/index.md" />

- [crates/hick-condition](crates/hick-condition/index.md)
<storycode:include file="crates/hick-condition/index.md" />

- [crates/hick-case](crates/hick-case/index.md)
<storycode:include file="crates/hick-case/index.md" />

- [crates/hick-flow](crates/hick-flow/index.md)
<storycode:include file="crates/hick-flow/index.md" />

- [crates/hick-exec](crates/hick-exec/index.md)
<storycode:include file="crates/hick-exec/index.md" />

## Execute with an explicit environment

The pipeline delegates process execution through the executor boundary. Local execution uses host tools; Docker, sandbox and Canopy backends have different enforcement properties. Inspect the selected implementation rather than inferring isolation from a container declaration.

- [crates/hick-literate](crates/hick-literate/index.md)
<storycode:include file="crates/hick-literate/index.md" />

- [crates/hickory-executor](crates/hickory-executor/index.md)
<storycode:include file="crates/hickory-executor/index.md" />

- [crates/hickory-executor-docker](crates/hickory-executor-docker/index.md)
<storycode:include file="crates/hickory-executor-docker/index.md" />

- [crates/hickory-executor-sandbox](crates/hickory-executor-sandbox/index.md)
<storycode:include file="crates/hickory-executor-sandbox/index.md" />

- [crates/hickory-executor-canopy](crates/hickory-executor-canopy/index.md)
<storycode:include file="crates/hickory-executor-canopy/index.md" />

- [crates/hick-project-env](crates/hick-project-env/index.md)
<storycode:include file="crates/hick-project-env/index.md" />

- [crates/hick-plugins](crates/hick-plugins/index.md)
<storycode:include file="crates/hick-plugins/index.md" />

- [crates/hick-classify](crates/hick-classify/index.md)
<storycode:include file="crates/hick-classify/index.md" />

## Trace, inspect and edit results

Byte lineage supports reverse editing. Language servers and structural navigation answer different questions; observation, coverage and profiling retain their own evidence limits.

- [Read and edit a large document from a host editor](crates/hick-editor/text-buffer.md)
<storycode:include file="crates/hick-editor/text-buffer.md" />

- [crates/hickory-lineage](crates/hickory-lineage/index.md)
<storycode:include file="crates/hickory-lineage/index.md" />

- [crates/hick-lsp](crates/hick-lsp/index.md)
<storycode:include file="crates/hick-lsp/index.md" />

- [crates/hick-dap](crates/hick-dap/index.md)
<storycode:include file="crates/hick-dap/index.md" />

- [crates/hick-observe](crates/hick-observe/index.md)
<storycode:include file="crates/hick-observe/index.md" />

- [crates/hick-formula](crates/hick-formula/index.md)
<storycode:include file="crates/hick-formula/index.md" />

## Persist sessions and connect machines

Version storage, merging, local workspace state and collaborative rooms preserve different kinds of state. Fleet identity and the peer channel add cross-machine boundaries without changing the document language.

- [crates/hick-store](crates/hick-store/index.md)
<storycode:include file="crates/hick-store/index.md" />

- [crates/hick-merge](crates/hick-merge/index.md)
<storycode:include file="crates/hick-merge/index.md" />

- [crates/hick-grove](crates/hick-grove/index.md)
<storycode:include file="crates/hick-grove/index.md" />

- [crates/hickory-workspace](crates/hickory-workspace/index.md)
<storycode:include file="crates/hickory-workspace/index.md" />

- [crates/hickory-collab](crates/hickory-collab/index.md)
<storycode:include file="crates/hickory-collab/index.md" />

- [crates/hickory-fleet](crates/hickory-fleet/index.md)
<storycode:include file="crates/hickory-fleet/index.md" />

- [crates/hickory-peer](crates/hickory-peer/index.md)
<storycode:include file="crates/hickory-peer/index.md" />

## Compose applications and agent tools

The CLI hosts shared native behavior; the web and desktop applications compose the editor. Agent orchestration lives in the agent application, while Rust provider transports and document tools are shared mechanisms. The broker is a separate credential and egress boundary.

- [crates/hickory-cli](crates/hickory-cli/index.md)
<storycode:include file="crates/hickory-cli/index.md" />

- [apps/web](apps/web/index.md)
<storycode:include file="apps/web/index.md" />

- apps/desktop

- [crates/hick-context-store](crates/hick-context-store/index.md)
<storycode:include file="crates/hick-context-store/index.md" />

- [crates/hickory-agent](crates/hickory-agent/index.md)
<storycode:include file="crates/hickory-agent/index.md" />

- [apps/agent](apps/agent/index.md)
<storycode:include file="apps/agent/index.md" />

- [crates/hickory-broker](crates/hickory-broker/index.md)
<storycode:include file="crates/hickory-broker/index.md" />

## Integrate external languages and editors

Language model clients and editor adapters translate between existing ecosystems and the shared document engine. Keep their implementations at those boundaries.

- [code-models/clients](code-models/clients/index.md)
<storycode:include file="code-models/clients/index.md" />

- [code-models/csharp](code-models/csharp/index.md)
<storycode:include file="code-models/csharp/index.md" />

- [code-models/go](code-models/go/index.md)
<storycode:include file="code-models/go/index.md" />

- [code-models/typescript](code-models/typescript/index.md)
<storycode:include file="code-models/typescript/index.md" />

- [editors](editors/index.md)
<storycode:include file="editors/index.md" />

## Exercise and deliver this repository

Examples demonstrate authored documents; experiments retain their own scope. Dogfooding, scripts and VM checks maintain this repository and its delivery workflow.

- [examples](examples/index.md)
<storycode:include file="examples/index.md" />

- [experiments](experiments/index.md)
<storycode:include file="experiments/index.md" />

- [hickory-dogfood](hickory-dogfood/index.md)
<storycode:include file="hickory-dogfood/index.md" />

- [scripts](scripts/index.md)
<storycode:include file="scripts/index.md" />

- [vmtest](vmtest/index.md)
<storycode:include file="vmtest/index.md" />

## Keep generation operations shared across hosts

The project environment provider, native serving adapter and browser generation
control meet at the same explicit project boundary. Their focused component test
is included with that control; opening a document is not generation authority.

<storycode:include file="crates/hick-profile/index.md" />
<storycode:include file="crates/hick-secrets/index.md" />
<storycode:include file="crates/hick-sink/index.md" />
<storycode:include file="crates/hick-term/index.md" />
<storycode:include file="crates/hick-project-env/src/generation.rs.md" />
<storycode:include file="crates/hickory-cli/src/serve/generation.rs.md" />

<storycode:include file="scripts/compile-source-highlights.mjs.md" />

<storycode:include file="scripts/capture-source-language.py.md" />

<storycode:include file="apps/web/src/embed/staticLanguage.ts.md" />

<storycode:include file="apps/web/src/embed/staticLanguage.test.ts.md" />

<storycode:include file="scripts/test-capture-source-language.py.md" />

<storycode:include file="scripts/capture-source-models.py.md" />

<storycode:include file="apps/web/e2e/staticLanguage.spec.ts.md" />

<storycode:include file="code-models/typescript/source-index.js.md" />

<storycode:include file="code-models/typescript/source-index-schema.js.md" />

<storycode:include file="code-models/typescript/source-index.test.js.md" />

<storycode:include file="crates/hickory-cli/src/project_export.rs.md" />

<storycode:include file="scripts/map-source-index.py.md" />

<storycode:include file="scripts/static-highlights.mjs.md" />

<storycode:include file="scripts/static-highlights-entry.mjs.md" />

<storycode:include file="scripts/build-static-highlights.mjs.md" />

<storycode:include file="scripts/test-map-source-index.py.md" />

<storycode:include file="docs/users/static-export.md.md" />

<storycode:include file="apps/web/src/embed/staticArtifacts.ts.md" />

<storycode:include file="apps/web/src/embed/staticArtifacts.test.ts.md" />

<storycode:include file="apps/web/src/lsp/symbolInspection.ts.md" />

<storycode:include file="apps/web/src/lsp/symbolInspection.test.ts.md" />

<storycode:include file="apps/web/src/editor/paragraphReading.ts.md" />

<storycode:include file="apps/web/src/editor/paragraphReading.test.ts.md" />

<storycode:include file="apps/web/src/editor/filesystemTreeFolding.ts.md" />

<storycode:include file="apps/web/src/embed/SourceFileTree.tsx.md" />

<storycode:include file="apps/web/src/embed/SourceFileTree.test.tsx.md" />

## Evaluate the private output prediction gate

[Experiment construction](prediction-gate-experiment.md) owns the frozen fixtures, host adapter and integrity witnesses.
<storycode:include file="prediction-gate-experiment.md" />


[Reactive algorithm benchmark](prediction-gate-reactive-benchmark.md) adds the separately versioned LiveLinq and DCL trace tasks.
<storycode:include file="prediction-gate-reactive-benchmark.md" />

## Experiment with explicit C# HTTP decisions

<storycode:include file="explicit-web-experiment.md" />

<storycode:include file="crates/hickory-cli/src/serve/codex_subscription.rs.md" />

<storycode:include file="apps/web/src/components/ConversationModelChoice.test.tsx.md" />

<storycode:include file="scripts/test-subscription-codex.py.md" />

<storycode:include file="crates/hickory-cli/src/serve/subscription_process.rs.md" />

<storycode:include file="crates/hickory-cli/src/serve/grok_subscription.rs.md" />

<storycode:include file="crates/hickory-cli/src/serve/subscription.rs.md" />

<storycode:include file="crates/hickory-cli/src/serve/grok_subscription/tests.rs.md" />

<storycode:include file="scripts/test-subscription-grok.py.md" />

[Observe optional local checks](optional-checks.md) keeps provider facts separate from Git triggers.
<storycode:include file="optional-checks.md" />


## Commit-triggered development restarts

<storycode:include file="dev-commit-restarts.md" />

<storycode:include file="test-source-candidates.md" />
<storycode:include file="test-source-service.md" />
<storycode:include file="test-source-protocol.md" />
<storycode:include file="test-source-http-witness.md" />
<storycode:include file="runner-discovery-observations.md" />
<storycode:include file="runner-discovery-http-witness.md" />
<storycode:include file="coverage-surface.md" />
<storycode:include file="coverage-line-projection.md" />
<storycode:include file="native-source-revisions.md" />
<storycode:include file="native-coverage-surface.md" />
<storycode:include file="source-digests.md" />
<storycode:include file="reference-source-acquisition.md" />
<storycode:include file="provider-action-artifacts.md" />
<storycode:include file="provider-action-protocol-witness.md" />
<storycode:include file="provider-action-resolution-browser.md" />
<storycode:include file="type-hierarchy.md"/>

<storycode:include file="type-hierarchy-witnesses.md"/>

<storycode:include file="provider-completion-artifacts.md"/>

<storycode:include file="provider-completion-witnesses.md"/>

<storycode:include file="completion-drafts.md"/>

<storycode:include file="source-completion-acceptance.md"/>

<storycode:include file="snippet-plans.md" />

<storycode:include file="snippet-completion-bridge.md" />

<storycode:include file="snippet-sessions.md" />

<storycode:include file="source-snippet-interaction.md" />

<storycode:include file="resource-change-plans.md" />

<storycode:include file="resource-inputs.md" />

<storycode:include file="source-cleanup.md" />

<storycode:include file="resource-journal.md" />

<storycode:include file="resource-candidates.md" />

<storycode:include file="resource-publish.md" />

<storycode:include file="resource-saves.md" />

<storycode:include file="resource-restoration.md" />

<storycode:include file="resource-recovery-api.md" />

<storycode:include file="test-debug-service.md" />

<storycode:include file="test-debug-session.md" />

<storycode:include file="source-template-service.md" />

<storycode:include file="source-save-history.md" />

<storycode:include file="behavior-readings.md" />

<storycode:include file="git-conflict-resolution.md" />

<storycode:include file="debug-adapter-sources.md" />

<storycode:include file="source-save-history-verification.md" />

<storycode:include file="agent-proposals.md" />

<storycode:include file="editor-recovery.md" />

<storycode:include file="provider-bulk-literate-witness.md" />
<storycode:include file="provider-source-proofs.md" />

<storycode:include file="bound-source-edits.md" />

<storycode:include file="project-overlay-graph.md" />

<storycode:include file="snippet-transforms.md" />

<storycode:include file="agent-proposal-persistence.md" />

<storycode:include file="test-collector-provider-replays.md" />

<storycode:include file="snippet-derived-acceptance.md" />

<storycode:include file="snippet-case-policy.md" />

<storycode:include file="exact-failed-js-collector.md" />

<storycode:include file="provider-refactor-readings.md" />

<storycode:include file="editor-recovery-management.md" />

<storycode:include file="resource-volume-guards.md" />

<storycode:include file="completion-intent-acceptance.md" />

<storycode:include file="browser-source-text.md" />

<storycode:include file="snippet-variable-context.md" />

<storycode:include file="snippet-context-protocol-acceptance.md" />

<storycode:include file="private-record-storage.md" />

<storycode:include file="embedded-source-language-context.md" />

<storycode:include file="fenced-source-readings.md" />

<storycode:include file="parallel-snippet-sessions.md" />

<storycode:include file="workspace-entry-authority.md" />

<storycode:include file="workspace-entry-failures.md" />

<storycode:include file="workspace-entry-publication-failure-witness.md" />

<storycode:include file="workspace-entry-leases.md" />

<storycode:include file="workspace-entry-watch-witness.md" />
<storycode:include file="workspace-entry-reading-protocol-witness.md" />

<storycode:include file="workspace-entry-reading-hosts.md" />

<storycode:include file="android-marked-snippet-input.md" />

<storycode:include file="workspace-default-readings.md" />

<storycode:include file="snippet-regex-unicode.md" />
<storycode:include file="snippet-regex-v3.md" />
<storycode:include file="snippet-regex-acceptance.md" />

<storycode:include file="rust-selected-test-debug.md" />

<storycode:include file="rust-test-source-proof.md" />

<storycode:include file="ios-mounted-parity-acceptance.md" />

<storycode:include file="workspace-entry-transitions.md" />
<storycode:include file="workspace-entry-completion.md" />
<storycode:include file="workspace-entry-interrupted-reading.md" />
<storycode:include file="workspace-entry-lineage.md" />
<storycode:include file="workspace-entry-transition-protocol-witness.md" />
<storycode:include file="workspace-entry-owned-claims.md" />

<storycode:include file="python-code-model.md" />


- [Reuse explicitly requested previews](preview-artifacts.md)
<storycode:include file="preview-artifacts.md" />

</storycode:doc>
