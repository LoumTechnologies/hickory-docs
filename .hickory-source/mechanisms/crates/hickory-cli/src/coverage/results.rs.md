<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/coverage/results.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-60cbf3a3d12c"></a>
## `crates/hickory-cli/src/coverage/results.rs`

<a id="f-60cbf3a3d12c-test"></a>
### `test`

<storycode:copy id="f-60cbf3a3d12c-test">
use super::*;

fn test(
    id: String,
    status: &str,
    output: String,
    path: Option<String>,
    line: Option<u32>,
    metadata: &Config,
) -> TestResult {
    let labels = metadata.tests.get(&id).cloned().unwrap_or_default();
    TestResult {
        id,
        runner_name: None,
        failure_location: None,
        duration_ms: None,
        status: status.into(),
        output,
        path,
        line,
        labels,
    }
}
</storycode:copy>
<a id="f-60cbf3a3d12c-discover"></a>
### `discover`

The .NET CLI indents the actual list beneath its marker. Only each contiguous block supplies test identities; retain every native framework block so duplicate unqualified identities can refuse an exact rerun: the process runner retains stdout and stderr together, so first-use welcome or workload diagnostics can follow a valid list. Those messages remain visible output and must never become runnable test names.

Go emits interleaved events across packages. Match each test event to the
package’s active names and count repeated names within that package. The
fixture interleaves two identically named tests and checks their output,
duration, and verdicts. The package-only coverage and replay paths still
require one package before interpreting coverage paths or compiling a replay.

<storycode:copy id="f-60cbf3a3d12c-discover">
// Preserve reported zero and omit values the shared frontend cannot represent.
fn milliseconds(value: f64) -> Option<u64> {
    const MAX_SAFE_INTEGER: f64 = 9_007_199_254_740_991.0;
    (0.0..=MAX_SAFE_INTEGER).contains(&value).then(|| value.round() as u64)
}

fn seconds_to_milliseconds(value: f64) -> Option<u64> {
    milliseconds(value * 1000.0)
}

fn trx_duration(value: &str) -> Option<u64> {
    let (hours, rest) = value.split_once(':')?;
    let (minutes, seconds) = rest.split_once(':')?;
    let (days, hours) = hours.split_once('.').unwrap_or(("0", hours));
    let days = days.parse::<u32>().ok()?;
    let hours = hours.parse::<u32>().ok()?;
    let minutes = minutes.parse::<u32>().ok()?;
    let seconds = seconds.parse::<f64>().ok()?;
    if minutes >= 60 || !(0.0..60.0).contains(&seconds) { return None; }
    seconds_to_milliseconds(days as f64 * 86400.0 + hours as f64 * 3600.0 + minutes as f64 * 60.0 + seconds)
}

fn go_events(text: &str) -> impl Iterator<Item = Value> + '_ {
    text.lines().filter_map(|row| serde_json::from_str(row).ok())
}

pub(super) fn go_package(text: &str) -> Result<String> {
    let packages = go_events(text).filter(|event| event["Action"] == "start")
        .filter_map(|event| event["Package"].as_str().filter(|name| !name.is_empty()).map(str::to_owned))
        .collect::<std::collections::BTreeSet<_>>();
    ensure!(packages.len() == 1, "Expected one native Go test package");
    Ok(packages.into_iter().next().unwrap())
}

pub(super) fn go_case_id(package: &str, name: &str, occurrence: usize) -> String {
    format!("{package}::{name}::{occurrence}")
}

#[derive(Default)]
struct GoPackageRun {
    active: BTreeMap<String, usize>,
    occurrences: BTreeMap<String, usize>,
}

fn go_test_results(text: &str, metadata: &Config) -> Result<Vec<TestResult>> {
    let mut tests: Vec<TestResult> = Vec::new();
    let mut packages = BTreeMap::<String, GoPackageRun>::new();
    for event in go_events(text) {
        let Some(package) = event["Package"].as_str().filter(|name| !name.is_empty()) else { continue; };
        if event["Action"] == "start" {
            packages.entry(package.to_owned()).or_default();
        }
        let Some(state) = packages.get_mut(package) else { continue; };
        let Some(name) = event["Test"].as_str() else { continue; };
        match event["Action"].as_str() {
            Some("run") => {
                ensure!(tests.len() < 4096, "Go run exceeded 4096 observed tests");
                ensure!(!state.active.contains_key(name), "Overlapping Go results have the same native name");
                state.active.insert(name.into(), tests.len());
                let occurrence = state.occurrences.entry(name.into()).or_default();
                *occurrence += 1;
                let mut case = test(go_case_id(package, name, *occurrence), "unknown", String::new(), None, None, metadata);
                case.labels = metadata.tests.get(name).cloned().unwrap_or_default();
                case.runner_name = Some(name.into());
                tests.push(case);
            }
            Some("output") => {
                if let Some(index) = state.active.get(name)
                    && let Some(output) = event["Output"].as_str()
                    && tests[*index].output.len().saturating_add(output.len()) <= 64 * 1024
                {
                    tests[*index].output.push_str(output);
                }
            }
            Some(action @ ("pass" | "fail" | "skip")) => {
                if let Some(index) = state.active.remove(name) {
                    tests[index].duration_ms = event["Elapsed"].as_f64().and_then(seconds_to_milliseconds);
                    tests[index].status = match action {
                        "pass" => "passed",
                        "fail" => "failed",
                        _ => "skipped",
                    }.into();
                }
            }
            _ => {}
        }
    }
    ensure!(!packages.is_empty(), "No native Go test package started");
    Ok(tests)
}

// A case's native Go output can contain diagnostic messages and regular logs.
// Use the last saved diagnostic location, without claiming it is the assertion.
pub(super) fn bind_go_failure_locations(
    root: &Path, project: &Path, saved: &BTreeMap<String, String>, tests: &mut [TestResult],
) {
    for test in tests.iter_mut().filter(|test| test.status == "failed") {
        test.failure_location = test.output.lines().rev().find_map(|row| {
            let frame = row.trim_start();
            if frame.len() == row.len() {
                return None;
            }
            frame.match_indices(": ").find_map(|(index, _)| {
                let (file, line) = frame[..index].rsplit_once(':')?;
                let line = line.parse::<u32>().ok().filter(|line| *line > 0)?;
                let file = Path::new(file);
                if !file.is_absolute() || file.extension().and_then(|ext| ext.to_str()) != Some("go") {
                    return None;
                }
                let path = discovery::source_path(root, project, file)?;
                saved.contains_key(&path).then_some(TestFailureLocation { path, line })
            })
        });
    }
}

#[test]
fn go_results_separate_interleaved_packages_with_identical_test_names() {
    let stream = r#"
{"Action":"run","Package":"unknown","Test":"TestSame"}
{"Action":"start","Package":"example.com/root"}
{"Action":"run","Package":"example.com/root","Test":"TestSame"}
{"Action":"start","Package":"example.com/root/child"}
{"Action":"run","Package":"example.com/root/child","Test":"TestSame"}
{"Action":"output","Package":"example.com/root/child","Test":"TestSame","Output":"child output"}
{"Action":"output","Package":"example.com/root","Test":"TestSame","Output":"root output"}
{"Action":"fail","Package":"example.com/root/child","Test":"TestSame","Elapsed":0.01}
{"Action":"pass","Package":"example.com/root","Test":"TestSame","Elapsed":0.02}
"#;
    let cases = go_test_results(stream, &Config::default()).unwrap();
    assert_eq!(cases.len(), 2);
    assert_eq!(cases[0].id, "example.com/root::TestSame::1");
    assert_eq!(cases[0].output, "root output");
    assert_eq!(cases[0].status, "passed");
    assert_eq!(cases[0].duration_ms, Some(20));
    assert_eq!(cases[1].id, "example.com/root/child::TestSame::1");
    assert_eq!(cases[1].output, "child output");
    assert_eq!(cases[1].status, "failed");
    assert_eq!(cases[1].duration_ms, Some(10));
    assert!(go_package(stream).is_err());
}

pub(super) fn discover_phpunit(raw: &str, metadata: &Config) -> Result<Vec<TestResult>> {
    let doc = roxmltree::Document::parse(raw)?;
    let suite = doc.root_element();
    ensure!(suite.tag_name().name() == "testSuite", "Invalid PHPUnit XML case list");
    let cases = suite.children().find(|node| node.tag_name().name() == "tests")
        .context("Missing PHPUnit case inventory")?;
    cases.children().filter(|node| node.tag_name().name() == "testClass")
        .flat_map(|class| class.children().filter(|node| node.tag_name().name() == "testMethod")
            .map(move |method| (class, method))).map(|(class, method)| {
        let owner = class.attribute("name").context("Missing PHPUnit class name")?;
        let method_name = method.attribute("name").context("Missing PHPUnit method name")?;
        let file = class.attribute("file").context("Missing PHPUnit declaration path")?;
        let base = format!("{owner}::{method_name}");
        let native = method.attribute("id").context("Missing PHPUnit case ID")?;
        let suffix = native.strip_prefix(&base).context("PHPUnit case ID differs from its declaration")?;
        // PHPUnit's JUnit logger and regular expression filter use the display
        // form. The XML list puts both named and positional data keys after '#'.
        let display = if suffix.is_empty() {
            base
        } else {
            let key = suffix.strip_prefix('#').context("Unknown PHPUnit case suffix")?;
            if key.parse::<i64>().is_ok_and(|value| value.to_string() == key) {
                format!("{base} with data set #{key}")
            } else {
                format!("{base} with data set \"{key}\"")
            }
        };
        Ok(test(display, "discovered", String::new(), Some(file.to_owned()), None, metadata))
    }).collect()
}

// MTP's text listing names cases for display. It does not supply an
// identity that can be round-tripped through another adapter's filter.
pub(super) fn discover_mtp(text: &str, metadata: &Config) -> Result<Vec<TestResult>> {
    let mut cases = Vec::new();
    for block in text.split(" tests in assembly - ").skip(1) {
        let mut rows = block.lines();
        rows.next();
        for row in rows.skip_while(|row| row.trim().is_empty()).take_while(|row| row.starts_with("  ") && !row.trim().is_empty()) {
            cases.push(test(row.trim().to_owned(), "discovered", String::new(), None, None, metadata));
            ensure!(cases.len() <= 20_000, "Microsoft Testing Platform discovery exceeds the case limit");
        }
    }
    let count = text.lines().rev().find_map(|line| {
        let (count, scope) = line.trim().strip_prefix("Discovered ")?.split_once(' ')?;
        if scope == "tests." || scope.strip_prefix("tests in ").and_then(|tail| tail.strip_suffix(" assemblies."))
            .is_some_and(|assemblies| assemblies.parse::<usize>().is_ok()) {
            count.parse::<usize>().ok()
        } else {
            None
        }
    });
    ensure!(count == Some(cases.len()), "Microsoft Testing Platform case listing is incomplete");
    Ok(cases)
}

pub(super) fn discover_go(text: &str, metadata: &Config, module: bool) -> Vec<TestResult> {
    go_events(text).filter(|event| event["Action"] == "output" && event["Test"].is_null())
        .filter_map(|event| {
            let name = event["Output"].as_str()?.trim_end();
            if !["Test", "Example", "Fuzz"].iter().any(|prefix| name.starts_with(prefix))
                || !name.chars().all(|ch| ch.is_alphanumeric() || ch == '_') { return None; }
            let id = if module { go_case_id(event["Package"].as_str()?, name, 1) } else { name.into() };
            let mut case = test(id, "discovered", String::new(), None, None, metadata);
            case.labels = metadata.tests.get(name).cloned().unwrap_or_default();
            case.runner_name = Some(name.into());
            Some(case)
        }).take(4096).collect()
}

pub(super) fn discover(language: &str, text: &str, metadata: &Config) -> Vec<TestResult> {
    if language == "go" {
        return discover_go(text, metadata, false);
    }
    if language == "rust" {
        return text
            .lines()
            .filter_map(|row| row.strip_suffix(": test"))
            .map(|id| test(id.into(), "discovered", String::new(), None, None, metadata))
            .collect();
    }
    if language == "python" {
        return text
            .lines()
            .filter(|row| row.contains(".py::") && !row.starts_with(' '))
            .map(|id| {
                test(
                    id.into(),
                    "discovered",
                    String::new(),
                    id.split("::").next().map(str::to_string),
                    None,
                    metadata,
                )
            })
            .collect();
    }
    if uses_vstest_coverlet(language) {
        return text
            .split("The following Tests are available:")
            .skip(1)
            .flat_map(|block|block.lines().skip_while(|row|row.trim().is_empty()).take_while(|row|row.starts_with("    ")&&!row.trim().is_empty()))
            .map(str::trim)
            .map(|id| test(id.into(), "discovered", String::new(), None, None, metadata))
            .collect();
    }
    let value = json_from_output(text);
    if value.get("testResults").is_some()
        && let Ok(mut tests) = parse(
            "typescript",
            &value.to_string(),
            "",
            metadata,
            Path::new("."),
        )
    {
        for test in &mut tests {
            test.status = "discovered".into();
        }
        return tests;
    }
    value
        .as_array()
        .into_iter()
        .flatten()
        .filter_map(|v| {
            if let Some(file) = v.as_str() {
                Some(test(
                    file.into(),
                    "discovered-file",
                    "Jest discovery enumerates files; individual results appear after running"
                        .into(),
                    Some(file.into()),
                    None,
                    metadata,
                ))
            } else {
                Some(test(
                    v["fullName"]
                        .as_str()
                        .or_else(|| v["name"].as_str())?
                        .into(),
                    "discovered",
                    String::new(),
                    v["file"].as_str().map(str::to_string),
                    v["location"]["line"].as_u64().map(|n| n as u32),
                    metadata,
                ))
            }
        })
        .collect()
}

#[cfg(test)] mod discovery_block_tests {
 use super::*;
 #[test]fn csharp_discovery_stops_before_merged_first_use_and_workload_diagnostics(){
  let output="Determining projects to restore...\nThe following Tests are available:\n    App.Positive\n    App.Negative\n\nWelcome to .NET 10.0!\nSDK Version: 10.0.401\nAn issue was encountered verifying workloads.\n";
  let tests=discover("csharp",output,&Config::default());assert_eq!(tests.iter().map(|test|test.id.as_str()).collect::<Vec<_>>(),vec!["App.Positive","App.Negative"]);assert!(tests.iter().all(|test|test.status=="discovered"&&test.path.is_none()));
  let directly_following="The following Tests are available:\n    App.Positive\nwarning: workload verification failed\n    continuation of diagnostic\n";assert_eq!(discover("csharp",directly_following,&Config::default()).len(),1);
  let frameworks="The following Tests are available:\n    App.Negative\n\nFramework net11.0\nThe following Tests are available:\n    App.Negative\n";assert_eq!(discover("csharp",frameworks,&Config::default()).iter().map(|test|test.id.as_str()).collect::<Vec<_>>(),vec!["App.Negative","App.Negative"],"Unqualified target duplicates must remain visible to exact-selection refusal");
 }
 #[test]fn native_collection_frame_preserves_literal_hierarchy_names(){let native=json!({"testResults":[{"name":"a.test.ts","assertionResults":[{"fullName":"cohort > suite negative > literal","title":"negative > literal","status":"pending","failureMessages":[]}]}]});let output=format!("setup {{noise}}\nHICKORY_NATIVE_DISCOVERY_V1 {native}\nstderr {{not-json}}\n");let rows=discover("typescript",&output,&Config::default());assert_eq!(rows.len(),1);assert_eq!(rows[0].id,"cohort > suite negative > literal");assert_eq!(rows[0].status,"discovered");assert_eq!(rows[0].path.as_deref(),Some("a.test.ts"));}

}
</storycode:copy>
<a id="f-60cbf3a3d12c-json_from_output"></a>
### `json_from_output`

<storycode:copy id="f-60cbf3a3d12c-json_from_output">
fn json_from_output(text: &str) -> Value {
    if let Some(value)=text.lines().filter_map(|line|line.strip_prefix("HICKORY_NATIVE_DISCOVERY_V1 ")).find_map(|raw|serde_json::from_str(raw).ok()){return value;}
    if let Ok(value) = serde_json::from_str(text) {
        return value;
    }
    for (open, close) in [('{', '}'), ('[', ']')] {
        if let (Some(start), Some(end)) = (text.find(open), text.rfind(close))
            && start <= end
            && let Ok(value) = serde_json::from_str(&text[start..=end])
        {
            return value;
        }
    }
    Value::Null
}

</storycode:copy>
<a id="f-60cbf3a3d12c-parse"></a>
### `parse`

Bats numbers declared tests according to the plan. A failed setup can leave
some declarations unexecuted, and a failed teardown can share an ordinal with
the next declared test. Keep fixture failures as diagnostic rows without a
source case identity. Check the declared case ordinals independently and
require a complete plan when setup did not fail.

Test outcomes can be compared across saved edits using unique native case
identities in the same workspace, project and runner version. A case seen
in only one run has an unobserved outcome on the other side. Compare elapsed
time only for cases that passed in both runs and reported both durations.
These are recorded differences between two executions.
Coverage
comparison keeps its stricter same-source requirement.

Retain per-case elapsed time only when the producer reports it. Go events
and PHPUnit and pytest JUnit use seconds, VSTest emits a TRX time span, and JavaScript
assertion reports use milliseconds. Keep unknown durations absent and do not
substitute whole-run timing.

Use PHPUnit's class, case name and one-based declaration line from the native
JUnit logger. A failed assertion does not erase the coverage report.

VSTest reports failures through TRX. Open the frame belonging to the failed
test method, skipping assertion helpers and exception messages. Use the
existing workspace and snapshot checks before exposing a source location.

<storycode:copy id="f-60cbf3a3d12c-parse">
fn parse_bats(raw: &str, metadata: &Config) -> Result<Vec<TestResult>> {
    fn numbered(row: &str) -> Option<(usize, &str)> {
        let (index, name) = row.split_once(' ')?;
        Some((index.parse().ok()?, name))
    }
    let mut rows = raw.lines();
    let count: usize = rows.next().and_then(|line| line.strip_prefix("1.."))
        .and_then(|count| count.parse().ok()).context("Missing Bats TAP plan")?;
    let mut tests: Vec<TestResult> = Vec::new();
    let mut suite = None;
    let mut active = None;
    let mut last_case = 0;
    let mut missing_cases = false;
    let mut setup_failed = false;
    for row in rows {
        if let Some(path) = row.strip_prefix("suite ") {
            ensure!(active.is_none(), "Bats suite changed before its case completed");
            suite = Some(path);
        } else if let Some(begin) = row.strip_prefix("begin ") {
            let (index, name) = numbered(begin).context("Malformed Bats case start")?;
            ensure!(index > last_case && index <= count && active.is_none_or(|current| current == (index, name)),
                "Bats case order changed within the formatter stream");
            active = Some((index, name));
        } else if let Some((ok, result)) = row.strip_prefix("ok ").map(|row| (true, row))
            .or_else(|| row.strip_prefix("not ok ").map(|row| (false, row)))
        {
            let (index, output_name) = numbered(result).context("Malformed Bats case result")?;
            let Some((started, name)) = active.take() else {
                let setup = matches!(output_name, "setup_file failed" | "setup_suite");
                let teardown = matches!(output_name, "teardown_file failed" | "teardown_suite");
                ensure!(!ok && (setup || teardown) && index > last_case && index <= count.saturating_add(1),
                    "Unexpected Bats fixture result");
                setup_failed |= setup;
                tests.push(test(output_name.into(), "failed", String::new(), None, None, metadata));
                continue;
            };
            ensure!(index == started, "Unexpected Bats result order");
            missing_cases |= index != last_case + 1;
            last_case = index;
            let suffix = output_name.strip_prefix(name).context("Mismatched Bats case result")?;
            ensure!(suffix.is_empty() || suffix.starts_with(" # "), "Mismatched Bats case description");
            let status = if !ok { "failed" } else if suffix.starts_with(" # skip") { "skipped" } else { "passed" };
            let file = suite.map(str::to_owned);
            tests.push(test(name.into(), status, String::new(), file, None, metadata));
        } else if let Some(comment) = row.strip_prefix("# ")
            && active.is_none()
            && let Some(last) = tests.last_mut().filter(|case| case.status == "failed")
        {
            if !last.output.is_empty() { last.output.push('\n'); }
            last.output.push_str(comment);
        }
    }
    ensure!(active.is_none() && (setup_failed || (!missing_cases && last_case == count)),
        "Incomplete Bats formatter results");
    Ok(tests)
}

#[cfg(test)]
#[test]
fn bats_fixture_failures_preserve_observed_cases_without_inventing_results() {
    let metadata = Config::default();
    let setup = "1..3\nsuite x.bats\nnot ok 1 setup_file failed\n# failed setup\nsuite y.bats\nbegin 3 c\nok 3 c\n";
    let tests = parse_bats(setup, &metadata).unwrap();
    assert_eq!(tests.len(), 2);
    assert_eq!(tests[0].output, "failed setup");
    assert_eq!(tests[0].path, None);
    assert_eq!(tests[1].path.as_deref(), Some("y.bats"));
    let teardown = "1..2\nsuite x.bats\nbegin 1 a\nok 1 a\nnot ok 2 teardown_file failed\nsuite y.bats\nbegin 2 b\nok 2 b\nnot ok 3 teardown_suite\n";
    let tests = parse_bats(teardown, &metadata).unwrap();
    assert_eq!(tests.iter().map(|case| case.status.as_str()).collect::<Vec<_>>(),
        ["passed", "failed", "passed", "failed"]);
    assert!(parse_bats("1..2\nsuite x.bats\nbegin 2 b\nok 2 b\n", &metadata).is_err());
}

// Use the same bounded, snapshot-checked declarations for navigation from a
// native result and for the source listing before any runner is launched.
fn saved_test_declarations(language: &str, root: &Path, path: &str, expected: &str) -> Option<BTreeMap<String, Vec<u32>>> {
    use sha2::{Digest, Sha256};
    use std::io::Read;
    const LIMIT: u64 = 2 * 1024 * 1024;
    let file = std::fs::File::open(safe_path(root, path).ok()?).ok()?;
    let mut source = String::new();
    file.take(LIMIT + 1).read_to_string(&mut source).ok()?;
    if source.len() as u64 > LIMIT || format!("{:x}", Sha256::digest(source.as_bytes())) != expected {
        return None;
    }
    let facts = hick_plugins::testing::candidates::detect(language, &source).ok()?;
    let mut names = BTreeMap::<String, Vec<u32>>::new();
    if language == "ruby" && !facts.syntax_complete {
        return Some(names);
    }
    for candidate in facts.candidates {
        if let Some(name) = candidate.name_filter {
            names.entry(name).or_default().push(candidate.line);
        }
    }
    Some(names)
}

// Collection owns membership. Use syntax only to locate those collected
// node IDs, and leave ambiguous or dynamically generated rows unlocated.
pub(super) fn bind_pytest_declarations(root: &Path, hashes: &BTreeMap<String, String>, tests: &mut [TestResult]) {
    let mut files = BTreeMap::new();
    for test in tests {
        let Some(path) = &test.path else { continue };
        let Some((_, name)) = test.id.split_once("::") else { continue };
        let declaration = name.split_once('[').map_or(name, |(name, _)| name);
        let names = files.entry(path.clone()).or_insert_with(|| {
            hashes.get(path).and_then(|hash| saved_test_declarations("python", root, path, hash))
        });
        if let Some([line]) = names.as_ref().and_then(|names| names.get(declaration)).map(Vec::as_slice) {
            test.line = Some(*line);
        }
    }
}

#[derive(Deserialize)]
#[serde(rename_all = "PascalCase")]
pub(super) struct GoPackageFiles {
    dir: PathBuf,
    import_path: String,
    #[serde(default)]
    go_files: Vec<String>,
    #[serde(default)]
    cgo_files: Vec<String>,
    #[serde(default)]
    test_go_files: Vec<String>,
    #[serde(default)]
    x_test_go_files: Vec<String>,
}

impl GoPackageFiles {
    pub(super) fn directory(&self) -> &Path { &self.dir }

    // go list emits consecutive JSON objects for a package pattern.
    pub(super) fn selected(metadata: &str, module_dirs: &[PathBuf]) -> Result<BTreeMap<String, Self>> {
        let mut packages = BTreeMap::new();
        for row in serde_json::Deserializer::from_str(metadata).into_iter::<Self>() {
            let row = row?;
            ensure!(module_dirs.iter().any(|dir| row.dir.starts_with(dir)) && row.dir.canonicalize()? == row.dir
                && !row.import_path.is_empty(), "Go package inventory escaped the selected modules");
            ensure!(packages.len() < 4096, "Go module coverage exceeded 4096 packages");
            ensure!(packages.insert(row.import_path.clone(), row).is_none(), "Duplicate Go package import path");
        }
        Ok(packages)
    }

    pub(super) fn coverage_source(&self, file: &str) -> Result<PathBuf> {
        ensure!(file.ends_with(".go") && !file.contains(['/', '\\'])
            && self.go_files.iter().chain(&self.cgo_files).any(|name| name == file),
            "Go coverage source is outside the package file inventory");
        Ok(self.dir.join(file))
    }

    pub(super) fn checked(metadata: &str, project: &Path, import_path: &str) -> Result<Self> {
        let package: Self = serde_json::from_str(metadata)?;
        ensure!(package.dir == project && package.import_path == import_path,
            "Go test file listing belongs to another package");
        Ok(package)
    }

    pub(super) fn declarations(&self, root: &Path, hashes: &BTreeMap<String, String>) -> Result<BTreeMap<String, Vec<(String, u32)>>> {
        let files = self.test_go_files.iter().chain(&self.x_test_go_files).collect::<std::collections::BTreeSet<_>>();
        ensure!(files.len() <= 512, "Go source links exceed the package file limit");
        let mut declarations = BTreeMap::<String, Vec<(String, u32)>>::new();
        for file in files {
            ensure!(file.ends_with("_test.go") && !file.contains(['/', '\\']), "Invalid Go test source path");
            let path = store::relative(root, &self.dir.join(file));
            let hash = hashes.get(&path).context("Go test source is outside the saved run snapshot")?;
            let names = saved_test_declarations("go", root, &path, hash).context("Saved Go test declarations unavailable")?;
            for (name, lines) in names {
                declarations.entry(name).or_default().extend(lines.into_iter().map(|line| (path.clone(), line)));
            }
        }
        Ok(declarations)
    }
}

/// Link a native Go name only when it has one observed outcome and one
/// declaration among the ordinary files selected for that package build.
pub(super) fn bind_go_declarations(
    root: &Path, project: &Path, hashes: &BTreeMap<String, String>,
    output: &str, metadata: &str, scope: Option<&commands::GoCoverageScope<'_>>, tests: &mut [TestResult],
) -> Result<()> {
    let packages = if let Some(scope) = scope {
        GoPackageFiles::selected(metadata, &scope.module_dirs)?
    } else {
        let name = go_package(output)?;
        BTreeMap::from([(name.clone(), GoPackageFiles::checked(metadata, project, &name)?)])
    };
    for (package, files) in packages {
        let prefix = if scope.is_some() { format!("{package}::") } else { String::new() };
        let declarations = files.declarations(root, hashes)?;
        bind_go_package_tests(&prefix, &declarations, tests);
    }
    Ok(())
}

fn bind_go_package_tests(
    prefix: &str, declarations: &BTreeMap<String, Vec<(String, u32)>>, tests: &mut [TestResult],
) {
    let mut counts = BTreeMap::<String, usize>::new();
    for name in tests.iter().filter(|case| case.id.starts_with(prefix)).filter_map(|case| case.runner_name.as_ref()) {
        *counts.entry(name.clone()).or_default() += 1;
    }
    for case in tests.iter_mut().filter(|case| case.id.starts_with(prefix)) {
        let Some(name) = case.runner_name.as_ref().filter(|name| counts.get(*name) == Some(&1)) else { continue; };
        if let Some([(path, line)]) = declarations.get(name).map(Vec::as_slice) {
            case.path = Some(path.clone());
            case.line = Some(*line);
        }
    }
}

pub(super) fn bind_bats_declarations(root: &Path, hashes: &BTreeMap<String, String>, tests: &mut [TestResult]) {
    let mut declarations = BTreeMap::new();
    for case in tests {
        let Some(path) = &case.path else { continue; };
        let names = declarations.entry(path.clone()).or_insert_with(|| {
            hashes.get(path).and_then(|hash| saved_test_declarations("bats", root, path, hash)).unwrap_or_default()
        });
        case.line = names.get(&case.id).filter(|lines| lines.len() == 1).map(|lines| lines[0]);
    }
}

pub(super) fn discover_bats(
    root: &Path, project: &Path, hashes: &BTreeMap<String, String>, metadata: &Config, selected: Option<&str>,
) -> Result<Vec<TestResult>> {
    let mut tests = discover_saved_declarations("bats", root, hashes, metadata, |path| {
        is_bats_source(path) && path.starts_with(project)
            && selected.is_none_or(|file| path == root.join(file))
    })?;
    exact::qualify("bats-kcov", &mut tests);
    Ok(tests)
}

pub(super) fn discover_ruby(root: &Path, project: &Path, hashes: &BTreeMap<String, String>, metadata: &Config) -> Result<Vec<TestResult>> {
    let mut tests = discover_saved_declarations("ruby", root, hashes, metadata,
        |path| ruby_project_source(project, path))?;
    for declaration in &mut tests {
        let name = std::mem::take(&mut declaration.id);
        let path = declaration.path.as_deref().unwrap_or_default();
        let line = declaration.line.unwrap_or_default();
        declaration.id = format!("ruby-source:{path}:{line}:{name}");
        declaration.runner_name = Some(name);
    }
    Ok(tests)
}

pub(super) fn ruby_project_source(project: &Path, path: &Path) -> bool {
    path.extension().is_some_and(|extension| extension == "rb") && path.starts_with(project)
        && path.ancestors().skip(1).take_while(|directory| *directory != project).all(|directory| {
            !matches!(directory.file_name().and_then(|name| name.to_str()), Some(".bundle" | "vendor"))
                && directory.join("Gemfile").symlink_metadata().is_err()
        })
}

// A source listing uses only snapshot-bound declarations. Each language
// decides which paths belong to the selected project before we read them.
fn discover_saved_declarations(
    language: &str, root: &Path, hashes: &BTreeMap<String, String>, metadata: &Config,
    includes: impl Fn(&Path) -> bool,
) -> Result<Vec<TestResult>> {
    let mut tests = Vec::new();
    for (path, hash) in hashes.iter().filter(|(path, _)| includes(&root.join(path))) {
        let names = saved_test_declarations(language, root, path, hash)
            .with_context(|| format!("Cannot read saved test declarations in {path}. Refresh the listing and retry."))?;
        for (name, lines) in names {
            ensure!(tests.len().saturating_add(lines.len()) <= 4096,
                "The source listing exceeds 4096 cases. Select a smaller project.");
            for line in lines {
                tests.push(test(name.clone(), "discovered", String::new(), Some(path.clone()), Some(line), metadata));
            }
        }
    }
    tests.sort_by(|left, right| (&left.path, left.line).cmp(&(&right.path, right.line)));
    Ok(tests)
}

// Jest and Vitest report V8 frames as either a bare location or a function
// followed by a location in parentheses. Ignore runtime frames and retain the
// first location that resolves to a source in the saved run.
pub(super) fn bind_js_failure_locations(
    root: &Path, project: &Path, saved: &BTreeMap<String, String>, tests: &mut [TestResult],
) {
    for test in tests.iter_mut().filter(|test| test.status == "failed") {
        test.failure_location = test.output.lines().find_map(|line| {
            let frame = line.trim().strip_prefix("at ")?;
            let frame = frame.strip_prefix("async ").unwrap_or(frame);
            let location = if Path::new(frame).is_absolute() || frame.starts_with("file:") {
                frame
            } else {
                frame.split_once(" (")?.1.strip_suffix(')')?
            };
            let (position, column) = location.rsplit_once(':')?;
            column.parse::<u32>().ok().filter(|column| *column > 0)?;
            let (file, line) = position.rsplit_once(':')?;
            let line = line.parse::<u32>().ok().filter(|line| *line > 0)?;
            let path = if file.starts_with("file:") {
                reqwest::Url::parse(file).ok()?.to_file_path().ok()?
            } else {
                PathBuf::from(file)
            };
            if !path.is_absolute() {
                return None;
            }
            let path = discovery::source_path(root, project, &path)?;
            saved.contains_key(&path).then_some(TestFailureLocation { path, line })
        });
    }
}

// Pytest's native short traceback ends in a file, one-based line, and
// exception type. Keep this location alongside the JUnit declaration, whose
// line is zero-based. Other traceback styles can still open the declaration.
fn pytest_failure_location(trace: &str) -> Option<TestFailureLocation> {
    let frame = trace.lines().rev().map(str::trim).find(|line| !line.is_empty())?;
    frame.match_indices(": ").find_map(|(index, _)| {
        let (path, line) = frame[..index].rsplit_once(':')?;
        let line = line.parse::<u32>().ok().filter(|line| *line > 0)?;
        let exception = frame[index + 2..].split([':', ' ']).next()?;
        let python = Path::new(path).extension().and_then(|extension| extension.to_str());
        (matches!(python, Some("py" | "pyw")) && !exception.is_empty()
            && exception.chars().all(|ch| ch.is_alphanumeric() || ch == '_' || ch == '.'))
            .then(|| TestFailureLocation { path: path.into(), line })
    })
}

fn dotnet_frame_location(frame: &str) -> Option<(&str, u32)> {
    let (_, location) = frame.trim().strip_prefix("at ")?.split_once(") in ")?;
    let (path, line) = location.rsplit_once(":line ")?;
    let line = line.parse().ok()?;
    (line > 0 && Path::new(path).is_absolute()).then_some((path, line))
}

fn vstest_failure_location(result: roxmltree::Node<'_, '_>, method: &str) -> Option<(String, u32)> {
    let trace = result.descendants().find(|node| node.has_tag_name("StackTrace")
        && node.parent().is_some_and(|parent| parent.has_tag_name("ErrorInfo")))?.text()?;
    trace.lines().find_map(|frame| {
        frame.trim().strip_prefix("at ")?.strip_prefix(method)?.strip_prefix('(')?;
        dotnet_frame_location(frame).map(|(path, line)| (path.into(), line))
    })
}

// The test's own frame can identify its source file. The first saved
// workspace frame can instead point to the assertion or a called helper.
pub(super) fn bind_dotnet_failure_locations(
    root: &Path, project: &Path, saved: &BTreeMap<String, String>, tests: &mut [TestResult],
) {
    for test in tests.iter_mut().filter(|test| test.status == "failed") {
        test.failure_location = test.output.lines().find_map(|frame| {
            let (file, line) = dotnet_frame_location(frame)?;
            let file = Path::new(file);
            if !matches!(file.extension().and_then(|extension| extension.to_str()), Some("cs" | "fs" | "vb")) {
                return None;
            }
            let path = discovery::source_path(root, project, file)?;
            saved.contains_key(&path).then_some(TestFailureLocation { path, line })
        });
    }
}

pub(super) fn compare_tests(root: &Path, selected: &Record, other: &Record) -> Result<Value> {
    let workspace = crate::serve::resource_inputs::RootIdentity::fingerprint(root).map_err(anyhow::Error::msg)?;
    ensure!(selected.project == other.project && selected.manifest == other.manifest
        && selected.identity.scope == other.identity.scope && selected.language == other.language
        && !selected.identity.collector.is_empty()
        && selected.identity.collector == other.identity.collector
        && selected.identity.version == other.identity.version,
        "Test comparison requires the same saved test scope and runner version");
    fn cases<'a>(run: &'a Record, workspace: &str) -> Result<BTreeMap<&'a str, &'a TestResult>> {
        ensure!(run.workspace_identity_kind.as_deref() == Some("physical-root-v1")
            && run.workspace_id.as_deref() == Some(workspace), "Original test run workspace is unavailable");
        ensure!(run.mode == "automated" && matches!(run.status.as_str(), "completed" | "failed")
            && !run.tests.is_empty(), "Test comparison requires finished automated runs with case results");
        let mut unique = BTreeMap::new();
        for test in &run.tests {
            ensure!(!test.id.is_empty() && unique.insert(test.id.as_str(), test).is_none(),
                "Test comparison requires unique native case identities");
        }
        Ok(unique)
    }
    // Only a direct replay pair proves that an absent case was outside the
    // requested selection. Other comparisons keep absence as unobserved.
    fn replay_selection<'a>(run: &'a Record, original: &Record) -> Option<std::collections::BTreeSet<&'a str>> {
        run.replay.as_ref().filter(|replay| replay.run_id == original.id && !replay.case_ids.is_empty())
            .map(|replay| replay.case_ids.iter().map(String::as_str).collect())
    }
    let selected_replay = replay_selection(selected, other);
    let other_replay = replay_selection(other, selected);
    let left = cases(selected, &workspace)?;
    let right = cases(other, &workspace)?;
    let ids = left.keys().chain(right.keys()).copied().collect::<std::collections::BTreeSet<_>>();
    let mut unchanged = 0;
    let mut outside_selection = 0;
    let mut changes = Vec::new();
    let mut timings = Vec::new();
    let mut measured = 0;
    for id in ids {
        let selected_case = left.get(id).copied();
        let other_case = right.get(id).copied();
        if (selected_case.is_none() && selected_replay.as_ref().is_some_and(|cases| !cases.contains(id)))
            || (other_case.is_none() && other_replay.as_ref().is_some_and(|cases| !cases.contains(id)))
        {
            outside_selection += 1;
            continue;
        }
        let selected_status = selected_case.map(|test| &test.status);
        let other_status = other_case.map(|test| &test.status);
        if selected_status == other_status {
            unchanged += 1;
            if let (Some(left), Some(right)) = (selected_case, other_case)
                && left.status == "passed"
                && let (Some(selected_ms), Some(other_ms)) = (left.duration_ms, right.duration_ms)
            {
                measured += 1;
                if selected_ms != other_ms {
                    let name = left.runner_name.as_deref().unwrap_or(id);
                    timings.push((selected_ms.abs_diff(other_ms), id, json!({
                        "id":id,"name":name,"selected_ms":selected_ms,"other_ms":other_ms
                    })));
                }
            }
            continue;
        }
        let name = selected_case.or(other_case).and_then(|test| test.runner_name.as_deref()).unwrap_or(id);
        changes.push(json!({"id":id,"name":name,"selected":selected_status,"other":other_status,
            "other_has_source":other_case.is_some_and(|test| test.path.is_some()),
            "other_has_failure_location":other_case.is_some_and(|test| {
                test.failure_location.as_ref().is_some_and(|location| {
                    test.path.as_deref() != Some(&location.path) || test.line != Some(location.line)
                })
            })}));
    }
    timings.sort_by(|left, right| right.0.cmp(&left.0).then(left.1.cmp(right.1)));
    let timings = timings.into_iter().map(|(_, _, row)| row).collect::<Vec<_>>();
    Ok(json!({"kind":"tests","unchanged":unchanged,"changes":changes,"outside_selection":outside_selection,
        "timings":{"measured":measured,"changes":timings},
        "same_source":selected.identity.source_hashes == other.identity.source_hashes}))
}

pub(super) fn parse(
    language: &str,
    raw: &str,
    output: &str,
    metadata: &Config,
    project: &Path,
) -> Result<Vec<TestResult>> {
    parse_native(language, raw, output, metadata, project, false, false)
}

/// Busted listings carry declarations while execution reports must carry outcomes.
pub(super) fn structured_cases(raw: &str, metadata: &Config, discovery: bool) -> Result<Vec<TestResult>> {
    let value: Value = serde_json::from_str(raw)?;
    ensure!(value["version"] == 1, "Unsupported test result artifact");
    let cases = value["cases"].as_array().context("Missing structured case results")?;
    return cases.iter().map(|row| {
        let name = row["name"].as_str().context("Missing structured case name")?;
        let status = if discovery {
            "discovered"
        } else {
            row["status"].as_str().filter(|status| matches!(*status, "passed" | "failed" | "skipped"))
                .context("Unknown structured case outcome")?
        };
        let path = row["path"].as_str().map(str::to_owned);
        let line = row["line"].as_u64().and_then(|line| u32::try_from(line).ok()).filter(|line| *line > 0);
        let output = row["message"].as_str().unwrap_or_default().into();
        let mut result = test(name.into(), status, output, path, line, metadata);
        result.duration_ms = row["duration_ms"].as_f64().and_then(milliseconds);
        Ok(result)
    }).collect()
}

pub(super) fn mtp_case_id(uid: &str) -> Option<String> {
    let valid = uid.len() == 36 && uid.bytes().enumerate().all(|(index, byte)| {
        if [8, 13, 18, 23].contains(&index) { byte == b'-' } else { byte.is_ascii_hexdigit() }
    });
    valid.then(|| format!("mtp-uid:{}", uid.to_ascii_lowercase()))
}

pub(super) fn parse_mtp(
    raw: &str, output: &str, metadata: &Config, project: &Path, uid_selection: bool,
) -> Result<Vec<TestResult>> {
    parse_native("csharp", raw, output, metadata, project, true, uid_selection)
}

// Libtest repeats its failure sections for each test executable. Scope
// captured output to that executable before pairing it by test name.
fn rust_results(output: &str, metadata: &Config) -> Vec<TestResult> {
    let lines = output.lines().collect::<Vec<_>>();
    let mut results = Vec::new();
    for suite in lines.split(|line| line.starts_with("test result: ")) {
        let capture_start = suite.iter().position(|line| *line == "failures:").unwrap_or(suite.len());
        let mut captures = BTreeMap::<&str, Vec<&str>>::new();
        let mut active = None;
        for &row in suite.get(capture_start + 1..).unwrap_or_default() {
            if row == "failures:" {
                break;
            }
            if let Some(name) = row.strip_prefix("---- ").and_then(|head| head.strip_suffix(" stdout ----")) {
                active = Some(name);
                continue;
            }
            if let Some(name) = active {
                captures.entry(name).or_default().push(row);
            }
        }
        results.extend(suite[..capture_start].iter().filter_map(|row| {
            let (id, status) = row.strip_prefix("test ")?.rsplit_once(" ... ")?;
            let status = match status {
                "ok" => "passed",
                "FAILED" => "failed",
                ignored if ignored.starts_with("ignored") => "skipped",
                _ => return None,
            };
            let output = if status == "failed" {
                captures.remove(id).map(|rows| rows.join("\n")).unwrap_or_default()
            } else {
                String::new()
            };
            Some(test(id.into(), status, output, None, None, metadata))
        }));
    }
    results
}

pub(super) fn bind_rust_failure_locations(
    root: &Path, project: &Path, saved: &BTreeMap<String, String>, tests: &mut [TestResult],
) {
    for test in tests.iter_mut().filter(|test| test.status == "failed") {
        test.failure_location = test.output.lines().find_map(|row| {
            let (_, position) = row.trim().strip_prefix("thread '")?.split_once(" panicked at ")?;
            let (position, column) = position.strip_suffix(':')?.rsplit_once(':')?;
            column.parse::<u32>().ok().filter(|column| *column > 0)?;
            let (file, line) = position.rsplit_once(':')?;
            let line = line.parse::<u32>().ok().filter(|line| *line > 0)?;
            let file = Path::new(file);
            if file.extension().and_then(|ext| ext.to_str()) != Some("rs") {
                return None;
            }
            // Cargo can report either a member-relative path or a workspace-
            // relative path. A lookup with two saved meanings stays unlinked.
            let paths = [root, project].into_iter()
                .filter_map(|directory| discovery::source_path(root, directory, file))
                .filter(|path| saved.contains_key(path))
                .collect::<std::collections::BTreeSet<_>>();
            if paths.len() != 1 {
                return None;
            }
            Some(TestFailureLocation { path: paths.into_iter().next()?, line })
        });
    }
}

fn parse_native(
    language: &str, raw: &str, output: &str, metadata: &Config, project: &Path, mtp: bool,
    uid_selection: bool,
) -> Result<Vec<TestResult>> {
    if language == "rust" {
        return Ok(rust_results(output, metadata));
    }
    if uses_busted_luacov(language) || uses_minitest_coverage(language) {
        return structured_cases(raw, metadata, false);
    }
    if language == "go" {
        return go_test_results(output, metadata);
    }
    if uses_bats_kcov(language) {
        return parse_bats(raw, metadata);
    }
    if uses_phpunit(language) {
        let doc = roxmltree::Document::parse(raw)?;
        ensure!(matches!(doc.root_element().tag_name().name(), "testsuites" | "testsuite"), "Invalid PHPUnit JUnit report");
        return doc.descendants().filter(|node| node.has_tag_name("testcase")).map(|node| {
            let class = node.attribute("class").context("Missing PHPUnit test class")?;
            let name = node.attribute("name").context("Missing PHPUnit test name")?;
            let problem = node.children().find(|child| child.has_tag_name("failure") || child.has_tag_name("error"));
            let status = if problem.is_some() { "failed" }
                else if node.children().any(|child| child.has_tag_name("skipped")) { "skipped" }
                else { "passed" };
            let path = node.attribute("file").map(str::to_owned);
            let line = node.attribute("line").and_then(|line| line.parse::<u32>().ok()).filter(|line| *line > 0);
            let mut case = test(format!("{class}::{name}"), status,
                problem.and_then(|child| child.text()).unwrap_or_default().into(), path, line, metadata);
            case.duration_ms = node.attribute("time").and_then(|time| time.parse().ok()).and_then(seconds_to_milliseconds);
            Ok(case)
        }).collect();
    }
    if language == "python" || uses_vstest_coverlet(language) {
        let doc = roxmltree::Document::parse(raw)?;
        if uses_vstest_coverlet(language) {
            let definitions: BTreeMap<_, _> = doc
                .descendants()
                .filter(|n| n.has_tag_name("UnitTest"))
                .filter_map(|n| {
                    Some((
                        n.attribute("id")?,
                        n.descendants().find(|n| n.has_tag_name("TestMethod"))?,
                    ))
                })
                .collect();
            return doc
                .descendants()
                .filter(|n| n.has_tag_name("UnitTestResult"))
                .map(|n| {
                    let method = n.attribute("testId").and_then(|id| definitions.get(id));
                    let id = method
                        .map(|m| {
                            format!(
                                "{}.{}",
                                m.attribute("className")
                                    .unwrap_or("")
                                    .split(',')
                                    .next()
                                    .unwrap_or(""),
                                m.attribute("name").unwrap_or("")
                            )
                        })
                        .unwrap_or_else(|| n.attribute("testName").unwrap_or("unknown").into());
                    let status = match n.attribute("outcome") {
                        Some("Passed") => "passed",
                        Some("Failed") => "failed",
                        Some("NotExecuted") => "skipped",
                        _ => "unknown",
                    };
                    let (path, line) = if status == "failed" && method.is_some() {
                        vstest_failure_location(n, &id)
                            .map(|(path, line)| (Some(path), Some(line))).unwrap_or_default()
                    } else {
                        (None, None)
                    };
                    let result_id = if uid_selection {
                        n.attribute("testId").and_then(mtp_case_id).context("Exact MTP result is missing its test GUID")?
                    } else {
                        id
                    };
                    let mut case = test(
                        result_id,
                        status,
                        n.descendants()
                            .filter_map(|c| c.text())
                            .collect::<Vec<_>>()
                            .join("\n"),
                        path,
                        line,
                        metadata,
                    );
                    if uid_selection {
                        case.runner_name = n.attribute("testName").map(str::to_owned);
                    } else if mtp && let Some(method) = method
                        && method.attribute("adapterTypeName").is_some_and(|name| name.starts_with("executor://MSTest.Sdk/"))
                        && let Some(name) = n.attribute("testName").filter(|name| method.attribute("name") == Some(*name))
                    {
                        case.runner_name = Some(name.to_owned());
                    }
                    case.duration_ms = n.attribute("duration").and_then(trx_duration);
                    Ok(case)
                })
                .collect();
        }
        return Ok(doc
            .descendants()
            .filter(|n| n.has_tag_name("testcase"))
            .map(|n| {
                let class = n.attribute("classname").unwrap_or("");
                let name = n.attribute("name").unwrap_or("");
                let file = n.attribute("file").map(str::to_string).or_else(|| {
                    let mut parts: Vec<_> = class.split('.').collect();
                    while !parts.is_empty() {
                        let path = format!("{}.py", parts.join("/"));
                        if project.join(&path).is_file() {
                            return Some(path);
                        }
                        parts.pop();
                    }
                    None
                });
                let id = file
                    .as_ref()
                    .map(|f| {
                        let module = f.trim_end_matches(".py").replace('/', ".");
                        let suffix = class
                            .strip_prefix(&module)
                            .unwrap_or("")
                            .trim_start_matches('.')
                            .replace('.', "::");
                        if suffix.is_empty() {
                            format!("{f}::{name}")
                        } else {
                            format!("{f}::{suffix}::{name}")
                        }
                    })
                    .unwrap_or_else(|| format!("{class}::{name}"));
                let status = if n
                    .children()
                    .any(|c| c.has_tag_name("failure") || c.has_tag_name("error"))
                {
                    "failed"
                } else if n.children().any(|c| c.has_tag_name("skipped")) {
                    "skipped"
                } else {
                    "passed"
                };
                let mut case = test(
                    id,
                    status,
                    n.children()
                        .filter_map(|c| c.text())
                        .collect::<Vec<_>>()
                        .join("\n"),
                    file,
                    n.attribute("line")
                        .and_then(|l| l.parse::<u32>().ok())
                        .and_then(|line| line.checked_add(1)),
                    metadata,
                );
                case.duration_ms = n.attribute("time").and_then(|time| time.parse().ok()).and_then(seconds_to_milliseconds);
                case.failure_location = n.children().find(|node| node.has_tag_name("failure") || node.has_tag_name("error"))
                    .and_then(|node| node.text()).and_then(pytest_failure_location);
                case
            })
            .collect());
    }
    let v: Value = serde_json::from_str(raw)?;
    Ok(v["testResults"]
        .as_array()
        .context("Missing test results")?
        .iter()
        .flat_map(|suite| {
            suite["assertionResults"]
                .as_array()
                .into_iter()
                .flatten()
                .map(|a| {
                    let status = match a["status"].as_str() {
                        Some("passed") => "passed",
                        Some("failed") => "failed",
                        Some("pending" | "todo" | "skipped" | "disabled") => "skipped",
                        _ => "unknown",
                    };
                    let mut case = test(
                        a["fullName"]
                            .as_str()
                            .or_else(|| a["title"].as_str())
                            .unwrap_or("unknown")
                            .into(),
                        status,
                        a["failureMessages"]
                            .as_array()
                            .map(|m| {
                                m.iter()
                                    .filter_map(Value::as_str)
                                    .collect::<Vec<_>>()
                                    .join("\n")
                            })
                            .unwrap_or_default(),
                        suite["name"].as_str().map(str::to_string),
                        a["location"]["line"].as_u64().map(|l| l as u32),
                        metadata,
                    );
                    case.duration_ms = a["duration"].as_f64().and_then(milliseconds);
                    case
                })
        })
        .collect())
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/coverage/results.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/coverage/results.rs"><storycode:paste select="#f-60cbf3a3d12c-test"/><storycode:paste select="#f-60cbf3a3d12c-discover"/><storycode:paste select="#f-60cbf3a3d12c-json_from_output"/><storycode:paste select="#f-60cbf3a3d12c-parse"/></storycode:file>

</storycode:doc>
