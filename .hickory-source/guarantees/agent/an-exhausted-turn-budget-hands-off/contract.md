<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# An exhausted Python iteration budget retains incomplete work

For: Authors using an agent to change documents while retaining review control.

If a built-in Python Agent pane turn reaches its final model step, the worker
uses that step for a plain-text progress summary. It cannot execute tools or
submit completion on that step. Hickory records the reply and shows that the
step limit was reached. The conversation can continue with a fresh step
allowance and the retained reply.

The summary is a handoff, not a verified changeset. Actual applied writes,
proposals, model calls and tool evidence remain in the session. Workflows that
require verified completion and do not opt into an interactive handoff still
report exhaustion as incomplete.


Earlier wording and all later notes remain in [the preserved original](../../../support/files/docs/guarantees/agent/an-exhausted-turn-budget-hands-off.md.md). The paragraph ledger records their exact ranges and dispositions.

Requirement decision: Reserve the final step of an interactive turn for a
continuable summary while retaining the separate changeset completion gate.

Implementation review: not verified. Executed checks and human judgment are recorded separately. Source and test changes stale earlier evidence.

## Implementation

## Implementation review

### Implementation

- [apps/agent/src/hickory_agent_worker/core.py](../../verification/private-proposals-wait-for-review/contract.md#output-afffc8ba20eb)
- [apps/agent/src/hickory_agent_worker/hosted.py](../../../mechanisms/apps/agent/src/hickory_agent_worker/hosted.py.md#output-0e03aa3e36b2)
- [apps/agent/src/hickory_agent_worker/runtime.py](../../../mechanisms/apps/agent/src/hickory_agent_worker/runtime.py.md#output-56e1a215e79c)
- [crates/hickory-cli/src/serve/python_agent.rs](../../../mechanisms/crates/hickory-cli/src/serve/python_agent.rs.md#output-89d47ddc390d)
- [Agent pane continuation test](../../../mechanisms/crates/hickory-cli/tests/serve_python_agent.rs.md#continue-after-the-agent-pane-reaches-its-step-limit)

### Evidence status

- Implementation review: not verified. Retention does not renew an implementation review.
- Executed checks: [the run record](../../../evidence/focused-checks.md) lists actual executions.
- Human judgment: stakeholder priorities confirmed; individual requirement acceptance remains unrecorded.
- Dependencies: exact cited-file hashes are in the capture and source entries. Transitive source and environment changes can also stale evidence.
- Open evidence gaps: some-source-citations-do-not-resolve; no-existing-code-or-test-reference-resolved.

</storycode:doc>
