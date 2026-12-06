<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/json.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-1e72e6d77a13"></a>
## `crates/hick-plugins/src/languages/json.rs`

<a id="f-1e72e6d77a13-PLUGIN"></a>
### `PLUGIN`

<storycode:copy id="f-1e72e6d77a13-PLUGIN">
use super::{lsp, lsp_install};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "json",
    languages: &["json"],
    interfaces: &[
        Interface::Syntax {
            file_names: &[],
            extensions: &[("json", "json", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_JSON,
            project_dirs: &[],
            installer: Some(&lsp_install::JSON),
        },
    ],
};
</storycode:copy>

<a id="edit-json-package-requirements"></a>
### Edit JSON package requirements

A package provider supplies its ordered declaration groups. Edit the unique
matching entry in its existing group, or add a new entry in the first group.
Decode JSON keys to catch duplicates and copy the original member spacing.
Only the selected byte range changes, leaving unrelated fields and line
endings intact. The provider validates requirements before proposing an edit
and validates the resulting dependency declarations afterwards.

<storycode:copy id="json-package-edit">

pub(super) fn edit_json_package_requirement(
    source: &str, name: &str, version: Option<&str>, groups: &[&str],
) -> anyhow::Result<String> {
    use anyhow::Context;
    let primary = *groups.first().context("Missing default dependency group")?;
    let json = source.trim_start_matches('\u{feff}');
    let _: serde_json::Value = serde_json::from_str(json)?;
    // Parentheses select the object-expression grammar. All byte positions
    // refer to this wrapper, which is discarded after replacing one range.
    let mut parsed = format!("({json})");
    let tree = json_object_tree(&parsed)?;
    let object = json_object_node(&tree)?;
    let members = json_object_members(object, &parsed)?;
    let mut existing = None;
    let mut regular = None;
    for &key in groups {
        let Some((_, pair)) = members.iter().find(|(member, _)| member == key) else { continue };
        let group = pair.child_by_field_name("value").context("Missing dependency group")?;
        let declarations = json_object_members(group, &parsed)?;
        if let Some(index) = declarations.iter().position(|(candidate, _)| candidate == name) {
            anyhow::ensure!(existing.is_none(), "This dependency is declared in multiple dependency groups");
            let node = declarations[index].1;
            let removal = if index > 0 {
                declarations[index - 1].1.end_byte()..node.end_byte()
            } else if let Some((_, next)) = declarations.get(1) {
                node.start_byte()..next.start_byte()
            } else {
                node.byte_range()
            };
            existing = Some((node, removal));
        }
        if key == primary { regular = Some((group, declarations)); }
    }
    let (range, replacement) = match (existing, version) {
        (Some((pair, _)), Some(version)) => {
            let value = pair.child_by_field_name("value").context("Missing package requirement")?;
            anyhow::ensure!(value.kind() == "string", "Expected a string package requirement");
            (value.byte_range(), serde_json::to_string(version)?)
        }
        (Some((_, removal)), None) => (removal, String::new()),
        (None, None) => anyhow::bail!("This dependency is not declared"),
        (None, Some(version)) => {
            let key = serde_json::to_string(name)?;
            let value = serde_json::to_string(version)?;
            if let Some((group, declarations)) = regular {
                json_member_insertion(group, &declarations, &parsed, &key, &value)
            } else {
                let group = serde_json::to_string(primary)?;
                json_member_insertion(object, &members, &parsed, &group, &format!("{{{key}: {value}}}"))
            }
        }
    };
    parsed.replace_range(range, &replacement);
    let result = format!("{}{}", &source[..source.len() - json.len()], &parsed[1..parsed.len() - 1]);
    let _: serde_json::Value = serde_json::from_str(result.trim_start_matches('\u{feff}'))?;
    Ok(result)
}

pub(super) fn json_object_tree(wrapped: &str) -> anyhow::Result<tree_sitter::Tree> {
    use anyhow::Context;
    let mut parser = tree_sitter::Parser::new();
    parser.set_language(&tree_sitter_javascript::LANGUAGE.into())?;
    let tree = parser.parse(wrapped, None).context("Cannot locate manifest members")?;
    anyhow::ensure!(!tree.root_node().has_error(), "Cannot safely locate manifest members");
    Ok(tree)
}

pub(super) fn json_object_node(tree: &tree_sitter::Tree) -> anyhow::Result<tree_sitter::Node<'_>> {
    use anyhow::Context;
    fn child<'a>(node: tree_sitter::Node<'a>, kind: &str) -> Option<tree_sitter::Node<'a>> {
        let mut cursor = node.walk();
        node.named_children(&mut cursor).find(|child| child.kind() == kind)
    }
    child(tree.root_node(), "expression_statement")
        .and_then(|node| child(node, "parenthesized_expression"))
        .and_then(|node| child(node, "object"))
        .context("Expected a JSON manifest object")
}

pub(super) fn json_object_members<'tree>(object: tree_sitter::Node<'tree>, source: &str)
    -> anyhow::Result<Vec<(String, tree_sitter::Node<'tree>)>>
{
    use anyhow::Context;
    anyhow::ensure!(object.kind() == "object", "Expected a JSON manifest object");
    let mut seen = std::collections::HashSet::new();
    let mut cursor = object.walk();
    object.named_children(&mut cursor).filter(|node| node.kind() != "comment").map(|pair| {
        let key = pair.child_by_field_name("key").context("Missing JSON manifest member name")?;
        let name: String = serde_json::from_str(&source[key.byte_range()])?;
        anyhow::ensure!(seen.insert(name.clone()), "Duplicate JSON manifest member: {name}");
        Ok((name, pair))
    }).collect()
}

fn json_member_insertion(
    object: tree_sitter::Node<'_>, members: &[(String, tree_sitter::Node<'_>)],
    source: &str, key: &str, value: &str,
) -> (std::ops::Range<usize>, String) {
    let start = object.start_byte() + 1;
    let Some((_, first)) = members.first() else {
        return (start..start, format!("{key}: {value}"));
    };
    let last = members.last().expect("nonempty members").1.end_byte();
    let gap = &source[start..first.start_byte()];
    let style = first.child_by_field_name("key").zip(first.child_by_field_name("value"))
        .map_or(": ", |(key, value)| &source[key.end_byte()..value.start_byte()]);
    (last..last, format!(",{gap}{key}{style}{value}"))
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/json.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

Walk manifest properties to locate a nested membership array. The caller
chooses a validated member; the syntax tree identifies its bytes. Insert
using the existing indentation or delete the entry and one comma separately
to preserve surrounding text. TypeScript references use the same edit helpers.

<storycode:copy id="json-membership-list-edit">
pub(crate) enum JsonStringArrayEdit<'a> {
    Append(&'a str),
    Remove(usize),
}

pub(crate) fn edit_json_string_array(
    source: &str, properties: &[&str], edit: JsonStringArrayEdit<'_>,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let json = source.trim_start_matches('\u{feff}');
    let mut wrapped = format!("({json}\n)");
    let tree = json_object_tree(&wrapped)?;
    let mut node = json_object_node(&tree)?;
    for property in properties {
        node = json_object_members(node, &wrapped)?.into_iter()
            .find(|(name, _)| name == property)
            .and_then(|(_, pair)| pair.child_by_field_name("value"))
            .with_context(|| format!("Cannot locate JSON field {property}"))?;
    }
    ensure!(node.kind() == "array", "Expected a JSON membership array");
    let mut cursor = node.walk();
    let items: Vec<_> = node.named_children(&mut cursor).collect();
    ensure!(items.iter().all(|entry| entry.kind() == "string"), "Expected JSON string memberships");
    match edit {
        JsonStringArrayEdit::Append(value) => append_jsonc_entry(&mut wrapped, node, &items, &serde_json::to_string(value)?),
        JsonStringArrayEdit::Remove(index) => {
            let item = *items.get(index).context("Cannot locate the selected membership")?;
            remove_jsonc_entry(&mut wrapped, node, item);
        }
    }
    let result = format!("{}{}", &source[..source.len() - json.len()], &wrapped[1..wrapped.len() - 2]);
    let _: serde_json::Value = serde_json::from_str(result.trim_start_matches('\u{feff}'))?;
    Ok(result)
}

pub(super) fn append_jsonc_entry(
    text: &mut String, container: tree_sitter::Node<'_>, items: &[tree_sitter::Node<'_>], entry: &str,
) {
    let close = container.end_byte() - 1;
    let suffix = &text[container.start_byte()..close];
    let last_end = items.last().map(|item| item.end_byte());
    let mut cursor = container.walk();
    let trailing_comma = last_end.is_some_and(|end| {
        container.children(&mut cursor).any(|token| token.kind() == "," && token.start_byte() >= end)
    });
    let delimiter = if trailing_comma { "," } else { "" };
    let close_line = text[..close].rfind('\n').map_or(0, |offset| offset + 1);
    if suffix.contains('\n') && text[close_line..close].trim().is_empty() {
        let indent = items.first().and_then(|item| {
            let start = text[..item.start_byte()].rfind('\n')? + 1;
            let indent = &text[start..item.start_byte()];
            indent.trim().is_empty().then(|| indent.to_owned())
        }).unwrap_or_else(|| format!("{}  ", &text[close_line..close]));
        let newline = if suffix.contains("\r\n") { "\r\n" } else { "\n" };
        text.insert_str(close_line, &format!("{indent}{entry}{delimiter}{newline}"));
    } else {
        let gap = if items.is_empty() { "" } else { " " };
        text.insert_str(close, &format!("{gap}{entry}{delimiter}"));
    }
    if let Some(end) = last_end.filter(|_| !trailing_comma) {
        text.insert(end, ',');
    }
}

pub(super) fn remove_jsonc_entry(text: &mut String, container: tree_sitter::Node<'_>, item: tree_sitter::Node<'_>) {
    let mut cursor = container.walk();
    let commas: Vec<_> = container.children(&mut cursor).filter(|node| node.kind() == ",").collect();
    let comma = commas.iter().find(|node| node.start_byte() >= item.end_byte())
        .or_else(|| commas.iter().rfind(|node| node.end_byte() <= item.start_byte()));
    let mut ranges = vec![item.byte_range()];
    if let Some(comma) = comma { ranges.push(comma.byte_range()); }
    ranges.sort_unstable_by_key(|range| std::cmp::Reverse(range.start));
    for range in ranges { text.replace_range(range, ""); }
}
</storycode:copy>

<storycode:file path="crates/hick-plugins/src/languages/json.rs"><storycode:paste select="#f-1e72e6d77a13-PLUGIN"/><storycode:paste select="#json-package-edit"/><storycode:paste select="#json-membership-list-edit"/></storycode:file>

</storycode:doc>
