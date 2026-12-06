<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Rehearse the paired Continuous Verification study

For maintainers checking how a fixed-budget analysis preserves assigned trials
and displays its result in the normal editor.

The synthetic document declares both arms before the analysis runs. It keeps
the timed-out assignment in the denominator, checks the exact trial input
digest, and records the output beside the executable cell. The retained
output is produced by Hickory. No paid trials or actual assessor exposure
are represented.

```sh
HICKORY_EXECUTOR=local hick test examples/continuous-verification-paired-study.md
hick weave examples/continuous-verification-paired-study.md --json
```

The raw construction preserves the nested document's executable cell and
its exact retained output record.

<book:entry path="examples/continuous-verification-paired-study.md">
<h:doc xmlns:h="http://www.hickorydocs.com/1.0">
# Continuous Verification paired study

**Synthetic workflow rehearsal.** All runs and observations in this document
are fixtures. They establish that the analysis can read retained trials.

## Freeze the comparison

Protocol revision `paired-export-v1` defines three fixture tasks:
complete an export, preserve distinct records with a shared group, and
report a missing record. Both arms start from fixture snapshot
`export-task-snapshot-v1` with the same model profile `synthetic-fixed-v1`.
Allow 10 minutes and 10,000 model tokens per assigned trial. Each task has
two separate sessions. A within-task coin flip assigns ordinary CI to one
session and Continuous Verification to the other.

The outcome is acceptance by the same protected receiver before the trial
budget ends. Count timeouts and missing outcomes as no acceptance in the
primary analysis, and report them explicitly. Keep the trial record and its
assigned arm even if the planned evidence was never shown.

The assessor receives the candidate and protected case with neutral session
IDs. The assignment and exposure records remain with the coordinator until
scoring. Changes in submitted source or attached records can still reveal
the arm. This rehearsal simulates the assessor results and disclosure
history. It makes no claim about actual blinding or model improvement.

## Estimate the difference between the paired arms

Analysis revision `paired-itt-v1` takes each task's acceptance in the
Continuous Verification session minus acceptance in ordinary CI. Average
the three differences with equal task weights. A 95% Hoeffding interval
assumes independent task pairs with effects bounded by −1 and 1. These
fixture tasks are too few to give a narrow interval. For real independently
randomized pairs, an exact sign-randomization test uses the discordant
pairs. This simulation reports no p-value.

<h:container name="python" image="python:3.12" />
<h:exec id="paired-itt-v1" container="python" show="output">
python3 - <<'PY'
import hashlib
import json
import math

def ref(identity, revision):
    return {"id": identity, "revision": revision}

protocol = ref("paired-export", "paired-export-v1")
analysis = ref("paired intention-to-treat", "paired-itt-v1")
origin = {"kind": "source", "commit": ref("synthetic-fixture", "export-task-snapshot-v1")}
coordinator = {"kind": "host", "id": "synthetic-coordinator"}
check = ref("protected-export-receiver", "fixture-v1")
control, treatment = "ordinary-ci", "continuous-verification"
trials = []
for task, states in [
    ("complete-export", ("timed-out", "accepted")),
    ("duplicate-group", ("rejected", "accepted")),
    ("report-missing-row", ("accepted", "accepted")),
]:
    for arm, status in zip((control, treatment), states):
        identity = ref(f"{task}/{arm}", "synthetic-1")
        subject = {"kind": "agent", "id": identity["id"]}
        exposures = []
        if arm == treatment:
            exposures.append({
                "schema_version": 1, "assignment": identity,
                "subject": ref("verification-reading", "fixture-1"),
                "recipient": subject, "disclosed_by": coordinator, "at_unix_ms": 2,
            })
        trials.append({
            "assignment": {
                "schema_version": 1, "identity": identity, "protocol": protocol,
                "candidate": origin, "unit": task, "condition": arm,
                "assigned_by": coordinator, "participant": subject, "assigned_unix_ms": 1,
            },
            "exposures": exposures, "status": status,
            "acceptance_verifier": check,
            "assessor_saw_arm_label": False,
        })

wire = json.dumps(trials, sort_keys=True, separators=(",", ":")).encode()
inputs_sha256 = hashlib.sha256(wire).hexdigest()
if inputs_sha256 != "1a8f9891435e015012860a841cd6a5573508d9d48cddefa68d46342182a9529e":
    raise ValueError("Trial receipts differ from the prespecified analysis input")
pairs = {}
totals = {arm: dict(condition=arm, assigned=0, accepted=0, timed_out=0, missing=0)
          for arm in (control, treatment)}
for trial in trials:
    assignment, status = trial["assignment"], trial["status"]
    arm = assignment["condition"]
    scores = pairs.setdefault(assignment["unit"], {})
    if arm in scores or trial["acceptance_verifier"] != check:
        raise ValueError("Duplicate assignment or different acceptance verifier")
    scores[arm] = int(status == "accepted")
    total = totals[arm]
    total["assigned"] += 1
    total["accepted"] += scores[arm]
    total["timed_out"] += int(status == "timed-out")
    total["missing"] += int(status in ("timed-out", "missing"))
if len(pairs) != 3 or any(set(scores) != {control, treatment} for scores in pairs.values()):
    raise ValueError("The pinned task pairs are incomplete")

effect = sum(scores[treatment] - scores[control] for scores in pairs.values()) / len(pairs)
width = math.sqrt(2 * math.log(40) / len(pairs))
assert totals[control]["timed_out"] == 1 and totals[control]["assigned"] == 3
print(json.dumps({
    "schema_version": 1, "synthetic": True, "protocol": protocol, "analysis": analysis,
    "inputs_sha256": inputs_sha256, "outcome": "independently accepted within budget",
    "method": "Paired intention-to-treat risk difference",
    "effect_estimate": round(effect, 6),
    "uncertainty": {"level": 0.95, "lower": round(max(-1, effect-width), 6),
                    "upper": round(min(1, effect+width), 6)},
    "p_value": None, "unknown_reason": "No inference from synthetic assignments",
    "arms": list(totals.values()),
}, indent=2))
PY
</h:exec>

```output-for="#paired-itt-v1" hash="dff801dda01c468bc130a8649ebc34218119e35109a4e6d6c36b545d70b978ff" input-hash="ddd4e4f0f361db4c69953b02d486a3be3fd412cc431f964f35b9e86fe8724b54" exit="0"
{
  "schema_version": 1,
  "synthetic": true,
  "protocol": {
    "id": "paired-export",
    "revision": "paired-export-v1"
  },
  "analysis": {
    "id": "paired intention-to-treat",
    "revision": "paired-itt-v1"
  },
  "inputs_sha256": "1a8f9891435e015012860a841cd6a5573508d9d48cddefa68d46342182a9529e",
  "outcome": "independently accepted within budget",
  "method": "Paired intention-to-treat risk difference",
  "effect_estimate": 0.666667,
  "uncertainty": {
    "level": 0.95,
    "lower": -0.901534,
    "upper": 1
  },
  "p_value": null,
  "unknown_reason": "No inference from synthetic assignments",
  "arms": [
    {
      "condition": "ordinary-ci",
      "assigned": 3,
      "accepted": 1,
      "timed_out": 1,
      "missing": 1
    },
    {
      "condition": "continuous-verification",
      "assigned": 3,
      "accepted": 3,
      "timed_out": 0,
      "missing": 0
    }
  ]
}
```


</h:doc>
</book:entry>

</book:doc>
