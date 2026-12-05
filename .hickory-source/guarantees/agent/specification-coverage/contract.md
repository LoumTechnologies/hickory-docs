<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Trace specification coverage while reading and reviewing

For readers deciding which parts of AI-authored prose and code need human review.
The required behavior applies to macOS, iOS, Android and browser. Implementation
and verification progress are recorded in [issue #126](https://github.com/LoumTechnologies/hickory-docs/issues/126).

## Trace an instruction to a passage

Keep authorship, specificity, specification coverage and verification independent.
Link each attributable passage to the immediate instruction and the originating
human goal using revision-aware evidence from the retained recording. A branch
opening prompt provides historical context. An established goal requires its own
evidence, including explicit reassignment where relevant. An agent-authored
subtask can be precise even when the human assignment is exploratory. Where
records are missing, ambiguous or unresolvable, show unknown and keep the source
readable.

Use **Send as goal** in the Agent pane to establish the current message as the
goal for its branch. Use the same action on a later message to reassign that
branch. A sibling branch and earlier writes retain their recorded assignment.
The goal link in **Inspect instructions** opens the exact recorded message,
including when the goal and the write are in separate session files.

Assess immediate and originating goals separately. Explain the classification
using the desired outcome, reference artifacts, acceptance criteria, scope,
decision authority and independent evaluation. Let readers challenge the
classification. Use Exact for a defined result to reproduce, Constrained for
explicit behavior or criteria, Directed for a defined outcome with substantial
discretion, Open-ended for a broad problem with a delegated solution, and
Exploratory when both problem and solution are delegated. Use Unknown when the
evidence cannot support a classification.

In **Inspect instructions**, open **Immediate specificity** or
**Originating goal specificity**. Record the evidence and the decisions the
prompt delegates. Hickory applies the rubric to the recorded evidence and
shows why it chose the category. Adding a challenge preserves the prior
assessment and its evidence. A new review can address that challenge by
recording its own assessment. The category records the specificity of the
instruction. Test execution and human approval have their own records.

The [write context mechanism](../../../mechanisms/crates/hickory-agent/src/context.rs.md#f-92769b9184f8-derive_from_session)
separates recorded user elements from provider request envelopes. Its
branching witness covers a provider switch, a replayed request, a repeated
turn ID and an unresolvable parent. A branch prompt reference is one input
to goal tracing. A reference whose exact element no longer matches cannot
identify text for navigation.

## Read and inspect evidence beside the text

Retain syntax colors and the AI fade. Use background warmth, line numbers,
the minimap, the file tree and the status bar to surface coverage. Preserve
distinct spans within mixed lines. Make metrics and evidence available with
keyboard and touch, without requiring color perception or hover. Selecting a
metric highlights matching passages and enables navigation. Keep prompts,
assumptions, requirements, decisions, tests, evidence and sessions inspectable
in place without permanent panels or reflow.

Text opens immediately. Analysis arrives independently, rejects obsolete
replies and preserves selection, scrolling, undo and drafts. An unavailable
analysis leaves the editor usable. Existing revision and permission checks
remain authoritative for saves and writes.

## Review decisions and follow their consequences

Keep evidence for relationships between instructions, requirements, prose,
implementation fragments, tests, reference artifacts and decisions. Record
what specifies, implements, derives from, introduces, verifies, approves or
supersedes another item. Present explicit support, derived interpretation,
speculation, unknown and stale evidence distinctly. Use source mapping to count
a literate behavior and its generated forms once.

Order the decision review by delegated judgment, downstream impact, evidence
and review status. Show affected artifacts and consequences before action.
Support approve, revise, reject, request justification and defer. Preserve
immutable messages and append review history. Approval requires an explicit
authorized human action against current evidence. Agent proposals and recorded
claims cannot approve a decision. Revisions and permission changes can
invalidate an action before it is applied.

## Explain what each metric counts

Requirement coverage asks which requested behaviors have an implementation.
Specification coverage asks which implemented behaviors have established
justification. Verification, human review and provenance each have their own
metric. Explain the numerators, denominators and unknowns using meaningful
requirements and decisions where available. Unsolicited behavior should
remain visible when every requested requirement has been implemented.

Invalidate affected relationships as their requirements, implementations,
tests and decisions change. Show stale evidence while reassessing affected
relationships. Include unsupported behavior, omissions and new assumptions
in what the reader can inspect.

## Verify on Hickory itself

Exercise an exploratory assignment with an agent-authored specification and
passing tests, an independently constrained parity task, a manually approved
assumption followed by a requirement change, and absent or ambiguous
provenance. Verify the resulting distinctions in the editor and review
workflow on each frontend. Record the witnesses and any gaps in the issue.

## Implementation review

The [recorded context mechanism](../../../mechanisms/crates/hickory-agent/src/context.rs.md)
and [mounted authorship API](../../../mechanisms/crates/hickory-cli/src/serve/api.rs.md#f-e71b04ae5298-blame)
provide instruction candidates for a saved source revision. The API keeps
overlapping receipts visible as ambiguous. It refuses a session outside the
mounted workspace and removes line matches when saved text changes.

Focused witnesses are `prompt_trace_follows_explicit_branches_across_request_replay`
and the HTTP case
[`instruction_trace_binds_to_saved_text_and_mount`](../../../mechanisms/crates/hickory-cli/tests/serve_blame.rs.md#f-39e5027e9d27-a_path_outside_the_folder_is_refused).
The browser test for UTF-8 prompt references checks changed text and
relocation. A mounted Chromium walkthrough exercised keyboard entry,
unchanged editor geometry, Escape and focus restoration, and navigation to
the exact recorded prompt in the session file.

`assignments_follow_the_selected_branch_and_survive_specific_followups`
checks that a detailed follow-up and a replayed provider request preserve
the prior assignment. It also covers edited assistant branches, reassignment
on one branch, nested model markup and stale assignment markers. The
confinement-backed Python witness opens a real turn, applies a reviewed write
and finds the retained assignment on a follow-up write. The controlled ACP
witness confirms that an assignment is retained while ordinary sends across a
restart leave it unchanged. Chromium exercised the explicit submission
control and opened the immediate, branch-opening and goal references at
their respective recorded lines.

The [specificity review mechanism](../../authoring/review-threads-preserve-the-questioned-target/contract.md#f-d6fdd4358dcb-create)
uses six recorded evidence fields and a shared rubric. Missing evidence
produces Unknown. The rubric witness exercises each decision category and
required decision evidence. The mounted HTTP witness exercises distinct
immediate and originating evidence, challenge history, prompt anchors
that survive appended turns, and refusal after a competing review or a
changed prompt. The record keeps assessment and test execution separate.

A graph of behavioral relationships, decision review, directional metrics
and incremental updates still need implementation and end-to-end evidence.

</book:doc>
