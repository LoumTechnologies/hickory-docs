//! Structural navigation: definitions and references, without a language
//! server.
//!
//! ## Why this exists
//!
//! Precise navigation is a solved problem — LSP and SCIP both do it properly
//! — and neither can ship in a download. A language server is a per-language
//! program with a per-language runtime; a SCIP index is a per-language build
//! step. Both are right when the user already has the toolchain, and both are
//! absent on the machine of someone who just installed `hick` to read a
//! document.
//!
//! Tree-sitter is the one option that travels: the grammars are C, compiled
//! into this binary, so structure works offline on a machine with nothing
//! installed.
//!
//! ## What it is honest about
//!
//! Resolution here is **by name**. A reference to `load` links to every
//! definition named `load` that this crate can see. That is right often
//! enough to navigate by and wrong in exactly the ways you would expect:
//! overloads, shadowing, methods on different types sharing a name, dynamic
//! dispatch, and anything imported from outside the files given to it.
//!
//! So the links it produces are labelled `structural`, and the layer above
//! draws them differently from links that were computed exactly
//! (`docs/guarantees/authoring/the-lineage-browser-shows-one-column-per-stage.md`).
//! A guess presented as a fact is worse than no answer; a guess labelled as
//! one is a good place to start looking.

use serde::{Deserialize, Serialize};
use tree_sitter::{Node, Parser, Tree};

/// A named thing a file defines.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct Definition {
    pub name: String,
    /// `function`, `class`, `method`, `struct`, `variable`, …
    pub kind: String,
    /// 0-based, inclusive.
    pub start_line: usize,
    pub end_line: usize,
}

/// A place a name is used.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct Reference {
    pub name: String,
    pub line: usize,
}

/// One file's structure.
#[derive(Debug, Clone, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct FileStructure {
    pub path: String,
    pub language: String,
    pub definitions: Vec<Definition>,
    pub references: Vec<Reference>,
}

/// A reference resolved to the definitions that share its name.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct StructuralLink {
    pub from_path: String,
    pub from_line: usize,
    pub to_path: String,
    pub to_line: usize,
    pub name: String,
    /// How many definitions share this name across the analysed files.
    ///
    /// One is the ordinary case. More than one means the link is a guess
    /// among several, and the reader deserves to know that before following
    /// it.
    pub candidates: usize,
}

/// Languages this build can parse. Anything else yields no structure rather
/// than a wrong one.
pub fn language_of(path: &str) -> Option<&'static str> {
    let language = hick_plugins::routing::language_id(path)?;
    match hick_plugins::registry().interface(language, hick_plugins::InterfaceKind::Structure)? {
        hick_plugins::Interface::Structure {
            language: label, ..
        } => Some(label(language)),
        _ => None,
    }
}

fn parser_for(language: &str) -> Option<Parser> {
    let canonical = hick_plugins::routing::language_id(language).unwrap_or(language);
    let hick_plugins::Interface::Structure { grammar, .. } =
        hick_plugins::registry().interface(canonical, hick_plugins::InterfaceKind::Structure)?
    else {
        return None;
    };
    let mut parser = Parser::new();
    parser.set_language(&grammar(canonical)?).ok()?;
    Some(parser)
}

pub fn enclosing_selection(path: &str, source: &str, from: usize, to: usize) -> Option<(usize, usize)> {
    let selected = selection_byte_range(source, from, to)?;
    let range = enclosing_selection_bytes(path, source, selected)?;
    Some((source.get(..range.start)?.encode_utf16().count(), source.get(..range.end)?.encode_utf16().count()))
}

pub const SYNTAX_SELECTION_LIMIT: usize = 512 * 1024;

fn selection_boundary(source: &str, byte: usize) -> bool {
    source.is_char_boundary(byte) && (byte == 0 || source.as_bytes().get(byte - 1..=byte) != Some(b"\r\n"))
}

pub fn selection_byte_range(source: &str, from: usize, to: usize) -> Option<std::ops::Range<usize>> {
    if source.len() > SYNTAX_SELECTION_LIMIT || from > to {
        return None;
    }
    let byte_at = |offset| {
        let mut position = 0;
        for (byte, ch) in source.char_indices() {
            if position == offset {
                return selection_boundary(source, byte).then_some(byte);
            }
            position += ch.len_utf16();
            if position > offset {
                return None;
            }
        }
        (position == offset).then_some(source.len())
    };
    Some(byte_at(from)?..byte_at(to)?)
}

pub fn enclosing_selection_bytes(
    path: &str,
    source: &str,
    selected: std::ops::Range<usize>,
) -> Option<std::ops::Range<usize>> {
    SelectionSyntax::parse(path, source)?.enclosing(selected)
}

/// One syntax tree can serve all the selections from the same draft.
pub struct SelectionSyntax<'a> {
    source: &'a str,
    tree: tree_sitter::Tree,
}

impl<'a> SelectionSyntax<'a> {
    pub fn parse(path: &str, source: &'a str) -> Option<Self> {
        if source.len() > SYNTAX_SELECTION_LIMIT { return None; }
        let mut parser = parser_for(path)?;
        #[allow(deprecated)]
        parser.set_timeout_micros(100_000);
        Some(Self { source, tree: parser.parse(source, None)? })
    }

    pub fn enclosing(&self, selected: std::ops::Range<usize>) -> Option<std::ops::Range<usize>> {
        enclosing_node(self.source, &self.tree, selected)
    }
}

fn enclosing_node(source: &str, tree: &tree_sitter::Tree, selected: std::ops::Range<usize>) -> Option<std::ops::Range<usize>> {
    if selected.start > selected.end
        || !selection_boundary(source, selected.start) || !selection_boundary(source, selected.end)
    {
        return None;
    }
    let (start, end) = (selected.start, selected.end);
    let root = tree.root_node();
    let mut best = None;
    for offset in [Some(start).filter(|byte| *byte < source.len()), start.checked_sub(1)].into_iter().flatten() {
        let mut node = root.named_descendant_for_byte_range(offset, offset + 1);
        while let Some(candidate) = node.filter(|node| node.parent().is_some()) {
            let range = candidate.byte_range();
            if !candidate.is_error() && range.start <= start && range.end >= end
                && (range.start < start || range.end > end)
                && selection_boundary(source, range.start) && selection_boundary(source, range.end)
            {
                if best.as_ref().is_none_or(|previous: &std::ops::Range<usize>| range.len() < previous.len()) {
                    best = Some(range);
                }
                break;
            }
            node = candidate.parent();
        }
    }
    best
}

/// Node kinds that introduce a name, per language family.
///
/// Kept as a table rather than a query file: the set is small, it is the same
/// shape in every grammar tree-sitter ships, and a `.scm` query file would be
/// one more thing to keep in step with a grammar upgrade.
fn definition_kind(node_kind: &str) -> Option<&'static str> {
    Some(match node_kind {
        "function_definition" | "function_declaration" | "function_item" | "declaration" | "field_declaration" => "function",
        "class_definition" | "class_declaration" | "class_specifier" | "class" => "class",
        "namespace_definition" => "namespace",
        "module" => "module",
        "object_declaration" => "object",
        "method_definition" | "method_declaration" | "method" | "singleton_method" => "method",
        "constructor_declaration" | "compact_constructor_declaration" => "constructor",
        "struct_item" | "struct_declaration" | "struct_specifier" => "struct",
        "record_declaration" => "record",
        "property_declaration" => "property",
        "delegate_declaration" => "delegate",
        "event_declaration" => "event",
        "enum_item" | "enum_declaration" | "enum_specifier" => "enum",
        "trait_item" => "trait",
        "impl_item" => "impl",
        "interface_declaration" | "annotation_type_declaration" => "interface",
        "type_alias_declaration" | "type_alias" | "alias_declaration" | "type_spec" | "type_item" => "type",
        "const_item" | "static_item" => "const",
        _ => return None,
    })
}

/// One local outline entry. Its positions select the identifier in UTF-16.
pub struct OutlineEntry {
    pub name: String,
    pub kind: &'static str,
    pub start: (u32, u32),
    pub end: (u32, u32),
}

/// In C and C++, the declarator nearest the name decides whether it names a
/// function. An outer function declarator can also describe a pointer variable.
fn native_callable_name(mut node: Node<'_>) -> Option<Node<'_>> {
    let mut callable = false;
    for _ in 0..32 {
        match node.kind() {
            "function_declarator" => {
                callable = true;
                node = node.child_by_field_name("declarator")?;
            }
            "pointer_declarator" | "array_declarator" => {
                callable = false;
                node = node.child_by_field_name("declarator")?;
            }
            "reference_declarator" | "parenthesized_declarator" => {
                if node.kind() == "reference_declarator" { callable = false; }
                let mut children = node.walk();
                node = node.named_children(&mut children)
                    .find(|child| !child.is_extra() && child.kind() != "ms_call_modifier")?;
            }
            "qualified_identifier" => node = node.child_by_field_name("name")?,
            "identifier" | "field_identifier" | "operator_name" | "destructor_name" => {
                return callable.then_some(node);
            }
            _ => return None,
        }
    }
    None
}

/// Walk declarator siblings independently so one pointer variable cannot
/// hide the functions declared in the same statement.
fn definition_names<'tree, 'cursor>(
    node: Node<'tree>,
    cursor: &'cursor mut tree_sitter::TreeCursor<'tree>,
) -> impl Iterator<Item = (Node<'tree>, Node<'tree>)> + 'cursor {
    let native = matches!(node.kind(), "function_definition" | "declaration" | "field_declaration")
        && node.child_by_field_name("declarator").is_some();
    let declarations = native.then(|| node.children_by_field_name("declarator", cursor));
    let ordinary = (!native).then(|| name_node(node)).flatten().map(|name| (name, node));
    declarations.into_iter().flatten().filter_map(move |declarator| {
        let name = native_callable_name(declarator)?;
        let span = if node.kind() == "function_definition" { node } else { declarator };
        Some((name, span))
    }).chain(ordinary)
}

/// Resolve the grammar's declared name without inspecting references.
fn name_node(node: Node<'_>) -> Option<Node<'_>> {
    if matches!(node.kind(), "class_specifier" | "struct_specifier" | "enum_specifier")
        && node.child_by_field_name("body").is_none()
    {
        return None;
    }
    if let Some(name) = node.child_by_field_name("name") {
        return Some(name);
    }
    if node.kind() == "type_alias" {
        return node.child_by_field_name("type");
    }
    let mut cursor = node.walk();
    let declaration = if node.kind() == "property_declaration" {
        node.named_children(&mut cursor).find(|child| child.kind() == "variable_declaration")?
    } else {
        node
    };
    let mut cursor = declaration.walk();
    declaration.named_children(&mut cursor).find(|child| child.kind().contains("identifier"))
}

pub fn supports_outline(language: &str) -> bool {
    hick_plugins::registry().interface(language, hick_plugins::InterfaceKind::Structure).is_some()
}

pub fn outline(language: &str, source: &str) -> Option<Vec<OutlineEntry>> {
    if source.len() > 512 * 1024 {
        return None;
    }
    let mut parser = parser_for(language)?;
    #[allow(deprecated)]
    parser.set_timeout_micros(100_000);
    let tree = parser.parse(source, None)?;
    let lines = source.split('\n').collect::<Vec<_>>();
    let position = |point: tree_sitter::Point| {
        let prefix = lines.get(point.row)?.get(..point.column)?;
        Some((point.row as u32, prefix.encode_utf16().count() as u32))
    };
    let mut result = Vec::new();
    let mut cursor = tree.walk();
    loop {
        let node = cursor.node();
        if let Some(kind) = definition_kind(node.kind()) {
            let mut children = node.walk();
            for (name, _) in definition_names(node, &mut children) {
                if name.is_missing() { continue; }
                let (Some(start), Some(end)) = (position(name.start_position()), position(name.end_position())) else { continue; };
                if result.len() == 4096 { return None; }
                result.push(OutlineEntry { name: source.get(name.byte_range())?.into(), kind, start, end });
            }
        }
        if cursor.goto_first_child() {
            continue;
        }
        while !cursor.goto_next_sibling() {
            if !cursor.goto_parent() {
                return Some(result);
            }
        }
    }
}


fn call_reference(node: Node<'_>, source: &str, language: &str) -> Option<Reference> {
    let callee = node.child_by_field_name("function")?;
    let (name, line) = match node.kind() {
        "invocation_expression" if language == "csharp" => {
            let name = if callee.kind() == "member_access_expression" {
                callee.child_by_field_name("name")?
            } else {
                callee
            };
            let name = if name.kind() == "generic_name" { name.named_child(0)? } else { name };
            if name.kind() != "identifier" {
                return None;
            }
            (source.get(name.byte_range())?.trim_start_matches('@'), name.start_position().row)
        }
        "call" | "call_expression" => {
            let text = source.get(callee.byte_range())?;
            (text.rsplit(['.', ':']).next()?, callee.start_position().row)
        }
        _ => return None,
    };
    (!name.is_empty() && name.chars().all(|c| c.is_alphanumeric() || c == '_'))
        .then(|| Reference { name: name.into(), line })
}

fn walk(node: Node, source: &str, out: &mut FileStructure, depth: usize) {
    // A depth bound rather than recursion the tree could exhaust: a generated
    // file with pathological nesting must not take the process down.
    if depth > 200 {
        return;
    }
    if let Some(kind) = definition_kind(node.kind()) {
        let mut children = node.walk();
        for (name, span) in definition_names(node, &mut children) {
            let Some(name) = source.get(name.byte_range()).filter(|name| !name.is_empty()) else { continue; };
            let name = if out.language == "csharp" { name.trim_start_matches('@') } else { name };
            out.definitions.push(Definition {
                name: name.into(),
                kind: kind.into(),
                start_line: span.start_position().row,
                end_line: span.end_position().row,
            });
        }
    }

    if let Some(reference) = call_reference(node, source, &out.language) {
        out.references.push(reference);
    }

    let mut cursor = node.walk();
    for child in node.children(&mut cursor) {
        walk(child, source, out, depth + 1);
    }
}

/// Parse one file. Returns `None` for a language this build cannot read —
/// never a guess.
pub fn analyze(path: &str, source: &str) -> Option<FileStructure> {
    let language = language_of(path)?;
    let mut parser = parser_for(language)?;
    let tree: Tree = parser.parse(source, None)?;
    let mut out = FileStructure {
        path: path.to_string(),
        language: language.to_string(),
        ..Default::default()
    };
    walk(tree.root_node(), source, &mut out, 0);
    Some(out)
}

/// Resolve references to definitions by name across a set of files.
///
/// Self-links are dropped: a recursive function referring to itself is true
/// and useless to draw. Everything else is kept, with the number of
/// candidates carried along so the caller can say "one of three" rather than
/// implying certainty.
pub fn resolve(files: &[FileStructure]) -> Vec<StructuralLink> {
    let mut by_name: std::collections::HashMap<&str, Vec<(&str, &Definition)>> =
        std::collections::HashMap::new();
    for file in files {
        for def in &file.definitions {
            by_name
                .entry(def.name.as_str())
                .or_default()
                .push((file.path.as_str(), def));
        }
    }

    let mut out = Vec::new();
    for file in files {
        for reference in &file.references {
            let Some(targets) = by_name.get(reference.name.as_str()) else {
                continue;
            };
            for (path, def) in targets {
                let same_place = *path == file.path
                    && reference.line >= def.start_line
                    && reference.line <= def.end_line;
                if same_place {
                    continue;
                }
                out.push(StructuralLink {
                    from_path: file.path.clone(),
                    from_line: reference.line,
                    to_path: (*path).to_string(),
                    to_line: def.start_line,
                    name: reference.name.clone(),
                    candidates: targets.len(),
                });
            }
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn enclosing_selection_climbs_python_nodes_in_utf16() {
        let source = "note = '🧪'; total = combine(alpha, beta)\r\n";
        let at = |needle: &str| source[..source.find(needle).unwrap()].encode_utf16().count();
        let alpha = at("alpha");
        let arguments = (at("("), at(")") + 1);
        assert_eq!(enclosing_selection("main.py", source, alpha + 2, alpha + 2), Some((alpha, alpha + 5)));
        assert_eq!(enclosing_selection("main.py", source, alpha, alpha + 5), Some(arguments));
        assert_eq!(enclosing_selection("main.py", source, arguments.0, arguments.1), Some((at("combine"), arguments.1)));
        assert_eq!(enclosing_selection("main.py", source, at("🧪") + 1, at("🧪") + 1), None);
        assert_eq!(enclosing_selection("main.py", source, at("\n"), at("\n")), None);
        assert_eq!(enclosing_selection("main.unknown", source, alpha, alpha + 5), None);
    }

    const PY: &str = r#"
def load(path):
    return open(path).read()

def summarise(path):
    text = load(path)
    return len(text)

class Report:
    def render(self):
        return summarise("x")
"#;

    #[test]
    fn finds_python_definitions_with_their_extent() {
        let s = analyze("a.py", PY).unwrap();
        let names: Vec<_> = s.definitions.iter().map(|d| d.name.as_str()).collect();
        assert!(names.contains(&"load"), "{names:?}");
        assert!(names.contains(&"summarise"), "{names:?}");
        assert!(names.contains(&"Report"), "{names:?}");
        assert!(names.contains(&"render"), "{names:?}");

        let load = s.definitions.iter().find(|d| d.name == "load").unwrap();
        assert_eq!(load.kind, "function");
        assert!(
            load.end_line > load.start_line,
            "a definition spans its body"
        );
    }

    #[test]
    fn collects_calls_and_not_every_bare_identifier() {
        let s = analyze("a.py", PY).unwrap();
        let names: Vec<_> = s.references.iter().map(|r| r.name.as_str()).collect();
        assert!(names.contains(&"load"));
        assert!(names.contains(&"summarise"));
        // `path` and `text` are locals, not references worth navigating to.
        assert!(!names.contains(&"path"), "{names:?}");
        assert!(!names.contains(&"text"), "{names:?}");
    }

    #[test]
    fn resolves_a_call_to_the_definition_that_shares_its_name() {
        let s = analyze("a.py", PY).unwrap();
        let links = resolve(&[s]);
        let to_load: Vec<_> = links.iter().filter(|l| l.name == "load").collect();
        assert_eq!(to_load.len(), 1, "{links:?}");
        assert_eq!(to_load[0].candidates, 1);
        assert_eq!(to_load[0].to_line, 1, "the def line");
    }

    #[test]
    fn resolves_across_files() {
        let a = analyze("lib.py", "def helper():\n    return 1\n").unwrap();
        let b = analyze("main.py", "def main():\n    return helper()\n").unwrap();
        let links = resolve(&[a, b]);
        let link = links.iter().find(|l| l.name == "helper").unwrap();
        assert_eq!(link.from_path, "main.py");
        assert_eq!(link.to_path, "lib.py");
    }

    #[test]
    fn says_how_many_definitions_a_name_could_mean() {
        // The honest failure mode of name matching: two `render`s, and the
        // link cannot tell which. It reports the ambiguity rather than
        // picking one and looking certain.
        let a = analyze("a.py", "def render():\n    return 1\n").unwrap();
        let b = analyze("b.py", "def render():\n    return 2\n").unwrap();
        let c = analyze("c.py", "def go():\n    return render()\n").unwrap();
        let links = resolve(&[a, b, c]);
        let from_c: Vec<_> = links.iter().filter(|l| l.from_path == "c.py").collect();
        assert_eq!(from_c.len(), 2, "both candidates are offered");
        for link in from_c {
            assert_eq!(link.candidates, 2, "and each says the name is ambiguous");
        }
    }

    #[test]
    fn a_recursive_call_does_not_link_to_itself() {
        let s = analyze("r.py", "def loop(n):\n    return loop(n - 1)\n").unwrap();
        let links = resolve(&[s]);
        assert!(links.is_empty(), "{links:?}");
    }

    #[test]
    fn reads_rust_and_typescript_too() {
        let rust = analyze("m.rs", "fn helper() -> u8 { 1 }\nfn main() { helper(); }\n").unwrap();
        assert_eq!(rust.language, "rust");
        let links = resolve(&[rust]);
        assert_eq!(links.iter().filter(|l| l.name == "helper").count(), 1);

        let ts = analyze(
            "m.ts",
            "export function helper(): number { return 1; }\nfunction main() { helper(); }\n",
        )
        .unwrap();
        assert_eq!(ts.language, "typescript");
        assert!(ts.definitions.iter().any(|d| d.name == "helper"));
    }

    #[test]
    fn offline_outline_uses_registered_java_kotlin_ruby_and_lua_grammars() {
        let fixtures: &[(&str, &str, &[(&str, &str)])] = &[
            ("java", "class Example { Example() {} void run() {} }", &[("Example", "class"), ("Example", "constructor"), ("run", "method")]),
            ("kotlin", "typealias Label = String\nobject Example { val title: Label = \"x\"; fun run() {} }", &[("Label", "type"), ("Example", "object"), ("title", "property"), ("run", "function")]),
            ("ruby", "module Example\n  def self.run; end\n  def instance?; end\nend", &[("Example", "module"), ("run", "method"), ("instance?", "method")]),
            ("lua", "function Example.run() end\nlocal function helper() end", &[("Example.run", "function"), ("helper", "function")]),
        ];
        for &(language, source, expected) in fixtures {
            let entries = outline(language, source).unwrap();
            let actual = entries.iter().map(|item| (item.name.as_str(), item.kind)).collect::<Vec<_>>();
            assert_eq!(actual, expected, "{language}");
            for entry in entries {
                let line = source.lines().nth(entry.start.0 as usize).unwrap();
                let selected = line.encode_utf16().skip(entry.start.1 as usize)
                    .take((entry.end.1 - entry.start.1) as usize).collect::<Vec<_>>();
                assert_eq!(String::from_utf16(&selected).unwrap(), entry.name, "{language}");
            }
        }
    }

    #[test]
    fn native_outlines_find_c_cpp_and_go_declarations_at_their_source_names() {
        let fixtures: &[(&str, &str, &[(&str, &str)])] = &[
            ("c", "struct Item { int value; };\nint proto(void);\nint (*callback)(int);\nint *read(void) { return 0; }",
                &[("Item", "struct"), ("proto", "function"), ("read", "function")]),
            ("cpp", "namespace tools { class Item { int run(); }; }\nint tools::Item::run() { return 0; }",
                &[("tools", "namespace"), ("Item", "class"), ("run", "function"), ("run", "function")]),
            ("go", "package p\ntype Item struct{}\nfunc (Item) Run() {}\nfunc Read() {}\n",
                &[("Item", "type"), ("Run", "method"), ("Read", "function")]),
        ];
        for &(language, source, expected) in fixtures {
            let entries = outline(language, source).unwrap();
            let actual = entries.iter().map(|item| (item.name.as_str(), item.kind)).collect::<Vec<_>>();
            assert_eq!(actual, expected, "{language}");
            for entry in entries {
                let line = source.lines().nth(entry.start.0 as usize).unwrap();
                assert_eq!(&line[entry.start.1 as usize..entry.end.1 as usize], entry.name, "{language}");
            }
        }
    }

    #[test]
    fn c_family_outline_and_graph_list_functions_after_other_declarators() {
        let cases = [
            ("c", "lib.c", "int (*callback)(int),\n    first(void),\n    *second(void);\n", [("first", (1, 4)), ("second", (2, 5))]),
            ("cpp", "lib.hpp", "struct Library {\n    int field, first(),\n        (*callback)(int), second();\n};\n", [("first", (1, 15)), ("second", (2, 26))]),
        ];
        for (language, path, source, expected) in cases {
            let entries = outline(language, source).unwrap();
            let functions = entries.iter().filter(|item| item.kind == "function")
                .map(|item| (item.name.as_str(), item.start)).collect::<Vec<_>>();
            assert_eq!(functions, expected, "{language}");
            let structure = analyze(path, source).unwrap();
            let functions = structure.definitions.iter().filter(|item| item.kind == "function")
                .map(|item| (item.name.as_str(), item.start_line as u32)).collect::<Vec<_>>();
            assert_eq!(functions, expected.map(|(name, (line, _))| (name, line)), "{language}");
        }
    }

    #[test]
    fn an_unknown_language_gets_no_structure_rather_than_a_wrong_one() {
        assert!(analyze("notes.md", "# hello\n").is_none());
        assert!(analyze("Makefile", "all:\n\techo hi\n").is_none());
    }

    #[test]
    fn a_file_that_does_not_parse_still_yields_what_it_can() {
        // Tree-sitter recovers from errors, which is the property that makes
        // this usable while somebody is typing.
        let s = analyze("broken.py", "def good():\n    return 1\n\ndef bad(:\n").unwrap();
        assert!(s.definitions.iter().any(|d| d.name == "good"));
    }
}
