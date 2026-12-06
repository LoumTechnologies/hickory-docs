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

<storycode:file path="crates/hick-plugins/src/languages/json.rs"><storycode:paste select="#f-1e72e6d77a13-PLUGIN"/><storycode:paste select="#json-package-edit"/></storycode:file>

</storycode:doc>
