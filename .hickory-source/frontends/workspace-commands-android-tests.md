<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Recheck commands after context changes

For maintainers changing workspace services independently of the editor renderer.

A search result may outlive the workspace state that enabled it. Resolve Save once, change the state and invoke that retained command: it must refuse while saving, read-only or without an editor, then use current eligibility when valid again. Unknown requirements and missing adapters must not become enabled. Native witnesses load the same bundled descriptors as production, catching packaging failures without opening a window. The Android line case dispatches the
same bundled menu commands through a Compose text state. It checks the
backward selection, history, mixed separators and no write for generated
source. The selection witness holds a parser response while the user moves
the caret and checks the resulting state after the request returns. The
pairing cases use the bundled language rules and check the exact replacement,
directed selection and one-shot typing attribution.

Check that occurrence commands stay beside local Find and can navigate a
read-only editor, but no longer dispatch after its context loses the editor.

<ui:copy id="simple-workspace-commands-android-tests">
package com.hickorydocs.simple
import org.junit.Assert.*
import org.junit.Test
import androidx.compose.ui.text.TextRange
import java.net.InetSocketAddress
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicReference
import com.sun.net.httpserver.HttpServer
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.joinAll
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import org.json.JSONObject
class WorkspaceCommandsTest {
    @Test fun occurrenceCommandsStayBesideLocalFindAndAllowReadOnlySource() {
        val bundled = commandDescriptors(checkNotNull(javaClass.classLoader?.getResourceAsStream("commands.json"))
            .bufferedReader().use { it.readText() })
        val edit = androidEditorCommandDescriptors(bundled).filter { it.group == "Edit" }
        val ids = listOf("editor.nextOccurrence", "editor.previousOccurrence")
        val find = edit.indexOfFirst { it.id == "edit.find" }
        assertTrue(find >= 0)
        assertEquals(ids, edit.drop(find + 1).take(2).map { it.id })
        var context = CommandContext(true, false, false, false, false, false, true, 1)
        val moves = mutableListOf<String>()
        val commands = workspaceCommands({ context }, ids.associateWith { id -> { moves.add(id); Unit } }, edit)
            .filter { it.id in ids }
        commands.forEach {
            assertNull(it.reason)
            it.run()
        }
        context = context.copy(editor = false)
        commands.forEach { it.run() }
        assertEquals(ids, moves)
    }

    @Test fun bundledCommandsRecheckContext() {
        val descriptors=commandDescriptors(javaClass.classLoader!!.getResourceAsStream("commands.json")!!.bufferedReader().use {it.readText()});assertTrue(descriptors.isNotEmpty())
        var context=CommandContext(true,true,true,false,false,false,true,1);var called=0
        val commands=workspaceCommands({context},mapOf("file.save" to {called++;Unit}),descriptors);val save=commands.first {it.id=="file.save"};assertNull(save.reason)
        context=context.copy(saving=true);save.run();context=context.copy(saving=false,writable=false);save.run();context=context.copy(writable=true,editor=false);save.run();assertEquals(0,called)
        context=context.copy(editor=true);save.run();assertEquals(1,called);assertNotNull(commands.first {it.id=="file.open"}.reason)
        assertNotNull(commandReason("unknown",context));assertNotNull(commandReason("back",context));assertNotNull(commandReason("multi",context))
    }
}
class AndroidPairInputTest {
    private val rules = SimpleEnterRules(checkNotNull(javaClass.classLoader?.getResourceAsStream("enter-rules.json"))
        .bufferedReader().use { it.readText() })

    @Test fun nestedCodePairsKeepDirectedSelectionsAndSkipMatchingClosers() {
        val source = "Notes 🧪\r\n<hickory:file path=\"calc.py\">\r\ncall(item)\r\n</hickory:file>\r\n"
        val pairs = AndroidSourcePairs()
        val start = source.indexOf("item")
        val selected = TextRange(start + 4, start)
        val wrap = checkNotNull(pairs.prepare(source, "notes.md", selected, NativeSourceEdit(start, start + 4, "["), rules))
        assertEquals(NativeSourceEdit(start, start + 4, "[item]"), wrap.edit)
        assertEquals(TextRange(start + 5, start + 1), wrap.selection)
        val wrapped = source.replaceRange(start, start + 4, "[item]") + "A later edit\r\n"
        val skip = checkNotNull(pairs.prepare(wrapped, "notes.md", TextRange(start + 5),
            NativeSourceEdit(start + 5, start + 5, "]"), rules))
        assertNull(skip.edit)
        assertEquals(TextRange(start + 6), skip.selection)
        assertNull(pairs.prepare(wrapped, "notes.md", TextRange(start + 5), NativeSourceEdit(start + 5, start + 5, "]"), rules))
    }

    @Test fun onlyEmptyTrackedPairsDeleteTogetherAndEscapedQuotesStayLiteral() {
        val source = "call"
        val path = "calc.py"
        val pairs = AndroidSourcePairs()
        val open = NativeSourceEdit(4, 4, "(")
        assertEquals(NativeSourceEdit(4, 4, "()"), pairs.prepare(source, path, TextRange(4), open, rules)?.edit)
        val backspace = NativeSourceEdit(4, 5, "")
        assertNull(pairs.prepare("name()", path, TextRange(5), backspace, rules))
        assertNotNull(pairs.prepare(source, path, TextRange(4), open, rules))
        val removed = checkNotNull(pairs.prepare("call()", path, TextRange(5), backspace, rules))
        assertEquals(NativeSourceEdit(4, 6, ""), removed.edit)
        assertEquals(TextRange(4), removed.selection)

        assertNotNull(pairs.prepare("", path, TextRange(0), NativeSourceEdit(0, 0, "\""), rules))
        assertNull(pairs.prepare("\"\"", path, TextRange(1), NativeSourceEdit(1, 1, "\\"), rules))
        assertNull(pairs.prepare("\"\\\"", path, TextRange(2), NativeSourceEdit(2, 2, "\""), rules))
        val skipped = checkNotNull(pairs.prepare("\"\\\"\"", path, TextRange(3), NativeSourceEdit(3, 3, "\""), rules))
        assertNull(skipped.edit)
        assertEquals(TextRange(4), skipped.selection)
    }

    @Test fun pairingDeclinesProseCommentsRustApostrophesAndSplitCrLf() {
        for ((path, source) in listOf("notes.md" to "Notes", "calc.py" to "x = 0 # note", "style.css" to "/* note")) {
            val at = source.length
            assertNull(AndroidSourcePairs().prepare(source, path, TextRange(at), NativeSourceEdit(at, at, "("), rules))
        }
        val pairs = AndroidSourcePairs()
        assertNull(pairs.prepare("", "main.rs", TextRange(0), NativeSourceEdit(0, 0, "'"), rules))
        val source = "```python\r\ncall\r\n```\r\n"
        val split = source.indexOf('\n')
        assertNull(pairs.prepare(source, "notes.md", TextRange(split), NativeSourceEdit(split, split, "("), rules))
        val across = TextRange(source.indexOf("call"), source.lastIndexOf("```"))
        assertNull(pairs.prepare(source, "notes.md", across, NativeSourceEdit(across.min, across.max, "("), rules))
    }

    @Test fun typingOfferBindsNativeEditToOneRevisionAndSelection() {
        val input = AndroidPairInput()
        val selected = TextRange(6, 2)
        val key = AndroidPairKey.Insert("[")
        input.offer(selected, 3, key)
        assertNull(input.take(TextRange(2, 6), 3))
        input.offer(selected, 3, key)
        assertNull(input.take(selected, 4))
        val retired = input.offer(selected, 4, key)
        input.offer(selected, 4, key)
        input.retire(retired)
        val accepted = checkNotNull(input.take(selected, 4))
        assertTrue(accepted.matches(selected, NativeSourceEdit(2, 6, "[")))
        assertFalse(accepted.matches(selected, NativeSourceEdit(2, 6, "[]")))
        assertFalse(accepted.matches(selected, NativeSourceEdit(2, 5, "[")))
        assertNull(input.take(selected, 4))
    }
}

class AndroidLineCommandTest {
    @Test fun selectionCommandsRequestTheDraftAndPreserveBackwardSelection() = verifySelectionCommands(composer = false)

    @Test fun agentComposerSelectionCommandsUseDraftSyntax() = verifySelectionCommands(composer = true)

    private fun verifySelectionCommands(composer: Boolean): Unit = runBlocking {
        val code = "note = '🧪'; total = combine(alpha, beta)\r\n"
        val source = if (composer) "# Draft 🧪\r\n\r\n```python\r\n" + code + "```\r\n" else code
        val start = source.indexOf("alpha")
        val alpha = TextRange(start + 5, start)
        val arguments = TextRange(source.indexOf(')') + 1, source.indexOf('('))
        val listener = HttpServer.create(InetSocketAddress("127.0.0.1", 0), 0)
        val captured = AtomicReference<JSONObject>()
        val pause = AtomicReference<CountDownLatch>()
        listener.createContext("/api/structure/selection") { exchange ->
            captured.set(JSONObject(exchange.requestBody.bufferedReader().use { it.readText() }))
            pause.get()?.await(5, TimeUnit.SECONDS)
            val node = "{\"from\":${arguments.min},\"to\":${arguments.max}}"
            val reply = (if (captured.get().has("ranges")) "{\"ranges\":[$node,$node]}" else "{\"range\":$node}").toByteArray()
            exchange.sendResponseHeaders(200, reply.size.toLong())
            exchange.responseBody.use { it.write(reply) }
        }
        listener.start()
        try {
            val path = "total.py"
            val workspace = Workspace(this)
            val buffer = if (composer) {
                workspace.openConversation()
                val conversation = checkNotNull(workspace.agentSession(workspace.active))
                conversation.prompt = source
                assertNull(workspace.currentBuffer)
                conversation.draft
            } else DocumentBuffer(FileNode(path, path, false, emptyList(), null, null), FileText(source, "base")).also {
                workspace.buffers[path] = it
                workspace.show(path)
            }
            val dirty = buffer.dirty
            workspace.engine = Engine("http://127.0.0.1:${listener.address.port}")
            val descriptors = commandDescriptors(javaClass.classLoader!!.getResourceAsStream("commands.json")!!.bufferedReader().use { it.readText() })
            fun command(name: String) = workspace.commands(descriptors).single { it.id == "editor." + name }.also { assertNull(it.reason) }
            val state = buffer.state
            state.edit { selection = alpha }
            buffer.foldSource = source
            buffer.foldedLines = setOf(1)
            command("expandSelection").run()
            withTimeout(5000) { while (state.selection != arguments) delay(10) }
            assertEquals(source, captured.get().getString("source"))
            assertEquals(buffer.file.path, captured.get().getString("path"))
            assertEquals(start, captured.get().getInt("from"))
            command("shrinkSelection").run()
            assertEquals(alpha, state.selection)
            assertEquals(setOf(1), buffer.foldedLines)

            val release = CountDownLatch(1)
            captured.set(null)
            pause.set(release)
            command("expandSelection").run()
            withTimeout(5000) { while (captured.get() == null) delay(10) }
            val pending = coroutineContext[Job]!!.children.toList()
            assertTrue(pending.isNotEmpty())
            assertTrue(buffer.selectSourceRange(TextRange(source.indexOf("beta")), source, revealStructure = false))
            assertTrue(buffer.selectSourceRange(alpha, source, revealStructure = false))
            release.countDown()
            withTimeout(5000) { pending.joinAll() }
            assertEquals(alpha, state.selection)

            val beta = source.indexOf("beta")
            val roster = listOf(NativeSourceEdit(alpha.min, alpha.max, ""), NativeSourceEdit(beta, beta + 4, ""))
            assertTrue(buffer.selectMultiple(roster, source, revealStructure = false, primary = alpha))
            command("expandSelection").run()
            withTimeout(5000) { while (state.selection != arguments) delay(10) }
            assertEquals(2, captured.get().getJSONArray("ranges").length())
            assertTrue(buffer.multiRanges.isEmpty())
            command("shrinkSelection").run()
            assertEquals(roster, buffer.multiRanges)
            assertEquals(alpha, state.selection)
            assertEquals(setOf(1), buffer.foldedLines)
            buffer.clearMulti()

            workspace.engine = null
            state.edit { selection = TextRange(start + 2) }
            command("expandSelection").run()
            assertEquals(TextRange(start, start + 5), state.selection)
            command("shrinkSelection").run()
            assertEquals(TextRange(start + 2), state.selection)
            assertSame(state, buffer.state)
            assertEquals(source, buffer.text)
            assertEquals(dirty, buffer.dirty)
            if (composer) assertNotNull(workspace.commands(descriptors).first { it.id == "file.save" }.reason)
        } finally { pause.get()?.countDown(); listener.stop(0) }
    }

    @Test fun lineCommentsUseFencedLanguageAndKeepBackwardSelection() = runBlocking {
        val source = "Notes 🧪\r\n```python\r\n  first()\r\n\r\n  second()\r\n```\r\n"
        val commented = "Notes 🧪\r\n```python\r\n  # first()\r\n\r\n  # second()\r\n```\r\n"
        val workspace = Workspace(this)
        workspace.openConversation()
        val conversation = checkNotNull(workspace.agentSession(workspace.active))
        conversation.prompt = source
        val buffer = conversation.draft
        fun asset(name: String) = checkNotNull(javaClass.classLoader?.getResourceAsStream(name)).bufferedReader().use { it.readText() }
        val descriptors = commandDescriptors(asset("commands.json"))
        val rules = SimpleEnterRules(asset("enter-rules.json"))
        val commands = workspace.commands(descriptors, enterRules = rules)
        val command = commands.single { it.id == "editor.toggleLineComment" }
        assertNull(command.reason)
        assertNotNull(commands.single { it.id == "file.save" }.reason)
        val selected = TextRange(source.lastIndexOf("```"), source.indexOf("first") + 2)
        buffer.state.edit { selection = selected }
        command.run()
        assertEquals(commented, buffer.text)
        assertEquals(TextRange(selected.start + 4, selected.end + 2), buffer.sourceSelection)

        command.run()
        assertEquals(source, buffer.text)
        assertEquals(selected, buffer.sourceSelection)

        val crossing = TextRange(selected.start, source.indexOf("```python"))
        buffer.state.edit { selection = crossing }
        command.run()
        assertEquals(source, buffer.text)
        assertEquals(crossing, buffer.sourceSelection)

        for ((file, text) in listOf("data.json" to "{ \"value\": 1 }", "style.css" to "#probe { color: purple; }")) {
            val drafting = DocumentBuffer(FileNode(file, file, false, emptyList(), null, null), FileText(text, "base"))
            workspace.buffers[file] = drafting
            workspace.show(file)
            command.run()
            assertEquals(text, drafting.text)
        }
    }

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
