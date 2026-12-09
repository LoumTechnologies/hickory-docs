<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Execute the same layout scenarios on Android

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The Gradle test resource root points at the shared JSON fixture. These witnesses check pane commands without an emulator; gesture and text-input behavior still require device tests.

Opening witnesses serve real loopback HTTP responses and assert the requested endpoint as well as the returned source/hash. This catches a managed document accidentally routed to the intentionally refusing plain-file API.

The first-open witness requests a nested file from a loopback server, then
checks the visible folder siblings, the full workspace index and the open
editor. Repeating the launch on the same ViewModel must preserve the mounted
editor and its draft. A missing request keeps the tree available for recovery.

The provisional startup witness independently holds the Files and guarded
source endpoints. Neither delay may hide the raw text. The first caret belongs
at the start of that text. When the guarded reply arrives, the same editor,
selection and scroll remain mounted. A later refresh maps the selection past
an external prefix and keeps the viewport. If the editor already holds a
draft, refresh keeps its bytes and save guard.

When Files comes first, the guarded request can fail before the independent
UTF-8 response arrives. A second branch serves the bytes immediately without a
save guard. The same source and its guard arrive separately in both native
responses. Both paths must show a read-only editor whose exact state, selection
and scroll survive Refresh. Native text history checks the first permitted
draft, and the fixture records any attempted publication.

The delayed semantic navigation witness changes the originating selection
while a provider destination loads. It checks that the file is cached and the
visible draft, selection and navigation history stay unchanged. Choosing a
current result then reuses the cached file and reveals its exact position.

The named-location witness opens a destination whose identifier grew before
or after the reported name. Its source remains readable and the caret and
history stay put. The same route accepts the exact name after an emoji,
a qualified display label and an explicit source snapshot.

A held file response exercises the same activation calls used by Files and the
tab strip. A newer tab selection preserves its draft, selection, scroll and
redo history. An independent pane can still accept its read in the background
while focus stays on the newer choice.

The recorded-fence witness offers the same code in a user and assistant
message, then checks that each click prepares its own side and exact revision.
It feeds a captured stack to the ordinary debugger controller so a foreign
source cannot reveal a message line. Stepping uses the admitted thread and
frame, while the historical card and current composer stay independent.

The held-send witness checks that the actual engine request carries the
submitted bytes. Before acknowledgment it edits the composer, including an edit
that returns to the same bytes. The later revisions survive. An unchanged
acknowledged revision clears in the same editor, and a refusal retains it.
Each case opens the same parent in a fresh conversation so a successful Send
cannot carry its new selection into the following case.

A retained Run has three different observations: exact side-bound admission,
terminal screen and process exit. The loopback test also holds the admission
until its assistant card changes. The retired reply must not read the terminal
or attach output to either card.

The construction witness distinguishes declared openings from bare patches and
quoted examples. It checks the exact request for each recorded side. A receipt
from another physical workspace and a reply that arrives after dismissal both
leave the current recorded editor and its draft untouched.

The indentation witness checks four spaces, two spaces, literal tabs, whitespace-only fallback and two successive Tab presses after partial indentation. These assertions protect alignment without needing a language server.

The Agent Send witness checks the real HTTP request for an explicit empty reading
scope alongside the host capture. Newer local drafts still survive an older reply.

The native preview can resolve media while the link navigator continues to
see only ordinary links. Inline code contributes neither a media preview nor
a navigation target.

<ui:copy id="simple-de002213e5-0">
// Contract: .hickory-source/frontends/contract.md
package com.hickorydocs.simple

import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test
import kotlinx.coroutines.async
import kotlinx.coroutines.launch
import kotlinx.coroutines.delay
import kotlinx.coroutines.withTimeout

class ParityTest {
    @Test fun packageReadingsKeepReverseLinksInTheRestoreTarget() {
        val wire = JSONObject("""{"workspace_id":"ours","packages":[{"name":"App","requirement":"1","conditions":[]}],
            "restore":{"state":"available","source":"obj/project.assets.json","packages":[
            {"name":"App","version":"1","target":"net9.0","dependencies":[{"name":"Helper","requirement":"2","version":"2"}]},
            {"name":"App","version":"1","target":"net10.0","dependencies":[{"name":"Helper","requirement":"3","version":"3"}]},
            {"name":"Helper","version":"2","target":"net9.0"},{"name":"Helper","version":"3","target":"net10.0"}
        ]}}""")
        val reading = decodeNativePackages(wire, "ours")
        val helper = NativePackageID("net10.0", "Helper", "3", null)
        val parent = reading.requiredBy.getValue(helper).single()
        assertEquals(NativePackageID("net10.0", "App", "1", null), parent)
        assertEquals(helper, reading.restored.getValue(parent).single().resolved)
        assertEquals("App", reading.declared.single().name)
        assertTrue(runCatching { decodeNativePackages(wire, "older") }.isFailure)
    }

    @Test fun projectCreationSendsTheReviewedSpecAndRequiresATerminalReceipt() = kotlinx.coroutines.runBlocking {
        val terminal = "term-" + "d".repeat(32)
        val replyID = java.util.concurrent.atomic.AtomicReference(terminal)
        val requests = java.util.concurrent.LinkedBlockingQueue<Pair<String, JSONObject>>()
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        server.createContext("/api/scaffold") {
            requests.add(it.requestMethod to JSONObject(it.requestBody.bufferedReader().use { body -> body.readText() }))
            val bytes = JSONObject().put("session", JSONObject().put("id", replyID.get())).toString().toByteArray()
            it.sendResponseHeaders(202, bytes.size.toLong())
            it.responseBody.use { output -> output.write(bytes) }
        }
        server.start()
        try {
            val engine = Engine("http://127.0.0.1:${server.address.port}")
            val spec = JSONObject("""{"toolchain":"cargo","template":"new","title":"Rust project",
                "language":"Rust","name":"fixture","output":"fixture","location":"/workspace",
                "image":"rust:1","options":[{"flag":"--lib"}],"init_repository":false,"open":"none"}""")
            assertEquals(terminal, engine.startProjectScaffold(spec))
            val (method, observed) = requests.remove()
            assertEquals("POST", method)
            assertEquals(spec.toString(), observed.toString())
            replyID.set("other")
            assertTrue(runCatching { engine.startProjectScaffold(spec) }.isFailure)
            assertEquals(1, requests.size)
        } finally {
            server.stop(0)
        }
    }

    @Test fun packageRestoreSendsTheInspectedManifestGuard() = kotlinx.coroutines.runBlocking {
        val workspace = "a".repeat(32)
        val hash = "b".repeat(64)
        val terminal = "term-" + "c".repeat(32)
        val manifest = "nested/My App.csproj"
        val requests = java.util.concurrent.LinkedBlockingQueue<JSONObject>()
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        fun respond(exchange: com.sun.net.httpserver.HttpExchange, value: JSONObject) {
            val bytes = value.toString().toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        val inventory = JSONObject().put("workspace_id", workspace).put("manifest_hash", hash)
            .put("can_restore", true).put("can_check_updates", true).put("can_read_updates", true)
            .put("can_edit", true).put("packages", org.json.JSONArray())
        server.createContext("/api/files") {
            respond(it, JSONObject().put("root", "fixture").put("workspace_id", workspace).put("tree", org.json.JSONArray()))
        }
        server.createContext("/api/project-packages") { respond(it, inventory) }
        for (action in NativePackageCommand.entries) {
            server.createContext("/api/project-packages/${action.route}") {
                requests.add(JSONObject(it.requestBody.bufferedReader().use { body -> body.readText() })
                    .put("observed_route", it.requestURI.path))
                respond(it, JSONObject().put("id", terminal))
            }
        }
        val reportWorkspace = java.util.concurrent.atomic.AtomicReference(workspace)
        server.createContext("/api/project-packages/update-report") {
            requests.add(JSONObject(it.requestBody.bufferedReader().use { body -> body.readText() }))
            val row = JSONObject().put("name", "Example.Package").put("resolved", "1.0")
                .put("latest", "2.0").put("target", "net10.0").put("review_name", "example.package")
            respond(it, JSONObject().put("workspace_id", reportWorkspace.get()).put("updates", org.json.JSONArray().put(row)))
        }
        server.start()
        try {
            val engine = Engine("http://127.0.0.1:${server.address.port}")
            engine.files()
            val reading = engine.projectPackages(manifest, workspace)
            assertTrue(runCatching { engine.restoreProjectPackages(manifest, "stale", reading) }.isFailure)
            assertTrue(runCatching {
                engine.restoreProjectPackages(manifest, workspace, reading.copy(restoreHash = null))
            }.isFailure)
            assertTrue(requests.isEmpty())
            assertEquals(terminal, engine.restoreProjectPackages(manifest, workspace, reading))
            val post = requests.remove()
            assertEquals(manifest, post.getString("manifest"))
            assertEquals(workspace, post.getString("workspace_id"))
            assertEquals(hash, post.getString("manifest_hash"))
            assertTrue(runCatching {
                engine.restoreProjectPackages(manifest, workspace, reading.copy(updatesHash = null), NativePackageCommand.CHECK_UPDATES)
            }.isFailure)
            assertTrue(requests.isEmpty())
            assertEquals(terminal, engine.restoreProjectPackages(manifest, workspace, reading, NativePackageCommand.CHECK_UPDATES))
            val update = requests.remove()
            assertEquals("/api/project-packages/check-updates", update.getString("observed_route"))
            assertEquals(manifest, update.getString("manifest"))
            assertEquals(workspace, update.getString("workspace_id"))
            assertEquals(hash, update.getString("manifest_hash"))
            assertTrue(runCatching {
                engine.readPackageUpdates(manifest, workspace, reading.copy(updateReportHash = null))
            }.isFailure)
            assertTrue(requests.isEmpty())
            val report = engine.readPackageUpdates(manifest, workspace, reading)
            assertEquals(listOf(NativePackageUpdate("Example.Package", "1.0", "2.0", "net10.0", "example.package")), report)
            val reportRequest = requests.remove()
            assertEquals(manifest, reportRequest.getString("manifest"))
            assertEquals(workspace, reportRequest.getString("workspace_id"))
            assertEquals(hash, reportRequest.getString("manifest_hash"))
            reportWorkspace.set("stale")
            assertTrue(runCatching { engine.readPackageUpdates(manifest, workspace, reading) }.isFailure)
        } finally {
            server.stop(0)
        }
    }

    @Test fun nextProblemCombinesBuildAndProviderReportsAndSkipsStaleSavedFiles() = kotlinx.coroutines.runBlocking {
        val identity = "a".repeat(32)
        val source = "first\nprovider\nthird\n"
        val otherSource = "other"
        val disk = java.util.concurrent.atomic.AtomicReference(source)
        val files = java.util.concurrent.ConcurrentLinkedQueue<String>()
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        fun reply(exchange: com.sun.net.httpserver.HttpExchange, body: JSONObject) {
            val bytes = body.toString().toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        fun report(path: String, line: Int, text: String) = JSONObject().put("path", path).put("line", line)
            .put("column", 2).put("severity", "error").put("code", "CS0103").put("message", "Compiler error")
            .put("source_hash", debugHash(text))
        listener.createContext("/api/files") { exchange ->
            reply(exchange, JSONObject().put("root", "fixture").put("workspace_id", identity).put("tree", org.json.JSONArray()))
        }
        listener.createContext("/api/project-members/build-diagnostics") { exchange ->
            val rows = org.json.JSONArray().put(report("Source.cs", 1, source))
                .put(report("Source.cs", 3, source)).put(report("Z.cs", 1, otherSource))
            reply(exchange, JSONObject().put("done", true).put("diagnostics", rows))
        }
        listener.createContext("/api/file") { exchange ->
            val path = exchange.requestURI.query.removePrefix("path=")
            files.add(path)
            reply(exchange, JSONObject().put("path", path)
                .put("content", if (path == "Source.cs") disk.get() else otherSource).put("hash", "saved"))
        }
        listener.start()
        val workspace = Workspace(this)
        try {
            val engine = Engine("http://127.0.0.1:${listener.address.port}")
            engine.files()
            workspace.engine = engine
            val primary = FileNode("Source.cs", "Source.cs", false, emptyList(), null, null)
            val other = primary.copy(name = "Z.cs", path = "Z.cs")
            val buffer = DocumentBuffer(primary, FileText(source, "saved"))
            workspace.rootFiles = listOf(primary, other)
            workspace.buffers[primary.path] = buffer
            workspace.buffers[other.path] = DocumentBuffer(other, FileText(otherSource, "saved"))
            val language = NativeLanguage(engine, buffer, this)
            buffer.language = language
            val params = JSONObject("""{"uri":"hick:///Source.cs","version":1,"diagnostics":[
              {"message":"Provider report","severity":2,"range":{"start":{"line":1,"character":1},"end":{"line":1,"character":2}}}
            ]}""")
            language.diagnostics = decodeNativeDiagnostics(params, source, 1)
            language.diagnosticSource = source
            workspace.watchBuild(engine, identity, "App.csproj", "term-" + "b".repeat(32))
            withTimeout(3000) { while (workspace.completedBuildProblems.size != 3) delay(10) }
            workspace.navigateProblem(1)
            assertEquals(SemanticLocation(languageURI("Source.cs"), 0, 1), workspace.currentSemanticLocation())
            workspace.navigateProblem(1)
            assertEquals(SemanticLocation(languageURI("Source.cs"), 1, 1), workspace.currentSemanticLocation())
            workspace.navigateProblem(1)
            assertEquals(SemanticLocation(languageURI("Source.cs"), 2, 1), workspace.currentSemanticLocation())
            workspace.navigateProblem(-1)
            assertEquals(SemanticLocation(languageURI("Source.cs"), 1, 1), workspace.currentSemanticLocation())
            files.clear()
            disk.set(source + "// changed externally")
            workspace.navigateProblem(1)
            assertEquals(SemanticLocation(languageURI("Z.cs"), 0, 1), workspace.currentSemanticLocation())
            assertEquals(listOf("Source.cs", "Z.cs"), files.toList())
            assertEquals(source, buffer.text)
        } finally {
            workspace.buffers.values.forEach { it.language?.close() }
            listener.stop(0)
        }
    }

    @Test fun buildGutterGroupsOnlyProvedLocationsForTheCurrentFile() {
        val source = "first\n😀value"
        val report = NativeBuildDiagnostic("Source.cs", 2, 3, "error", "CS0001", "Example", debugHash(source))
        val warning = report.copy(severity = "warning", code = "CS0002")
        val rows = listOf(report, warning, report.copy(path = "Other.cs"),
            report.copy(sourceHash = null), report.copy(column = 2), report.copy(line = 3))
        assertEquals(mapOf(1 to listOf(report, warning)), buildDiagnosticGutterRows("Source.cs", source, rows))
        assertTrue(buildDiagnosticGutterRows("Source.cs", source + " ", rows).isEmpty())
        val generated = NativeBuildOutput("Generated.cs", 1, 2, debugHash("code"))
        val mapped = report.copy(generatedLocation = generated)
        val gutter = buildDiagnosticGutterRows("Generated.cs", "code", listOf(mapped))
        assertEquals(listOf(mapped), gutter.getValue(0))
        assertEquals(generated.column, mapped.compilerDiagnostic()?.column)
        assertTrue(buildDiagnosticGutterRows("Generated.cs", "changed", listOf(mapped)).isEmpty())
        assertEquals(mapOf(1 to listOf(mapped)), buildDiagnosticGutterRows("Source.cs", source, listOf(mapped)))
    }

    @Test fun buildDiagnosticLocationRequiresExactSavedBytesAndValidPosition() {
        val source = "// header\r\n😀value\r\n"
        val reading = NativeBuildDiagnostic("Source.cs", 2, 3, "error", "CS0103", "Undefined", debugHash(source))
        assertEquals(SemanticLocation(languageURI("Source.cs"), 1, 2), buildDiagnosticLocation(reading, source))
        assertTrue(buildDiagnosticLocation(reading, source.replace("value", "edited")) == null)
        assertTrue(buildDiagnosticLocation(reading.copy(sourceHash = null), source) == null)
        assertTrue(buildDiagnosticLocation(reading.copy(column = 2), source) == null)
        assertTrue(buildDiagnosticLocation(reading.copy(line = 0), source) == null)
    }

    @Test fun projectBuildSendsTheInspectedManifestConfigurationAndFramework() = kotlinx.coroutines.runBlocking {
        val workspace = "a".repeat(32)
        val before = "<Solution />"
        val after = """<Solution><Project Path="nested/App.csproj" /></Solution>"""
        val hash = debugHash(before)
        val terminal = "term-" + "c".repeat(32)
        val manifest = "nested/My App.slnx"
        val posts = java.util.concurrent.LinkedBlockingQueue<JSONObject>()
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        fun respond(exchange: com.sun.net.httpserver.HttpExchange, value: String) {
            val bytes = value.toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        server.createContext("/api/files") {
            respond(it, """{"root":"fixture","workspace_id":"$workspace","tree":[
                {"name":"My App.slnx","path":"$manifest","dir":false,"project_members":true}
            ]}""")
        }
        server.createContext("/api/project-members") {
            respond(it, """{"workspace_id":"$workspace","manifest_hash":"$hash","can_edit_members":true,"can_build":true,"can_rebuild":true,"can_clean":true,"can_publish":true,"can_pack":true,"can_test":true,"can_analyze":true,"analyze_configurations":[{"configuration":"lint","platform":"Workflow"}],"last_test":{"terminal":"prior-test","title":"Test","exit_code":9},"test_configurations":[{"configuration":"verify","platform":"Workflow"}],
                "members":["nested/App.csproj"],"configurations":[{"configuration":"Release","platform":"Any CPU"},{"configuration":"Release","platform":"Any CPU","framework":"net10.0"}]}""")
        }
        server.createContext("/api/project-members/plan") {
            val post = JSONObject(it.requestBody.bufferedReader().use { body -> body.readText() })
            posts.add(post)
            respond(it, JSONObject().put("workspace_id", workspace)
                .put("before", if (post.getString("operation") == "add") before else "changed")
                .put("after", after).toString())
        }
        server.createContext("/api/project-members/build") {
            posts.add(JSONObject(it.requestBody.bufferedReader().use { body -> body.readText() }))
            respond(it, """{"id":"$terminal"}""")
        }
        server.start()
        try {
            val engine = Engine("http://127.0.0.1:" + server.address.port)
            val (_, tree) = engine.files()
            assertTrue(tree.single().projectMembers)
            val reading = engine.projectMembers(manifest, workspace)
            assertEquals(listOf("nested/App.csproj"), reading.members)
            assertEquals(before to after, engine.planProjectMemberEdit(manifest, workspace, reading, "nested/App.csproj", false))
            val plan = posts.remove()
            assertEquals(manifest, plan.getString("manifest"))
            assertEquals(workspace, plan.getString("workspace_id"))
            assertEquals(hash, plan.getString("manifest_hash"))
            assertEquals("nested/App.csproj", plan.getString("member"))
            assertEquals("add", plan.getString("operation"))
            assertTrue(runCatching {
                engine.planProjectMemberEdit(manifest, workspace, reading, "nested/App.csproj", true)
            }.isFailure)
            assertEquals("remove", posts.remove().getString("operation"))
            assertTrue(runCatching {
                engine.planProjectMemberEdit(manifest, workspace, reading.copy(editHash = null), "nested/App.csproj", true)
            }.isFailure)
            assertTrue(runCatching {
                engine.buildProjectMembers(manifest, workspace, reading, NativeBuildConfiguration("Other", "Any CPU"))
            }.isFailure)
            assertTrue(posts.isEmpty())
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, reading.configurations.first()))
            val post = posts.remove()
            assertEquals(manifest, post.getString("manifest"))
            assertEquals(workspace, post.getString("workspace_id"))
            assertEquals(hash, post.getString("manifest_hash"))
            assertEquals("Release", post.getJSONObject("configuration").getString("configuration"))
            assertEquals("Any CPU", post.getJSONObject("configuration").getString("platform"))
            assertFalse(post.getJSONObject("configuration").has("framework"))
            val selected = reading.configurations.last()
            assertEquals("Release · Any CPU · net10.0", selected.label)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, selected))
            assertEquals("net10.0", posts.remove().getJSONObject("configuration").getString("framework"))
            assertTrue(reading.canRebuild)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, selected, operation = NativeProjectOperation.REBUILD))
            val rebuild = posts.remove()
            assertEquals("rebuild", rebuild.getString("operation"))
            assertEquals("net10.0", rebuild.getJSONObject("configuration").getString("framework"))
            assertTrue(reading.canClean)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, selected,
                operation = NativeProjectOperation.CLEAN))
            val clean = posts.remove()
            assertEquals("clean", clean.getString("operation"))
            assertEquals("net10.0", clean.getJSONObject("configuration").getString("framework"))
            assertTrue(reading.canPublish)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, selected,
                operation = NativeProjectOperation.PUBLISH))
            val publish = posts.remove()
            assertEquals("publish", publish.getString("operation"))
            assertEquals("net10.0", publish.getJSONObject("configuration").getString("framework"))
            assertTrue(reading.canPack)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, selected,
                operation = NativeProjectOperation.PACK))
            val pack = posts.remove()
            assertEquals("pack", pack.getString("operation"))
            assertEquals("net10.0", pack.getJSONObject("configuration").getString("framework"))
            val archive = NativeBuildConfiguration("archive", "Workflow")
            val distinct = reading.copy(packConfigurations = listOf(archive))
            assertTrue(runCatching {
                engine.buildProjectMembers(manifest, workspace, distinct, selected, NativeProjectOperation.PACK)
            }.isFailure)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, distinct, archive, NativeProjectOperation.PACK))
            assertEquals("archive", posts.remove().getJSONObject("configuration").getString("configuration"))
            assertEquals(NativeProjectTestTerminal("prior-test", 9), reading.lastTest)
            val verify = requireNotNull(reading.testConfigurations).single()
            assertTrue(runCatching {
                engine.buildProjectMembers(manifest, workspace, reading, selected, NativeProjectOperation.TEST)
            }.isFailure)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, verify, NativeProjectOperation.TEST))
            val test = posts.remove()
            assertEquals("test", test.getString("operation"))
            assertEquals("verify", test.getJSONObject("configuration").getString("configuration"))
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, null,
                NativeProjectOperation.TEST, reading.lastTest?.id))
            val rerun = posts.remove()
            assertEquals("prior-test", rerun.getString("repeat_test"))
            assertTrue(!rerun.has("configuration"))
            val lint = requireNotNull(reading.analyzeConfigurations).single()
            assertTrue(runCatching {
                engine.buildProjectMembers(manifest, workspace, reading, selected, NativeProjectOperation.ANALYZE)
            }.isFailure)
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, lint, NativeProjectOperation.ANALYZE))
            val analysis = posts.remove()
            assertEquals("analyze", analysis.getString("operation"))
            assertEquals("lint", analysis.getJSONObject("configuration").getString("configuration"))
            assertTrue(runCatching {
                engine.buildProjectMembers(manifest, workspace, reading.copy(canPublish = false), selected,
                    operation = NativeProjectOperation.PUBLISH)
            }.isFailure)
            assertTrue(runCatching {
                engine.buildProjectMembers(manifest, workspace, reading.copy(canRebuild = false), selected, operation = NativeProjectOperation.REBUILD)
            }.isFailure)
            assertTrue(posts.isEmpty())
            assertEquals(terminal, engine.buildProjectMembers(manifest, workspace, reading, null))
            assertTrue(!posts.remove().has("configuration"))
        } finally {
            server.stop(0)
        }
    }

    @Test fun packageEditRejectsForeignWorkspaceAndAlteredPreimage() {
        val before = "<PackageReference Include=\"NUnit\" Version=\"3.14\" />"
        val after = before.replace("3.14", "4.0")
        val hash = debugHash(before)
        val wire = JSONObject().put("workspace_id", "ours").put("before", before).put("after", after)
        assertEquals(before to after, decodeNativePackageEdit(wire, "ours", hash))
        assertTrue(runCatching { decodeNativePackageEdit(wire, "foreign", hash) }.isFailure)
        assertTrue(runCatching { decodeNativePackageEdit(wire.put("before", "changed"), "ours", hash) }.isFailure)
    }

    @Test fun answerReplacementRetainsTheReadingAndDraft() {
        val session = AgentSession()
        session.prompt = "Unsent response"
        val answer = session.document("turn-agent", "Initial answer")
        answer.state.edit { selection = androidx.compose.ui.text.TextRange(3, 5) }
        val state = answer.state
        val scroll = answer.sourceScroll
        val updated = session.document("turn-agent", "Initial answer with more detail")
        assertSame(answer, updated)
        assertSame(state, updated.state)
        assertSame(scroll, updated.sourceScroll)
        assertEquals(androidx.compose.ui.text.TextRange(3, 5), state.selection)
        assertEquals("Initial answer with more detail", updated.text)
        assertFalse(updated.dirty)
        assertTrue(updated.readOnly)
        session.document("turn-agent", "Hi")
        assertEquals(androidx.compose.ui.text.TextRange(2, 2), state.selection)
        assertEquals("Unsent response", session.prompt)
    }

    @Test(timeout = 16000)
    fun startupAndRefreshReadCurrentBytesWithoutReplacingTheEditor() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val workers = java.util.concurrent.Executors.newFixedThreadPool(2)
        listener.executor = workers
        val filesReady = java.util.concurrent.CountDownLatch(1)
        val guardReady = java.util.concurrent.CountDownLatch(1)
        val guardReached = java.util.concurrent.atomic.AtomicBoolean()
        val confirmed = java.util.concurrent.atomic.AtomicReference("# Raw source\n\nExact café 😀\n")
        val raw = confirmed.get()
        val path = "nested/café + #.md"
        val identity = "a".repeat(32)
        val reads = java.util.concurrent.CopyOnWriteArrayList<String>()
        fun respond(exchange: com.sun.net.httpserver.HttpExchange, body: JSONObject) {
            val bytes = body.toString().toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        listener.createContext("/api/startup-source") { exchange ->
            reads += exchange.requestURI.rawQuery
            respond(exchange, JSONObject().put("version", 1).put("path", path).put("content", raw)
                .put("root_path", "/owned").put("workspace_id", JSONObject.NULL))
        }
        listener.createContext("/api/files") { exchange ->
            filesReady.await(8, java.util.concurrent.TimeUnit.SECONDS)
            val file = JSONObject().put("name", path.substringAfterLast('/')).put("path", path).put("doc_id", "wanted").put("dir", false)
            val sibling = JSONObject().put("name", "sibling.txt").put("path", "nested/sibling.txt").put("dir", false)
            val directory = JSONObject().put("name", "nested").put("path", "nested").put("dir", true)
                .put("children", org.json.JSONArray().put(file).put(sibling))
            respond(exchange, JSONObject().put("root", "Owned").put("root_path", "/owned").put("workspace_id", identity)
                .put("tree", org.json.JSONArray().put(directory)))
        }
        listener.createContext("/api/docs/wanted") { exchange ->
            guardReached.set(true)
            guardReady.await(8, java.util.concurrent.TimeUnit.SECONDS)
            respond(exchange, JSONObject().put("source", confirmed.get()).put("save_guard", "owned guard"))
        }
        listener.start()
        val origin = "http://127.0.0.1:${listener.address.port}"
        val workspace = Workspace(this)
        try {
            workspace.connectFromLaunch(origin, path)
            withTimeout(3000) { while (workspace.currentBuffer == null) delay(10) }
            val early = workspace.currentBuffer!!
            val state = early.state
            val scroll = early.sourceScroll
            assertEquals(androidx.compose.ui.text.TextRange.Zero, state.selection)
            early.state.edit { selection = androidx.compose.ui.text.TextRange(2, 5) }
            scroll.scrollTo(120)
            assertEquals(raw, early.text)
            assertTrue(early.readOnly)
            assertNull(early.saveGuard)
            assertNull(early.language)
            assertEquals(1L, filesReady.count)
            assertEquals(1, reads.size)
            assertEquals("path=$path", java.net.URLDecoder.decode(reads.single(), "UTF-8"))
            assertFalse(early.applySourceEdits(listOf(NativeSourceEdit(0, 1, "X")), raw))
            filesReady.countDown()
            withTimeout(3000) { while (!guardReached.get()) delay(10) }
            assertEquals(listOf(path, "nested/sibling.txt"), workspace.files.map { it.path })
            assertSame(early, workspace.currentBuffer)
            assertTrue(early.readOnly)
            val changed = "$raw\nChanged on disk.\n"
            confirmed.set(changed)
            guardReady.countDown()
            withTimeout(3000) { while (workspace.connecting) delay(10) }
            assertSame(early, workspace.currentBuffer)
            assertSame(state, early.state)
            assertSame(scroll, early.sourceScroll)
            assertEquals(changed, early.text)
            assertEquals(changed, early.base)
            assertFalse(early.dirty)
            assertEquals(120, early.sourceScroll.value)
            assertEquals(androidx.compose.ui.text.TextRange(2, 5), early.state.selection)
            assertFalse(early.readOnly)
            assertEquals("owned guard", early.saveGuard)

            val prefix = "Refreshed copy.\n"
            val revised = prefix + changed
            confirmed.set(revised)
            workspace.refresh()
            assertEquals(revised, early.text)
            assertFalse(early.dirty)
            assertSame(state, early.state)
            assertEquals(120, scroll.value)
            assertEquals(androidx.compose.ui.text.TextRange(prefix.length + 2, prefix.length + 5), state.selection)
            early.state.edit { replace(length, length, " My draft.") }
            confirmed.set("External change")
            workspace.refresh()
            assertEquals("$revised My draft.", early.text)
            assertEquals(revised, early.base)
            assertEquals("owned guard", early.saveGuard)
            assertTrue(workspace.status.contains("changed on disk"))
        } finally {
            filesReady.countDown()
            guardReady.countDown()
            workspace.currentBuffer?.language?.close()
            workspace.debugger?.close()
            workspace.agent.debugger?.close()
            listener.stop(0)
            workers.shutdownNow()
        }
    }

    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test(timeout = 22000)
    fun treeFirstStartupKeepsAvailableTextWhileGuardIsMissing() = kotlinx.coroutines.runBlocking {
        for (firstReadFails in listOf(true, false)) {
            val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
            val workers = java.util.concurrent.Executors.newFixedThreadPool(3)
            listener.executor = workers
            val rawRequested = java.util.concurrent.CountDownLatch(1)
            val releaseRaw = java.util.concurrent.CountDownLatch(1)
            val guardedReads = java.util.concurrent.atomic.AtomicInteger()
            val mutations = java.util.concurrent.atomic.AtomicInteger()
            val path = "nested/entry + #.md"
            val raw = "# First-open café 😀\n" + (1..70).joinToString("") { "Readable line $it\n" }
            val identity = "b".repeat(32)
            fun respond(exchange: com.sun.net.httpserver.HttpExchange, body: JSONObject, status: Int = 200) {
                val bytes = body.toString().toByteArray(Charsets.UTF_8)
                if (exchange.requestMethod in listOf("PUT", "PATCH", "DELETE") ||
                    exchange.requestMethod == "POST" && exchange.requestURI.path == "/api/changes/resource-save") mutations.incrementAndGet()
                exchange.sendResponseHeaders(status, bytes.size.toLong())
                exchange.responseBody.use { it.write(bytes) }
            }
            fun respondSource(exchange: com.sun.net.httpserver.HttpExchange, fields: JSONObject) {
                val mediaType = "application/vnd.hickory.source+utf8"
                assertEquals(mediaType, exchange.requestHeaders.getFirst("Accept"))
                val metadata = java.util.Base64.getUrlEncoder().withoutPadding()
                    .encodeToString(fields.toString().toByteArray(Charsets.UTF_8))
                val bytes = raw.toByteArray(Charsets.UTF_8)
                exchange.responseHeaders.set("Content-Type", mediaType)
                exchange.responseHeaders.set("X-Hickory-Source-Metadata", metadata)
                exchange.sendResponseHeaders(200, bytes.size.toLong())
                exchange.responseBody.use { it.write(bytes) }
            }
            listener.createContext("/api/startup-source") { exchange ->
                rawRequested.countDown()
                releaseRaw.await(8, java.util.concurrent.TimeUnit.SECONDS)
                respondSource(exchange, JSONObject().put("version", 1).put("path", path)
                    .put("root_path", "/owned").put("workspace_id", identity))
            }
            listener.createContext("/api/files") { exchange ->
                val file = JSONObject().put("name", path.substringAfterLast('/')).put("path", path).put("doc_id", "wanted").put("dir", false)
                val sibling = JSONObject().put("name", "sibling.txt").put("path", "nested/sibling.txt").put("dir", false)
                val outside = JSONObject().put("name", "outside.txt").put("path", "outside.txt").put("dir", false)
                val directory = JSONObject().put("name", "nested").put("path", "nested").put("dir", true)
                    .put("children", org.json.JSONArray().put(file).put(sibling))
                respond(exchange, JSONObject().put("root", "Owned").put("root_path", "/owned").put("workspace_id", identity)
                    .put("tree", org.json.JSONArray().put(directory).put(outside)))
            }
            listener.createContext("/api/docs/wanted") { exchange ->
                when {
                    guardedReads.incrementAndGet() != 1 -> respondSource(exchange, JSONObject().put("path", path).put("save_guard", "owned guard"))
                    firstReadFails -> respond(exchange, JSONObject().put("error", "Guarded source temporarily unavailable"), 503)
                    else -> respondSource(exchange, JSONObject().put("path", path).put("save_guard_reason", "Permission is pending"))
                }
            }
            listener.createContext("/") { exchange -> respond(exchange, JSONObject().put("error", "Fixture route unavailable"), 404) }
            listener.start()
            val job = kotlinx.coroutines.SupervisorJob(coroutineContext[kotlinx.coroutines.Job])
            val workspace = Workspace(kotlinx.coroutines.CoroutineScope(coroutineContext + job))
            try {
                workspace.connectFromLaunch("http://127.0.0.1:${listener.address.port}", path)
                withTimeout(3000) { while (rawRequested.count != 0L || guardedReads.get() != 1) delay(10) }
                assertEquals(listOf(path, "nested/sibling.txt"), workspace.files.map { it.path })
                assertEquals(1L, releaseRaw.count)
                if (firstReadFails) {
                    withTimeout(3000) { while (!workspace.status.contains("HTTP 503")) delay(10) }
                    assertTrue(workspace.connecting)
                    assertNull(workspace.currentBuffer)
                    releaseRaw.countDown()
                }
                withTimeout(3000) { while (workspace.currentBuffer == null || workspace.connecting) delay(10) }
                val editor = workspace.currentBuffer!!
                val textState = editor.state
                val scroll = editor.sourceScroll
                assertEquals(raw, editor.text)
                assertTrue(editor.readOnly)
                assertNull(editor.saveGuard)
                assertNull(editor.language)
                if (!firstReadFails) {
                    assertEquals("Permission is pending", workspace.status)
                    assertEquals(1L, releaseRaw.count)
                    releaseRaw.countDown()
                }
                val selection = androidx.compose.ui.text.TextRange(2, 5)
                textState.edit { this.selection = selection }
                scroll.scrollTo(120)
                val edit = NativeSourceEdit(2, 5, "draft")
                assertFalse(editor.applySourceEdits(listOf(edit), raw))
                assertEquals(1, guardedReads.get())

                workspace.refresh()
                assertEquals(2, guardedReads.get())
                assertEquals(listOf(path, "nested/sibling.txt"), workspace.files.map { it.path })
                assertSame(editor, workspace.currentBuffer)
                assertSame(textState, editor.state)
                assertSame(scroll, editor.sourceScroll)
                assertEquals(selection, textState.selection)
                assertEquals(120, scroll.value)
                assertFalse(editor.readOnly)
                assertEquals("owned guard", editor.saveGuard)
                assertTrue(editor.applySourceEdits(listOf(edit), raw))
                val draft = raw.replaceRange(2, 5, "draft")
                assertEquals(draft, editor.text)
                assertTrue(editor.dirty)
                textState.undoState.undo()
                assertEquals(raw, editor.text)
                assertFalse(editor.dirty)
                textState.undoState.redo()
                assertEquals(draft, editor.text)
                assertEquals(0, mutations.get())
            } finally {
                releaseRaw.countDown()
                workspace.currentBuffer?.language?.close()
                workspace.debugger?.close()
                workspace.agent.debugger?.close()
                job.cancel()
                listener.stop(0)
                workers.shutdownNow()
            }
        }
    }

    @Test(timeout = 12000)
    fun recordedFenceRunReadsOnlyItsAdmittedCurrentTerminal() = kotlinx.coroutines.runBlocking {
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val root = "/owned-run"
        val endpoint = "/api/docs/workspace/agent/turns/owned/fence-run"
        val received = java.util.concurrent.CopyOnWriteArrayList<JSONObject>()
        val screens = java.util.concurrent.CopyOnWriteArrayList<String>()
        val hold = java.util.concurrent.CountDownLatch(1)
        val assistantId = "term-assistant"
        val userId = "term-user"
        fun summary(id: String, exit: Int?) = JSONObject().put("id", id).put("state", if (exit == null) "working" else "finished")
            .put("exit_code", exit ?: JSONObject.NULL)
        fun respond(exchange: com.sun.net.httpserver.HttpExchange, reply: JSONObject) {
            val bytes = reply.toString().toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        server.createContext("/api/files") { exchange ->
            respond(exchange, JSONObject().put("root", "Owned").put("root_path", root).put("tree", org.json.JSONArray()))
        }
        server.createContext(endpoint) { exchange ->
            assertEquals("POST", exchange.requestMethod)
            val body = JSONObject(exchange.requestBody.bufferedReader().use { it.readText() })
            received.add(body)
            if (received.size == 3) hold.await(4, java.util.concurrent.TimeUnit.SECONDS)
            val id = if (body.getString("side") == "user") userId else assistantId
            respond(exchange, JSONObject(body.toString()).put("version", 1).put("workspace", root).put("turn", "owned")
                .put("terminal", summary(id, null)))
        }
        server.createContext("/api/terminals") { exchange ->
            val path = exchange.requestURI.path
            if (path == "/api/terminals") {
                respond(exchange, JSONObject().put("sessions", org.json.JSONArray().put(summary(userId, 0)).put(summary(assistantId, 0))))
            } else {
                val id = path.removePrefix("/api/terminals/").removeSuffix("/output")
                assertTrue(id in listOf(userId, assistantId))
                screens.add(id)
                val output = if (id == userId) "41\n" else "52\n"
                respond(exchange, JSONObject().put("bytes", org.json.JSONArray(output.toByteArray().map { it.toInt() }))
                    .put("revision", "screen-revision").put("next", JSONObject.NULL))
            }
        }
        server.start()
        val engine = Engine("http://127.0.0.1:${server.address.port}")
        val session = AgentSession()
        val turn = AgentTurn("owned", "~~~py\nprint(41)\n~~~", "~~~py\nprint(52)\n~~~", null, "ok")
        try {
            engine.files()
            session.turns = listOf(turn)
            session.prompt = "Unsent draft"
            for (assistant in listOf(false, true)) {
                val reading = session.fenceReading(turn, assistant)!!
                val buffer = session.document(if (assistant) "owned-agent" else "owned-user", reading.source)
                buffer.inlineMarkup = computeInlineMarkup(buffer.text, buffer.file.path, true)
                val state = buffer.state
                session.runRecordedFence(engine, buffer, reading, 0) { true }
                assertEquals(reading.side, received.last().getString("side"))
                assertEquals(debugHash(reading.source), received.last().getString("source_hash"))
                assertEquals(0, received.last().getInt("opening_line"))
                assertEquals(setOf("side", "source_hash", "opening_line"), received.last().keys().asSequence().toSet())
                assertEquals(if (assistant) "52\n" else "41\n", session.recordedRun(buffer)?.output)
                assertEquals(0, session.recordedRun(buffer)?.terminal?.exit)
                assertSame(state, buffer.state)
                assertEquals(reading.source, buffer.text)
            }
            val stale = session.fenceReading(turn, true)!!
            val source = session.document("owned-agent", stale.source)
            val pending = launch { session.runRecordedFence(engine, source, stale, 0) { true } }
            withTimeout(3000) { while (received.size < 3) delay(10) }
            session.turns = listOf(turn.copy(answer = "~~~py\nprint(99)\n~~~"))
            hold.countDown()
            pending.join()
            assertNull(session.recordedRun(source))
            assertEquals("41\n", session.recordedRun(session.document("owned-user", turn.prompt))?.output)
            assertEquals(listOf(userId, assistantId), screens)
            assertEquals("Unsent draft", session.prompt)
        } finally {
            hold.countDown()
            server.stop(0)
        }
    }

    @Test(timeout = 12000)
    fun recordedConstructionReadsExactSidesAndRetiresClosedDisclosures() = kotlinx.coroutines.runBlocking {
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val root = "/owned-construction"
        val workspace = "a".repeat(32)
        val endpoint = "/api/docs/workspace/agent/turns/owned/fence-construction"
        val requests = java.util.concurrent.CopyOnWriteArrayList<JSONObject>()
        val hold = java.util.concurrent.CountDownLatch(1)
        fun respond(exchange: com.sun.net.httpserver.HttpExchange, reply: JSONObject) {
            val bytes = reply.toString().toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        fun entry(text: String) = JSONObject().put("kind", "file").put("executable", false)
            .put("bytes", text.toByteArray(Charsets.UTF_8).size).put("sha256", debugHash(text))
            .put("text", text).put("text_status", "exact")
        server.createContext("/api/files") { exchange ->
            respond(exchange, JSONObject().put("root", "Owned").put("root_path", root)
                .put("workspace_id", workspace).put("tree", org.json.JSONArray()))
        }
        server.createContext(endpoint) { exchange ->
            assertEquals("POST", exchange.requestMethod)
            val address = JSONObject(exchange.requestBody.bufferedReader().use { it.readText() })
            requests.add(address)
            if (requests.size == 4) hold.await(4, java.util.concurrent.TimeUnit.SECONDS)
            val changes = org.json.JSONArray().put(JSONObject().put("path", "out.txt")
                .put("before", JSONObject.NULL).put("after", entry("captured é\r\n")))
            respond(exchange, JSONObject(address.toString()).put("version", 1).put("read_only", true)
                .put("turn", "owned").put("workspace", root).put("workspace_id", if (requests.size == 3) "b".repeat(32) else workspace)
                .put("entry", "entry.md").put("document", "recorded.md").put("operation_id", "exact")
                .put("opening_byte", 7).put("completed_fingerprint", "c".repeat(64)).put("changes", changes))
        }
        server.start()
        val engine = Engine("http://127.0.0.1:${server.address.port}")
        val session = AgentSession()
        val body = "\r\n<hick:patch id=\"exact\">\r\nchange\r\n</hick:patch>\r\n" +
            "~~~patch\r\nbare\r\n~~~\r\n~~~patch id=\"another\"\r\nchange\r\n~~~\r\n" +
            "~~~text\r\n<hick:patch id=\"quoted\">\r\n~~~"
        val turn = AgentTurn("owned", "User$body", "Assistant$body", null, "ok")
        try {
            engine.files()
            session.turns = listOf(turn)
            session.prompt = "Unsent draft"
            val readers = listOf(false, true).map { assistant ->
                val reading = session.fenceReading(turn, assistant)!!
                val buffer = session.document(if (assistant) "owned-agent" else "owned-user", reading.source)
                buffer.inlineMarkup = computeInlineMarkup(buffer.text, buffer.file.path, true)
                assertEquals(setOf(1, 7), buffer.inlineMarkup.debug.declaredPatches)
                assertEquals(setOf(4), buffer.inlineMarkup.debug.recordedPatches)
                val state = buffer.state
                val reader = RecordedConstructionReader(engine, buffer, reading) { true }
                assertNull(reader.read(4) { true })
                val receipt = reader.read(if (assistant) 7 else 1) { true }!!
                assertEquals(setOf("side", "source_hash", "opening_line"), requests.last().keys().asSequence().toSet())
                assertEquals(reading.side, requests.last().getString("side"))
                assertEquals(debugHash(reading.source), requests.last().getString("source_hash"))
                assertEquals(if (assistant) 7 else 1, requests.last().getInt("opening_line"))
                assertEquals("recorded.md", receipt.document)
                assertEquals("exact", receipt.operation)
                val change = receipt.changes.single()
                assertEquals("out.txt", change.path)
                assertNull(change.before)
                assertEquals("captured é\r\n", change.after?.text)
                assertSame(state, buffer.state)
                assertEquals(reading.source, buffer.text)
                reader
            }
            val reader = readers.last()
            assertTrue(runCatching { reader.read(1) { true } }.exceptionOrNull()?.message.orEmpty().contains("different recorded patch or workspace"))
            var open = true
            val pending = async { reader.read(1) { open } }
            withTimeout(3000) { while (requests.size < 4) delay(10) }
            open = false
            hold.countDown()
            assertNull(pending.await())
            assertEquals("Unsent draft", session.prompt)
        } finally {
            hold.countDown()
            server.stop(0)
        }
    }

    @Test(timeout = 12000)
    fun agentFencesUseTheExactSideRevisionAndMappedFrames() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val path = "/api/docs/workspace/agent/turns/owned/fence-debug"
        val id = "0123456789abcdef"
        val uri = "hick-project:///$id/message.md"
        val workspace = "/owned-workspace"
        val posts = java.util.concurrent.CopyOnWriteArrayList<JSONObject>()
        val released = java.util.concurrent.atomic.AtomicInteger()
        val corrupt = java.util.concurrent.atomic.AtomicBoolean()
        val heldReceipt = java.util.concurrent.atomic.AtomicReference<java.util.concurrent.CountDownLatch?>()
        fun respond(exchange: com.sun.net.httpserver.HttpExchange, body: JSONObject) {
            val bytes = body.toString().toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        listener.createContext("/api/files") { exchange ->
            respond(exchange, JSONObject().put("root", "Owned").put("root_path", workspace).put("tree", org.json.JSONArray()))
        }
        fun admit(exchange: com.sun.net.httpserver.HttpExchange) {
            val request = JSONObject(exchange.requestBody.bufferedReader().use { it.readText() })
            val held = heldReceipt.get()
            posts.add(request)
            held?.await(3, java.util.concurrent.TimeUnit.SECONDS)
            val turn = if (exchange.requestURI.path == path) "owned" else "draft"
            respond(exchange, JSONObject(request.toString()).put("id", id).put("uri", uri).put("turn", turn)
                .put("version", 1).put("started", false).put("workspace", workspace)
                .apply { if (corrupt.get()) put("source_hash", "0".repeat(64)) })
        }
        listener.createContext(path, ::admit)
        listener.createContext("/api/docs/workspace/agent/draft/fence-debug", ::admit)
        listener.createContext("/api/project-contexts/$id") { exchange ->
            assertEquals("DELETE", exchange.requestMethod)
            released.incrementAndGet()
            respond(exchange, JSONObject().put("removed", true))
        }
        listener.start()
        val engine = Engine("http://127.0.0.1:${listener.address.port}")
        val debug = NativeDebugger(engine, this, recordedMessages = true)
        val agent = AgentSession()
        val user = "Prose 😀\r\n\r\n  ```python\r\n  value = 41\r\n  print(value)\r\n  ```\r\n"
        val answer = "Answer\n\n~~~py\nvalue = 52\nprint(value)\n~~~\n"
        val turn = AgentTurn("owned", user, answer, null, "ok")
        val sent = mutableListOf<JSONObject>()
        debug.emitForTest = { sent.add(it) }
        try {
            engine.files()
            agent.turns = listOf(turn)
            agent.prompt = "independent unsent draft"
            assertNull(agent.fenceReading(turn.copy(status = "running"), true))
            assertTrue(recordedFenceDebugContext("~~~py\nvalue = 1\n").launch.isEmpty())
            for (assistant in listOf(false, true, null)) {
                val draft = assistant == null
                val reading = if (assistant == null) {
                    agent.prompt = user
                    val revision = agent.draft.agentDraftRevision
                    AgentFenceReading("draft", "user", user, draft = true) {
                        agent.draft.agentDraftRevision == revision
                    }
                } else agent.fenceReading(turn, assistant)!!
                val message = if (draft) agent.draft
                    else agent.document(if (assistant == true) "owned-agent" else "owned-user", reading.source)
                message.inlineMarkup = computeInlineMarkup(message.text, message.file.path, true)
                assertEquals(!draft, message.readOnly)
                assertEquals(mapOf(2 to 5), message.inlineMarkup.debug.recordedClosing)
                assertEquals(setOf(3, 4), message.inlineMarkup.debug.code.keys)
                val originalState = message.state
                debug.toggle(message, 3)
                val before = sent.size
                debug.prepareRecordedFence(message, reading, 2)
                val start = sent[before]
                val hash = debugHash(reading.source)
                assertEquals(reading.side, posts.last().getString("side"))
                assertEquals(if (draft) user else null, posts.last().opt("source"))
                assertEquals(hash, posts.last().getString("source_hash"))
                assertEquals(2, posts.last().getInt("opening_line"))
                assertEquals("start", start.getString("op"))
                assertEquals(uri, start.getString("doc"))
                assertEquals(hash, start.getString("source_hash"))
                assertFalse(start.has("profile"))
                assertEquals(3, start.getJSONArray("breakpoints").getJSONObject(0).getInt("line"))
                val session = "debug-${before}"
                debug.receive(JSONObject().put("event", "started").put("request_id", start.getString("request_id"))
                    .put("doc", uri).put("session", session).put("source_hash", hash))
                fun stop(address: String) = JSONObject().put("event", "stopped").put("stop", 1).put("thread", 0).put("line", 3)
                    .put("session", session).put("frames", org.json.JSONArray().put(JSONObject().put("id", 0)
                        .put("line", 3).put("source", address).put("source_hash", hash).put("in_document", true)))
                debug.receive(stop("hick-project:///fedcba9876543210/message.md"))
                assertNull(debug.line(message.file.path))
                debug.receive(stop(uri))
                assertEquals(3, debug.line(message.file.path))
                debug.step("over")
                assertEquals("over", sent.last().getString("how"))
                assertEquals(0, sent.last().getInt("frame"))
                assertSame(originalState, message.state)
                assertEquals(reading.source, message.text)
                if (draft) {
                    agent.prompt = "Edit\n" + user
                    assertNull(debug.line(message.file.path))
                    debug.retireAgentDraft(message)
                    assertFalse(message.readOnly)
                } else {
                    debug.receive(JSONObject().put("event", "finished").put("session", session).put("exit_code", 0))
                    assertEquals("independent unsent draft", agent.prompt)
                }
            }
            withTimeout(3000) { while (released.get() != 3) delay(10) }
            val oldReading = agent.fenceReading(turn, false)!!
            val message = agent.document("owned-user", oldReading.source)
            agent.turns = listOf(turn.copy(prompt = "replaced"))
            val postCount = posts.size
            debug.prepareRecordedFence(message, oldReading, 2)
            assertEquals(postCount, posts.size)
            agent.turns = listOf(turn)
            val barrier = java.util.concurrent.CountDownLatch(1)
            heldReceipt.set(barrier)
            val beforeDelayed = sent.size
            val delayed = async { debug.prepareRecordedFence(message, oldReading, 2) }
            withTimeout(3000) { while (posts.size == postCount) delay(10) }
            agent.turns = listOf(turn.copy(prompt = "changed during admission"))
            barrier.countDown()
            delayed.await()
            heldReceipt.set(null)
            assertEquals(beforeDelayed, sent.size)
            withTimeout(3000) { while (released.get() != 4) delay(10) }
            agent.turns = listOf(turn)
            corrupt.set(true)
            val before = sent.size
            debug.prepareRecordedFence(message, oldReading, 2)
            assertEquals(before, sent.size)
            assertEquals("failed", debug.status)
        } finally {
            heldReceipt.get()?.countDown()
            debug.close()
            listener.stop(0)
        }
    }

    @Test(timeout = 12000)
    fun launchOpensTheRequestedFileBesideItsContainingTreeAndRetainsTheEditor() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val reads = java.util.Collections.synchronizedList(mutableListOf<String>())
        val path = "src/notes.txt"
        val source = "Exact saved text\n"
        listener.createContext("/api/files") { exchange ->
            val tree = """{"root":"Fixture","tree":[{"name":"root.txt","path":"root.txt","dir":false},{"name":"src","path":"src","dir":true,"children":[{"name":"notes.txt","path":"src/notes.txt","dir":false},{"name":"sibling.txt","path":"src/sibling.txt","dir":false}]}]}"""
            val bytes = tree.toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        listener.createContext("/api/file") { exchange ->
            reads += exchange.requestURI.query
            val bytes = JSONObject().put("content", source).put("hash", "base").toString().toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        listener.start()
        val origin = "http://127.0.0.1:${listener.address.port}"
        val workspace = Workspace(this)
        try {
            workspace.connectFromLaunch(origin, path)
            withTimeout(3000) { while (workspace.currentBuffer == null) delay(10) }
            val buffer = workspace.currentBuffer!!
            assertEquals(path, buffer.file.path)
            assertEquals(source, buffer.text)
            assertEquals("src", workspace.directoryScope)
            assertEquals(listOf(path, "src/sibling.txt"), workspace.files.map { it.path })
            assertEquals(listOf("root.txt", "src"), workspace.rootFiles.map { it.path })
            assertEquals(listOf("files", path), workspace.layout.groups().map { it.active })

            buffer.state.edit { append("draft") }
            workspace.connectFromLaunch(origin, "root.txt")
            assertSame(buffer, workspace.currentBuffer)
            assertEquals(source + "draft", buffer.text)

            val missing = Workspace(this)
            missing.connectFromLaunch(origin, "outside.txt")
            withTimeout(3000) { while (missing.connecting || missing.engine == null) delay(10) }
            assertNull(missing.currentBuffer)
            assertEquals(listOf("root.txt", "src"), missing.files.map { it.path })
            assertTrue(missing.status.contains("outside.txt"))
            assertEquals(listOf("path=$path"), reads.toList())
        } finally {
            workspace.buffers.values.forEach { it.language?.close() }
            listener.stop(0)
        }
    }

    @Test fun reservedSourceTabsRemainIndependentFromUtilities() {
        val w=Workspace()
        for(path in listOf("files","agent","terminal","Untitled-real.txt","\u0000source:literal")) {
            val b=DocumentBuffer(FileNode(path,path,false,emptyList(),null,null),FileText("saved literal","hash","guard"))
            w.buffers[path]=b;w.show(sourceTab(path));assertSame(b,w.currentBuffer)
            assertEquals(SourceTabIdentity.Source(path),tabIdentity(w.active!!))
            assertFalse(b.isUntitledDraft)
            w.close(sourceTab(path));assertTrue(w.layout.groups().any{"files" in it.tabs})
        }
        w.show("files");assertNull(w.currentBuffer)
        w.newTab();assertTrue(w.currentBuffer!!.isUntitledDraft)
    }

    @Test(timeout=20000) fun sharedLanguageWireRoutesRepliesDetachesOneSourceAndReplaysAfterFailure() = kotlinx.coroutines.runBlocking {
        // Contract: .hickory-source/frontends/contract.md. Own protocol fixture, real OkHttp WebSocket.
        val root=generateSequence(java.io.File(System.getProperty("user.dir")).absoluteFile) {it.parentFile}.first {it.resolve("scripts/simple-language-wire-fixture.py").isFile}
        val process=ProcessBuilder("python3",root.resolve("scripts/simple-language-wire-fixture.py").path).redirectErrorStream(true).start()
        val connection:NativeLanguageConnection
        try {
            val greeting=JSONObject(process.inputStream.bufferedReader().readLine());val engine=Engine(greeting.getString("origin"));connection=NativeLanguageConnection(engine,this)
            try {
                fun params(uri:String)=JSONObject().put("textDocument",JSONObject().put("uri",uri))
                suspend fun metrics()=engine.request("GET","/state")
                val a="hick:///a.py";val b="hick:///b.py";val c="hick:///c.py"
                val reportsA=mutableListOf<String>();val reportsB=mutableListOf<String>();val reportsC=mutableListOf<String>();var failuresA=0;var failuresB=0;var failuresC=0
                val ownerA=connection.attach(a,"first",1,{it.optJSONObject("params")?.optString("uri")?.takeIf {it.isNotEmpty()}?.let(reportsA::add)},{failuresA++})
                val ownerB=connection.attach(b,"second",1,{it.optJSONObject("params")?.optString("uri")?.takeIf {it.isNotEmpty()}?.let(reportsB::add)},{failuresB++})
                connection.attach(c,"third",1,{it.optJSONObject("params")?.optString("uri")?.takeIf {it.isNotEmpty()}?.let(reportsC::add)},{failuresC++})
                val slow=async {connection.request("fixture/slow",params(a),ownerA) as JSONObject};val fast=async {connection.request("fixture/fast",params(b),ownerB) as JSONObject}
                assertEquals(b,fast.await().getString("uri"));assertEquals("first",slow.await().getString("text"))
                assertEquals(listOf(a),reportsA);assertEquals(listOf(b),reportsB);assertEquals(listOf(c),reportsC);assertEquals(1,metrics().getInt("connections"))
                var rejected=false
                val duplicate=connection.attach(a,"conflicting draft",2,{fail("Duplicate source received a notification")},{rejected=true})
                assertTrue(rejected);connection.change(duplicate,"corrupt",3)
                assertTrue(runCatching {connection.request("fixture/fast",params(a),duplicate)}.isFailure)
                assertFalse((connection.request("fixture/askApply",params(b),ownerB) as JSONObject).getBoolean("applied"))
                val preceding=metrics().getJSONArray("ids").length()
                val blocking=async {runCatching {connection.request("fixture/block",params(a),ownerA)}}
                connection.request("fixture/fast",params(b),ownerB)
                withTimeout(2000) {while(metrics().getJSONArray("ids").length()<preceding+2) delay(10)}
                connection.detach(ownerA);assertTrue(blocking.await().isFailure)
                assertEquals("second",(connection.request("fixture/fast",params(b),ownerB) as JSONObject).getString("text"))
                assertTrue(runCatching {connection.request("fixture/drop",params(b),ownerB)}.isFailure)
                assertEquals(0,failuresA);assertEquals(1,failuresB);assertEquals(1,failuresC)
                connection.change(ownerB,"new second",2);delay(1100)
                assertEquals("new second",(connection.request("fixture/fast",params(b),ownerB) as JSONObject).getString("text"))
                val final=metrics();assertEquals(2,final.getInt("connections"));assertFalse(final.getJSONObject("documents").has(a));assertEquals("new second",final.getJSONObject("documents").getString(b));assertEquals("third",final.getJSONObject("documents").getString(c))
                val ids=final.getJSONArray("ids");assertEquals(ids.length(),(0 until ids.length()).map {ids.getInt(it)}.toSet().size)
                val file=FileNode("outline.py","outline.py",false,emptyList(),null,null,"python");val buffer=DocumentBuffer(file,FileText("source","base"))
                val service=NativeLanguage(engine,buffer,this,connection);service.start()
                try {
                    val reading=async {service.readOutline("source")};delay(10);buffer.state.edit {selection=androidx.compose.ui.text.TextRange(3)}
                    assertEquals("background",reading.await().first().name);assertEquals(3,buffer.state.selection.start);assertTrue(service.locations.isEmpty())
                    service.navigate(SemanticQuery.Supertypes);assertEquals("supertype",service.locations.first().name)
                    service.navigate(SemanticQuery.Subtypes);assertEquals("subtype",service.locations.first().name)
                    val hierarchy=async{service.navigate(SemanticQuery.Supertypes)};delay(10);buffer.state.edit{selection=androidx.compose.ui.text.TextRange(4)};hierarchy.await()
                    assertTrue(service.locations.isEmpty());assertTrue(service.locationStatus.contains("changed"));buffer.state.edit{selection=androidx.compose.ui.text.TextRange(3)}
                    val stale=async {runCatching {service.readOutline("source")}};delay(10);buffer.state.edit {replace(0,length,"draft")}
                    assertTrue(stale.await().isFailure);assertEquals("draft",buffer.text)
                } finally {service.close()}
            } finally {connection.close()}
        } finally {process.destroy();process.waitFor(5,java.util.concurrent.TimeUnit.SECONDS)}
    }

    @Test fun workspaceAnalysisScopeCountsUnknownAndGeneratedSources() {
        // Contract: .hickory-source/frontends/contract.md
        val a=FileNode("a.py","src/a.py",false,emptyList(),null,null,"python")
        val scope=workspaceAnalysisScope(listOf(FileNode("src","src",true,listOf(a,FileNode("out.py","src/out.py",false,emptyList(),null,"owner","python")),null,null),a,FileNode("notes.md","notes.md",false,emptyList(),null,null,"markdown"),FileNode("unknown","unknown",false,emptyList(),null,null)))
        assertEquals(listOf("notes.md","src/a.py"),scope.files.map {it.path});assertEquals(1,scope.generated);assertEquals(1,scope.unclassified)
    }
    @Test fun backgroundSourceAcquisitionSharesReadAndRetainsAvailableDraft() = kotlinx.coroutines.runBlocking {
        // Contract: .hickory-source/frontends/contract.md
        val listener=com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1",0),0)
        val count=java.util.concurrent.atomic.AtomicInteger();val arrived=kotlinx.coroutines.CompletableDeferred<Unit>();val gate=java.util.concurrent.CountDownLatch(1)
        listener.createContext("/api/file") {exchange ->
            count.incrementAndGet();arrived.complete(Unit);gate.await(5,java.util.concurrent.TimeUnit.SECONDS)
            val bytes="""{"path":"background.py","content":"loaded disk text","hash":"disk"}""".toByteArray();exchange.sendResponseHeaders(200,bytes.size.toLong());exchange.responseBody.use {it.write(bytes)}
        };listener.start()
        val workspace=Workspace(this);workspace.engine=Engine("http://127.0.0.1:${listener.address.port}")
        val file=FileNode("background.py","background.py",false,emptyList(),null,null,"python")
        try {
            val first=async {workspace.loadBuffer(file)};val second=async {workspace.loadBuffer(file)}
            kotlinx.coroutines.withTimeout(3000) {arrived.await()}
            val draft=DocumentBuffer(file,FileText("base","base"));draft.state.edit {replace(0,length,"retained draft")};workspace.buffers[file.path]=draft
            gate.countDown();assertSame(draft,first.await());assertSame(draft,second.await());assertEquals(1,count.get());assertEquals("retained draft",draft.text);assertTrue(draft.dirty);assertNull(workspace.active)
            val other=file.copy(name="other.py",path="other.py")
            val loaded=workspace.loadBuffer(other);assertEquals("loaded disk text",loaded.text);assertNotNull(loaded.language);assertNull(workspace.active)
            val third=workspace.loadBuffer(other.copy(name="third.py",path="third.py"));assertSame(loaded.language!!.connection,third.language!!.connection);assertNull(workspace.active)
        } finally {gate.countDown();workspace.buffers.values.forEach {it.language?.close()};listener.stop(0)}
    }

    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test fun delayedOpenRespectsNewerTabAndIndependentPane() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        fun file(path: String) = FileNode(path, path, false, emptyList(), null, null, "python")
        val slow = file("slow.py")
        val afterClose = file("after-close.py")
        val parallel = file("parallel.py")
        val arrived = listOf(slow, afterClose, parallel).associate { it.path to kotlinx.coroutines.CompletableDeferred<Unit>() }
        val gates = arrived.mapValues { java.util.concurrent.CountDownLatch(1) }
        listener.createContext("/api/file") { exchange ->
            val path = exchange.requestURI.query.removePrefix("path=")
            arrived.getValue(path).complete(Unit)
            check(gates.getValue(path).await(8, java.util.concurrent.TimeUnit.SECONDS))
            val response = JSONObject().put("path", path).put("content", "saved $path").put("hash", "disk").toString().toByteArray()
            exchange.sendResponseHeaders(200, response.size.toLong())
            exchange.responseBody.use { it.write(response) }
        }
        listener.start()
        val workspace = Workspace(this)
        workspace.engine = Engine("http://127.0.0.1:${listener.address.port}")
        val retained = DocumentBuffer(file("main.py"), FileText("saved", "saved"))
        val state = retained.state
        state.edit { append(" local draft") }
        state.edit { append(" future") }
        state.undoState.undo()
        state.edit { selection = androidx.compose.ui.text.TextRange(2, 5) }
        retained.sourceScroll.scrollTo(7)
        workspace.buffers[retained.file.path] = retained
        try {
            val first = async { workspace.open(slow) }
            kotlinx.coroutines.withTimeout(4000) { arrived.getValue(slow.path).await() }
            workspace.open(retained.file)
            workspace.show(sourceTab(retained.file.path), workspace.focused)
            gates.getValue(slow.path).countDown()
            first.await()
            assertSame(retained, workspace.currentBuffer)
            assertSame(state, retained.state)
            assertEquals("saved local draft", retained.text)
            assertEquals(androidx.compose.ui.text.TextRange(2, 5), state.selection)
            assertEquals(7, retained.sourceScroll.value)
            assertTrue(state.undoState.canRedo)
            assertEquals("saved slow.py", workspace.buffers.getValue(slow.path).text)

            workspace.open(slow)
            val closing = async { workspace.open(afterClose) }
            kotlinx.coroutines.withTimeout(4000) { arrived.getValue(afterClose.path).await() }
            workspace.close(sourceTab(slow.path))
            gates.getValue(afterClose.path).countDown()
            closing.await()
            assertSame(retained, workspace.currentBuffer)
            assertEquals("saved after-close.py", workspace.buffers.getValue(afterClose.path).text)

            workspace.split("horizontal")
            val initialPane = workspace.focused
            val otherPane = workspace.layout.groups().last().id
            val second = async { workspace.open(parallel) }
            kotlinx.coroutines.withTimeout(4000) { arrived.getValue(parallel.path).await() }
            workspace.show("terminal", otherPane)
            gates.getValue(parallel.path).countDown()
            second.await()
            assertEquals(otherPane, workspace.focused)
            assertEquals("terminal", workspace.active)
            assertEquals(sourceTab(parallel.path), workspace.layout.nodes.getValue(initialPane).active)
            assertSame(retained, workspace.buffers.getValue(retained.file.path))
        } finally {
            gates.values.forEach { it.countDown() }
            workspace.buffers.values.forEach { it.language?.close() }
            listener.stop(0)
        }
    }

    @Test fun diagnosticEngineHashesOverrideWindowCounterCoincidence() {
        // Contract: .hickory-source/frontends/contract.md
        val source="value";val hash="sha256:"+java.security.MessageDigest.getInstance("SHA-256").digest(source.toByteArray()).joinToString(""){"%02x".format(it)}
        val range=JSONObject().put("start",JSONObject().put("line",0).put("character",0)).put("end",JSONObject().put("line",0).put("character",1))
        val item=JSONObject().put("range",range).put("message","report").put("data",JSONObject().put("hickory",JSONObject().put("source_hash",hash)))
        val params=JSONObject().put("uri","hick:///proof.py").put("version",99).put("diagnostics",org.json.JSONArray().put(item))
        assertNotNull(decodeNativeDiagnostics(params,source,1)[0].location)
        assertNull(decodeNativeDiagnostics(params,"changed",99)[0].location)
        item.put("data",JSONObject().put("hickory",JSONObject().put("source_hash",JSONObject.NULL)).put("provider",JSONObject().put("hickory",JSONObject().put("source_hash",hash))))
        params.put("version",1);val unknown=decodeNativeDiagnostics(params,source,1)[0];assertEquals("report",unknown.message);assertNull(unknown.location)
    }

    @Test fun workspaceChangeEditorBatchAdmissionAndUndo() {
        // Contract: .hickory-source/frontends/contract.md
        val workspace = Workspace()
        val a = DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText("one","base"))
        val b = DocumentBuffer(FileNode("b.py","b.py",false,emptyList(),null,null),FileText("one","base"))
        workspace.buffers["a.py"]=a;workspace.buffers["b.py"]=b
        fun edit() = JSONObject().put("range",JSONObject().put("start",JSONObject().put("line",0).put("character",0)).put("end",JSONObject().put("line",0).put("character",3))).put("newText","renamed")
        val raw=JSONObject().put("changes",JSONObject().put("hick:///a.py",org.json.JSONArray().put(edit())).put("hick:///b.py",org.json.JSONArray().put(edit())))
        val plan=planWorkspaceEdit("Rename",raw,workspace.sourceSnapshots())
        b.saving=true;assertTrue(runCatching {workspace.applyWorkspacePlan(plan)}.isFailure);assertEquals("one",a.text);b.saving=false
        workspace.applyWorkspacePlan(plan);assertEquals("renamed",a.text);assertEquals("renamed",b.text)
        a.state.edit {replace(0,length,"later local edit")}
        assertTrue(runCatching {workspace.applyWorkspacePlan(invertChangePlan(plan))}.isFailure);assertEquals("renamed",b.text)
        a.state.edit {replace(0,length,"renamed")};workspace.applyWorkspacePlan(invertChangePlan(plan))
        assertEquals("one",a.text);assertEquals("one",b.text);assertEquals("one",a.base);assertEquals("one",b.base)
    }

    @Test fun workspaceChangePlanSharedSafetyCasesAndInverse() {
        // Contract: .hickory-source/frontends/contract.md
        val fixture = JSONObject(javaClass.classLoader!!.getResource("change-plan-cases.json")!!.readText())
        val rawSources = fixture.getJSONObject("sources")
        val sources = rawSources.keys().asSequence().associateWith { path -> rawSources.getJSONObject(path).let { SourceSnapshot(it.getString("text"),it.getBoolean("writable")) } }
        val plan = planWorkspaceEdit("Rename",fixture.getJSONObject("edit"),sources)
        val expected = fixture.getJSONObject("after")
        assertEquals(expected.keys().asSequence().associateWith { expected.getString(it) },plan.patches.associate { it.path to it.after })
        assertNull(validateChangePlan(plan,sources))
        validateReferencedTargets(plan,listOf("a.py","b.py","b.py"))
        assertTrue(runCatching {validateReferencedTargets(plan,listOf("a.py","unopened.py"))}.isFailure)
        val after = sources.toMutableMap(); plan.patches.forEach { after[it.path] = SourceSnapshot(it.after,true) }
        assertNotNull(validateChangePlan(plan,after))
        val inverse = invertChangePlan(plan); assertNull(validateChangePlan(inverse,after))
        for (patch in inverse.patches) {
            val restored = StringBuilder(patch.before)
            for (edit in patch.edits.asReversed()) restored.replace(edit.from,edit.to,edit.text)
            assertEquals(sources.getValue(patch.path).text,restored.toString())
        }
        after["b.py"] = SourceSnapshot("later edit",true); assertNotNull(validateChangePlan(inverse,after))
        val invalid = fixture.getJSONArray("invalid")
        for (index in 0 until invalid.length()) {
            val item = invalid.getJSONObject(index); val captured = sources.toMutableMap()
            item.optString("readonly").takeIf { it.isNotEmpty() }?.let { path -> captured[path] = captured.getValue(path).copy(writable=false) }
            assertTrue(item.getString("name"),runCatching { planWorkspaceEdit(item.getString("name"),item.getJSONObject("edit"),captured) }.isFailure)
            assertEquals("é😀 one\nsecond",captured.getValue("a.py").text); assertEquals("call(one)",captured.getValue("b.py").text)
        }
    }

    @Test fun workspaceSearchUnicodeAndQueryInvalidation() {
        // Contract: .hickory-source/frontends/contract.md
        assertEquals(4, searchCharacter("é😀 target", 7)); assertNull(searchCharacter("é😀 target", 3))
        assertNull(searchCharacter("x", -1)); assertNull(searchCharacter("x", 9))
        val search = WorkspaceSearch(); val before = search.revision
        search.result = WorkspaceSearchResult(emptyList(), true); search.updateQuery("new")
        assertNotEquals(before, search.revision); assertNull(search.result)
        val queryRevision = search.revision; search.updateOptions(wholeWord = true); assertNotEquals(queryRevision, search.revision)
    }
    @Test fun workspaceSearchRefusesDirtySourceWithoutNavigation() = kotlinx.coroutines.runBlocking {
        // Contract: .hickory-source/frontends/contract.md
        val workspace = Workspace(); workspace.engine = Engine("http://127.0.0.1:1")
        val file = FileNode("search.txt", "search.txt", false, emptyList(), null, null)
        val buffer = DocumentBuffer(file, FileText("é😀 target", "base")); buffer.state.edit { append(" changed") }; workspace.buffers[file.path] = buffer
        val hash = java.security.MessageDigest.getInstance("SHA-256").digest("é😀 target".toByteArray()).joinToString("") { "%02x".format(it) }
        workspace.openSearchHit(WorkspaceSearchHit(file.path, 1, "é😀 target", 7, hash, null))
        assertTrue(workspace.search.notice.contains("Search source changed")); assertNull(workspace.active)
        assertEquals("é😀 target changed", buffer.text); assertTrue(buffer.dirty)
    }

    @Test fun workspaceSearchRefusesCachedHitAfterExternalWrite() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        listener.createContext("/api/file") { exchange ->
            val bytes = """{"path":"journal.txt","content":"external\ntarget","hash":"saved"}""".toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        listener.start()
        try {
            val workspace = Workspace(this)
            val file = FileNode("journal.txt", "journal.txt", false, emptyList(), null, null)
            val buffer = DocumentBuffer(file, FileText("target", "old"))
            workspace.engine = Engine("http://127.0.0.1:${listener.address.port}")
            workspace.buffers[file.path] = buffer
            workspace.showWorkspaceSearch = true
            val hash = java.security.MessageDigest.getInstance("SHA-256")
                .digest("target".toByteArray()).joinToString("") { "%02x".format(it) }

            workspace.openSearchHit(WorkspaceSearchHit(file.path, 1, "target", 0, hash, null))

            assertTrue(workspace.search.notice.contains("changed on disk"))
            assertTrue(workspace.showWorkspaceSearch)
            assertNull(workspace.active)
            assertSame(buffer, workspace.buffers[file.path])
            assertEquals("target", buffer.text)
        } finally {
            listener.stop(0)
        }
    }

    @org.junit.Test fun semanticProblemsRetirePositionsWhenSourceChanges() = kotlinx.coroutines.runBlocking {
        // Contract: .hickory-source/frontends/contract.md
        val file = FileNode("problem.py", "problem.py", false, emptyList(), null, null)
        val buffer = DocumentBuffer(file, FileText("value = 1", "base"))
        val service = NativeLanguage(Engine("http://127.0.0.1:1"), buffer, this); buffer.language = service
        val workspace = Workspace(); workspace.buffers[file.path] = buffer
        val range = JSONObject().put("start", JSONObject().put("line", 0).put("character", 1)).put("end", JSONObject().put("line", 0).put("character", 5))
        val params = JSONObject().put("uri", "hick:///problem.py").put("version", 1).put("diagnostics", org.json.JSONArray().put(JSONObject().put("message", "issue").put("severity", 2).put("range", range)))
        service.diagnostics = decodeNativeDiagnostics(params, buffer.text, 1); service.diagnosticSource = buffer.text
        assertEquals(1, workspace.problems.size); assertTrue(workspace.problems[0].current)
        assertEquals(1, nextWorkspaceProblem(workspace.problems, null, 1)?.location?.character)
        buffer.state.edit { append(" changed") }; assertEquals(1, workspace.problems.size); assertFalse(workspace.problems[0].current)
        assertNull(nextWorkspaceProblem(workspace.problems, null, 1))
        params.remove("version"); service.diagnostics = decodeNativeDiagnostics(params, buffer.text, 1); service.diagnosticSource = buffer.text
        assertFalse(workspace.problems[0].current); assertNull(workspace.problems[0].location); service.close()
    }

    @org.junit.Test fun semanticNavigationTrailBranchesAndRetainsCarets() {
        // Contract: .hickory-source/frontends/contract.md
        fun point(name: String, line: Int = 0) = SemanticLocation("hick:///$name.py", line, 0)
        var trail = NavigationTrail().record(point("a"), point("b")).record(point("b"), point("c"))
        var step = trail.step(-1, point("c")); trail = step.first; assertEquals("b.py", step.second?.path)
        step = trail.step(1, point("b", 7)); trail = step.first; assertEquals("c.py", step.second?.path)
        step = trail.step(-1, point("c")); trail = step.first; assertEquals(7, step.second?.line)
        trail = trail.record(point("b", 7), point("d")); assertFalse(trail.canForward)
        val count = trail.entries.size; trail = trail.record(point("d"), point("d")); assertEquals(count, trail.entries.size)
        for (index in 0 until 300) trail = trail.record(null, point(index.toString()))
        assertEquals(256, trail.entries.size); assertNull(trail.step(1, null).second)
    }

    @org.junit.Test fun semanticNavigationRetiresStaleSourceAndSelection() = kotlinx.coroutines.runBlocking {
        // Contract: .hickory-source/frontends/contract.md
        val buffer = DocumentBuffer(FileNode("main.py", "main.py", false, emptyList(), null, null), FileText("value = 1\nprint(value)", "base"))
        val language = NativeLanguage(Engine("http://127.0.0.1:1"), buffer, this)
        val location = SemanticLocation("hick:///other.py", 0, 0)
        var opened = 0; buffer.openSemanticLocation = { _, _ -> opened++ }
        language.locations = listOf(location); language.locationSource = buffer.text; language.locationSelection = buffer.state.selection
        buffer.state.edit { selection = androidx.compose.ui.text.TextRange(1) }; assertTrue(!language.open(location)); assertEquals(0, opened)
        buffer.state.edit { selection = language.locationSelection; append("\n# changed") }; assertTrue(!language.open(location)); assertEquals(0, opened)
        language.locationSource = buffer.text; language.locationSelection = buffer.state.selection; assertTrue(language.open(location)); assertEquals(1, opened)
        val local = SemanticLocation("hick:///main.py", 0, 2)
        language.locations = listOf(local); assertTrue(language.open(local)); assertEquals(androidx.compose.ui.text.TextRange(2), buffer.state.selection)
        assertTrue(buffer.dirty); assertEquals(1, opened)
        language.close(); assertTrue(!language.open(local)); assertEquals(1, opened)
    }

    @Test fun retiredSemanticLocationDoesNotActivateLateFile() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val entered = kotlinx.coroutines.CompletableDeferred<Unit>()
        val release = java.util.concurrent.CountDownLatch(1)
        listener.createContext("/api/file") { exchange ->
            check(exchange.requestURI.query == "path=target.py")
            entered.complete(Unit)
            check(release.await(8, java.util.concurrent.TimeUnit.SECONDS))
            val bytes = """{"content":"target value","hash":"saved"}""".toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        listener.start()
        val workspace = Workspace(this)
        val engine = Engine("http://127.0.0.1:${listener.address.port}")
        workspace.engine = engine
        val originFile = FileNode("origin.py", "origin.py", false, emptyList(), null, null)
        val target = originFile.copy(name = "target.py", path = "target.py")
        workspace.rootFiles = listOf(originFile, target)
        val origin = workspace.retainBuffer(originFile, FileText("origin content", "saved"), engine)
        origin.language?.close()
        val language = NativeLanguage(engine, origin, this).also { origin.language = it }
        val context = checkNotNull(origin.openSemanticLocation)
        val checkedRetired = kotlinx.coroutines.CompletableDeferred<Unit>()
        origin.openSemanticLocation = { location, current ->
            context(location) { current().also { if (!it) checkedRetired.complete(Unit) } }
        }
        val destination = SemanticLocation(languageURI(target.path), 0, 7)
        workspace.show(sourceTab(originFile.path))
        origin.state.edit { append(" with draft") }
        language.locationSource = origin.text
        language.locationSelection = origin.state.selection
        language.locations = listOf(destination)
        val panes = workspace.layout
        val focused = workspace.focused
        val status = workspace.status
        val trail = workspace.navigationTrail
        val newerSelection = androidx.compose.ui.text.TextRange(2, 5)
        try {
            assertTrue(language.open(destination))
            kotlinx.coroutines.withTimeout(4000) { entered.await() }
            origin.state.edit { selection = newerSelection }
            release.countDown()
            kotlinx.coroutines.withTimeout(4000) { checkedRetired.await() }
            assertSame(origin, workspace.currentBuffer)
            assertSame(panes, workspace.layout)
            assertEquals(focused, workspace.focused)
            assertEquals(status, workspace.status)
            assertSame(trail, workspace.navigationTrail)
            assertEquals("origin content with draft", origin.text)
            assertEquals(newerSelection, origin.state.selection)
            val cached = workspace.buffers.getValue(target.path)
            assertEquals("target value", cached.text)

            language.locationSelection = newerSelection
            assertTrue(language.open(destination))
            kotlinx.coroutines.withTimeout(4000) { while (workspace.currentBuffer !== cached) delay(10) }
            assertEquals(androidx.compose.ui.text.TextRange(7), cached.state.selection)
            assertEquals(newerSelection, origin.state.selection)
        } finally {
            release.countDown()
            workspace.buffers.values.forEach { it.language?.close() }
            listener.stop(0)
        }
    }

    @org.junit.Test fun semanticNavigationRevealsReservedSourceTabAndRetainsTheUtility() = kotlinx.coroutines.runBlocking {
        val source = FileNode("agent", "agent", false, emptyList(), null, null)
        val buffer = DocumentBuffer(source, FileText("prefix target\n", "base"))
        val workspace = Workspace(this)
        workspace.buffers[source.path] = buffer
        workspace.show("agent")
        var revealed = 0
        workspace.openSemanticLocation(SemanticLocation("hick:///agent", 0, 7), expectedSource = buffer.text) { revealed++ }
        assertSame(buffer, workspace.currentBuffer)
        assertEquals(sourceTab(source.path), workspace.active)
        assertEquals(androidx.compose.ui.text.TextRange(7), buffer.state.selection)
        assertEquals(1, revealed)
        assertTrue(workspace.layout.groups().any { "agent" in it.tabs })
        assertFalse(buffer.dirty)
        workspace.show("agent")
        assertNull(workspace.currentBuffer)
    }

    @Test fun inferredCrossFileNamesMustStillMatchTheCompleteIdentifier() = kotlinx.coroutines.runBlocking {
        val name = "owned_caller"
        suspend fun reveal(text: String, label: String?, allowsReveal: Boolean, explicitSource: Boolean = false) {
            val workspace = Workspace(this)
            val sourceFile = FileNode("origin.py", "origin.py", false, emptyList(), null, null)
            val targetFile = sourceFile.copy(name = "target.py", path = "target.py")
            val source = DocumentBuffer(sourceFile, FileText("origin", "base"))
            val target = DocumentBuffer(targetFile, FileText(text, "base"))
            source.state.edit { append(" draft") }
            target.state.edit { selection = androidx.compose.ui.text.TextRange(0) }
            workspace.buffers[sourceFile.path] = source
            workspace.buffers[targetFile.path] = target
            workspace.show(sourceTab(sourceFile.path))
            assertSame(source, workspace.currentBuffer)
            val trail = workspace.navigationTrail
            val column = text.indexOf(name)
            var revealed = 0

            workspace.openSemanticLocation(
                SemanticLocation(languageURI(targetFile.path), 0, column, label),
                expectedSource = if (explicitSource) text else null,
            ) { revealed++ }

            assertSame(target, workspace.currentBuffer)
            assertEquals(text, target.text)
            assertEquals("origin draft", source.text)
            assertEquals(if (allowsReveal) 1 else 0, revealed)
            assertEquals(androidx.compose.ui.text.TextRange(if (allowsReveal) column else 0), target.state.selection)
            if (allowsReveal) {
                assertEquals(column, workspace.navigationTrail.entries.last().character)
            } else {
                assertSame(trail, workspace.navigationTrail)
                assertTrue(workspace.status.contains("query", ignoreCase = true))
            }
        }

        val exact = "🧪 owned_caller()"
        val suffix = "🧪 owned_caller_renamed()"
        assertEquals(3, exact.indexOf(name))
        reveal(exact, name, allowsReveal = true)
        reveal(suffix, name, allowsReveal = false)
        reveal("🧪 prefix_owned_caller()", name, allowsReveal = false)
        reveal("🧪 𐐀owned_caller()", name, allowsReveal = false)
        reveal("🧪 owned_caller𐐀()", name, allowsReveal = false)
        reveal(suffix, "module::owned_caller", allowsReveal = true)
        reveal(suffix, null, allowsReveal = true)
        reveal(suffix, name, allowsReveal = true, explicitSource = true)
    }

    @org.junit.Test fun semanticSymbolsAndCallTreesRetainNamesAndPositions() {
        // Contract: .hickory-source/frontends/contract.md
        val range = JSONObject().put("start", JSONObject().put("line", 2).put("character", 4)).put("end", JSONObject().put("line", 2).put("character", 8))
        val inner = JSONObject().put("name", "Inner").put("range", JSONObject().put("start", JSONObject().put("line", 3).put("character", 6)))
        val outer = JSONObject().put("name", "Outer").put("selectionRange", range).put("children", org.json.JSONArray().put(inner))
        val other = JSONObject().put("name", "Other").put("location", JSONObject().put("uri", "hick:///other.py").put("range", range))
        val call = JSONObject().put("from", JSONObject().put("name", "Caller").put("uri", "hick:///call.py").put("selectionRange", range))
        val locations = semanticLocations(org.json.JSONArray().put(outer).put(other).put(call), "hick:///source.py")
        assertEquals(listOf("Outer", "Inner", "Other", "Caller"), locations.map { it.name })
        assertEquals(listOf(2, 3, 2, 2), locations.map { it.line }); assertEquals("other.py", locations[2].path)
        assertEquals("textDocument/documentSymbol", SemanticQuery.Outline.method); assertEquals("workspace/symbol", SemanticQuery.Symbols.method)
    }
    @org.junit.Test fun semanticLocationSafetyAndNormalization() {
        // Contract: .hickory-source/frontends/contract.md
        assertEquals("src/my file.py", SemanticLocation("hick:///src/my%20file.py", 2, 4).path)
        assertEquals("literal%20.py", SemanticLocation("hick:///literal%2520.py", 0, 0).path)
        assertEquals("name?#.py", SemanticLocation("hick:///name%3F%23.py", 0, 0).path)
        for (uri in listOf("hick:/main.py", "hick:///a?", "file:///etc/passwd", "hick-output:///main.py", "hick://host/main.py", "hick:///../secret", "hick:///%2e%2e/secret", "hick:///a%5Cb", "hick:///a%00b", "hick:///a?context=old", "hick:///a#old")) assertEquals(uri, null, SemanticLocation(uri, 0, 0).path)
        val range = JSONObject().put("start", JSONObject().put("line", 2).put("character", 4)).put("end", JSONObject().put("line", 2).put("character", 8))
        val direct = JSONObject().put("uri", "hick:///a.py").put("range", range)
        val link = JSONObject().put("targetUri", "hick:///a.py").put("targetSelectionRange", range)
        assertEquals(listOf(SemanticLocation("hick:///a.py", 2, 4)), semanticLocations(org.json.JSONArray().put(direct).put(link)))
        assertTrue(semanticLocations(JSONObject().put("uri", "hick:///a.py")).isEmpty())
        assertEquals(11, SemanticQuery.entries.size)
        assertEquals("textDocument/prepareTypeHierarchy",SemanticQuery.Supertypes.method);assertEquals("typeHierarchy/supertypes",SemanticQuery.Supertypes.hierarchyFollowup);assertEquals("typeHierarchy/subtypes",SemanticQuery.Subtypes.hierarchyFollowup)
    }

    @Test(timeout = 12000)
    fun agentSendAcknowledgmentOnlyClearsItsExactDraftRevision() = kotlinx.coroutines.runBlocking {
        val server = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val requests = java.util.concurrent.CopyOnWriteArrayList<JSONObject>()
        val release = List(4) { java.util.concurrent.CountDownLatch(1) }
        val submitted = "# Ask\r\n\r\nOriginal é"
        val parent = AgentTurn("previous", "Previous message", "Answered", null, "ok")
        server.createContext("/api/docs/workspace/agent") { exchange ->
            val address = JSONObject(exchange.requestBody.bufferedReader().use { it.readText() })
            requests.add(address)
            val index = requests.size - 1
            release[index].await(3, java.util.concurrent.TimeUnit.SECONDS)
            val reply = if (index == 3) JSONObject().put("error", "Owned refusal")
                else JSONObject().put("session_id", "sent-$index")
            val bytes = reply.toString().toByteArray()
            exchange.sendResponseHeaders(if (index == 3) 409 else 202, bytes.size.toLong())
            exchange.responseBody.use { it.write(bytes) }
        }
        server.start()
        val engine = Engine("http://127.0.0.1:${server.address.port}")
        try {
            repeat(4) { index ->
                val session = AgentSession()
                session.turns = listOf(parent)
                session.select(parent.id)
                val draft = session.draft
                val state = draft.state
                session.prompt = submitted
                val revision = draft.sourceRevision
                val pending = launch { session.send(engine) { JSONObject().put("fixture", index) } }
                withTimeout(3000) { while (requests.size <= index) delay(10) }
                assertTrue(session.sending)
                val sent = requests[index]
                assertEquals(submitted, sent.getString("prompt"))
                assertEquals(parent.id, sent.getString("parent_id"))
                val context = sent.getJSONObject("context")
                assertEquals(index, context.getInt("fixture"))
                assertTrue(context.getBoolean("live"))
                val projection = context.getJSONObject("projection")
                assertEquals(1, projection.getInt("version"))
                assertEquals(0, projection.getJSONArray("documents").length())
                assertEquals(0, projection.getJSONArray("observations").length())
                if (index < 2) {
                    val replacement = "A newer draft"
                    assertTrue(draft.applySourceEdits(listOf(NativeSourceEdit(0, submitted.length, replacement)), submitted))
                    if (index == 1) {
                        assertTrue(draft.applySourceEdits(listOf(NativeSourceEdit(0, replacement.length, submitted)), replacement))
                        assertEquals(submitted, session.prompt)
                        assertTrue(draft.sourceRevision > revision)
                    }
                }
                release[index].countDown()
                pending.join()
                assertFalse(session.sending)
                assertSame(draft, session.draft)
                assertSame(state, draft.state)
                assertEquals(listOf("A newer draft", submitted, "", submitted)[index], session.prompt)
                if (index == 3) {
                    assertEquals(listOf(parent), session.turns)
                    assertTrue(session.error.contains("Owned refusal"))
                } else {
                    assertEquals("sent-$index", session.turns.last().id)
                    assertEquals(submitted, session.turns.last().prompt)
                    assertEquals("", session.error)
                }
            }
        } finally {
            release.forEach { it.countDown() }
            server.stop(0)
        }
    }

    @Test fun agentMessagesUseLiterateBuffersWithoutFileOwnership() {
        // Contract: .hickory-source/frontends/contract.md
        val session = AgentSession()
        session.prompt = "# Draft\n\n**Hello**"
        val draft = session.draft
        session.provider = "claude-subscription"; session.model = "sonnet"; session.effort = "high"
        assertTrue(session.draft === draft)
        assertEquals("# Draft\n\n**Hello**", session.prompt)
        assertTrue(!draft.readOnly); assertEquals(null, draft.file.docID)
        val message = session.document("old-user", "# Previous question")
        assertTrue(message.readOnly); assertEquals(null, message.file.docID)
        assertTrue(session.document("old-user", "# Previous question") === message)
        assertEquals("# Previous question", message.text)
    }

    @Test fun emptyCSVAndFormattedMarkdownRetainExactEditRanges() {
        // Contract: .hickory-source/frontends/contract.md
        val empty = inlineTables(computeInlineMarkup("", "empty.csv")).single()
        assertEquals(0, empty.from); assertEquals(0, empty.to)
        val formatted = "<" + "!-- hickory-table-formats: B2:USD --" + ">\n| A | B |\n| --- | --- |\n| x | 2 |"
        val table = inlineTables(computeInlineMarkup(formatted, "table.md")).single()
        assertEquals(formatted, formatted.substring(table.from, table.to))
    }
    @Test fun structuralTablePresentationAndDeclaredFormulaLanguage() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "<h:table language=\"python\" header=\"false\">\n1,=A1+1\n</h:table>\nAfter"
        val parsed = computeInlineMarkup(source, "table.md")
        val table = inlineTables(parsed).single()
        assertEquals("python", inlineTableAttribute("language", table, source))
        assertEquals("false", inlineTableAttribute("header", table, source))
        val changed = source.replace("1,=A1+1", "1,=A1+1\n2,=A2+1")
        val grid = inlineTables(tablePresentation(parsed, changed)).single()
        assertEquals("1,=A1+1\n2,=A2+1", changed.substring(grid.from, grid.to))
        assertTrue(changed.endsWith("</h:table>\nAfter"))
        val csv = "1,2\n"
        assertEquals(null, inlineTableAttribute("language", inlineTables(computeInlineMarkup(csv, "data.csv")).single(), csv))
    }

    @org.junit.Test fun expectationsShareTerminalPreviewWithoutScanningLiteralExamples() {
        val source = "<h:exec>\necho hi\n<h:diagram>inert</h:diagram>\n<h:expect>\nhi\n</h:expect>\n</h:exec>\n<h:expect/>\n<h:file path=\"example.md\">\n<h:expect>inert</h:expect>\n</h:file>"
        val blocks = computeInlineMarkup(source, "book.md").diagrams
        assertEquals(listOf("terminal", "terminal"), blocks.map { it.renderer })
        assertEquals("hi\n", blocks.first().body)
        assertEquals("", blocks.last().body)
        assertEquals("<h:expect>\nhi\n</h:expect>", source.substring(blocks.first().from, blocks.first().to))
    }

    @org.junit.Test fun previewWhitespaceScalesWithoutChangingSourceOffsets() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "print(1)\nnext()\n"
        val normal = editorReplacements(emptyList(), emptyList(), source, outputs = mapOf(0 to "1\n"), fontScale = 1f)
        val reduced = editorReplacements(emptyList(), emptyList(), source, outputs = mapOf(0 to "1\n"), fontScale = .85f)
        val next = source.indexOf("next")
        assertTrue(editorDisplayOffset(next, reduced) > editorDisplayOffset(next, normal))
        for (projection in listOf(normal, reduced)) {
            val displayed = editorDisplay(source, projection)
            val at = editorDisplayOffset(next, projection)
            assertTrue(displayed.substring(at).startsWith("next()"))
            assertEquals(next, editorSourceOffset(at, projection))
        }
    }

    @org.junit.Test fun containerShellSkipsProse() {
        val source = "<h:container name=\"dev\">\n# setup\necho \"ready\"\n</h:container>"
        val snapshot = computeInlineMarkup(source, "workbook.md")
        assertTrue(snapshot.marks.any { it.kind == "syntax-comment" })
        assertTrue(snapshot.marks.any { it.kind == "syntax-string" })
        assertTrue(snapshot.marks.none { it.kind == "heading" })
    }

    @org.junit.Test fun recordedOutputUsesByteSpanAfterUnicodeBlock() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "<h:exec>\necho café\n</h:exec>\n"
        val buffer = DocumentBuffer(FileNode("workbook.md", "workbook.md", false, emptyList(), null, null), FileText(source, "base"))
        buffer.receiptSource = source
        buffer.receipts = listOf(org.json.JSONObject().put("span", org.json.JSONArray(listOf(0, source.toByteArray(Charsets.UTF_8).size - 1))).put("transcript", org.json.JSONArray().put(org.json.JSONObject().put("kind", "out").put("data", "café\n"))))
        assertEquals(mapOf(2 to "café\n"), buffer.recordedOutputPlacements())
        assertEquals(source, buffer.text)
        buffer.state.edit { append("changed") }
        assertTrue(buffer.recordedOutputPlacements().isEmpty())
    }

    @org.junit.Test fun patchAndPathFenceOfferOnlyOwnedCodeCandidates() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "<hick:project/>\n<hick:file id=\"base\" path=\"x.py\">\nprint(1)\n</hick:file>\n```patch id=\"change\" after=\"base\"\n--- a/x.py\n+++ b/x.py\n@@ -1 +1 @@\n-print(1)\n+print(\"café 😀\")\n```\n```python path=\"other.py\"\nprint(3)\n```\n```diff\n--- a/fake.py\n+++ b/fake.py\n@@ -1 +1 @@\n-a\n+b\n```"
        val snapshot = computeInlineMarkup(source, "workbook.md")
        assertEquals("x.py", snapshot.debug.launch[6])
        assertEquals("x.py", snapshot.debug.code[9])
        assertNull(snapshot.debug.code[8])
        assertNull(snapshot.debug.code[7])
        assertEquals("other.py", snapshot.debug.launch[11])
        assertEquals("other.py", snapshot.debug.code[12])
        assertNull(snapshot.debug.launch[16])
        assertNull(snapshot.debug.code[19])
        assertTrue(snapshot.marks.any { it.kind == "diff-add" })
        assertTrue(snapshot.marks.any { it.kind == "syntax-string" && source.substring(it.from, it.to) == "\"café 😀\"" })
        val headerLookingAddition = "```patch\n+++ b/x.py\n@@ -0,0 +1,1 @@\n+++ b/fake.py\n```"
        assertEquals("x.py", inlineDebugContext(headerLookingAddition, "p.md").code[3])
        assertNull(inlineDebugContext(headerLookingAddition, "p.md").launch[3])
    }

    @org.junit.Test fun fencedCodeHasLocalSyntaxWithoutInventedFileContext() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "def is prose here\n```python\ndef coupon():\n    return \"café 😀\" # note\n```\n```unknown\ndef literal(): pass\n```"
        val snapshot = computeInlineMarkup(source, "workbook.md")
        val syntax = snapshot.marks.filter { it.kind.startsWith("syntax-") }
        assertEquals(listOf("def", "return"), syntax.filter { it.kind == "syntax-keyword" }.map { source.substring(it.from, it.to) })
        assertTrue(syntax.any { it.kind == "syntax-string" && source.substring(it.from, it.to) == "\"café 😀\"" })
        assertTrue(syntax.any { it.kind == "syntax-comment" })
        assertEquals(mapOf(2 to "fence:1", 3 to "fence:1"), snapshot.debug.code)
        assertEquals(mapOf(1 to "fence:1"), snapshot.debug.launch)
        assertEquals(listOf("workbook.md"), computeInlineMarkup("[Workbook](workbook.md)\n`[literal](ignore.md)`", "project.md").links.map { it.href })
        assertEquals(WorkspaceLinkTarget("sample/orders.py", 8), workspaceLinkTarget("orders.py#L9", "sample/workbook.md"))
        assertNull(workspaceLinkTarget("%2e%2e/%2e%2e/private", "sample/workbook.md"))
    }

    @org.junit.Test fun refusedWorkspaceLinkReportsStatusWithoutMovingTheDraft() = kotlinx.coroutines.runBlocking {
        val workspace = Workspace(this)
        val engine = Engine("http://127.0.0.1:1")
        val file = FileNode("audit.md", "nested/audit.md", false, emptyList(), null, null)
        val origin = workspace.retainBuffer(file, FileText("# Audit", "saved"), engine)
        origin.language?.close()
        workspace.show(sourceTab(file.path))
        val range = androidx.compose.ui.text.TextRange(2, 6)
        origin.state.edit { append(" draft"); selection = range }
        val layout = workspace.layout
        val history = workspace.navigationTrail

        checkNotNull(origin.followWorkspaceLink)("../../outside.md")

        assertEquals("This link must point to a file in the workspace.", workspace.status)
        assertSame(origin, workspace.buffers[file.path])
        assertEquals(sourceTab(file.path), workspace.active)
        assertEquals(layout, workspace.layout)
        assertEquals(history, workspace.navigationTrail)
        assertEquals(range, origin.state.selection)
        assertEquals("# Audit draft", origin.text)
    }

    // Contract: .hickory-source/guarantees/agent/the-agent-pane-is-a-live-document/contract.md
    @Test fun mediaEmbedsStayOutsideNavigationAndCode() {
        val source = "# Media\n\n![Picture](photo.png)\n![Clip](clip.mp4)\n`![Code](hidden.png)`\n\n[File](code.md)\n"
        val markup = computeInlineMarkup(source, "notes/media.md")
        assertEquals(listOf("photo.png", "clip.mp4"), markup.media.map { it.href })
        assertEquals(listOf("code.md"), markup.links.map { it.href })
    }

    @org.junit.Test fun localMarkdownLinkCaretRequiresCurrentSource() {
        val source = "😀 [Open source](../../code.kt) next\n@../first.md\n@include \"../my plan.md\"\n`[literal](ignored.kt)`\n```md\n@include ignored.md\n```"
        val snapshot = computeInlineMarkup(source, "docs/literate/audit.md")
        val position = source.indexOf("code.kt")
        assertEquals("../../code.kt", snapshot.linkAtCaret(source, position, position)?.href)
        assertNull(snapshot.linkAtCaret(source, position, position + 12))
        assertNull(snapshot.linkAtCaret(source + "!", position, position))
        val include = source.indexOf("@include")
        assertEquals("../my plan.md", snapshot.linkAtCaret(source, include, include)?.href)
        assertEquals(listOf("../../code.kt", "../first.md", "../my plan.md"), snapshot.links.map { it.href })
        assertEquals(emptyList<Int>(), snapshot.proseBreaks)
        val literal = source.indexOf("ignored.kt")
        assertNull(snapshot.linkAtCaret(source, literal, literal))
    }

    @org.junit.Test fun diagramDiscoveryKeepsLiteralExamplesAndUnicodeSafe() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "😀\n```xml\n<h:diagram>ignored</h:diagram>\n```\n<h:file path=\"x.xml\">\n<h:diagram>also ignored</h:diagram>\n</h:file>\n<h:diagram renderer=\"graph\">{\"topology\":{\"nodes\":[]}}</h:diagram>\n<h:diagram>graph TD; A-->B</h:diagram>"
        val snapshot = computeInlineMarkup(source, "diagram.md")
        assertEquals(listOf("graph", "mermaid"), snapshot.diagrams.map { it.renderer })
        assertEquals(listOf(7, 8), snapshot.diagrams.map { it.line })
        val projected = tablePresentation(snapshot, "prefix\n" + source)
        assertEquals(2, projected.diagrams.size)
        assertEquals(snapshot.diagrams[0].from + 7, projected.diagrams[0].from)
        val replacements = editorReplacements(emptyList(), emptyList(), source, snapshot.diagrams)
        assertEquals(2, replacements.size)
        assertTrue(!editorDisplay(source, replacements).contains("graph TD"))
    }

    @org.junit.Test fun markdownHeadingFoldsRespectLiteralBodies() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "# A\nintro 😀\n## B\nbody\n```python\n# comment\n```\n<h:file path=\"x.py\">\n# literal\n</h:file>\n## C\nlast\nNext\n====\nend"
        val folds = simpleFoldRanges(source, true)
        assertEquals(listOf(0, 2, 10, 12), folds.map { it.line })
        assertEquals(source.indexOf("Next") - 1, folds[0].to)
        assertTrue(source.substring(folds[1].from, folds[1].to).contains("# literal"))
        assertTrue(simpleFoldRanges("# comment\nbody").isEmpty())
        assertTrue(simpleFoldRanges("```python\n# comment\nbody", true).isEmpty())
    }

    @org.junit.Test fun completePatchHunksFoldAndAddressOnlyChangedRows() {
        val rows = listOf("```diff", "--- a/main.py", "+++ b/main.py", "@@ -1,2 +1,3 @@",
            " def f():", "-    return 1", "+    x = 2", "+    return x", "```")
        for (newline in listOf("\n", "\r\n")) {
            val source = rows.joinToString(newline)
            val fold = simpleFoldRanges(source,true).single()
            assertEquals(3, fold.line)
            assertEquals(newline + rows.subList(4,8).joinToString(newline), source.substring(fold.from,fold.to))
            assertEquals(mapOf(5 to 0, 6 to 0, 7 to 0), recordedFenceDebugContext(source).recordedPatchLines)
        }
    }

    @org.junit.Test fun editorGitComparisonHandlesReplacementAndEofDeletion() {
        val replacement = editorGitLines("first\nold\nlast\n","first\nnew\n")!!.getValue(1)
        assertEquals(listOf("old","last"),replacement.removed)
        assertEquals("new",replacement.added)
        val deleted = editorGitLines("first\nlast\n","first\n")!!.getValue(1)
        assertEquals(listOf("last"),deleted.removed)
        assertEquals(null,deleted.added)
    }

    @org.junit.Test fun equationPresentationRetainsEditableOffsets() {
        val text = "Before \$x^2\$\n<h:math>\ny=x^2\n</h:math>\n"
        val equations = computeInlineMarkup(text,"math.md").equations
        assertEquals(listOf("x^2","\ny=x^2\n"), equations.map { text.substring(it.from,it.to) })
        assertEquals("\$x^2\$",text.substring(equations.first().renderedFrom,equations.first().renderedTo))
        val projections = editorReplacements(emptyList(),emptyList(),text,equations=equations,renderedEquations=equations)
        assertFalse(editorDisplay(text,projections).contains("x^2"))
        assertEquals("Before \$x^2\$",text.lineSequence().first())
    }

    @org.junit.Test fun richMarkupFollowsLineShiftsBeforeParsing() {
        val source = listOf(
            "Before 😀", "", "> First", "> Second", "", "| A | B |", "| --- | --- |", "| x | 2 |", "",
            "An equation \$x^2\$.", "", "<h:diagram>", "graph TD; A-->B", "</h:diagram>", "",
            "```python", "return 42", "```", "", "```diff", "+new", "```"
        ).joinToString("\n")
        val parsed = computeInlineMarkup(source, "blocks.md")
        assertEquals(1, parsed.equations.size)
        assertEquals(1, parsed.diagrams.size)
        assertEquals(1, inlineTables(parsed).size)
        assertEquals(2, parsed.blockLines.count { it.quoteStart != null })
        assertTrue(parsed.marks.any { it.kind == "syntax-keyword" })
        assertTrue(parsed.marks.any { it.kind == "diff-add" })

        val moved = tablePresentation(parsed, "\r\n" + source)
        assertEquals(parsed.equations.map { it.from + 2 }, moved.equations.map { it.from })
        assertEquals(parsed.diagrams.map { it.line + 1 }, moved.diagrams.map { it.line })
        assertEquals(inlineTables(parsed).map { it.from + 2 }, inlineTables(moved).map { it.from })
        assertEquals(parsed.blockLines.mapNotNull { it.quoteStart?.plus(2) }, moved.blockLines.mapNotNull { it.quoteStart })
        assertEquals(parsed.marks, moved.marks.map { it.copy(from = it.from - 2, to = it.to - 2) })
        val restored = tablePresentation(moved, source)
        assertEquals(parsed.equations, restored.equations)
        assertEquals(parsed.marks, restored.marks)

        val changed = tablePresentation(parsed, source.replace("x^2", "z^3"))
        assertTrue(changed.equations.isEmpty())
        assertEquals(1, changed.diagrams.size)
        assertTrue(changed.debug.code.isEmpty())
        assertTrue(changed.links.isEmpty())
    }

    @org.junit.Test fun tablePresentationSurvivesPendingParse() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "# Before\n\n| A | B |\n| --- | --- |\n| café 😀 | 2 |\n\nAfter"
        val parsed = computeInlineMarkup(source, "table.md")
        val table = inlineTables(parsed).single()
        for (changed in listOf("\n" + source, source + "\n", source.replace("| 2 |", "| 300 |"), source.replace("| 2 |", "|  |"))) {
            val pending = tablePresentation(parsed, changed)
            val grid = inlineTables(pending).single()
            assertEquals(table.displayRows, grid.displayRows)
            assertEquals(table.rows.size, grid.rows.size)
            assertEquals("café 😀", grid.rows[1][0].value)
            assertTrue(pending.debug.code.isEmpty())
        }
        for (newline in listOf("\n", "\r\n")) {
            val original = source.replace("\n", newline)
            val parsedOriginal = computeInlineMarkup(original, "table.md")
            val before = inlineTables(parsedOriginal).single()
            val caret = before.from - newline.length
            val changed = original.replaceRange(caret, caret, newline)
            val grid = inlineTables(tablePresentation(parsedOriginal, changed)).single()
            assertEquals(before.from + newline.length, grid.from)
            assertEquals(original.substring(before.from, before.to), changed.substring(grid.from, grid.to))
            assertEquals(before.rows.first().first().line + 1, grid.rows.first().first().line)
        }
    }

    @Test fun sharedSmartEnterFixtures() {
        // Contract: .hickory-source/frontends/contract.md
        val loader = javaClass.classLoader!!
        val rules = SimpleEnterRules(loader.getResourceAsStream("enter-rules.json")!!.bufferedReader().use { it.readText() })
        val cases = JSONObject(loader.getResourceAsStream("enter-cases.json")!!.bufferedReader().use { it.readText() }).getJSONArray("cases")
        for (index in 0 until cases.length()) {
            val item = cases.getJSONObject(index); val before = item.getString("before"); val from = before.indexOf('¦'); val source = before.replace("¦", "")
            val plan = smartEnter(source, from, from, item.getString("path"), item.getString("unit"), item.getString("mode"), rules)
            val updated = source.replaceRange(plan.from, plan.to, plan.text)
            assertEquals(item.getString("name"), item.getString("after"), updated.substring(0, plan.caret) + "¦" + updated.substring(plan.caret))
        }
        val long = "x\n".repeat(32769) + "if ok:"
        assertEquals("\n", smartEnter(long, long.length, long.length, "x.py", "    ", "smart", rules).text)
    }

    @Test fun identifierNavigationAndWhitespace() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "THIS_IS_ONE_WORD HTTPServer42 café😀"
        assertEquals(16, simpleWordOffset(source, 0, true, false))
        assertEquals(4, simpleWordOffset(source, 0, true, true))
        assertEquals(7, simpleWordOffset(source, 4, true, true))
        assertEquals(5, simpleWordOffset(source, 7, false, true))
        assertEquals(21, simpleWordOffset(source, 17, true, true))
        assertEquals(27, simpleWordOffset(source, 21, true, true))
        assertEquals(29, simpleWordOffset(source, 27, true, true))
        assertEquals(34, simpleWordOffset(source, 30, true, true))
        assertEquals(7, simpleWordOffset("E\u0301clairCase", 0, true, true))
        assertEquals(0, simpleWordOffset("E\u0301clairCase", 7, false, true))
        assertEquals(0, simpleWordOffset("a\r\nb", 3, false, true))
        assertEquals(0, simpleWordOffset("", 0, false, true))
        assertEquals("\r\n  ", simpleNewlineText("root\r\n  café", 12))
        assertEquals("\n ", simpleNewlineText("  value\nnext", 1))
        assertEquals(19, simpleBackspaceStart("root\n    child\n       ", 22))
        assertNull(simpleBackspaceStart("word ", 5))
        assertNull(simpleBackspaceStart("\t", 1))
    }

    @Test fun detectedIndentationAndPartialTabStops() {
        // Contract: .hickory-source/frontends/contract.md
        assertEquals("    ", simpleIndent("root\n    one\n        two\n"))
        assertEquals("  ", simpleIndent("root\n  one\n    two\n"))
        assertEquals("\t", simpleIndent("root\n\tone\n\t\ttwo\n"))
        assertEquals("    ", simpleIndent("\n   \n"))
        val source = "root\n    child\n "
        assertEquals("   ", simpleTabText(source, source.length))
        assertEquals("    ", simpleTabText(source + "   ", source.length + 3))
        assertEquals("    ", simpleTabText("\n", 0))
        val edits = simpleTabEdits("one\ntwo", 0, 7)
        assertEquals(listOf("    ", "    "), edits.map { it.text })
        assertTrue(edits.all { it.from == it.to })
        val tabs = editorReplacements(emptyList(), emptyList(), "a\tb")
        assertEquals("a   b", editorDisplay("a\tb", tabs))
        assertEquals(2, editorSourceOffset(4, tabs))
    }

    @Test fun tableVerticalGoalSurvivesClampingUntilExplicitReset() {
        // Contract: .hickory-source/frontends/contract.md
        val goal = GridVerticalCaretGoal()
        assertEquals(80f, goal.position(80f)); assertEquals(80f, goal.position(6f)); assertEquals(80f, goal.position(60f))
        goal.reset(); assertEquals(6f, goal.position(6f))
        goal.reset(); assertEquals(0f, goal.position(0f)); assertEquals(0f, goal.position(30f))
    }
    @Test fun tableHorizontalArrowsLeaveInteriorAndSelectionsNative() {
        // Contract: .hickory-source/frontends/contract.md
        assertFalse(gridHorizontalExit(androidx.compose.ui.text.TextRange(2), 4, -1))
        assertFalse(gridHorizontalExit(androidx.compose.ui.text.TextRange(2), 4, 1))
        assertFalse(gridHorizontalExit(androidx.compose.ui.text.TextRange(0, 4), 4, -1))
        assertFalse(gridHorizontalExit(androidx.compose.ui.text.TextRange(0, 4), 4, 1))
        assertTrue(gridHorizontalExit(androidx.compose.ui.text.TextRange(0), 4, -1))
        assertTrue(gridHorizontalExit(androidx.compose.ui.text.TextRange(4), 4, 1))
        assertFalse(gridHorizontalExit(androidx.compose.ui.text.TextRange(0), 4, 1))
        assertFalse(gridHorizontalExit(androidx.compose.ui.text.TextRange(4), 4, -1))
    }
    @Test fun tableArrowEntryKeepsCollapsedCaret() {
        // Contract: .hickory-source/frontends/contract.md
        assertEquals(androidx.compose.ui.text.TextRange(2), gridCaretSelection("wide", 10f, 0) { 2 })
        assertEquals(androidx.compose.ui.text.TextRange(1), gridCaretSelection("x", 100f, 0) { 99 })
        assertEquals(androidx.compose.ui.text.TextRange(0), gridCaretSelection("", 100f, 0) { 99 })
        assertEquals(androidx.compose.ui.text.TextRange(4), gridCaretSelection("left", 0f, -1) { error("Not a vertical move") })
        assertEquals(androidx.compose.ui.text.TextRange(0), gridCaretSelection("right", 0f, 1) { error("Not a vertical move") })
    }
    @Test fun diffPresentationKeepsPatchTextLiteral() {
        // Contract: .hickory-source/frontends/contract.md
        val source = "```diff\n-old **text**\n+new **text**\n```"
        val snapshot = computeInlineMarkup(source, "workbook.md")
        assertEquals(listOf("diff-remove", "diff-add"), snapshot.marks.map { it.kind })
        assertEquals(source, snapshot.source)
        assertTrue(snapshot.debug.code.isEmpty())
    }
    @Test fun csvGridsAndContextualCodeLines() {
        // Contract: .hickory-source/frontends/contract.md
        val csv = "Name,Note\r\nCafé,\"two\nlines\"\r\nlast,"
        val grid = inlineTables(computeInlineMarkup(csv, "stock.csv"))
        assertEquals(1, grid.size)
        assertEquals(listOf(listOf("Name", "Note"), listOf("Café", "two\nlines"), listOf("last", "")), grid.single().rows.map { it.map { it.value } })
        val source = "| A | B |\n| --- | --- |\n| 1 | 2 |\n\n<h:table path=\"stock.csv\">\nName,Note\nPen,Blue\n</h:table>\n<h:file path=\"coupon.py\" language=\"python\">\ndef coupon():\n    return 1\n</h:file>\nProse"
        assertEquals(2, inlineTables(computeInlineMarkup(source, "workbook.md")).size)
        assertNull(inlineDebugPath(source, "workbook.md", 12))
        assertNull(inlineDebugPath(source, "workbook.md", 0))
        assertEquals("coupon.py", inlineDebugPath(source, "workbook.md", 8, true))
        assertEquals("coupon.py", inlineDebugPath(source, "workbook.md", 10))
        assertNull(inlineDebugPath("```xml\n<h:file path=\"fake.py\">\nprint(1)\n</h:file>\n```", "workbook.md", 2))
    }
    @Test fun markdownTableProjectionRetainsSourceAndFollowingLineOffsets() {
        val source = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\r\nBefore 😀\r\n| A | B |\r\n| --- | ---: |\r\n| café | a\\|b |\r\nAfter\r\n```md\r\n| X | Y |\r\n| --- | --- |\r\n```\r\n</h:doc>"
        val tables = inlineTables(computeInlineMarkup(source, "workbook.md"))
        assertEquals(1, tables.size)
        val table = tables.single()
        assertEquals(listOf(listOf("A", "B"), listOf("café", "a|b")), table.rows.map { row -> row.map { it.value } })
        assertEquals("| A | B |\r\n| --- | ---: |\r\n| café | a\\|b |", source.substring(table.from, table.to))
        val replacements = editorReplacements(emptyList(), tables)
        val display = editorDisplay(source, replacements)
        assertFalse(display.contains("| A | B |"))
        assertEquals(source.indexOf("After"), editorSourceOffset(display.indexOf("After"), replacements))
        assertEquals(display.indexOf("After"), editorDisplayOffset(source.indexOf("After"), replacements))
        assertEquals(source, editorDisplay(source, emptyList()))
        assertEquals("AA", tableColumnName(26))
    }

    @Test fun languageCacheMapsUnchangedUtf16Regions() {
        val original = "def f():\n    value = 1\n"
        val spans = listOf(NativeLanguageSpan(0, 3, "keyword"), NativeLanguageSpan(13, 18, "variable"))
        val inserted = "# 😀\n" + original
        val shifted = rebaseNativeTokens(spans, original, inserted)
        assertEquals(listOf(5, 18), shifted.map { it.from })
        assertEquals(spans, rebaseNativeTokens(shifted, inserted, original))
        assertEquals(listOf(spans[0]), rebaseNativeTokens(spans, original, "def f():\n  other = 1\n"))
        assertEquals(NativeLanguageSpan(13, 19, "variable"), rebaseNativeTokens(spans, original, "def f():\n    valxue = 1\n").last())
        assertTrue(rebaseNativeTokens(spans, original, "").isEmpty())
        assertEquals(spans, rebaseNativeTokens(spans, original, original))
    }

    @OptIn(kotlinx.coroutines.DelicateCoroutinesApi::class, kotlinx.coroutines.ExperimentalCoroutinesApi::class)
    @Test fun realNativeLanguageChannel() {
        val origin = System.getenv("HICKORY_NATIVE_LSP_ORIGIN")
        org.junit.Assume.assumeTrue("Set HICKORY_NATIVE_LSP_ORIGIN for the real backend witness", !origin.isNullOrEmpty())
        val dispatcher = kotlinx.coroutines.newSingleThreadContext("native-language-witness")
        try { kotlinx.coroutines.runBlocking(dispatcher) {
            val scope = kotlinx.coroutines.CoroutineScope(dispatcher + kotlinx.coroutines.SupervisorJob())
            val file = FileNode("native-language-check.py", "native-language-check.py", false, emptyList(), null, null)
            val buffer = DocumentBuffer(file, FileText("counter = 1\nprint(counter)\n", "base"))
            val service = NativeLanguage(Engine(origin!!), buffer, scope); buffer.language = service
            try {
                service.start()
                for (attempt in 0 until 100) { if (service.tokens.isNotEmpty()) break; androidx.compose.runtime.snapshots.Snapshot.sendApplyNotifications(); kotlinx.coroutines.delay(100) }
                assertTrue(service.status, service.tokens.isNotEmpty())
                buffer.state.edit { selection = androidx.compose.ui.text.TextRange(2) }
                service.inspect(); assertTrue("Real Python hover should describe counter", service.hover.isNotEmpty())
                buffer.state.edit { replace(0, length, "counter = 1\ncou"); selection = androidx.compose.ui.text.TextRange(length) }
                androidx.compose.runtime.snapshots.Snapshot.sendApplyNotifications()
                service.complete(); assertTrue(service.status, service.suggestions.any { it.label == "counter" })
            } finally { service.close(); scope.coroutineContext[kotlinx.coroutines.Job]?.cancel() }
        } } finally { dispatcher.close() }
    }
    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test fun nativeSourceEditsAreOneUndoAndRejectStaleAndReadonly() {
        val source = "name=12\nname=34\n"
        val file = FileNode("search.txt", "search.txt", false, emptyList(), null, null)
        val buffer = DocumentBuffer(file, FileText(source, "base"))
        val edits = nativeSearch(NativeSearchRequest(source, "name=(\\d+)", "$1", true, true)).edits
        val published = mutableListOf<List<NativeSourceEdit>>()
        buffer.sourceEdited = { expected, replacements, _ ->
            assertEquals(source, expected)
            published.add(replacements)
        }
        assertTrue(buffer.applySourceEdits(edits, source)); assertEquals("12\n34\n", buffer.text)
        assertFalse(buffer.applySourceEdits(edits, source))
        buffer.state.undoState.undo(); assertEquals(source, buffer.text)
        val restore = listOf(NativeSourceEdit(0, 0, "a"), NativeSourceEdit(0, 0, "🐝"))
        assertTrue(buffer.applySourceEdits(restore, source, fromMountedEditor = true))
        assertEquals("a🐝$source", buffer.text)
        assertEquals(listOf(edits), published)
        val generated = DocumentBuffer(file.copy(generatedBy = "owner"), FileText(source, "base"))
        assertFalse(generated.applySourceEdits(edits, source)); assertEquals(source, generated.text)
        assertTrue(generated.selectSourceRange(8, 12, source)); assertEquals(8, generated.state.selection.min)
    }
    @Test fun markdownBlockMarkersRevealSourceAndCopyQuoteContents() {
        val source = "Intro\n> first 😀\n> second\n\n+ Bullet\n7) Ordered\n- [x] Task\n```md\n> raw\n- raw\n```"
        val snapshot = computeInlineMarkup(source, "blocks.md")
        fun projection(caret: Int?) = editorReplacements(emptyList(), emptyList(), source,
            markdown = snapshot.renderedBlockLines(caret).flatMap { it.markers })
        val replacements = projection(null)
        val display = editorDisplay(source, replacements)
        val from = editorDisplayOffset(source.indexOf("first"), replacements)
        val to = editorDisplayOffset(source.indexOf("second") + 3, replacements)
        assertEquals("first 😀\nsec", display.substring(from, to))
        assertTrue(display.contains("• Bullet\n7. Ordered\n☑ Task"))
        assertTrue(display.contains("```md\n> raw\n- raw\n```"))
        val activeQuote = editorDisplay(source, projection(source.indexOf("second")))
        assertTrue(activeQuote.contains("> first 😀\n> second\n"))
        assertTrue(activeQuote.contains("• Bullet\n7. Ordered\n☑ Task"))
        assertTrue(editorDisplay(source, projection(source.indexOf("[x]"))).contains("- [x] Task"))
        assertEquals(source, snapshot.source)
    }

    @Test fun authoredProseBreaksAreDisplayOnly() {
        val source = "First row\ncontinues here.\n\n```text\ncode\nstays\n```\n"
        val parsed = computeInlineMarkup(source, "book.md")
        assertEquals(listOf(source.indexOf('\n')), parsed.proseBreaks)
        val replacements = editorReplacements(emptyList(), emptyList(), source, proseBreaks = parsed.proseBreaks)
        assertEquals(source.replaceFirst("\n", " "), editorDisplay(source, replacements))
        assertEquals(source.indexOf("continues"), editorSourceOffset(source.indexOf("continues"), replacements))
        assertEquals(source, parsed.source)
        val changed = "First row\ncontinues\n here.\n\n```text\ncode\nstays\n```\n"
        val pending = tablePresentation(parsed, changed)
        assertEquals(listOf(changed.indexOf('\n'), changed.indexOf('\n', changed.indexOf('\n') + 1)), pending.proseBreaks)
        assertEquals(changed, pending.source)
    }

    @Test fun inlineMarkupKeepsSourceCoordinatesAndLiteralPayloads() {
        val source = "# Heading\r\n**bold** and `**literal**`\r\n| Name | Value |\r\n| --- | --- |\r\n| 😀 | a\\|b |\r\n```md\r\n# raw\r\n```\r\n<h:math>\r\nx^2\r\n</h:math>\r\n"
        val result = computeInlineMarkup(source, "source.md")
        assertEquals(4, inlineLineAt(source.indexOf("😀"), result.lineStarts))
        assertEquals(source, result.source); assertEquals(1, result.marks.count { it.kind == "heading" }); assertEquals(1, result.marks.count { it.kind == "strong" })
        assertEquals(listOf("Name", "Value", "😀", "a|b"), result.cells.map { it.value })
        assertEquals("😀", source.substring(result.cells[2].from, result.cells[2].to))
        assertFalse(result.cells.any { it.value.contains('\r') }); assertEquals(1, result.equations.size)
        assertEquals("\r\nx^2\r\n", result.equations[0].body)
        assertTrue(computeInlineMarkup("$5 and $6", "money.md").equations.isEmpty())
        assertTrue(computeInlineMarkup(source, "code.py").marks.isEmpty()); assertEquals("a\\|b", inlineCellText("a|b"))
    }
    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test fun inlineCSVRetainsQuotedMultilineRanges() {
        val body = "\nName,Value\r\n\"a,b\",\"two\nlines\"\r\nlast,"
        val cells = inlineCSVCells(body, 0, 10, ",")
        assertEquals(listOf("Name", "Value", "a,b", "two\nlines", "last", ""), cells.map { it.value })
        assertEquals(2, inlineCells("| ``a|`b`` | c |", 0, 0).size)
        assertEquals(4, cells.last().line)
        assertEquals("\"a,\"\"b\"", inlineCellText("a,\"b", "csv"))
        assertTrue(inlineCSVCells("\"unterminated", 0, 0, ",").isEmpty())
    }
    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test fun inlineCellEditsAreSourceGuardedAndUndoable() {
        val source = "# Heading\n\n| A | B |\n| --- | --- |\n| x | y |\n"
        val buffer = DocumentBuffer(FileNode("styled.md", "styled.md", false, emptyList(), null, null), FileText(source, "base"))
        val cell = computeInlineMarkup(source, "styled.md").cells.last()
        assertTrue(buffer.applySourceEdits(listOf(NativeSourceEdit(cell.from, cell.to, inlineCellText("a|b"))), source))
        assertEquals(source.replace("| x | y |", "| x | a\\|b |"), buffer.text)
        assertFalse(buffer.applySourceEdits(listOf(NativeSourceEdit(cell.from, cell.to, "stale")), source))
        buffer.state.undoState.undo(); assertEquals(source, buffer.text)
    }
    @Test fun languageDiagnosticPositionsRequireCurrentVersion() {
        val item = JSONObject().put("message", "error").put("range", JSONObject().put("start", JSONObject().put("line", 0).put("character", 3)).put("end", JSONObject().put("line", 0).put("character", 4)))
        val params = JSONObject().put("diagnostics", org.json.JSONArray().put(item))
        assertNull(decodeNativeDiagnostics(params, "😀 x", 2).first().from)
        params.put("version", 1); assertNull(decodeNativeDiagnostics(params, "😀 x", 2).first().from)
        params.put("version", 2); assertEquals(3, decodeNativeDiagnostics(params, "😀 x", 2).first().from)
        assertEquals("hick:///a%20space.py", languageURI("a space.py"))
        assertNull(languageOffset("😀 x", JSONObject().put("line", 0).put("character", 5)))
    }
    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test fun multipleSelectionsReplaceAndUndoAtomically() {
        val source = "one one"
        val buffer = DocumentBuffer(FileNode("multi.txt", "multi.txt", false, emptyList(), null, null), FileText(source, "base"))
        assertTrue(buffer.selectMultiple(listOf(NativeSourceEdit(0, 3, ""), NativeSourceEdit(4, 7, "")), source))
        assertTrue(buffer.replaceMultiple("two")); assertEquals("two two", buffer.text)
        assertEquals(listOf(3, 7), buffer.multiRanges.map { it.from })
        buffer.state.undoState.undo(); assertEquals(source, buffer.text)
        assertFalse(buffer.selectMultiple(listOf(NativeSourceEdit(0, 3, ""), NativeSourceEdit(1, 4, "")), source))
    }
    @Test fun mountedSearchLiteralWindowsPreserveUnicodeAndRejectPartialDenseResults() = kotlinx.coroutines.runBlocking {
        val query = "𐐨needle"
        val source = "a".repeat(65_533) + "𐐀NEEDLE" + "a".repeat(65_535) + query
        val windows = mutableListOf<IntRange>()
        suspend fun find(text: String, needle: String) = searchLiteralWindows(
            text.length, NativeSearchRequest("", needle, "change", false, false),
            { cut -> if (cut < text.length && text[cut].isLowSurrogate()) cut - 1 else cut },
            { start, end -> windows.add(start until end); text.substring(start, end) },
            { _, _, _, _ -> error("Caseless matching belongs to the platform.") },
        )
        val found = find(source, query)
        assertEquals(nativeSearch(NativeSearchRequest(source, query, "change", false, false)), found)
        assertEquals(listOf(65_533, source.length - query.length), found.edits.map { it.from })
        assertTrue(windows.size >= 2 && windows.all { it.count() < source.length })
        assertEquals(tooManyNativeMatches, find("a".repeat(10_001), "A"))
    }
    @Test fun nativeSearchUnicodeCapturesAndRefusals() {
        val request = NativeSearchRequest("😀 NAME=12\nname=34\n", "name=(\\d+)", "$1 $$ $&", false, true)
        val result = nativeSearch(request)
        assertEquals(listOf(3, 11), result.edits.map { it.from })
        assertEquals(listOf("12 $ NAME=12", "34 $ name=34"), result.edits.map { it.text })
        assertTrue(nativeSearch(request.copy(query = "[")).error.isNotEmpty())
        assertTrue(nativeSearch(request.copy(query = "^")).edits.isEmpty())
        assertTrue(nativeSearch(request.copy(regex = false, query = "\\n")).edits.isEmpty())
        val many = nativeSearch(request.copy(source = "a".repeat(10_001), query = "a", regex = false))
        assertTrue(many.error.isNotEmpty()); assertTrue(many.edits.isEmpty())
        assertFalse(validSourceEdits(listOf(NativeSourceEdit(4, 20, "")), 5))
    }
    @Test fun foldProjectionPreservesSourceAndOffsets() {
        val source = "😀 header\n\tchild\n        nested\n\nnext\n"
        val ranges = simpleFoldRanges(source)
        assertEquals(listOf(0, 1), ranges.map { it.line })
        assertEquals(listOf("\n\tchild\n        nested", "\n        nested"), ranges.map { source.substring(it.from, it.to) })
        val display = foldDisplay(source, ranges)
        assertEquals("😀 header …\n\nnext\n", display)
        assertEquals(source.indexOf("next"), foldSourceOffset(display.indexOf("next"), ranges))
        assertEquals(source, foldDisplay(source, emptyList()))
        assertTrue(simpleFoldRanges("one\ntwo\n").isEmpty())
    }
    @Test fun agentHistoryKeepsTheBranchBoundaryAndSidebar() {
        val session = AgentSession()
        session.messageForks = true
        session.turns = listOf(
            AgentTurn("root", "Original", "Reply", null, "ok"),
            AgentTurn("sibling", "Original follow-up", null, null, "ok", parentID = "root"),
            AgentTurn("fork", "Fork", null, null, "ok", parentID = "root", parentIsUser = true)
        )
        session.select("fork")
        assertEquals(listOf("root" to true, "fork" to false), session.transcript.map { it.first.id to it.second })
        session.select("root", false)
        assertEquals(listOf(false), session.transcript.map { it.second })
        session.select(null)
        assertTrue(session.transcript.isEmpty())
        assertEquals(listOf("files", "agent-history"), PaneLayout.workspaceDefault().nodes["files-group"]?.tabs)
        val workspace = Workspace()
        workspace.agent.turns = session.turns
        workspace.agent.messageForks = true
        workspace.openConversation("fork")
        val first = workspace.active!!
        val firstSession = workspace.agentSession(first)!!
        firstSession.prompt = "Keep this draft"
        workspace.openConversation("fork")
        assertEquals(first, workspace.active)
        assertEquals(1, workspace.conversations.size)
        assertTrue(formattedToolJSON("{\"value\":9007199254740993123,\"ok\":true}").contains("\n  \"value\": 9007199254740993123"))
        assertEquals("plain output", formattedToolJSON("plain output"))
        workspace.openConversation("sibling")
        val second = workspace.active!!
        assertTrue(first != second)
        assertTrue(firstSession !== workspace.agentSession(second))
        assertEquals("fork", firstSession.tip)
        assertEquals("Keep this draft", firstSession.prompt)
        assertEquals("sibling", workspace.agentSession(second)?.tip)
        assertEquals(SourceTabIdentity.Utility("agent"), tabIdentity(first))
        assertEquals(SourceTabIdentity.Source("agent"), tabIdentity(sourceTab("agent")))
        workspace.close(first)
        assertTrue(workspace.layout.groups().any { first in it.tabs })
    }

    @Test fun sharedLayoutScenarios() {
        val fixture = javaClass.classLoader!!.getResource("layout-cases.json")!!.readText()
        val decoded = JSONObject(fixture)
        val points = decoded.getJSONArray("edgeCases")
        for (i in 0 until points.length()) {
            val point = points.getJSONObject(i)
            assertEquals(if (point.isNull("edge")) null else point.getString("edge"), dropEdge(point.getDouble("x"), point.getDouble("y")))
        }
        val scenarios = decoded.getJSONArray("cases")
        for (index in 0 until scenarios.length()) {
            val scenario = scenarios.getJSONObject(index); var layout = PaneLayout()
            val steps = scenario.getJSONArray("steps")
            for (stepIndex in 0 until steps.length()) {
                val step = steps.getJSONObject(stepIndex)
                val group = if (step.has("target")) step.getString("target") else if (step.has("group")) layout.groups()[step.getInt("group")].id else ""
                layout = when (step.getString("op")) {
                    "open" -> layout.activate(step.getString("tab"), group)
                    "move" -> layout.move(step.getString("tab"), group, step.optString("before").takeIf { it.isNotEmpty() })
                    "dock" -> layout.dock(step.getString("tab"), group, step.getString("edge"), step.getString("id"))
                    "affinity" -> layout.openAdjacent(step.getString("tab"), group, step.getString("edge"), step.getString("id"))?.first ?: layout
                    "remove" -> layout.remove(step.getString("tab"))
                    "split" -> layout.split(group, step.getString("axis"), step.getString("id"))
                    else -> error("Unknown shared operation")
                }
            }
            val expected = scenario.getJSONArray("expected")
            val actual = layout.groups().map { it.tabs }
            val wanted = (0 until expected.length()).map { group -> val tabs = expected.getJSONArray(group); (0 until tabs.length()).map(tabs::getString) }
            assertEquals(scenario.getString("name"), wanted, actual)
            fun axes(id: String): List<String> {
                val node = layout.nodes.getValue(id)
                return if (node.axis == null) emptyList() else listOf(node.axis) + axes(node.first!!) + axes(node.second!!)
            }
            if (scenario.has("axes")) {
                val expectedAxes = scenario.getJSONArray("axes")
                assertEquals((0 until expectedAxes.length()).map(expectedAxes::getString), axes(layout.rootID))
            }
            layout.groups().forEach { assertTrue(it.active == null || it.active in it.tabs) }
        }
    }
    @Test fun documentAndPlainFileReadsUseTheirOwningEndpoints() = kotlinx.coroutines.runBlocking {
        for (managed in listOf(true, false)) {
            val server = java.net.ServerSocket(0, 1, java.net.InetAddress.getByName("127.0.0.1"))
            server.soTimeout = 5000
            val requested = java.util.concurrent.CompletableFuture<String>()
            val worker = Thread {
                try {
                    server.use { listener -> listener.accept().use { socket ->
                        socket.soTimeout = 5000
                        val reader = socket.getInputStream().bufferedReader()
                        val first = reader.readLine()
                        while (!reader.readLine().isNullOrEmpty()) { }
                        val json = if (managed) """{"source":"# Readable source"}""" else """{"content":"Plain text","hash":"plain-hash"}"""
                        val bytes = json.toByteArray(Charsets.UTF_8)
                        socket.getOutputStream().apply {
                            write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: ${bytes.size}\r\nConnection: close\r\n\r\n".toByteArray())
                            write(bytes); flush()
                        }
                        requested.complete(first)
                    } }
                } catch (failure: Throwable) { requested.completeExceptionally(failure) }
            }.apply { isDaemon = true; start() }
            try {
                val file = FileNode("notes", if (managed) "notes.md" else "notes.txt", false, emptyList(), if (managed) "managed" else null, null)
                val text = Engine("http://127.0.0.1:${server.localPort}").file(file)
                assertEquals(if (managed) "# Readable source" else "Plain text", text.content)
                assertEquals(if (managed) "" else "plain-hash", text.hash)
                assertEquals(if (managed) "GET /api/docs/managed HTTP/1.1" else "GET /api/file?path=notes.txt HTTP/1.1", requested.get(5, java.util.concurrent.TimeUnit.SECONDS))
            } finally { server.close(); worker.join(5000) }
        }
    }
    @Test fun invalidMoveRetainsDocument() {
        val layout = PaneLayout().activate("notes.md", "document-group")
        assertEquals(layout, layout.move("notes.md", "missing"))
    }
}
</ui:copy>

## Exercise native launch validation and late events

The line breakpoint witness edits a relocated marker, checks the original
wire coordinate, and verifies that clearing a log message retains the hit condition.

The exception filter witness confirms the initial adapter choice and accepts
only the session’s matching edit receipt. Rejection retains the prior choice.
A conditional change replaces the corresponding unconditional filter and
the receipt must confirm the exact condition before the controls update.

The disassembly witness sends an exact pause and frame identity, ignores a
reply for a different frame, and rejects a late reply after the next stop.

The module witness covers replies from a different session or request, retains
the last reading on refresh failure, and clears it when the session ends.

The focused Android witnesses use real HTTP requests to a local fixture for profile resolution, then capture only the socket send seam while driving the session state. They check source expectations, conditions carried to moved breakpoints, cross-file stops, stale-session refusal, evaluation frame identity and Stop during pending launch. HICKORY_NATIVE_DEBUG_ORIGIN enables the separate real-engine/adapter witness. These checks do not establish touch geometry or IME behavior.

Thread witnesses bind rows to the exact paused generation and latest request,
exercise delayed lists and failed selections without replacing frames, and keep
the selected request alive through its authoritative stopped/list pair. A pure
decoder checks duplicate/malformed rows and exact unsigned stop identity. Value
admission separately rejects old evaluation requests, stops, threads and frames;
an obsolete frame row cannot navigate the newer stack. Socket-send seams check
the host controller, not physical selection or adapter completeness.

Launch replies also carry the exact serialized start identity. The same-document
relaunch witness rejects an older Started/build/failure, cleans up only known
retired owned starts once, and refuses foreign or evicted identities. Bounding
that cleanup authority prevents a retained UI controller from accumulating an
unlimited session-control registry.

The selected-frame witness refuses held locals from a different frame/request,
retains readable history with explicit stack/scope errors, and prevents stale
historical frames from navigating or evaluating. The optional live thread
channel uses the shared real-engine `debug.py` fixture with an active named
worker and marker. It must select worker/main, read real selected-frame locals,
evaluate their distinct values, survive an unavailable expression and retain
the source bytes. It is not executed unless `HICKORY_NATIVE_DEBUG_ORIGIN` names
that isolated fixture; a skipped case establishes no acceptance.

Executed on 2026-11-15: the complete Android Kotlin app compiles and all nine
selected debugger model/protocol cases pass. They exercise
launch identity/retired ownership, signed identities, scoped thread/frame/value
admission, independent provider refusals, observable frame selection, captured
source binding and delayed reveal retirement after source/caret/scroll changes.
Missing, old and malformed protocol catalogs refuse before any Start and retain
the editor. Both real-engine native channels also pass against the shared
debugpy 1.8.22 fixture after protocol-2 admission (11 cases, zero failures/skips).
The live thread case selects the active worker and main thread, reads real
selected-frame locals, evaluates their distinct values, retains the selector and
stack after an unavailable expression, stops the session and preserves source
bytes/TextFieldState. The earlier live case covers breakpoint/step/watch/Stop.

The executed command uses the isolated fixture's current origin:

```sh
HICKORY_NATIVE_DEBUG_ORIGIN="$FIXTURE_ORIGIN" target/simple-android-gradle \
  :app:compileDebugKotlin :app:testDebugUnitTest \
  --tests com.hickorydocs.simple.NativeDebugTest
```

The repository launcher used Gradle
9.3.1, Kotlin 2.2.21 and JetBrains JVM 25.0.4 on macOS 26.6/aarch64. These are
real engine-to-native-controller checks; physical gutter/popover input, IME and
accessibility acceptance remain unexecuted. Positive adapter source references
explicitly lack a connected source reader in this slice.

The protocol 3 source-bound intentions, receipt admission, scoped movement,
recursive values and resource lineage checkpoint compiled in full on
2026-11-16. The command above executed all 20 `NativeDebugTest` methods against
a fresh isolated protocol 3 engine: 20 passed, zero skipped. Sixteen focused
model/protocol methods covered stale same-line conditions, source edits,
malformed receipts, missing pause authority, refusal versus retired movement,
reference reuse, inspector lifetime, and identical-byte resource transitions.

The four actual engine/controller methods exercised legacy launch/step/eval/Stop,
worker-thread selection and recursive dictionary/list values, the literal
`literal %2F λ?#.py` launch and live condition with dirty-source refusal, and a
paused-source resource move followed by reviewed/published menu Undo and fresh
condition binding. The worker dictionary's quoted `items` child expanded through
list index zero to dictionary `value = 41`. The resource flow preserved the same
editor, selection, scroll and undo; source positions and condition effects were
retired during the move, and an old bound receipt was not reused after restore.
The literal sibling remained present during that resource flow, exercising the
physical-input versus portable-output namespace boundary together.

The correlated-failure method retires every bound receipt and pending ticket,
rejects held other-source and ticketless statuses, and preserves the reported
pause. The final 20-method run executed this method together with all four live
flows, rather than counting optional live skips as acceptance.

These are real engine-to-native-controller checks with model-level UI guards.
Physical gutter/popover input, keyboard/IME and accessibility acceptance remain
unexecuted; the connected positive adapter-source reader also remains absent.

The direct Run witness serves a profile catalog over loopback. It checks that
a matching program takes precedence over another default and that Run sends
the saved source and catalog fingerprint to the terminal route.

<ui:copy id="simple-android-debug-witnesses">
class NativeDebugTest {
    @Test(timeout = 45000) fun liveAuthoredFsharpScriptRunsInline() = kotlinx.coroutines.runBlocking {
        val origin = System.getenv("HICKORY_NATIVE_FSHARP_RUN_ORIGIN")
        org.junit.Assume.assumeNotNull(origin)
        val engine = Engine(origin!!)
        val file = engine.files().second.single { it.path == "Scripts.md" }
        val loaded = engine.file(file)
        val buffer = DocumentBuffer(file, loaded)
        val debug = NativeDebugger(engine, this)
        val editor = buffer.state
        val launch = inlineDebugContext(loaded.content, file.path).runOnly.entries.single()
        try {
            var terminal: String? = null
            debug.prepare(buffer, line = launch.key, run = { terminal = it })
            assertNotNull(debug.message, terminal)
            val outputLine = inlineLaunchEnd(loaded.content, launch.key)
            kotlinx.coroutines.withTimeout(20000) {
                while (buffer.terminalOutput[outputLine]?.contains("fsi-profile:two words") != true) {
                    kotlinx.coroutines.delay(50)
                }
            }
            assertSame(editor, buffer.state)
            assertEquals(loaded.content, buffer.text)
            assertEquals(loaded.content, engine.file(file).content)
            assertEquals("idle", debug.status)
        } finally {
            debug.close()
        }
    }

    @Test fun fsharpScriptsOfferRunWithoutDebug() {
        val script = "printfn \"Hello\""
        val authored = "<h:file path=\"scripts/Main.FSX\">\n$script\n</h:file>"
        for ((path, source, target) in listOf(Triple("Main.FSX", script, "Main.FSX"), Triple("Notes.md", authored, "scripts/Main.FSX"))) {
            val context = inlineDebugContext(source, path)
            assertEquals(mapOf(0 to target), context.runOnly)
            assertTrue(context.launch.isEmpty())
            assertTrue(context.code.isEmpty())
            assertEquals(target, inlineDebugPath(source, path, 0, launch = true, run = true))
            assertNull(inlineDebugPath(source, path, 0, launch = true))
        }
    }
    @Test fun testOnlyProviderOffersBreakpointsWithoutStandaloneLaunch() {
        val code = "val answer = 42"
        for ((path, source, line) in listOf(
            Triple("Checks.KT", code, 0),
            Triple("Tests.md", "<h:file path=\"src/test/kotlin/Checks.kt\">\n$code\n</h:file>", 1),
        )) {
            val context = inlineDebugContext(source, path)
            assertEquals(setOf(line), context.code.keys)
            assertTrue(context.launch.isEmpty())
            assertFalse(context.canLaunchStandaloneAt(line))
        }
        val mixed = inlineDebugContext(
            "<h:file path=\"Checks.kt\">\n$code\n</h:file>\n<h:file path=\"main.fs\">\nlet answer = 42\n</h:file>",
            "Tests.md",
        )
        assertFalse(mixed.canLaunchStandaloneAt(1))
        assertEquals("main.fs", mixed.launch[3])
        assertTrue(mixed.canLaunchStandaloneAt(4))
    }
    private fun file() = FileNode("main.py", "main.py", false, emptyList(), null, null)
    @Test fun directRunUsesTheMatchingSavedApplicationWithoutStartingTheDebugger() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        val requests = java.util.concurrent.LinkedBlockingQueue<JSONObject>()
        fun route(path: String, reply: JSONObject) {
            listener.createContext(path) { exchange ->
                requests.add(JSONObject(exchange.requestBody.bufferedReader().use { it.readText() }))
                val bytes = reply.toString().toByteArray()
                exchange.sendResponseHeaders(200, bytes.size.toLong())
                exchange.responseBody.use { it.write(bytes) }
            }
        }
        val profiles = org.json.JSONArray("""[
            {"id":"other","name":"Other","program":"other.py","can_run":true,"default":true},
            {"id":"main","name":"Main","program":"main.py","can_run":true},
            {"id":"attach","name":"Attach","can_run":false,"can_debug":true}
        ]""")
        val catalog = JSONObject().put("viewed", "main.py").put("workspace", "/fixture")
            .put("profiles", profiles).put("fingerprint", "current")
        route("/api/launch-profiles", catalog)
        route("/api/launch-profiles/run", JSONObject().put("id", "run-terminal"))
        listener.start()
        val debug = NativeDebugger(Engine("http://127.0.0.1:${listener.address.port}"), this)
        val sent = mutableListOf<JSONObject>()
        debug.emitForTest = { sent.add(it) }
        val buffer = DocumentBuffer(FileNode("main.py", "main.py", false, emptyList(), null, null), FileText("print(42)\n", "saved"))
        try {
            var terminal: String? = null
            debug.prepare(buffer, run = { terminal = it })
            assertEquals("run-terminal", terminal)
            assertEquals(buffer.text, requests.remove().getString("expected_source"))
            val run = requests.remove()
            assertEquals(buffer.text, run.getString("expected_source"))
            assertEquals("main", run.getJSONObject("profile").getString("id"))
            assertEquals("current", run.getJSONObject("profile").getString("fingerprint"))
            assertTrue(sent.isEmpty())
            assertEquals("idle", debug.status)

            debug.prepare(buffer, chooseProfile = true, run = { terminal = it })
            requests.remove()
            debug.runProfile(debug.commandProfiles.first { it.getString("id") == "other" }, buffer) { terminal = it }
            assertEquals("other", requests.remove().getJSONObject("profile").getString("id"))
            catalog.put("fingerprint", "fresh")
            debug.prepare(buffer, run = { terminal = it })
            requests.remove()
            val repeated = requests.remove().getJSONObject("profile")
            assertEquals("other", repeated.getString("id"))
            assertEquals("fresh", repeated.getString("fingerprint"))
            profiles.remove(0)
            debug.prepare(buffer, run = { terminal = it })
            requests.remove()
            assertTrue(requests.isEmpty())
            assertTrue(debug.message.contains("previous Run profile is unavailable"))

            profiles.put(JSONObject().put("id", "persisted").put("name", "Persisted").put("can_run", true))
            catalog.put("workspace", "/reopened-fixture")
                .put("previous_profiles", JSONObject().put("run", "persisted"))
            debug.prepare(buffer, run = { terminal = it })
            requests.remove()
            val fromEngine = requests.remove().getJSONObject("profile")
            assertEquals("persisted", fromEngine.getString("id"))
            assertEquals("fresh", fromEngine.getString("fingerprint"))
        } finally {
            debug.close()
            listener.stop(0)
        }
    }

    private suspend fun threadDebugger(protocol:Any?=3,adopt:Boolean=true,notices:Any?=null,runTo:Boolean=false,source:String="value = 1\n",block:suspend(NativeDebugger,MutableList<JSONObject>)->Unit)=kotlinx.coroutines.coroutineScope{
        val listener=com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1",0),0)
        listener.createContext("/api/launch-profiles"){exchange->val payload=JSONObject("""{"profiles":[{"id":"python","name":"Python","can_debug":true,"program":"main.py"}],"fingerprint":"current"}""");if(protocol!=null)payload.put("debug_protocol",protocol);if(notices!=null)payload.put("notices",notices);val bytes=payload.toString().toByteArray();exchange.sendResponseHeaders(200,bytes.size.toLong());exchange.responseBody.use{it.write(bytes)}};listener.start()
        val debug=NativeDebugger(Engine("http://127.0.0.1:${listener.address.port}"),this);val requests=mutableListOf<JSONObject>();debug.emitForTest={requests.add(it)}
        try{debug.prepare(DocumentBuffer(file(),FileText(source,"saved")));if(adopt)debug.receive(JSONObject("""{"event":"started","doc":"hick:///main.py","session":"ours","breakpoints":[],"capabilities":{"frame_locals":true}}""").apply{getJSONObject("capabilities").put("run_to",runTo).put("force_run_to",runTo)}.put("request_id",requests.last().getString("request_id")).put("source_hash",requests.last().getString("source_hash")));block(debug,requests)}finally{debug.close();listener.stop(0)}
    }
    private fun threadStop(stop:Long,thread:Long,frame:Long)=JSONObject("""{"event":"stopped","session":"ours","line":0,"frames":[{"name":"frame","source":"main.py","source_line":0}],"variables":[{"name":"value","value":"retained"}]}""").put("stop",stop).put("thread",thread).apply{getJSONArray("frames").getJSONObject(0).put("id",frame)}
    private fun threadReply(request:String,stop:Long,thread:Long)=JSONObject("""{"event":"threads","session":"ours","threads":[{"id":10,"name":"Main"},{"id":20,"name":"Worker"}]}""").put("stop",stop).put("selected",thread).put("request_id",request)
    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test fun resourceLineageRejectsIdenticalByteOccupantsAndRetainsExecutionEditor()=kotlinx.coroutines.runBlocking{
        val background=kotlinx.coroutines.CoroutineScope(kotlinx.coroutines.SupervisorJob()+kotlinx.coroutines.Dispatchers.Unconfined)
        try{threadDebugger{debug,requests->
            val workspace=Workspace(background);workspace.engine=Engine("http://127.0.0.1:1");workspace.debugger=debug
            val primary=debug.sourceEditor("main.py")!!;val text=primary.text;val peerFile=FileNode("peer.py","peer.py",false,emptyList(),null,null);val peer=DocumentBuffer(peerFile,FileText(text,"saved"));workspace.buffers["main.py"]=primary;workspace.buffers["peer.py"]=peer;workspace.rootFiles=listOf(file(),peerFile);workspace.show("main.py")
            primary.state.edit{append("# prior edit\n")};primary.state.undoState.undo();primary.state.edit{selection=androidx.compose.ui.text.TextRange(2)};primary.sourceScroll.scrollTo(7);val state=primary.state;assertTrue(state.undoState.canRedo)
            debug.receive(threadStop(1,10,7));workspace.revealDebug("main.py",0);val held=primary.debugRevealCurrent;assertTrue(held());assertTrue(debug.sourceMatches(primary));assertFalse(debug.sourceMatches(peer))
            fun source(id:String)=ResourceSource(id,text)
            fun adopt(patches:List<ResourceEditorPatch>,restoring:Map<String,DocumentBuffer> = emptyMap()){
                val expected=patches.associate{patch->patch.path to (patch.after?.let{ResourceSaved("file",it.text,debugHash(it.text),false,false,null)} ?: ResourceSaved("missing"))}
                val files=patches.mapNotNull{patch->patch.after?.let{ResourcePublishedFile(FileNode(patch.path,patch.path,false,emptyList(),null,null),expected.getValue(patch.path),"sha256:"+debugHash(it.text))}}
                val receipt=ResourcePublication(2,"request","workspace","context",true,"record",patches.map{it.path},expected,files,adoptionCurrent=true)
                workspace.adoptResourceReceipt(patches,receipt,"request","workspace","context",expected,workspace.captureResourceEditors(patches,restoring),restoring)
            }
            adopt(listOf(ResourceEditorPatch("main.py",source("a"),source("b")),ResourceEditorPatch("peer.py",source("b"),source("a"))))
            assertSame(primary,workspace.buffers["peer.py"]);assertSame(peer,workspace.buffers["main.py"]);assertFalse(held());assertFalse(debug.sourceMatches(primary));assertFalse(debug.sourceMatches(peer));assertTrue(debug.breakpointRows(peer).isEmpty())
            workspace.revealDebug("main.py",0);assertSame(primary,workspace.currentBuffer);assertFalse(primary.debugRevealCurrent());assertTrue(workspace.status.contains("unbound"));val before=requests.size;debug.toggle(peer,0,"value == 1");debug.toggle(primary,0,"value == 1");assertEquals(before,requests.size)
            assertSame(state,primary.state);assertEquals(2,state.selection.start);assertEquals(7,primary.sourceScroll.value);assertTrue(state.undoState.canRedo);assertEquals("main.py",debug.owner)
            adopt(listOf(ResourceEditorPatch("main.py",source("b"),source("a")),ResourceEditorPatch("peer.py",source("a"),source("b"))));assertTrue(debug.sourceMatches(primary));assertFalse(debug.sourceMatches(peer))
            adopt(listOf(ResourceEditorPatch("main.py",source("a"),null)));assertTrue(primary.resourceDeleted);assertFalse(debug.sourceMatches(primary));assertTrue(debug.hasInspection)
            adopt(listOf(ResourceEditorPatch("main.py",null,source("c"))));val independent=workspace.buffers.getValue("main.py");assertNotSame(primary,independent);assertFalse(debug.sourceMatches(independent));debug.select(debug.frames.first());workspace.revealDebug("main.py",0);assertSame(primary,workspace.currentBuffer);assertFalse(primary.debugRevealCurrent());val current=requests.size;debug.toggle(independent,0,"value == 1");assertEquals(current,requests.size)
            adopt(listOf(ResourceEditorPatch("main.py",source("c"),null)));adopt(listOf(ResourceEditorPatch("main.py",null,source("restored"))),mapOf("restored" to primary));assertSame(primary,workspace.buffers["main.py"]);assertTrue(debug.sourceMatches(primary));assertSame(state,primary.state);assertTrue(state.undoState.canRedo)
            val helper=DocumentBuffer(FileNode("helper.py","helper.py",false,emptyList(),null,null),FileText(text,"saved"));debug.frames.first().put("source","helper.py").put("source_hash",debugHash(text));debug.rememberSource(helper);assertFalse(debug.sourceMatches(helper));assertTrue(debug.framesCurrent);assertEquals("paused",debug.status);debug.stop();assertEquals("stop",requests.last().getString("op"))
        }}finally{background.coroutineContext[kotlinx.coroutines.Job]?.cancel()}
    }
    @Test fun catalogInputNoticesSurviveAutomaticLaunch()=kotlinx.coroutines.runBlocking{
        threadDebugger(notices=org.json.JSONArray().put("Skipped unsupported physical input.")){debug,_->assertEquals("running",debug.status);assertEquals(listOf("Skipped unsupported physical input."),debug.catalogNotices)}
        assertTrue(nativeCatalogNotices(JSONObject()).isEmpty());assertTrue(nativeCatalogNotices(JSONObject().put("notices",true)).single().contains("could not be read"));assertEquals(65,nativeCatalogNotices(JSONObject().put("notices",org.json.JSONArray((0..64).map{"notice"}))).size)
    }
    @Test fun incompletePauseNeverGrantsEvaluationOrMovementAuthority()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,requests->
            debug.receive(threadStop(1,10,100).apply{remove("stop")});assertFalse(debug.framesCurrent);assertNull(debug.line("main.py"));val count=requests.size;debug.evaluate("value");debug.step("over");assertEquals(count,requests.size)
            debug.receive(JSONObject().put("event","value").put("session","ours").put("expression","value").put("value","unbound"));assertTrue(debug.values.isEmpty());debug.stop();assertEquals("stop",requests.last().getString("op"))
        }
    }
    @Test fun recursiveValuesRejectReusedReferencesAndClosedInspectorReplies(){
        val tree=NativeVariableTree();val scope=NativeDebugScope("session","5",-1,0);val token=tree.open()
        fun rows()=listOf(JSONObject().put("name","root").put("value","dict").put("variables_reference",1))
        fun reply(request:NativeVariableRequest,reference:Int=1,empty:Boolean=false)=scope.put(JSONObject().put("event","children").put("request_id",request.request).put("reference",reference).put("variables",org.json.JSONArray(if(empty)emptyList<JSONObject>() else listOf(JSONObject().put("name","nested").put("value","list").put("variables_reference",2)))))
        tree.replace(scope,"locals",rows());val old=tree.groups.getValue("locals").single();val held=tree.expand(old,token)!!;assertNotNull(tree.expansions[old.id]!!.pending)
        tree.replace(scope,"locals",rows());val current=tree.groups.getValue("locals").single();assertNotEquals(old.id,current.id);assertFalse(tree.admit(reply(held)));assertNull(tree.expand(old,token))
        val request=tree.expand(current,token)!!;assertFalse(tree.admit(reply(request,9)));assertFalse(tree.admit(reply(request).put("frame",1)));assertTrue(tree.admit(reply(request)));val nested=tree.expansions[current.id]!!.children.single();val child=tree.expand(nested,token)!!
        tree.collapse(current,token);assertFalse(tree.admit(reply(child,2)));assertNull(tree.expand(nested,token))
        val empty=tree.expand(current,token)!!;assertTrue(tree.admit(reply(empty,empty=true)));assertEquals("No reported children.",tree.expansions[current.id]!!.message)
        val failed=tree.expand(current,token)!!;assertTrue(tree.refuse(failed.request,"provider refused"));assertEquals("provider refused",tree.expansions[current.id]!!.message)
        val closing=tree.expand(current,token)!!;tree.close(token);assertFalse(tree.admit(reply(closing)));val reopened=tree.open();assertNull(tree.expand(current,token));assertNotNull(tree.expand(current,reopened))
        tree.replace(scope.copy(stop="6"),"locals",rows());assertNull(tree.expand(current,reopened));tree.clear();assertTrue(tree.groups.isEmpty())
    }
    @Test fun breakpointReceiptsRequireLatestSourceAndConditionIntent(){
        val path="literal %2F λ?#.py";val uri=languageURI(path);assertEquals(path,SemanticLocation(uri,0,0).path);assertTrue(uri.contains("%252F"));assertTrue(uri.contains("%3F%23"))
        val source=NativeSourceSnapshot("editor",path,"first\nsecond\n",true,true);val model=NativeBreakpointModel();val hash=debugHash(source.text)
        val initial=model.toggle(source,0,"value > 0");model.stamp(source.identity,initial.revision,hash);model.request(source,"session","old")
        val revised=model.toggle(source,0,"value > 1");model.stamp(source.identity,revised.revision,hash);model.request(source,"session","new")
        fun receipt(vararg rows:JSONObject)=JSONObject().put("breakpoints",org.json.JSONArray(rows.toList()))
        val bound=receipt(JSONObject().put("line",0).put("moved_to",1).put("state","bound"))
        assertFalse(model.admit(source,bound,"session","old",hash));assertFalse(model.admit(source.copy(text="edited"),bound,"session","new",hash));assertFalse(model.admit(source.copy(saved=false),bound,"session","new",hash));assertTrue(model.rows(source.copy(text="edited"),"session",hash).isEmpty())
        assertFalse(model.admit(source,receipt(JSONObject().put("line",1)),"session","new",hash));assertFalse(model.admit(source,receipt(JSONObject().put("line",0),JSONObject().put("line",0)),"session","new",hash));assertFalse(model.admit(source,receipt(JSONObject().put("line",0).put("moved_to",999)),"session","new",hash))
        assertTrue(model.admit(source,bound,"session","new",hash));assertEquals("value > 1",model.rows(source,"session",hash).single().getString("condition"));assertEquals(1,model.rows(source,"session",hash).single().getInt("line"));assertFalse(model.admit(source,bound,"session","new",hash))
        model.request(source,"session","refused");assertFalse(model.refuse("other","refused","wrong session"));assertFalse(model.refuse("session","old","held refusal"));assertTrue(model.refuse("session","refused","provider refused"));assertEquals("refused",model.rows(source,"session",hash).single().getString("state"));assertTrue(model.notice(source,"session",hash).contains("provider refused"));assertFalse(model.refuse("session","refused","duplicate"))
        model.readdress(source.copy(path="renamed.py"));assertTrue(model.rows(source,"session",hash).isEmpty());assertTrue(model.receipts.isEmpty())
    }
    @Test fun lineBreakpointOptionsKeepTheOriginalSourceCoordinate() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            val buffer = debug.sourceEditor("main.py")!!
            debug.toggle(buffer, 0, condition = "value > 0")
            withTimeout(3000) { while (requests.last().optString("op") != "breakpoints") delay(10) }
            val first = requests.last()
            debug.receive(JSONObject(first.toString()).put("event", "breakpoints").put("breakpoints",
                org.json.JSONArray().put(JSONObject().put("line", 0).put("moved_to", 1).put("state", "bound"))))
            debug.toggle(buffer, 1, hitCondition = "3")
            withTimeout(3000) { while (requests.last() === first) delay(10) }
            val second = requests.last()
            val moved = second.getJSONArray("breakpoints").getJSONObject(0)
            assertEquals(0, moved.getInt("line"))
            assertEquals("value > 0", moved.getString("condition"))
            assertEquals("3", moved.getString("hit_condition"))
            debug.toggle(buffer, 0, logMessage = "value = {value}")
            withTimeout(3000) { while (requests.last() === second) delay(10) }
            val third = requests.last()
            val logged = third.getJSONArray("breakpoints").getJSONObject(0)
            assertEquals("3", logged.getString("hit_condition"))
            assertEquals("value = {value}", logged.getString("log_message"))
            debug.toggle(buffer, 0, logMessage = "")
            withTimeout(3000) { while (requests.last() === third) delay(10) }
            val cleared = requests.last().getJSONArray("breakpoints").getJSONObject(0)
            assertEquals("3", cleared.getString("hit_condition"))
            assertFalse(cleared.has("log_message"))

            val beforeDisable = requests.last()
            debug.toggle(buffer, 0, enabled = false)
            withTimeout(3000) { while (requests.last() === beforeDisable) delay(10) }
            val disabled = requests.last()
            assertEquals(0, disabled.getJSONArray("breakpoints").length())
            debug.receive(JSONObject(disabled.toString()).put("event", "breakpoints"))
            val marker = debug.breakpointRows(buffer).single()
            assertEquals("disabled", marker.getString("state"))
            assertEquals("3", marker.getString("hit_condition"))

            debug.toggle(buffer, 0, enabled = true)
            withTimeout(3000) { while (requests.last() === disabled) delay(10) }
            val enabled = requests.last().getJSONArray("breakpoints").getJSONObject(0)
            assertEquals(0, enabled.getInt("line"))
            assertEquals("value > 0", enabled.getString("condition"))
            assertEquals("3", enabled.getString("hit_condition"))
        }
    }

    @Test fun breakpointFailureRetiresAllBoundAndPendingAuthorityWithoutLosingPause()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,_->
            debug.receive(threadStop(5,10,100));val frames=debug.frames;val model=debug.breakpointModel
            val sources=(1..3).map{NativeSourceSnapshot("editor-$it","source-$it.py","value = 1\n",true,true)};val hash=debugHash(sources.first().text)
            fun bound()=JSONObject().put("breakpoints",org.json.JSONArray().put(JSONObject().put("line",0).put("state","bound")))
            for((index,source) in sources.withIndex()){val intent=model.toggle(source,0,"value == 1");model.stamp(source.identity,intent.revision,hash);model.request(source,"ours","bound-$index");assertTrue(model.admit(source,bound(),"ours","bound-$index",hash))}
            val first=sources[0];val changed=model.toggle(first,0,"value == 2");model.stamp(first.identity,changed.revision,hash);model.request(first,"ours","failed-update");model.request(sources[1],"ours","held-other-source");assertEquals("bound",model.rows(sources[2],"ours",hash).single().getString("state"))
            debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id","failed-update").put("message","Adapter rejected the replacement set"))
            assertEquals("paused",debug.status);assertEquals("ours",debug.sessionID);assertSame(frames,debug.frames);assertTrue(debug.framesCurrent);assertEquals(3,model.intents.size);assertEquals("value == 2",model.intents.getValue(first.identity).marks.single().getString("condition"))
            assertTrue(model.receipts.values.flatMap{it.marks}.none{it.optString("state")=="bound"});for(source in sources)assertTrue(model.notice(source,"ours",hash).contains("Adapter rejected"))
            assertFalse(model.admit(sources[1],bound(),"ours","held-other-source",hash));assertFalse(model.admit(sources[2],bound(),"ours","",hash));assertFalse(model.admit(sources[2],bound(),"ours","bound-2",hash));assertTrue(model.rows(sources[2],"ours",hash).all{it.optString("state")!="bound"})
            model.request(sources[2],"ours","explicit-fresh");assertTrue(model.admit(sources[2],bound(),"ours","explicit-fresh",hash));assertEquals("bound",model.rows(sources[2],"ours",hash).single().getString("state"));assertFalse(model.refuse("ours","failed-update","duplicate failure"))
        }
    }
    @Test fun functionBreakpointsKeepTheLastAcknowledgedNamesForThisSession() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            debug.capabilities.put("function_breakpoints", true)
            val names = listOf(NativeFunctionBreakpoint("Program.LineTotal", "quantity > 5", "2"))
            debug.replaceFunctionBreakpoints(names)
            val sent = requests.last()
            assertEquals("function_breakpoints", sent.getString("op"))
            val wire = sent.getJSONArray("names").getJSONObject(0)
            assertEquals("Program.LineTotal", wire.getString("name"))
            assertEquals("quantity > 5", wire.getString("condition"))
            assertEquals("2", wire.getString("hit_condition"))
            fun reply(id: String, session: String = "ours") = JSONObject().put("event", "function_breakpoints")
                .put("session", session).put("request_id", id).put("names", org.json.JSONArray(names.map { it.wire() }))
            val id = sent.getString("request_id")
            debug.receive(reply("old"))
            debug.receive(reply(id, "another session"))
            assertTrue(debug.functionBreakpointsPending)
            assertTrue(debug.functionBreakpoints.isEmpty())
            debug.receive(reply(id))
            assertEquals(names, debug.functionBreakpoints)
            debug.replaceFunctionBreakpoints(emptyList())
            val remove = requests.last().getString("request_id")
            debug.receive(JSONObject().put("event", "failed").put("about", "function_breakpoints")
                .put("session", "ours").put("request_id", remove).put("message", "Refused"))
            assertFalse(debug.functionBreakpointsPending)
            assertEquals(names, debug.functionBreakpoints)
            debug.receive(JSONObject().put("event", "ended").put("session", "ours"))
            assertTrue(debug.functionBreakpoints.isEmpty())
        }
    }
    @Test fun exceptionFiltersChangeOnConfirmedSessionReceipt() = kotlinx.coroutines.runBlocking {
        threadDebugger(adopt = false) { debug, requests ->
            val launch = requests.last()
            debug.receive(JSONObject("""{"event":"started","doc":"hick:///main.py","session":"ours",
                "breakpoints":[],"exception_filters":["user-unhandled"],"capabilities":{"exception_filter_options":true,"exception_filters":[
                {"id":"user-unhandled","label":"User-unhandled"},{"id":"all","label":"Thrown"}]}}""")
                .put("request_id", launch.getString("request_id")).put("source_hash", launch.getString("source_hash")))
            assertEquals(setOf("user-unhandled"), debug.activeExceptionFilters)
            assertEquals("Thrown", debug.exceptionFilterChoices["all"])
            debug.toggleExceptionFilter("all")
            val sent = requests.last()
            assertEquals("exception_breakpoints", sent.getString("op"))
            val reply = JSONObject(sent.toString()).put("event", "exception_breakpoints")
            debug.receive(JSONObject(reply.toString()).put("session", "old"))
            assertTrue(debug.exceptionFiltersPending)
            assertEquals(setOf("user-unhandled"), debug.activeExceptionFilters)
            debug.receive(reply)
            val active = setOf("user-unhandled", "all")
            assertEquals(active, debug.activeExceptionFilters)
            debug.toggleExceptionFilter("all")
            debug.receive(JSONObject().put("event", "failed").put("about", "exception_breakpoints")
                .put("session", "ours").put("request_id", requests.last().getString("request_id")).put("message", "Refused"))
            assertFalse(debug.exceptionFiltersPending)
            assertEquals(active, debug.activeExceptionFilters)
            assertEquals("Refused", debug.exceptionFilterNotice)

            val condition = "System.InvalidOperationException"
            debug.setExceptionCondition("all", condition)
            val conditional = requests.last()
            assertEquals(listOf("user-unhandled"), (0 until conditional.getJSONArray("filters").length())
                .map { conditional.getJSONArray("filters").getString(it) })
            val option = conditional.getJSONArray("options").getJSONObject(0)
            assertEquals("all", option.getString("filter_id"))
            assertEquals(condition, option.getString("condition"))
            assertEquals(active, debug.activeExceptionFilters)
            assertTrue(debug.exceptionConditions.isEmpty())
            debug.receive(JSONObject(conditional.toString()).put("event", "exception_breakpoints").apply { remove("options") })
            assertEquals(active, debug.activeExceptionFilters)
            assertTrue(debug.exceptionConditions.isEmpty())

            debug.setExceptionCondition("all", condition)
            debug.receive(JSONObject(requests.last().toString()).put("event", "exception_breakpoints"))
            assertEquals(setOf("user-unhandled"), debug.activeExceptionFilters)
            assertEquals(mapOf("all" to condition), debug.exceptionConditions)
            debug.toggleExceptionFilter("user-unhandled")
            val withoutUnhandled = requests.last()
            assertEquals(0, withoutUnhandled.getJSONArray("filters").length())
            assertEquals(condition, withoutUnhandled.getJSONArray("options").getJSONObject(0).getString("condition"))

            assertTrue(debug.canRestart)
            debug.restart()
            assertEquals("stop", requests.last().getString("op"))
            debug.receive(JSONObject().put("event", "ended").put("session", "ours"))
            withTimeout(3000) { while (requests.last().getString("op") != "start") delay(10) }
            val restarted = requests.last()
            assertEquals("user-unhandled", restarted.getJSONArray("exception_filters").getString(0))
            assertEquals(condition, restarted.getJSONArray("exception_filter_options").getJSONObject(0).getString("condition"))
        }
    }

    @Test fun restartFrameUsesTheSelectedPausedFrame() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            val stop = threadStop(5, 10, 100)
            stop.getJSONArray("frames").put(JSONObject().put("id", 200).put("name", "caller"))
            debug.receive(stop)
            val before = requests.size
            debug.step("drop_frame")
            assertEquals(before, requests.size)
            debug.capabilities.put("restart_frame", true)
            debug.select(debug.frames[1])
            assertTrue(debug.canRestartFrame)
            debug.step("drop_frame")
            val sent = requests.last()
            assertEquals("step", sent.getString("op"))
            assertEquals("drop_frame", sent.getString("how"))
            assertEquals("ours", sent.getString("session"))
            assertEquals(5L, sent.getLong("stop"))
            assertEquals(10L, sent.getLong("thread"))
            assertEquals(200L, sent.getLong("frame"))
            assertFalse(debug.canRestartFrame)
        }
    }

    @Test fun expressionSuggestionsUseTheStoppedFrameAndCurrentDraft() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            debug.capabilities.put("expression_completions", true)
            debug.receive(threadStop(5, 10, 100))
            debug.suggestExpression("😀v", 3)
            val sent = requests.last()
            assertEquals("complete_expression", sent.getString("op"))
            assertEquals(3, sent.getInt("cursor"))
            assertEquals(100L, sent.getLong("frame"))
            val item = JSONObject().put("label", "value").put("text", "value").put("start", 2).put("length", 1)
                .put("selection_start", 5).put("selection_length", 0)
            val reply = JSONObject(sent.toString()).put("event", "expression_completions")
                .put("items", org.json.JSONArray().put(item))
            debug.receive(JSONObject(reply.toString()).put("frame", 200))
            assertTrue(debug.expressionSuggestionsPending)
            assertNull(debug.expressionSuggestions)
            debug.receive(reply)
            assertEquals(2, debug.expressionSuggestions!!.single().start)
            debug.suggestExpression("value.", 6)
            val stale = JSONObject(requests.last().toString()).put("event", "expression_completions")
                .put("items", org.json.JSONArray().put(item))
            debug.retireExpressionSuggestions()
            debug.receive(stale)
            assertNull(debug.expressionSuggestions)

            debug.capabilities.put("expression_completions", false)
            val sentCount = requests.size
            debug.suggestExpression("va", 2)
            assertEquals("value", debug.expressionSuggestions!!.single().text)
            assertEquals(sentCount, requests.size)
            debug.receive(threadStop(6, 10, 100))
            assertNull(debug.expressionSuggestions)
        }
    }

    @Test fun disassemblyFollowsTheSelectedStoppedFrame() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            debug.capabilities.put("disassemble", true)
            assertFalse(debug.canReadDisassembly)
            debug.receive(threadStop(5, 10, 100))
            debug.readDisassembly()
            val sent = requests.last()
            assertEquals("disassemble", sent.getString("op"))
            assertEquals("ours", sent.getString("session"))
            assertEquals(5L, sent.getLong("stop"))
            assertEquals(10L, sent.getLong("thread"))
            assertEquals(100L, sent.getLong("frame"))
            val instructions = org.json.JSONArray().put(JSONObject().put("address", "0x42")
                .put("instruction", "ret").put("bytes", "c3"))
            fun reply(frame: Long) = JSONObject(sent.toString()).put("event", "disassembly")
                .put("frame", frame).put("instructions", instructions)
            debug.receive(reply(90))
            assertTrue(debug.disassemblyPending)
            assertNull(debug.disassembly)
            debug.receive(reply(100))
            assertEquals(listOf("0x42  c3  ret"), debug.disassembly)
            debug.receive(threadStop(6, 10, 100))
            debug.receive(reply(100))
            assertNull(debug.disassembly)
            assertFalse(debug.disassemblyPending)
        }
    }

    @Test fun moduleInventoryBelongsToTheActiveSession() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            debug.capabilities.put("module_inventory", true)
            debug.readModules()
            val sent = requests.last()
            assertEquals("modules", sent.getString("op"))
            assertEquals("ours", sent.getString("session"))
            val id = sent.getString("request_id")
            val entry = JSONObject().put("name", "app.dll").put("symbol_status", "Symbols loaded")
            val inventory = JSONObject().put("modules", org.json.JSONArray().put(entry))
                .put("snapshot", false).put("truncated", true)
            fun reply(request: String, session: String = "ours") = JSONObject().put("event", "modules")
                .put("session", session).put("request_id", request).put("inventory", inventory)
            debug.receive(reply("old"))
            debug.receive(reply(id, "another session"))
            assertTrue(debug.modulesPending)
            assertNull(debug.moduleInventory)
            debug.receive(reply(id))
            val reading = debug.moduleInventory!!
            assertEquals(listOf(NativeLoadedModule("app.dll", listOf("Symbols loaded"))), reading.modules)
            assertFalse(reading.snapshot)
            assertTrue(reading.truncated)
            debug.readModules()
            debug.receive(JSONObject().put("event", "failed").put("about", "modules").put("session", "ours")
                .put("request_id", requests.last().getString("request_id")).put("message", "Unavailable"))
            assertFalse(debug.modulesPending)
            assertEquals(reading, debug.moduleInventory)
            assertEquals("Unavailable", debug.modulesNotice)
            debug.receive(JSONObject().put("event", "ended").put("session", "ours"))
            assertNull(debug.moduleInventory)
        }
    }

    @Test fun variableEditsUseTheVisibleNodeInTheCurrentInspection() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            debug.capabilities.put("set_variable", true)
            fun paused(stop: Long, currentValue: String) = threadStop(stop, 10, 100)
                .put("variables", org.json.JSONArray().put(JSONObject().put("name", "value")
                    .put("value", currentValue).put("writable_container", 19)))
            debug.receive(paused(5, "41"))
            val inspection = debug.variableTree.open()
            val node = debug.variableTree.groups.getValue("locals").single()
            val count = requests.size
            debug.editVariable(node, "stale-inspection", "83")
            assertEquals(count, requests.size)
            debug.editVariable(node, inspection, "83")
            val sent = requests.last()
            assertEquals("set_variable", sent.getString("op"))
            assertEquals(5, sent.getInt("stop"))
            assertEquals(19, sent.getInt("container"))
            assertEquals("83", sent.getString("value"))
            val response = JSONObject().put("event", "variable_set").put("session", "ours")
                .put("request_id", sent.getString("request_id")).put("stop", 5)
                .put("thread", 10).put("frame", 100).put("variable", JSONObject().put("name", "value"))
            debug.receive(JSONObject(response.toString()).put("thread", 11))
            assertTrue(debug.variableEditPending)
            debug.receive(response)
            assertFalse(debug.variableEditPending)
            debug.receive(paused(6, "83"))
            assertEquals("83", debug.variableTree.groups.getValue("locals").single().value)
            val current = requests.size
            debug.editVariable(node, inspection, "42")
            assertEquals(current, requests.size)
            debug.setExpression("value", "value + 1")
            assertEquals(current, requests.size)
            debug.capabilities.put("set_expression", true)
            debug.setExpression("value", "value + 1")
            val expression = requests.last()
            assertEquals("set_expression", expression.getString("op"))
            assertEquals(6, expression.getInt("stop"))
            assertEquals("value", expression.getString("expression"))
            assertEquals("value + 1", expression.getString("value"))
        }
    }
    @Test fun exceptionDetailsBelongToTheReportingPause() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            debug.capabilities.put("exception_info", true)
            debug.receive(threadStop(1, 10, 100))
            assertFalse(debug.canReadException)
            debug.receive(threadStop(2, 10, 100).put("exception_stop", true))
            debug.readExceptionDetails()
            val first = requests.last()
            assertEquals("exception_info", first.getString("op"))
            assertEquals(2, first.getInt("stop"))
            assertEquals(10, first.getInt("thread"))
            val details = JSONObject().put("id", "FixtureError").put("break_mode", "always")
                .put("message", "fixture message")
            fun reply(request: JSONObject) = JSONObject().put("event", "exception_info").put("session", "ours")
                .put("request_id", request.getString("request_id")).put("stop", request.getInt("stop"))
                .put("thread", 10).put("details", details)
            debug.receive(reply(first).put("thread", 11))
            assertTrue(debug.exceptionPending)
            assertNull(debug.exceptionDetails)
            debug.receive(reply(first))
            assertEquals("fixture message", debug.exceptionDetails?.message)
            debug.step("continue")
            assertNull(debug.exceptionDetails)
            debug.receive(threadStop(3, 10, 100).put("exception_stop", true))
            debug.receive(reply(first))
            assertNull(debug.exceptionDetails)
        }
    }
    @Test fun smartStepChoosesOnlyTheLatestReportedTarget() = kotlinx.coroutines.runBlocking {
        threadDebugger { debug, requests ->
            debug.capabilities.put("step_in_targets", true)
            debug.receive(threadStop(5, 10, 100))
            debug.readSmartStep()
            val malformedRequest = requests.last()
            fun reply(request: JSONObject) = JSONObject()
                .put("event", "step_targets").put("session", "ours").put("stop", 5)
                .put("thread", 10).put("frame", 100).put("request_id", request.getString("request_id"))
                .put("targets", org.json.JSONArray().put(JSONObject().put("id", 22).put("label", "chosen()")))
            debug.receive(reply(malformedRequest).put("targets", org.json.JSONArray().put("invalid")))
            assertFalse(debug.smartStepPending)
            assertNull(debug.smartStepTargets)
            debug.readSmartStep()
            val first = requests.last()
            debug.receive(reply(first))
            val oldTarget = debug.smartStepTargets!!.single()
            debug.readSmartStep()
            val latest = requests.last()
            debug.receive(reply(first))
            assertTrue(debug.smartStepPending)
            assertNull(debug.smartStepTargets)
            debug.receive(reply(latest))
            val count = requests.size
            debug.chooseSmartStep(oldTarget)
            assertEquals(count, requests.size)
            debug.chooseSmartStep(debug.smartStepTargets!!.single())
            val step = requests.last()
            assertEquals("smart_step", step.getString("op"))
            assertEquals(5, step.getInt("stop"))
            assertEquals(100, step.getInt("frame"))
            assertEquals(latest.getString("request_id"), step.getJSONObject("selection").getString("request_id"))
            assertEquals(22, step.getJSONObject("selection").getInt("target"))
            assertNull(debug.smartStepTargets)
        }
    }
    @Test fun runToCursorUsesTheCurrentSavedEditorAndStoppedThread() = kotlinx.coroutines.runBlocking {
        threadDebugger(runTo = true, source = "value = 1\nvalue += 1\n") { debug, requests ->
            val primary = debug.sourceEditor("main.py")!!
            debug.receive(threadStop(5, 10, 100))
            assertNull(debug.movementSourceBlock(primary))
            primary.state.edit { selection = androidx.compose.ui.text.TextRange(10) }
            val before = requests.size
            debug.runToCursor(primary)
            assertEquals(before + 1, requests.size)
            val move = requests.last()
            assertEquals("run_to", move.getString("op"))
            assertEquals(1, move.getInt("line"))
            assertEquals(5, move.getInt("stop"))
            assertEquals(10, move.getInt("thread"))
            assertEquals(debugHash(primary.text), move.getString("source_hash").removePrefix("sha256:"))
            debug.receive(threadStop(6, 10, 100))
            debug.runToCursor(primary, force = true)
            assertTrue(requests.last().getBoolean("force"))
            assertEquals(6, requests.last().getInt("stop"))
            debug.receive(threadStop(7, 10, 100))
            primary.state.edit { append("# edited") }
            assertNotNull(debug.movementSourceBlock(primary))
            val beforeRefusal = requests.size
            debug.runToCursor(primary, force = true)
            assertEquals(beforeRefusal, requests.size)
        }
    }
    @Test fun movementFailureDistinguishesRefusalFromRetiredPause()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,requests->
            debug.receive(threadStop(5,10,100));val edited=DocumentBuffer(file(),FileText("value = 1\n","saved"));edited.state.edit{append("# draft\n")};val before=requests.size;debug.moveTo(edited,0);assertEquals(before,requests.size);assertEquals("paused",debug.status);debug.step("over");val first=requests.last();assertEquals(5,first.getInt("stop"));assertEquals(10,first.getInt("thread"));assertEquals(100,first.getInt("frame"))
            debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id",first.getString("request_id")).put("scope_retired",false).put("message","provider refused"));assertEquals("paused",debug.status);assertTrue(debug.framesCurrent)
            debug.step("over");val next=requests.last();debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id",first.getString("request_id")).put("message","held refusal"));assertEquals("running",debug.status)
            debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id",next.getString("request_id")).put("scope_retired",true).put("message","stop read failed"));assertEquals("running",debug.status);assertFalse(debug.framesCurrent);assertTrue(debug.frames.isNotEmpty());val count=requests.size;debug.evaluate("value");debug.step("over");assertEquals(count,requests.size);debug.stop();assertEquals("stop",requests.last().getString("op"))
        }
    }
    @Test fun unsupportedDebuggerCatalogNeverStartsOrChangesTheEditor()=kotlinx.coroutines.runBlocking{
        for(protocol in listOf<Any?>(null,1,2,true,"3",3.5))threadDebugger(protocol=protocol,adopt=false){debug,requests->
            val buffer=DocumentBuffer(file(),FileText("value = 1\n","saved"));buffer.state.edit{selection=androidx.compose.ui.text.TextRange(2)};buffer.sourceScroll.scrollTo(7);val state=buffer.state
            debug.prepare(buffer);assertTrue(requests.isEmpty());assertNull(debug.sessionID);assertFalse(debug.active);assertTrue(debug.message.contains("source-bound debugger protocol 3"));assertTrue(debug.hasInspection);assertSame(state,buffer.state);assertEquals("value = 1\n",buffer.text);assertEquals(2,buffer.state.selection.start);assertEquals(7,buffer.sourceScroll.value);assertFalse(buffer.dirty)
        }
    }
    @Test fun startupRepliesRequireExactLaunchAndRetiredCleanupNeverStopsForeignSessions()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,requests->
            val old=requests.first{it.optString("op")=="start"}.getString("request_id");val buffer=DocumentBuffer(file(),FileText("value = 1\n","saved"));debug.close();debug.prepare(buffer);val current=requests.last().getString("request_id");assertNotEquals(old,current)
            fun started(id:String,session:String)=JSONObject().put("event","started").put("doc","hick:///main.py").put("request_id",id).put("session",session).put("source_hash",debugHash("value = 1\n")).put("breakpoints",org.json.JSONArray())
            val count=requests.size;debug.receive(started("foreign","unrelated"));assertEquals(count,requests.size);assertNull(debug.sessionID)
            debug.receive(started(old,"retired"));assertEquals("stop",requests.last().getString("op"));assertEquals("retired",requests.last().getString("session"));assertEquals("starting",debug.status);assertNull(debug.sessionID);val cleaned=requests.size;debug.receive(started(old,"retired"));assertEquals(cleaned,requests.size)
            debug.receive(JSONObject().put("event","build").put("doc","hick:///main.py").put("request_id",old).put("events",org.json.JSONArray().put(JSONObject().put("data","old build"))));assertFalse(debug.message.contains("old build"))
            debug.receive(JSONObject().put("event","failed").put("doc","hick:///main.py").put("session",JSONObject.NULL).put("request_id",old).put("message","old failure"));assertEquals("starting",debug.status)
            debug.receive(JSONObject().put("event","build").put("doc","hick:///main.py").put("request_id",current).put("events",org.json.JSONArray().put(JSONObject().put("data","current build"))));assertTrue(debug.message.contains("current build"));debug.receive(started(current,"new"));assertEquals("new",debug.sessionID);assertEquals("running",debug.status)
            repeat(65){debug.close();debug.prepare(buffer)};val bounded=requests.size;debug.receive(started(current,"evicted"));assertEquals(bounded,requests.size);assertNull(debug.sessionID)
            val pending=requests.last().getString("request_id");debug.receive(JSONObject().put("event","failed").put("doc","hick:///main.py").put("session",JSONObject.NULL).put("request_id",pending).put("message","Current launch failed"));assertEquals("failed",debug.status);assertTrue(debug.hasInspection);debug.receive(started(pending,"failed-owned"));assertEquals("stop",requests.last().getString("op"));assertEquals("failed-owned",requests.last().getString("session"));assertEquals("failed",debug.status)
        }
    }
    @Test fun threadListsAndSelectionRetainFramesAndRejectObsoleteObservations()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,requests->
            debug.receive(threadStop(1,10,7));val frames=debug.frames;val variables=debug.variables;val first=requests.last().getString("request_id")
            debug.receive(threadReply("old-$first",1,10));assertNull(debug.threadReading)
            debug.receive(threadReply(first,0,10));assertNull(debug.threadReading);assertSame(frames,debug.frames);assertSame(variables,debug.variables)
            debug.readThreads();debug.receive(threadReply(requests.last().getString("request_id"),1,10));val observed=debug.threadReading!!
            debug.selectThread(observed,20);val selection=requests.last();assertEquals("select_thread",selection.getString("op"));assertEquals(1,selection.getLong("stop"));assertSame(frames,debug.frames);assertSame(variables,debug.variables)
            val selecting=requests.size;debug.step("over");debug.select(frames.first());debug.evaluate("value");debug.readThreads();assertEquals(selecting,requests.size);assertEquals("paused",debug.status);assertSame(frames,debug.frames)
            debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id",selection.getString("request_id")).put("message","Thread is running"));assertEquals("paused",debug.status);assertEquals("ours",debug.sessionID);assertSame(frames,debug.frames);assertSame(observed,debug.threadReading);assertFalse(debug.threadBusy)
            debug.readThreads();debug.receive(threadReply(requests.last().getString("request_id"),1,10));val fresh=debug.threadReading!!;val count=requests.size;debug.selectThread(observed,20);assertEquals(count,requests.size)
            debug.selectThread(fresh,20);val selectedRequest=requests.last().getString("request_id");debug.receive(threadStop(2,20,8));assertTrue(debug.threadBusy);assertNull(debug.threadReading);assertEquals(8,debug.frames.first().getLong("id"));debug.receive(threadReply(selectedRequest,2,20));assertEquals(20,debug.threadReading!!.selected);assertFalse(debug.threadBusy)
            val selectedFrames=debug.frames;val selectedReading=debug.threadReading;debug.readThreads();val refresh=requests.last().getString("request_id");debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id","foreign").put("message","Old failure"));assertTrue(debug.threadBusy)
            debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id",refresh).put("message","Read failed"));assertFalse(debug.threadBusy);assertSame(selectedFrames,debug.frames);assertSame(selectedReading,debug.threadReading)
            debug.step("over");debug.receive(threadReply(refresh,2,20));assertNull(debug.threadReading);debug.receive(threadStop(2,20,8));assertEquals("running",debug.status);debug.receive(threadStop(4,10,9));assertEquals("paused",debug.status);assertEquals(9,debug.frames.first().getLong("id"))
            val optional=requests.last().getString("request_id");val beforeStep=requests.size;assertTrue(debug.threadBusy);debug.step("over");assertEquals(beforeStep+1,requests.size);assertEquals("running",debug.status);debug.receive(threadReply(optional,4,10));assertNull(debug.threadReading)
        }
    }
    @Test fun evaluationRepliesRequireLatestRequestAndExactStopThreadFrame()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,requests->
            debug.receive(threadStop(1,10,7));debug.receive(threadReply(requests.last().getString("request_id"),1,10));val oldFrame=debug.frames.first();debug.evaluate("value");val old=requests.last().getString("request_id");debug.evaluate("value");val latest=requests.last().getString("request_id")
            fun value(request:String,stop:Long,thread:Long,frame:Long,text:String)=JSONObject().put("event","value").put("session","ours").put("request_id",request).put("stop",stop).put("thread",thread).put("frame",frame).put("expression","value").put("value",text)
            debug.receive(value(old,1,10,7,"old"));assertTrue(debug.values.isEmpty());debug.receive(value(latest,1,10,7,"current"));assertEquals("current",debug.values["value"])
            debug.step("over");debug.receive(threadStop(3,20,8));debug.receive(threadReply(requests.last().getString("request_id"),3,20));debug.evaluate("value");val current=requests.last();assertEquals(3,current.getLong("stop"));assertEquals(20,current.getLong("thread"));assertEquals(8,current.getLong("frame"))
            debug.receive(value(latest,1,10,7,"old pause"));debug.receive(value(current.getString("request_id"),3,10,8,"wrong thread"));debug.receive(value(current.getString("request_id"),3,20,7,"wrong frame"));assertTrue(debug.values.isEmpty())
            debug.receive(value(current.getString("request_id"),3,20,8,"new pause"));assertEquals("new pause",debug.values["value"]);val count=requests.size;debug.select(oldFrame);assertEquals(count,requests.size);assertEquals("paused",debug.status)
            val frames=debug.frames;val selector=debug.threadReading!!;debug.evaluate("unsupported");debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id",requests.last().getString("request_id")).put("message","Adapter cannot evaluate this suspended frame"));assertEquals("paused",debug.status);assertEquals("ours",debug.sessionID);assertSame(frames,debug.frames);assertSame(selector,debug.threadReading);debug.selectThread(selector,10);assertEquals("select_thread",requests.last().getString("op"));assertEquals(10,requests.last().getLong("thread"))
        }
    }
    @Test fun threadDecoderRejectsMalformedRowsAndPreservesUnsignedStopIdentity(){
        val stop="18446744073709551615";val event=threadReply("request",1,10).put("stop",java.math.BigInteger(stop));val result=nativeThreadReading(event,"ours",stop,10,"request");assertEquals(stop,result.stop);assertEquals(listOf(10L,20L),result.threads.map{it.id})
        fun refused(raw:JSONObject){assertTrue(runCatching{nativeThreadReading(raw,"ours",stop,10,"request")}.isFailure)}
        refused(JSONObject(event.toString()).put("stop",1.0));refused(JSONObject(event.toString()).put("request_id","older"));refused(JSONObject(event.toString()).put("selected",20))
        refused(JSONObject(event.toString()).apply{getJSONArray("threads").put(JSONObject().put("id",10).put("name","duplicate"))})
        refused(JSONObject(event.toString()).apply{getJSONArray("threads").getJSONObject(0).put("name","x".repeat(4097))})
        refused(JSONObject(event.toString()).put("threads",org.json.JSONArray()))
        for(id in listOf<Any>(true,1.5,2147483648L,-2147483649L))refused(JSONObject(event.toString()).apply{getJSONArray("threads").getJSONObject(0).put("id",id)})
    }
    @Test fun zeroAndNegativeThreadFrameIdsRemainScopedIdentities()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,requests->
            fun reply(request:String,stop:Long,selected:Long)=threadReply(request,stop,selected).put("threads",org.json.JSONArray().put(JSONObject().put("id",0).put("name","Zero")).put(JSONObject().put("id",-7).put("name","Negative")))
            debug.receive(threadStop(1,0,-1));debug.receive(reply(requests.last().getString("request_id"),1,0));val reading=debug.threadReading!!;assertEquals(0,reading.selected);debug.selectThread(reading,-7);val selected=requests.last();assertEquals(-7,selected.getLong("thread"));debug.receive(threadStop(2,-7,-2));debug.receive(reply(selected.getString("request_id"),2,-7));assertEquals(-7,debug.threadReading!!.selected)
            debug.evaluate("signed");val request=requests.last();assertEquals(-2,request.getLong("frame"));assertEquals(-7,request.getLong("thread"));debug.receive(JSONObject().put("event","value").put("session","ours").put("request_id",request.getString("request_id")).put("stop",2).put("thread",-7).put("frame",-2).put("expression","signed").put("value","valid"));assertEquals("valid",debug.values["signed"])
        }
    }
    @Test fun frameLocalsRequireLatestScopeAndStackRefusalsRetainReadableHistory()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,requests->
            val stopped=threadStop(1,10,7);stopped.getJSONArray("frames").put(JSONObject().put("id",8).put("name","caller").put("source","main.py").put("source_line",0));debug.receive(stopped)
            val caller=debug.frames[1];var invalidations=0;androidx.compose.runtime.snapshots.Snapshot.sendApplyNotifications();val observer=androidx.compose.runtime.snapshots.SnapshotStateObserver{it()};observer.start()
            try{observer.observeReads("selected-frame",{_:String->invalidations++}){debug.line("main.py")};debug.select(caller);androidx.compose.runtime.snapshots.Snapshot.sendApplyNotifications();assertTrue("Frame selection must invalidate the gutter before locals arrive",invalidations>0)}finally{observer.stop()}
            val request=requests.last();assertEquals("state",request.getString("op"));assertEquals(8,request.getLong("frame"));assertTrue(debug.variables.isEmpty())
            fun locals(id:String,stop:Long,thread:Long,frame:Long)=JSONObject().put("event","frame_variables").put("session","ours").put("request_id",id).put("stop",stop).put("thread",thread).put("frame",frame).put("variables",org.json.JSONArray().put(JSONObject().put("name","caller_value").put("value","41")))
            val id=request.getString("request_id");debug.receive(locals(id,1,10,7));debug.receive(locals("old-$id",1,10,8));assertTrue(debug.variables.isEmpty());debug.receive(locals(id,1,10,8));assertEquals("caller_value",debug.variables.single().getString("name"))
            val frames=debug.frames;val variables=debug.variables;debug.readFrameVariables();debug.receive(JSONObject().put("event","failed").put("session","ours").put("request_id",requests.last().getString("request_id")).put("message","Scopes unavailable"));assertSame(frames,debug.frames);assertSame(variables,debug.variables);assertEquals("paused",debug.status);assertTrue(debug.frameNotice.contains("Scopes unavailable"))
            debug.step("over");debug.receive(threadStop(3,20,9).put("stack_error","Adapter stack unavailable").put("variables_error","Scopes unavailable"));assertSame(frames,debug.frames);assertFalse(debug.framesCurrent);assertNull(debug.line("main.py"));assertTrue(debug.variables.isEmpty());assertTrue(debug.frameNotice.contains("Adapter stack unavailable"));val count=requests.size;debug.select(caller);debug.evaluate("caller_value");assertEquals(count,requests.size)
        }
    }
    @Test fun nativeDebugSessionAndPendingStop() = kotlinx.coroutines.runBlocking {
        val listener = com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1", 0), 0)
        var captured = JSONObject()
        listener.createContext("/api/launch-profiles") { exchange ->
            captured = JSONObject(exchange.requestBody.bufferedReader().readText())
            val bytes = """{"debug_protocol":3,"profiles":[{"id":"other","name":"Other","can_debug":true,"program":"other.py"},{"id":"python","name":"Python","can_debug":true,"program":"main.py"}],"fingerprint":"current"}""".toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong()); exchange.responseBody.use { it.write(bytes) }
        }
        listener.createContext("/api/docs/managed/render") { exchange ->
            val bytes = """{"blocks":[{"kind":"file","path":"main.py","span":[0,1]}]}""".toByteArray()
            exchange.sendResponseHeaders(200, bytes.size.toLong()); exchange.responseBody.use { it.write(bytes) }
        }; listener.start()
        val debug = NativeDebugger(Engine("http://127.0.0.1:${listener.address.port}"), this)
        try {
            val buffer = DocumentBuffer(file(), FileText("value = 1\nprint(value)\n", "hash"))
            val requests = mutableListOf<JSONObject>(); debug.emitForTest = { requests.add(it) }
            debug.toggle(buffer, 0, "value > 0")
            debug.prepare(buffer); assertEquals(buffer.text, captured.getString("expected_source"))
            assertEquals("starting", debug.status); assertTrue(debug.profiles.isEmpty());assertTrue(debug.hasInspection)
            assertEquals("python", requests.single().getJSONObject("profile").getString("id"))
            val launchRequest=requests.last().getString("request_id")
            debug.receive(JSONObject("""{"event":"started","doc":"hick:///other.py","session":"wrong"}""").put("request_id",launchRequest)); assertNull(debug.sessionID)
            debug.receive(JSONObject("""{"event":"started","doc":"hick:///main.py","session":"ours","breakpoints":[{"line":0,"moved_to":1,"state":"bound"}]}""").put("request_id",launchRequest).put("source_hash",debugHash(buffer.text)))
            assertEquals("value > 0", debug.breakpoints["main.py"]!!.first().getString("condition"))
            assertEquals(1, debug.breakpoints["main.py"]!!.first().getInt("line"))
            debug.receive(JSONObject("""{"event":"stopped","session":"old","line":0}""")); assertEquals("running", debug.status)
            var revealed = ""; debug.onLocation = { path, line -> revealed = "$path:$line" }
            debug.receive(JSONObject("""{"event":"stopped","session":"ours","stop":1,"thread":10,"line":null,"frames":[{"id":7,"name":"helper","source":"helper.py","source_line":2}],"variables":[{"name":"value","value":"1"}]}"""))
            assertTrue(debug.hasInspection)
            assertEquals("helper.py:2", revealed); assertEquals(2, debug.line("helper.py"))
            val helper = DocumentBuffer(FileNode("helper.py", "helper.py", false, emptyList(), null, null), FileText("before", "base"))
            debug.rememberSource(helper); assertFalse(debug.sourceMatches(helper))
            debug.frames.first().put("source_hash",java.security.MessageDigest.getInstance("SHA-256").digest(helper.text.toByteArray(Charsets.UTF_8)).joinToString(""){"%02x".format(it)})
            debug.rememberSource(helper);assertTrue(debug.sourceMatches(helper))
            helper.state.edit { replace(0, length, "saved replacement") }; helper.base = helper.text
            assertFalse(debug.sourceMatches(helper))
            debug.evaluate("value", true); assertEquals(7, requests.last().getInt("frame"))
            debug.step("over"); assertEquals("over", requests.last().getString("how")); assertTrue(debug.variables.isEmpty())
            debug.receive(JSONObject("""{"event":"value","session":"ours","expression":"value","value":"old"}""")); assertTrue(debug.values.isEmpty())
            debug.close(); debug.prepare(buffer);val pendingLaunch=requests.last().getString("request_id"); requests.clear(); debug.stop()
            assertEquals("stopping", debug.status); assertTrue(requests.isEmpty())
            debug.receive(JSONObject("""{"event":"started","doc":"hick:///main.py","session":"late","breakpoints":[]}""").put("request_id",pendingLaunch).put("source_hash",debugHash(buffer.text)))
            assertEquals("stop", requests.last().getString("op")); assertEquals("late", requests.last().getString("session"))
            buffer.state.edit { append("edited") }; debug.close(); debug.prepare(buffer)
            assertTrue(debug.message.contains("Save this file")); assertFalse(debug.sourceMatches(buffer));assertTrue(debug.hasInspection)
            val managed = DocumentBuffer(FileNode("source.md", "source.md", false, emptyList(), "managed", null), FileText("<h:file path=\"main.py\">print(1)</h:file>", "base"))
            debug.prepare(managed)
            assertEquals("main.py", captured.getString("program")); assertEquals(managed.text, captured.getString("expected_document")); assertFalse(captured.has("expected_source"))
        } finally { debug.close(); listener.stop(0) }
    }
    @Test fun debugRevealRetainsEditorsAndRequiresCapturedSourceAndPauseIdentity()=kotlinx.coroutines.runBlocking{
        threadDebugger{debug,_->
            val workspace=Workspace(this);workspace.engine=Engine("http://127.0.0.1:1");workspace.debugger=debug
            val primary=debug.sourceEditor("main.py")!!;val helperFile=FileNode("helper.py","helper.py",false,emptyList(),null,null);val helper=DocumentBuffer(helperFile,FileText("first\nsecond\nthird\n","saved"));workspace.buffers["main.py"]=primary;workspace.buffers["helper.py"]=helper;workspace.rootFiles=listOf(file(),helperFile);workspace.files=emptyList();workspace.directoryScope="elsewhere";workspace.show("main.py")
            debug.receive(threadStop(1,10,7));workspace.revealDebug("main.py",0);assertSame(primary,workspace.currentBuffer);assertNotNull(primary.debugReveal);val held=primary.debugRevealCurrent;assertTrue(held());debug.step("over");assertFalse(held())
            val stopped=threadStop(3,20,9);stopped.getJSONArray("frames").getJSONObject(0).put("source","helper.py").put("source_line",2);debug.receive(stopped);workspace.revealDebug("helper.py",2)
            assertSame(helper,workspace.currentBuffer);assertNull(helper.debugReveal);assertTrue(workspace.status.contains("unbound"));assertEquals("elsewhere",workspace.directoryScope)
            debug.frames.first().put("source_hash",java.security.MessageDigest.getInstance("SHA-256").digest(helper.text.toByteArray(Charsets.UTF_8)).joinToString(""){"%02x".format(it)});workspace.revealDebug("helper.py",2);assertNotNull(helper.debugReveal);assertTrue(helper.debugRevealCurrent())
            debug.frames.first().put("source_reference",1);assertTrue(debug.sourceMatches(helper));assertFalse(debug.positionSourceMatches(helper));workspace.revealDebug("helper.py",2);assertTrue(workspace.status.contains("Adapter source"));assertFalse(helper.debugRevealCurrent());debug.frames.first().put("source_reference",0)
            workspace.revealDebug("helper.py",2);helper.state.edit{selection=androidx.compose.ui.text.TextRange(1)};assertFalse(helper.debugRevealCurrent());workspace.revealDebug("helper.py",2);assertTrue(helper.debugRevealCurrent());helper.sourceScroll.scrollTo(12);assertFalse(helper.debugRevealCurrent());workspace.revealDebug("helper.py",2);helper.state.edit{replace(0,length,"independent draft")};assertFalse(helper.debugRevealCurrent());assertSame(helper,workspace.currentBuffer)
        }
    }
    @Test(timeout=150000) fun liveNativeThreadChannel()=kotlinx.coroutines.runBlocking{
        val origin=System.getenv("HICKORY_NATIVE_DEBUG_ORIGIN");org.junit.Assume.assumeNotNull(origin)
        val engine=Engine(origin!!);val file=FileNode("debug.py","debug.py",false,emptyList(),null,null);val loaded=engine.file(file);val buffer=DocumentBuffer(file,loaded);val state=buffer.state;val debug=NativeDebugger(engine,this)
        try{
            val line=loaded.content.lines().indexOfFirst{"# hickory-thread-breakpoint" in it};check(line>=0){"The live native thread fixture needs the shared breakpoint marker in debug.py."}
            debug.toggle(buffer,line);debug.prepare(buffer)
            suspend fun await(label:String,condition:()->Boolean){kotlinx.coroutines.withTimeout(45000){while(!condition()){check(debug.status!="failed"){"$label: ${debug.message}"};kotlinx.coroutines.delay(25)}}}
            await("Initial paused thread list"){debug.status=="paused"&&debug.threadReading!=null&&!debug.threadBusy}
            val first=debug.threadReading!!;val main=first.selected;val worker=first.threads.firstOrNull{it.name.contains("hickory-worker")} ?: error("The fixture did not report its named active worker: ${first.threads}")
            debug.selectThread(first,worker.id);await("Worker selection"){debug.threadReading?.selected==worker.id&&!debug.threadBusy&&debug.framesCurrent}
            val frame=debug.frames.firstOrNull{it.optString("name").contains("worker")} ?: debug.frames.first();debug.select(frame)
            await("Selected worker frame locals"){debug.variables.any{it.optString("name")=="worker_value"&&it.optString("value")=="41"}&&debug.frameNotice.contains("reported locals for this frame.")}
            debug.evaluate("worker_value");await("Worker value"){debug.values["worker_value"]=="41"}
            val inspection=debug.variableTree.open();val nested=debug.variableTree.groups["locals"].orEmpty().firstOrNull{it.name=="worker_nested"} ?: error("The v3 fixture must report worker_nested")
            debug.expandVariable(nested,inspection);await("Reported nested dictionary children"){debug.variableTree.expansions[nested.id]?.children?.isNotEmpty()==true}
            val items=debug.variableTree.expansions.getValue(nested.id).children.firstOrNull{it.name.trim('\'','"')=="items"} ?: error("Dictionary children: ${debug.variableTree.expansions.getValue(nested.id).children.map{it.name}}");debug.expandVariable(items,inspection);await("Reported nested list children"){debug.variableTree.expansions[items.id]?.children?.isNotEmpty()==true}
            val item=debug.variableTree.expansions.getValue(items.id).children.firstOrNull{it.name in listOf("0","[0]")} ?: error("List children: ${debug.variableTree.expansions.getValue(items.id).children.map{it.name}}");debug.expandVariable(item,inspection);await("Reported recursive dictionary value"){debug.variableTree.expansions[item.id]?.children?.any{it.name.trim('\'','"')=="value"&&it.value=="41"}==true};debug.variableTree.close(inspection)

            val frames=debug.frames;val selector=debug.threadReading!!;val previous=debug.message;debug.evaluate("__hickory_missing_value__")
            await("Explicit unavailable expression"){debug.message!=previous&&debug.message.contains("Choose another current frame/thread")};assertEquals("paused",debug.status);assertSame(frames,debug.frames);assertSame(selector,debug.threadReading)
            debug.selectThread(selector,main);await("Return to main thread"){debug.threadReading?.selected==main&&!debug.threadBusy&&debug.framesCurrent};debug.evaluate("main_value");await("Main value"){debug.values["main_value"]=="7"}
            assertSame(state,buffer.state);assertEquals(loaded.content,buffer.text);assertEquals(loaded.content,engine.file(file).content);assertFalse(buffer.dirty)
            debug.stop();await("Stopped session"){!debug.active}
        }finally{if(debug.active)debug.stop();debug.close()}
    }
    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    @Test(timeout=180000) fun livePausedResourceLineageChannel()=kotlinx.coroutines.runBlocking{
        val origin=System.getenv("HICKORY_NATIVE_DEBUG_ORIGIN");org.junit.Assume.assumeNotNull(origin)
        val background=kotlinx.coroutines.CoroutineScope(kotlinx.coroutines.SupervisorJob()+kotlinx.coroutines.Dispatchers.Unconfined);val engine=Engine(origin!!);val workspace=Workspace(background);workspace.engine=engine;workspace.rootFiles=engine.files().second
        val debug=NativeDebugger(engine,this);workspace.debugger=debug
        val file=FileNode("debug.py","debug.py",false,emptyList(),null,null);val buffer=workspace.loadBuffer(file);buffer.language?.close();buffer.language=null;workspace.show("debug.py");val original=buffer.text;val state=buffer.state
        suspend fun await(label:String,ready:()->Boolean){kotlinx.coroutines.withTimeout(45000){while(!ready()){check(debug.status!="failed"){"$label: ${debug.message}"};kotlinx.coroutines.delay(25)}}}
        try{
            state.edit{append("# previous draft\n")};state.undoState.undo();state.edit{selection=androidx.compose.ui.text.TextRange(2)};buffer.sourceScroll.scrollTo(7);assertTrue(state.undoState.canRedo)
            val line=original.lines().indexOfFirst{"# hickory-thread-breakpoint" in it};check(line>=0);debug.toggle(buffer,line);debug.prepare(buffer);await("Paused source before resource move"){debug.status=="paused"&&debug.threadReading!=null};workspace.revealDebug("debug.py",line);val held=debug.locationGuard("debug.py",line);assertTrue(held());assertTrue(debug.sourceMatches(buffer))
            val edit=JSONObject().put("documentChanges",org.json.JSONArray().put(JSONObject().put("kind","rename").put("oldUri",languageURI("debug.py")).put("newUri",languageURI("lineage-moved.py"))))
            val resources=workspace.resourceChanges;resources.prepare(workspace,"Move paused source",edit);assertNotNull(resources.notice,resources.review);resources.apply(workspace);assertFalse(resources.notice,resources.hasPending);assertSame(buffer,workspace.buffers["lineage-moved.py"]);assertFalse(held());assertFalse(debug.sourceMatches(buffer));assertFalse(debug.positionSourceMatches(buffer));assertEquals("debug.py",debug.owner)
            assertEquals(original,engine.file(buffer.file).content);val revision=debug.breakpointModel.intents.getValue(buffer.debugIdentity).revision;debug.toggle(buffer,line,"main_value == 7");assertEquals(revision,debug.breakpointModel.intents.getValue(buffer.debugIdentity).revision);debug.select(debug.frames.first());workspace.revealDebug("debug.py",line);assertSame(buffer,workspace.currentBuffer);assertFalse(buffer.debugRevealCurrent());assertSame(state,buffer.state);assertEquals(2,state.selection.start);assertEquals(7,buffer.sourceScroll.value);assertTrue(state.undoState.canRedo)
            workspace.changes.open("undo",workspace);await("Guarded menu Undo resource review"){!resources.busy&&resources.review!=null};resources.apply(workspace);assertFalse(resources.notice,resources.hasPending);assertSame(buffer,workspace.buffers["debug.py"]);assertEquals(original,engine.file(file).content);assertTrue(debug.sourceMatches(buffer));assertFalse(buffer.resourceDeleted)
            assertTrue(debug.breakpointRows(buffer).all{it.optString("state")!="bound"});debug.toggle(buffer,line,"main_value == 7");await("Restored original editor live condition binding"){debug.breakpointModel.receipts[buffer.debugIdentity]?.marks?.any{it.optString("state")=="bound"&&it.optString("condition")=="main_value == 7"}==true}
            assertSame(state,buffer.state);assertEquals(original,buffer.text);assertTrue(state.undoState.canRedo);debug.stop();await("Stopped restored session"){!debug.active}
        }finally{if(debug.active)debug.stop();debug.close();background.coroutineContext[kotlinx.coroutines.Job]?.cancel()}
    }
    @Test(timeout=90000) fun liveLiteralPathBreakpointChannel()=kotlinx.coroutines.runBlocking{
        val origin=System.getenv("HICKORY_NATIVE_DEBUG_ORIGIN");org.junit.Assume.assumeNotNull(origin)
        val path="literal %2F λ?#.py";val engine=Engine(origin!!);val file=FileNode(path,path,false,emptyList(),null,null);val loaded=engine.file(file);val buffer=DocumentBuffer(file,loaded);val debug=NativeDebugger(engine,this)
        suspend fun await(label:String,ready:()->Boolean){repeat(600){if(ready())return;if(debug.status=="failed")error("$label: ${debug.message}");kotlinx.coroutines.delay(50)};error("$label: ${debug.status}: ${debug.message}")}
        try{
            debug.toggle(buffer,1);debug.prepare(buffer);await("Literal-path source breakpoint pause"){debug.status=="paused"};assertEquals(path,debug.owner);assertEquals(1,debug.line(path));assertEquals(loaded.content,buffer.text)
            debug.toggle(buffer,1,"value == 1");await("Literal-path live condition receipt"){debug.breakpointModel.receipts[buffer.debugIdentity]?.marks?.singleOrNull()?.let{it.optString("condition")=="value == 1"&&it.optString("state")=="bound"}==true}
            val revision=debug.breakpointModel.intents.getValue(buffer.debugIdentity).revision;buffer.state.edit{append("# unsaved\n")};debug.toggle(buffer,1,"value == 2");assertEquals(revision,debug.breakpointModel.intents.getValue(buffer.debugIdentity).revision);assertTrue(debug.breakpointRows(buffer).isEmpty());assertTrue(debug.message.contains("unbound",ignoreCase=true));assertEquals(loaded.content,engine.file(file).content);assertTrue(buffer.dirty)
            debug.stop();await("Literal-path session stopped"){!debug.active}
        }finally{if(debug.active)debug.stop();debug.close()}
    }
    @Test(timeout=120000) fun liveSourceAdjacentPytestDebugPreservesEditorAndRetainsSelection() =
        liveSourceAdjacentTestDebug(
            System.getenv("HICKORY_NATIVE_TEST_DEBUG_ORIGIN"),
            System.getenv("HICKORY_NATIVE_TEST_DEBUG_INPUT") ?: "test_choice.py",
            "TestChoice::test_selected", "selected_value", "41", 0,
        )

    @Test(timeout=120000) fun liveAuthoredKotlinTestDebugEvaluatesWatch() =
        liveSourceAdjacentTestDebug(
            System.getenv("HICKORY_NATIVE_KOTLIN_DEBUG_ORIGIN"),
            "guides/Tests.md", "witness.Checks.chosen", "selected_value + 1", "42", 1, testOnly = true,
        )

    @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
    private fun liveSourceAdjacentTestDebug(
        origin: String?, path: String, filter: String, expression: String, expected: String, exit: Int,
        testOnly: Boolean = false,
    ) = kotlinx.coroutines.runBlocking {
        org.junit.Assume.assumeNotNull(origin)
        val engine=Engine(origin!!);val workspace=Workspace(this);workspace.engine=engine
        val tree=engine.files().second
        fun find(nodes:List<FileNode>):FileNode? {for(node in nodes){if(node.path==path)return node;find(node.children)?.let{return it}};return null}
        // Authored inputs must use their indexed document identity and read
        // endpoint, just as the editor does; the plain-file API refuses them.
        val file=find(tree) ?: error("Source test fixture input is not listed: $path")
        val loaded=engine.file(file);val buffer=DocumentBuffer(file,loaded);val state=buffer.state
        workspace.buffers[path]=buffer;workspace.rootFiles=tree;workspace.show(path);workspace.showTests=true
        val debug=NativeDebugger(engine,this);workspace.debugger=debug
        val index=SourceTestIndex(this,0){input,source->SourceTestScan.decode(engine.request("POST","/api/tests/source-candidates",JSONObject().put("path",input).put("source",source)))}
        workspace.sourceTestIndex=index;buffer.testIndex=index
        buffer.inspectTests={line->launch {workspace.inspectTestSource(buffer,line)}}
        suspend fun await(label:String,condition:()->Boolean){repeat(1000){if(condition())return;kotlinx.coroutines.delay(30)};error("$label: ${debug.status} ${debug.message} ${workspace.testSources.notice}")}
        try {
            assertFalse("The fixture input must be writable, not another construction's generated output",buffer.readOnly)
            state.edit{append("# earlier native edit\n")};assertTrue(buffer.text.endsWith("# earlier native edit\n"));state.undoState.undo();assertEquals(loaded.content,buffer.text);assertTrue(state.undoState.canRedo)
            buffer.readTestSources();await("indexed selected source-test gutter"){buffer.sourceTestRows().any{it.second.nameFilter==filter}}
            val row=buffer.sourceTestRows().single{it.second.nameFilter==filter};buffer.inspectTests!!.invoke(row.first)
            val model=workspace.testSources;await("source-test gutter opens floating observation"){model.observation!=null&&workspace.showTests}
            val facts=model.observation?.second ?: error(model.notice)
            val selected=facts.candidates.single{it.nameFilter==filter}
            val line=buffer.text.lines().indexOfFirst{"source-test-breakpoint" in it};check(line>=0)
            val markup=computeInlineMarkup(buffer.text,path)
            assertNotNull("The native source gutter must offer a breakpoint on the authored line",markup.debug.code[line])
            if(testOnly)assertTrue(markup.debug.launch.isEmpty())
            buffer.state.edit{selection=androidx.compose.ui.text.TextRange(1,3)};val selection=buffer.state.selection;val scroll=buffer.sourceScroll.value
            debug.toggle(buffer,line);model.debug(selected,TestSourceSelection.NAME_FILTER,workspace)
            await("selected saved test pause"){debug.status in listOf("paused","failed")};assertEquals(debug.message,"paused",debug.status)
            assertEquals(1,model.debugRuns.size);assertEquals(facts.fingerprint,model.debugRuns.single().fingerprint);assertEquals(facts.sourceHashes,model.debugRuns.single().contributors)
            assertEquals(line,debug.line(path))
            debug.evaluate(expression,watch=true)
            await("selected test watch"){debug.values[expression]!=null}
            assertEquals(expected,debug.values[expression])
            assertTrue(expression in debug.watches)
            workspace.showTests=false
            debug.step("continue");await("selected test process completion"){!debug.active}
            assertEquals(debug.message,"finished",debug.status);assertEquals("finished",model.debugRuns.single().state)
            assertEquals(exit,model.debugRuns.single().exit)
            // Check after actual completion, so this cannot pass merely because
            // a stopped test never reached its accidentally included sibling.
            val files=engine.request("GET","/api/files").toString();assertFalse(files.contains("sibling-ran.txt"))
            assertSame(buffer,workspace.currentBuffer);assertSame(state,buffer.state);assertEquals(selection,buffer.state.selection);assertEquals(scroll,buffer.sourceScroll.value);assertEquals(loaded.content,buffer.text);assertFalse(buffer.dirty);assertTrue(state.undoState.canRedo)
        }finally{index.stop();if(debug.active)debug.stop();debug.close()}
    }
    @Test fun liveNativeDebugChannel() = kotlinx.coroutines.runBlocking {
        val origin = System.getenv("HICKORY_NATIVE_DEBUG_ORIGIN")
        org.junit.Assume.assumeNotNull(origin)
        val engine = Engine(origin!!); val file = FileNode("debug.py", "debug.py", false, emptyList(), null, null)
        val loaded = engine.file(file); val buffer = DocumentBuffer(file, loaded); val debug = NativeDebugger(engine, this)
        try {
            debug.toggle(buffer, 1); debug.prepare(buffer)
            suspend fun paused() { repeat(200) { if (debug.status == "paused" || debug.status == "failed") return; kotlinx.coroutines.delay(50) } }
            paused(); assertEquals(debug.message, "paused", debug.status); debug.step("over"); paused()
            assertEquals(debug.message, "paused", debug.status); assertTrue(debug.variables.isNotEmpty())
            debug.evaluate("value", true); repeat(100) { if (debug.values["value"] == null) kotlinx.coroutines.delay(50) }
            assertNotNull(debug.values["value"]); assertEquals(loaded.content, buffer.text); assertFalse(buffer.dirty)
            debug.stop(); repeat(100) { if (debug.active) kotlinx.coroutines.delay(50) }; assertFalse(debug.message, debug.active)
        } finally { debug.close() }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/ParityTest.kt"><ui:paste select="#simple-de002213e5-0"/><ui:paste select="#simple-android-debug-witnesses"/></ui:file>

</ui:doc>
