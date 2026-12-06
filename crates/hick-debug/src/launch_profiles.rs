//! Launch discovery is read-only. Providers and manual profiles produce one model.
use hick_lang::EntryKind;
#[path = "launch_inventory.rs"]
pub mod inventory;
pub use inventory::{LaunchInputs, PhysicalSources, SourceInventory};
use serde::{Deserialize, Serialize};
use std::collections::{BTreeMap, BTreeSet};

pub const CONFIG: &str = ".hick-launch.json";
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(untagged)]
pub enum AttachTarget {
    Endpoint(AttachEndpoint),
    Process(AttachProcess),
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct AttachEndpoint {
    pub port: u16,
    #[serde(default = "attach_arguments")]
    pub arguments: serde_json::Value,
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct AttachProcess {
    pub pid: std::num::NonZeroU32,
    pub language: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub start_time: Option<String>,
}

pub const TRANSIENT_ATTACH_ID: &str = "transient-process-attach";

pub fn transient_process_profile(target: AttachProcess) -> Profile {
    let mut selected = profile(
        TRANSIENT_ATTACH_ID.into(), format!("Attach to PID {}", target.pid),
        None, Vec::new(), ".".into(), "Local process chooser",
    );
    selected.can_debug = true;
    selected.definition.attach = Some(AttachTarget::Process(target));
    selected
}

fn attach_arguments() -> serde_json::Value { serde_json::json!({}) }

#[derive(Clone, Debug, Default, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct DebugOptions {
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub just_my_code: Option<bool>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub stop_at_entry: Option<bool>,
}

impl DebugOptions {
    pub(crate) fn launch_arguments(&self, adapter: &hick_dap::Discovered) -> anyhow::Result<serde_json::Value> {
        let mut args = serde_json::json!({});
        for (value, key, label) in [
            (self.just_my_code, adapter.launch_keys.just_my_code, "Just My Code"),
            (self.stop_at_entry, adapter.launch_keys.stop_at_entry, "Stop at Entry"),
        ] {
            if let Some(enabled) = value {
                let key = key.ok_or_else(|| anyhow::anyhow!(
                    "The {} adapter does not expose a {label} launch option", adapter.adapter,
                ))?;
                args[key] = serde_json::json!(enabled);
            }
        }
        Ok(args)
    }
}
#[derive(Clone, Debug, Serialize, Deserialize, PartialEq, Eq)]
#[serde(deny_unknown_fields)]
pub struct Definition {
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub attach: Option<AttachTarget>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub debug: Option<DebugOptions>,
    pub id: String,
    pub name: String,
    #[serde(default)]
    pub program: Option<String>,
    #[serde(default)]
    pub command: Vec<String>,
    #[serde(default)]
    pub artifact: Option<String>,
    #[serde(default)]
    pub args: Vec<String>,
    #[serde(default)]
    pub env: BTreeMap<String, String>,
    #[serde(default = "root")]
    pub cwd: String,
    #[serde(default)]
    pub build: Vec<String>,
    #[serde(default)]
    pub default: bool,
}
fn root() -> String {
    ".".into()
}
#[derive(Clone, Debug, Serialize)]
pub struct Profile {
    #[serde(flatten)]
    pub definition: Definition,
    pub origin: String,
    pub can_debug: bool,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub declaration: Option<ProfileDeclaration>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub browser_on_listen: Option<String>,
    #[serde(skip)]
    pub(crate) project_debug: Option<ProjectDebug>,
}

/// A declaration in a saved JSON manifest, independent of its launch backend.
#[derive(Clone, Debug, Serialize)]
pub struct ProfileDeclaration {
    pub path: String,
    pub section: &'static str,
    pub key: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub identity_field: Option<&'static str>,
    pub label: String,
}

#[derive(Clone, Debug)]
pub(crate) struct ProjectDebug {
    pub language: &'static str,
    pub input: DebugBuildInput,
    cwd: Option<String>,
    pub framework: Option<String>,
    pub configuration: Option<String>,
    platform: Option<String>,
    executable_settings_dir: Option<String>,
    launch_name: String,
    command_line: String,
    application_url: Option<String>,
    env: BTreeMap<String, String>,
}

#[derive(Clone, Debug)]
pub(crate) enum DebugBuildInput {
    Manifest(String),
    DotnetFile(String),
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Config {
    version: u32,
    profiles: Vec<Definition>,
}
/// Each provider receives the same immutable project, without starting tools.
pub trait Provider {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String>;
}
pub struct Applications;
pub struct PackageScripts;
pub struct PythonTests;
fn profile(
    id: String,
    name: String,
    program: Option<String>,
    command: Vec<String>,
    cwd: String,
    origin: &str,
) -> Profile {
    let can_debug = program
        .as_ref()
        .is_some_and(|p| hick_dap::language_of(std::path::Path::new(p)).is_some());
    Profile {
        definition: Definition {
            attach: None,
            debug: None,
            id,
            name,
            program,
            command,
            artifact: None,
            cwd,
            args: vec![],
            env: BTreeMap::new(),
            build: vec![],
            default: false,
        },
        origin: origin.into(),
        can_debug,
        declaration: None,
        browser_on_listen: None,
        project_debug: None,
    }
}
/// Existing test gutters and command providers share the same launch model.
pub fn command_profile(
    id: String,
    name: String,
    command: Vec<String>,
    cwd: String,
    origin: &str,
) -> Profile {
    profile(id, name, None, command, cwd, origin)
}
pub(crate) fn fence_profiles(program: &str) -> Vec<Profile> {
    let binary = &format!("./fence-program{}", std::env::consts::EXE_SUFFIX);
    let (command, compiler): (Vec<&str>, Option<&str>) = match program {
        "fence.py" => (vec!["python3", program], None),
        "fence.js" | "fence.ts" => (vec!["node", program], None),
        "fence.rb" => (vec!["ruby", program], None),
        "fence.go" => (vec!["go", "run", program], None),
        "fence.cs" => (vec!["dotnet", "run", "--file", program], None),
        "fence.rs" => (vec![binary], Some("rustc")),
        "fence.c" => (vec![binary], Some("cc")),
        "fence.cpp" => (vec![binary], Some("c++")),
        _ => return Vec::new(),
    };
    let mut run = command_profile("fence-run".into(), "fence".into(),
        command.into_iter().map(str::to_owned).collect(), ".".into(), "fence");
    if let Some(compiler) = compiler {
        run.definition.build = [compiler, program, "-o", binary].into_iter().map(str::to_owned).collect();
    }
    let debug = profile("fence-debug".into(), program.into(), Some(program.into()), vec![], ".".into(), "fence");
    if debug.can_debug { vec![run, debug] } else { vec![run] }
}

fn text<'a>(tree: &'a dyn SourceInventory, path: &str) -> Option<&'a str> {
    let entry = tree.get(path)?;
    (entry.kind == EntryKind::File)
        .then(|| std::str::from_utf8(&entry.bytes).ok())
        .flatten()
}
/// Conservative syntax-shaped discovery, not a claim about call-graph reachability.
impl Provider for Applications {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        let mut found = vec![];
        for path in tree.entries().keys() {
            let Some(source) = text(tree, path) else {
                continue;
            };
            let is_test = path
                .rsplit('/')
                .next()
                .is_some_and(|p| p.starts_with("test_") || p.ends_with("_test.py"));
            let is_script = hick_plugins::routing::script_runner(std::path::Path::new(path)).is_some();
            let runnable = if is_script {
                true
            } else if path.ends_with(".py") && !is_test {
                source.lines().any(|line| {
                    if line.starts_with(char::is_whitespace) {
                        return false;
                    }
                    let line = line.trim();
                    line.starts_with("if __name__")
                        || line.starts_with("print(")
                        || line.starts_with("asyncio.run(")
                })
            } else if path.ends_with(".js") || path.ends_with(".mjs") || path.ends_with(".cjs") {
                source.contains("console.")
                    || source.contains(".listen(")
                    || path.ends_with("/index.js")
                    || path == "index.js"
            } else if path.ends_with(".rs") {
                (path.ends_with("main.rs") || path.contains("/src/bin/"))
                    && source.contains("fn main(")
            } else if path.ends_with(".go") {
                source.contains("func main(")
            } else if path.ends_with(".java") {
                static MAIN: std::sync::LazyLock<regex::Regex> = std::sync::LazyLock::new(|| {
                    regex::Regex::new(r"\bstatic\s+void\s+main\s*\(").expect("valid Java main pattern")
                });
                MAIN.is_match(source)
            } else if path.ends_with(".cs") {
                path.ends_with("Program.cs")
                    || source.contains("static void Main(")
                    || source.contains("static async Task Main(")
            } else if path.ends_with(".fs") {
                path.ends_with("/Program.fs") || path == "Program.fs" || source.contains("[<EntryPoint>]")
            } else if path.ends_with(".vb") {
                path.ends_with("/Program.vb") || path == "Program.vb" || source.to_ascii_lowercase().contains("sub main(")
            } else {
                false
            };
            if runnable {
                let manifest = if path.ends_with(".rs") {
                    Some("Cargo.toml")
                } else if path.ends_with(".cs") {
                    Some(".csproj")
                } else if path.ends_with(".fs") {
                    Some(".fsproj")
                } else if path.ends_with(".vb") {
                    Some(".vbproj")
                } else {
                    None
                };
                let cwd = if is_script {
                    path.rsplit_once('/').map_or(".", |(folder, _)| folder)
                } else {
                    manifest
                        .and_then(|name| {
                            tree.entries()
                                .keys()
                                .filter(|p| p.ends_with(name))
                                .filter_map(|p| {
                                    let dir = p.rsplit_once('/').map_or("", |(d, _)| d);
                                    (dir.is_empty() || path.starts_with(&format!("{dir}/")))
                                        .then_some(dir)
                                })
                                .max_by_key(|p| p.len())
                        })
                        .filter(|p| !p.is_empty())
                        .unwrap_or(".")
                };
                found.push(profile(
                    format!("app:{path}"),
                    path.clone(),
                    Some(path.clone()),
                    vec![],
                    cwd.into(),
                    "application",
                ));
            }
        }
        Ok(found)
    }
}
struct DotnetProfiles;

/// Preserve strings while removing the two JSON extensions accepted by
/// SDK launch settings: comments and a comma before a closing delimiter.
fn launch_settings_json(source: &str) -> Option<serde_json::Value> {
    let mut clean = Vec::with_capacity(source.len());
    let mut input = source.trim_start_matches('\u{feff}').bytes().peekable();
    let mut quoted = false;
    let mut comma = None;
    while let Some(byte) = input.next() {
        if quoted {
            clean.push(byte);
            match byte {
                b'"' => quoted = false,
                b'\\' => clean.push(input.next()?),
                _ => {}
            }
            continue;
        }
        if byte == b'/' && input.peek() == Some(&b'/') {
            for part in input.by_ref() {
                if part == b'\n' { clean.push(part); break; }
            }
            continue;
        }
        if byte == b'/' && input.peek() == Some(&b'*') {
            input.next();
            clean.push(b' ');
            loop {
                if input.next()? == b'*' && input.peek() == Some(&b'/') {
                    input.next();
                    break;
                }
            }
            continue;
        }
        if !byte.is_ascii_whitespace() {
            if matches!(byte, b']' | b'}') && let Some(at) = comma {
                clean[at] = b' ';
            }
            comma = (byte == b',').then_some(clean.len());
        }
        quoted = byte == b'"';
        clean.push(byte);
    }
    serde_json::from_slice(&clean).ok()
}

/// Decode the double quotes and backslashes used by .NET process arguments.
/// The profile supplies an argument string, not a shell program.
fn dotnet_arguments(input: &str) -> Option<Vec<String>> {
    if input.contains('\0') { return None; }
    let mut input = input.chars().peekable();
    let mut args = Vec::new();
    while input.peek().is_some() {
        while input.next_if(|c| matches!(c, ' ' | '\t')).is_some() {}
        if input.peek().is_none() { break; }
        let mut arg = String::new();
        let mut quoted = false;
        while let Some(&next) = input.peek() {
            if !quoted && matches!(next, ' ' | '\t') { break; }
            let mut slashes = 0;
            while input.next_if_eq(&'\\').is_some() { slashes += 1; }
            if input.next_if_eq(&'"').is_some() {
                arg.extend(std::iter::repeat_n('\\', slashes / 2));
                if slashes % 2 != 0 || quoted && input.next_if_eq(&'"').is_some() {
                    arg.push('"');
                } else {
                    quoted = !quoted;
                }
            } else {
                arg.extend(std::iter::repeat_n('\\', slashes));
                if let Some(c) = input.next_if(|c| quoted || !matches!(c, ' ' | '\t')) {
                    arg.push(c);
                }
            }
        }
        args.push(arg);
    }
    Some(args)
}

fn dotnet_project_debug(language: &'static str, input: DebugBuildInput, launch: &str, settings: &serde_json::Value) -> Option<ProjectDebug> {
    let valid_template = |value: &str| !value.contains('\0') && dotnet_property_names(value).is_some();
    let cwd = match settings.get("workingDirectory") {
        None | Some(serde_json::Value::Null) => None,
        Some(value) => {
            let path = value.as_str()?;
            if !valid_template(path) { return None; }
            (!path.is_empty()).then(|| match path.strip_prefix("$(ProjectDir)") {
                Some(suffix) => format!("$(ProjectDir){}", suffix.trim_start_matches(['/', '\\'])),
                None => path.to_owned(),
            })
        }
    };
    let command_line = match settings.get("commandLineArgs") {
        None => String::new(),
        Some(value) => value.as_str().filter(|value| valid_template(value))?.into(),
    };
    let application_url = match settings.get("applicationUrl") {
        None => None,
        Some(url) => Some(url.as_str().filter(|value| valid_template(value))?.into()),
    };
    let mut env = BTreeMap::new();
    if let Some(variables) = settings.get("environmentVariables") {
        for (key, value) in variables.as_object()? {
            if key.is_empty() || key.contains(['=', '\0']) { return None; }
            env.insert(key.clone(), value.as_str().filter(|value| valid_template(value))?.into());
        }
    }
    Some(ProjectDebug {
        language, input, cwd, framework: None, configuration: None, platform: None, executable_settings_dir: None, launch_name: launch.into(),
        command_line, application_url, env,
    })
}

/// Expand percent references once, using the debug host environment. A missing
/// variable remains readable as an unchanged reference.
fn expand_dotnet_environment(mut template: &str, read: &impl Fn(&str) -> Option<String>) -> String {
    let mut result = String::new();
    while let Some((prefix, reference)) = template.split_once('%') {
        result.push_str(prefix);
        if let Some((key, suffix)) = reference.split_once('%')
            && !key.is_empty()
            && let Some(value) = read(key)
        {
            result.push_str(&value);
            template = suffix;
        } else {
            result.push('%');
            template = reference;
        }
    }
    result.push_str(template);
    result
}

/// Accept simple property names. Property functions and item expressions
/// have different execution semantics and are not passed to the CLI as switches.
fn dotnet_property_names(mut template: &str) -> Option<Vec<&str>> {
    let mut names = Vec::new();
    while let Some((_, reference)) = template.split_once("$(") {
        let (name, tail) = reference.split_once(')')?;
        if !name.starts_with(|c: char| c.is_ascii_alphabetic() || c == '_')
            || !name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_')
        {
            return None;
        }
        names.push(name);
        template = tail;
    }
    Some(names)
}

fn expand_dotnet_properties(mut template: &str, properties: &BTreeMap<String, String>) -> String {
    let mut result = String::new();
    while let Some((prefix, reference)) = template.split_once("$(") {
        let Some((name, tail)) = reference.split_once(')') else { break; };
        result.push_str(prefix);
        if let Some(value) = properties.get(&name.to_ascii_lowercase()) {
            result.push_str(value);
        }
        template = tail;
    }
    result.push_str(template);
    result
}

impl ProjectDebug {
    pub fn build_options(&self) -> hick_plugins::build::DotnetBuildOptions<'_> {
        hick_plugins::build::DotnetBuildOptions {
            framework: self.framework.as_deref(),
            configuration: self.configuration.as_deref(),
            platform: self.platform.as_deref(),
        }
    }

    pub async fn evaluate_properties(
        &self,
        root: &std::path::Path,
        project_folder: &std::path::Path,
        cache_root: Option<&std::path::Path>,
    ) -> anyhow::Result<BTreeMap<String, String>> {
        let templates = self.cwd.iter().chain([&self.command_line]).chain(self.application_url.iter()).chain(self.env.values());
        let mut names = BTreeMap::new();
        for template in templates {
            for name in dotnet_property_names(template).expect("profile templates were validated") {
                if !name.eq_ignore_ascii_case("ProjectDir") {
                    names.entry(name.to_ascii_lowercase()).or_insert(name);
                }
            }
        }
        let mut properties = BTreeMap::from([("projectdir".into(), format!("{}{sep}", project_folder.display(),
            sep = std::path::MAIN_SEPARATOR))]);
        if !names.is_empty() {
            let (path, standalone) = match &self.input {
                DebugBuildInput::Manifest(path) => (path, false),
                DebugBuildInput::DotnetFile(path) => (path, true),
            };
            properties.extend(hick_plugins::build::query_dotnet_launch_properties_with_options(
                &root.join(path), root, cache_root, standalone, self.build_options(),
                &names.into_values().collect::<Vec<_>>(),
            ).await?);
        }
        Ok(properties)
    }

    pub fn expanded_working_directory(&self, root: &std::path::Path, project_folder: &std::path::Path, properties: &BTreeMap<String, String>) -> Option<std::path::PathBuf> {
        let value = self.cwd.as_deref()?;
        let expanded = expand_dotnet_properties(value, properties);
        let path = expand_dotnet_environment(&expanded, &|key| std::env::var(key).ok());
        let base = self.executable_settings_dir.as_deref()
            .map_or_else(|| project_folder.to_path_buf(), |directory| root.join(directory));
        Some(base.join(path))
    }

    pub fn managed_executable(&self) -> bool {
        self.executable_settings_dir.is_some()
    }

    pub fn process_options(&self, properties: &BTreeMap<String, String>) -> Result<(Vec<String>, BTreeMap<String, String>), String> {
        self.process_options_with(properties, &|key| std::env::var(key).ok())
    }

    fn process_options_with(&self, properties: &BTreeMap<String, String>, read: &impl Fn(&str) -> Option<String>) -> Result<(Vec<String>, BTreeMap<String, String>), String> {
        let expand = |value: &str| expand_dotnet_environment(&expand_dotnet_properties(value, properties), read);
        let mut env = BTreeMap::new();
        if !self.launch_name.is_empty() {
            env.insert("DOTNET_LAUNCH_PROFILE".into(), self.launch_name.clone());
        }
        if let Some(url) = &self.application_url {
            let url = expand_dotnet_properties(url, properties);
            if !url.is_empty() {
                env.insert("ASPNETCORE_URLS".into(), url);
            }
        }
        env.extend(self.env.iter().map(|(key, value)| (key.clone(), expand(value))));
        // The SDK expands the raw argument string before splitting it into argv.
        let args = dotnet_arguments(&expand(&self.command_line))
            .ok_or("The expanded launch arguments contain an invalid character.")?;
        Ok((args, env))
    }
}

fn add_dotnet_configuration_choices(found: &mut Vec<Profile>, profile: Profile, configurations: &[String]) {
    for configuration in configurations {
        let mut variant = profile.clone();
        variant.definition.id = format!("dotnet-config:{}:{configuration}", variant.definition.id);
        variant.definition.name = format!("{} · {configuration}", variant.definition.name);
        variant.definition.command.extend(["--configuration".into(), configuration.clone()]);
        if let Some(debug) = &mut variant.project_debug {
            debug.configuration = Some(configuration.clone());
        }
        if let Some(declaration) = &mut variant.declaration {
            declaration.label = format!("{} · {configuration}", declaration.label);
        }
        found.push(variant);
    }
    found.push(profile);
}

fn add_dotnet_platform_choices(found: &mut Vec<Profile>, profile: Profile, configurations: &[String], platforms: &[String]) {
    for platform in platforms {
        let mut variant = profile.clone();
        variant.definition.id = format!("dotnet-platform:{}:{platform}", variant.definition.id);
        variant.definition.name = format!("{} · {platform}", variant.definition.name);
        variant.definition.command.push(format!("--property:Platform={platform}"));
        if let Some(debug) = &mut variant.project_debug {
            debug.platform = Some(platform.clone());
        }
        if let Some(declaration) = &mut variant.declaration {
            declaration.label = format!("{} · {platform}", declaration.label);
        }
        add_dotnet_configuration_choices(found, variant, configurations);
    }
    add_dotnet_configuration_choices(found, profile, configurations);
}

fn add_dotnet_project_choices(
    found: &mut Vec<Profile>,
    profile: Profile,
    id: &str,
    frameworks: &[String],
    configurations: &[String],
    platforms: &[String],
) {
    if frameworks.is_empty() {
        add_dotnet_platform_choices(found, profile, configurations, platforms);
        return;
    }
    for framework in frameworks {
        let mut variant = profile.clone();
        variant.definition.id = format!("{id}:{framework}");
        variant.definition.name = format!("{} · {framework}", variant.definition.name);
        variant.definition.command.extend(["--framework".into(), framework.clone()]);
        if let Some(debug) = &mut variant.project_debug {
            debug.framework = Some(framework.clone());
        }
        if let Some(declaration) = &mut variant.declaration {
            declaration.label = format!("{} · {framework}", declaration.label);
        }
        add_dotnet_platform_choices(found, variant, configurations, platforms);
    }
}

impl Provider for DotnetProfiles {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        let mut found = Vec::new();
        for path in tree.entries().keys() {
            let (folder, name) = path.rsplit_once('/').unwrap_or(("", path));
            let Some(project_source) = text(tree, path) else { continue; };
            let relative = |file: &str| if folder.is_empty() { file.into() } else { format!("{folder}/{file}") };
            let project_language = match name.rsplit_once('.').map(|(_, suffix)| suffix) {
                Some("csproj") => Some("csharp"),
                Some("fsproj") => Some("fsharp"),
                Some("vbproj") => Some("vb"),
                _ => None,
            };
            let frameworks = project_language.map_or_else(Vec::new, |_| {
                hick_plugins::declared_dotnet_launch_frameworks(project_source)
            });
            let configurations = project_language.map_or_else(Vec::new, |_| {
                hick_plugins::declared_dotnet_launch_configurations(project_source)
            });
            let platforms = project_language.map_or_else(Vec::new, |_| {
                hick_plugins::declared_dotnet_launch_platforms(project_source)
            });
            if let Some(language) = project_language
                && hick_plugins::declares_dotnet_executable(project_source)
            {
                let id = format!("dotnet-default:{path}");
                let mut profile = command_profile(
                    id.clone(), format!("{path} · SDK defaults"),
                    vec!["dotnet".into(), "run".into(), "--project".into(), format!("./{name}"),
                        "--no-launch-profile".into()],
                    if folder.is_empty() { ".".into() } else { folder.into() },
                    path,
                );
                profile.project_debug = dotnet_project_debug(language, DebugBuildInput::Manifest(path.clone()), "", &serde_json::Value::Null);
                profile.can_debug = profile.project_debug.is_some();
                add_dotnet_project_choices(&mut found, profile, &id, &frameworks, &configurations, &platforms);
            }
            let (flag, settings) = match name.rsplit_once('.') {
                Some((stem, "cs")) => {
                    let flat = relative(&format!("{stem}.run.json"));
                    if tree.get(&flat).is_none() { continue; }
                    let traditional = relative("Properties/launchSettings.json");
                    ("--file", if tree.get(&traditional).is_some() { traditional } else { flat })
                }
                Some((_, suffix @ ("csproj" | "fsproj" | "vbproj"))) => {
                    let visual_basic = suffix == "vbproj";
                    let competing = tree.entries().keys().filter(|candidate| {
                        let (parent, file) = candidate.rsplit_once('/').unwrap_or(("", candidate));
                        parent == folder && file.rsplit_once('.').is_some_and(|(_, suffix)| {
                            if visual_basic { suffix == "vbproj" } else { matches!(suffix, "csproj" | "fsproj") }
                        })
                    }).take(2).count();
                    if competing != 1 { continue; }
                    let settings = if visual_basic { "My Project" } else { "Properties" };
                    ("--project", relative(&format!("{settings}/launchSettings.json")))
                }
                _ => continue,
            };
            let Some(source) = text(tree, &settings).filter(|source| source.len() <= 262_144) else { continue };
            let Some(value) = launch_settings_json(source) else { continue };
            let Some(profiles) = value["profiles"].as_object() else { continue };
            let mut names = BTreeSet::new();
            let mut duplicate = BTreeSet::new();
            for name in profiles.keys().map(|name| name.to_lowercase()) {
                if !names.insert(name.clone()) { duplicate.insert(name); }
            }
            for (launch, definition) in profiles {
                let command = definition["commandName"].as_str();
                let executable = definition["executablePath"].as_str().filter(|value| {
                    !value.trim().is_empty() && !value.contains('\0')
                });
                if !matches!(command, Some("Project" | "Executable"))
                    || command == Some("Executable") && executable.is_none()
                    || launch.is_empty() || launch.starts_with('-') || launch.chars().any(char::is_control)
                    || duplicate.contains(&launch.to_lowercase())
                {
                    continue;
                }
                let mut profile = command_profile(
                    format!("dotnet:{path}:{launch}"),
                    format!("{path} · {launch}"),
                    vec!["dotnet".into(), "run".into(), flag.into(), format!("./{name}"),
                        "--launch-profile".into(), launch.clone()],
                    if folder.is_empty() { ".".into() } else { folder.into() },
                    &settings,
                );
                let target = match name.rsplit_once('.').map(|(_, extension)| extension) {
                    Some("csproj") => Some(("csharp", DebugBuildInput::Manifest(path.clone()))),
                    Some("fsproj") => Some(("fsharp", DebugBuildInput::Manifest(path.clone()))),
                    Some("vbproj") => Some(("vb", DebugBuildInput::Manifest(path.clone()))),
                    Some("cs") if flag == "--file" => Some(("csharp", DebugBuildInput::DotnetFile(path.clone()))),
                    _ => None,
                };
                profile.project_debug = target.and_then(|(language, input)| {
                    let mut debug = dotnet_project_debug(language, input, launch, definition)?;
                    if command == Some("Executable") {
                        // An explicit dotnet invocation can name a managed assembly.
                        // Native executables keep the SDK's Run action.
                        if !matches!(executable, Some("dotnet" | "dotnet.exe")) {
                            return None;
                        }
                        let args = dotnet_arguments(&debug.command_line)?;
                        let first = args.first()?;
                        if !first.to_ascii_lowercase().ends_with(".dll") && first != "$(TargetPath)" {
                            return None;
                        }
                        debug.executable_settings_dir = Some(settings.rsplit_once('/').map_or(".", |(dir, _)| dir).into());
                        debug.application_url = None;
                    }
                    Some(debug)
                });
                profile.can_debug = profile.project_debug.is_some();
                profile.declaration = Some(ProfileDeclaration {
                    path: settings.clone(), section: "profiles", key: launch.clone(),
                    identity_field: None, label: launch.clone(),
                });
                if command == Some("Project") && definition["launchBrowser"].as_bool() == Some(true) {
                    if let Some(route) = definition["launchUrl"].as_str().or_else(|| definition["launchUrl"].is_null().then_some(""))
                        .filter(|route| route.len() <= 2048 && !route.chars().any(char::is_control) && !route.contains("$("))
                    {
                        profile.browser_on_listen = Some(route.into());
                    }
                }
                add_dotnet_project_choices(&mut found, profile, &format!("dotnet-framework:{path}:{launch}"), &frameworks, &configurations, &platforms);
            }
        }
        Ok(found)
    }
}

impl Provider for PackageScripts {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        use hick_project_env::providers::node;
        let mut found = vec![];
        for path in tree
            .entries()
            .keys()
            .filter(|p| p.as_str() == "package.json" || p.ends_with("/package.json"))
        {
            let Some(source) = text(tree, path) else {
                continue;
            };
            let manifest: serde_json::Value =
                serde_json::from_str(source).map_err(|e| format!("Cannot read {path}: {e}"))?;
            let cwd = path.rsplit_once('/').map_or(".", |(p, _)| p);
            let Ok(manager) = node::resolve(&manifest, |lock| {
                let lock = if cwd == "." { lock.to_owned() } else { format!("{cwd}/{lock}") };
                tree.get(&lock).is_some_and(|entry| entry.kind == hick_lang::EntryKind::File)
            }) else {
                continue;
            };
            let manager = manager.unwrap_or("npm");
            if !node::managers().iter().any(|entry| entry.name == manager) {
                continue;
            }
            if let Some(scripts) = manifest["scripts"].as_object() {
                for name in scripts.keys().filter(|name| !name.is_empty() && !name.starts_with('-')) {
                    let mut script = profile(
                        format!("{manager}:{path}:{name}"),
                        format!("{cwd} · {manager} run {name}"),
                        None,
                        vec![manager.into(), "run".into(), name.clone()],
                        cwd.into(),
                        "package script",
                    );
                    script.declaration = Some(ProfileDeclaration {
                        path: path.clone(), section: "scripts", key: name.clone(),
                        identity_field: None, label: name.clone(),
                    });
                    found.push(script);
                }
            }
        }
        Ok(found)
    }
}

#[cfg(test)]
mod package_provider_tests {
    use super::*;

    #[test]
    fn dotnet_profiles_use_named_sdk_project_launches_from_captured_inputs() {
        let mut tree = PhysicalSources::default();
        tree.insert("app/Space Name.csproj", hick_lang::ProjectEntry::file(b"<Project />".to_vec())).unwrap();
        tree.insert("app/Properties/launchSettings.json", hick_lang::ProjectEntry::file(br#"{
          // Keep the URL string intact.
          "profiles": {
            "Local web": {"commandName": "Project", "applicationUrl":"http://localhost:5555","launchBrowser":true,"launchUrl":"docs",},
            "Docker": {"commandName":"Docker"},
            "Duplicate": {"commandName":"Project"},
            "duplicate": {"commandName":"Project"},
          },
        }"#.to_vec())).unwrap();
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 1);
        assert!(profiles[0].can_debug);
        assert_eq!(profiles[0].browser_on_listen.as_deref(), Some("docs"));
        let debug = profiles[0].project_debug.as_ref().unwrap();
        assert!(matches!(&debug.input, DebugBuildInput::Manifest(path) if path == "app/Space Name.csproj"));
        assert_eq!(debug.process_options(&BTreeMap::new()).unwrap().1["ASPNETCORE_URLS"], "http://localhost:5555");
        assert_eq!(profiles[0].definition.cwd, "app");
        assert_eq!(profiles[0].definition.command, ["dotnet", "run", "--project", "./Space Name.csproj", "--launch-profile", "Local web"]);
        tree.insert("app/Other.csproj", hick_lang::ProjectEntry::file(b"<Project />".to_vec())).unwrap();
        assert!(DotnetProfiles.discover(&tree).unwrap().is_empty());
    }

    #[test]
    fn dotnet_managed_languages_use_their_own_manifest_and_adapter_route() {
        let mut tree = PhysicalSources::default();
        for (path, contents) in [
            ("fs/App.fsproj", "<Project />"),
            ("fs/Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
            ("vb/App.vbproj", "<Project />"),
            ("vb/My Project/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(contents.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        for (profile, (language, manifest, source)) in profiles.iter().zip([
            ("fsharp", "fs/App.fsproj", "Program.fs"), ("vb", "vb/App.vbproj", "Program.vb"),
        ]) {
            let target = profile.project_debug.as_ref().unwrap();
            assert_eq!(target.language, language);
            assert!(matches!(&target.input, DebugBuildInput::Manifest(path) if path == manifest));
            assert_eq!(hick_dap::language_of(std::path::Path::new(source)), Some(language));
        }
        assert_eq!(profiles.len(), 2);
    }

    #[test]
    fn dotnet_executable_profiles_only_offer_managed_debug_for_an_assembly() {
        let mut tree = PhysicalSources::default();
        for (path, text) in [
            ("App.csproj", "<Project />"),
            ("Properties/launchSettings.json", r#"{"profiles":{
                "Managed":{"commandName":"Executable","executablePath":"dotnet","commandLineArgs":"bin/Debug/app.dll"},
                "Native":{"commandName":"Executable","executablePath":"printf"},
                "No path":{"commandName":"Executable"}
            }}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(text.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 2);
        assert!(profiles[0].project_debug.as_ref().unwrap().managed_executable());
        assert!(!profiles[1].can_debug);
        assert_eq!(profiles[1].definition.command.last().unwrap(), "Native");
    }

    #[test]
    fn dotnet_profiles_bind_run_and_debug_to_the_same_framework() {
        let mut tree = PhysicalSources::default();
        for (path, text) in [
            ("App.csproj", "<Project><PropertyGroup><TargetFrameworks>net8.0;net10.0</TargetFrameworks></PropertyGroup></Project>"),
            ("Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(text.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 2);
        for (profile, framework) in profiles.iter().zip(["net8.0", "net10.0"]) {
            assert!(profile.definition.id.ends_with(framework));
            assert_eq!(profile.project_debug.as_ref().unwrap().framework.as_deref(), Some(framework));
            assert!(profile.definition.command.ends_with(&["--framework".into(), framework.into()]));
        }
    }

    #[test]
    fn dotnet_launch_choices_bind_explicit_configurations_in_run_and_debug() {
        let mut tree = PhysicalSources::default();
        for (path, source) in [
            ("App.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFrameworks>net8.0;net10.0</TargetFrameworks><Configurations>Checked Build;checked build;$(Other);bad,flag</Configurations></PropertyGroup></Project>"#),
            ("Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(source.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 8);
        for prefix in ["dotnet-default:App.csproj", "dotnet-framework:App.csproj:Local"] {
            for framework in ["net8.0", "net10.0"] {
                let base_id = format!("{prefix}:{framework}");
                let explicit_id = format!("dotnet-config:{base_id}:Checked Build");
                assert!(profiles.iter().any(|item| item.definition.id == base_id));
                let item = profiles.iter().find(|item| item.definition.id == explicit_id).unwrap();
                let debug = item.project_debug.as_ref().unwrap();
                assert_eq!(debug.configuration.as_deref(), Some("Checked Build"));
                assert_eq!(debug.framework.as_deref(), Some(framework));
                assert!(item.definition.command.ends_with(&["--framework".into(), framework.into(),
                    "--configuration".into(), "Checked Build".into()]));
            }
        }
    }

    #[test]
    fn dotnet_launch_choices_keep_platform_options_with_configuration_and_framework() {
        let mut tree = PhysicalSources::default();
        for (path, source) in [
            ("App.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFrameworks>net8.0;net10.0</TargetFrameworks><Configurations>Checked</Configurations><Platforms>Any CPU;x64;X64;$(Invalid)</Platforms></PropertyGroup></Project>"#),
            ("Properties/launchSettings.json", r#"{"profiles":{"Local":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(source.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 24);
        for target in ["dotnet-default:App.csproj", "dotnet-framework:App.csproj:Local"] {
            let base = format!("{target}:net10.0");
            assert!(profiles.iter().any(|profile| profile.definition.id == base));
            let selected = format!("dotnet-config:dotnet-platform:{base}:Any CPU:Checked");
            let profile = profiles.iter().find(|profile| profile.definition.id == selected).unwrap();
            assert!(profile.definition.command.ends_with(&["--framework".into(), "net10.0".into(),
                "--property:Platform=Any CPU".into(), "--configuration".into(), "Checked".into()]));
            let options = profile.project_debug.as_ref().unwrap().build_options();
            assert_eq!(options.platform, Some("Any CPU"));
            assert_eq!(options.configuration, Some("Checked"));
            assert_eq!(options.framework, Some("net10.0"));
        }
    }

    #[test]
    fn dotnet_defaults_select_only_executable_manifests_and_bind_frameworks() {
        let mut tree = PhysicalSources::default();
        for (path, source) in [
            ("app/Custom Name.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFrameworks>net8.0;net10.0</TargetFrameworks></PropertyGroup></Project>"#),
            ("app/Library.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Library</OutputType></PropertyGroup></Project>"#),
            ("web/App.csproj", r#"<Project Sdk="Microsoft.NET.Sdk.Web"/>"#),
            ("conditional/Maybe.csproj", r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup Condition="'$(Configuration)' == 'Debug'"><OutputType>Exe</OutputType></PropertyGroup></Project>"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(source.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 3);
        for (profile, framework) in profiles.iter().zip(["net8.0", "net10.0"]) {
            assert_eq!(profile.definition.id, format!("dotnet-default:app/Custom Name.csproj:{framework}"));
            assert_eq!(profile.definition.cwd, "app");
            assert_eq!(profile.definition.command, ["dotnet", "run", "--project", "./Custom Name.csproj", "--no-launch-profile", "--framework", framework]);
            let debug = profile.project_debug.as_ref().unwrap();
            assert!(profile.can_debug);
            assert!(matches!(&debug.input, DebugBuildInput::Manifest(path) if path == "app/Custom Name.csproj"));
            assert_eq!(debug.framework.as_deref(), Some(framework));
            assert!(debug.process_options(&BTreeMap::new()).unwrap().1.is_empty());
        }
        assert_eq!(profiles[2].definition.id, "dotnet-default:web/App.csproj");
    }

    #[test]
    fn dotnet_debug_parses_process_arguments_without_a_shell() {
        assert_eq!(dotnet_arguments(r#"plain "two words" "" "quote\"here" $HOME"#).unwrap(),
            ["plain", "two words", "", "quote\"here", "$HOME"]);
    }

    #[test]
    fn dotnet_debug_resolves_working_directory_from_the_project_folder() {
        let folder = std::env::temp_dir().join("nested");
        let project_dir = format!("{}{sep}", folder.display(), sep = std::path::MAIN_SEPARATOR);
        for raw in ["data", "$(ProjectDir)/data"] {
            let target = dotnet_project_debug(
                "csharp", DebugBuildInput::Manifest("nested/App.csproj".into()), "Local",
                &serde_json::json!({"workingDirectory": raw}),
            ).unwrap();
            assert_eq!(target.expanded_working_directory(&folder, &folder,
                &BTreeMap::from([("projectdir".into(), project_dir.clone())])).unwrap(), folder.join("data"));
        }
    }

    #[test]
    fn dotnet_launch_expands_host_variables_before_splitting_arguments() {
        let target = dotnet_project_debug(
            "csharp", DebugBuildInput::Manifest("App.csproj".into()), "Name %VALUE%",
            &serde_json::json!({
                "commandLineArgs": "\"%VALUE%\" %ABSENT% $VALUE",
                "environmentVariables": {"RESULT": "start-%VALUE%-%ABSENT%"},
                "applicationUrl": "http://localhost:5555",
            }),
        ).unwrap();
        let (args, env) = target.process_options_with(&BTreeMap::new(), &|key| (key == "VALUE").then(|| "two words".into())).unwrap();
        assert_eq!(args, ["two words", "%ABSENT%", "$VALUE"]);
        assert_eq!(env["RESULT"], "start-two words-%ABSENT%");
        assert_eq!(env["DOTNET_LAUNCH_PROFILE"], "Name %VALUE%");
    }

    #[test]
    fn dotnet_launch_expands_simple_evaluated_properties() {
        let target = dotnet_project_debug(
            "csharp", DebugBuildInput::Manifest("App.csproj".into()), "Local",
            &serde_json::json!({
                "commandLineArgs": "\"$(Message)\"",
                "environmentVariables": {"RESULT": "$(Configuration)-$(MESSAGE)"},
                "applicationUrl": "http://localhost:$(Port)",
            }),
        ).unwrap();
        let properties = BTreeMap::from([
            ("message".into(), "two words".into()), ("configuration".into(), "Debug".into()),
            ("port".into(), "5555".into()),
        ]);
        let (args, env) = target.process_options_with(&properties, &|_| None).unwrap();
        assert_eq!(args, ["two words"]);
        assert_eq!(env["RESULT"], "Debug-two words");
        assert_eq!(env["ASPNETCORE_URLS"], "http://localhost:5555");
        assert!(dotnet_property_names("$([System.IO.File]::ReadAllText('secret'))").is_none());
    }

    #[test]
    fn dotnet_file_profiles_follow_sdk_settings_precedence() {
        let mut tree = PhysicalSources::default();
        for (path, content) in [
            ("scripts/App.cs", "System.Console.WriteLine(1);"),
            ("scripts/App.run.json", r#"{"profiles":{"Flat":{"commandName":"Project"}}}"#),
        ] {
            tree.insert(path, hick_lang::ProjectEntry::file(content.as_bytes().to_vec())).unwrap();
        }
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert!(matches!(&profiles[0].project_debug.as_ref().unwrap().input,
            DebugBuildInput::DotnetFile(path) if path == "scripts/App.cs"));
        assert_eq!(profiles[0].definition.command, ["dotnet", "run", "--file", "./App.cs", "--launch-profile", "Flat"]);
        tree.insert("scripts/Properties/launchSettings.json", hick_lang::ProjectEntry::file(
            br#"{"profiles":{"Traditional":{"commandName":"Project"}}}"#.to_vec()
        )).unwrap();
        let profiles = DotnetProfiles.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 1);
        assert_eq!(profiles[0].definition.command.last().unwrap(), "Traditional");
    }

    #[test]
    fn launch_profiles_use_captured_manager_evidence() {
        let mut tree = PhysicalSources::default();
        tree.insert("app/package.json", hick_lang::ProjectEntry::file(
            br#"{"scripts":{"dev":"fixture","--help":"fixture"}}"#.to_vec(),
        )).unwrap();
        tree.insert("app/bun.lock", hick_lang::ProjectEntry::file(Vec::new())).unwrap();
        let profiles = PackageScripts.discover(&tree).unwrap();
        assert_eq!(profiles.len(), 1);
        assert_eq!(profiles[0].definition.command, ["bun", "run", "dev"]);
        assert_eq!(profiles[0].definition.cwd, "app");
        tree.insert("app/pnpm-lock.yaml", hick_lang::ProjectEntry::file(Vec::new())).unwrap();
        assert!(PackageScripts.discover(&tree).unwrap().is_empty());
    }
}

impl Provider for PythonTests {
    fn discover(&self, tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
        let mut found = vec![];
        for path in tree.entries().keys().filter(|p| p.ends_with(".py")) {
            let Some(source) = text(tree, path) else {
                continue;
            };
            for line in source.lines() {
                let Some(name) = line
                    .strip_prefix("def ")
                    .or_else(|| line.strip_prefix("async def "))
                    .and_then(|s| s.split_once('(').map(|s| s.0))
                else {
                    continue;
                };
                if name.starts_with("test_")
                    && name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')
                {
                    found.push(profile(
                        format!("pytest:{path}:{name}"),
                        format!("{path}::{name}"),
                        None,
                        vec![
                            "python3".into(),
                            "-m".into(),
                            "pytest".into(),
                            format!("{path}::{name}"),
                        ],
                        root(),
                        "test",
                    ));
                }
            }
        }
        Ok(found)
    }
}
pub fn discover_with(
    tree: &dyn SourceInventory,
    providers: &[&dyn Provider],
) -> Result<Vec<Profile>, String> {
    let mut found = BTreeMap::new();
    for provider in providers {
        for profile in provider.discover(tree)? {
            validate(&profile.definition, tree, &profile.origin)?;
            found.insert(profile.definition.id.clone(), profile);
        }
    }
    if let Some(source) = text(tree, CONFIG) {
        let config: Config =
            serde_json::from_str(source).map_err(|e| format!("Fix {CONFIG}: {e}"))?;
        if config.version != 1 {
            return Err(format!(
                "{CONFIG} needs version 1; found {}",
                config.version
            ));
        }
        let mut ids = BTreeSet::new();
        for definition in config.profiles {
            if !ids.insert(definition.id.clone()) {
                return Err(format!(
                    "Duplicate launch profile {} in {CONFIG}; give each profile a unique id",
                    definition.id
                ));
            }
            validate(&definition, tree, CONFIG)?;
            let can_debug = definition.attach.is_some() || definition
                .program
                .as_ref()
                .is_some_and(|p| hick_dap::language_of(std::path::Path::new(p)).is_some());
            found.insert(
                definition.id.clone(),
                Profile {
                    declaration: Some(ProfileDeclaration {
                        path: CONFIG.into(), section: "profiles", key: definition.id.clone(),
                        identity_field: Some("id"), label: definition.name.clone(),
                    }),
                    definition,
                    origin: CONFIG.into(),
                    can_debug,
                    project_debug: None,
                    browser_on_listen: None,
                },
            );
        }
    } else if tree.get(CONFIG).is_some() {
        return Err(format!(
            "{CONFIG} must be a UTF-8 regular file. Replace its symlink or binary contents."
        ));
    }
    let result: Vec<_> = found.into_values().collect();
    if result.iter().filter(|p| p.definition.default).count() > 1 {
        return Err(format!("Choose only one default profile in {CONFIG}"));
    }
    Ok(result)
}
pub fn discover(tree: &dyn SourceInventory) -> Result<Vec<Profile>, String> {
    discover_with(tree, &[&Applications, &PackageScripts, &PythonTests, &DotnetProfiles])
}
pub fn select(tree: &dyn SourceInventory, id: Option<&str>) -> Result<Profile, String> {
    let profiles = discover(tree)?;
    if let Some(id) = id {
        return profiles.into_iter().find(|p| p.definition.id == id).ok_or_else(|| format!("Launch profile {id} is absent from this project version. Choose another profile."));
    }
    if let Some(default) = profiles.iter().find(|p| p.definition.default) {
        return Ok(default.clone());
    }
    let apps: Vec<_> = profiles.iter().filter(|p| p.can_debug && p.project_debug.is_none()).collect();
    if apps.len() == 1 {
        return Ok(apps[0].clone());
    }
    Err(format!(
        "{} launch targets found. Choose a launch profile, or add one in {CONFIG}.",
        profiles.len()
    ))
}
fn validate(p: &Definition, tree: &dyn SourceInventory, origin: &str) -> Result<(), String> {
    let fail = |message: &str| format!("Launch profile {} from {origin}: {message}", p.id);
    if p.id.trim().is_empty() || p.name.trim().is_empty() {
        return Err(fail("id and name cannot be empty"));
    }
    if usize::from(p.program.is_some()) + usize::from(!p.command.is_empty()) + usize::from(p.attach.is_some()) != 1 {
        return Err(fail("specify exactly one of program, command or attach"));
    }
    if p.debug.is_some() && p.program.as_deref()
        .is_none_or(|path| hick_dap::language_of(std::path::Path::new(path)).is_none()) {
        return Err(fail("debug options require a debuggable program profile"));
    }
    if let Some(attach) = &p.attach {
        match attach {
            AttachTarget::Endpoint(endpoint) => {
                if endpoint.port == 0 || !endpoint.arguments.is_object()
                    || serde_json::to_vec(&endpoint.arguments).map_or(true, |bytes| bytes.len() > 64 * 1024) {
                    return Err(fail("attach needs a nonzero loopback DAP port and an argument object within 64 KiB"));
                }
            }
            AttachTarget::Process(process) => {
                if hick_plugins::process_attach(&process.language).is_none() {
                    return Err(fail("the selected language does not support local process attachment"));
                }
            }
        }
        if !p.args.is_empty() || !p.env.is_empty() || !p.build.is_empty() || p.artifact.is_some() {
            return Err(fail("attach cannot build, launch arguments, inject an environment or select an artifact"));
        }
    }
    if let Some(path) = &p.program {
        tree.validate_path(path).map_err(|e| fail(&e))?;
        if tree.get(path).is_none_or(|e| e.kind != EntryKind::File) {
            return Err(fail(
                "program must name a regular file in this project version",
            ));
        }
    }
    if let Some(path) = &p.artifact {
        tree.validate_path(path).map_err(|e| fail(&e))?;
    }
    if p.cwd != "." {
        tree.validate_path(&p.cwd).map_err(|e| fail(&e))?;
    }
    if p.command.first().is_some_and(|s| s.is_empty())
        || p.build.first().is_some_and(|s| s.is_empty())
    {
        return Err(fail("command/build executable cannot be empty"));
    }
    if p.args
        .iter()
        .chain(p.command.iter())
        .chain(p.build.iter())
        .any(|s| s.contains('\0'))
    {
        return Err(fail("arguments cannot contain NUL bytes"));
    }
    if p.env.iter().any(|(k, v)| {
        k.is_empty()
            || k.starts_with(char::is_numeric)
            || !k.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')
            || v.contains('\0')
    }) {
        return Err(fail("environment names/values are invalid"));
    }
    Ok(())
}
impl Profile {
    pub fn run_argv(&self, root: &std::path::Path) -> Result<Vec<String>, String> {
        let d = &self.definition;
        if d.attach.is_some() { return Err("Attach profiles connect through Debug; they do not launch a Run process".into()); }
        let mut argv = if let Some(artifact) = &d.artifact {
            let artifact = root.join(artifact).to_string_lossy().into_owned();
            if d.program.as_deref().is_some_and(|p| matches!(hick_plugins::routing::language_id(p), Some("csharp" | "fsharp" | "vb"))) {
                vec!["dotnet".into(), artifact]
            } else {
                vec![artifact]
            }
        } else if let Some(path) = &d.program {
            let absolute = root.join(path);
            if let Some(command) = hick_plugins::routing::script_runner(std::path::Path::new(path)) {
                let mut argv = command(&absolute);
                argv.extend(d.args.iter().cloned());
                return Ok(argv);
            }
            let absolute = absolute.to_string_lossy().into_owned();
            match hick_dap::language_of(std::path::Path::new(path)) {
                Some("python") => vec!["python3".into(), absolute.clone()],
                Some("javascript") => vec!["node".into(), absolute.clone()],
                Some("rust") => vec!["cargo".into(), "run".into(), "--".into()],
                Some("go") => vec!["go".into(), "run".into(), absolute.clone()],
                Some("java") => vec!["java".into(), absolute.clone()],
                Some("ruby") => vec!["ruby".into(), "--".into(), absolute.clone()],
                Some("csharp" | "fsharp" | "vb") => vec!["dotnet".into(), "run".into(), "--".into()],
                _ => {
                    return Err(format!(
                        "No runner for {path}. Configure command in {CONFIG}."
                    ));
                }
            }
        } else {
            d.command.clone()
        };
        argv.extend(d.args.clone());
        Ok(argv)
    }
}
