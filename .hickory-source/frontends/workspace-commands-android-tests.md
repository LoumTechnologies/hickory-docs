<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Recheck commands after context changes

For maintainers changing workspace services independently of the editor renderer.

A search result may outlive the workspace state that enabled it. Resolve Save once, change the state and invoke that retained command: it must refuse while saving, read-only or without an editor, then use current eligibility when valid again. Unknown requirements and missing adapters must not become enabled. Native witnesses load the same bundled descriptors as production, catching packaging failures without opening a window. The Android line case dispatches the
same bundled menu commands through a Compose text state. It checks the
backward selection, history, mixed separators and no write for generated
source.

<ui:copy id="simple-workspace-commands-android-tests">
package com.hickorydocs.simple
import org.junit.Assert.*
import org.junit.Test
import androidx.compose.ui.text.TextRange
import kotlinx.coroutines.runBlocking
class WorkspaceCommandsTest {
    @Test fun bundledCommandsRecheckContext() {
        val descriptors=commandDescriptors(javaClass.classLoader!!.getResourceAsStream("commands.json")!!.bufferedReader().use {it.readText()});assertTrue(descriptors.isNotEmpty())
        var context=CommandContext(true,true,true,false,false,false,true,1);var called=0
        val commands=workspaceCommands({context},mapOf("file.save" to {called++;Unit}),descriptors);val save=commands.first {it.id=="file.save"};assertNull(save.reason)
        context=context.copy(saving=true);save.run();context=context.copy(saving=false,writable=false);save.run();context=context.copy(writable=true,editor=false);save.run();assertEquals(0,called)
        context=context.copy(editor=true);save.run();assertEquals(1,called);assertNotNull(commands.first {it.id=="file.open"}.reason)
        assertNotNull(commandReason("unknown",context));assertNotNull(commandReason("back",context));assertNotNull(commandReason("multi",context))
    }
}
class AndroidLineCommandTest {
    @Test fun lineCommandsRetainDraftSelectionAndUndo() = runBlocking {
        val source = "def total():\r\n    value = combine(alpha, beta)\n    return value\r\n# tail 🧪"
        val moved = "def total():\r\n    return value\n    value = combine(alpha, beta)\r\n# tail 🧪"
        val path = "total.py"
        val buffer = DocumentBuffer(FileNode(name = path, path = path, dir = false, children = emptyList(), docID = null, generatedBy = null), FileText(content = source, hash = "base"))
        val workspace = Workspace(this)
        workspace.buffers[path] = buffer
        workspace.show(path)
        assertSame(buffer, workspace.currentBuffer)
        val descriptors = commandDescriptors(javaClass.classLoader!!.getResourceAsStream("commands.json")!!.bufferedReader().use { it.readText() })
        fun command(name: String) = workspace.commands(descriptors).single { it.id == "editor." + name }.also { assertNull(it.reason) }
        val state = buffer.state
        val from = source.indexOf("alpha")
        state.edit { selection = TextRange(from + 5, from) }
        command("moveLinesDown").run()
        val movedFrom = moved.indexOf("alpha")
        assertEquals(moved, buffer.text)
        assertEquals(TextRange(movedFrom + 5, movedFrom), state.selection)
        command("undo").run()
        assertEquals(source, buffer.text)
        command("redo").run()
        assertEquals(moved, buffer.text)

        state.edit { selection = TextRange(moved.indexOf("# tail")) }
        command("duplicateLines").run()
        assertEquals(moved + "\r\n# tail 🧪", buffer.text)
        command("deleteLines").run()
        assertEquals(moved, buffer.text)
        state.edit { selection = TextRange(movedFrom + 5, movedFrom) }
        command("moveLinesUp").run()
        assertEquals(source, buffer.text)
        assertEquals(TextRange(from + 5, from), state.selection)
        assertSame(state, buffer.state)
        assertEquals(source, buffer.base)

        val retained = command("deleteLines")
        buffer.file = buffer.file.copy(generatedBy = "fixture.md")
        retained.run()
        assertEquals(source, buffer.text)
    }
}

class TemplateCommandTest {
 @Test fun menusRecheckCurrentFieldsChoicesAndWriteAvailability(){
  var context=CommandContext(true,true,true,false,false,false,true,1);var called=0
  assertNotNull(commandReason("template",context));context=context.copy(snippet=true);assertNull(commandReason("template",context));assertNotNull(commandReason("templateChoice",context));context=context.copy(snippetChoices=true);assertNull(commandReason("templateChoice",context));context=context.copy(saving=true);assertNotNull(commandReason("templateChoice",context));assertNull(commandReason("template",context));context=context.copy(saving=false)
  val descriptors=commandDescriptors(javaClass.classLoader!!.getResourceAsStream("commands.json")!!.bufferedReader().use{it.readText()});val command=workspaceCommands({context},mapOf("editor.snippetNext" to {called++;Unit}),descriptors).first{it.id=="editor.snippetNext"};assertNull(command.reason);context=context.copy(snippet=false);command.run();assertEquals(0,called)
 }
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/WorkspaceCommandsTest.kt"><ui:paste select="#simple-workspace-commands-android-tests"/></ui:file>
</ui:doc>
