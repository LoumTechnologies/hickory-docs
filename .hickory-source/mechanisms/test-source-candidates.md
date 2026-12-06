<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Find source test candidates without running project code

For language-provider maintainers adding source test discovery without executing project code.

Source-adjacent controls need facts from the source currently being edited. Runner discovery is an explicit operation because collecting tests can execute project code. Language capabilities therefore provide a separate source detector beside their command planner. Tree-sitter recognizes declarations/calls for Python, Rust and JavaScript/TypeScript without matching examples inside strings or comments. C# and Go use registered syntax grammars for source candidates. Dynamic or escaped JavaScript names require runner discovery instead of inventing a concrete test filter. Every candidate has a UTF-16 source position and a confidence; none is execution evidence. Bound input and candidate counts, and retain incomplete-syntax/heuristic notices.

## Name what source can establish

A source candidate carries the name and position we actually read, an optional declaration/family name filter, and the confidence of the detector. It is not a confirmed runner case ID or a test result. Syntax completeness says only whether the source grammar reported errors.

<ui:copy id="test-source-candidate-types">
//! Source candidates are not a runner's discovered test identities.
use serde::{Deserialize, Serialize};
use tree_sitter::{Node, Parser};
pub type Detector = fn(&str, &str) -> Result<CandidateScan, String>;
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Confidence {
    Syntax,
    Heuristic,
    Dynamic,
}
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct TestCandidate {
    pub line: u32,
    pub character: u32,
    pub byte: usize,
    pub name: String,
    /// A provider-planned declaration/family filter, never a confirmed runner case ID.
    pub name_filter: Option<String>,
    pub confidence: Confidence,
}
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct CandidateScan {
    pub candidates: Vec<TestCandidate>,
    pub syntax_complete: bool,
    pub notices: Vec<String>,
}
struct Found {
    byte: usize,
    name: String,
    filter: Option<String>,
    confidence: Confidence,
}
type Extractor = for<'a> fn(Node<'a>, &str) -> Option<Found>;
</ui:copy>

## Bound parsing and positions

Build UTF-16 positions from exact UTF-8 source offsets after sorting and deduplicating. Parse at most 2 MiB with a one-second parser budget and a bounded result count. An error or exceeded limit is an unavailable capability with a next step, not a clean-file verdict. Grammar errors retain readable candidates with a partial-analysis notice.

<ui:copy id="test-source-candidate-parser">
fn finish(
    source: &str,
    mut found: Vec<Found>,
    syntax_complete: bool,
    notices: Vec<String>,
) -> Result<CandidateScan, String> {
    if found.len() > 10000 {
        return Err(
            "More than 10,000 source test candidates. Narrow the file or use runner discovery."
                .into(),
        );
    }
    let mut lines = vec![0];
    lines.extend(source.match_indices('\n').map(|(byte, _)| byte + 1));
    found.sort_by(|a, b| a.byte.cmp(&b.byte).then(a.name.cmp(&b.name)));
    found.dedup_by(|a, b| a.byte == b.byte && a.name == b.name);
    let candidates = found
        .into_iter()
        .filter_map(|item| {
            if item.name.is_empty() || !source.is_char_boundary(item.byte) {
                return None;
            }
            let row = lines
                .partition_point(|start| *start <= item.byte)
                .checked_sub(1)?;
            Some(TestCandidate {
                line: row as u32 + 1,
                character: source[lines[row]..item.byte].encode_utf16().count() as u32,
                byte: item.byte,
                name: item.name,
                name_filter: item.filter,
                confidence: item.confidence,
            })
        })
        .collect();
    Ok(CandidateScan {
        candidates,
        syntax_complete,
        notices,
    })
}
fn parse_candidate_tree(source: &str, grammar: &tree_sitter::Language) -> Result<tree_sitter::Tree, String> {
    if source.len() > 2 * 1024 * 1024 {
        return Err("Source test analysis supports up to 2 MiB. Use project runner discovery for this file.".into());
    }
    let mut parser = Parser::new();
    parser
        .set_language(grammar)
        .map_err(|e| format!("Source grammar unavailable: {e}. Reinstall language support."))?;
    #[allow(deprecated)]
    parser.set_timeout_micros(1_000_000);
    parser
        .parse(source, None)
        .ok_or_else(|| "Source test analysis timed out. Use runner discovery or narrow the file.".into())
}
fn source_grammar(language: &str) -> Result<tree_sitter::Language, String> {
    if let Some(crate::Interface::Structure { grammar, .. }) =
        crate::registry().interface(language, crate::InterfaceKind::Structure)
        && let Some(grammar) = grammar(language)
    {
        return Ok(grammar);
    }
    Err(format!("No source grammar for {language}. Use runner discovery."))
}

fn syntax(language: &str, source: &str, extract: Extractor) -> Result<CandidateScan, String> {
    scan_grammar(source, &source_grammar(language)?, extract)
}
fn scan_grammar(source: &str, grammar: &tree_sitter::Language, extract: Extractor) -> Result<CandidateScan, String> {
    let tree = parse_candidate_tree(source, grammar)?;
    let complete = !tree.root_node().has_error();
    let mut stack = vec![tree.root_node()];
    let mut found = vec![];
    while let Some(node) = stack.pop() {
        if let Some(item) = extract(node, source) {
            found.push(item);
            if found.len() > 10000 {
                break;
            }
        }
        let mut cursor = node.walk();
        stack.extend(node.named_children(&mut cursor));
    }
    finish(
        source,
        found,
        complete,
        if complete {
            vec![]
        } else {
            vec!["Source has syntax errors; candidates may be incomplete. Correct the source or use runner discovery.".into()]
        },
    )
}
fn text<'a>(node: Node<'_>, source: &'a str) -> Option<&'a str> {
    source.get(node.byte_range())
}
fn named(node: Node<'_>, source: &str) -> Option<Found> {
    let name = node.child_by_field_name("name")?;
    let value = text(name, source)?.to_string();
    Some(Found {
        byte: name.start_byte(),
        name: value.clone(),
        filter: Some(value),
        confidence: Confidence::Syntax,
    })
}
</ui:copy>

## Find Python declarations in the syntax tree

Python function declarations must start with test_. Walking real syntax excludes strings and comments. Declarations nested inside another function are not static module/class candidates. Decorators and class methods remain source declarations; explicit runner discovery decides which cases the project actually collects.

Ruby uses the same bounded tree walk for explicit Minitest subclasses.
A method gets its class-qualified filter from lexical class and module
declarations. Dynamic registration and executable namespace expressions
do not supply a source name filter.

Lua uses the syntax tree to read literal Busted `it` declarations. Follow
`describe` callback bodies outward to form the runner's space-separated name.
Comments, escaped labels and dynamic groups require runner discovery.

Bats preprocesses declarations line by line before Bash parses the result.
Recognize ordinary quoted `@test` descriptions and explicit Bash functions
with a `# @test` marker. These are static candidates. Dynamic registrations
remain the runner's responsibility.

<ui:copy id="test-source-python-candidates">
/// Match statically named tests and describe groups whose callbacks directly
/// contain their declarations. Dynamic contexts have no proven runner name.
fn busted_call<'a>(node: Node<'_>, source: &'a str, callee: &str) -> Option<&'a str> {
    if node.kind() != "function_call" || text(node.child_by_field_name("name")?, source)? != callee {
        return None;
    }
    let args = node.child_by_field_name("arguments")?;
    let mut cursor = args.walk();
    let mut args = args.named_children(&mut cursor).filter(|child| child.kind() != "comment");
    let label = args.next().filter(|child| child.kind() == "string")?;
    args.next().filter(|child| child.kind() == "function_definition")?;
    if args.next().is_some() {
        return None;
    }
    let value = text(label.child_by_field_name("content")?, source)?;
    (!value.is_empty() && !value.contains('\\') && !value.chars().any(char::is_control)).then_some(value)
}

/// Bats recognizes line declarations before normal Bash parsing. Match
/// ordinary quoted descriptions and the explicit Bash comment syntax.
pub fn bats(_language: &str, source: &str) -> Result<CandidateScan, String> {
    if source.len() > 2 * 1024 * 1024 {
        return Err("Source test analysis supports up to 2 MiB. Narrow the Bats file.".into());
    }
    static HEADER: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r#"^[ \t]*@test[ \t]+(?:"([^"]+)"|'([^']+)')[ \t]+\{"#).unwrap()
    });
    static FUNCTION: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^[ \t]*(?:function[ \t]+)?([A-Za-z_][A-Za-z0-9_]*)[ \t]*(?:\(\))?[ \t]+\{[ \t]+#[ \t]*@test[ \t]*$").unwrap()
    });
    let mut start = 0;
    let mut found = Vec::new();
    for line in source.split_inclusive('\n') {
        let row = line.trim_end_matches(['\r', '\n']);
        let name = HEADER.captures(row).and_then(|m| m.get(1).or_else(|| m.get(2)))
            .or_else(|| FUNCTION.captures(row).and_then(|m| m.get(1)));
        if let Some(label) = name.filter(|m| !m.as_str().chars().any(char::is_control)) {
            let value = label.as_str().to_owned();
            found.push(Found {
                byte: start + label.start(),
                name: value.clone(),
                filter: Some(value),
                confidence: Confidence::Heuristic,
            });
            if found.len() > 10000 { break; }
        }
        start += line.len();
    }
    finish(source, found, false, vec!["Static Bats declarations only. Dynamically registered cases need runner discovery.".into()])
}

pub fn lua(language: &str, source: &str) -> Result<CandidateScan, String> {
    syntax(language, source, |node, source| {
        let label = busted_call(node, source, "it")?;
        let mut names = vec![label];
        let mut owner = node.parent()?;
        while owner.kind() == "block" {
            let callback = owner.parent().filter(|node| node.kind() == "function_definition")?;
            let args = callback.parent().filter(|node| node.kind() == "arguments")?;
            let group = args.parent()?;
            names.push(busted_call(group, source, "describe")?);
            owner = group.parent()?;
        }
        if owner.kind() != "chunk" {
            return None;
        }
        names.reverse();
        let qualified = names.join(" ");
        Some(Found { byte: node.start_byte(), name: qualified.clone(), filter: Some(qualified), confidence: Confidence::Syntax })
    })
}

pub fn ruby(language: &str, source: &str) -> Result<CandidateScan, String> {
    syntax(language, source, |node, source| {
        if node.kind() != "method" {
            return None;
        }
        let body = node.parent().filter(|parent| parent.kind() == "body_statement")?;
        let class = body.parent().filter(|parent| parent.kind() == "class")?;
        let superclass = class.child_by_field_name("superclass")?.named_child(0)?;
        if !matches!(text(superclass, source)?, "Minitest::Test" | "::Minitest::Test") {
            return None;
        }
        let mut item = named(node, source)?;
        if !item.name.starts_with("test_")
            || !item.name.bytes().all(|byte| byte.is_ascii_alphanumeric() || byte == b'_')
        {
            return None;
        }
        let mut namespaces = vec![text(class.child_by_field_name("name")?, source)?];
        let mut owner = class.parent()?;
        while owner.kind() == "body_statement" {
            let enclosing = owner.parent()?;
            if !matches!(enclosing.kind(), "class" | "module") { return None; }
            let constant = enclosing.child_by_field_name("name")?.kind() == "constant";
            if !constant { return None; }
            namespaces.push(text(enclosing.child_by_field_name("name")?, source)?);
            owner = enclosing.parent()?;
        }
        if owner.kind() != "program" || (namespaces.len() > 1 && namespaces[0].contains("::")) {
            return None;
        }
        namespaces.reverse();
        let class_name = namespaces.join("::");
        let class_name = class_name.strip_prefix("::").unwrap_or(&class_name);
        if !class_name.split("::").all(|part| {
            part.as_bytes().first().is_some_and(u8::is_ascii_uppercase)
                && part.bytes().all(|byte| byte.is_ascii_alphanumeric() || byte == b'_')
        }) {
            return None;
        }
        item.name = format!("{class_name}#{}", item.name);
        item.filter = Some(item.name.clone());
        Some(item)
    })
}

</ui:copy>

### Identify PHPUnit methods without running PHP

Resolve explicit namespace imports and base classes in the saved syntax tree.
Offer a concrete public method only when its class directly extends PHPUnit's
`TestCase` and the method uses its test naming convention or Test attribute.
The complete namespace, class and method form the runner selector.

<ui:copy id="phpunit-detector">
pub(crate) fn php_identifier(name: &str) -> bool {
    name.as_bytes().first().is_some_and(|first| first.is_ascii_alphabetic() || *first == b'_')
        && name.bytes().all(|byte| byte.is_ascii_alphanumeric() || byte == b'_')
}

fn php_child<'tree>(node: Node<'tree>, kind: &str) -> Option<Node<'tree>> {
    let mut cursor = node.walk();
    node.named_children(&mut cursor).find(|child| child.kind() == kind)
}

fn phpunit_method(node: Node<'_>, source: &str) -> Option<Found> {
    if node.kind() != "method_declaration" || node.child_by_field_name("body").is_none()
        || php_child(node, "static_modifier").is_some()
        || php_child(node, "visibility_modifier")
            .and_then(|modifier| text(modifier, source))
            .is_some_and(|modifier| !modifier.eq_ignore_ascii_case("public"))
    {
        return None;
    }
    let body = node.parent()?;
    let class = body.parent().filter(|parent| parent.kind() == "class_declaration")?;
    if php_child(class, "abstract_modifier").is_some() { return None; }
    let parent = class.parent()?;
    let mut namespace = match parent.kind() {
        "program" => "",
        "compound_statement" => {
            let owner = parent.parent().filter(|owner| owner.kind() == "namespace_definition")?;
            owner.child_by_field_name("name").and_then(|name| text(name, source)).unwrap_or("")
        }
        _ => return None,
    };
    let mut imports = std::collections::HashMap::new();
    let mut preceding = class.prev_named_sibling();
    while let Some(sibling) = preceding {
        if sibling.kind() == "namespace_definition" {
            if sibling.child_by_field_name("body").is_none() {
                namespace = sibling.child_by_field_name("name").and_then(|name| text(name, source)).unwrap_or("");
            }
            break;
        }
        if sibling.kind() == "namespace_use_declaration" && sibling.child_by_field_name("type").is_none()
            && sibling.child_by_field_name("body").is_none()
        {
            let mut cursor = sibling.walk();
            for clause in sibling.named_children(&mut cursor).filter(|node| node.kind() == "namespace_use_clause") {
                if clause.child_by_field_name("type").is_some() { continue; }
                let path = text(clause.named_child(0)?, source)?.trim_start_matches('\\');
                let alias = clause.child_by_field_name("alias").and_then(|alias| text(alias, source))
                    .unwrap_or_else(|| path.rsplit('\\').next().unwrap_or(path));
                imports.entry(alias.to_ascii_lowercase()).or_insert(path);
            }
        }
        preceding = sibling.prev_named_sibling();
    }
    let resolve = |name: &str| {
        if let Some(absolute) = name.strip_prefix('\\') {
            return absolute.to_owned();
        }
        let (head, tail) = name.split_once('\\').unwrap_or((name, ""));
        if let Some(target) = imports.get(&head.to_ascii_lowercase()) {
            return if tail.is_empty() { (*target).to_owned() } else { format!("{target}\\{tail}") };
        }
        if namespace.is_empty() { name.to_owned() } else { format!("{namespace}\\{name}") }
    };
    let base = text(php_child(class, "base_clause")?.named_child(0)?, source)?;
    if !resolve(base).eq_ignore_ascii_case("PHPUnit\\Framework\\TestCase") { return None; }
    let mut item = named(node, source)?;
    let class_name = text(class.child_by_field_name("name")?, source)?;
    if !php_identifier(class_name) || !php_identifier(&item.name)
        || (!namespace.is_empty() && !namespace.split('\\').all(php_identifier))
    {
        return None;
    }
    let marked = node.child_by_field_name("attributes").is_some_and(|list| {
        let mut groups = list.walk();
        list.named_children(&mut groups).any(|group| {
            let mut attributes = group.walk();
            group.named_children(&mut attributes).any(|attribute| {
                attribute.kind() == "attribute" && attribute.named_child(0).and_then(|name| text(name, source))
                    .is_some_and(|name| resolve(name).eq_ignore_ascii_case("PHPUnit\\Framework\\Attributes\\Test"))
            })
        })
    });
    if !item.name.starts_with("test") && !marked { return None; }
    let owner = if namespace.is_empty() { class_name.to_owned() } else { format!("{namespace}\\{class_name}") };
    item.name = format!("{owner}::{}", item.name);
    item.filter = Some(item.name.clone());
    Some(item)
}

pub fn phpunit(_: &str, source: &str) -> Result<CandidateScan, String> {
    scan_grammar(source, &tree_sitter_php::LANGUAGE_PHP.into(), phpunit_method)
}

</ui:copy>

<ui:copy id="python-after-phpunit">
pub fn python(language: &str, source: &str) -> Result<CandidateScan, String> {
    syntax(language, source, |node, source| {
        if node.kind() != "function_definition" {
            return None;
        }
        let mut item = named(node, source)?;
        if !item.name.starts_with("test_") {
            return None;
        }
        let mut classes = Vec::new();
        let mut parent = node.parent();
        while let Some(at) = parent {
            if at.kind() == "function_definition" {
                return None;
            }
            if at.kind() == "class_definition" {
                classes.push(text(at.child_by_field_name("name")?, source)?.to_owned());
            }
            parent = at.parent()
        }
        classes.reverse();
        classes.push(item.name.clone());
        item.filter = Some(classes.join("::"));
        Some(item)
    })
}
</ui:copy>

### Check quoted examples and partial Python syntax

A quoted example and a function nested in a helper must not gain runnable marks. A valid declaration remains readable when a later syntax error makes the scan partial.

Python methods need their containing classes in the runner family filter. Bare
method names can select no test or the wrong family. Keep syntax confidence
separate from runner discovery and retain the qualified name without executing
imports or test code.

<ui:copy id="test-source-python-witness">
    #[test]
    fn bats_candidates_cover_both_static_header_forms_and_literal_names() {
        let source = "# @test \"comment\": ignored\r\n  @test \"adds [1]+$\" {\r\n  :\r\n}\r\nfunction valid_case { # @test\r\n  :\r\n}\r\n";
        let facts = detect("bats", source).unwrap();
        assert_eq!(facts.candidates.iter().map(|test| (test.line, test.name_filter.as_deref())).collect::<Vec<_>>(),
            [(2, Some(r"adds [1]+$")), (5, Some("valid_case"))]);
        assert!(!facts.syntax_complete);
    }

    #[test]
    fn lua_busted_names_follow_static_describe_contexts() {
        let source = r#"
-- it("not code", function() end)
describe("Outer", function()
    describe("Nested", function()
        it("chosen [1]+", function() end)
    end)
    it("chosen [1]+", function() end)
end)
describe(dynamic_name, function()
    it("unknown runner name", function() end)
end)
"#;
        let facts = detect("lua", source).unwrap();
        assert!(facts.syntax_complete);
        let names = facts.candidates.iter().map(|test| test.name_filter.as_deref().unwrap()).collect::<Vec<_>>();
        assert_eq!(names, ["Outer Nested chosen [1]+", "Outer chosen [1]+"]);
    }

    #[test]
    fn python_method_filters_preserve_their_class_family() {
        let source = "class TestFirst:\n    def test_same(self): pass\nclass TestSecond:\n    def test_same(self): pass\ndef test_plain(): pass\n";
        let found = detect("python", source).unwrap();
        let filters: Vec<_> = found
            .candidates
            .iter()
            .map(|item| item.name_filter.as_deref().unwrap())
            .collect();
        assert_eq!(
            filters,
            [
                "TestFirst::test_same",
                "TestSecond::test_same",
                "test_plain"
            ]
        );
    }

    #[test]
    fn python_candidates_exclude_examples_and_keep_partial_evidence() {
        let source = "example = \"\"\"\ndef test_example(): pass\n\"\"\"\ndef test_real():\n    pass\ndef helper():\n    def test_nested(): pass\n";
        let scan = detect("py", source).unwrap();
        assert_eq!(
            scan.candidates
                .iter()
                .map(|c| c.name.as_str())
                .collect::<Vec<_>>(),
            ["test_real"]
        );
        assert!(scan.syntax_complete);
        let item = &scan.candidates[0];
        assert!(
            source
                .lines()
                .nth(item.line as usize - 1)
                .unwrap()
                .contains("def test_real")
        );
        assert_eq!(item.name_filter.as_deref(), Some("test_real"));
        let broken = detect("python", "def test_kept():\n    pass\nif ???\n").unwrap();
        assert!(!broken.syntax_complete);
        assert!(!broken.notices.is_empty());
        assert!(
            broken
                .candidates
                .iter()
                .any(|item| item.name == "test_kept")
        );
    }
</ui:copy>

## Recognize Rust test attributes

Rust source marks come from an explicit test attribute next to a function, including common async and parameterized attributes. Documentation and intervening attributes do not move the mark away from the function name. A function-shaped example inside a string never becomes a test declaration.

<ui:copy id="test-source-rust-candidates">
pub fn rust(language: &str, source: &str) -> Result<CandidateScan, String> {
    syntax(language, source, |node, source| {
        if node.kind() != "function_item" {
            return None;
        }
        let mut sibling = node.prev_named_sibling();
        let mut test = false;
        while let Some(at) = sibling {
            match at.kind() {
                "line_comment" | "block_comment" => {}
                "attribute_item" => {
                    let value = text(at, source)?
                        .trim()
                        .trim_start_matches("#[")
                        .trim_end_matches(']')
                        .trim();
                    let path = value.split('(').next()?.trim();
                    if matches!(path, "test" | "tokio::test" | "async_std::test" | "rstest") {
                        test = true
                    }
                }
                _ => break,
            };
            sibling = at.prev_named_sibling();
        }
        test.then(|| named(node, source)).flatten()
    })
}
</ui:copy>

### Check attributes without mistaking string content for code

Two attributed functions should retain their own names despite documentation/ignore attributes. Ordinary functions and quoted examples must not appear in the result.

<ui:copy id="test-source-rust-witness">
    #[test]
    fn rust_candidates_follow_test_attributes_not_strings() {
        let source = "const EXAMPLE: &str = \"#[test] fn fake() {}\";\n#[test]\n#[ignore]\n/// docs\nfn first() {}\nfn ordinary() {}\n#[tokio::test]\nasync fn second() {}\n";
        let scan = detect("rust", source).unwrap();
        assert_eq!(
            scan.candidates
                .iter()
                .map(|c| c.name.as_str())
                .collect::<Vec<_>>(),
            ["first", "second"]
        );
        assert!(
            scan.candidates
                .iter()
                .all(|c| c.confidence == Confidence::Syntax)
        );
    }
</ui:copy>

## Keep JavaScript templates distinct from concrete filters

JavaScript/TypeScript candidates are test/it calls and recognized modifiers. A static unescaped literal can supply a family name filter. Parameter tables, interpolations, escaped literals and computed names require runner discovery instead of guessing a concrete case. The callee walk is bounded so deeply nested expressions cannot exhaust the host stack.

<ui:copy id="test-source-script-candidates">
fn literal_pattern(value: &str) -> String {
    let mut pattern = String::new();
    for scalar in value.chars() {
        if r"\^$.*+?()[]{}|".contains(scalar) {
            pattern.push('\\');
        }
        pattern.push(scalar);
    }
    pattern
}
fn test_callee(mut node: Node<'_>, source: &str) -> Option<bool> {
    let mut parameterized = false;
    for _ in 0..128 {
        match node.kind() {
            "identifier" => {
                return matches!(text(node, source), Some("test" | "it")).then_some(parameterized);
            }
            "member_expression" => {
                let property = node
                    .child_by_field_name("property")
                    .and_then(|n| text(n, source))?;
                if !matches!(
                    property,
                    "only" | "skip" | "todo" | "each" | "runIf" | "skipIf"
                ) {
                    return None;
                }
                parameterized |= property == "each";
                node = node.child_by_field_name("object")?;
            }
            "call_expression" => {
                node = node
                    .child_by_field_name("function")
                    .filter(|n| n.kind() == "member_expression")?;
            }
            _ => return None,
        }
    }
    None
}
pub fn javascript(language: &str, source: &str) -> Result<CandidateScan, String> {
    syntax(language, source, |node, source| {
        if node.kind() != "call_expression" {
            return None;
        }
        let callee = node.child_by_field_name("function")?;
        let parameterized = test_callee(callee, source)?;
        let args = node.child_by_field_name("arguments")?;
        let first = args.named_child(0)?;
        // Modifier factory setup does not itself declare a test case.
        if callee.kind() == "member_expression"
            && matches!(
                callee
                    .child_by_field_name("property")
                    .and_then(|n| text(n, source)),
                Some("each" | "runIf" | "skipIf")
            )
        {
            return None;
        }
        let raw = text(first, source)?;
        let quote = raw.as_bytes().first().copied();
        let literal = matches!(first.kind(), "string" | "template_string")
            && raw.len() >= 2
            && quote == raw.as_bytes().last().copied();
        let display = if literal {
            raw[1..raw.len() - 1].to_string()
        } else {
            "test(…)".into()
        };
        let dynamic = !literal || raw.contains('\\') || raw.contains("${") || parameterized;
        Some(Found {
            byte: node.start_byte(),
            name: if display.is_empty(){"(empty test name)".into()}else{display.clone()},
            filter: (!dynamic && !display.is_empty()).then(|| literal_pattern(&display)),
            confidence: if dynamic {
                Confidence::Dynamic
            } else {
                Confidence::Syntax
            },
        })
    })
}
</ui:copy>

### Check concrete and dynamic JavaScript families

A static modifier call can provide a filter. Parameterized/escaped names require discovery. A preceding emoji must count as two UTF-16 units, without changing the exact source byte offset.

<ui:copy id="test-source-script-witness">
    #[test]
    fn script_candidates_preserve_dynamic_names_and_utf16_positions() {
        let source = "// it('comment',()=>{});\nconst example=\"test('string',()=>{})\";\nit.only('works',()=>{});\ntest . each([[1]])('number %s',()=>{});\ntest('escaped\\nname',()=>{});\ntest . skipIf(false)('conditional',()=>{});\nit('total (tax)',()=>{});\n";
        let scan = detect("typescript", source).unwrap();
        assert_eq!(
            scan.candidates[..3]
                .iter()
                .map(|c| c.name.as_str())
                .collect::<Vec<_>>(),
            ["works", "number %s", "escaped\\nname"]
        );
        assert_eq!(scan.candidates[0].name_filter.as_deref(), Some("works"));
        assert!(
            scan.candidates[1..3]
                .iter()
                .all(|c| c.name_filter.is_none() && c.confidence == Confidence::Dynamic)
        );
        assert_eq!(scan.candidates.len(), 5);
        assert_eq!(
            scan.candidates[3].name_filter.as_deref(),
            Some("conditional")
        );
        assert_eq!(scan.candidates[4].name, "total (tax)");
        assert_eq!(
            scan.candidates[4].name_filter.as_deref(),
            Some(r"total \(tax\)")
        );
        let unicode = detect("javascript", "\"😀\"; it(\"shown\",()=>{});").unwrap();
        assert_eq!(unicode.candidates[0].byte, 8);
        assert_eq!(unicode.candidates[0].character, 6);
    }
    #[test]
    fn empty_script_names_need_runner_discovery_but_whitespace_filters_stay_literal(){let scan=javascript("javascript","test('',()=>{});test('   ',()=>{});").unwrap();assert_eq!(scan.candidates.len(),2);assert!(scan.candidates[0].name_filter.is_none());assert_eq!(scan.candidates[1].name_filter.as_deref(),Some("   "));}
</ui:copy>

## Read C# attributes and Go test signatures

Use the C# grammar to attach attributes to their method. An example inside a
comment or string has no method node. The attribute's final identifier allows
qualified names and the conventional `Attribute` suffix. Syntax can identify a
declaration while the runner still verifies its actual test identity. Go validates the function signature and resolves the literal testing import
before giving a candidate a runner name.

<ui:copy id="test-source-text-candidates">
/// C# source actions are anchored to the method name. Native test discovery
/// may instead report the start of its attribute list.
pub fn csharp_test_start(source: &str, line: u32, character: u32) -> Option<u32> {
    let mut rows = source.split_inclusive('\n');
    let start: usize = rows.by_ref().take(line.checked_sub(1)? as usize).map(str::len).sum();
    let row = rows.next()?;
    let mut column = 0u32;
    let offset = row.char_indices().find_map(|(byte, ch)| {
        let matches = column == character;
        column += ch.len_utf16() as u32;
        matches.then_some(byte)
    })?;
    let byte = start + offset;
    let tree = parse_candidate_tree(source, &source_grammar("csharp").ok()?).ok()?;
    let mut node = tree.root_node().named_descendant_for_byte_range(byte, byte + 1)?;
    loop {
        if node.kind() == "method_declaration" {
            return (csharp_test(node, source)?.byte == byte)
                .then_some(node.start_position().row as u32 + 1);
        }
        node = node.parent()?;
    }
}

fn csharp_test(node: Node<'_>, source: &str) -> Option<Found> {
    if node.kind() != "method_declaration" {
        return None;
    }
    let mut children = node.walk();
    let attributed = node.named_children(&mut children).any(|list| {
        if list.kind() != "attribute_list" {
            return false;
        }
        let mut children = list.walk();
        let mut attributes = list.named_children(&mut children);
        if attributes.next().is_some_and(|first| {
            first.kind() == "attribute_target_specifier"
                && !text(first, source).is_some_and(|target| target.trim_end_matches(':').trim() == "method")
        }) {
            return false;
        }
        let mut children = list.walk();
        list.named_children(&mut children).filter_map(|attribute| attribute.child_by_field_name("name")).any(|name| {
            let name = name.child_by_field_name("name").unwrap_or(name);
            text(name, source).is_some_and(|name| {
                let name = name.trim_start_matches('@');
                matches!(name.strip_suffix("Attribute").unwrap_or(name),
                    "Fact" | "Theory" | "Test" | "TestMethod" | "TestCase" | "TestCaseSource" | "DataTestMethod")
            })
        })
    });
    if !attributed {
        return None;
    }
    let mut result = named(node, source)?;
    result.filter = Some(result.name.trim_start_matches('@').to_owned());
    Some(result)
}

pub(crate) fn go_test_name(name: &str) -> bool {
    name.strip_prefix("Test").is_some_and(|suffix| {
        suffix.chars().next().is_none_or(|first| !first.is_lowercase())
            && suffix.chars().all(|character| character == '_' || character.is_alphanumeric())
    })
}

fn go_testing_imports<'a>(root: Node<'_>, source: &'a str) -> std::collections::HashSet<&'a str> {
    let mut cursor = root.walk();
    let mut pending = root.named_children(&mut cursor).filter(|node| node.kind() == "import_declaration").collect::<Vec<_>>();
    let mut names = std::collections::HashSet::new();
    while let Some(node) = pending.pop() {
        match node.kind() {
            "import_declaration" | "import_spec_list" => {
                let mut cursor = node.walk();
                pending.extend(node.named_children(&mut cursor));
            }
            "import_spec" if node.child_by_field_name("path").and_then(|path| text(path, source))
                .is_some_and(|path| matches!(path, "\"testing\"" | "`testing`")) =>
            {
                let name = node.child_by_field_name("name").and_then(|name| text(name, source)).unwrap_or("testing");
                if name != "_" { names.insert(name); }
            }
            _ => {}
        }
    }
    names
}

fn go_test(node: Node<'_>, source: &str, imports: &std::collections::HashSet<&str>) -> Option<Found> {
    if node.kind() != "function_declaration" || node.child_by_field_name("type_parameters").is_some() {
        return None;
    }
    if let Some(result) = node.child_by_field_name("result") {
        let mut cursor = result.walk();
        if result.kind() != "parameter_list" || result.named_children(&mut cursor).any(|child| !child.is_extra()) {
            return None;
        }
    }
    let candidate = named(node, source)?;
    if !go_test_name(&candidate.name) {
        return None;
    }
    let parameters = node.child_by_field_name("parameters")?;
    let mut cursor = parameters.walk();
    let mut declarations = parameters.named_children(&mut cursor).filter(|child| !child.is_extra());
    let parameter = declarations.next()?;
    if parameter.kind() != "parameter_declaration" || declarations.next().is_some() {
        return None;
    }
    let mut cursor = parameter.walk();
    if parameter.children_by_field_name("name", &mut cursor).nth(1).is_some() {
        return None;
    }
    let pointer = parameter.child_by_field_name("type")?;
    if pointer.kind() != "pointer_type" {
        return None;
    }
    let mut cursor = pointer.walk();
    let target = pointer.named_children(&mut cursor).find(|child| !child.is_extra())?;
    let valid = match target.kind() {
        "qualified_type" => {
            let package = text(target.child_by_field_name("package")?, source)?;
            imports.contains(package) && text(target.child_by_field_name("name")?, source)? == "T"
        }
        "type_identifier" => imports.contains(".") && text(target, source)? == "T",
        _ => false,
    };
    valid.then_some(candidate)
}
pub fn managed(language: &str, source: &str) -> Result<CandidateScan, String> {
    if language == "csharp" {
        return syntax(language, source, csharp_test);
    }
    if source.len() > 2 * 1024 * 1024 {
        return Err("Source test analysis supports up to 2 MiB. Use runner discovery.".into());
    }
    let fsharp = language == "fsharp";
    let attribute = regex_lite::Regex::new(if fsharp {
        r"^\[<\s*(?:(?:[A-Za-z_][A-Za-z0-9_]*\.)*)(?:Fact|Theory|Test|TestMethod|TestCase)(?:Attribute)?\b[^>]*>\]"
    } else {
        r"(?i)^<\s*(?:(?:[A-Za-z_][A-Za-z0-9_]*\.)*)(?:Fact|Theory|Test|TestMethod|TestCase)(?:Attribute)?\b[^>]*>"
    }).expect("managed test attribute pattern");
    let declaration = regex_lite::Regex::new(if fsharp {
        r"^let\s+(?:inline\s+|private\s+|internal\s+)*([A-Za-z_][A-Za-z0-9_]*)\s*\("
    } else {
        r"(?i)^(?:(?:Public|Friend|Private|Protected|Shared|Async|Overloads|Overrides)\s+)*(?:Sub|Function)\s+([A-Za-z_][A-Za-z0-9_]*)\s*\("
    }).expect("managed test declaration pattern");

    let mut found = Vec::new();
    let mut offset = 0;
    let mut pending = None;
    let mut block_depth = 0usize;
    let mut triple_string = false;
    let block_token = regex_lite::Regex::new(r"\(\*|\*\)").expect("F# block comment delimiter");
    for (row, line) in source.split_inclusive('\n').enumerate() {
        let start = offset;
        offset += line.len();
        let trimmed = line.trim_start();
        if fsharp && trimmed.starts_with("//") || !fsharp && trimmed.starts_with('\'') {
            continue;
        }
        if fsharp {
            let was_blocked = block_depth != 0 || triple_string;
            let has_triple = line.contains("\"\"\"");
            if block_depth == 0 && line.matches("\"\"\"").count() % 2 == 1 {
                triple_string = !triple_string;
            }
            let mut has_comment = false;
            if !triple_string && !has_triple {
                for token in block_token.find_iter(line) {
                    has_comment = true;
                    if token.as_str() == "(*" { block_depth += 1; }
                    else { block_depth = block_depth.saturating_sub(1); }
                }
            }
            if was_blocked || has_triple || has_comment {
                pending = None;
                continue;
            }
        }
        let body = if let Some(mark) = attribute.find(trimmed) {
            pending = Some(row);
            trimmed[mark.end()..].trim_start()
        } else {
            trimmed
        };
        if let Some(name) = pending.filter(|first| row - first <= 6)
            .and_then(|_| declaration.captures(body)).and_then(|capture| capture.get(1))
        {
            found.push(Found {
                byte: start + (line.len() - body.len()) + name.start(),
                name: name.as_str().into(),
                filter: Some(name.as_str().into()),
                confidence: Confidence::Heuristic,
            });
            pending = None;
        } else if !body.trim().is_empty() && !body.starts_with(if fsharp { "[<" } else { "<" }) {
            pending = None;
        }
    }
    finish(source, found, false, vec!["Text-recognized .NET test declarations; use runner discovery to confirm identities.".into()])
}
pub fn go(language: &str, source: &str) -> Result<CandidateScan, String> {
    let tree = parse_candidate_tree(source, &source_grammar(language)?)?;
    let root = tree.root_node();
    let imports = go_testing_imports(root, source);
    let mut cursor = root.walk();
    let candidates = root.named_children(&mut cursor)
        .filter_map(|node| go_test(node, source, &imports)).take(10001).collect();
    let complete = !root.has_error();
    finish(source, candidates, complete, if complete { vec![] } else {
        vec!["Source has syntax errors; Go test declarations may be incomplete.".into()]
    })
}
</ui:copy>

### Keep fallback confidence and refusal visible

Text-only recognition must never claim a complete syntax-backed catalog. C# marks come from method attributes and exclude quoted and commented examples. Go test signatures can span lines and use a literal aliased or dot import. Unsupported languages and oversized inputs return next steps.

<ui:copy id="test-source-heuristic-witness">
    #[test]
    fn csharp_candidates_use_method_attributes_and_exact_name_positions() {
        let source = r####"class Cases {
    string example = """
        [Fact] public void Quoted() {}
        """;
    // [Fact] public void Commented() {}
    [Trait("owner", "core"),
        global::Xunit.FactAttribute]
    public void Works() {}
    [method: NUnit.Framework.TestCase(42)]
    public void @Case(int value) {}
    [return: Fact]
    public int Unrelated() => 0;
    [Fact] public int Property { get; }
}"####;
        let scan = detect("csharp", source).unwrap();
        assert!(scan.syntax_complete, "{scan:?}");
        assert_eq!(scan.candidates.iter().map(|case| (case.name.as_str(), case.line, case.character, case.name_filter.as_deref(), case.confidence)).collect::<Vec<_>>(),
            [("Works", 8, 16, Some("Works"), Confidence::Syntax),
             ("@Case", 10, 16, Some("Case"), Confidence::Syntax)]);
    }

    #[test]
    fn go_candidates_bind_multiline_signatures_to_the_testing_import() {
        let source = r#"package fixture
import (
    checks "testing"
    other "example.org/other"
)
var sample = `
func TestQuoted(t *checks.T) {}
`
func Test() {}
func TestMultiline(
    t *checks.T,
) {}
func TestÉquipe(*checks.T) {}
func TestWrongPackage(t *other.T) {}
func TestWrongArity(t, u *checks.T) {}
func TestWrongReturn(t *checks.T) error { return nil }
func Testlowercase(t *checks.T) {}
func TestMain(m *checks.M) {}
type Receiver int
func (Receiver) TestMethod(t *checks.T) {}
"#;
        let scan = detect("go", source).unwrap();
        assert!(scan.syntax_complete, "{scan:?}");
        assert_eq!(scan.candidates.iter().map(|case| (case.name.as_str(), case.line, case.confidence)).collect::<Vec<_>>(),
            [("TestMultiline", 10, Confidence::Syntax), ("TestÉquipe", 13, Confidence::Syntax)]);
        let dot = detect("go", "package fixture\nimport . \"testing\"\nfunc Test(*T) {}\n").unwrap();
        assert_eq!(dot.candidates[0].name_filter.as_deref(), Some("Test"));
    }

    #[test]
    fn candidate_admission_is_bounded() {
        assert!(
            detect("unregistered", "")
                .unwrap_err()
                .contains("supported language")
        );
        assert!(
            detect("python", &" ".repeat(2 * 1024 * 1024 + 1))
                .unwrap_err()
                .contains("2 MiB")
        );
    }
</ui:copy>

## Read JUnit declarations in Java and Kotlin

A JUnit candidate needs a recognized annotation and a class owner. Use
the package and enclosing class names to form a Gradle method filter.
Imports resolve short annotation names, including Kotlin aliases. The
scanner ignores comments, string examples, and local declarations.
The filter selects an authored method family so parameterized invocations
and dynamic tests still use Gradle's runner semantics.

<ui:copy id="test-source-jvm-candidates">
pub fn jvm(language: &str, source: &str) -> Result<CandidateScan, String> {
    let (package_node, import_node, method_node) = match language {
        "java" => ("package_declaration", "import_declaration", "method_declaration"),
        "kotlin" => ("package_header", "import", "function_declaration"),
        _ => return Err("Choose a Java or Kotlin test source".into()),
    };
    let tree = parse_candidate_tree(source, &source_grammar(language)?)?;
    let root = tree.root_node();
    let mut cursor = root.walk();
    let package = root.named_children(&mut cursor).find(|node| node.kind() == package_node)
        .and_then(|node| node.named_child(0)).and_then(|node| text(node, source)).unwrap_or("");
    let imports = root.named_children(&mut cursor).filter(|node| node.kind() == import_node)
        .filter_map(|node| text(node, source)).filter_map(|declaration| declaration.strip_prefix("import"))
        .map(|name| name.trim().trim_end_matches(';')).collect::<Vec<_>>();
    let mut found = Vec::new();
    let mut stack = vec![root];
    while let Some(node) = stack.pop() {
        if node.kind() == method_node && let Some(item) = jvm_test_method(node, source, package, &imports) {
            found.push(item);
            if found.len() > 10000 { break; }
        }
        let mut cursor = node.walk();
        stack.extend(node.named_children(&mut cursor));
    }
    let complete = !root.has_error();
    finish(source, found, complete, if complete { Vec::new() } else {
        vec!["Source has syntax errors; JUnit candidates may be incomplete.".into()]
    })
}

fn jvm_test_method(node: Node<'_>, source: &str, package: &str, imports: &[&str]) -> Option<Found> {
    let mut cursor = node.walk();
    let modifiers = node.named_children(&mut cursor).find(|node| node.kind() == "modifiers")?;
    let mut modifiers_cursor = modifiers.walk();
    let annotations = modifiers.named_children(&mut modifiers_cursor)
        .filter(|node| matches!(node.kind(), "annotation" | "marker_annotation"))
        .filter_map(|node| text(node, source))
        .filter_map(|name| name.strip_prefix('@'))
        .filter_map(|name| name.split(|ch: char| ch.is_whitespace() || ch == '(').next())
        .collect::<Vec<_>>();
    if annotations.iter().any(|name| matches!(*name, "JvmName" | "kotlin.jvm.JvmName"))
        || !annotations.iter().any(|name| jvm_test_annotation(name, imports))
    {
        return None;
    }
    let mut item = named(node, source)?;
    let method = item.name.trim_matches('\x60');
    let mut classes = Vec::new();
    let mut owner = node.parent();
    while let Some(body) = owner.filter(|node| node.kind() == "class_body") {
        let class = body.parent().filter(|node| node.kind() == "class_declaration")?;
        let name = text(class.child_by_field_name("name")?, source)?;
        if !jvm_identifier(name) { return None; }
        classes.push(name);
        owner = class.parent();
    }
    if classes.is_empty() || !owner.is_some_and(|node| matches!(node.kind(), "program" | "source_file"))
        || !package.is_empty() && !package.split('.').all(jvm_identifier)
    {
        return None;
    }
    // Gradle uses '*' as a glob. A backtick-quoted Kotlin name can be
    // literal text, but a selector that cannot be literal stays unavailable.
    let literal = !method.is_empty() && method.chars().all(|ch| ch.is_alphanumeric() || matches!(ch, '_' | '$' | ' '));
    classes.reverse();
    let class = classes.join("$");
    let prefix = if package.is_empty() { class } else { format!("{package}.{class}") };
    item.name = format!("{prefix}.{method}");
    item.filter = literal.then(|| item.name.clone());
    Some(item)
}

fn jvm_identifier(name: &str) -> bool {
    !name.is_empty() && name.chars().all(|ch| ch.is_alphanumeric() || matches!(ch, '_' | '$'))
}

fn jvm_test_annotation(annotation: &str, imports: &[&str]) -> bool {
    const TESTS: &[&str] = &[
        "org.junit.Test", "org.junit.jupiter.api.Test", "org.junit.jupiter.api.RepeatedTest",
        "org.junit.jupiter.api.TestFactory", "org.junit.jupiter.api.TestTemplate",
        "org.junit.jupiter.params.ParameterizedTest", "kotlin.test.Test",
    ];
    if annotation.contains('.') {
        return TESTS.contains(&annotation);
    }
    let mut explicit = imports.iter().filter_map(|import| {
        let (path, name) = import.split_once(" as ").or_else(|| {
            let (_, name) = import.rsplit_once('.')?;
            Some((*import, name))
        })?;
        (name == annotation).then_some(path)
    });
    if let Some(path) = explicit.next() {
        return explicit.next().is_none() && TESTS.contains(&path);
    }
    TESTS.iter().any(|test| {
        let (module, name) = test.rsplit_once('.').unwrap();
        name == annotation && imports.iter().any(|import| import.strip_suffix(".*") == Some(module))
    })
}

</ui:copy>

## Dispatch through the installed language capability

The test capability owns the explicit command planner and an optional source detector. Adding or removing source recognition does not replace the runner. Clients do not maintain another language switch. Aliases use the existing routing model, and unsupported providers return an actionable refusal instead of an empty success.

<ui:copy id="test-source-candidate-dispatch">
/// Dispatch through the same language capability that plans an explicit run.
pub fn detect(language: &str, source: &str) -> Result<CandidateScan, String> {
    let language = crate::routing::language_id(language).unwrap_or(language);
    match crate::registry().interface(language, crate::InterfaceKind::TestRunner) {
        Some(crate::Interface::TestRunner {
            detect: Some(detector),
            ..
        }) => detector(language, source),
        _ => Err(format!(
            "No source test provider for {language}. Choose a supported language or use configured project tests."
        )),
    }
}
</ui:copy>

## Assemble the provider and its focused witnesses

Production code has no runner execution dependency. The test-only module exercises the source detectors through the public capability dispatch.

<ui:copy id="test-source-witness-prefix">
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn phpunit_detects_the_exact_public_test_methods() {
        let source = r#"<?php
namespace Sample\Tests;
use PHPUnit\Framework\TestCase as BaseTest;
use PHPUnit\Framework\Attributes\Test;
final class WidgetTest extends BaseTest {
    // public function testExample() {}
    public function testSelected(): void {}
    #[Test] function selectedByAttribute(): void {}
    protected function testHelper(): void {}
    static function testStatic(): void {}
}
class Fake { function testOther(): void {} }
namespace Other;
class ExactTest extends \PHPUnit\Framework\TestCase { function testExact(): void {} }
"#;
        let result = detect("php", source).unwrap();
        assert!(result.syntax_complete, "{:?}", result.notices);
        assert_eq!(result.candidates.iter().map(|case| case.name_filter.as_deref().unwrap()).collect::<Vec<_>>(),
            [r"Sample\Tests\WidgetTest::testSelected", r"Sample\Tests\WidgetTest::selectedByAttribute", "Other\\ExactTest::testExact"]);
    }

    #[test]
    fn source_test_managed_declaration_discovery_keeps_language_and_excludes_examples() {
        let fsharp = "(* [<Fact>]\nlet Commented () = ()\n*)\n[<Fact>]\nlet Selected () = ()\n";
        let vb = "' <Fact>\nPublic Sub Commented()\nEnd Sub\n<Xunit.Fact>\nPublic Sub Selected()\nEnd Sub\n";
        for (language, source) in [("fsharp", fsharp), ("vb", vb)] {
            let scan = detect(language, source).unwrap();
            assert_eq!(scan.candidates.len(), 1, "{language}: {:?}", scan.candidates);
            assert_eq!(scan.candidates[0].name_filter.as_deref(), Some("Selected"));
        }
    }

</ui:copy>

<ui:copy id="test-source-witness-suffix">
}
</ui:copy>

<ui:file path="crates/hick-plugins/src/testing/candidates.rs"><ui:paste select="#test-source-candidate-types"/><ui:paste select="#test-source-candidate-parser"/><ui:paste select="#test-source-python-candidates"/><ui:paste select="#phpunit-detector"/><ui:paste select="#python-after-phpunit"/><ui:paste select="#test-source-rust-candidates"/><ui:paste select="#test-source-script-candidates"/><ui:paste select="#test-source-text-candidates"/><ui:paste select="#test-source-jvm-candidates"/><ui:paste select="#test-source-candidate-dispatch"/><ui:paste select="#test-source-witness-prefix"/><ui:paste select="#test-source-python-witness"/><ui:paste select="#test-source-rust-witness"/><ui:paste select="#test-source-script-witness"/><ui:paste select="#test-source-heuristic-witness"/><ui:paste select="#test-source-witness-suffix"/></ui:file>
</ui:doc>
