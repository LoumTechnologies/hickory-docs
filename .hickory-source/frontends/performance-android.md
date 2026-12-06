<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Inspect retained performance profiles on Android

View and Search Everywhere open a native floating reader over the current
editor. History and report selection read independently from the connected
engine. Keep the original scope labels and units, and leave missing call
counts unavailable. Closing or switching workspaces retires the reads.

The engine binds captured frame coordinates to source. Prefer its authoring
mapping when present. Check the captured text and the editor revision before
using a line, and keep the reader open when source has changed.

<ui:copy id="android-performance-reader">
package com.hickorydocs.simple

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.CancellationException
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

@Composable
internal fun PerformanceProfilesView(workspace: Workspace, engine: Engine, close: () -> Unit) {
    val jobs = rememberCoroutineScope()
    var history by remember(engine) { mutableStateOf<List<JSONObject>>(emptyList()) }
    var selection by remember(engine) { mutableStateOf<String?>(null) }
    var report by remember(engine) { mutableStateOf<JSONObject?>(null) }
    var scopeIndex by remember(engine) { mutableIntStateOf(0) }
    var refresh by remember(engine) { mutableIntStateOf(0) }
    var historyNotice by remember(engine) { mutableStateOf("Reading profiles…") }
    var reportNotice by remember(engine) { mutableStateOf("") }
    var navigation by remember(engine) { mutableIntStateOf(0) }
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
            val result = engine.request("POST", "/api/performance", request)
            if (current() && selection == id) {
                check(result.optString("id") == id) { "The engine returned a different profile." }
                report = result
                scopeIndex = 0
                reportNotice = ""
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
    AlertDialog(onDismissRequest = close, title = { Text("Performance profiles") }, text = {
        key(selection) { LazyColumn(Modifier.fillMaxWidth().heightIn(max = 480.dp)) {
            if (selection == null) {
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
                        selected.optString("error").takeUnless { it.isBlank() || it == "null" }?.let { Text(it) }
                    }
                }
            }
            if (reportNotice.isNotEmpty()) item { Text(reportNotice) }
            if (selected != null && scopes.isEmpty()) item { Text("No measured scopes in this profile.") }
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
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/PerformanceProfilesView.kt"><ui:paste select="#android-performance-reader"/></ui:file>
A focused native test uses the same mapping and reveal functions with a
retained editor. It verifies that the authored line wins over the generated
frame line, and that an edited draft or retired request cannot reuse it.

<ui:copy id="android-performance-reader-witness">
package com.hickorydocs.simple

import kotlinx.coroutines.runBlocking
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class PerformanceProfilesTest {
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
