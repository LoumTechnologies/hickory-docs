<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Bind runner discovery to saved-source observations

For maintainers changing saved-source runner discovery.

Runner discovery can build or import a project and can change files. Capture the saved snapshot before starting it, compare after it exits, and retain the earlier hashes rather than silently assigning its listing to new bytes. These are bounded workspace snapshots, not frozen inputs or proof of all runtime dependencies. Normalize reported file paths through the selected project and workspace; a runner name without a source remains unlocated.

Bats contributes declarations from saved test files. The same observation
envelope records their hashes and source state so the editor can verify a
navigation request. The listing identifies its source so a UI can distinguish
declared tests from native runner membership. Ruby uses this path for explicit
Minitest methods in the selected Gemfile project. Navigation carries the same
saved hash proof and can follow a unique authored declaration. The fixture
opens discovery from a production source file and checks that other projects
and bundled dependencies stay outside the listing.

PHPUnit writes its XML inventory in the held artifact directory. Use the
test class's file and each method's native ID to match retained JUnit cases.
A filtered observation verifies the exact set PHPUnit will select before a
failed-only run can start.

Microsoft Testing Platform can return source coordinates when a built test
module supports JSON discovery. Use the SDK listing to find modules, check that
each is an ordinary assembly in a selected project's build directory, and
reconcile the native and SDK rosters by name and multiplicity. When each
JSON case has a distinct GUID, retain the GUID and the source location from
the same record, even when display names repeat. A location must point into
the saved source snapshot. Without distinct GUIDs, a location can still
attach to a unique name in the initial roster.

<ui:copy id="runner-discovery-observation-0">
//! Observe a runner listing against saved source before and after it executes.
use super::*;
use sha2::{Digest, Sha256};
fn hash(bytes: &[u8]) -> String {
    format!("{:x}", Sha256::digest(bytes))
}
fn source_state(
    before: &BTreeMap<String, String>,
    after: &BTreeMap<String, String>,
) -> &'static str {
    if before != after {
        "historical"
    } else if before.is_empty() {
        "unknown"
    } else {
        "current"
    }
}
pub(super) fn source_path(root: &Path, project: &Path, path: &Path) -> Option<String> {
    let absolute = if path.is_absolute() { path.to_path_buf() } else { project.join(path) };
    absolute.canonicalize().ok().filter(|path| path.starts_with(root) && path.is_file())
        .map(|path| store::relative(root, &path))
}

pub(super) fn source_paths(root: &Path, project: &Path, tests: &mut [TestResult]) {
    for test in tests {
        test.path = test.path.as_deref().and_then(|path| source_path(root, project, Path::new(path)));
        if test.path.is_none() || test.line == Some(0) {
            test.line = None;
        }
        test.failure_location = test.failure_location.take().and_then(|mut location| {
            location.path = source_path(root, project, Path::new(&location.path))?;
            Some(location)
        });
    }
}
</ui:copy>

Pytest collection supplies native node IDs. Only after the saved snapshot
stabilizes do we locate those collected cases in source. For parameterized
cases we keep the full native ID and use its method name for the link. A
single declaration can supply a location to many distinct cases. Apply the
shared source mapper to every provider's stable locations. A mapping error
leaves the provider's case listing and generated-file locations readable.
Callers can request just the native .NET listing in the foreground and
resolve structured locations separately. The location-only request builds
the VSTest assemblies without repeating the native console listing. The
view joins the observed multiplicity of each identity against the original names and source hashes. For a .NET project or solution, discovery can enrich the existing listing
with locations from its built VSTest assemblies. Use the saved solution's
declared membership and private assembly preparation per test project.
Reuse one private helper per SDK console within the discovery request.
Hold each member directory before starting commands and merge locations
by native ID across the solution. For a literal multi-target project, inspect
each framework in its own artifact directory. Repeated IDs within one target
or across projects remain ambiguous. Repetition across frameworks can supply
a declaration link only when each reported position agrees and the structured
and initial listings have the same multiplicity. Exact case execution still
requires an unambiguous runner identity.
An unsupported project, ambiguous case or unavailable adapter location
leaves the standard listing usable. Discovery used to authorize
execution keeps its original selection proof.

Go pairs the names reported by the built test package with its active test
files, so declarations excluded by build constraints cannot claim a link.

Plan through the existing provider, then observe the real runner between two saved snapshots. The fingerprint binds workspace, project, language, captured bytes and reported names/locations. The listing does not become execution authority or a test result. Capture the physical root before planning and hold the project directory through execution. If that root disappears or is replaced, retain the observed names and output as historical, clear location claims, and avoid reading replacement source to bless an equal-byte listing.

<ui:copy id="runner-discovery-observation-1">
#[cfg(unix)]
type VstestSourceRows = BTreeMap<String, Option<(String, u32, usize)>>;

#[cfg(unix)]
fn merge_vstest_target(project: &mut VstestSourceRows, cases: &[Value]) {
    let mut target = VstestSourceRows::new();
    for case in cases {
        let Some(id) = case["id"].as_str() else { continue };
        let location = case["path"].as_str().map(str::to_owned)
            .zip(case["line"].as_u64().and_then(|line| u32::try_from(line).ok()).filter(|line| *line > 0))
            .map(|(path, line)| (path, line, 1));
        target.entry(id.to_owned()).and_modify(|value| *value = None).or_insert(location);
    }
    for (id, next) in target {
        project.entry(id).and_modify(|value| {
            match (value.as_mut(), next.as_ref()) {
                (Some((path, line, count)), Some((other_path, other_line, _)))
                    if path == other_path && line == other_line => *count += 1,
                _ => *value = None,
            }
        }).or_insert(next);
    }
}

#[cfg(unix)]
fn merge_vstest_project(all: &mut VstestSourceRows, project: VstestSourceRows) {
    for (id, location) in project {
        all.entry(id).and_modify(|value| *value = None).or_insert(location);
    }
}

#[cfg(unix)]
async fn vstest_source_locations(
    project: &Path, manifest: Option<&str>, files: &BTreeMap<String, String>, root: &Path,
    scope: &crate::serve::resource_inputs::RootIdentity,
    artifacts: &mut commands::PrivateArtifacts,
) -> Result<VstestSourceRows> {
    fn is_project(path: &str) -> bool {
        matches!(Path::new(path).extension().and_then(|ext| ext.to_str()), Some("csproj" | "fsproj" | "vbproj"))
    }
    fn is_solution(path: &str) -> bool {
        matches!(Path::new(path).extension().and_then(|ext| ext.to_str()), Some("sln" | "slnx"))
    }
    let manifests = if let Some(manifest) = manifest {
        let (inventory, _) = validate_coverage_manifest(root, manifest, files)?;
        if is_project(manifest) { vec![manifest.to_owned()] } else { inventory.members }
    } else {
        let names = files.keys().filter(|path| root.join(path).parent() == Some(project));
        let solutions = names.clone().filter(|path| is_solution(path)).collect::<Vec<_>>();
        let projects = names.filter(|path| is_project(path)).collect::<Vec<_>>();
        match (solutions.as_slice(), projects.as_slice()) {
            ([], [project]) => vec![(*project).clone()],
            ([solution], _) => {
                let inventory = hick_plugins::project_membership(root, Path::new(solution))?;
                ensure!(files.get(solution.as_str()) == Some(&inventory.manifest_hash), "Saved solution membership changed");
                inventory.members
            }
            _ => return Ok(BTreeMap::new()),
        }
    };
    let mut locations = BTreeMap::new();
    let mut helpers = crate::test_debug_sessions::VstestHelpers::new();
    for (index, manifest) in manifests.into_iter().filter(|path| is_project(path)).enumerate() {
        ensure!(files.contains_key(&manifest), "VSTest project is outside the saved listing");
        scope.check(root).map_err(anyhow::Error::msg)?;
        let path = safe_path(root, &manifest)?;
        let cwd = path.parent().context("Missing VSTest project directory")?;
        let held = std::fs::File::open(cwd)?;
        ensure!(same_file::Handle::from_file(held.try_clone()?)? == same_file::Handle::from_path(cwd)?,
            "VSTest project directory changed");
        use std::io::Read;
        let mut source = String::new();
        std::fs::File::open(&path)?.take(2_097_153).read_to_string(&mut source)?;
        ensure!(source.len() <= 2_097_152 && files.get(&manifest) == Some(&hash(source.as_bytes())),
            "The VSTest project changed before discovery");
        let frameworks = hick_plugins::declared_dotnet_launch_frameworks(&source);
        let targets = if frameworks.len() > 1 {
            frameworks.iter().map(|framework| Some(framework.as_str())).collect::<Vec<_>>()
        } else { vec![None] };
        let file = Path::new(path.file_name().context("Missing .NET project filename")?);
        let mut project_rows = VstestSourceRows::new();
        for (target_index, framework) in targets.into_iter().enumerate() {
            let work = artifacts.child(&format!("vstest-member-{index}-{target_index}"))?;
            let artifacts = &*artifacts;
            let held = &held;
            let execute = |argv: Vec<String>| async move {
                scope.check(root).map_err(anyhow::Error::msg)?;
                artifacts.check()?;
                let output = runner::execute_held(&argv, cwd, None, Some(held), Some(artifacts.path())).await?;
                ensure!(output.code == Some(0), "Structured VSTest discovery command failed");
                scope.check(root).map_err(anyhow::Error::msg)?;
                artifacts.check()?;
                Ok::<_, anyhow::Error>(output.text)
            };
            let options = crate::test_debug_sessions::VstestBuildOptions { framework, configuration: None };
            let Some(mut argv) = crate::test_debug_sessions::prepare_vstest_assembly_for(
                file, &work, &mut helpers, options, execute,
            ).await? else { continue };
            argv.push("--list".into());
            let output = execute(argv).await?;
            let mut frames = output.lines().filter_map(|line| serde_json::from_str::<Value>(line).ok())
                .filter(|row| row["kind"] == "discovered" && row["version"] == 1);
            let frame = frames.next().context("Structured VSTest result unavailable")?;
            ensure!(frames.next().is_none(), "Multiple structured VSTest results");
            merge_vstest_target(&mut project_rows, frame["cases"].as_array().context("Missing VSTest cases")?);
        }
        merge_vstest_project(&mut locations, project_rows);
    }
    Ok(locations)
}

#[cfg(unix)]
fn attach_vstest_targets(tests: &mut [TestResult], locations: &VstestSourceRows) {
    let mut counts = BTreeMap::new();
    for test in tests.iter() { *counts.entry(test.id.clone()).or_insert(0usize) += 1; }
    for test in tests {
        if let Some(Some((path, line, count))) = locations.get(&test.id)
            && counts.get(&test.id) == Some(count)
        {
            test.path = Some(path.clone());
            test.line = Some(*line);
        }
    }
}

// Microsoft Testing Platform uses the same name-to-location reconciliation on Windows.
fn attach_vstest_source(tests: &mut [TestResult], locations: &BTreeMap<String, (String, u32)>) {
    let mut counts = BTreeMap::new();
    for test in tests.iter() { *counts.entry(test.id.clone()).or_insert(0) += 1; }
    for test in tests {
        if counts.get(&test.id) == Some(&1)
            && let Some((path, line)) = locations.get(test.id.as_str())
        {
            test.path = Some(path.clone());
            test.line = Some(*line);
        }
    }
}

type MtpMethods = BTreeMap<String, Value>;

async fn bind_mtp_locations(
    root: &Path, project: &Path, held: &std::fs::File, artifacts: &Path,
    members: &[String], output: &str, saved: &BTreeMap<String, String>,
    scope: &crate::serve::resource_inputs::RootIdentity, tests: &mut [TestResult],
    mut methods: Option<&mut MtpMethods>,
) -> Result<bool> {
    let modules = output.lines().filter_map(|row| {
        let (count, tail) = row.trim().strip_prefix("Discovered ")?
            .split_once(" tests in assembly - ")?;
        let (path, target) = tail.rsplit_once(" (")?;
        target.strip_suffix(')')?.split_once('|')?;
        Some((Path::new(path), count.parse::<usize>().ok()?))
    }).collect::<BTreeMap<_, _>>();
    if modules.is_empty() || modules.len() > 64
        || modules.values().try_fold(0usize, |sum, count| sum.checked_add(*count)) != Some(tests.len())
    {
        return Ok(false);
    }
    let mut locations = BTreeMap::new();
    let mut roster = BTreeMap::new();
    for test in tests.iter() {
        *roster.entry(test.id.clone()).or_insert(0usize) += 1;
    }
    let mut reported = BTreeMap::new();
    let mut native = BTreeMap::<String, std::collections::VecDeque<TestResult>>::new();
    let mut ids = std::collections::BTreeSet::new();
    for (module, expected) in modules {
        if module.extension().and_then(|extension| extension.to_str()) != Some("dll")
            || !members.iter().any(|member| {
                root.join(member).parent().is_some_and(|parent| module.starts_with(parent.join("bin")))
            })
            || module.canonicalize().ok().as_deref() != Some(module)
            || !module.is_file()
        {
            return Ok(false);
        }
        scope.check(root).map_err(anyhow::Error::msg)?;
        let argv = ["dotnet", module.to_str().context("Test assembly path is not UTF-8")?,
            "--list-tests", "json", "--no-banner"].map(str::to_owned);
        let report = runner::execute_report_held(&argv, project, Some(held), Some(artifacts)).await?;
        let Some(raw) = report.report_stdout.filter(|_| report.code == Some(0)) else { return Ok(false); };
        let Ok(document) = serde_json::from_str::<Value>(&raw) else { return Ok(false); };
        let Some(cases) = document["tests"].as_array().filter(|cases| {
            document["schemaVersion"].as_u64() == Some(1) && cases.len() == expected
        }) else { return Ok(false); };
        for case in cases {
            let Some(name) = case["displayName"].as_str() else { return Ok(false); };
            *reported.entry(name.to_owned()).or_insert(0usize) += 1;
            let mut test = TestResult {
                id: case["uid"].as_str().and_then(results::mtp_case_id).unwrap_or_default(),
                runner_name: Some(name.to_owned()),
                failure_location: None,
                duration_ms: None,
                status: "discovered".into(),
                output: String::new(),
                path: None,
                line: None,
                labels: Vec::new(),
            };
            if !test.id.is_empty() {
                ids.insert(test.id.clone());
                if let Some(methods) = methods.as_deref_mut()
                    && let Some(method) = case.get("type").filter(|method| {
                        method["methodName"].as_str().is_some_and(|name| !name.is_empty())
                            && method["typeName"].as_str().is_some_and(|name| !name.is_empty())
                            && method["methodArity"].is_u64()
                            && method["parameterTypeFullNames"].as_array().is_some_and(|parameters| parameters.iter().all(Value::is_string))
                    })
                {
                    methods.insert(test.id.clone(), method.clone());
                }
            }
            let location = &case["location"];
            if let (Some(file), Some(line)) = (location["file"].as_str(), location["lineStart"].as_u64())
                && let Ok(line) = u32::try_from(line)
                && line > 0
                && Path::new(file).is_absolute()
                && let Ok(path) = Path::new(file).canonicalize()
                && path.starts_with(root)
                && path.is_file()
                && saved.contains_key(&store::relative(root, &path))
                && let Some(path) = path.to_str()
            {
                locations.insert(name.to_owned(), (path.to_owned(), line));
                test.path = Some(path.to_owned());
                test.line = Some(line);
            }
            native.entry(name.to_owned()).or_default().push_back(test);
        }
    }
    if reported != roster {
        return Ok(false);
    }
    if ids.len() == tests.len() && !ids.is_empty() {
        for test in tests {
            let mut identified = native.get_mut(&test.id).and_then(|cases| cases.pop_front())
                .context("Structured test roster changed during reconciliation")?;
            identified.labels = std::mem::take(&mut test.labels);
            *test = identified;
        }
        return Ok(true);
    }
    attach_vstest_source(tests, &locations);
    Ok(false)
}

/// Resolve a saved gutter declaration against the same native IDs the
/// coverage panel uses. A provider without verified identities cannot run a
/// broader filter in place of the selected declaration.
#[cfg(unix)]
pub(crate) async fn mtp_source_run(
    root: &Path, candidate: &crate::serve::source_tests::Candidate,
    scope: &crate::serve::resource_inputs::RootIdentity,
    framework_selected: bool,
) -> Result<Option<hick_plugins::ManifestCommand>> {
    scope.check(root).map_err(anyhow::Error::msg)?;
    let target = &candidate.target;
    let (project, manifest) = hick_plugins::dotnet_source_test_project(
        root, &root.join(&target.path), &target.path,
    ).map_err(anyhow::Error::msg)?;
    let manifest = store::relative(root, &manifest);
    let membership = hick_plugins::project_membership(root, Path::new(&manifest))?;
    let mut plan = hick_plugins::project_members_build_operation(
        root, Path::new(&manifest), &membership.manifest_hash, None, hick_plugins::ProjectBuildOperation::Test,
    )?;
    if !uses_mtp_runner(&plan.argv) {
        return Ok(None);
    }
    ensure!(!framework_selected, "Microsoft Testing Platform requires its own target selection. Discover runner cases.");
    let source = crate::serve::source_tests::saved_source(root, &target.path)
        .map_err(anyhow::Error::msg)?;
    ensure!(crate::serve::source_tests::digest(source.as_bytes()) == target.hash,
        "Saved test source changed during Microsoft Testing Platform selection. Refresh and retry.");
    let mut methods = BTreeMap::new();
    let observation = observe(root, &project, &candidate.language, Some(&manifest), scope, None,
        VstestLocations::Include, Some(&mut methods)).await?;
    ensure!(observation["case_selection"] == "mtp-uid" && observation["source_state"] == "current",
        "Microsoft Testing Platform did not provide unique saved test identities. Discover runner cases or choose the containing scope.");
    let hashes: BTreeMap<String, String> = serde_json::from_value(observation["source_hashes"].clone())?;
    ensure!(hashes.get(&target.path) == Some(&target.hash)
        && hashes.get(&manifest) == Some(&membership.manifest_hash)
        && snapshot(root)? == hashes, "Saved source changed during Microsoft Testing Platform selection. Refresh and retry.");
    scope.check(root).map_err(anyhow::Error::msg)?;
    let declaration_start = if candidate.language == "csharp" {
        hick_plugins::testing::candidates::csharp_test_start(&source, target.line, target.character)
    } else {
        None
    };
    let cases: Vec<TestResult> = serde_json::from_value(observation["tests"].clone())?;
    // A data row has its own UID and display name. Select the exact GUID
    // family only when all matched rows identify the same native method.
    let located = cases.iter().filter(|case| {
        case.path.as_deref() == Some(&target.path)
            && case.line.is_some_and(|line| line == target.line || Some(line) == declaration_start)
    }).collect::<Vec<_>>();
    let name = candidate.name_filter.as_deref().context("The saved declaration has no runner method name")?;
    let matching = located.iter().copied().filter(|case| {
        if let Some(method) = methods.get(&case.id) {
            method["methodName"].as_str() == Some(name)
        } else {
            located.len() == 1 && case.runner_name.as_deref() == Some(name)
        }
    }).collect::<Vec<_>>();
    let first = matching.first().context("The runner did not identify this saved declaration. Discover runner cases or choose the containing scope.")?;
    if located.len() > 1 {
        let method = methods.get(&first.id).context("The declaration has no unique native method identity")?;
        ensure!(located.iter().all(|case| methods.contains_key(&case.id))
            && matching.iter().all(|case| case.line == first.line && methods.get(&case.id) == Some(method)),
            "The saved location matches more than one native declaration. Discover runner cases to choose exact cases.");
    }
    ensure!(matching.len() <= 128, "The declaration has more than 128 runner cases. Discover runner cases or choose the containing scope.");
    plan.argv.push("--filter-uid".into());
    for selected in matching {
        let uid = selected.id.strip_prefix("mtp-uid:").context("Missing native test GUID")?;
        ensure!(results::mtp_case_id(uid).as_ref() == Some(&selected.id), "Invalid native test GUID");
        plan.argv.push(uid.into());
    }
    Ok(Some(plan))
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum VstestLocations { Skip, Include, Only }

pub(super) async fn inspect_vstest_locations(root: &Path, project: &Path, language: &str, manifest: Option<&str>) -> Result<Value> {
    ensure!(uses_vstest_coverlet(language), "Source-only discovery requires a .NET runner");
    let scope = crate::serve::resource_inputs::RootIdentity::bind(root);
    observe(root, project, language, manifest, &scope, None, VstestLocations::Only, None).await
}

pub(super) async fn inspect(root: &Path, project: &Path, language: &str, manifest: Option<&str>, source_locations: bool) -> Result<Value> {
    let scope=crate::serve::resource_inputs::RootIdentity::bind(root);
    observe(root, project, language, manifest, &scope, None, if source_locations { VstestLocations::Include } else { VstestLocations::Skip }, None).await
}
pub(super) async fn inspect_scoped(root:&Path,project:&Path,language:&str,manifest:Option<&str>,scope:&crate::serve::resource_inputs::RootIdentity)->Result<Value>{observe(root,project,language,manifest,scope,None,VstestLocations::Skip,None).await}
pub(super) async fn inspect_filtered_vstest(root:&Path,project:&Path,language:&str,manifest:Option<&str>,selectors:&[String],scope:&crate::serve::resource_inputs::RootIdentity)->Result<Value>{observe(root,project,language,manifest,scope,Some(selectors),VstestLocations::Skip,None).await}
pub(super) async fn inspect_filtered_phpunit(root:&Path,project:&Path,language:&str,selectors:&[String],scope:&crate::serve::resource_inputs::RootIdentity)->Result<Value>{
    ensure!(uses_phpunit(language), "Filtered PHPUnit discovery requires a PHP project");
    observe(root,project,language,None,scope,Some(selectors),VstestLocations::Skip,None).await
}
async fn observe(root:&Path,project:&Path,language:&str,manifest:Option<&str>,scope:&crate::serve::resource_inputs::RootIdentity,selectors:Option<&[String]>,vstest_locations:VstestLocations,mtp_methods:Option<&mut MtpMethods>)->Result<Value>{
    scope.check(root).map_err(anyhow::Error::msg)?;
    let workspace=crate::serve::resource_inputs::RootIdentity::fingerprint(root).map_err(anyhow::Error::msg)?;
    let held=std::fs::File::open(project)?;
    ensure!(same_file::Handle::from_file(held.try_clone()?)?==same_file::Handle::from_path(project)?,"Discovery directory changed");
    let metadata = config(project)?;
    let before = snapshot(root)?;
    let native = manifest.map(|path| validate_coverage_manifest(root, path, &before)).transpose()?;
    let mtp = uses_vstest_coverlet(language) && native.as_ref().is_some_and(|(_, plan)| uses_mtp_runner(&plan.argv));
    scope.check(root).map_err(anyhow::Error::msg)?;
    let go_scope = native.as_ref().filter(|_| language == "go")
        .map(|(inventory, plan)| commands::GoCoverageScope::checked(root, project, inventory, plan, &before))
        .transpose()?;
    let mut go_files = None;
    let mut mtp_uid = false;
    let (mut tests, output, kind) = if mtp {
        let artifacts = commands::PrivateArtifacts::new()?;
        let (inventory, plan) = native.as_ref().context("Missing Microsoft Testing Platform command")?;
        let mut command = plan.argv.clone();
        command.extend(["--list-tests".into(), "--max-parallel-test-modules".into(), "1".into()]);
        if let Some(selectors) = selectors {
            command.extend(["--filter".into(), commands::vstest_filter(selectors),
                "--ignore-exit-code".into(), "8".into()]);
        }
        let output = runner::execute_held(&command, project, None, Some(&held), Some(artifacts.path())).await?;
        ensure!(output.code == Some(0), "Microsoft Testing Platform discovery failed: {}", output.text);
        artifacts.check()?;
        let mut tests = results::discover_mtp(&output.text, &metadata)?;
        if vstest_locations != VstestLocations::Skip {
            let selected_project = [manifest.context("Missing test project manifest")?.to_owned()];
            let members = if plan.argv[2] == "--project" { &selected_project[..] } else { &inventory.members };
            match bind_mtp_locations(root, project, &held, artifacts.path(),
                members, &output.text, &before, scope, &mut tests, mtp_methods).await
            {
                Ok(exact) => mtp_uid = exact,
                Err(error) => tracing::debug!(%error, "Microsoft Testing Platform declaration links unavailable"),
            }
            artifacts.check()?;
        }
        if vstest_locations == VstestLocations::Only && !mtp_uid {
            tests.retain(|test| test.path.is_some() && test.line.is_some());
        }
        (tests, output.text, "runner")
    } else if vstest_locations == VstestLocations::Only {
        #[cfg(unix)]
        {
            let mut artifacts = commands::PrivateArtifacts::new()?;
            let locations = vstest_source_locations(project, manifest, &before, root, scope, &mut artifacts).await?;
            let tests = locations.into_iter().filter_map(|(id, location)| {
                let (path, line, count) = location?;
                Some(std::iter::repeat_with(move || TestResult {
                    id:id.clone(), runner_name:None, failure_location:None, duration_ms:None, status:"discovered".into(),
                    output:String::new(), path:Some(path.clone()), line:Some(line), labels:vec![],
                }).take(count))
            }).flatten().collect();
            (tests, String::new(), "runner")
        }
        #[cfg(not(unix))]
        bail!("Structured VSTest discovery is unavailable on this engine host");
    } else if uses_busted_luacov(language) {
        let artifacts = commands::PrivateArtifacts::new()?;
        let report = artifacts.path().join("busted-cases.json");
        let argv = commands::busted_discovery(&artifacts, &report)?;
        let output = runner::execute_held(&argv, project, None, Some(&held), Some(artifacts.path())).await?;
        ensure!(output.code == Some(0), "Busted discovery failed: {}", output.text);
        let raw = artifacts.read(&report, 8 * 1024 * 1024)?;
        (results::structured_cases(&raw, &metadata, true)?, output.text, "runner")
    } else if uses_phpunit(language) {
        let artifacts = commands::PrivateArtifacts::new()?;
        let report = artifacts.path().join("phpunit-tests.xml");
        let mut argv = commands::discovery(root, project, language)?;
        argv.extend(["--list-tests-xml".into(), report.to_str().context("PHPUnit case list path must be UTF-8")?.into()]);
        if let Some(names) = selectors {
            argv.extend(["--filter".into(), commands::phpunit_filter(names, false)?]);
        }
        let output = runner::execute_held(&argv, project, None, Some(&held), Some(artifacts.path())).await?;
        ensure!(output.code == Some(0), "PHPUnit discovery failed: {}", output.text);
        let xml = artifacts.read(&report, 8 * 1024 * 1024)?;
        (results::discover_phpunit(&xml, &metadata)?, output.text, "runner")
    } else if language == "ruby" {
        (results::discover_ruby(root, project, &before, &metadata)?, String::new(), "source")
    } else if uses_bats_kcov(language) {
        // Bats has no public case-listing output. The declaration scanner
        // reads saved files without loading Bash code or running test bodies.
        (results::discover_bats(root, project, &before, &metadata, manifest)?, String::new(), "source")
    } else {
        let mut command = commands::discovery(root, project, language)?;
        if let Some((_, native)) = &native {
            if language == "python" {
                // Keep the configured interpreter and -c selection from Projects Test.
                command.splice(..3, native.argv.iter().cloned());
            } else if language == "rust" {
                ensure!(native.cwd == project, "The saved Cargo workspace directory changed");
                command = native.argv.clone();
                command.extend(["--".into(), "--list".into()]);
            } else if let Some(scope) = &go_scope {
                scope.apply(&mut command);
            } else if uses_vstest_coverlet(language) {
                let path = root.join(manifest.context("Missing .NET manifest")?);
                command.insert(2, path.to_str().context(".NET manifest path must be UTF-8")?.into());
            } else {
                bail!("This runner does not support exact manifest discovery");
            }
        }
        if let Some(selectors)=selectors{command.extend(["--filter".into(),commands::vstest_filter(selectors)]);}
        #[allow(unused_mut)]
        let mut artifacts=commands::PrivateArtifacts::new()?;
        if language=="python" {command.extend(["-o".into(),format!("cache_dir={}",artifacts.path().join("pytest-cache").display())]);}
        if language == "go" {
            go_files = runner::go_test_metadata(project, &held, Some(artifacts.path()), go_scope.as_ref()).await;
            scope.check(root).map_err(anyhow::Error::msg)?;
            artifacts.check()?;
        }
        let output = runner::execute_held_with_go_scope(&command, project, None, &held, Some(artifacts.path()), go_scope.as_ref()).await?;
        ensure!(output.code == Some(0), "Discovery failed: {}", output.text);
        artifacts.check()?;
        let mut tests = if go_scope.is_some() {
            results::discover_go(&output.text, &metadata, true)
        } else {
            results::discover(language, &output.text, &metadata)
        };
        #[cfg(unix)]
        if vstest_locations == VstestLocations::Include && uses_vstest_coverlet(language) && !tests.is_empty() {
            match vstest_source_locations(project, manifest, &before, root, scope, &mut artifacts).await {
                Ok(locations) => attach_vstest_targets(&mut tests, &locations),
                Err(error) => tracing::debug!(%error, "Structured VSTest source locations unavailable"),
            }
        }
        (tests, output.text, "runner")
    };
    let original=scope.check(root).is_ok();
    let after = if original{snapshot(root)?}else{BTreeMap::new()};
    if !original{for test in &mut tests{test.path=None;test.line=None;}}
    else if kind == "runner"{source_paths(root, project, &mut tests);}
    if uses_phpunit(language) {
        exact::qualify("phpunit-cobertura", &mut tests);
    } else if uses_busted_luacov(language) {
        exact::qualify("busted-luacov", &mut tests);
    } else if matches!(language, "typescript" | "javascript" | "tsx" | "jsx" | "typescriptreact" | "javascriptreact")
        && let Ok(provider) = commands::js_runner(project)
    {
        exact::qualify(provider, &mut tests);
    }
    let state = if original{source_state(&before, &after)}else{"historical"};
    let mut mappings = BTreeMap::new();
    if state == "current" {
        if language == "python" {
            results::bind_pytest_declarations(root, &before, &mut tests);
        }
        if let Some(metadata) = &go_files
            && let Err(error) = results::bind_go_declarations(root, project, &before, &output, metadata, go_scope.as_ref(), &mut tests)
        {
            tracing::debug!(%error, "Go discovery declaration links unavailable");
        }
        let mut locations = BTreeMap::new();
        mapping::extend_test_locations(&mut locations, &tests);
        if !locations.is_empty() {
            match crate::source_mapping::capture(root, &before, &locations) {
                Ok(captured) => mappings = captured,
                Err(error) => tracing::debug!(%error, "Discovery author locations unavailable"),
            }
        }
    }
    let project = store::relative(root, project);
    // Runner output may interleave packages in a different order during
    // revalidation. Keep multiplicity and source coordinates in the identity.
    let mut identities = tests.iter().map(|test| (&test.id, &test.path, &test.line)).collect::<Vec<_>>();
    identities.sort_unstable();
    let fingerprint = hash(&serde_json::to_vec(
        &json!({"version":1,"workspace":workspace,"project":project,"manifest":manifest,"language":language,"sources":before,"tests":identities}),
    )?);
    Ok(
        json!({"version":1,"tests":tests,"output":output,"metadata":metadata,"project":project,"manifest":manifest,"language":language,"discovery":kind,"can_run_cases":!mtp||mtp_uid,"case_selection":mtp_uid.then_some("mtp-uid"),"source_hashes":before,"source_state":state,"source_changed_during_discovery":!original||before!=after,"source_frozen":false,"mappings":mappings,"workspace_id":workspace,"fingerprint":fingerprint}),
    )
}
</ui:copy>

The Bats witness discovers saved declarations without starting an interpreter.
It verifies the same case identity under one author and under competing authors.
The model checks also preserve pre-run bytes, distinguish empty snapshots and
reject escaped or unresolved paths.

<ui:copy id="runner-discovery-observation-2">
#[cfg(test)]
mod tests {
    use super::*;
    #[cfg(unix)]
    #[test]
    fn vstest_target_locations_require_consistent_positions_and_multiplicity() {
        let row = |id: &str, line| json!({"id":id,"path":"Tests.cs","line":line});
        let mut project = VstestSourceRows::new();
        merge_vstest_target(&mut project, &[row("same",7),row("different",8),row("ambiguous",9),row("ambiguous",9)]);
        merge_vstest_target(&mut project, &[row("same",7),row("different",10),row("unique",11)]);
        assert_eq!(project["same"],Some(("Tests.cs".into(),7,2)));
        assert_eq!(project["different"],None);
        assert_eq!(project["ambiguous"],None);
        assert_eq!(project["unique"],Some(("Tests.cs".into(),11,1)));
        let mut all = VstestSourceRows::new();
        merge_vstest_project(&mut all,project);
        let mut tests=results::discover("csharp","The following Tests are available:\n    same\n    same\n    unique\n    unique\n",&Config::default());
        attach_vstest_targets(&mut tests,&all);
        assert_eq!(tests[0].line,Some(7));
        assert_eq!(tests[1].line,Some(7));
        assert_eq!(tests[2].line,None);
        let mut second=VstestSourceRows::new();
        merge_vstest_target(&mut second,&[row("same",7)]);
        merge_vstest_project(&mut all,second);
        assert_eq!(all["same"],None);
    }
    #[tokio::test]
    async fn ruby_discovery_lists_saved_declarations_in_the_owning_project() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        let project = root.join("app");
        let source = "class RubyCase < Minitest::Test\n  def test_choice\n  end\nend\n";
        for directory in ["app/nested", "app/vendor", "outside"] {
            std::fs::create_dir_all(root.join(directory)).unwrap();
            std::fs::write(root.join(directory).join("excluded.rb"), source).unwrap();
        }
        std::fs::write(project.join("Gemfile"), "raise 'must never run'").unwrap();
        std::fs::write(project.join("nested/Gemfile"), "").unwrap();
        std::fs::write(project.join("main.rb"), "raise 'must never run'").unwrap();
        std::fs::write(project.join("case.rb"), source).unwrap();
        std::fs::write(project.join("Cases.md"), format!(
            "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"case.rb\">\n{source}</h:file>\n</h:doc>\n"
        )).unwrap();
        let request = serde_json::from_value(json!({"action":"discover","language":"ruby","path":"app/main.rb"})).unwrap();
        let report = dispatch(&root, request).await.unwrap();
        assert_eq!(report["project"], "app");
        assert_eq!(report["discovery"], "source");
        assert_eq!(report["tests"].as_array().unwrap().len(), 1);
        assert_eq!(report["tests"][0]["runner_name"], "RubyCase#test_choice");
        assert_eq!(report["mappings"]["app/case.rb"]["2"], json!({"path":"app/Cases.md","line":4}));
    }

    #[tokio::test]
    async fn bats_discovery_maps_unique_authored_declarations() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        let tests = "@test \"choice\" {\n  true\n}\n";
        let author = format!(
            "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Tests\n<h:file path=\"tests.bats\">\n{tests}</h:file>\n</h:doc>\n"
        );
        std::fs::write(root.join("tests.bats"), tests).unwrap();
        std::fs::write(root.join("Tests.md"), &author).unwrap();
        let listing = inspect(&root, &root, "bats", None, true).await.unwrap();
        assert_eq!(listing["discovery"], "source");
        assert_eq!(listing["tests"][0]["runner_name"], "choice");
        assert_eq!(listing["tests"][0]["path"], "tests.bats");
        assert_eq!(listing["mappings"]["tests.bats"]["1"], json!({"path":"Tests.md","line":4}));

        std::fs::write(root.join("Other.md"), format!("# Other author\n{author}")).unwrap();
        let shared = inspect(&root, &root, "bats", None, true).await.unwrap();
        assert_eq!(shared["tests"], listing["tests"]);
        assert!(shared["mappings"]["tests.bats"]["1"].is_null());
    }

    #[test]
    fn discovery_observation_does_not_relabel_old_listing_with_new_source() {
        let before = BTreeMap::from([("test.py".into(), "before".into())]);
        assert_eq!(source_state(&before, &before), "current");
        let after = BTreeMap::from([("test.py".into(), "after".into())]);
        assert_eq!(source_state(&before, &after), "historical");
        assert_eq!(before["test.py"], "before");
        assert_eq!(source_state(&BTreeMap::new(), &BTreeMap::new()), "unknown");
    }
    #[test]
    fn discovery_observation_normalizes_project_relative_paths_without_escape() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        let project = root.join("nested");
        std::fs::create_dir_all(&project).unwrap();
        std::fs::write(project.join("test.py"), "def test_a(): pass").unwrap();
        let row = |path: &str, line| TestResult {
            id: "case".into(),
            runner_name: None, failure_location: None,
            duration_ms: None,
            status: "discovered".into(),
            output: "".into(),
            path: Some(path.into()),
            line,
            labels: vec![],
        };
        let mut tests = vec![
            row("test.py", Some(3)),
            row("../missing.py", Some(1)),
            row("test.py", Some(0)),
        ];
        source_paths(&root, &project, &mut tests);
        assert_eq!(tests[0].path.as_deref(), Some("nested/test.py"));
        assert_eq!(tests[0].line, Some(3));
        assert!(tests[1].path.is_none());
        assert!(tests[1].line.is_none());
        assert!(tests[2].line.is_none());
        let outside = tempfile::NamedTempFile::new().unwrap();
        let mut escaped = vec![row(&outside.path().to_string_lossy(), Some(1))];
        escaped[0].failure_location = Some(TestFailureLocation { path: outside.path().to_string_lossy().into_owned(), line: 1 });
        source_paths(&root, &project, &mut escaped);
        assert!(escaped[0].failure_location.is_none());
        assert!(escaped[0].path.is_none());
        assert!(escaped[0].line.is_none());
    }
}
</ui:copy>

<ui:file path="crates/hickory-cli/src/coverage/discovery.rs"><ui:paste select="#runner-discovery-observation-0"/><ui:paste select="#runner-discovery-observation-1"/><ui:paste select="#runner-discovery-observation-2"/></ui:file>
</ui:doc>
