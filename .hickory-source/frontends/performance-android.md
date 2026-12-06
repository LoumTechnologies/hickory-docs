<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Inspect retained performance profiles on Android

View and Search Everywhere open a native floating reader over the current
editor. History and report selection read independently from the connected
engine. Keep the original scope labels and units, and leave missing call
counts unavailable. Closing or switching workspaces retires the reads. Choose a saved path and
ask the engine for its project profiler options before starting a run. The
provider supplies configurations and argument support, and the Android
client passes each argument as one JSON string. An active run is polled by
its retained identity, with an explicit Stop action for native collection.

The history picker also opens a capture for a running service. Load the
provider list on entry, require an explicit local address, and send a duration
only for timed profiles. Use the selected run's identity for Stop. Open the
engine's preferred measurement when the report arrives.

The running-process form reads the host's runtime and tool availability.
Refresh process candidates for the chosen runtime. Attach sends the selected
sampling mode and the engine-observed process ID and start time together.

Compare starting from a measured scope. Choose the second run and scope
explicitly, since thread names can change between captures. The engine checks
measurements for compatibility and reports the source identities. Page through
its cost differences and leave missing values unavailable.
Submit a name filter with the scope choice. The request page keeps that filter
when paging and uses a fresh identity when a new filter is submitted.

A heap type row offers graph analysis when the run has a retained .gcdump.
The engine verifies the recording. Keep requests attached to their rows and
discard replies when the row closes, changes mode, or loses its report.
Filter and sort the current scope without changing type names or weights.
Use the original row index as the lazy list key so filtering keeps details
attached to the type that requested them.

Read caller paths on demand when the engine advertises them for the report. Drill into one
branch at a time and use the recorded weights for that path. Closing the
tree retires its request while keeping the report and source editor in place.
A node can open an engine-verified anchor using the same retained author text
as a function row. Returning to a parent or closing the tree retires its
pending jump, and an edited draft keeps its selection. A qualified symbol can
seed a member search when the recording has no usable source location.

The engine binds captured frame coordinates to source. Prefer its authoring
mapping when present. Check the captured text and the editor revision before
using a line, and keep the reader open when source has changed.

<ui:copy id="android-performance-reader">
package com.hickorydocs.simple

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.launch
import org.json.JSONArray
import org.json.JSONObject

internal class PerformancePanelRequest(val project: String?)
internal class ProfileMemberSearch(val name: String, val epoch: java.util.UUID)

internal fun Workspace.searchPerformanceMember(owner: PerformancePanelRequest, name: String) {
    if (performanceRequest !== owner || name.isBlank()) return
    profileMemberSearch = ProfileMemberSearch(name, sourceNavigationEpoch)
    performanceRequest = null
    showEverywhere = true
}

internal fun Workspace.performancePathSaved(path: String): Boolean =
    buffers[path]?.let { !it.dirty && !it.saving && !it.resourceDeleted } != false

internal fun Workspace.openPerformanceProfiles(project: FileNode? = null): Boolean {
    if (engine == null) {
        status = "Connect to a workspace to open performance profiles."
        return false
    }
    if (project != null) {
        if (project.dir || !project.projectProfile || workspaceFile(project.path) != project) {
            status = "The profiling project changed. Refresh the workspace."
            return false
        }
        if (!performancePathSaved(project.path)) {
            status = "Save this project before profiling."
            return false
        }
    }
    performanceRequest = PerformancePanelRequest(project?.path)
    return true
}

internal data class ProfileSource(val path: String, val line: Int, val text: String)
internal data class ProfileSourceAnchor(val path: String, val line: Int)

internal fun profileSource(run: JSONObject, frame: JSONObject): ProfileSource? {
    val file = (frame.opt("file") as? String)?.takeIf { it.isNotBlank() } ?: return null
    val line = profileLine(frame) ?: return null
    val mapping = run.optJSONObject("mappings")?.optJSONObject(file)?.optJSONObject(line.toString())
    val path = if (mapping == null) file else (mapping.opt("path") as? String) ?: return null
    val authorLine = if (mapping == null) line else profileLine(mapping) ?: return null
    return capturedProfileSource(run, ProfileSourceAnchor(path, authorLine))
}

internal fun capturedProfileSource(run: JSONObject, anchor: ProfileSourceAnchor): ProfileSource? {
    if (run.optString("source_state") != "current" || run.optBoolean("source_changed")) return null
    val source = run.optJSONObject("sources")?.opt(anchor.path) as? String ?: return null
    val hash = run.optJSONObject("identity")?.optJSONObject("source_hashes")?.opt(anchor.path) as? String
    if (hash.isNullOrBlank() || anchor.line < 1) return null
    return ProfileSource(anchor.path, anchor.line, source)
}

private fun profileLine(value: JSONObject): Int? {
    val line = value.opt("line") as? Number ?: return null
    return line.toInt().takeIf { it > 0 && it.toDouble() == line.toDouble() }
}

internal suspend fun Workspace.revealProfileSource(target: ProfileSource, current: () -> Boolean): Boolean {
    if (!current() || target.line !in 1..(target.text.count { it == '\n' } + 1)) return false
    val foreground = captureForegroundNavigation()
    val file = (buffers[target.path]?.file ?: workspaceFile(target.path))?.takeUnless { it.dir }
        ?: return false
    val buffer = loadBuffer(file)
    if (!current() || !foreground() || buffers[target.path] !== buffer || buffer.text != target.text) return false
    val revision = buffer.sourceRevision
    val selection = buffer.state.selection
    var revealed = false
    openSemanticLocation(SemanticLocation(languageURI(target.path), target.line - 1, 0),
        allowDirty = true, expectedSource = target.text, isCurrent = {
            current() && buffers[target.path] === buffer && buffer.sourceRevision == revision &&
                buffer.state.selection == selection
        }, onRevealed = { revealed = true })
    return revealed
}

private fun JSONArray?.objects(): List<JSONObject> =
    if (this == null) emptyList() else (0 until length()).mapNotNull(::optJSONObject)

private fun JSONObject.quantity(key: String): String = (opt(key) as? Number)?.toString() ?: "unavailable"

internal data class NativeProfilerOption(
    val label: String,
    val configurations: List<String>,
    val acceptsArguments: Boolean,
) {
    fun request(path: String, configuration: String?, arguments: String): JSONObject {
        require(configuration == null || configuration in configurations)
        return JSONObject().put("action", "run").put("path", path).put("profile", label).apply {
            if (configuration != null) put("configuration", configuration)
            if (acceptsArguments && arguments.isNotEmpty()) put("arguments", JSONArray(arguments.lines()))
        }
    }
}

internal suspend fun Engine.nativeProfilerOptions(path: String): List<NativeProfilerOption> {
    val result = request("POST", "/api/performance", JSONObject().put("action", "inspect").put("path", path))
    val profiles = result.getJSONObject("profiles")
    return profiles.keys().asSequence().sorted().map { label ->
        val profile = profiles.getJSONObject(label)
        val values = profile.optJSONArray("configurations")
        val configurations = if (values == null) emptyList() else
            (0 until values.length()).map { values.getString(it) }
        NativeProfilerOption(label, configurations, profile.optBoolean("accepts_arguments"))
    }.toList()
}

@Composable
private fun NativeProfileCapture(
    workspace: Workspace, engine: Engine, project: String?, current: () -> Boolean, opened: (String) -> Unit,
) {
    val jobs = rememberCoroutineScope()
    var path by remember(project) { mutableStateOf(project ?: workspace.currentBuffer?.file?.path ?: ".") }
    var options by remember { mutableStateOf(emptyList<NativeProfilerOption>()) }
    var selected by remember { mutableStateOf<NativeProfilerOption?>(null) }
    var configuration by remember { mutableStateOf<String?>(null) }
    var arguments by remember { mutableStateOf("") }
    var busy by remember { mutableStateOf(false) }
    var notice by remember { mutableStateOf("") }

    OutlinedTextField(path, { value ->
        path = value
        options = emptyList()
        selected = null
        configuration = null
        arguments = ""
        notice = ""
    }, label = { Text("Saved project or file") }, singleLine = true, enabled = !busy)

    fun perform(work: suspend () -> Unit) {
        if (busy || !current()) return
        busy = true
        notice = ""
        jobs.launch {
            try {
                work()
            } catch (cancelled: CancellationException) {
                throw cancelled
            } catch (failure: Exception) {
                if (current()) notice = failure.message ?: "Could not use the selected profiler."
            } finally {
                if (current()) busy = false
            }
        }
    }
    fun discover() {
        perform {
            val found = engine.nativeProfilerOptions(path)
            if (current()) {
                options = found
                selected = found.singleOrNull()
                configuration = null
                arguments = ""
                if (found.isEmpty()) notice = "No project profiling providers are available for this path."
            }
        }
    }
    LaunchedEffect(project) {
        if (project != null) discover()
    }
    TextButton(enabled = !busy && path.isNotBlank(), onClick = ::discover) { Text("Find project profiles") }
    options.forEach { option ->
        Row {
            RadioButton(selected == option, enabled = !busy, onClick = {
                selected = option
                configuration = null
                arguments = ""
            })
            Text(option.label, Modifier.padding(top = 12.dp))
        }
    }
    selected?.let { option ->
        if (option.configurations.isNotEmpty()) {
            Text("Build configuration")
            (listOf<String?>(null) + option.configurations).forEach { value ->
                Row {
                    RadioButton(configuration == value, enabled = !busy, onClick = { configuration = value })
                    Text(value ?: "Project default", Modifier.padding(top = 12.dp))
                }
            }
        }
        if (option.acceptsArguments) OutlinedTextField(
            arguments, { arguments = it }, label = { Text("Arguments (one per line)") }, enabled = !busy,
        )
        val edited = !workspace.performancePathSaved(path)
        if (edited) Text("Save this project or file before profiling.")
        TextButton(enabled = !busy && !edited, onClick = {
            perform {
                check(workspace.performancePathSaved(path)) {
                    "Save this project or file before profiling."
                }
                val id = engine.startPerformanceCapture(option.request(path, configuration, arguments))
                if (current()) opened(id)
            }
        }) { Text("Run profiler profile") }
    }
    if (busy) Text("Contacting the profiler…")
    if (notice.isNotEmpty()) Text(notice)
}

internal data class ServiceProfilerOption(
    val language: String,
    val provider: String,
    val profile: String,
    val label: String,
    val timed: Boolean,
) {
    fun request(address: String, seconds: Int?): JSONObject {
        require(address.isNotBlank())
        require(if (timed) seconds != null && seconds in 1..30 else seconds == null)
        return JSONObject().put("action", "endpoint-start")
            .put("language", language).put("profile", profile).put("url", address.trim())
            .apply { if (seconds != null) put("seconds", seconds) }
    }
}

internal suspend fun Engine.serviceProfilerOptions(): List<ServiceProfilerOption> =
    request("POST", "/api/performance", JSONObject().put("action", "endpoint-providers"))
        .optJSONArray("providers").objects().flatMap { provider ->
            provider.optJSONArray("profiles").objects().map { profile ->
                ServiceProfilerOption(
                    provider.getString("language"), provider.getString("label"),
                    profile.getString("id"), profile.getString("label"), profile.getBoolean("timed"),
                )
            }
        }

internal fun preferredProfileScope(run: JSONObject): Int {
    val preferred = run.optJSONObject("environment")?.optInt("preferred_scope", 0) ?: 0
    val count = run.optJSONObject("report")?.optJSONArray("threads")?.length() ?: 0
    return if (preferred in 0 until count) preferred else 0
}

@Composable
private fun ServiceProfileCapture(engine: Engine, current: () -> Boolean, opened: (String) -> Unit) {
    val jobs = rememberCoroutineScope()
    var options by remember(engine) { mutableStateOf(emptyList<ServiceProfilerOption>()) }
    var selected by remember(engine) { mutableStateOf<ServiceProfilerOption?>(null) }
    var menu by remember { mutableStateOf(false) }
    var address by remember { mutableStateOf("") }
    var duration by remember { mutableStateOf("5") }
    var busy by remember { mutableStateOf(false) }
    var notice by remember { mutableStateOf("Reading service profiles…") }
    LaunchedEffect(engine) {
        try {
            val found = engine.serviceProfilerOptions()
            if (current()) {
                options = found
                selected = found.firstOrNull()
                notice = if (found.isEmpty()) "Service profiles are unavailable on this host." else ""
            }
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            if (current()) notice = failure.message ?: "Could not read service profiles."
        }
    }
    OutlinedTextField(address, { address = it }, label = { Text("Local profiling address") },
        placeholder = { Text("http://127.0.0.1:6060") }, singleLine = true, enabled = !busy)
    if (options.isNotEmpty()) {
        Box {
            TextButton(onClick = { menu = true }, enabled = !busy) {
                Text(selected?.let { "${it.provider} · ${it.label}" } ?: "Choose a service profile")
            }
            DropdownMenu(expanded = menu, onDismissRequest = { menu = false }) {
                options.forEach { option ->
                    DropdownMenuItem(text = { Text("${option.provider} · ${option.label}") },
                        onClick = { selected = option; menu = false })
                }
            }
        }
    }
    selected?.let { option ->
        val seconds = duration.toIntOrNull().takeIf { option.timed }
        if (option.timed) OutlinedTextField(duration, { duration = it }, label = { Text("Sampling seconds (1–30)") },
            singleLine = true, enabled = !busy)
        TextButton(enabled = !busy && address.isNotBlank() && (!option.timed || seconds?.let { it in 1..30 } == true),
            onClick = {
                if (!busy && current()) {
                    busy = true
                    notice = ""
                    jobs.launch {
                        try {
                            val id = engine.startPerformanceCapture(option.request(address, seconds))
                            if (current()) opened(id)
                        } catch (cancelled: CancellationException) {
                            throw cancelled
                        } catch (failure: Exception) {
                            if (current()) notice = failure.message ?: "Could not start the service profile."
                        } finally {
                            if (current()) busy = false
                        }
                    }
                }
            }) { Text("Capture service profile") }
    }
    if (busy) Text("Starting service capture…")
    if (notice.isNotEmpty()) Text(notice)
}

internal data class ProcessProfileMode(val id: String, val label: String, val missingTools: List<String>)
internal data class ProcessProfileRuntime(val language: String, val label: String, val profiles: List<ProcessProfileMode>) {
    fun request(mode: ProcessProfileMode, process: ProfileProcess): JSONObject {
        require(mode in profiles && mode.missingTools.isEmpty())
        return JSONObject().put("action", "attach").put("profile", mode.id)
            .put("process", JSONObject().put("language", language)
                .put("pid", process.pid).put("start_time", process.startTime))
    }
}
internal data class ProfileProcess(val pid: Long, val name: String, val startTime: String)

internal suspend fun Engine.processProfilerRuntimes(): List<ProcessProfileRuntime> =
    request("POST", "/api/performance", JSONObject().put("action", "attach-providers"))
        .optJSONArray("providers").objects().map { provider ->
            val profiles = provider.getJSONArray("profiles").objects().map { profile ->
                val tools = profile.optJSONArray("missing_tools")
                val missing = if (tools == null) emptyList() else (0 until tools.length()).map(tools::getString)
                ProcessProfileMode(profile.getString("id"), profile.getString("label"), missing)
            }
            ProcessProfileRuntime(provider.getString("language"), provider.getString("label"), profiles)
        }

internal suspend fun Engine.profileProcesses(language: String): List<ProfileProcess> {
    val result = request("POST", "/api/performance", JSONObject().put("action", "attach-targets").put("language", language))
    check(result.optBoolean("available")) { "Process discovery is unavailable on the Hickory host." }
    return result.optJSONArray("processes").objects().map { process ->
        ProfileProcess(process.getLong("pid"), process.getString("name"), process.getString("start_time"))
    }
}

@Composable
private fun <T> ProcessProfileMenu(
    title: String, options: List<T>, selected: T?, enabled: Boolean, label: (T) -> String, choose: (T) -> Unit,
) {
    var open by remember { mutableStateOf(false) }
    Box {
        TextButton(onClick = { open = true }, enabled = enabled && options.isNotEmpty()) {
            Text(selected?.let(label) ?: title)
        }
        DropdownMenu(expanded = open, onDismissRequest = { open = false }) {
            options.forEach { option ->
                DropdownMenuItem(text = { Text(label(option)) }, onClick = { open = false; choose(option) })
            }
        }
    }
}

@Composable
private fun ProcessProfileCapture(engine: Engine, current: () -> Boolean, opened: (String) -> Unit) {
    val jobs = rememberCoroutineScope()
    var runtimes by remember(engine) { mutableStateOf(emptyList<ProcessProfileRuntime>()) }
    var language by remember(engine) { mutableStateOf("") }
    var modeId by remember(engine) { mutableStateOf("") }
    var processes by remember(engine) { mutableStateOf(emptyList<ProfileProcess>()) }
    var target by remember(engine) { mutableStateOf<ProfileProcess?>(null) }
    var busy by remember { mutableStateOf(false) }
    var notice by remember { mutableStateOf("") }
    val runtime = runtimes.firstOrNull { it.language == language }
    val mode = runtime?.profiles?.firstOrNull { it.id == modeId } ?: runtime?.profiles?.firstOrNull()

    fun perform(work: suspend () -> Unit) {
        if (!current() || busy) return
        busy = true
        notice = ""
        jobs.launch {
            try {
                work()
            } catch (cancelled: CancellationException) {
                throw cancelled
            } catch (failure: Exception) {
                if (current()) notice = failure.message ?: "Could not use the process profiler."
            } finally {
                if (current()) busy = false
            }
        }
    }
    fun selectRuntime(next: String) {
        if (language != next) {
            language = next
            modeId = ""
            processes = emptyList()
            target = null
        }
    }
    fun refreshTools() = perform {
        val found = engine.processProfilerRuntimes()
        if (current()) {
            runtimes = found
            if (found.none { it.language == language }) selectRuntime(found.firstOrNull()?.language.orEmpty())
            if (found.isEmpty()) notice = "Process profiling is unavailable on the Hickory host."
        }
    }
    LaunchedEffect(engine) { refreshTools() }

    if (runtimes.isNotEmpty()) {
        ProcessProfileMenu("Choose runtime", runtimes, runtime, !busy, { it.label }) {
            selectRuntime(it.language)
            notice = ""
        }
    }
    if (runtime != null && mode != null) {
        if (runtime.profiles.size > 1) {
            ProcessProfileMenu("Choose sampling mode", runtime.profiles, mode, !busy, { it.label }) { modeId = it.id }
        }
        TextButton(enabled = !busy, onClick = {
            perform {
                processes = emptyList()
                target = null
                val found = engine.profileProcesses(runtime.language)
                if (current()) {
                    processes = found
                    if (found.isEmpty()) notice = "No running ${runtime.label} processes were found."
                }
            }
        }) { Text("Find running processes") }
        if (processes.isNotEmpty()) {
            ProcessProfileMenu("Choose process", processes, target, !busy, { "${it.name} · PID ${it.pid}" }) { target = it }
        }
        if (mode.missingTools.isNotEmpty()) {
            Text("Add these profiling tools to the Hickory host PATH: ${mode.missingTools.joinToString()}")
        }
        val process = target
        TextButton(enabled = !busy && mode.missingTools.isEmpty() && process != null, onClick = {
            if (process != null) perform {
                val id = engine.startPerformanceCapture(runtime.request(mode, process))
                if (current()) opened(id)
            }
        }) { Text("Start process recording") }
    }
    TextButton(enabled = !busy, onClick = ::refreshTools) { Text("Check profiling tools again") }
    if (busy) Text("Contacting the profiler…")
    if (notice.isNotEmpty()) Text(notice)
}

private enum class ProfileCaptureKind(val title: String) {
    Project("New profile"), Service("Running service"), Process("Running process"),
}

private const val PROFILE_COMPARISON_PAGE_SIZE = 100

internal data class ProfileScopeChoice(val run: String, val index: Int, val name: String, val heapSnapshot: Boolean = false)

internal suspend fun Engine.compareProfileScopes(
    left: ProfileScopeChoice, right: ProfileScopeChoice, offset: Int = 0, limit: Int = PROFILE_COMPARISON_PAGE_SIZE,
    filter: String = "",
): JSONObject {
    require(left.run != right.run && left.index >= 0 && right.index >= 0 && offset >= 0)
    val result = request("POST", "/api/performance", JSONObject()
        .put("action", if (left.heapSnapshot) "compare-heap" else "compare").put("id", left.run).put("other", right.run)
        .put("thread", left.index).put("right_thread", right.index)
        .put("offset", offset).put("limit", limit)
        .put("comparison_filter", filter.trim().takeIf { it.isNotEmpty() }))
    check(result.optString("left") == left.run && result.optString("right") == right.run &&
        result.optString("left_scope") == left.name && result.optString("right_scope") == right.name) {
        "The engine returned a different comparison. Refresh the retained runs."
    }
    return result
}

private data class ProfileComparisonPage(
    val right: ProfileScopeChoice, val offset: Int = 0, val filter: String = "",
    val request: java.util.UUID = java.util.UUID.randomUUID(),
)

@Composable
private fun ProfileComparisonView(
    engine: Engine, first: ProfileScopeChoice, history: List<JSONObject>,
    current: () -> Boolean, close: () -> Unit,
) {
    var otherId by remember { mutableStateOf<String?>(null) }
    var options by remember(otherId) { mutableStateOf<List<JSONObject>>(emptyList()) }
    var selectedIndex by remember(otherId) { mutableStateOf<Int?>(null) }
    var query by remember(otherId) { mutableStateOf("") }
    var page by remember(otherId) { mutableStateOf<ProfileComparisonPage?>(null) }
    var result by remember(otherId) { mutableStateOf<Pair<ProfileComparisonPage, JSONObject>?>(null) }
    var notice by remember(otherId) { mutableStateOf("") }

    LaunchedEffect(otherId) {
        val id = otherId ?: return@LaunchedEffect
        notice = "Reading the second profile…"
        try {
            val reply = engine.request("POST", "/api/performance", JSONObject().put("action", "get").put("id", id))
            if (current() && otherId == id) {
                check(reply.optString("id") == id) { "The engine returned a different profile." }
                options = reply.optJSONObject("report")?.optJSONArray("threads").objects()
                notice = if (options.isEmpty()) "No measured scopes in the second profile." else ""
            }
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            if (current() && otherId == id) notice = failure.message ?: "Could not read the second profile."
        }
    }
    LaunchedEffect(page) {
        val requested = page ?: return@LaunchedEffect
        result = null
        notice = "Comparing profiles…"
        try {
            val reply = engine.compareProfileScopes(first, requested.right, requested.offset, filter = requested.filter)
            if (current() && page == requested && otherId == requested.right.run) {
                result = requested to reply
                notice = ""
            }
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            if (current() && page == requested && otherId == requested.right.run)
                notice = failure.message ?: "Could not compare the selected scopes."
        }
    }

    AlertDialog(onDismissRequest = close, title = { Text("Compare performance profiles") }, text = {
        key(otherId, page?.filter, page?.offset) {
            LazyColumn(Modifier.fillMaxWidth().heightIn(max = 480.dp)) {
                item { Text("First scope: ${first.name} · ${first.run.take(8)}") }
                if (otherId == null) {
                    val candidates = history.filter { run ->
                        val summary = run.optJSONObject("report")
                        run.optString("id") != first.run &&
                            (!first.heapSnapshot || summary?.optString("format") == "dotnet-heapstat") &&
                            summary?.optJSONArray("threads")?.length()?.let { it > 0 } == true
                    }
                    item { Text(if (candidates.isEmpty()) "No other measured runs. Refresh profiles to check for new captures." else "Choose the second run") }
                    items(candidates) { run ->
                        TextButton(onClick = { otherId = run.getString("id") }) {
                            val collector = run.optJSONObject("identity")?.optString("collector").orEmpty()
                            Text("$collector · ${run.optString("source_state")} · ${run.optString("id").take(8)}")
                        }
                    }
                } else {
                    item { TextButton(onClick = { otherId = null }) { Text("Choose a different run") } }
                    items(options.size) { index ->
                        Row {
                            RadioButton(selectedIndex == index, onClick = {
                                selectedIndex = index
                                page = null
                                result = null
                                notice = ""
                            })
                            Text(options[index].optString("name"), Modifier.padding(top = 12.dp))
                        }
                    }
                    val index = selectedIndex
                    val id = otherId
                    if (id != null && index != null) item {
                        Column {
                            OutlinedTextField(query, { query = it }, singleLine = true,
                                label = { Text(if (first.heapSnapshot) "Filter compared types" else "Filter compared functions") })
                            TextButton(onClick = {
                                page = ProfileComparisonPage(
                                    ProfileScopeChoice(id, index, options[index].getString("name")),
                                    filter = query.trim(),
                                )
                            }) { Text(if (first.heapSnapshot) "Compare snapshots" else "Compare scope costs") }
                        }
                    }
                }
                if (notice.isNotEmpty()) item { Text(notice) }
                val shown = page
                val compared = result?.takeIf { it.first == shown }?.second
                if (compared != null && shown != null) {
                    val rows = compared.optJSONArray("rows").objects()
                    item {
                        Text("${compared.getString("left_source_state")} → ${compared.getString("right_source_state")}")
                        if (compared.optString("measurement") == "heap-snapshot") Text("Same process instance")
                        else if (!compared.isNull("same_sources")) {
                            Text(if (compared.getBoolean("same_sources")) "Same source revision" else "Different source revisions")
                        }
                        Text(compared.getString("scope"))
                        if (shown.filter.isNotEmpty()) {
                            Text(if (rows.isEmpty()) "No matches for “${shown.filter}”" else "Matches for “${shown.filter}”")
                        }
                        if (rows.isNotEmpty()) Text("Showing ${shown.offset + 1}–${shown.offset + rows.size} of ${compared.getInt("total")}")
                    }
                    items(rows) { row ->
                        Column(Modifier.padding(vertical = 4.dp)) {
                            Text(row.getJSONObject("frame").getString("name"))
                            val left = row.optJSONObject("left")?.quantity("self_weight") ?: "unavailable"
                            val right = row.optJSONObject("right")?.quantity("self_weight") ?: "unavailable"
                            val label = if (compared.optString("measurement") == "heap-snapshot") "Change" else "Self cost"
                            Text("$label (${compared.getString("unit")}): $left → $right · change ${row.quantity("self_delta")}")
                        }
                    }
                    item {
                        Row {
                            TextButton(enabled = shown.offset > 0,
                                onClick = { page = shown.copy(offset = (shown.offset - PROFILE_COMPARISON_PAGE_SIZE).coerceAtLeast(0)) }
                            ) { Text("Previous page") }
                            val next = compared.opt("next") as? Number
                            TextButton(enabled = next != null,
                                onClick = { next?.let { page = shown.copy(offset = it.toInt()) } }
                            ) { Text("Next page") }
                        }
                    }
                }
            }
        }
    }, confirmButton = { TextButton(onClick = close) { Text("Back to profile") } })
}

internal data class ProfileCallNode(
    val index: Int, val parent: Int?, val name: String, val selfWeight: Double, val inclusiveWeight: Double,
    val source: ProfileSourceAnchor?,
    val memberQuery: String?,
)

internal class RetainedProfileCallTree(val unit: String, val truncated: Boolean, nodes: List<ProfileCallNode>) {
    private val branches = nodes.groupBy { it.parent }
    fun children(parent: Int?): List<ProfileCallNode> =
        branches[parent].orEmpty().sortedByDescending { it.inclusiveWeight }
    fun hasChildren(parent: Int): Boolean = branches.containsKey(parent)
}

internal suspend fun Engine.readProfileCallTree(scope: ProfileScopeChoice): RetainedProfileCallTree {
    val reply = request("POST", "/api/performance", JSONObject()
        .put("action", "call-tree").put("id", scope.run).put("thread", scope.index))
    check(reply.optString("run") == scope.run && reply.optInt("thread", -1) == scope.index) {
        "The engine returned a call tree for a different scope."
    }
    val tree = reply.getJSONObject("tree")
    val rows = tree.getJSONArray("nodes")
    val nodes = (0 until rows.length()).map { index ->
        val node = rows.getJSONObject(index)
        val parent = if (node.isNull("parent")) null else node.getInt("parent")
        check(parent == null || parent in 0 until index) { "Invalid call path parent." }
        val source = node.optJSONObject("source")?.let {
            val path = it.opt("path") as? String
            val line = profileLine(it)
            if (path != null && line != null) ProfileSourceAnchor(path, line) else null
        }
        ProfileCallNode(index, parent, node.getString("name"),
            node.getDouble("self_weight"), node.getDouble("inclusive_weight"), source,
            node.opt("member_query") as? String)
    }
    return RetainedProfileCallTree(reply.getString("unit"), tree.getBoolean("truncated"), nodes)
}

internal enum class HeapOrder(val label: String) {
    Largest("Largest first"), Smallest("Smallest first"), Name("Object type"),
}

internal fun heapRowIndices(rows: List<JSONObject>, filter: String, order: HeapOrder): List<Int> {
    fun name(index: Int) = rows[index].getJSONObject("frame").getString("name")
    val query = filter.trim()
    val matching = rows.indices.filter { query.isEmpty() || name(it).contains(query, ignoreCase = true) }
    return when (order) {
        HeapOrder.Largest -> matching
        HeapOrder.Smallest -> matching.sortedBy { rows[it].getDouble("self_weight") }
        HeapOrder.Name -> matching.sortedBy { name(it).lowercase() }
    }
}

internal enum class HeapDetail(val action: String, val label: String) {
    Paths("heap-paths", "Paths to GC roots"),
    Retained("heap-retained-size", "Retained size"),
}

internal suspend fun Engine.heapDetail(run: String, type: String, detail: HeapDetail): JSONObject {
    val reply = request("POST", "/api/performance", JSONObject()
        .put("action", detail.action).put("id", run).put("object_type", type))
    check(reply.optString("run") == run && reply.optString("type") == type) {
        "The engine returned different heap details."
    }
    when (detail) {
        HeapDetail.Paths -> reply.getJSONArray("paths")
        HeapDetail.Retained -> {
            reply.getLong("instances")
            reply.getLong("shallow_bytes")
            reply.getLong("retained_bytes")
        }
    }
    return reply
}

@Composable
private fun HeapDetailView(engine: Engine, run: String, type: String, current: () -> Boolean) {
    var expanded by remember(run, type) { mutableStateOf(false) }
    var detail by remember(run, type) { mutableStateOf<HeapDetail?>(null) }
    var result by remember(run, type) { mutableStateOf<JSONObject?>(null) }
    var error by remember(run, type) { mutableStateOf<String?>(null) }

    LaunchedEffect(engine, run, type, detail) {
        val requested = detail ?: return@LaunchedEffect
        if (!current()) return@LaunchedEffect
        try {
            val reply = engine.heapDetail(run, type, requested)
            coroutineContext.ensureActive()
            if (current() && detail == requested) result = reply
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            coroutineContext.ensureActive()
            if (current() && detail == requested) error = failure.message ?: "Could not read heap details."
        }
    }

    Box {
        TextButton(onClick = { expanded = true }) { Text("Inspect heap type") }
        DropdownMenu(expanded, onDismissRequest = { expanded = false }) {
            HeapDetail.entries.forEach { mode ->
                DropdownMenuItem(text = { Text(mode.label) }, enabled = detail != mode, onClick = {
                    expanded = false
                    detail = mode
                    result = null
                    error = null
                })
            }
        }
    }
    val mode = detail ?: return
    TextButton(onClick = { detail = null; result = null; error = null }) { Text("Hide heap details") }
    val report = result
    val failure = error
    when {
        failure != null -> Text(failure)
        report == null -> Text("${mode.label}…")
        mode == HeapDetail.Paths -> {
            val paths = report.getJSONArray("paths")
            if (paths.length() == 0) Text("No paths found in the recorded graph.")
            for (index in 0 until paths.length()) {
                val path = paths.getJSONArray(index)
                Text((0 until path.length()).joinToString(" → ") { path.getString(it) })
            }
            if (report.optBoolean("truncated")) Text("Search reached its path or traversal limit.")
        }
        else -> Text("${report.getLong("instances")} reachable instances · " +
            "${report.getLong("shallow_bytes")} shallow bytes · ${report.getLong("retained_bytes")} retained bytes")
    }
}

@Composable
private fun ProfileCallTreeView(
    workspace: Workspace, engine: Engine, scope: ProfileScopeChoice, run: JSONObject,
    current: () -> Boolean, back: () -> Unit, close: () -> Unit, searchMember: (String) -> Unit,
) {
    val jobs = rememberCoroutineScope()
    var navigation by remember(scope) { mutableIntStateOf(0) }
    var tree by remember(scope) { mutableStateOf<RetainedProfileCallTree?>(null) }
    var path by remember(scope) { mutableStateOf<List<ProfileCallNode>>(emptyList()) }
    var limit by remember(scope) { mutableIntStateOf(100) }
    var notice by remember(scope) { mutableStateOf("Reading call paths…") }
    LaunchedEffect(engine, scope) {
        try {
            val reply = engine.readProfileCallTree(scope)
            if (current()) {
                tree = reply
                notice = ""
            }
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            if (current()) notice = failure.message ?: "Could not read the call tree."
        }
    }
    val loaded = tree
    val children = loaded?.children(path.lastOrNull()?.index).orEmpty()
    fun follow(next: List<ProfileCallNode>) {
        navigation++
        path = next
        limit = 100
    }
    AlertDialog(onDismissRequest = back, title = { Text("Call tree") }, text = {
        key(path.lastOrNull()?.index) {
            LazyColumn(Modifier.fillMaxWidth().heightIn(max = 480.dp)) {
                item { Text(scope.name) }
                if (path.isNotEmpty()) item {
                    Text(path.joinToString(" → ") { it.name })
                    Row {
                        TextButton(onClick = { follow(emptyList()) }) { Text("All calls") }
                        TextButton(onClick = { follow(path.dropLast(1)) }) { Text("Parent call") }
                    }
                }
                if (notice.isNotEmpty()) item { Text(notice) }
                if (loaded != null) {
                    if (loaded.truncated) item { Text("Some branches exceed the call tree limit.") }
                    if (children.isEmpty()) item { Text("No recorded child paths.") }
                    items(children.take(limit)) { node ->
                        Column(Modifier.padding(vertical = 4.dp)) {
                            if (loaded.hasChildren(node.index)) {
                                TextButton(onClick = { follow(path + node) }) { Text(node.name) }
                            } else Text(node.name)
                            Text("Self ${node.selfWeight} · inclusive ${node.inclusiveWeight} ${loaded.unit}")
                            val target = remember(run, node.source) { node.source?.let { capturedProfileSource(run, it) } }
                            if (target != null) TextButton(onClick = {
                                val ticket = ++navigation
                                val ownsReveal = { current() && navigation == ticket }
                                jobs.launch {
                                    try {
                                        if (workspace.revealProfileSource(target, ownsReveal)) {
                                            if (ownsReveal()) close()
                                        } else if (ownsReveal()) notice = "Source changed or is unavailable. Refresh before navigating."
                                    } catch (cancelled: CancellationException) {
                                        throw cancelled
                                    } catch (failure: Exception) {
                                        if (ownsReveal()) notice = failure.message ?: "Could not open the source."
                                    }
                                }
                            }) { Text("Open source · ${target.path}:${target.line}") }
                            else node.memberQuery?.let { member ->
                                TextButton(onClick = { if (current()) searchMember(member) }) {
                                    Text("Search workspace for $member")
                                }
                            }
                        }
                    }
                    if (children.size > limit) item {
                        TextButton(onClick = { limit += 100 }) { Text("Show more call paths") }
                    }
                }
            }
        }
    }, confirmButton = { TextButton(onClick = back) { Text("Back to profile") } })
}

@Composable
internal fun PerformanceProfilesView(workspace: Workspace, engine: Engine, request: PerformancePanelRequest, close: () -> Unit) {
    val jobs = rememberCoroutineScope()
    var capture by remember(request) { mutableStateOf(if (request.project == null) null else ProfileCaptureKind.Project) }
    var treeScope by remember(engine) { mutableStateOf<ProfileScopeChoice?>(null) }
    var compareScope by remember(engine) { mutableStateOf<ProfileScopeChoice?>(null) }
    var history by remember(engine) { mutableStateOf<List<JSONObject>>(emptyList()) }
    var selection by remember(engine) { mutableStateOf<String?>(null) }
    var heapQuery by remember(engine, selection) { mutableStateOf("") }
    var heapOrder by remember(engine, selection) { mutableStateOf(HeapOrder.Largest) }
    var heapSortMenu by remember(engine, selection) { mutableStateOf(false) }
    var report by remember(engine) { mutableStateOf<JSONObject?>(null) }
    var scopeIndex by remember(engine) { mutableIntStateOf(0) }
    var refresh by remember(engine) { mutableIntStateOf(0) }
    var historyNotice by remember(engine) { mutableStateOf("Reading profiles…") }
    var reportNotice by remember(engine) { mutableStateOf("") }
    var navigation by remember(engine) { mutableIntStateOf(0) }
    var stopping by remember(engine, selection) { mutableStateOf(false) }
    val current = { workspace.performanceRequest === request && workspace.engine === engine }

    LaunchedEffect(engine, refresh) {
        historyNotice = "Reading profiles…"
        try {
            val reply = engine.request("POST", "/api/performance", JSONObject().put("action", "list"))
            if (current()) {
                history = reply.optJSONArray("runs").objects()
                historyNotice = if (history.isEmpty()) "No retained profiles." else ""
            }
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            if (current()) historyNotice = failure.message ?: "Could not read profiles."
        }
    }
    LaunchedEffect(engine, selection, refresh) {
        val id = selection ?: return@LaunchedEffect
        reportNotice = "Reading selected profile…"
        try {
            val request = JSONObject().put("action", "get").put("id", id)
            scopeIndex = 0
            var first = true
            while (current() && selection == id) {
                val result = engine.request("POST", "/api/performance", request)
                if (!current() || selection != id) break
                check(result.optString("id") == id) { "The engine returned a different profile." }
                if (first || report?.optJSONObject("report") == null) scopeIndex = preferredProfileScope(result)
                report = result
                if (result.optString("status") != "running") {
                    reportNotice = ""
                    stopping = false
                    break
                }
                if (first) reportNotice = ""
                first = false
                delay(2000)
            }
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            if (current() && selection == id) reportNotice = failure.message ?: "Could not read this profile."
        }
    }

    val selected = report?.takeIf { it.optString("id") == selection }
    val scopes = selected?.optJSONObject("report")?.optJSONArray("threads").objects()
    val scope = scopes.getOrNull(scopeIndex)
    val heap = selected?.optJSONObject("report")?.optString("format") == "dotnet-heapstat"
    val rows = remember(scope) { scope?.optJSONArray("rows").objects() }
    val visible = remember(rows, heap, heapQuery, heapOrder) {
        if (heap) heapRowIndices(rows, heapQuery, heapOrder) else rows.indices.toList()
    }
    val captureKind = capture
    if (captureKind != null) {
        val back = { capture = null }
        val captureCurrent = { current() && capture == captureKind }
        AlertDialog(onDismissRequest = back, title = { Text(captureKind.title) }, text = {
            Column(Modifier.fillMaxWidth().heightIn(max = 480.dp).verticalScroll(rememberScrollState())) {
                val opened: (String) -> Unit = { id ->
                    navigation++
                    reportNotice = "Reading selected profile…"
                    selection = id
                    refresh++
                    capture = null
                }
                when (captureKind) {
                    ProfileCaptureKind.Project -> NativeProfileCapture(workspace, engine, request.project, captureCurrent, opened)
                    ProfileCaptureKind.Service -> ServiceProfileCapture(engine, captureCurrent, opened)
                    ProfileCaptureKind.Process -> ProcessProfileCapture(engine, captureCurrent, opened)
                }
            }
        }, confirmButton = { TextButton(onClick = back) { Text("Back to profiles") } })
        return
    }
    val viewedTree = treeScope
    if (viewedTree != null && selected != null) {
        ProfileCallTreeView(workspace, engine, viewedTree, selected,
            current = { current() && treeScope == viewedTree && selection == viewedTree.run },
            back = { treeScope = null }, close = close, searchMember = { workspace.searchPerformanceMember(request, it) })
        return
    }
    val comparing = compareScope
    if (comparing != null) {
        ProfileComparisonView(engine, comparing, history, { current() && compareScope == comparing }) {
            compareScope = null
        }
        return
    }
    AlertDialog(onDismissRequest = close, title = { Text("Performance profiles") }, text = {
        key(selection) { LazyColumn(Modifier.fillMaxWidth().heightIn(max = 480.dp)) {
            if (selection == null) {
                item { TextButton(onClick = { capture = ProfileCaptureKind.Project }) { Text("New profile") } }
                item { TextButton(onClick = { capture = ProfileCaptureKind.Service }) { Text("Profile running service") } }
                item { TextButton(onClick = { capture = ProfileCaptureKind.Process }) { Text("Profile running process") } }
                if (historyNotice.isNotEmpty()) item { Text(historyNotice) }
                items(history) { run ->
                    TextButton(onClick = {
                        navigation++
                        reportNotice = "Reading selected profile…"
                        selection = run.optString("id")
                    }) {
                        val collector = run.optJSONObject("identity")?.optString("collector").orEmpty()
                        Text("$collector · ${run.optString("status")} · ${run.optString("source_state")} · ${run.optString("id").take(8)}")
                    }
                }
            } else {
                item {
                    TextButton(onClick = {
                        navigation++
                        report = null
                        reportNotice = ""
                        selection = null
                        refresh++
                    }) { Text("Back to profiles") }
                    if (selected != null) {
                        Text("${selected.optString("status")} · ${selected.optString("source_state")} source")
                        if (selected.optJSONObject("environment")?.optBoolean("stop_requested") == true)
                            Text("Collection stopped early.")
                        selected.optString("error").takeUnless { it.isBlank() || it == "null" }?.let { Text(it) }
                        val mode = selected.optString("mode")
                        if ((mode == "native-profile" || mode == "endpoint-profile" || mode == "process-profile") && selected.optString("status") == "running") {
                            val id = selected.getString("id")
                            TextButton(enabled = !stopping, onClick = {
                                if (!stopping && current() && selection == id) {
                                    stopping = true
                                    jobs.launch {
                                        try {
                                            engine.stopPerformanceCapture(id)
                                        } catch (cancelled: CancellationException) {
                                            throw cancelled
                                        } catch (failure: Exception) {
                                            if (current() && selection == id) {
                                                reportNotice = failure.message ?: "Could not stop profiling."
                                                stopping = false
                                            }
                                        }
                                    }
                                }
                            }) {
                                Text(when {
                                    stopping -> "Stopping…"
                                    mode == "endpoint-profile" -> "Stop service capture"
                                    mode == "process-profile" -> "Stop process recording"
                                    else -> "Stop collection"
                                })
                            }
                        }
                    }
                }
            }
            if (reportNotice.isNotEmpty()) item { Text(reportNotice) }
            if (selected != null && selected.optString("status") != "running" && scopes.isEmpty())
                item { Text("No measured scopes in this profile.") }
            if (selected != null && scope != null) {
                item {
                    Text(scope.optString("name"), style = MaterialTheme.typography.titleSmall)
                    Text("Scope ${scopeIndex + 1} of ${scopes.size} · ${scope.optString("unit")} · ${scope.optString("aggregation")}")
                    if (selected.optBoolean("call_tree_available")) {
                        TextButton(onClick = {
                            navigation++
                            treeScope = ProfileScopeChoice(selected.getString("id"), scopeIndex, scope.getString("name"))
                        }) { Text("Show call tree") }
                    }
                    TextButton(onClick = {
                        navigation++
                        compareScope = ProfileScopeChoice(selected.getString("id"), scopeIndex, scope.getString("name"),
                            heapSnapshot = selected.optJSONObject("report")?.optString("format") == "dotnet-heapstat")
                    }) { Text("Compare with another run") }
                    Text("Measured weight ${scope.quantity("measured_weight")} · ${scope.quantity("interval_start")}–${scope.quantity("interval_end")} ${scope.optString("interval_unit")}")
                    if (scopes.size > 1) Row {
                        TextButton(enabled = scopeIndex > 0, onClick = { navigation++; scopeIndex-- }) { Text("Previous scope") }
                        TextButton(enabled = scopeIndex < scopes.lastIndex, onClick = { navigation++; scopeIndex++ }) { Text("Next scope") }
                    }
                }
                if (heap) item {
                    OutlinedTextField(heapQuery, { heapQuery = it }, singleLine = true,
                        label = { Text("Filter object types") })
                    Box {
                        TextButton(onClick = { heapSortMenu = true }) { Text("Sort object types · ${heapOrder.label}") }
                        DropdownMenu(heapSortMenu, onDismissRequest = { heapSortMenu = false }) {
                            HeapOrder.entries.forEach { order ->
                                DropdownMenuItem(text = { Text(order.label) }, onClick = {
                                    heapOrder = order
                                    heapSortMenu = false
                                })
                            }
                        }
                    }
                    if (visible.isEmpty() && rows.isNotEmpty()) Text("No matching object types.")
                }
                items(visible, key = { "profile-row:$scopeIndex:$it" }) { index ->
                    val row = rows[index]
                    val frame = row.optJSONObject("frame") ?: return@items
                    val target = remember(selected, frame) { profileSource(selected, frame) }
                    Column(Modifier.padding(vertical = 4.dp)) {
                        Text(frame.optString("name"))
                        if (selected.optJSONObject("report")?.optString("format") == "dotnet-heapstat") {
                            Text("${row.quantity("self_weight")} ${scope.optString("unit")}")
                            if (selected.optJSONObject("recording")?.optString("name")?.endsWith(".gcdump") == true) {
                                val runId = selected.getString("id")
                                HeapDetailView(engine, runId, frame.getString("name")) { current() && selection == runId }
                            }
                        } else {
                            Text("Self ${row.quantity("self_weight")} · inclusive ${row.quantity("inclusive_weight")}")
                            Text("Samples ${row.quantity("samples")} · calls ${row.quantity("total_calls")}")
                        }
                        if (target != null) TextButton(onClick = {
                            val ticket = ++navigation
                            val ownsReveal = { current() && navigation == ticket }
                            jobs.launch {
                                try {
                                    if (workspace.revealProfileSource(target, ownsReveal)) close()
                                    else if (ownsReveal()) reportNotice = "Source changed or is unavailable. Refresh before navigating."
                                } catch (cancelled: CancellationException) {
                                    throw cancelled
                                } catch (failure: Exception) {
                                    if (ownsReveal()) reportNotice = failure.message ?: "Could not open the source."
                                }
                            }
                        }) { Text("${target.path}:${target.line}") }
                        else (row.opt("member_query") as? String)?.let { member ->
                            TextButton(onClick = { if (current()) workspace.searchPerformanceMember(request, member) }) {
                                Text("Search workspace for $member")
                            }
                        }
                    }
                }
            }
        } }
    }, confirmButton = { TextButton(onClick = close) { Text("Close") } },
        dismissButton = { TextButton(onClick = { navigation++; report = null; refresh++ }) { Text("Refresh") } })
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/PerformanceProfilesView.kt"><ui:paste select="#android-performance-reader"/></ui:file>
A focused native test uses the same mapping and reveal functions with a
retained editor. The opt-in real-engine witness uses an isolated .NET 10
`App.csproj` workload and `HICKORY_ANDROID_PROFILE_ORIGIN` to verify discovery,
Release capture, literal arguments, measured symbols and retained history.
The Node project witness opens the Files action for a discovered manifest, uses
its provider to profile a compiled entry under `dist`, and follows the
result back to its authored TypeScript block. It also refuses an unsaved
manifest and an edited authoring draft. The comparison witness imports two owned recordings with distinct scope
names and functions. It checks a signed delta, paging, and missing costs.
The long workload signals when it has sampled work. Stopping it through the
Android client must preserve that trace as a partial run.
The editor witness verifies that the authored line wins over the generated
frame line, and that an edited draft or retired request cannot reuse it.

<ui:copy id="android-performance-reader-witness">
package com.hickorydocs.simple

import kotlinx.coroutines.*
import org.json.JSONArray
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class PerformanceProfilesTest {
    @Test fun processCaptureUsesObservedPidAndStartTime() = runBlocking {
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val requests = java.util.concurrent.ConcurrentLinkedQueue<JSONObject>()
        val id = "9".repeat(32)
        server.createContext("/api/performance") { exchange ->
            val body = JSONObject(exchange.requestBody.bufferedReader().use { it.readText() })
            requests.add(body)
            val response = when (body.getString("action")) {
                "attach-providers" -> """{"providers":[{"language":"java","label":"Java","profiles":[
                    {"id":"cpu","label":"CPU samples","missing_tools":["jcmd"]},
                    {"id":"allocation","label":"Allocation samples","missing_tools":[]}]}]}"""
                "attach-targets" -> """{"available":true,"processes":[{"pid":42,"name":"java","start_time":"observed-start"}]}"""
                "attach" -> """{"id":"$id","status":"running"}"""
                "stop" -> """{"id":"$id","status":"stopping"}"""
                else -> error("Unexpected profiling request $body")
            }.toByteArray()
            exchange.sendResponseHeaders(200, response.size.toLong())
            exchange.responseBody.use { it.write(response) }
        }
        server.start()
        try {
            val engine = Engine("http://127.0.0.1:${server.address.port}")
            val runtime = engine.processProfilerRuntimes().single()
            val (unavailable, available) = runtime.profiles
            val process = engine.profileProcesses(runtime.language).single()
            assertEquals(listOf("jcmd"), unavailable.missingTools)
            assertTrue(runCatching { runtime.request(unavailable, process) }.isFailure)
            assertEquals(id, engine.startPerformanceCapture(runtime.request(available, process)))
            engine.stopPerformanceCapture(id)
            val (_, discover, attach, stop) = requests.toList()
            assertEquals("java", discover.getString("language"))
            assertEquals("allocation", attach.getString("profile"))
            val target = attach.getJSONObject("process")
            assertEquals("java", target.getString("language"))
            assertEquals(42L, target.getLong("pid"))
            assertEquals("observed-start", target.getString("start_time"))
            assertEquals(id, stop.getString("id"))
        } finally {
            server.stop(0)
        }
    }

    @Test fun serviceCaptureUsesProviderRecipeAndStopsTheReturnedRun() = runBlocking {
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val requests = java.util.concurrent.ConcurrentLinkedQueue<JSONObject>()
        val id = "8".repeat(32)
        server.createContext("/api/performance") { exchange ->
            val body = JSONObject(exchange.requestBody.bufferedReader().use { it.readText() })
            requests.add(body)
            val response = when (body.getString("action")) {
                "endpoint-providers" -> """{"providers":[{"language":"go","label":"Go pprof","profiles":[
                    {"id":"mutex","label":"Mutex contention","timed":true},
                    {"id":"heap","label":"Heap snapshot","timed":false}]}]}"""
                "endpoint-start" -> """{"id":"$id","status":"running"}"""
                "stop" -> """{"id":"$id","status":"stopping"}"""
                else -> error("Unexpected profiling request $body")
            }.toByteArray()
            exchange.sendResponseHeaders(200, response.size.toLong())
            exchange.responseBody.use { it.write(response) }
        }
        server.start()
        try {
            val engine = Engine("http://127.0.0.1:${server.address.port}")
            val (timed, snapshot) = engine.serviceProfilerOptions()
            assertEquals("Mutex contention", timed.label)
            val address = "http://127.0.0.1:6060"
            assertFalse(snapshot.request(address, null).has("seconds"))
            assertTrue(runCatching { timed.request(address, 31) }.isFailure)
            assertEquals(id, engine.startPerformanceCapture(timed.request(address, 7)))
            engine.stopPerformanceCapture(id)
            val (_, capture, stop) = requests.toList()
            assertEquals("go", capture.getString("language"))
            assertEquals("mutex", capture.getString("profile"))
            assertEquals(address, capture.getString("url"))
            assertEquals(7, capture.getInt("seconds"))
            assertEquals(id, stop.getString("id"))
            val sample = JSONObject("""{"environment":{"preferred_scope":1},"report":{"threads":[{},{}]}}""")
            assertEquals(1, preferredProfileScope(sample))
            assertEquals(0, preferredProfileScope(JSONObject()))
        } finally {
            server.stop(0)
        }
    }

    @Test fun runsDiscoveredCSharpProfileThroughRealEngine() = runBlocking {
        val origin = System.getenv("HICKORY_ANDROID_PROFILE_ORIGIN")
        org.junit.Assume.assumeNotNull(origin)
        val engine = Engine(origin!!)
        val option = engine.nativeProfilerOptions("App.csproj").single()
        assertEquals(".NET sampling: App.csproj", option.label)
        assertTrue(option.acceptsArguments)
        assertTrue("Release" in option.configurations)
        val id = engine.startPerformanceCapture(option.request("App.csproj", "Release", "--scenario\nheavy {run}"))
        val request = JSONObject().put("action", "get").put("id", id)
        val result = kotlinx.coroutines.withTimeout(60000) {
            var report = engine.request("POST", "/api/performance", request)
            while (report.getString("status") == "running") {
                kotlinx.coroutines.delay(100)
                report = engine.request("POST", "/api/performance", request)
            }
            report
        }
        assertEquals(result.toString(), "completed", result.getString("status"))
        assertEquals("current", result.getString("source_state"))
        val argv = result.getJSONObject("environment").getJSONObject("launch").getJSONArray("argv")
        assertEquals("--scenario", argv.getString(argv.length() - 2))
        assertEquals("heavy {run}", argv.getString(argv.length() - 1))
        assertTrue(argv.getString(argv.length() - 3).endsWith("/bin/Release/net10.0/App.dll"))
        val scopes = result.getJSONObject("report").getJSONArray("threads")
        val hot = (0 until scopes.length()).asSequence().flatMap { index ->
            val rows = scopes.getJSONObject(index).getJSONArray("rows")
            (0 until rows.length()).asSequence().map(rows::getJSONObject)
        }.first { it.getJSONObject("frame").getString("name").contains("App.Hot") }
        val query = hot.getString("member_query")
        assertEquals("Hot", query)
        assertNull(profileSource(result, hot.getJSONObject("frame")))
        val workspace = Workspace(this)
        workspace.engine = engine
        val file = FileNode("Workload.md", "Workload.md", false, emptyList(), null, null)
        val buffer = DocumentBuffer(file, FileText("# Workload\n", "saved"))
        workspace.buffers[file.path] = buffer
        workspace.show(sourceTab(file.path))
        assertTrue(workspace.openPerformanceProfiles())
        val owner = requireNotNull(workspace.performanceRequest)
        workspace.searchPerformanceMember(owner, query)
        assertEquals("Hot", workspace.profileMemberSearch?.name)
        assertTrue(workspace.showEverywhere)
        assertNull(workspace.performanceRequest)
        assertSame(buffer, workspace.currentBuffer)
        val history = engine.request("POST", "/api/performance", JSONObject().put("action", "list"))
            .getJSONArray("runs")
        assertTrue((0 until history.length()).any { history.getJSONObject(it).getString("id") == id })

        val workspacePath = System.getenv("HICKORY_ANDROID_PROFILE_WORKSPACE")
            ?: error("A disposable workload directory is required for the stop witness")
        val stoppedId = engine.startPerformanceCapture(
            option.request("App.csproj", "Release", "--scenario\nstop {run}"))
        val ready = java.io.File(workspacePath, ".hick-cache/profile-workload-ready")
        kotlinx.coroutines.withTimeout(30000) {
            while (!ready.isFile) kotlinx.coroutines.delay(50)
        }
        engine.stopPerformanceCapture(stoppedId)
        val stopRequest = JSONObject().put("action", "get").put("id", stoppedId)
        val partial = kotlinx.coroutines.withTimeout(30000) {
            var report = engine.request("POST", "/api/performance", stopRequest)
            while (report.getString("status") == "running") {
                kotlinx.coroutines.delay(100)
                report = engine.request("POST", "/api/performance", stopRequest)
            }
            report
        }
        assertEquals(partial.toString(), "partial", partial.getString("status"))
        assertTrue(partial.getJSONObject("environment").getBoolean("stop_requested"))
        assertTrue(partial.getJSONObject("report").getJSONArray("threads").length() > 0)
        assertEquals("current", partial.getString("source_state"))
    }

    @Test fun comparesRetainedScopesThroughRealEngine() = runBlocking {
        val origin = System.getenv("HICKORY_ANDROID_PROFILE_ORIGIN")
        org.junit.Assume.assumeNotNull(origin)
        val engine = Engine(origin!!)
        val root = java.io.File(System.getenv("HICKORY_ANDROID_PROFILE_WORKSPACE")
            ?: error("A disposable workload directory is required for comparison"))
        val hashes = JSONObject()
        listOf("App.csproj", "Program.cs", "Workload.md").forEach { name ->
            hashes.put(name, debugHash(root.resolve(name).readText()))
        }
        suspend fun saved(scope: String, hotCost: Double, extra: String): String {
            fun measurement(name: String, cost: Double) = JSONObject()
                .put("name", name).put("file", "Program.cs").put("line", 1)
                .put("self_seconds", cost).put("cumulative_seconds", cost)
                .put("total_calls", 1).put("primitive_calls", 1)
            val raw = JSONObject().put("elapsed_seconds", 2).put("scope", scope)
                .put("functions", JSONArray().put(measurement("hot", hotCost)).put(measurement(extra, 0.2)))
            val identity = JSONObject().put("collector", "comparison-fixture").put("version", "1")
                .put("scope", "").put("configuration", "same workload").put("source_hashes", hashes)
            return engine.request("POST", "/api/performance", JSONObject()
                .put("action", "import").put("format", "cprofile-json")
                .put("raw", raw.toString()).put("identity", identity)).getString("id")
        }
        val first = ProfileScopeChoice(saved("original thread", 0.75, "removed"), 0, "original thread")
        val second = ProfileScopeChoice(saved("different thread label", 0.25, "added"), 0, "different thread label")
        val comparison = engine.compareProfileScopes(first, second, limit = 1)
        assertTrue(comparison.getBoolean("same_sources"))
        assertEquals(3, comparison.getInt("total"))
        val largest = comparison.getJSONArray("rows").getJSONObject(0)
        assertEquals("hot", largest.getJSONObject("frame").getString("name"))
        assertEquals(-0.5, largest.getDouble("self_delta"), 0.0001)
        val remaining = engine.compareProfileScopes(first, second, offset = comparison.getInt("next"))
            .getJSONArray("rows")
        assertEquals(2, remaining.length())
        val filtered = engine.compareProfileScopes(first, second, filter = " REMOVED ")
        assertEquals(1, filtered.getInt("total"))
        assertEquals("removed", filtered.getJSONArray("rows").getJSONObject(0).getJSONObject("frame").getString("name"))
        for (index in 0 until remaining.length()) {
            val row = remaining.getJSONObject(index)
            assertTrue(row.isNull("self_delta"))
            assertTrue(row.isNull("left") xor row.isNull("right"))
        }
    }

    @Test fun filtersAndSortsHeapRowsWithoutChangingTheirIdentity() {
        fun row(name: String, weight: Int) = JSONObject().put("frame", JSONObject().put("name", name))
            .put("self_weight", weight)
        val rows = listOf(row("Z.Buffer", 100), row("SomethingElse", 10), row("A.Buffer", 3))
        assertEquals(listOf(0, 2), heapRowIndices(rows, " BUFFER ", HeapOrder.Largest))
        assertEquals(listOf(2, 0), heapRowIndices(rows, "buffer", HeapOrder.Smallest))
        assertEquals(listOf(2, 1, 0), heapRowIndices(rows, "", HeapOrder.Name))
        assertTrue(heapRowIndices(rows, "absent", HeapOrder.Name).isEmpty())
    }

    @Test(timeout = 90000) fun inspectsRecordedManagedHeapThroughRealEngine() = runBlocking {
        val origin = System.getenv("HICKORY_ANDROID_HEAP_ORIGIN")
        val run = System.getenv("HICKORY_ANDROID_HEAP_RUN")
        val type = System.getenv("HICKORY_ANDROID_HEAP_TYPE")
        org.junit.Assume.assumeNotNull(origin, run, type)
        val engine = Engine(origin!!)
        val paths = engine.heapDetail(run!!, type!!, HeapDetail.Paths).getJSONArray("paths")
        assertTrue(paths.length() > 0)
        assertEquals(type, paths.getJSONArray(0).let { it.getString(it.length() - 1) })
        val retained = engine.heapDetail(run, type, HeapDetail.Retained)
        assertTrue(retained.getLong("instances") > 0)
        assertTrue(retained.getLong("retained_bytes") > retained.getLong("shallow_bytes"))
    }

    @Test(timeout = 90000) fun opensDiscoveredNodeManifestAndRevealsMappedTypeScript() = runBlocking {
        val origin = System.getenv("HICKORY_ANDROID_NODE_PROFILE_ORIGIN")
        org.junit.Assume.assumeNotNull(origin)
        val engine = Engine(origin!!)
        val background = CoroutineScope(SupervisorJob() + Dispatchers.Unconfined)
        val workspace = Workspace(background)
        try {
            workspace.engine = engine
            workspace.rootFiles = engine.files().second
            val project = workspace.rootFiles.single { it.path == "package.json" }
            assertTrue(project.projectProfile)
            assertTrue(project.projectPackages)
            val source = workspace.rootFiles.single { it.path == "Workload.md" }
            val buffer = workspace.loadBuffer(source)
            workspace.show(sourceTab(source.path))
            assertTrue(workspace.openPerformanceProfiles(project))
            val panel = workspace.performanceRequest ?: error("Profile form was not opened")
            assertEquals(project.path, panel.project)
            assertSame(buffer, workspace.currentBuffer)
            val path = panel.project ?: error("Profile form lost its project")
            val option = engine.nativeProfilerOptions(path).single()
            assertEquals("Node.js CPU sampling: package.json", option.label)
            val id = engine.startPerformanceCapture(option.request(path, null, "heavy {run}"))
            val request = JSONObject().put("action", "get").put("id", id)
            val run = kotlinx.coroutines.withTimeout(30000) {
                var result = engine.request("POST", "/api/performance", request)
                while (result.getString("status") == "running") {
                    kotlinx.coroutines.delay(100)
                    result = engine.request("POST", "/api/performance", request)
                }
                result
            }
            assertEquals("completed", run.getString("status"))
            assertEquals("current", run.getString("source_state"))
            val thread = run.getJSONObject("report").getJSONArray("threads").getJSONObject(0)
            val rows = thread.getJSONArray("rows")
            val frame = (0 until rows.length()).map { rows.getJSONObject(it).getJSONObject("frame") }
                .first { it.getString("name") == "hot" && it.optString("file").endsWith(".ts") }
            val rowTarget = profileSource(run, frame) ?: error("No captured TypeScript source")
            val tree = engine.readProfileCallTree(ProfileScopeChoice(id, 0, thread.getString("name")))
            val hot = tree.children(null).asSequence().flatMap { root ->
                val pending = ArrayDeque<ProfileCallNode>()
                pending.add(root)
                sequence {
                    while (pending.isNotEmpty()) {
                        val node = pending.removeFirst()
                        yield(node)
                        pending.addAll(tree.children(node.index))
                    }
                }
            }.first { it.name == "hot" && it.source != null }
            val target = capturedProfileSource(run, requireNotNull(hot.source)) ?: error("No verified call-tree source")
            assertEquals(rowTarget, target)
            assertEquals(source.path, target.path)
            val editor = buffer.state
            val original = buffer.text
            assertTrue(workspace.revealProfileSource(target) { workspace.performanceRequest === panel })
            assertEquals(original.indexOf("function hot"), editor.selection.start)
            buffer.applySourceEdits(listOf(NativeSourceEdit(0, 0, "# Draft\n")), original)
            val selection = buffer.state.selection
            assertFalse(workspace.revealProfileSource(target) { workspace.performanceRequest === panel })
            assertEquals(selection, editor.selection)
            assertSame(editor, buffer.state)

            val manifest = workspace.loadBuffer(project)
            manifest.applySourceEdits(listOf(NativeSourceEdit(0, 0, " ")), manifest.text)
            workspace.performanceRequest = null
            assertFalse(workspace.openPerformanceProfiles(project))
            assertNull(workspace.performanceRequest)
            assertEquals("Save this project before profiling.", workspace.status)
        } finally {
            workspace.buffers.values.forEach { it.language?.close() }
            workspace.sourceTestIndex?.stop()
            background.cancel()
        }
    }

    @Test fun readsCallerSpecificPathsThroughRealEngine() = runBlocking {
        val origin = System.getenv("HICKORY_ANDROID_CALL_TREE_ORIGIN")
        org.junit.Assume.assumeNotNull(origin)
        val engine = Engine(origin!!)
        val raw = """{
            "shared":{"frames":[{"name":"first"},{"name":"second"},{"name":"hot"}]},
            "profiles":[{"type":"sampled","name":"sampled","unit":"seconds","startValue":0,"endValue":12,
            "samples":[[0,2,2],[0,2],[1,2]],"weights":[2,3,7]}]
        }"""
        val imported = engine.request("POST", "/api/performance", JSONObject()
            .put("action", "import").put("format", "speedscope").put("raw", raw))
        assertTrue(imported.getBoolean("call_tree_available"))
        val id = imported.getString("id")
        val tree = engine.readProfileCallTree(ProfileScopeChoice(id, 0, "sampled"))
        val callers = tree.children(null)
        assertEquals(listOf("second", "first"), callers.map { it.name })
        val second = tree.children(callers[0].index).single()
        val first = tree.children(callers[1].index).single()
        assertEquals("seconds", tree.unit)
        assertFalse(tree.truncated)
        assertEquals("hot", second.name)
        assertEquals(7.0, second.selfWeight, 0.0)
        assertEquals("hot", first.name)
        assertEquals(3.0, first.selfWeight, 0.0)
        assertEquals(5.0, first.inclusiveWeight, 0.0)
        assertEquals(2.0, tree.children(first.index).single().selfWeight, 0.0)
        val firefox = """{"threads":[{"name":"allocations","tid":8,"stringArray":["caller","hot"],
            "funcTable":{"name":[0,1]},"frameTable":{"func":[0,1]},
            "stackTable":{"frame":[0,1],"prefix":[null,0]},
            "samples":{"stack":[0,1,null],"weightType":"bytes","weight":[1024,2048,512]}}]}"""
        val processed = engine.request("POST", "/api/performance", JSONObject()
            .put("action", "import").put("format", "firefox").put("raw", firefox))
        assertTrue(processed.getBoolean("call_tree_available"))
        val allocations = engine.readProfileCallTree(ProfileScopeChoice(processed.getString("id"), 0, "allocations"))
        assertEquals("bytes", allocations.unit)
        val caller = allocations.children(null).single()
        assertEquals(3072.0, caller.inclusiveWeight, 0.0)
        assertEquals(2048.0, allocations.children(caller.index).single().selfWeight, 0.0)
    }

    @Test fun mappedProfileRevealsOnlyMatchingAuthorText() = runBlocking {
        val workspace = Workspace(this)
        val text = "# Workload\nfun hot() = 1\n"
        val file = FileNode("Workload.md", "Workload.md", false, emptyList(), null, null)
        val buffer = DocumentBuffer(file, FileText(text, debugHash(text)))
        workspace.buffers[file.path] = buffer
        workspace.show(sourceTab(file.path))
        val frame = JSONObject().put("file", "app.kt").put("line", 1)
        val mapping = JSONObject().put("path", file.path).put("line", 2)
        val run = JSONObject()
            .put("source_state", "current")
            .put("identity", JSONObject().put("source_hashes", JSONObject().put(file.path, debugHash(text))))
            .put("sources", JSONObject().put(file.path, text))
            .put("mappings", JSONObject().put("app.kt", JSONObject().put("1", mapping)))
        val target = profileSource(run, frame) ?: error("Expected a mapped author line")
        assertEquals(ProfileSource(file.path, 2, text), target)

        val state = buffer.state
        assertTrue(workspace.revealProfileSource(target) { true })
        assertEquals(text.indexOf("fun hot"), buffer.state.selection.start)
        buffer.applySourceEdits(listOf(NativeSourceEdit(0, 0, "# Draft\n")), text)
        val draft = buffer.text
        val selection = buffer.state.selection
        assertFalse(workspace.revealProfileSource(target) { true })
        assertFalse(workspace.revealProfileSource(target.copy(text = draft)) { false })
        assertEquals(draft, buffer.text)
        assertEquals(selection, buffer.state.selection)
        assertSame(state, buffer.state)

        run.put("source_state", "historical")
        assertNull(profileSource(run, frame))
        run.put("source_state", "current")
        mapping.put("line", 2.5)
        assertNull(profileSource(run, frame))
    }
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/PerformanceProfilesTest.kt"><ui:paste select="#android-performance-reader-witness"/></ui:file>
</ui:doc>
