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
import kotlinx.coroutines.launch
import org.json.JSONArray
import org.json.JSONObject

internal data class ProfileSource(val path: String, val line: Int, val text: String)

internal fun profileSource(run: JSONObject, frame: JSONObject): ProfileSource? {
    if (run.optString("source_state") != "current" || run.optBoolean("source_changed")) return null
    val file = (frame.opt("file") as? String)?.takeIf { it.isNotBlank() } ?: return null
    val line = profileLine(frame) ?: return null
    val mapping = run.optJSONObject("mappings")?.optJSONObject(file)?.optJSONObject(line.toString())
    val path = if (mapping == null) file else (mapping.opt("path") as? String) ?: return null
    val authorLine = if (mapping == null) line else profileLine(mapping) ?: return null
    val source = run.optJSONObject("sources")?.opt(path) as? String ?: return null
    val hash = run.optJSONObject("identity")?.optJSONObject("source_hashes")?.opt(path) as? String
    if (hash.isNullOrBlank() || authorLine > source.count { it == '\n' } + 1) return null
    return ProfileSource(path, authorLine, source)
}

private fun profileLine(value: JSONObject): Int? {
    val line = value.opt("line") as? Number ?: return null
    return line.toInt().takeIf { it > 0 && it.toDouble() == line.toDouble() }
}

internal suspend fun Workspace.revealProfileSource(target: ProfileSource, current: () -> Boolean): Boolean {
    if (!current()) return false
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
    workspace: Workspace, engine: Engine, current: () -> Boolean, opened: (String) -> Unit,
) {
    val jobs = rememberCoroutineScope()
    var path by remember { mutableStateOf(workspace.currentBuffer?.file?.path ?: ".") }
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
    TextButton(enabled = !busy && path.isNotBlank(), onClick = {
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
    }) { Text("Find project profiles") }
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
        val edited = workspace.buffers[path]?.let { it.dirty || it.saving || it.resourceDeleted } == true
        if (edited) Text("Save this project or file before profiling.")
        TextButton(enabled = !busy && !edited, onClick = {
            perform {
                val buffer = workspace.buffers[path]
                check(buffer == null || (!buffer.dirty && !buffer.saving && !buffer.resourceDeleted)) {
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

@Composable
internal fun PerformanceProfilesView(workspace: Workspace, engine: Engine, close: () -> Unit) {
    val jobs = rememberCoroutineScope()
    var capturing by remember(engine) { mutableStateOf(false) }
    var history by remember(engine) { mutableStateOf<List<JSONObject>>(emptyList()) }
    var selection by remember(engine) { mutableStateOf<String?>(null) }
    var report by remember(engine) { mutableStateOf<JSONObject?>(null) }
    var scopeIndex by remember(engine) { mutableIntStateOf(0) }
    var refresh by remember(engine) { mutableIntStateOf(0) }
    var historyNotice by remember(engine) { mutableStateOf("Reading profiles…") }
    var reportNotice by remember(engine) { mutableStateOf("") }
    var navigation by remember(engine) { mutableIntStateOf(0) }
    var stopping by remember(engine, selection) { mutableStateOf(false) }
    val current = { workspace.showPerformance && workspace.engine === engine }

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
    if (capturing) {
        val back = { capturing = false }
        AlertDialog(onDismissRequest = back, title = { Text("New profile") }, text = {
            Column(Modifier.fillMaxWidth().heightIn(max = 480.dp).verticalScroll(rememberScrollState())) {
                NativeProfileCapture(workspace, engine, { current() && capturing }) { id ->
                    navigation++
                    reportNotice = "Reading selected profile…"
                    selection = id
                    refresh++
                    capturing = false
                }
            }
        }, confirmButton = { TextButton(onClick = back) { Text("Back to profiles") } })
        return
    }
    AlertDialog(onDismissRequest = close, title = { Text("Performance profiles") }, text = {
        key(selection) { LazyColumn(Modifier.fillMaxWidth().heightIn(max = 480.dp)) {
            if (selection == null) {
                item { TextButton(onClick = { capturing = true }) { Text("New profile") } }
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
                    }) { Text("Back to profiles") }
                    if (selected != null) {
                        Text("${selected.optString("status")} · ${selected.optString("source_state")} source")
                        if (selected.optJSONObject("environment")?.optBoolean("stop_requested") == true)
                            Text("Collection stopped early.")
                        selected.optString("error").takeUnless { it.isBlank() || it == "null" }?.let { Text(it) }
                        if (selected.optString("mode") == "native-profile" && selected.optString("status") == "running") {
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
                            }) { Text(if (stopping) "Stopping…" else "Stop collection") }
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
                    Text("Measured weight ${scope.quantity("measured_weight")} · ${scope.quantity("interval_start")}–${scope.quantity("interval_end")} ${scope.optString("interval_unit")}")
                    if (scopes.size > 1) Row {
                        TextButton(enabled = scopeIndex > 0, onClick = { navigation++; scopeIndex-- }) { Text("Previous scope") }
                        TextButton(enabled = scopeIndex < scopes.lastIndex, onClick = { navigation++; scopeIndex++ }) { Text("Next scope") }
                    }
                }
                items(scope.optJSONArray("rows").objects()) { row ->
                    val frame = row.optJSONObject("frame") ?: return@items
                    val target = remember(selected, frame) { profileSource(selected, frame) }
                    Column(Modifier.padding(vertical = 4.dp)) {
                        Text(frame.optString("name"))
                        Text("Self ${row.quantity("self_weight")} · inclusive ${row.quantity("inclusive_weight")}")
                        Text("Samples ${row.quantity("samples")} · calls ${row.quantity("total_calls")}")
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
                    }
                }
            }
        } }
    }, confirmButton = { TextButton(onClick = close) { Text("Close") } },
        dismissButton = { TextButton(onClick = { navigation++; report = null; refresh++ }) { Text("Refresh") } })
}
