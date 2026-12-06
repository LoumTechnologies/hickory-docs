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
