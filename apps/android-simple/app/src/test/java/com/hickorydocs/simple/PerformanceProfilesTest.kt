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
