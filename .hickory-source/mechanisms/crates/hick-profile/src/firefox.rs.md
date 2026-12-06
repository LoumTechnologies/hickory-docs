<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-profile/src/firefox.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-7f94e9cee5ae"></a>
## `crates/hick-profile/src/firefox.rs`

<a id="f-7f94e9cee5ae-parse"></a>
### `parse`

Use the same prefix chains and weight conversion for the function table and
the optional per-thread call tree. A sample without a stack contributes no
call path, and native stack counts stay in samples unless weights specify a
different unit.

Symbolicated processed Firefox profiles (including exports of samply captures).
Without explicit time weights, retain sample weights rather than estimating CPU time.

<storycode:copy id="f-7f94e9cee5ae-parse">
//! Symbolicated processed Firefox profiles (including exports of samply captures).
//! Without explicit time weights, retain sample weights rather than estimating CPU time.
use super::*;
pub(super) fn parse(v: &Value, mut tree: Option<(usize, &mut CallTree)>) -> Result<Vec<Thread>> {
    let mut scopes = Vec::new();
    for (scope, thread) in v["threads"]
        .as_array()
        .context("Missing processed Firefox threads")?
        .iter()
        .enumerate()
    {
        let mut call_tree = tree.as_mut().filter(|(index, _)| *index == scope).map(|(_, tree)| &mut **tree);
        let strings = thread["stringArray"].as_array().context(
            "Expected processed Firefox stringArray; raw Gecko profiles require conversion",
        )?;
        let string = |index: &Value| -> Option<String> {
            strings
                .get(index.as_u64()? as usize)?
                .as_str()
                .map(str::to_string)
        };
        let funcs = &thread["funcTable"];
        let mut frames = Vec::new();
        for function in thread["frameTable"]["func"]
            .as_array()
            .context("Missing Firefox frame functions")?
        {
            let id = number(function)?;
            frames.push(Frame {
                name: string(&funcs["name"][id])
                    .unwrap_or_else(|| "unresolved native symbol".into()),
                file: string(&funcs["fileName"][id]),
                line: funcs["lineNumber"][id]
                    .as_u64()
                    .and_then(|n| u32::try_from(n).ok())
                    .filter(|n| *n > 0),
                column: funcs["columnNumber"][id]
                    .as_u64()
                    .and_then(|n| u32::try_from(n).ok()),
                script_id: None,
            });
        }
        let samples = thread["samples"]["stack"]
            .as_array()
            .context("Missing Firefox samples")?;
        let weights = thread["samples"]["weight"].as_array();
        if let Some(weights) = weights {
            ensure!(
                weights.len() == samples.len(),
                "Firefox sample/weight lengths differ"
            );
        }
        let unit = match thread["samples"]["weightType"].as_str() {
            Some("tracing-ms") => "seconds",
            Some("bytes") => "bytes",
            Some("samples") | None => "samples",
            Some(other) => bail!("Unsupported Firefox weight type {other}"),
        };
        ensure!(
            unit == "samples" || weights.is_some(),
            "Explicit Firefox time/byte weights required"
        );
        let mut rows = BTreeMap::new();
        let mut measured = 0.;
        let stacks = &thread["stackTable"];
        for (sample_index, sample) in samples.iter().enumerate() {
            if sample.is_null() {
                continue;
            }
            let mut id = number(sample)?;
            let mut seen = BTreeSet::new();
            let mut stack = Vec::new();
            loop {
                ensure!(seen.insert(id), "Cyclic Firefox stack");
                let frame = number(&stacks["frame"][id])?;
                stack.push(frames.get(frame).context("Unknown Firefox frame")?.clone());
                let parent = &stacks["prefix"][id];
                if parent.is_null() {
                    break;
                }
                id = number(parent)?;
            }
            stack.reverse();
            let mut weight = if let Some(weights) = weights {
                finite(&weights[sample_index])?
            } else {
                1.
            };
            if unit == "seconds" {
                weight *= 1e-3;
            }
            measured += weight;
            add(&mut rows, &stack, weight, true);
            if let Some(tree) = call_tree.as_deref_mut() {
                tree.add(&stack, weight)?;
            }
        }
        let times = thread["samples"]["time"].as_array();
        let start = times
            .and_then(|a| a.first())
            .and_then(Value::as_f64)
            .unwrap_or(0.)
            * 1e-3;
        let end = times
            .and_then(|a| a.last())
            .and_then(Value::as_f64)
            .unwrap_or(0.)
            * 1e-3;
        ensure!(
            start.is_finite() && end.is_finite() && end >= start,
            "Invalid Firefox timestamp interval"
        );
        scopes.push(Thread {name:format!("{} (tid {})",thread["name"].as_str().unwrap_or("thread"),thread["tid"]),unit:unit.into(),aggregation:"processed Firefox stack weights; sample count is supplied stack observations, not function calls; interval uses profile-relative seconds".into(),interval_unit:if times.is_some(){"seconds"}else{"stack observations"}.into(),clock:if times.is_some(){"profile-relative"}else{"sample-sequence-index"}.into(),interval_start:if times.is_some(){start}else{0.},interval_end:if times.is_some(){end}else{samples.len() as f64},measured_weight:measured,rows:rows.into_values().collect()});
    }
    Ok(scopes)
}
</storycode:copy>

### Assemble `crates/hick-profile/src/firefox.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-profile/src/firefox.rs"><storycode:paste select="#f-7f94e9cee5ae-parse"/></storycode:file>

</storycode:doc>
