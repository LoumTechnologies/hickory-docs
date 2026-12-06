<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Select JavaScript tests without widening native file scope

For maintainers tracing an editor Run or retained failure to the native runner selection, source authority and measurement.

A framework name identifies a case only within its source file and runner project. A global union of failed names and files creates a Cartesian selection, so two files with crossed failures execute passing cases too. This adapter runs one exact file group at a time and merges the producer's Istanbul maps. It retains each native result suite before retiring a changed project or checking that the executed pairs exactly match the requested failures. It compares the native regular expression against every previously observed name before running any group. Jest compiles name patterns case-insensitively. When the runtime supports scoped flag modifiers, disable that flag inside the exact expression. Probe the runtime first; on older runtimes, a case-only competitor refuses before bodies. Escaped metacharacters stay literal. It refuses multiple native projects or ambiguous same-file names; it does not invent harness identity.

Jest provides exact `runTestsByPath`. Vitest positional filters match substrings, so its public specification API selects one exact real file before running any bodies. Vitest collection uses its public no-body API and the same native JSON reporter as execution. Its ordinary list command emits presentation names with ` > ` separators, which cannot be parsed back into literal suite/test names. A framed internal JSON result keeps producer hierarchy names intact even when diagnostics contain braces. Reporter/cache files stay under the existing Rust-held artifact root, whose identity is checked before the observation is adopted. Configuration remains the project's native configuration. The same driver serves source-adjacent terminal runs: preserve the explicitly labelled name-filter family, select one exact native file, keep filter whitespace, and require the same captured saved bytes before bodies. Empty filter means only an explicitly requested containing-file scope; an empty native test name remains expressible for exact retained reruns. Producer libraries resolve through their own package dependencies, including isolated package layouts. Coverage and result exports use the original private artifact parent; the Rust collector still checks its held directory identity and reads reports without following links. Arbitrary project/test code remains trusted code, not a sandbox.

<ui:copy id="exact-failed-js-native-driver">
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import crypto from 'node:crypto';
import {createRequire} from 'node:module';
import {pathToFileURL} from 'node:url';
import {spawnSync} from 'node:child_process';
const spec=JSON.parse(process.argv.at(-1));
const require=createRequire(path.join(spec.project,'package.json'));
const original={dev:spec.project_dev,ino:spec.project_ino};
function assertProject(){const current=fs.statSync(spec.project,{bigint:true}),cwd=fs.statSync(process.cwd(),{bigint:true});if(fs.realpathSync(spec.project)!==spec.project||String(current.dev)!==original.dev||String(current.ino)!==original.ino||cwd.dev!==current.dev||cwd.ino!==current.ino)throw Error('Original collector project was replaced; no further native test group was started');}
function source(file,hash){assertProject();if(fs.realpathSync(file)!==file||crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex')!==hash)throw Error('Original selected test source changed');return file;}
function scopedPattern(pattern){try{const probe=new RegExp('(?-i:^Case$)','i');if(probe.test('Case')&&!probe.test('case'))return '(?-i:'+pattern+')';}catch{}return null;}
function exactPattern(names,known){const escaped=names.map(name=>name.replace(/[.*+?^${}()|[\]\\]/g,'\\$&'));let pattern='^(?:'+escaped.join('|')+')(?![\\s\\S])';if(spec.provider==='jest')pattern=scopedPattern(pattern)??pattern;const native=new RegExp(pattern,spec.provider==='jest'?'i':'');if(names.some(name=>!known.includes(name))||known.some(name=>native.test(name)!==names.includes(name)))throw Error('Native matching cannot select the exact failed names without additional known bodies');return pattern;}
function jestCore(){return createRequire(createRequire(require.resolve('jest')).resolve('@jest/core'));}
function coverageModules(){return createRequire(spec.provider==='jest'?jestCore().resolve('@jest/reporters'):require.resolve('@vitest/coverage-v8'));}
async function runNative(file,pattern,directory,coverage){
 const result=path.join(directory,'results.json');
 if(spec.provider==='jest'){
  const {configs}=await jestCore()('jest-config').readConfigs({_:[], $0:'hickory-source-selection'},[spec.project]);
  if(configs.length!==1)throw Error('Source selection requires a qualified Jest project');
  const argv=[require.resolve('jest/bin/jest'),'--runTestsByPath',file,'--cacheDirectory',path.join(directory,'jest-cache'),'--json','--outputFile',result];
  if(pattern!==undefined)argv.push('--testNamePattern',pattern);
  if(coverage)argv.push('--coverage','--coverageReporters=json','--coverageDirectory',directory);else argv.push('--coverage=false');
  assertProject();const child=spawnSync(process.execPath,argv,{cwd:spec.project,encoding:'utf8',maxBuffer:16*1024*1024});process.stdout.write(child.stdout||'');process.stderr.write(child.stderr||'');if(child.error||![0,1].includes(child.status))throw Error('Native Jest process unavailable: '+(child.error||child.status));
 }else if(spec.provider==='vitest'){
  const {createVitest}=await import(pathToFileURL(require.resolve('vitest/node')).href);
  const debugging=spec.mode==='debug';
  const workerOptions=debugging?{pool:'forks',maxWorkers:1,fileParallelism:false,testTimeout:0,inspect:false,inspectBrk:false,sequence:{setupFiles:'list'}}:{};
  const ctx=await createVitest('test',{...workerOptions,watch:false,run:true,cache:false,reporters:coverage?['json']:['default','json'],outputFile:result,testNamePattern:pattern,coverage:coverage?{enabled:true,reporter:['json'],reportsDirectory:directory,clean:false,cleanOnRerun:false,reportOnFailure:true}:{enabled:false}},{cacheDir:path.join(directory,'vite-cache')});
  try{
   await ctx.init();assertProject();
   const matches=(await ctx.globTestSpecifications()).filter(item=>fs.realpathSync(item.moduleId)===file);
   if(matches.length!==1)throw Error('Source selection requires one qualified Vitest specification');
   if(debugging){
    const config=matches[0].project.config;
    if(config.browser?.enabled||config.pool!=='forks')throw Error('Vitest Debug requires a Node fork worker');
    const setup=path.join(directory,'inspect-worker.mjs');
    const record=JSON.stringify(spec.worker_record);
    fs.writeFileSync(setup, [
     "import { open, url, waitForDebugger } from 'node:inspector';",
     "import { writeFileSync, renameSync } from 'node:fs';",
     'const record = '+record+';',
     "open(0, '127.0.0.1');",
     'const port = Number(new URL(url()).port);',
     "writeFileSync(record+'.tmp', JSON.stringify({kind:'attach',processId:process.pid,port}), {flag:'wx',mode:0o600});",
     "renameSync(record+'.tmp', record);",
     'waitForDebugger();',
    ].join('\n'),{flag:'wx',mode:0o600});
    config.setupFiles=[setup,...config.setupFiles];
    source(file,spec.source_hash);
    source(path.join(spec.project,'package.json'),spec.manifest_hash);
   }
   await ctx.runTestSpecifications(matches,true);
  }finally{await ctx.close();}
 }else throw Error('Unsupported JavaScript test provider');
 return JSON.parse(fs.readFileSync(result,'utf8'));
}
function reportedSource(suite,file){if(path.resolve(suite.name)!==file)throw Error('Native runner reported an unrequested source file');}
assertProject();
if(spec.mode==='discover'){
 if(spec.provider!=='vitest')throw Error('Native collection reporter mode requires Vitest');
 const directory=process.env.HICKORY_COLLECTOR_ARTIFACTS;if(!directory)throw Error('Native discovery requires its held private artifact scope');const result=path.join(directory,'discovery-results.json');
 const {createVitest}=await import(pathToFileURL(require.resolve('vitest/node')).href);
 const ctx=await createVitest('test',{watch:false,run:true,cache:false,reporters:['json'],outputFile:result,coverage:{enabled:false}},{cacheDir:path.join(directory,'vite-cache')});
 try{await ctx.init();assertProject();const collected=await ctx.collectTests(await ctx.globTestSpecifications());if(collected.unhandledErrors.length)throw Error('Native Vitest collection failed');await ctx.report('onFinished',ctx.state.getFiles(),collected.unhandledErrors);assertProject();const native=JSON.parse(fs.readFileSync(result,'utf8'));process.stdout.write('HICKORY_NATIVE_DISCOVERY_V1 '+JSON.stringify(native)+'\n');}finally{await ctx.close();}
}else if(spec.mode==='debug'&&spec.provider==='vitest'){
 const file=source(spec.file,spec.source_hash);
 source(path.join(spec.project,'package.json'),spec.manifest_hash);
 if(typeof spec.pattern!=='string'||!spec.pattern)throw Error('Choose a Vitest test name filter');
 const native=await runNative(file,spec.pattern,spec.artifacts,false);
 for(const suite of native.testResults||[])reportedSource(suite,file);
 if(native.numPassedTests+native.numFailedTests===0&&native.success!==false)throw Error('No Vitest tests executed for the selected file and name filter');
 process.exitCode=native.success===false||native.numFailedTestSuites>0||native.numFailedTests>0?1:0;
 assertProject();
}else if(spec.mode==='debug'){
 const file=source(spec.file,spec.source_hash);
 const manifest=path.join(spec.project,'package.json');
 source(manifest,spec.manifest_hash);
 if(spec.provider!=='jest'||typeof spec.pattern!=='string'||!spec.pattern)throw Error('Choose a Jest test name filter');
 const pattern=scopedPattern(spec.pattern);
 if(pattern===null)throw Error('This Node runtime cannot express a case-sensitive Jest source name filter');
 const options={_: [file],$0:'hickory-jest-debug',runTestsByPath:true,runInBand:true,watch:false,watchAll:false,coverage:false,cacheDirectory:path.join(spec.artifacts,'jest-cache'),testNamePattern:pattern};
 const {configs}=await jestCore()('jest-config').readConfigs(options,[spec.project]);
 if(configs.length!==1)throw Error('Source selection requires one qualified Jest project');
 source(file,spec.source_hash);
 source(manifest,spec.manifest_hash);
 const {results}=await require('jest').runCLI(options,[spec.project]);
 for(const suite of results.testResults)reportedSource({name:suite.testFilePath},file);
 if(results.numPassedTests+results.numFailedTests===0)throw Error('No Jest tests executed for the selected file and name filter');
 process.exitCode=results.success?0:1;
 assertProject();
}else if(spec.mode==='source'){
 const file=source(spec.file,spec.source_hash);let pattern=spec.pattern??undefined;
 if(pattern!==undefined&&spec.provider==='jest'){pattern=scopedPattern(pattern);if(pattern===null)throw Error('This runtime cannot express case-sensitive source name filters; use runner discovery or explicitly run the containing file');}
 const directory=fs.mkdtempSync(path.join(os.tmpdir(),'hickory-source-tests-')),identity=fs.statSync(directory,{bigint:true});
 try{const native=await runNative(file,pattern,directory,false);for(const suite of native.testResults||[])reportedSource(suite,file);process.exitCode=native.success===false||native.numFailedTestSuites>0||native.numFailedTests>0?1:0;assertProject();}finally{try{const now=fs.lstatSync(directory,{bigint:true});if(!now.isSymbolicLink()&&now.dev===identity.dev&&now.ino===identity.ino)fs.rmSync(directory,{recursive:true,force:true});}catch{}}
}else{
 const groups=spec.groups;
 if(!Array.isArray(groups)||!groups.length||groups.length>128)throw Error('Bounded exact file selection required');
 const patterns=new Map(),files=new Set();
 for(const group of groups){if(typeof group.file!=='string'||files.has(group.file)||!Array.isArray(group.names)||!group.names.length||group.names.length>1024||new Set(group.names).size!==group.names.length||group.names.some(name=>typeof name!=='string'||name.length>16384)||!Array.isArray(group.known_names)||group.known_names.length>4096||group.known_names.some(name=>typeof name!=='string'||name.length>16384)||new Set(group.known_names).size!==group.known_names.length)throw Error('Unambiguous bounded source/name groups required');files.add(group.file);patterns.set(group.file,exactPattern(group.names,group.known_names));source(group.file,group.hash);}
 const producer=coverageModules(),coverage=producer('istanbul-lib-coverage').createCoverageMap({}),suites=[];let failed=false;
 const retain=complete=>fs.writeFileSync(spec.result,JSON.stringify({testResults:suites,hickory_exact_complete:complete}));
 function exportCoverage(){const context=producer('istanbul-lib-report').createContext({dir:spec.reports,coverageMap:coverage});producer('istanbul-reports').create('lcovonly').execute(context);}
 for(const [index,group]of groups.entries()){
  const file=source(group.file,group.hash),directory=path.join(spec.artifacts,'exact-'+index);fs.mkdirSync(directory);
  const native=await runNative(file,patterns.get(group.file),directory,true),rows=native.testResults||[];
  // Retain native observations before checking changed authority or complete selection.
  suites.push(...rows);retain(false);const executed=[];
  for(const suite of rows){reportedSource(suite,file);if(suite.message)process.stderr.write(suite.message+'\n');for(const test of suite.assertionResults||[]){if(['passed','failed'].includes(test.status)){executed.push(test.fullName);failed ||= test.status==='failed';}}}
  if(executed.length!==group.names.length||new Set(executed).size!==executed.length||executed.some(name=>!group.names.includes(name)))throw Error('Native runner did not execute exactly the selected failed identities; observations retained');
  coverage.merge(JSON.parse(fs.readFileSync(path.join(directory,'coverage-final.json'),'utf8')));exportCoverage();assertProject();
 }
 exportCoverage();retain(true);process.exitCode=failed?1:0;
}
</ui:copy>

Native source/hash/physical-file checks cover every requested group before any body, then repeat at each group. Retain each returned native suite before checking whether the root retired; a later refusal keeps observed outcomes while preventing the next group. A terminal source run uses the same exact file mechanism without inventing per-case verification from its exit code.

The maintained provider replay uses identical full names in two files and opposite failing bodies. It requires four unique retained case identities, two executed cases in the rerun, a genuine merged report and two retained sessions. A single-file replay also checks skipped native rows stay visible. These are service-level runner checks; physical input and accessibility acceptance remain separate.

PHPUnit uses the saved source path and exact case name, including any data set.
An unfiltered XML listing establishes which identities still exist. Apply the
same filter to a second listing and to execution, then compare the JUnit
result identities to the requested failures. Do not expand a failed data set
into its entire test method.

Native names remain readable labels. Retained JS identities instead hash the versioned provider/source/name tuple, so identical display names in separate files cannot collapse into one case. Failed-only is a new execution request, so ordinary fixes must not require restoring the old source. The original record must still name the same physical workspace. Every rerun acquires a no-body native listing against current captured bytes, so an earlier partial harness listing cannot authorize broader execution. Reconcile only the original failed identities. Keep the old evidence and its source hashes unchanged; a separate current selection supplies new coordinates and guards. Missing or ambiguous current cases refuse before bodies. The private `FailedSelection` contains current native cases and the old failed ID set; it never carries old coverage as current authority. Native discovery receives the original held root lease, and any source change after capture invalidates rather than renews that selection. Legacy JS records without this qualification remain readable but cannot authorize an exact rerun. Duplicate unqualified native names in Rust or .NET also refuse instead of broadening selection.

<ui:copy id="exact-failed-runner-plan">
//! Exact retained identities and newly captured failed-only selections.
use super::*;
use sha2::{Digest,Sha256};
use std::collections::BTreeSet;
pub(super) fn qualify(provider:&str,tests:&mut[TestResult]) {
 let (schema, prefix) = match provider {
     "jest" | "vitest" => ("js-case-v1", "js-v1"),
     "busted-luacov" => ("busted-case-v1", "busted-v1"),
     "phpunit-cobertura" => ("phpunit-case-v1", "phpunit-v1"),
     "bats-kcov" => ("bats-case-v1", "bats-v1"),
     "minitest-ruby-coverage" => ("minitest-case-v1", "minitest-v1"),
     _ => return,
 };
 for test in tests {
     let name = test.runner_name.get_or_insert_with(|| test.id.clone());
     if let Some(path) = &test.path {
         let tuple = serde_json::to_vec(&(schema, provider, path, name.as_str())).unwrap();
         test.id = format!("{prefix}:{:x}", Sha256::digest(tuple));
     }
 }
}
/// Current native cases are selection inputs, never rewritten historical evidence.
/// Both a user-selected case and the failed-only shortcut provide concrete
/// identities. Keep the retained roster intact to detect ambiguous filters.
#[derive(Debug)]
struct FailedSelection {provider:String,cases:Vec<TestResult>,wanted:std::collections::BTreeSet<String>}
pub(super) fn failed_ids(previous: &Record) -> BTreeSet<String> {
    previous.tests.iter().filter(|case| case.status == "failed").map(|case| case.id.clone()).collect()
}

fn select(previous:&Record,cases:Vec<TestResult>,wanted:&BTreeSet<String>)->Result<FailedSelection>{
 let old_ids=previous.tests.iter().map(|case|&case.id).collect::<std::collections::BTreeSet<_>>();let current_ids=cases.iter().map(|case|case.id.clone()).collect::<std::collections::BTreeSet<_>>();
 ensure!(old_ids.len()==previous.tests.len()&&current_ids.len()==cases.len(),"Repeated native test names lack a unique source/harness identity; exact failed-only rerun is unavailable");
 ensure!(wanted.iter().all(|id|current_ids.contains(id)),"A previously failed case no longer has one exact current runner identity; run the current suite instead");
 if ["jest","vitest"].contains(&previous.identity.collector.as_str()){ensure!(previous.tests.iter().chain(cases.iter()).all(|case|case.id.starts_with("js-v1:")&&case.runner_name.is_some()&&case.path.is_some()),"Legacy or unlocated JavaScript cases lack exact source-bound identity; run the current project first");}
 Ok(FailedSelection{provider:previous.identity.collector.clone(),cases,wanted:wanted.clone()})
}
fn same_workspace(previous:&Record,current:&Record)->Result<()>{ensure!(previous.workspace_identity_kind.as_deref()==Some("physical-root-v1")&&previous.workspace_id==current.workspace_id&&previous.workspace_identity_kind==current.workspace_identity_kind&&previous.project==current.project&&previous.language==current.language,"Original failed-test physical workspace/project is unavailable");Ok(())}
/// Same-source entry used by focused policy tests; changed source requires prepare's fresh query.
#[cfg(test)]
pub(super) fn plan(root:&Path,project:&Path,current:&mut Record,previous:&Record)->Result<commands::Plan>{same_workspace(previous,current)?;ensure!(!previous.source_changed_during_run&&previous.identity.source_hashes==current.identity.source_hashes,"Changed failed-test source requires fresh runner discovery");let selection=select(previous,previous.tests.clone(),&failed_ids(previous))?;build(root,project,current,&selection)}
fn native_provider(language: &str, project: &Path) -> Result<&'static str> {
    Ok(match language {
        "python" => "pytest-cov",
        "rust" => "cargo-llvm-cov",
        "go" => "go-coverprofile",
        language if uses_busted_luacov(language) => "busted-luacov",
        language if uses_phpunit(language) => "phpunit-cobertura",
        language if uses_vstest_coverlet(language) => "coverlet",
        language if uses_bats_kcov(language) => "bats-kcov",
        language if uses_minitest_coverage(language) => "minitest-ruby-coverage",
        "typescript" | "javascript" | "tsx" | "jsx" | "typescriptreact" | "javascriptreact" => commands::js_runner(project)?,
        _ => bail!("No supported native provider for this test selection"),
    })
}

// Microsoft Testing Platform accepts native test GUIDs. Preserve that identity
// through both selection and TRX validation, including duplicate display names.
// Keep only declarations in the selected identity set and saved snapshot so
// verified runner results can link back to the same authored source.
fn selected_declarations(
    cases: &[TestResult], wanted: &BTreeSet<String>, sources: &BTreeMap<String, String>,
) -> BTreeMap<String, (String, u32)> {
    cases.iter().filter_map(|case| {
        let path = case.path.as_ref()?;
        let line = case.line.filter(|line| *line > 0)?;
        (wanted.contains(&case.id) && sources.contains_key(path)).then(|| (case.id.clone(), (path.clone(), line)))
    }).collect()
}

// Reproduce the client's fingerprinted listing before admitting case selection.
pub(super) async fn prepare_discovered(
    root: &Path, project: &Path, current: &mut Record, request: &Request,
) -> Result<commands::Plan> {
    let fingerprint = request.discovery_fingerprint.as_deref().context("Discover saved tests before selecting cases")?;
    let observation = discovery::inspect(root, project, &current.language, current.manifest.as_deref(),
        request.source_locations.unwrap_or(true)).await?;
    let sources: BTreeMap<String, String> = serde_json::from_value(observation["source_hashes"].clone())?;
    ensure!(observation["fingerprint"] == fingerprint && observation["source_state"] == "current"
        && observation["workspace_id"].as_str() == current.workspace_id.as_deref()
        && sources == current.identity.source_hashes, "Saved test discovery changed. Discover the current cases and try again.");
    ensure!(observation["can_run_cases"] == true, "This runner listing does not provide exact case identities");
    if observation["case_selection"] == "mtp-uid" {
        let cases: Vec<TestResult> = serde_json::from_value(observation["tests"].clone())?;
        let wanted = requested_cases(request, &cases, |case| case.status == "discovered")?;
        return prepare_mtp_uids(root, project, current, &wanted, &cases);
    }
    let mut previous = current.clone();
    previous.identity.collector = native_provider(&current.language, project)?.into();
    previous.tests = serde_json::from_value(observation["tests"].clone())?;
    previous.output = observation["output"].as_str().context("Missing runner discovery output")?.into();
    let mut wanted = requested_cases(request, &previous.tests, |case| case.status == "discovered")?;
    if current.language == "go" && current.manifest.is_none() {
        let package = results::go_package(&previous.output)?;
        wanted = wanted.into_iter().map(|name| results::go_case_id(&package, &name, 1)).collect();
        for case in &mut previous.tests {
            case.id = results::go_case_id(&package, &case.id, 1);
        }
    }
    let mut plan = prepare(root, project, current, &previous, &wanted).await?;
    ensure!(sources == current.identity.source_hashes, "Saved source changed during case selection. Discover tests again.");
    plan.selected_declarations = selected_declarations(&previous.tests, &wanted, &sources);
    plan.expected_case_ids = Some(wanted);
    current.notes = "Coverage for selected cases from verified saved discovery.".into();
    Ok(plan)
}

pub(super) async fn prepare(root:&Path,project:&Path,current:&mut Record,previous:&Record,wanted:&BTreeSet<String>)->Result<commands::Plan>{
 ensure!(!wanted.is_empty(), "No selected tests with runner identities");
 let scope=crate::serve::resource_inputs::RootIdentity::bind(root);scope.check(root).map_err(anyhow::Error::msg)?;same_workspace(previous,current)?;
 ensure!(current.workspace_id==crate::serve::resource_inputs::RootIdentity::fingerprint(root).ok(),"Original failed-test workspace changed before selection");
 if previous.identity.collector == "mtp-codecoverage" {
     if wanted.iter().all(|id| id.starts_with("mtp-uid:")) {
         ensure!(!previous.source_changed_during_run && previous.identity.source_hashes == current.identity.source_hashes,
             "Saved source changed since this Microsoft Testing Platform run. Discover current cases and try again.");
         let observation = discovery::inspect(root, project, &current.language, current.manifest.as_deref(), true).await?;
         ensure!(observation["case_selection"] == "mtp-uid" && observation["source_state"] == "current"
             && observation["workspace_id"].as_str() == current.workspace_id.as_deref()
             && serde_json::from_value::<BTreeMap<String, String>>(observation["source_hashes"].clone())? == current.identity.source_hashes,
             "Current Microsoft Testing Platform case identities are unavailable");
         let cases = serde_json::from_value::<Vec<TestResult>>(observation["tests"].clone())?;
         return prepare_mtp_uids(root, project, current, wanted, &cases);
     }
     return prepare_mtp(root, project, current, previous, wanted, &scope).await;
 }
 if uses_minitest_coverage(&current.language) {
     let plan = commands::minitest_replay(root, project, current, previous, wanted)?;
     scope.check(root).map_err(anyhow::Error::msg)?;
     ensure!(snapshot(root)? == current.identity.source_hashes, "Saved source changed during Minitest selection. Refresh and retry.");
     return Ok(plan);
 }
 if current.language == "go" {
     return prepare_go(root, project, current, previous, wanted, &scope).await;
 }
 if uses_bats_kcov(&current.language) {
     return prepare_bats(root, project, current, previous, wanted, &scope).await;
 }
 let provider = native_provider(&current.language, project)?;
 ensure!(provider==previous.identity.collector,"Native test provider changed since the retained selection");
 let result={
  let mut captured=None;
  for _ in 0..3{
   scope.check(root).map_err(anyhow::Error::msg)?;
   let observation=discovery::inspect_scoped(root,project,&current.language,current.manifest.as_deref(),&scope).await?;
   scope.check(root).map_err(anyhow::Error::msg)?;
   ensure!(observation["version"]==1&&observation["workspace_id"].as_str()==current.workspace_id.as_deref()&&observation["project"]==current.project&&observation["manifest"].as_str()==current.manifest.as_deref()&&observation["language"]==current.language,"Fresh runner discovery belongs to another selection scope");
   if observation["source_state"]!="current"{continue;}
   let sources:BTreeMap<String,String>=serde_json::from_value(observation["source_hashes"].clone())?;
   let metadata=config(project)?;if snapshot(root)?!=sources{continue;}
   let cases:Vec<TestResult>=serde_json::from_value(observation["tests"].clone())?;let selection=select(previous,cases,wanted)?;
   if uses_phpunit(&current.language) {
    let names = phpunit_selection(root,project,&sources,&selection)?;
    let filtered = discovery::inspect_filtered_phpunit(root,project,&current.language,&names,&scope).await?;
    scope.check(root).map_err(anyhow::Error::msg)?;
    ensure!(filtered["version"]==1&&filtered["workspace_id"].as_str()==current.workspace_id.as_deref()&&filtered["project"]==current.project&&filtered["manifest"].as_str()==current.manifest.as_deref()&&filtered["language"]==current.language,"Native filtered discovery belongs to another scope");
    if filtered["source_state"]!="current"||serde_json::from_value::<BTreeMap<String,String>>(filtered["source_hashes"].clone())?!=sources{continue;}
    let matches:Vec<TestResult>=serde_json::from_value(filtered["tests"].clone())?;
    let ids=matches.iter().map(|case|case.id.clone()).collect::<std::collections::BTreeSet<_>>();
    ensure!(ids.len()==matches.len()&&ids==selection.wanted,"PHPUnit's native filter did not select exactly the failed cases");
   }
   if uses_vstest_coverlet(&current.language){
    let filtered=discovery::inspect_filtered_vstest(root,project,&current.language,current.manifest.as_deref(),&selection.wanted.iter().cloned().collect::<Vec<_>>(),&scope).await?;scope.check(root).map_err(anyhow::Error::msg)?;
    ensure!(filtered["version"]==1&&filtered["workspace_id"].as_str()==current.workspace_id.as_deref()&&filtered["project"]==current.project&&filtered["manifest"].as_str()==current.manifest.as_deref()&&filtered["language"]==current.language,"Native filtered discovery belongs to another scope");
    if filtered["source_state"]!="current"||serde_json::from_value::<BTreeMap<String,String>>(filtered["source_hashes"].clone())?!=sources{continue;}
    let matches:Vec<TestResult>=serde_json::from_value(filtered["tests"].clone())?;let ids=matches.iter().map(|case|case.id.clone()).collect::<std::collections::BTreeSet<_>>();ensure!(ids.len()==matches.len()&&ids==selection.wanted,"Native .NET filter cannot express these exact failed identities without additional cases; run the current suite instead");
   }

   current.identity.source_hashes=sources;current.metadata=metadata;
   current.notes=format!("Failed-only rerun of {}. Current native cases captured by runner discovery {}. Original evidence is retained independently.",previous.id,observation["fingerprint"].as_str().unwrap_or("unavailable"));
   captured=Some(build(root,project,current,&selection)?);break;
  }
  captured.context("Current runner cases did not stabilize against saved source; refresh and retry")?
 };
 scope.check(root).map_err(anyhow::Error::msg)?;ensure!(snapshot(root)?==current.identity.source_hashes,"Saved source changed after failed-case selection; refresh and retry");Ok(result)
}
// MSTest TRX gives names usable in an exact native filter, whereas MTP's
// listing only gives display names. Require unchanged saved source and a
// unique display name in the full roster before verifying the filtered list.
fn prepare_mtp_uids(
    root: &Path, project: &Path, current: &mut Record, wanted: &BTreeSet<String>, cases: &[TestResult],
) -> Result<commands::Plan> {
    ensure!(!wanted.is_empty() && wanted.len() <= 128, "Select one to 128 Microsoft Testing Platform cases");
    let mut uids = Vec::new();
    for id in wanted {
        let uid = id.strip_prefix("mtp-uid:").context("Missing Microsoft Testing Platform test GUID")?;
        ensure!(results::mtp_case_id(uid).as_ref() == Some(id)
            && cases.iter().filter(|case| &case.id == id).count() == 1,
            "A selected Microsoft Testing Platform case is no longer uniquely discoverable");
        uids.push(uid.to_owned());
    }
    ensure!(crate::serve::resource_inputs::RootIdentity::fingerprint(root).ok() == current.workspace_id
        && snapshot(root)? == current.identity.source_hashes, "Saved source changed after Microsoft Testing Platform selection");
    let mut plan = commands::automated(root, project, current, &[])?;
    ensure!(current.identity.collector == "mtp-codecoverage", "Microsoft Testing Platform runner changed");
    plan.argv.push("--filter-uid".into());
    plan.argv.extend(uids);
    plan.argv.extend(["--ignore-exit-code".into(), "8".into()]);
    plan.selected_declarations = selected_declarations(cases, wanted, &current.identity.source_hashes);
    plan.expected_case_ids = Some(wanted.clone());
    current.argv = plan.argv.clone();
    current.notes = "Coverage for selected Microsoft Testing Platform cases from verified saved discovery.".into();
    Ok(plan)
}

pub(super) fn mtp_filter_name(case: &TestResult) -> Option<&str> {
    let display = case.runner_name.as_deref()?;
    (case.id.rsplit_once('.').is_some_and(|(_, method)| method == display)
        && case.id.split('.').all(|part| {
            let mut bytes = part.bytes();
            bytes.next().is_some_and(|byte| byte.is_ascii_alphabetic() || byte == b'_')
                && bytes.all(|byte| byte.is_ascii_alphanumeric() || byte == b'_')
        })).then_some(display)
}

async fn prepare_mtp(
    root: &Path, project: &Path, current: &mut Record, previous: &Record,
    requested: &BTreeSet<String>,
    scope: &crate::serve::resource_inputs::RootIdentity,
) -> Result<commands::Plan> {
    ensure!(current.identity.source_hashes == previous.identity.source_hashes,
        "Microsoft Testing Platform replay requires unchanged saved source");
    let manifest = current.manifest.as_deref().context("Replay requires a saved .NET manifest")?;
    ensure!(previous.manifest.as_deref() == Some(manifest), "The original test manifest changed");
    let (_, native) = validate_coverage_manifest(root, manifest, &current.identity.source_hashes)?;
    ensure!(uses_mtp_runner(&native.argv), "The original Microsoft Testing Platform runner changed");

    let mut wanted = std::collections::BTreeSet::new();
    let mut displays = std::collections::BTreeSet::new();
    for failure in previous.tests.iter().filter(|test| requested.contains(&test.id)) {
        let display = mtp_filter_name(failure).context("A failed MSTest case has no unique exact filter identity")?;
        ensure!(previous.tests.iter().filter(|case| case.id == failure.id).count() == 1,
            "A failed MSTest case has no unique exact filter identity");
        ensure!(wanted.insert(failure.id.clone()) && displays.insert(display),
            "The failed MSTest cases have ambiguous display names");
    }
    ensure!(!wanted.is_empty() && wanted.len() <= 128, "Replay requires one to 128 plain MSTest failures");
    let names: Vec<String> = wanted.iter().cloned().collect();
    ensure!(commands::vstest_filter(&names).len() <= 32_768, "MSTest filter exceeds its size limit");
    let all = discovery::inspect_scoped(root, project, &current.language, Some(manifest), scope).await?;
    let filtered = discovery::inspect_filtered_vstest(root, project, &current.language, Some(manifest), &names, scope).await?;
    let observed = |listing: &Value| -> Result<Vec<TestResult>> {
        ensure!(listing["source_state"] == "current" && listing["manifest"] == manifest
            && listing["workspace_id"].as_str() == current.workspace_id.as_deref()
            && serde_json::from_value::<BTreeMap<String, String>>(listing["source_hashes"].clone())? == current.identity.source_hashes,
            "Saved source changed during MSTest replay discovery");
        Ok(serde_json::from_value(listing["tests"].clone())?)
    };
    let all = observed(&all)?;
    ensure!(displays.iter().all(|display| all.iter().filter(|case| case.id == *display).count() == 1),
        "A replay candidate has an ambiguous MSTest display name");
    let filtered = observed(&filtered)?;
    let actual = filtered.iter().map(|case| case.id.as_str()).collect::<std::collections::BTreeSet<_>>();
    ensure!(filtered.len() == displays.len() && actual == displays,
        "MSTest did not list exactly the retained failed cases");
    scope.check(root).map_err(anyhow::Error::msg)?;
    ensure!(snapshot(root)? == current.identity.source_hashes, "Saved source changed after MSTest replay selection");

    let mut plan = commands::automated(root, project, current, &[])?;
    ensure!(current.identity.collector == "mtp-codecoverage", "Microsoft Testing Platform runner changed");
    plan.argv.extend(["--filter".into(), commands::vstest_filter(&names), "--ignore-exit-code".into(), "8".into()]);
    plan.expected_case_ids = Some(wanted);
    current.argv = plan.argv.clone();
    current.notes = format!("Failed-only MSTest rerun of {}. Original evidence is retained independently.", previous.id);
    Ok(plan)
}
// Compile and list one package at a time. One global Go filter could
// otherwise run a passing test in another package with the same name.
async fn prepare_go(
    root: &Path, project: &Path, current: &mut Record, previous: &Record,
    requested: &BTreeSet<String>,
    scope: &crate::serve::resource_inputs::RootIdentity,
) -> Result<commands::Plan> {
    ensure!(previous.identity.collector == "go-coverprofile",
        "Failed run did not use the Go coverage collector");
    let sources_changed = previous.identity.source_hashes != current.identity.source_hashes;
    let mut plan = commands::automated(root, project, current, &[])?;
    let native = current.manifest.as_deref()
        .map(|manifest| validate_coverage_manifest(root, manifest, &current.identity.source_hashes)).transpose()?;
    let go_scope = native.as_ref().map(|(inventory, plan)| {
        commands::GoCoverageScope::checked(root, project, inventory, plan, &current.identity.source_hashes)
    }).transpose()?;
    let artifacts = plan.artifacts.as_mut().context("Go reruns require a private collector directory")?;
    let scratch = artifacts.path().to_owned();
    let held = std::fs::File::open(project)?;
    ensure!(same_file::Handle::from_file(held.try_clone()?)? == same_file::Handle::from_path(project)?,
        "Go project directory changed before selection");
    scope.check(root).map_err(anyhow::Error::msg)?;
    let listing = runner::execute_held_with_go_scope(
        &commands::go_test_files(go_scope.as_ref()), project, None, &held, Some(&scratch), go_scope.as_ref(),
    ).await?;
    ensure!(listing.code == Some(0), "Go failed-case package listing failed: {}", listing.text);
    scope.check(root).map_err(anyhow::Error::msg)?;
    let packages = if let Some(go_scope) = &go_scope {
        results::GoPackageFiles::selected(&listing.text, &go_scope.module_dirs)?
    } else {
        let package = results::go_package(&previous.output)?;
        BTreeMap::from([(package.clone(), results::GoPackageFiles::checked(&listing.text, project, &package)?)])
    };
    let mut groups = BTreeMap::<&str, BTreeMap<String, Option<&str>>>::new();
    let mut expected = std::collections::BTreeSet::new();
    for case in previous.tests.iter().filter(|case| requested.contains(&case.id)) {
        let name = case.runner_name.as_ref().context("Go failure lacks a native name")?;
        let (package, _) = case.id.split_once("::").context("Go failure lacks a package identity")?;
        let prefix = format!("{package}::");
        ensure!(case.id == results::go_case_id(package, name, 1) && expected.insert(case.id.clone())
            && previous.tests.iter().filter(|other| other.id.starts_with(&prefix)
                && other.runner_name.as_ref() == Some(name)).count() == 1,
            "The failed Go test name is ambiguous within its package");
        ensure!(name.len() <= 256 && name.chars().all(|ch| ch.is_alphanumeric() || ch == '_')
            && !previous.tests.iter().filter(|other| other.id.starts_with(&prefix))
                .any(|other| other.runner_name.as_deref().is_some_and(|child| {
                    child.strip_prefix(name).is_some_and(|suffix| suffix.starts_with('/'))
                })), "Exact Go failed-only replay requires top-level cases without recorded subtests");
        let path = case.path.as_deref().filter(|path| case.line.is_some_and(|line| line > 0)
            && previous.identity.source_hashes.contains_key(*path));
        ensure!(!sources_changed || path.is_some(),
            "Go replay after a save requires a retained declaration link for every failed case");
        groups.entry(package).or_default().insert(name.clone(), path);
    }
    ensure!(!expected.is_empty() && expected.len() <= 128, "Exact Go reruns require one to 128 failed test names");
    let mut steps = Vec::new();
    for (index, (package, names)) in groups.into_iter().enumerate() {
        let files = packages.get(package).context("A failed Go package is outside the current selection")?;
        let cwd = files.directory();
        let held = std::fs::File::open(cwd)?;
        ensure!(same_file::Handle::from_file(held.try_clone()?)? == same_file::Handle::from_path(cwd)?,
            "Go package directory changed before selection");
        let execute = |argv: Vec<String>| {
            let held = &held;
            let scratch = &scratch;
            let go_scope = go_scope.as_ref();
            async move {
                scope.check(root).map_err(anyhow::Error::msg)?;
                let observed = runner::execute_held_with_go_scope(&argv, cwd, None, held, Some(scratch), go_scope).await?;
                ensure!(observed.code == Some(0), "Go failed-case preparation failed: {}", observed.text);
                scope.check(root).map_err(anyhow::Error::msg)?;
                Ok::<_, anyhow::Error>(observed.text)
            }
        };
        let name_pattern = names.keys().map(|name| regex::escape(name)).collect::<Vec<_>>().join("|");
        let filter = format!("^({name_pattern})$");
        if sources_changed {
            let declarations = files.declarations(root, &current.identity.source_hashes)?;
            for (name, previous_file) in &names {
                let found = declarations.get(name).map(Vec::as_slice);
                ensure!(matches!(found, Some([(path, _)]) if Some(path.as_str()) == *previous_file),
                    "Go test {name} no longer has one declaration in its original file. Run the current package instead.");
            }
        }
        let coverage = artifacts.child(&format!("go-data-{index}"))?;
        let report = scratch.join(format!("go-profile-{index}"));
        let binary = scratch.join(format!("go-tests-{index}{}", std::env::consts::EXE_SUFFIX));
        let executable = binary.to_str().context("Go test binary path must be UTF-8")?;
        execute(["go", "test", "-c", "-overlay=", "-trimpath=false", "-cover", "-covermode=set", "-o", executable, "."]
            .into_iter().map(str::to_owned).collect()).await?;
        artifacts.hold_executable(binary.clone())?;
        if sources_changed {
            let escaped_package = regex::escape(&package);
            let symbols = format!(r"^(?:{escaped_package}|{escaped_package}_test)\.({name_pattern})$");
            let listing = execute(vec!["go".into(), "tool".into(), "objdump".into(), "-s".into(), symbols, executable.into()]).await?;
            let locations = crate::test_debug_sessions::go_test_symbol_locations(&listing).collect::<Vec<_>>();
            for (name, original) in &names {
                let file = root.join(original.context("Missing retained Go declaration")?);
                let mut matching = locations.iter().filter(|(symbol, _)| *symbol == name);
                ensure!(matching.next().is_some_and(|(_, path)| *path == file) && matching.next().is_none(),
                    "Compiled Go test {name} does not uniquely resolve to its original declaration file");
            }
        }
        let coverdir = format!("-test.gocoverdir={}", coverage.display());
        let listing = execute(vec![executable.into(), format!("-test.list={filter}")]).await?;
        artifacts.check()?;
        // Listing runs without coverage counters so the run starts fresh. An
        // instrumented binary can report this warning during listing.
        let listed = listing.lines().map(str::trim)
            .filter(|line| !line.is_empty() && *line != "warning: GOCOVERDIR not set, no coverage data emitted")
            .collect::<Vec<_>>();
        ensure!(listed.len() == names.len() && listed.iter().copied().collect::<std::collections::BTreeSet<_>>() == names.keys().map(String::as_str).collect(),
            "The compiled Go test filter did not list exactly the failed cases");
        let argv = vec!["go".into(), "tool".into(), "test2json".into(), "-p".into(), package.into(),
            executable.into(), "-test.v=test2json".into(), "-test.count=1".into(), format!("-test.run={filter}"),
            coverdir, format!("-test.coverprofile={}", report.display())];
        steps.push(commands::GoReplayStep { argv, cwd: cwd.to_owned(), held, report });
    }
    ensure!(snapshot(root)? == current.identity.source_hashes, "Saved source changed after Go selection; refresh and retry");
    plan.argv = steps[0].argv.clone();
    plan.expected_case_ids = Some(expected);
    current.argv = plan.argv.clone();
    current.notes = format!("Failed-only rerun of {} across {} compiled Go packages", previous.id, steps.len());
    plan.go_replay = steps;
    Ok(plan)
}

// Bats applies one regular expression to every file. Prove that each
// file admits exactly its own selections before using the combined filter.
// A saved edit to the selected file also requires fresh source declarations:
// native count alone cannot supply the current declaration links.
async fn prepare_bats(
    root: &Path, project: &Path, current: &mut Record, previous: &Record,
    requested: &BTreeSet<String>,
    scope: &crate::serve::resource_inputs::RootIdentity,
) -> Result<commands::Plan> {
    ensure!(previous.identity.collector == "bats-kcov", "Failed run did not use Bats/Kcov");
    let mut files = BTreeMap::<String, Vec<String>>::new();
    let mut expected = std::collections::BTreeSet::new();
    for case in previous.tests.iter().filter(|case| requested.contains(&case.id)) {
        let file = case.path.as_ref().context("Bats failure has no individual test source")?;
        let name = case.runner_name.as_ref().context("Bats failure has no native test name")?;
        let mut proof = [case.clone()];
        qualify("bats-kcov", &mut proof);
        ensure!(proof[0].id == case.id && expected.insert(case.id.clone()),
            "Bats failure lacks a unique native case identity");
        files.entry(file.clone()).or_default().push(name.clone());
    }
    ensure!(!files.is_empty() && files.len() <= 128 && expected.len() <= 128,
        "Exact Bats reruns require one to 128 failed test cases");
    let names = files.values().flatten().cloned().collect::<std::collections::BTreeSet<_>>()
        .into_iter().collect::<Vec<_>>();
    let all = names.iter().map(String::as_str).collect::<Vec<_>>();
    let sources = &current.identity.source_hashes;
    let held = std::fs::File::open(project)?;
    ensure!(same_file::Handle::from_file(held.try_clone()?)? == same_file::Handle::from_path(project)?,
        "Bats project changed before selection");
    let artifacts = commands::PrivateArtifacts::new()?;
    for (file, wanted) in &files {
        ensure!(sources.contains_key(file) && is_bats_source(Path::new(file)), "Bats source no longer exists in the saved project");
        ensure!(current.manifest.as_ref().is_none_or(|original| original == file),
            "Bats case is outside its original test file");
        let path = safe_path(root, file)?;
        ensure!(path == root.join(file) && path.starts_with(project) && path.is_file(),
            "Bats case is outside its original project");
        if current.manifest.as_ref() == Some(file)
            && previous.identity.source_hashes.get(file) != sources.get(file)
        {
            let cases = results::discover_bats(root, project, sources, &current.metadata, Some(file))?;
            for name in wanted {
                ensure!(cases.iter().filter(|case| case.runner_name.as_ref() == Some(name)).count() == 1,
                    "Bats test {name} no longer has one saved declaration in {file}. Run the current file instead.");
            }
        }
        let path = path.to_str().context("Bats case path must be UTF-8")?;
        let mut filters = vec![(all.clone(), wanted.len())];
        if all.len() > 1 {
            filters.extend(wanted.iter().map(|name| (vec![name.as_str()], 1)));
        }
        for (filter, count) in filters {
            scope.check(root).map_err(anyhow::Error::msg)?;
            let argv = vec!["bats".into(), "--count".into(), "--filter".into(),
                hick_plugins::testing::bats_name_pattern(&filter), path.into()];
            let observed = runner::execute_held(&argv, project, None, Some(&held), Some(artifacts.path())).await?;
            artifacts.check()?;
            ensure!(observed.code == Some(0) && observed.text.trim().parse::<usize>() == Ok(count),
                "Bats filter does not select exactly the failed cases in {file}. Run the current suite instead.");
        }
    }
    scope.check(root).map_err(anyhow::Error::msg)?;
    ensure!(snapshot(root)? == *sources, "Saved source changed after Bats selection; refresh and retry");
    current.notes = format!("Failed-only rerun of {}. Native Bats counts verified file and name membership.", previous.id);
    let mut plan = commands::bats_files_exact(root, project, current, &names, &files.into_keys().collect::<Vec<_>>())?;
    plan.expected_case_ids = Some(expected);
    Ok(plan)
}

fn phpunit_selection(
    root: &Path, project: &Path, sources: &BTreeMap<String,String>, selection: &FailedSelection,
) -> Result<Vec<String>> {
    selection.cases.iter().filter(|case| selection.wanted.contains(&case.id)).map(|case| {
        let file = case.path.as_deref().context("PHPUnit case has no saved declaration path")?;
        let name = case.runner_name.as_deref().context("PHPUnit case has no native name")?;
        ensure!(case.id.starts_with("phpunit-v1:") && sources.contains_key(file)
            && safe_path(root, file)?.starts_with(project), "PHPUnit case is outside its saved project");
        Ok(name.to_owned())
    }).collect()
}

fn build(root:&Path,project:&Path,record:&mut Record,selection:&FailedSelection)->Result<commands::Plan>{
 if selection.provider == "phpunit-cobertura" {
     let names = phpunit_selection(root, project, &record.identity.source_hashes, selection)?;
     let mut plan = commands::automated(root, project, record, &[])?;
     plan.argv.extend(["--filter".into(), commands::phpunit_filter(&names, false)?]);
     plan.expected_case_ids = Some(selection.wanted.clone());
     record.argv = plan.argv.clone();
     return Ok(plan);
 }
 if selection.provider == "busted-luacov" {
     let mut roster = commands::BustedSelection::new();
     for case in selection.cases.iter().filter(|case| selection.wanted.contains(&case.id)) {
         ensure!(case.id.starts_with("busted-v1:"), "Busted case lacks an exact saved source identity");
         let file = case.path.as_deref().context("Busted case has no saved source path")?;
         let name = case.runner_name.as_deref().context("Busted case has no native name")?;
         let line = case.line.filter(|line| *line > 0).context("Busted case has no saved declaration line")?;
         let path = safe_path(root, file)?;
         ensure!(path.is_file() && path.starts_with(project), "Busted case source is outside its original project");
         ensure!(record.identity.source_hashes.contains_key(file), "Busted case source has no captured preimage");
         let path = path.to_str().context("Busted source path must be UTF-8")?.to_string();
         ensure!(roster.entry(path).or_default().insert(name.into(), line).is_none(), "Duplicate Busted case selection");
     }
     ensure!(!roster.is_empty() && roster.len() <= 128 && selection.wanted.len() <= 1024, "Busted rerun requires up to 1024 cases in at most 128 files");
     return commands::busted_exact(root, project, record, &roster);
 }
 if !["jest","vitest"].contains(&selection.provider.as_str()){return commands::automated(root,project,record,&selection.wanted.iter().cloned().collect::<Vec<_>>());}
 let mut groups:BTreeMap<String,Vec<String>>=BTreeMap::new();
 for test in selection.cases.iter().filter(|case|selection.wanted.contains(&case.id)){
  let file=test.path.as_ref().unwrap();let name=test.runner_name.as_ref().unwrap();let mut proof=vec![test.clone()];qualify(&selection.provider,&mut proof);ensure!(proof[0].id==test.id,"JavaScript native case identity is inconsistent");groups.entry(file.clone()).or_default().push(name.clone());
 }
 ensure!(groups.len()<=128,"Exact rerun exceeds 128 source groups");let mut native=Vec::new();
 for(file,names)in groups{let path=safe_path(root,&file)?;ensure!(path.is_file()&&path.starts_with(project),"Failed test source is outside its original project");ensure!(names.len()<=1024,"Exact rerun exceeds 1024 cases in one source file");let hash=record.identity.source_hashes.get(&file).context("Failed test source has no captured preimage")?;let known_names=selection.cases.iter().filter(|case|case.path.as_deref()==Some(file.as_str())).map(|case|case.runner_name.as_ref().unwrap()).collect::<Vec<_>>();native.push(json!({"file":path,"hash":hash,"names":names,"known_names":known_names}));}
 let mut plan=commands::automated(root,project,record,&[])?;ensure!(record.identity.collector==selection.provider,"Native test provider changed since failed-case selection");let artifacts=plan.artifacts.as_ref().context("Private exact collector artifacts required")?;
 #[cfg(unix)]let(project_dev,project_ino)={use std::os::unix::fs::MetadataExt;let metadata=std::fs::metadata(project)?;(metadata.dev().to_string(),metadata.ino().to_string())};
 #[cfg(not(unix))]let(project_dev,project_ino):(String,String)={bail!("Exact JavaScript physical project binding is unavailable on this host")};
 let spec=json!({"project":project,"project_dev":project_dev,"project_ino":project_ino,"provider":selection.provider,"groups":native,"artifacts":artifacts.path(),"reports":plan.report.parent().unwrap(),"result":plan.result});plan.argv=vec!["node".into(),"--input-type=module".into(),"--eval".into(),hick_plugins::testing::JAVASCRIPT_TEST_DRIVER.into(),spec.to_string()];plan.exact_results=true;record.argv=plan.argv.clone();Ok(plan)
}
#[cfg(test)]mod tests{
 use super::*;
 fn case(path:&str,name:&str,status:&str)->TestResult{serde_json::from_value(json!({"id":name,"status":status,"output":"","path":path,"line":null,"labels":[]})).unwrap()}
 #[test]fn native_names_in_distinct_sources_have_stable_distinct_identities(){let mut tests=vec![case("a.test.js","cohort negative","failed"),case("b.test.js","cohort negative","passed")];qualify("jest",&mut tests);assert_ne!(tests[0].id,tests[1].id);assert_eq!(tests[0].runner_name.as_deref(),Some("cohort negative"));let old=tests.clone();qualify("jest",&mut tests);assert_eq!(tests[0].id,old[0].id);let mut different=old.clone();qualify("vitest",&mut different);assert_ne!(different[0].id,old[0].id);}
 #[test]fn exact_rerun_preserves_source_name_pairs_and_refuses_ambiguous_native_names(){let dir=tempfile::tempdir().unwrap();let root=dir.path().canonicalize().unwrap();std::fs::write(root.join("package.json"),r#"{"devDependencies":{"jest":"29.7.0"}}"#).unwrap();for file in ["a.test.js","b.test.js"]{std::fs::write(root.join(file),"// source").unwrap();}let mut prior=store::new_record(&root,&root,&Request{language:"javascript".into(),action:"run".into(),..Default::default()}).unwrap();prior.identity.collector="jest".into();prior.tests=vec![case("a.test.js","cohort negative","failed"),case("b.test.js","cohort positive","failed")];qualify("jest",&mut prior.tests);let mut next=prior.clone();let plan=plan(&root,&root,&mut next,&prior).unwrap();let spec:Value=serde_json::from_str(plan.argv.last().unwrap()).unwrap();assert!(plan.exact_results);assert_eq!(spec["groups"][0]["names"],json!(["cohort negative"]));assert_eq!(spec["groups"][1]["names"],json!(["cohort positive"]));let mut duplicate=prior.clone();duplicate.tests.push(duplicate.tests[0].clone());assert!(super::plan(&root,&root,&mut next,&duplicate).unwrap_err().to_string().contains("harness"));let mut stale=prior.clone();stale.identity.source_hashes.insert("a.test.js".into(),"changed".into());assert!(super::plan(&root,&root,&mut next,&stale).is_err());for provider in ["cargo-llvm-cov","coverlet"]{let mut unknown=prior.clone();unknown.identity.collector=provider.into();unknown.tests=vec![case("a.test.js","same","failed"),case("b.test.js","same","passed")];assert!(super::plan(&root,&root,&mut next,&unknown).unwrap_err().to_string().contains("harness"));}}
 #[test]fn ambiguous_declared_collectors_refuse_instead_of_choosing_one(){let dir=tempfile::tempdir().unwrap();std::fs::write(dir.path().join("package.json"),r#"{"devDependencies":{"vitest":"3.2.7","jest":"29.7.0"}}"#).unwrap();assert!(commands::js_runner(dir.path()).unwrap_err().to_string().contains("unambiguous"));}

 #[test]fn fresh_current_case_membership_does_not_rewrite_historical_outcomes(){let temp=tempfile::tempdir().unwrap();let root=temp.path().canonicalize().unwrap();std::fs::write(root.join("package.json"),r#"{"devDependencies":{"jest":"29.7.0"}}"#).unwrap();std::fs::write(root.join("a.test.js"),"// original").unwrap();let mut prior=store::new_record(&root,&root,&Request{language:"javascript".into(),action:"run".into(),..Default::default()}).unwrap();prior.identity.collector="jest".into();prior.tests=vec![case("a.test.js","cohort negative","failed"),case("a.test.js","cohort positive","passed")];qualify("jest",&mut prior.tests);let sources=prior.identity.source_hashes.clone();let mut fresh=prior.tests.clone();fresh[0].line=Some(20);fresh[0].status="discovered".into();let captured=select(&prior,fresh.clone(),&failed_ids(&prior)).unwrap();assert_eq!(captured.cases[0].line,Some(20));assert_eq!(prior.tests[0].line,None);assert_eq!(prior.identity.source_hashes,sources);assert_eq!(captured.wanted.len(),1);fresh.remove(0);assert!(select(&prior,fresh,&failed_ids(&prior)).unwrap_err().to_string().contains("no longer"));let mut duplicate=prior.tests.clone();duplicate.push(duplicate[0].clone());assert!(select(&prior,duplicate,&failed_ids(&prior)).unwrap_err().to_string().contains("harness"));}

}
</ui:copy>

<ui:file path="crates/hickory-cli/src/coverage/exact.rs"><ui:paste select="#exact-failed-runner-plan"/></ui:file>
<ui:file path="crates/hick-plugins/src/testing/javascript.mjs"><ui:paste select="#exact-failed-js-native-driver"/></ui:file>
</ui:doc>
