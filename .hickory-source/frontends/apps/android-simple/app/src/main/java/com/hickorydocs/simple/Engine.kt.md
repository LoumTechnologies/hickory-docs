<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Keep HTTP and JSON work off the Android UI thread

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The user-entered origin is validated at connection time. The transport performs bounded blocking I/O on the coroutine I/O dispatcher. Mutation failures surface without automatic replay.

Managed Markdown reads its current source from the document endpoint, while plain files use the file endpoint and its content hash. This matches the existing save distinction and avoids the plain-file route’s deliberate refusal of documents.

The startup observation route can supply readable UTF-8 before Files discovers
whether the same path is managed, generated or plain. It carries exact root
and path identities. Only the ordinary guarded read can authorize editing.

For a server that offers a direct UTF-8 response, read exactly the declared
source length and decode it once. Source requests wait for their responses
independently. Decode direct bodies one at a time per workspace connection
so the preview and its confirmation cannot both hold in-flight source byte
arrays. The preview and the guarded read often return identical bytes.
Reuse the decoded string while it is still held by an editor, keyed by the
digest of the received bytes. An older server supplies the same fields in
its JSON response.

The Launch profiles control requests the catalog only when invoked. Command
profiles use the same source and catalog revision as Debug, then hand the
new session to the workspace terminal. Opening and typing in a source buffer
do not request the catalog.

Restart retains the selected program profile while the saved source is
current. Wait for the owned debugger session to end, then rebuild the source
and breakpoint proof through the ordinary launch path. Stop cancels a
pending restart. Attach and test sessions require a new selection.

Breakpoint mute belongs to the current debugger session. Display the mode
only after the engine acknowledges the exact request. A new debugger
session starts with ordinary breakpoint behavior.

<ui:copy id="simple-38d4bd61a8-0">
package com.hickorydocs.simple

import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withTimeout
import kotlinx.coroutines.withContext
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import org.json.JSONArray
import org.json.JSONObject
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.flow.callbackFlow
import kotlinx.coroutines.channels.awaitClose
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okio.ByteString
import okio.ByteString.Companion.toByteString
import java.util.UUID
import java.util.Base64
import java.io.InputStream
import java.io.OutputStreamWriter
import java.io.Writer
import java.lang.ref.WeakReference
import java.security.MessageDigest
import java.net.HttpURLConnection
import java.net.URI
import java.net.URLEncoder

data class FolderFileTemplate(val id: String, val label: String, val name: String)
data class FileNode(val name: String, val path: String, val dir: Boolean, val children: List<FileNode>, val docID: String?, val generatedBy: String?, val language: String? = null, val projectPackages: Boolean = false, val projectMembers: Boolean = false, val projectProfile: Boolean = false)
data class StartupSource(val path: String, val content: String, val rootPath: String, val workspaceID: String?, val docID: String? = null)
data class FileText(val content: String, val hash: String, val saveGuard:String?=null, val saveGuardReason:String?=null)
data class AgentCommand(
    val id: String, val argv: List<String>, val cwd: String, val state: String, val approval: String?,
    val exit: Int?, val signal: Int?, val reason: String?, val stdout: String?, val stderr: String?, val truncated: Boolean,
) {
    val command: String get() = argv.joinToString(" ") {
        if (it.matches(Regex("[a-zA-Z0-9_./:@%+=,-]+"))) it else JSONObject.quote(it)
    }
    val label: String get() = exit?.let { "Exit code $it" } ?: signal?.let { "Stopped by signal $it" } ?: when (state) {
        "running" -> "Running…"
        "declined" -> "Declined"
        "refused" -> "Command refused"
        "timed_out" -> "Timed out"
        "interrupted" -> "Interrupted"
        "exited" -> "Finished"
        else -> "Outcome unavailable"
    }
}

data class AgentTurn(val id: String, val prompt: String, val answer: String?, val error: String?, val status: String, val model: String? = null,
    val parentID: String? = null, val parentIsUser: Boolean = false, val session: String? = null, val backend: String? = null,
    val tokens: Long? = null, val lastMessageAtMs: Long? = null, val title: String? = null, val commands: List<AgentCommand> = emptyList(),
    val attachments: List<NativeAgentMedia> = emptyList()) {
    val historyLabel: String get() {
        if (!title.isNullOrBlank()) return title
        val line = prompt.trim().lineSequence().first().trimEnd().ifEmpty { "Conversation" }
        return if (line.codePointCount(0, line.length) > 60)
            line.substring(0, line.offsetByCodePoints(0, 59)).trimEnd() + "…" else line
    }
}
internal fun decodedAgentTurn(it: JSONObject): AgentTurn = AgentTurn(it.getString("id"), it.getString("prompt"), it.optional("answer"), it.optional("error"), it.getString("status"), it.optional("model"),
                it.optional("parent_id"), it.optBoolean("parent_is_user"), it.optional("session"), it.optional("backend"), it.optJSONObject("usage")?.let { usage -> listOf("input_tokens", "output_tokens", "cache_read_input_tokens", "cache_creation_input_tokens").sumOf { key -> usage.optLong(key) } },
                if (it.isNull("last_message_at_ms")) {
                    it.optional("created_at")?.let { value -> runCatching { java.time.OffsetDateTime.parse(value).toInstant().toEpochMilli() }.getOrNull() }
                } else it.getLong("last_message_at_ms"), it.optional("title"),
                it.optJSONArray("commands")?.let { rows ->
                    (0 until rows.length()).map { index ->
                        val row = rows.getJSONObject(index)
                        val argv = row.getJSONArray("argv")
                        AgentCommand(row.getString("id"), (0 until argv.length()).map(argv::getString),
                            row.getString("cwd"), row.getString("state"), row.optional("approval"),
                            row.optional("exit_status")?.toIntOrNull(), row.optional("signal")?.toIntOrNull(),
                            row.optional("reason"), row.optional("stdout"), row.optional("stderr"),
                            row.optBoolean("stdout_truncated") || row.optBoolean("stderr_truncated"))
                    }
                }.orEmpty(),
                it.optJSONArray("attachments")?.objects()?.map { item ->
                    NativeAgentMedia(item.getString("name"), item.getString("media_type"), item.getInt("index"))
                }.orEmpty())
data class AgentTotals(val tokens: Long, val usd: Double?)
private fun JSONObject.optional(key: String) = if (isNull(key)) null else optString(key).takeIf { it.isNotEmpty() }
private fun JSONArray.objects() = (0 until length()).map { getJSONObject(it) }
data class NativePackageDeclaration(val name: String, val requirement: String?, val conditions: List<String>)

data class NativePackageID(val target: String?, val name: String, val version: String, val source: String?) {
    val label get() = listOfNotNull("$name $version", target, source).joinToString(" · ")
}

data class NativePackageDependency(val name: String, val requirement: String?, val resolved: NativePackageID?)

enum class NativePackageCommand(val route: String, val title: String) {
    RESTORE("restore", "Restore packages"),
    RESOLVE("resolve", "Resolve packages"),
    CHECK_UPDATES("check-updates", "Check for package updates"),
}

data class NativePackageReviewManifest(val path: String, val hash: String)

data class NativePackageUpdate(
    val name: String, val resolved: String, val latest: String, val target: String,
    val reviewName: String? = null,
    val reviewManifest: NativePackageReviewManifest? = null,
) {
    val summary: String get() = "$name $resolved → $latest · $target"
}

data class NativePackageReading(
    val declared: List<NativePackageDeclaration>,
    val restored: Map<NativePackageID, List<NativePackageDependency>>,
    val requiredBy: Map<NativePackageID, List<NativePackageID>>,
    val direct: Map<NativePackageID, Boolean>,
    val restoreSource: String?,
    val restoreNotice: String?,
    val restoreHash: String?,
    val resolveHash: String?,
    val editHash: String?,
    val updatesHash: String?,
    val updateReportHash: String?,
    val sharedVersions: String?,
) {
    fun resolvedLabel(id: NativePackageID): String = when (direct[id]) {
        true -> "${id.label} · Top-level"
        false -> "${id.label} · Transitive"
        null -> id.label
    }

    fun commandHash(action: NativePackageCommand): String? = when (action) {
        NativePackageCommand.RESTORE -> restoreHash
        NativePackageCommand.RESOLVE -> resolveHash
        NativePackageCommand.CHECK_UPDATES -> updatesHash
    }
}

internal fun decodeNativePackages(wire: JSONObject, workspace: String): NativePackageReading {
    check(wire.opt("workspace_id") == workspace) { "The workspace changed. Reopen Packages." }
    val declared = wire.getJSONArray("packages").objects().map {
        val conditions = it.getJSONArray("conditions")
        NativePackageDeclaration(it.getString("name"), it.optional("requirement"),
            (0 until conditions.length()).map(conditions::getString))
    }
    val restore = wire.optJSONObject("restore")
    val restored = linkedMapOf<NativePackageID, List<NativePackageDependency>>()
    val requiredBy = mutableMapOf<NativePackageID, MutableList<NativePackageID>>()
    val direct = mutableMapOf<NativePackageID, Boolean>()
    var notice: String? = null
    var source: String? = null
    when (restore?.optString("state")) {
        "available" -> {
            source = restore.optional("source")
            for (row in restore.getJSONArray("packages").objects()) {
                val id = NativePackageID(row.optional("target"), row.getString("name"),
                    row.getString("version"), row.optional("source"))
                check(id !in restored) { "The saved restore output repeats a package identity." }
                (row.opt("direct") as? Boolean)?.let { direct[id] = it }
                restored[id] = row.optJSONArray("dependencies")?.objects().orEmpty().map { edge ->
                    val name = edge.getString("name")
                    val resolved = edge.optional("version")?.let { NativePackageID(id.target, name, it, edge.optional("source")) }
                    if (resolved != null) requiredBy.getOrPut(resolved) { mutableListOf() }.add(id)
                    NativePackageDependency(name, edge.optional("requirement"), resolved)
                }
            }
        }
        "missing" -> notice = "No saved restore output found."
        "unavailable" -> notice = restore.getString("reason")
    }
    val manifestHash = wire.optional("manifest_hash")?.takeIf { it.matches(Regex("[a-f0-9]{64}")) }
    return NativePackageReading(declared, restored, requiredBy, direct, source, notice,
        manifestHash.takeIf { wire.opt("can_restore") == true },
        manifestHash.takeIf { wire.opt("can_resolve") == true },
        manifestHash.takeIf { wire.opt("can_edit") == true },
        manifestHash.takeIf { wire.opt("can_check_updates") == true },
        manifestHash.takeIf { wire.opt("can_read_updates") == true }, wire.optional("shared_versions"))
}

internal fun decodeNativePackageEdit(wire: JSONObject, workspace: String, hash: String): Pair<String, String> {
    check(wire.opt("workspace_id") == workspace) { "The workspace changed. Reopen Packages." }
    val before = wire.getString("before")
    check(debugHash(before) == hash) { "The saved manifest changed. Reopen Packages." }
    return before to wire.getString("after")
}

data class NativeBuildConfiguration(val configuration: String, val platform: String, val framework: String? = null) {
    val label get() = listOfNotNull(configuration, platform, framework).joinToString(" · ")
}

enum class NativeProjectOperation(val wire: String, val label: String) {
    BUILD("build", "Build"),
    REBUILD("rebuild", "Rebuild"),
    CLEAN("clean", "Clean"),
    PUBLISH("publish", "Publish"),
    PACK("pack", "Pack"),
    TEST("test", "Test"),
    ANALYZE("analyze", "Analyze"),
}

data class NativeProjectTestTerminal(val id: String, val exitCode: Int?)

data class NativeProjectCoverageTarget(val path: String, val language: String)

data class NativeProjectMembership(
    val members: List<String>,
    val configurations: List<NativeBuildConfiguration>,
    val buildHash: String?,
    val canRebuild: Boolean = false,
    val canClean: Boolean = false,
    val editHash: String? = null,
    val canPublish: Boolean = false,
    val canPack: Boolean = false,
    val canBuild: Boolean = true,
    val packConfigurations: List<NativeBuildConfiguration>? = null,
    val canTest: Boolean = false,
    val testConfigurations: List<NativeBuildConfiguration>? = null,
    val lastTest: NativeProjectTestTerminal? = null,
    val canAnalyze: Boolean = false,
    val analyzeConfigurations: List<NativeBuildConfiguration>? = null,
    val coverage: NativeProjectCoverageTarget? = null,
) {
    fun supports(operation: NativeProjectOperation) = buildHash != null && when (operation) {
        NativeProjectOperation.BUILD -> canBuild
        NativeProjectOperation.REBUILD -> canRebuild
        NativeProjectOperation.CLEAN -> canClean
        NativeProjectOperation.PUBLISH -> canPublish
        NativeProjectOperation.PACK -> canPack
        NativeProjectOperation.TEST -> canTest
        NativeProjectOperation.ANALYZE -> canAnalyze
    }
}

data class NativeBuildEnd(val line: Int, val column: Int) {
    fun offsetIn(source: String): Int? {
        if (line < 1 || column < 1) return null
        val offset = languageOffset(source, JSONObject().put("line", line - 1).put("character", column - 1)) ?: return null
        return offset.takeUnless { it in source.indices && source[it].isLowSurrogate() }
    }
}

data class NativeBuildOutput(val path: String, val line: Int, val column: Int, val sourceHash: String?, val end: NativeBuildEnd? = null)

data class NativeBuildDiagnostic(
    val path: String, val line: Int, val column: Int, val severity: String,
    val code: String, val message: String, val sourceHash: String?,
    val generatedLocation: NativeBuildOutput? = null,
    val end: NativeBuildEnd? = null,
) {
    fun compilerDiagnostic(): NativeBuildDiagnostic? = generatedLocation?.let { output ->
        copy(path = output.path, line = output.line, column = output.column,
            sourceHash = output.sourceHash, generatedLocation = null, end = output.end)
    }
}

data class NativeBuildReport(val diagnostics: List<NativeBuildDiagnostic>, val done: Boolean)

internal fun buildDiagnosticLocation(report: NativeBuildDiagnostic, source: String, hash: String = debugHash(source)): SemanticLocation? {
    if (report.sourceHash == null || report.sourceHash != hash) return null
    return buildDiagnosticPosition(report, source)
}

internal fun buildDiagnosticGutterRows(
    path: String, source: String, reports: List<NativeBuildDiagnostic>,
): Map<Int, List<NativeBuildDiagnostic>> {
    val candidates = reports.mapNotNull { report ->
        val location = if (report.path == path) report else report.compilerDiagnostic()
        if (location?.path == path && location.sourceHash != null) location to report else null
    }
    if (candidates.isEmpty()) return emptyMap()
    val hash = debugHash(source)
    // Keep the original report so the marker can open its owning Problems view.
    return candidates.filter { (location, _) -> buildDiagnosticLocation(location, source, hash) != null }
        .groupBy({ (location, _) -> location.line - 1 }, { (_, report) -> report })
}

private fun buildDiagnosticPosition(report: NativeBuildDiagnostic, source: String): SemanticLocation? {
    if (report.line < 1 || report.column < 1) return null
    val row = source.splitToSequence('\n').drop(report.line - 1).firstOrNull()?.removeSuffix("\r") ?: return null
    val column = report.column - 1
    if (column !in 0..row.length ||
        (column > 0 && column < row.length && row[column - 1].isHighSurrogate() && row[column].isLowSurrogate())) return null
    return SemanticLocation(languageURI(report.path), report.line - 1, column)
}

class Engine(address: String) {
    var snippetClipboardReader:(()->String?)?=null
    internal val origin = URI(address).also {
        require(it.scheme in listOf("http", "https") && it.host != null && it.userInfo == null && it.query == null && it.fragment == null && it.path in listOf("", "/")) {
            "Enter the workspace server's http:// or https:// address, without a path or password."
        }
    }
    var sourceRootAddress:String?=null;private set
    var sourceWorkspaceID:String?=null;private set
    var folderFileTemplates: List<FolderFileTemplate> = emptyList(); private set
    suspend fun openWindowClaim(): SimpleWindowClaim {
        val endpoint = origin.resolve("/api/simple-window").toString().replaceFirst("http", "ws")
        val reply = CompletableDeferred<String>()
        val claim = SimpleWindowClaim(origin)
        claim.socket = debugHTTP.newWebSocket(Request.Builder().url(endpoint).build(), object : WebSocketListener() {
            override fun onMessage(webSocket: WebSocket, text: String) {
                if (!reply.complete(text)) claim.receiveReview(text)
            }
            override fun onClosing(webSocket: WebSocket, code: Int, reason: String) { closeClaim() }
            override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) {
                reply.completeExceptionally(t)
                closeClaim()
            }
            private fun closeClaim() {
                claim.ended()
                reply.completeExceptionally(IllegalStateException("Workspace connection ended. Reconnect to continue."))
            }
        })
        try {
            val admitted = withTimeout(5000) { reply.await() }
            if (admitted == "already-open") error("That workspace is already open in another window.")
            check(admitted.startsWith("opened:")) { "The server did not confirm this workspace window." }
            check(claim.active) { "Workspace connection ended. Reconnect to continue." }
            claim.epoch = admitted
            return claim
        } catch (failure: Throwable) {
            claim.close()
            throw failure
        }
    }
    val debugURL get() = origin.resolve("/api/ws?doc=workspace").toString().replaceFirst("http", "ws")
    suspend fun request(method: String, path: String, body: JSONObject? = null): JSONObject =
        exchange(method, path, body) { _, stream ->
            val text = stream.bufferedReader(Charsets.UTF_8).use { it.readText() }
            if (path.startsWith("/api/workspace/recovery")) {
                nativeReviewProtocolJSON(text, 128 * 1024 * 1024, "Private recovery", setOf("version", "recovery_protocol"))
            } else JSONObject(text)
        }

    internal suspend fun startPerformanceCapture(spec: JSONObject): String {
        // A transport retry of a buffered request could launch a second collector.
        val result = exchange("POST", "/api/performance", writeBody = { it.write(spec.toString()) }) { _, stream ->
            JSONObject(stream.bufferedReader(Charsets.UTF_8).use { it.readText() })
        }
        return result.getString("id").also { id ->
            check(id.isNotBlank()) { "The server did not return a profile run." }
        }
    }

    internal suspend fun stopPerformanceCapture(id: String) {
        val response = request("POST", "/api/performance", JSONObject().put("action", "stop").put("id", id))
        check(response.optString("id") == id && response.optString("status") == "stopping") {
            "The engine did not acknowledge stopping this profile."
        }
    }

    internal suspend fun startProjectScaffold(spec: JSONObject): String {
        // Stream the accepted preview parameters so a buffered POST cannot be replayed.
        val result = exchange("POST", "/api/scaffold", writeBody = { it.write(spec.toString()) }) { _, stream ->
            JSONObject(stream.bufferedReader(Charsets.UTF_8).use { it.readText() })
        }
        val id = result.getJSONObject("session").getString("id")
        check(id.matches(Regex("term-[a-f0-9]{32}"))) { "The server did not return a project terminal." }
        return id
    }

    internal suspend fun requestGuardedSave(
        path: String,
        write: (Writer) -> Unit,
    ): JSONObject = exchange(
        "PUT",
        path,
        accept = "application/vnd.hickory.source-save+json",
        writeBody = write,
    ) { _, stream -> JSONObject(stream.bufferedReader(Charsets.UTF_8).readText()) }

    private suspend fun <T> exchange(
        method: String,
        path: String,
        body: JSONObject? = null,
        accept: String? = null,
        writeBody: ((Writer) -> Unit)? = null,
        decode: suspend (HttpURLConnection, InputStream) -> T,
    ): T = withContext(Dispatchers.IO) {
        val connection = origin.resolve(path).toURL().openConnection() as HttpURLConnection
        try {
            connection.requestMethod = method
            connection.connectTimeout = 30000
            val gitPublication = method == "POST" && path in setOf("/api/git/commit-message", "/api/git/commit", "/api/git/push")
            connection.readTimeout = if (gitPublication) 120000 else 30000
            if (accept != null) {
                connection.setRequestProperty("Accept", accept)
                connection.setRequestProperty("Accept-Encoding", "identity")
            }
            if (writeBody != null) {
                connection.doOutput = true
                connection.setRequestProperty("Content-Type", "application/json")
                connection.setChunkedStreamingMode(8192)
                OutputStreamWriter(connection.outputStream, Charsets.UTF_8.newEncoder()).buffered().use(writeBody)
            } else if (body != null) {
                connection.doOutput = true; connection.setRequestProperty("Content-Type", "application/json")
                val bytes = body.toString().toByteArray(Charsets.UTF_8)
                if (gitPublication) connection.setFixedLengthStreamingMode(bytes.size)
                connection.outputStream.use { it.write(bytes) }
            }
            val status = connection.responseCode
            if (status !in 200..299) {
                val text = connection.errorStream?.bufferedReader(Charsets.UTF_8)?.use { it.readText() }.orEmpty()
                val detail = runCatching { JSONObject(text).optString("error") }.getOrDefault("").ifEmpty { text.take(600) }
                error("$detail (HTTP $status). Check the server and review its current state before retrying.")
            }
            connection.inputStream.use { decode(connection, it) }
        } finally { connection.disconnect() }
    }

    private val sourceRead = Mutex()
    private var lastSourceDigest: ByteArray? = null
    private var lastSourceText: WeakReference<String>? = null
    private data class SourceReply(val metadata: JSONObject, val text: String)

    private suspend fun sourceRequest(path: String, textKey: String): SourceReply {
        val mediaType = "application/vnd.hickory.source+utf8"
        return exchange("GET", path, accept = mediaType) { connection, stream ->
            if (connection.contentType == mediaType) sourceRead.withLock {
                val length = connection.contentLengthLong
                check(length in 0L..(40L * 1024 * 1024)) { "The source response has an invalid length." }
                val encoded = connection.getHeaderField("X-Hickory-Source-Metadata")
                    ?: error("The source response is missing its identity.")
                val fields = JSONObject(String(Base64.getUrlDecoder().decode(encoded), Charsets.UTF_8))
                val bytes = ByteArray(length.toInt())
                var read = 0
                while (read < bytes.size) {
                    val count = stream.read(bytes, read, bytes.size - read)
                    check(count > 0) { "The source response ended early. Reopen the file." }
                    read += count
                }
                check(stream.read() == -1) { "The source response exceeded its declared length." }
                val digest = MessageDigest.getInstance("SHA-256").digest(bytes)
                val previous = lastSourceText?.get()
                val source = if (previous != null && lastSourceDigest?.contentEquals(digest) == true) {
                    previous
                } else {
                    String(bytes, Charsets.UTF_8).also {
                        lastSourceDigest = digest
                        lastSourceText = WeakReference(it)
                    }
                }
                SourceReply(fields, source)
            } else {
                val fields = JSONObject(stream.bufferedReader(Charsets.UTF_8).use { it.readText() })
                val text = fields.getString(textKey)
                fields.remove(textKey)
                SourceReply(fields, text)
            }
        }
    }
    suspend fun find(query: String, regex: Boolean, matchCase: Boolean, wholeWord: Boolean): WorkspaceSearchResult {
        val result = request("GET", "/api/find?q=" + URLEncoder.encode(query, "UTF-8") + "&regex=$regex&case=$matchCase&whole_word=$wholeWord")
        val hits = result.getJSONArray("files").objects().flatMap { file -> file.getJSONArray("matches").objects().flatMap { row -> row.getJSONArray("at").objects().map { at ->
            WorkspaceSearchHit(file.getString("path"), row.getInt("line"), row.getString("text"), at.getInt("column"), file.optional("source_hash"), file.optional("generated_by"))
        } } }
        return WorkspaceSearchResult(hits, result.getBoolean("truncated"))
    }
    suspend fun linkedFile(path: String): FileNode {
        val row = request("GET", "/api/files/entry?path=" + URLEncoder.encode(path, "UTF-8"))
        return FileNode(row.getString("name"), row.getString("path"), row.getBoolean("dir"), emptyList(),
            row.optional("doc_id"), row.optional("generated_by"), row.optional("language"),
            row.opt("project_packages") == true, row.opt("project_members") == true, row.opt("project_profile") == true)
    }

    suspend fun files(): Pair<String, List<FileNode>> {
        val response = request("GET", "/api/files")
        fun decode(array: JSONArray): List<FileNode> = array.objects().map {
            FileNode(it.getString("name"), it.getString("path"), it.getBoolean("dir"), decode(it.optJSONArray("children") ?: JSONArray()), it.optional("doc_id"), it.optional("generated_by"), it.optional("language"), it.opt("project_packages") == true, it.opt("project_members") == true, it.opt("project_profile") == true)
        }
        folderFileTemplates = response.optJSONArray("file_templates")?.objects()?.map {
            FolderFileTemplate(it.getString("id"), it.getString("label"), it.getString("name"))
        } ?: emptyList()
        sourceRootAddress=response.optional("root_path")
        sourceWorkspaceID=response.optional("workspace_id")?.takeIf{it.matches(Regex("[a-f0-9]{32}"))}
        return response.getString("root") to decode(response.getJSONArray("tree"))
    }
    suspend fun projectMembers(path: String, workspace: String): NativeProjectMembership {
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Projects." }
        val query = "/api/project-members?manifest=" + URLEncoder.encode(path, "UTF-8") +
            "&workspace_id=" + URLEncoder.encode(workspace, "UTF-8")
        val wire = request("GET", query)
        check(sourceWorkspaceID == workspace && wire.opt("workspace_id") == workspace) {
            "The workspace changed. Reopen Projects."
        }
        val members = wire.getJSONArray("members")
        val hash = wire.optional("manifest_hash")
            ?.takeIf { it.matches(Regex("[a-f0-9]{64}")) }
        fun readConfigurations(key: String) = wire.optJSONArray(key)?.objects()?.map {
            NativeBuildConfiguration(it.getString("configuration"), it.getString("platform"), it.optional("framework"))
        }
        val configurations = readConfigurations("configurations").orEmpty()
        val lastTest = wire.optJSONObject("last_test")?.let { test ->
            val id = test.optional("terminal") ?: return@let null
            NativeProjectTestTerminal(id, (test.opt("exit_code") as? Number)?.toInt())
        }
        val coverage = wire.optJSONObject("coverage")?.let {
            val path = it.optional("path") ?: return@let null
            val language = it.optional("language") ?: return@let null
            NativeProjectCoverageTarget(path, language)
        }
        return NativeProjectMembership((0 until members.length()).map(members::getString), configurations,
            hash.takeIf { listOf("can_build", "can_rebuild", "can_clean", "can_publish", "can_pack", "can_test", "can_analyze").any { wire.opt(it) == true } },
            wire.opt("can_rebuild") == true, wire.opt("can_clean") == true,
            hash.takeIf { wire.opt("can_edit_members") == true },
            wire.opt("can_publish") == true, wire.opt("can_pack") == true, wire.opt("can_build") == true, readConfigurations("pack_configurations"),
            wire.opt("can_test") == true, readConfigurations("test_configurations"), lastTest, wire.opt("can_analyze") == true, readConfigurations("analyze_configurations"), coverage)
    }

    suspend fun planProjectMemberEdit(path: String, workspace: String, reading: NativeProjectMembership,
                                      member: String, removing: Boolean): Pair<String, String> {
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Projects." }
        val hash = checkNotNull(reading.editHash) { "Membership edits are unavailable for this saved manifest." }
        val body = JSONObject().put("manifest", path).put("workspace_id", workspace).put("manifest_hash", hash)
            .put("member", member).put("operation", if (removing) "remove" else "add")
        val wire = request("POST", "/api/project-members/plan", body)
        val edit = withContext(Dispatchers.Default) { decodeNativePackageEdit(wire, workspace, hash) }
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Projects." }
        return edit
    }

    suspend fun buildProjectMembers(path: String, workspace: String, reading: NativeProjectMembership,
                                    configuration: NativeBuildConfiguration?, operation: NativeProjectOperation = NativeProjectOperation.BUILD,
                                    repeatTest: String? = null): String {
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Projects." }
        val choices = when (operation) {
            NativeProjectOperation.PACK -> reading.packConfigurations
            NativeProjectOperation.TEST -> reading.testConfigurations
            NativeProjectOperation.ANALYZE -> reading.analyzeConfigurations
            else -> null
        } ?: reading.configurations
        check(configuration == null || configuration in choices) { "Choose a saved project configuration." }
        val hash = checkNotNull(reading.buildHash) { "Build is unavailable for this saved manifest." }
        check(reading.supports(operation)) { "${operation.label} is unavailable for this saved manifest." }
        val body = JSONObject().put("manifest", path).put("workspace_id", workspace).put("manifest_hash", hash)
        if (operation != NativeProjectOperation.BUILD) body.put("operation", operation.wire)
        if (repeatTest != null) body.put("repeat_test", repeatTest)
        if (configuration != null) body.put("configuration", JSONObject()
            .put("configuration", configuration.configuration).put("platform", configuration.platform)
            .put("framework", configuration.framework))
        val result = exchange("POST", "/api/project-members/build", writeBody = { it.write(body.toString()) }) { _, stream ->
            JSONObject(stream.bufferedReader(Charsets.UTF_8).use { it.readText() })
        }
        check(sourceWorkspaceID == workspace) { "The workspace changed after the build request." }
        val id = result.getString("id")
        check(id.matches(Regex("term-[a-f0-9]{32}"))) { "The build response had no valid terminal." }
        return id
    }

    suspend fun buildDiagnostics(manifest: String, workspace: String, terminal: String): NativeBuildReport {
        check(sourceWorkspaceID == workspace) { "The build belongs to a different workspace." }
        val query = listOf("manifest" to manifest, "workspace_id" to workspace, "terminal" to terminal)
            .joinToString("&") { (key, value) -> "$key=" + URLEncoder.encode(value, "UTF-8") }
        val wire = request("GET", "/api/project-members/build-diagnostics?$query")
        return withContext(Dispatchers.Default) {
            val done = wire.getBoolean("done")
            fun end(row: JSONObject) = row.optJSONObject("end")?.let {
                NativeBuildEnd(it.optInt("line"), it.optInt("column"))
            }
            val diagnostics = wire.getJSONArray("diagnostics").objects().map {
                val hash = it.optional("source_hash")?.takeIf { done && it.matches(Regex("[a-f0-9]{64}")) }
                NativeBuildDiagnostic(it.getString("path"), it.getInt("line"), it.getInt("column"),
                    it.getString("severity"), it.getString("code"), it.getString("message"), hash,
                    it.optJSONObject("generated_location")?.let { output ->
                        NativeBuildOutput(output.getString("path"), output.getInt("line"), output.getInt("column"),
                            output.optional("source_hash"), end(output))
                    }, end(it))
            }
            NativeBuildReport(diagnostics, done)
        }
    }

    suspend fun projectPackages(path: String, workspace: String): NativePackageReading {
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Packages." }
        val query = "/api/project-packages?manifest=" + URLEncoder.encode(path, "UTF-8") +
            "&workspace_id=" + URLEncoder.encode(workspace, "UTF-8")
        val result = request("GET", query)
        val reading = withContext(Dispatchers.Default) { decodeNativePackages(result, workspace) }
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Packages." }
        return reading
    }

    suspend fun restoreProjectPackages(path: String, workspace: String, reading: NativePackageReading,
                                       action: NativePackageCommand = NativePackageCommand.RESTORE): String {
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Packages." }
        val hash = checkNotNull(reading.commandHash(action)) { "This package action is unavailable for the saved manifest." }
        val body = JSONObject().put("manifest", path).put("workspace_id", workspace).put("manifest_hash", hash)
        // Stream the body so the transport cannot replay a buffered POST.
        val result = exchange("POST", "/api/project-packages/${action.route}", writeBody = { it.write(body.toString()) }) { _, stream ->
            JSONObject(stream.bufferedReader(Charsets.UTF_8).use { it.readText() })
        }
        check(sourceWorkspaceID == workspace) { "The workspace changed after the package request." }
        val id = result.getString("id")
        check(id.matches(Regex("term-[a-f0-9]{32}"))) { "The package command returned no valid terminal." }
        return id
    }

    suspend fun readPackageUpdates(path: String, workspace: String, reading: NativePackageReading): List<NativePackageUpdate> {
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Packages." }
        val hash = checkNotNull(reading.updateReportHash) { "Package updates are unavailable. Reopen Packages." }
        val body = JSONObject().put("manifest", path).put("workspace_id", workspace).put("manifest_hash", hash)
        val wire = exchange("POST", "/api/project-packages/update-report", writeBody = { it.write(body.toString()) }) { _, stream ->
            JSONObject(stream.bufferedReader(Charsets.UTF_8).use { it.readText() })
        }
        check(sourceWorkspaceID == workspace && wire.opt("workspace_id") == workspace) {
            "The workspace changed. Reopen Packages."
        }
        return wire.getJSONArray("updates").objects().map {
            val manifest = it.optJSONObject("review_manifest")?.let { target ->
                NativePackageReviewManifest(target.getString("path"), target.getString("manifest_hash"))
            }
            NativePackageUpdate(it.getString("name"), it.getString("resolved"), it.getString("latest"),
                it.getString("target"), it.optional("review_name"), manifest)
        }
    }

    suspend fun planPackageEdit(path: String, workspace: String, reading: NativePackageReading,
                                name: String, version: String?): Pair<String, String> {
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Packages." }
        val hash = checkNotNull(reading.editHash) { "Package edits are unavailable for this saved manifest." }
        val change = JSONObject().put("kind", if (version == null) "remove" else "set").put("name", name)
        if (version != null) change.put("version", version)
        val body = JSONObject().put("manifest", path).put("workspace_id", workspace)
            .put("manifest_hash", hash).put("change", change)
        val wire = request("POST", "/api/project-packages/plan", body)
        val edit = withContext(Dispatchers.Default) { decodeNativePackageEdit(wire, workspace, hash) }
        check(sourceWorkspaceID == workspace) { "The workspace changed. Reopen Packages." }
        return edit
    }

    suspend fun startupSource(path: String): StartupSource {
        val (reply, text) = sourceRequest("/api/startup-source?path=" + URLEncoder.encode(path, "UTF-8"), "content")
        val root = reply.getString("root_path")
        val identity = reply.optional("workspace_id")
        check(reply.opt("version") == 1 && reply.getString("path") == path && root.isNotEmpty() &&
            (identity == null || identity.matches(Regex("[a-f0-9]{32}")))) { "The startup source address could not be confirmed." }
        return StartupSource(path, text, root, identity, reply.optional("doc_id"))
    }
    suspend fun file(file: FileNode): FileText {
        if (file.docID != null) {
            val (document, text) = sourceRequest("/api/docs/${file.docID}", "source")
            check(!document.has("path") || document.getString("path") == file.path) { "File reply names a different source." }
            return FileText(text, "", document.optional("save_guard"), document.optional("save_guard_reason"))
        }
        val (response, text) = sourceRequest("/api/file?path=" + URLEncoder.encode(file.path, "UTF-8"), "content")
        check(!response.has("path") || response.getString("path") == file.path) { "File reply names a different source." }
        return FileText(text, response.getString("hash"), response.optional("save_guard"), response.optional("save_guard_reason"))
    }
</ui:copy>

Both file save forms carry the original baseline. Agent methods use the same workspace subject and explicit Python backend as the Apple and browser clients.

<ui:copy id="simple-38d4bd61a8-1">
    suspend fun save(file: FileNode, text: String, base: String, hash: String): String {
        if (file.docID != null) {
            request("PUT", "/api/docs/${file.docID}", JSONObject().put("source", text).put("expected", JSONObject().put("source", base).put("disk", base)))
            return hash
        }
        return request("PUT", "/api/file", JSONObject().put("path", file.path).put("content", text).put("base_hash", hash)).getString("hash")
    }
    suspend fun turns(): List<AgentTurn> = agentHistory().first
    suspend fun agentHistory(): Triple<List<AgentTurn>, AgentTotals?, Boolean> {
        val result = request("GET", "/api/docs/workspace/agent/turns")
        val turns = result.getJSONArray("turns").objects().map {
            decodedAgentTurn(it)
        }
        val totals = result.optJSONObject("totals")?.let {
            AgentTotals(listOf("input", "output", "cache_read", "cache_write").sumOf { key -> it.optLong(key) },
                if (it.isNull("usd") || it.optBoolean("subscription")) null else it.optDouble("usd").takeIf(Double::isFinite))
        }
        return Triple(turns, totals, result.optBoolean("message_forks"))
    }

    fun agentEvents() = callbackFlow {
        val socket = debugHTTP.newWebSocket(Request.Builder().url(debugURL).build(), object : WebSocketListener() {
            override fun onMessage(webSocket: WebSocket, bytes: ByteString) {
                if (bytes.size < 2 || bytes[0] != 1.toByte()) return
                val event = runCatching { JSONObject(bytes.substring(1).utf8()) }.getOrNull() ?: return
                if (event.optString("exec_id") == "agent") trySend(event)
            }
            override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) { close() }
            override fun onClosing(webSocket: WebSocket, code: Int, reason: String) { close() }
        })
        awaitClose { socket.cancel() }
    }
    suspend fun send(prompt: String, parent: String?, provider: String, model: String, effort: String, context:JSONObject?=null, fork: Boolean? = null, goalAssigned: Boolean = false): String = request("POST", "/api/docs/workspace/agent",
        JSONObject().put("prompt", prompt).put("context",context ?: JSONObject()).put("parent_id", parent ?: JSONObject.NULL).put("backend", "python").put("provider", provider).put("model", model).put("effort", effort.ifEmpty { null }).put("fork", fork != null).put("parent_is_user", fork == true).put("goal_assigned", goalAssigned)).getString("session_id")
    suspend fun stop() { request("POST", "/api/docs/workspace/agent/stop", JSONObject()) }
    suspend fun openTerminal(): String = request("POST", "/api/terminals", JSONObject().put("title", "Terminal")).getString("id")
    suspend fun terminalInput(id: String, data: String) { request("POST", "/api/terminals/$id/input", JSONObject().put("data", data)) }
    suspend fun terminalResize(id: String, rows: Int, cols: Int) { request("POST", "/api/terminals/$id/resize", JSONObject().put("rows", rows).put("cols", cols)) }
    suspend fun terminalScreen(id: String): String {
        val bytes = java.io.ByteArrayOutputStream(); var offset = 0; var revision = ""
        val maxBytes = 50_000
        while (true) {
            val page = request("GET", "/api/terminals/$id/output?view=screen&offset=$offset&limit=16384&revision=" + URLEncoder.encode(revision, "UTF-8"))
            val part = page.getJSONArray("bytes")
            val nextRevision = page.getString("revision")
            require(part.length() <= 16_384 && (revision.isEmpty() || revision == nextRevision)) {
                "The retained terminal screen changed. Refresh the current screen."
            }
            val size = minOf(part.length(), maxBytes - bytes.size())
            bytes.write(ByteArray(size) { part.getInt(it).toByte() })
            if (page.isNull("next") && size == part.length()) return bytes.toString("UTF-8")
            if (bytes.size() == maxBytes) return bytes.toString("UTF-8") + "\n[Terminal screen truncated.]"
            val next = page.getInt("next")
            require(next > offset && next - offset == part.length()) { "Invalid retained terminal page." }
            offset = next
            revision = nextRevision
        }
    }

}
</ui:copy>

## Share the engine debugger without sharing UI lifetime

Restart Frame re-enters the selected function. Use the current frame, stop
and thread with the normal movement request so stale stack rows cannot send
a frame restart.

Expression suggestions carry the draft and UTF-16 caret position for the
current stopped frame. A replacement draft or retired observation discards
any outstanding request. When the adapter lacks completions, suggest names
from the frame’s already reported locals.

The engine reports active exception filters and conditions on launch. Keep that
selection until a ticketed replacement succeeds. Restart sends only the
confirmed selection so the new adapter can apply it before execution.

Instruction reads match the selected frame, pause and request ticket. Clear the
reading when execution or frame selection changes so stale instructions never
appear at the next stop.

The loaded-module inventory belongs to the runtime session. Read it while the
program runs or pauses, and clear it at session end. A refresh must match the
latest request before it can replace the current inventory.

OkHttp carries the same binary 0x03 session protocol used by Apple and the browser. The ViewModel owns this controller and its coroutine scope, so hiding a pane cannot cancel its debuggee. Socket callbacks publish on the UI scope only after checking the connection generation. Session identity filters late events, controls are never replayed after failure, and launch profiles bind the request to the displayed saved source. Debugger traffic never edits a buffer.

The gutter has already selected a file block. After validating its saved bytes, launch the matching program immediately; a sole application also needs no confirmation. Keep the picker only when discovery cannot identify that program and several applications remain. Automatic launch goes through the same fingerprint, buffer and session guards as a manual choice.

Thread observations belong to one exact session, stopped generation and request.
Decode that identity before accepting provider rows; a list from an earlier stop
cannot replace the current frames. Keep unsigned stop counters as exact decimal
values rather than floating-point JSON coordinates. Bounds reject malformed or
duplicate rows without interpreting an absent capability as an empty thread set.
Thread and frame identities use the DAP signed 32-bit domain, including zero and
negative values. Presence is separate from the numeric value; zero is not a
missing-thread sentinel.

<ui:copy id="simple-android-thread-observations">
data class NativeDebugThread(val id:Long,val name:String)
data class NativeThreadReading(val session:String,val stop:String,val selected:Long,val request:String,val threads:List<NativeDebugThread>)
fun nativeThreadReading(event:JSONObject,session:String,stop:String,selected:Long,request:String):NativeThreadReading {
    fun requireReading(value:Boolean){require(value){"Thread observation changed or is unavailable. Read threads again; the paused stack is retained."}}
    requireReading(event.optString("event")=="threads"&&event.optString("session")==session&&debugStop(event.opt("stop"))==stop&&event.optString("request_id")==request&&debugInteger(event.opt("selected"))==selected)
    val rows=event.optJSONArray("threads");requireReading(rows!=null&&rows.length()<=4096)
    val identities=mutableSetOf<Long>()
    val threads=(0 until rows!!.length()).map{index->val row=rows.optJSONObject(index);val id=row?.let{debugInteger(it.opt("id"))};val name=row?.opt("name") as? String;requireReading(id!=null&&identities.add(id)&&name!=null&&name.length<=4096);NativeDebugThread(id!!,name!!)}
    requireReading(selected in identities)
    return NativeThreadReading(session,stop,selected,request,threads)
}
</ui:copy>

The workspace controller preserves the paused frames while an optional thread
read or selection is pending. Selection is not optimistic: only the engine's
new stopped observation changes frames, and its following list must echo the
selection request. Stepping, reconnecting and newer stops retire held replies.
Evaluation values require the same stopped/thread/frame scope as the displayed
selection, so late old values cannot populate a new thread's inspector.

Selected-frame locals use a separate scoped `state` request and latest ticket.
Selecting a non-top frame never reuses the top frame's locals. A failed locals
read leaves the current stack and thread selector usable; reported stack and
scope errors stay explicit. Retained frames from a failed new stack read are
labeled historical and cannot navigate or evaluate as current coordinates.

A positive adapter source reference takes precedence over a reported disk path.
It cannot reuse even a matching primary launch snapshot for positional display.
Keep launch-output correspondence separate from frame-position correspondence;
until an adapter-source reader is connected, expose that source as unavailable
while retaining thread/frame inspection and readable saved path text. This
boundary is not virtual-source support.

Serialize a unique launch identity before sending Start. A document address alone
cannot distinguish a canceled preparation from a newer launch of the same file.
Admit startup/build/failure replies only for that current identity. Keep at most
64 retired identity/document pairs solely for one-shot cleanup of late owned
Started replies; an unknown identity never grants permission to stop a session.

Saved source-test Debug enters this same transport through a dedicated `start_test` request. Its provider plan is descriptive; admission still recomputes saved contributors in the engine. The pending launch captures the exact plan, facts and a host lifetime predicate. Before adopting Started, require that predicate, the source hash and every binding field, including the complete checked contributor map. An ordinary profile is never selected as a fallback, and test preparation never exposes a temporary profile in the picker.

The owned 30-second deadline retires an unconfirmed launch without retrying. Closing the reading invalidates its preparation, while a positively identified late owned Started can be stopped once. After adoption, keep the process-outcome observer independent of the floating reading: it records completion and available debugger output even if the reading closes. A process exit does not supply a collected test-case verdict. These explanations cover the new admission/lifetime boundaries; they do not resolve the narrative map's other unexplained engine remainder.

Recorded-message Debug uses the same session transport with an extra source
boundary. The normal workspace debugger does not own conversation cards. Its
separate Agent counterpart can hold breakpoints in immutable recorded text,
then sends a turn, side, exact revision and fence line for host preparation.
The host-issued address is used only after its entire reading matches, and is
released after admission. Stopped frames must still name that exact capture and
revision before the message can display their position.

<ui:copy id="simple-android-debug-session">
fun debugURI(path: String): String = languageURI(path)
data class NativeDebugTarget(val path: String, val line: Int, val end: Int)
class SimpleWindowClaim(val origin: URI) {
    lateinit var epoch: String
    var active by mutableStateOf(true)
    lateinit var socket: WebSocket
    private val decisionReplies = java.util.concurrent.ConcurrentHashMap<String, CompletableDeferred<JSONObject>>()

    fun receiveReview(text: String) {
        val value = runCatching { JSONObject(text) }.getOrNull() ?: return
        if (value.optString("kind") == "specification-decision") {
            decisionReplies.remove(value.optString("id"))?.complete(value)
        }
    }

    suspend fun recordDecision(command: JSONObject, id: String) {
        val reply = CompletableDeferred<JSONObject>()
        check(active && decisionReplies.putIfAbsent(id, reply) == null) {
            "Reconnect this workspace before recording a decision."
        }
        try {
            val payload = JSONObject().put("kind", "specification-decision").put("id", id).put("decision", command)
            check(socket.send(payload.toString())) { "The workspace connection ended. Reopen review history." }
            val value = kotlinx.coroutines.withTimeoutOrNull(15_000) { reply.await() }
                ?: error("The review receipt did not arrive. Reopen review history before retrying.")
            check(value.optJSONObject("result")?.optString("event")?.isNotEmpty() == true) {
                value.optString("error", "The review receipt is unavailable. Reopen review history.")
            }
        } finally {
            decisionReplies.remove(id, reply)
        }
    }

    fun ended() {
        active = false
        val error = IllegalStateException("The workspace connection ended. Reopen review history before retrying.")
        for ((id, reply) in decisionReplies) {
            if (decisionReplies.remove(id, reply)) reply.completeExceptionally(error)
        }
    }
    fun close() { ended(); socket.close(1001, null) }
}

private val debugHTTP = OkHttpClient.Builder().retryOnConnectionFailure(false).build()
class NativeDebugger(private val engine: Engine, private val scope: CoroutineScope, private val recordedMessages: Boolean = false) {
    var status by mutableStateOf("idle"); private set
    var supportsPause by mutableStateOf(false); private set
    private var pauseRequest by mutableStateOf<String?>(null)
    val pausePending get() = pauseRequest != null
    val canPause get() = supportsPause && status == "running" && sessionID != null && !pausePending
    var supportsBreakpointMute by mutableStateOf(false); private set
    var breakpointsMuted by mutableStateOf(false); private set
    private var muteRequest by mutableStateOf<String?>(null)
    val breakpointMutePending get() = muteRequest != null
    val canMuteBreakpoints get() = supportsBreakpointMute && sessionID != null
        && (status == "running" || status == "paused") && !breakpointMutePending
    var message by mutableStateOf(""); private set
    var owner by mutableStateOf(""); private set
    var sessionID: String? = null; private set
    var frames by mutableStateOf<List<JSONObject>>(emptyList()); private set
    var variables by mutableStateOf<List<JSONObject>>(emptyList()); private set
    var threadReading by mutableStateOf<NativeThreadReading?>(null);private set
    var threadNotice by mutableStateOf("");private set
    var threadBusy by mutableStateOf(false);private set
    var frameNotice by mutableStateOf("");private set
    var framesCurrent by mutableStateOf(false);private set
    private var stoppedGeneration:String?=null
    private var stoppedThread:Long?=null
    private var threadRequest:String?=null
    private var selectingThread:Long?=null
    private val pendingValues=mutableMapOf<String,String>()
    private var frameRequest:String?=null
    data class SmartStepTarget(val id: Long, val label: String)
    private var smartStepRequest: String? = null
    private data class ValueEdit(val scope: NativeDebugScope, val request: String, val name: String)
    private var variableEdit: ValueEdit? = null
    var variableEditPending by mutableStateOf(false); private set

    private fun retireVariableEdit() {
        variableEdit = null
        variableEditPending = false
    }
    data class ExceptionDetails(val title: String, val message: String?, val mode: String, val stack: String?)
    private var exceptionRequest: String? = null
    private var exceptionStop by mutableStateOf(false)
    var exceptionPending by mutableStateOf(false); private set
    var exceptionDetails by mutableStateOf<ExceptionDetails?>(null); private set
    var exceptionNotice by mutableStateOf(""); private set
    val canReadException get() = status == "paused" && exceptionStop && selectingThread == null &&
        stoppedGeneration != null && stoppedThread != null && capabilities.optBoolean("exception_info")

    private fun retireExceptionRead() {
        exceptionRequest = null
        exceptionPending = false
        exceptionDetails = null
        exceptionNotice = ""
    }
    var smartStepPending by mutableStateOf(false); private set
    var smartStepTargets by mutableStateOf<List<SmartStepTarget>?>(null); private set
    val canSmartStep get() = status == "paused" && framesCurrent && selectedFrame != null &&
        selectingThread == null && capabilities.optBoolean("step_in_targets")
    private fun retireSmartStep() {
        smartStepRequest = null
        smartStepTargets = null
        smartStepPending = false
    }
    private data class Movement(val request:String,val stop:String,val thread:Long,val frame:Long?,val current:Boolean,val variables:List<JSONObject>,val reading:NativeThreadReading?)
    private var movement:Movement?=null
    private data class SourceTestLaunch(val body:JSONObject,val plan:TestDebugPlan,val facts:SourceTestScan,val current:()->Boolean,val admitted:(String)->Unit,val rejected:(String)->Unit,val outcome:(String,String,Int?)->Unit)
    private var sourceTestDeadline:kotlinx.coroutines.Job?=null
    private var sourceTestPreparing=false
    private var sourceTestLaunch:SourceTestLaunch?=null
    private var sourceTestOutcome:((String,String,Int?)->Unit)?=null
    private data class RecordedLaunch(val uri: String, val hash: String, val closingLine: Int, val current: () -> Boolean)
    private var recordedLaunch: RecordedLaunch? = null
    private var pendingRecordedContext: String? = null
    private var launchRequest:String?=null
    private var launchDocument:String?=null
    private val retiredLaunches=linkedMapOf<String,String>()
    var capabilities by mutableStateOf(JSONObject()); private set
    var catalogNotices by mutableStateOf<List<String>>(emptyList());private set
    var attachReading by mutableStateOf<String?>(null);private set
    private var attaching=false
    val breakpointModel=NativeBreakpointModel()
    val variableTree=NativeVariableTree()
    val adapterSources=NativeAdapterSourceModel()
    val sourceLineage=NativeSourceLineage()
    private val breakpointBuffers=mutableMapOf<String,java.lang.ref.WeakReference<DocumentBuffer>>()
    private val breakpointPaths=mutableMapOf<String,String>()
    private var launchHash:String?=null
    private var launchTicket=0L
    private var retainedProgramProfile: JSONObject? = null
    private var restartSession: String? = null
    val canRestart get() = sessionID != null && (status == "paused" || status == "running")
        && retainedProgramProfile != null && !attaching && !recordedMessages
        && launchBuffer?.let { !it.dirty && !it.saving && !it.resourceDeleted && !it.startupObservation
            && it.file.path == owner && it.text == launchSource } == true
    private var runSourceHashes by mutableStateOf<Map<String,String>>(emptyMap())
    private var launchSourceBindings=emptyMap<String,Pair<NativeSourceSnapshot,String>>()
    val breakpoints get()=breakpointModel.intents.values.associate{intent->val buffer=breakpointBuffers[intent.source.identity]?.get();intent.source.path to (buffer?.let{breakpointRows(it)} ?: if(active)emptyList() else breakpointModel.rows(intent.source,null,null))}
    var terminalID by mutableStateOf<String?>(null); private set
    var values by mutableStateOf<Map<String, String>>(emptyMap()); private set
    var watches by mutableStateOf<List<String>>(emptyList()); private set
    var profiles by mutableStateOf<List<JSONObject>>(emptyList()); private set
    var offer by mutableStateOf<JSONObject?>(null); private set
    var launchSource = ""; private set
    private var sourceSnapshots by mutableStateOf<Map<String, String>>(emptyMap())
    var targets by mutableStateOf<List<NativeDebugTarget>>(emptyList()); private set
    private var launchProgram: String? = null
    private var launchAnchor: Int? = null
    private var terminalOutputJob: kotlinx.coroutines.Job? = null
    private var catalog: JSONObject? by mutableStateOf(null)
    private data class LaunchPreferenceKey(val workspace: String, val owner: String, val program: String?, val run: Boolean)
    private val launchPreferences = mutableMapOf<LaunchPreferenceKey, String>()

    private fun launchPreferenceKey(catalog: JSONObject, run: Boolean): LaunchPreferenceKey? =
        (catalog.opt("workspace") as? String)?.let { LaunchPreferenceKey(it, owner, launchProgram, run) }
    private var commandProfileRevision: Long? by mutableStateOf(null)
    var runningProfile by mutableStateOf(false); private set
    private var preparingRun by mutableStateOf(false)
    val commandProfiles: List<JSONObject>
        get() = if (commandProfileRevision == null) emptyList()
        else catalog?.optJSONArray("profiles")?.objects()?.filter {
            it.opt("can_run") as? Boolean ?: (it.isNull("attach") &&
                (it.opt("can_debug") == false || (it.optString("program").endsWith(".py") && it.optString("id") != "fence-debug")))
        }.orEmpty()
    private var launchBuffer: DocumentBuffer? = null
    private var pausedLine: Int? = null
    private var selectedFrame by mutableStateOf<Long?>(null)
    private var topVariables: List<JSONObject> = emptyList()
    private var stopPending = false
    private var epoch = UUID.randomUUID()
    private var socket: WebSocket? = null
    var onLocation: ((String, Int) -> Unit)? = null
    var onTerminal: ((String, DocumentBuffer?) -> Unit)? = null
    var emitForTest: ((JSONObject) -> Unit)? = null
    var observeRequestForTest: ((JSONObject) -> Unit)? = null
    val active get() = status in listOf("starting", "running", "paused", "stopping")
    val hasInspection get()=active||owner.isNotEmpty()&&(status!="idle"||(!preparingRun&&message.isNotBlank())||profiles.isNotEmpty()||offer!=null)
        ||breakpointModel.intents.isNotEmpty()||adapterSources.reading!=null
    private fun isRecordedSource(buffer: DocumentBuffer): Boolean = recordedMessages && buffer.file.generatedBy == "conversation"
    private fun isAgentDraft(buffer: DocumentBuffer): Boolean =
        recordedMessages && buffer.isAgentDraft && !buffer.readOnly
    private fun sourceSnapshot(buffer:DocumentBuffer)=NativeSourceSnapshot(buffer.debugIdentity,buffer.file.path,buffer.text,(!buffer.dirty||isAgentDraft(buffer))&&!buffer.saving,(!buffer.readOnly||isRecordedSource(buffer))&&!buffer.saving)
    private fun currentBreakpointSource(identity:String)=breakpointBuffers[identity]?.get()?.let{sourceSnapshot(it)}
    fun registerSource(buffer:DocumentBuffer,confirmedAddressChange:Boolean=false){
        breakpointBuffers[buffer.debugIdentity]=java.lang.ref.WeakReference(buffer);breakpointPaths[buffer.file.path]=buffer.debugIdentity
        if(confirmedAddressChange)breakpointModel.readdress(sourceSnapshot(buffer))
    }
    fun breakpointReadingPage(buffer:DocumentBuffer,page:Int)=breakpointModel.readingPage(sourceSnapshot(buffer),page)
    fun breakpointReadings(buffer:DocumentBuffer)=breakpointModel.readings(sourceSnapshot(buffer))
    fun breakpointRows(buffer:DocumentBuffer):List<JSONObject>{val source=sourceSnapshot(buffer);val bound=active&&sourceMatches(buffer);return breakpointModel.rows(source,if(bound)sessionID else null,if(bound)sourceLineage.hash(source) else null).ifEmpty {
        if(bound)breakpointModel.rows(source,null,null) else emptyList()
    }}
    fun breakpointNotice(buffer:DocumentBuffer):String{val source=sourceSnapshot(buffer);if(active&&!sourceMatches(buffer))return "Source positions and breakpoint intentions are unbound to this editor identity or resource namespace. The runtime session and previous stack remain available; restart or review restoration before applying coordinates.";return breakpointModel.notice(source,sessionID,sourceLineage.hash(source))}
    fun resourceSourcesChanged(routes:List<NativeSourceRoute>){
        sourceLineage.transition(routes);breakpointModel.retireSession()
        if(active)message="Source namespace changed. Runtime session controls and history remain available, but positions and breakpoint mutations are unbound. Restart from current saved source, or review a guarded restoration of the original editor identity."
    }
    fun discardBreakpointIntentions(buffer:DocumentBuffer){if(active){message="Stop the current session before discarding stale breakpoint intentions.";return};breakpointModel.discard(buffer.debugIdentity)}
    fun line(path: String): Int? {
        if (attaching||status != "paused"||!framesCurrent) return null
        val frame = frames.firstOrNull { it.optLong("id") == selectedFrame } ?: frames.firstOrNull()
        if((frame?.opt("source_reference") as? Number)?.toDouble()?.let{it>0}==true)return null
        if (recordedMessages) {
            val reading = recordedLaunch ?: return null
            return frame?.takeIf { path == owner && reading.current() && it.optBoolean("in_document") &&
                it.optString("source") == reading.uri && it.optString("source_hash") == reading.hash && !it.isNull("line") }?.getInt("line")
        }
        if (path == owner && frame?.optBoolean("in_document") == true) return if (frame.isNull("line")) null else frame.getInt("line")
        if (frame?.optString("source") == path) return if (frame.isNull("source_line")) null else frame.getInt("source_line")
        return if (path == owner && selectedFrame == frames.firstOrNull()?.optLong("id")) pausedLine else null
    }
    fun sourceEditor(runtime:String):DocumentBuffer?=sourceLineage.sources[runtime]?.identity?.let{breakpointBuffers[it]?.get()}
    fun sourceMatches(buffer: DocumentBuffer) = !attaching&&!buffer.resourceDeleted&&
        (!recordedMessages || recordedLaunch?.current?.invoke() == true) && sourceLineage.matches(sourceSnapshot(buffer))
    val adapterSourceRequired get()=frames.firstOrNull{debugInteger(it.opt("id"))==selectedFrame}?.let{(it.opt("source_reference") as? Number)?.toString()?.toLongOrNull()?.let{reference->reference>0}}==true
    fun positionSourceMatches(buffer:DocumentBuffer)=!adapterSourceRequired&&sourceMatches(buffer)
    suspend fun rememberSource(buffer: DocumentBuffer) {
        if(attaching||buffer.file.path==owner||status!="paused"||!framesCurrent||buffer.dirty)return
        val frame=frames.firstOrNull{debugInteger(it.opt("id"))==selectedFrame} ?: return
        if((frame.opt("source_reference") as? Number)?.toString()?.toLongOrNull()?.let{it>0}==true)return
        if(frame.optional("source")!=buffer.file.path)return
        val expected=frame.optional("source_hash")?.removePrefix("sha256:")?.lowercase()?.takeIf{it.matches(Regex("[0-9a-f]{64}"))} ?: return
        val source=buffer.text;val file=buffer.file;val session=sessionID;val stop=stoppedGeneration;val thread=stoppedThread;val selected=selectedFrame;val namespace=sourceLineage.epoch
        val hash=kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default){java.security.MessageDigest.getInstance("SHA-256").digest(source.toByteArray(Charsets.UTF_8)).joinToString(""){"%02x".format(it)}}
        if(status=="paused"&&framesCurrent&&sessionID==session&&stoppedGeneration==stop&&stoppedThread==thread&&selectedFrame==selected&&buffer.file===file&&buffer.text==source&&!buffer.dirty&&!buffer.resourceDeleted&&hash==expected&&sourceLineage.learn(file.path,sourceSnapshot(buffer),expected,namespace)){registerSource(buffer);sourceSnapshots=sourceSnapshots+(file.path to source);runSourceHashes=runSourceHashes+(file.path to expected)}
    }
    fun locationGuard(path:String,line:Int):()->Boolean {
        val session=sessionID;val stop=stoppedGeneration;val thread=stoppedThread;val frame=selectedFrame;val connection=epoch;val namespace=sourceLineage.epoch
        return {sourceLineage.epoch==namespace&&epoch==connection&&sessionID==session&&status=="paused"&&framesCurrent&&stoppedGeneration==stop&&stoppedThread==thread&&selectedFrame==frame&&this.line(path)==line}
    }
    // Run and Debug share saved-source resolution and the catalog fingerprint.
    suspend fun prepare(buffer: DocumentBuffer, line: Int = 0, program: String? = null,
                        chooseProfile: Boolean = false, run: ((String) -> Unit)? = null) {
        if (runningProfile) { message = "Wait for the current Run request."; return }
        if (buffer.resourceDeleted) { message = "Restore this source or save a copy before launching."; return }
        if (recordedMessages) { message = "Choose Debug on a complete recorded code fence."; return }
        if (buffer.startupObservation) { message = "Refresh Files to confirm this source before debugging."; return }
        if (active) { message = "Stop the current debugger before launching another program."; return }
        if (buffer.dirty || buffer.saving) { message = "Save this file before launching so the program uses the displayed text."; return }
        close(); val current = epoch;val namespace=sourceLineage.epoch
        preparingRun = run != null
        commandProfileRevision = if (chooseProfile || run != null) buffer.sourceRevision else null
        registerSource(buffer)
        owner = buffer.file.path; launchBuffer = buffer; launchSource = buffer.text; sourceSnapshots = mapOf(owner to launchSource); message = "Resolving launch targets…"; targets = emptyList()
        try {
            val literate = buffer.file.docID != null || owner.substringAfterLast('.').lowercase() in listOf("md", "markdown")
            val inlineTarget = inlineDebugPath(buffer.text, owner, line, launch = true, run = run != null)
            var target = program ?: inlineTarget ?: inlineDebugPath(buffer.text, owner, line)
            if (literate && target == null) {
                val id = buffer.file.docID ?: run { message = "Refresh files to discover this document before choosing a file block to debug."; return }
                val rendered = engine.request("GET", "/api/docs/$id/render")
                if (epoch != current || sourceLineage.epoch!=namespace || buffer.file.path!=owner || buffer.resourceDeleted || buffer.text != launchSource || buffer.dirty) return
                targets = rendered.getJSONArray("blocks").objects().mapNotNull { block ->
                    val span = block.optJSONArray("span"); val bytes = launchSource.toByteArray(Charsets.UTF_8)
                    if (block.optString("kind") != "file" || block.isNull("path") || span == null || span.length() != 2 || span.getInt(0) < 0 || span.getInt(1) < span.getInt(0) || span.getInt(1) > bytes.size) null
                    else NativeDebugTarget(block.getString("path"), bytes.take(span.getInt(0)).count { it == 10.toByte() }, bytes.take(span.getInt(1)).count { it == 10.toByte() })
                }
                target = targets.firstOrNull { line in it.line..it.end }?.path
                if (target == null && !chooseProfile && run == null) { message = if (targets.isEmpty()) "No file blocks to debug. Add a supported file block and save this document." else "Choose the file block to debug."; return }
            }
            launchProgram = target
            launchAnchor = line.takeIf { target != null && inlineTarget == target }
            val query = JSONObject().put("uri", debugURI(owner)).put(if (literate) "expected_document" else "expected_source", launchSource)
            if (target != null) query.put("program", target)
            val result = engine.request("POST", "/api/launch-profiles", query)
            if (epoch != current || sourceLineage.epoch!=namespace || buffer.file.path!=owner || buffer.resourceDeleted || buffer.text != launchSource || buffer.dirty) return
            catalogNotices=nativeCatalogNotices(result)
            catalog = result
            if (run != null) {
                val candidates = commandProfiles
                val previous = (result.optJSONObject("previous_profiles")?.opt("run") as? String)
                    ?: launchPreferenceKey(result, run = true)?.let(launchPreferences::get)
                val remembered = candidates.firstOrNull { it.optString("id") == previous }
                if (!chooseProfile && previous != null && remembered == null) {
                    message = "The previous Run profile is unavailable. Choose another target."
                    return
                }
                val automatic = remembered ?: candidates.firstOrNull {
                    it.optString("program") == (target ?: result.optString("viewed", owner)) ||
                        (it.optString("id") == "fence-run" && target?.startsWith("fence:") == true)
                } ?: candidates.firstOrNull { it.opt("default") == true }
                    ?: candidates.filter { !it.isNull("program") }.singleOrNull()
                    ?: candidates.singleOrNull()
                if (!chooseProfile && automatic != null) {
                    runProfile(automatic, buffer, run)
                    return
                }
                message = if (candidates.isEmpty()) "No Run targets. Configure a launch profile in this project and try again." else "Choose a Run target."
                return
            }
            val protocol=(result.opt("debug_protocol") as? Number)?.toString()?.toIntOrNull()
            if(protocol==null||protocol<3){catalog=null;profiles=emptyList();offer=null;message="Debug unavailable: this engine does not support source-bound debugger protocol 3. Reconnect with the updated engine before launching; the source editor remains unchanged.";return}
            profiles = result.getJSONArray("profiles").objects().filter { it.opt("can_debug")==true }.onEach{nativeAttachProfile(it)}
            val previous = (result.optJSONObject("previous_profiles")?.opt("debug") as? String)
                ?: launchPreferenceKey(result, run = false)?.let(launchPreferences::get)
            val remembered = profiles.firstOrNull { it.optString("id") == previous && nativeAttachProfile(it) == null }
            if (!chooseProfile && previous != null && remembered == null) {
                message = "The previous Debug profile is unavailable. Choose another target."
                return
            }
            val automatic = remembered ?: profiles.firstOrNull { it.optString("program") == (target ?: result.optString("viewed", owner)) } ?: profiles.firstOrNull{it.opt("default")==true&&nativeAttachProfile(it)!=null} ?: profiles.singleOrNull()
            if (!chooseProfile&&automatic != null) { launch(automatic); return }
            message = when {
                chooseProfile && commandProfiles.isNotEmpty() -> "Choose a launch target."
                profiles.isEmpty() -> "No debug launch targets. Configure a debug profile in this project and try again."
                else -> "Choose a debug target."
            }
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (failure: Exception) { if (epoch == current) message = "${failure.message} Save or refresh this file and try launching again." }
    }
    suspend fun launchSourceTest(buffer:DocumentBuffer,body:JSONObject,plan:TestDebugPlan,facts:SourceTestScan,current:()->Boolean,admitted:(String)->Unit,rejected:(String)->Unit,outcome:(String,String,Int?)->Unit) {
        if(active||!current()||!plan.available||buffer.dirty||buffer.saving||buffer.resourceDeleted){rejected("Test Debug context changed or another debugger is active. No Start was sent.");return}
        close();registerSource(buffer);owner=buffer.file.path;launchBuffer=buffer;launchSource=buffer.text
        val profile=JSONObject().put("id","source-test")
        catalog=JSONObject().put("fingerprint","");profiles=emptyList();launchProgram=null
        val pending=SourceTestLaunch(JSONObject(body.toString()),plan,facts,current,admitted,rejected,outcome)
        sourceTestLaunch=pending;catalogNotices=plan.notices
        launch(profile,pending)
    }

    internal fun retireAgentDraft(buffer: DocumentBuffer) {
        if (launchBuffer === buffer) close()
        breakpointModel.discard(buffer.debugIdentity)
    }

    suspend fun prepareRecordedFence(buffer: DocumentBuffer, reading: AgentFenceReading, line: Int) {
        if (active) { message = "Stop the current Agent debugger before launching another fence."; return }
        if (!(if (reading.draft) isAgentDraft(buffer) else isRecordedSource(buffer)) || !reading.current() || buffer.text != reading.source) return
        val closing = buffer.inlineMarkup.takeIf { it.source == reading.source }?.debug?.recordedClosing?.get(line) ?: return
        close()
        val preparation = epoch
        val workspace = engine.sourceRootAddress
        owner = buffer.file.path
        launchBuffer = buffer
        launchSource = reading.source
        var requested: String? = null
        try {
            check(workspace != null) { "The workspace identity is unconfirmed. Refresh Files and try Debug again." }
            val snapshot = sourceSnapshot(buffer)
            val hash = withContext(Dispatchers.Default) { debugHash(snapshot.text) }
            if (epoch != preparation || !reading.current() || snapshot != sourceSnapshot(buffer)) return
            val proof = engine.request("POST", reading.endpoint("fence-debug"),
                reading.body(hash, line))
            val id = proof.optional("id")?.takeIf { it.matches(Regex("[a-f0-9]{16}")) }
            val uri = proof.optional("uri")
            check(id != null && uri == "hick-project:///$id/message.md" && proof.opt("version") == 1 &&
                proof.opt("started") == false && proof.optString("turn") == reading.turn && proof.optString("side") == reading.side &&
                proof.optString("source_hash") == hash && debugInteger(proof.opt("opening_line")) == line.toLong() &&
                proof.optString("workspace") == workspace) { "Recorded fence did not match this message. Refresh the conversation and try Debug again." }
            requested = id
            if (epoch != preparation || !reading.current() || snapshot != sourceSnapshot(buffer) || engine.sourceRootAddress != workspace) return
            registerSource(buffer)
            val intent = breakpointModel.intents[buffer.debugIdentity]?.takeIf { breakpointModel.matches(it, snapshot) }
            intent?.let { breakpointModel.stamp(buffer.debugIdentity, it.revision, hash) }
            launchHash = hash
            launchSourceBindings = mapOf(buffer.debugIdentity to (snapshot to hash))
            sourceLineage.begin(launchSourceBindings.values.toList())
            recordedLaunch = RecordedLaunch(checkNotNull(uri), hash, closing, reading.current)
            onLocation = { path, pausedLine ->
                val current = locationGuard(path, pausedLine)
                if (!reading.draft && path == buffer.file.path && current() && sourceMatches(buffer)) {
                    buffer.debugRevealSource = reading.source
                    buffer.debugRevealCurrent = { current() && sourceMatches(buffer) }
                    buffer.debugReveal = pausedLine to ((buffer.debugReveal?.second ?: 0) + 1)
                }
            }
            pendingRecordedContext = id
            requested = null
            startWire(checkNotNull(uri)) { request ->
                breakpointModel.request(snapshot, "pending-start", request)
                JSONObject().put("op", "start").put("doc", uri).put("request_id", request).put("source_hash", hash)
                    .put("breakpoints", JSONArray(intent?.marks.orEmpty()))
            }
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (failure: Exception) {
            if (epoch == preparation) fail("${failure.message} Reopen the recorded fence and choose Debug again.")
        } finally {
            requested?.let { releaseRecordedContext(it) }
        }
    }

    private fun releaseRecordedContext(id: String? = pendingRecordedContext) {
        if (id == null) return
        if (pendingRecordedContext == id) pendingRecordedContext = null
        scope.launch(start = kotlinx.coroutines.CoroutineStart.UNDISPATCHED) {
            withContext(kotlinx.coroutines.NonCancellable) {
                runCatching { engine.request("DELETE", "/api/project-contexts/$id") }
            }
        }
    }

    suspend fun runProfile(profile: JSONObject, buffer: DocumentBuffer, terminal: (String) -> Unit) {
        if (runningProfile) return
        val reading = catalog
        if (reading == null || launchBuffer !== buffer || commandProfiles.none { it.optString("id") == profile.optString("id") } ||
            commandProfileRevision != buffer.sourceRevision || buffer.file.path != owner || buffer.text != launchSource ||
            buffer.resourceDeleted || buffer.dirty || buffer.saving || active) {
            message = "The source or launch target changed. Save and choose Launch profiles again."
            return
        }
        runningProfile = true
        try {
            val literate = buffer.file.docID != null || owner.substringAfterLast('.').lowercase() in listOf("md", "markdown")
            val body = JSONObject().put("uri", debugURI(owner))
                .put(if (literate) "expected_document" else "expected_source", launchSource)
                .put("profile", JSONObject().put("id", profile.getString("id")).put("fingerprint", reading.getString("fingerprint")))
            launchProgram?.let { body.put("program", it) }
            val request = epoch
            val revision = buffer.sourceRevision
            val anchor = launchAnchor
            val id = engine.request("POST", "/api/launch-profiles/run", body).getString("id")
            if (request != epoch || revision != buffer.sourceRevision || buffer.resourceDeleted) return
            launchPreferenceKey(reading, run = true)?.let { launchPreferences[it] = profile.getString("id") }
            message = ""
            terminal(id)
            if (literate && anchor != null) readInlineTerminal(id, buffer, inlineLaunchEnd(buffer.text, anchor))
        } catch (cancelled: kotlinx.coroutines.CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            message = failure.message.orEmpty()
        } finally {
            runningProfile = false
        }
    }
    private fun readInlineTerminal(id: String, buffer: DocumentBuffer, line: Int) {
        if (!Regex("^term-[0-9a-f]{32}$").matches(id)) return
        terminalOutputJob?.cancel()
        val revision = buffer.sourceRevision
        val path = buffer.file.path
        buffer.terminalOutputRevision = revision
        buffer.terminalOutput = emptyMap()
        fun current() = !buffer.resourceDeleted && buffer.sourceRevision == revision && buffer.file.path == path
        terminalOutputJob = scope.launch {
            repeat(120) {
                if (!current()) return@launch
                val page = try {
                    engine.request("GET", "/api/terminals/$id/output?view=screen&offset=0&limit=16384")
                } catch (cancelled: kotlinx.coroutines.CancellationException) {
                    throw cancelled
                } catch (_: Exception) {
                    return@launch
                }
                val bytes = page.optJSONArray("bytes") ?: return@launch
                if (!current() || page.optString("session") != id || bytes.length() > 16384) return@launch
                val text = ByteArray(bytes.length()) { bytes.getInt(it).toByte() }.toString(Charsets.UTF_8)
                if (buffer.terminalOutput[line] != text) buffer.terminalOutput = if (text.isEmpty()) emptyMap() else mapOf(line to text)
                if (page.optBoolean("output_done")) return@launch
                kotlinx.coroutines.delay(500)
            }
        }
    }

    suspend fun launch(profile:JSONObject)=launch(profile,null)
    private suspend fun launch(profile: JSONObject, test: SourceTestLaunch?, restarting: Boolean = false, functions: List<NativeFunctionBreakpoint> = emptyList(), exceptionFilters: ExceptionSelection? = null) {
        val buffer = launchBuffer; val catalog = catalog
        val ownedProfile = if (restarting) retainedProgramProfile === profile
            else profiles.any { it.optString("id") == profile.optString("id") }
        if (buffer == null || catalog == null || (test == null && !ownedProfile)
            || (restarting && buffer.startupObservation) || buffer.text != launchSource || buffer.file.path!=owner || buffer.resourceDeleted || buffer.dirty || buffer.saving || active) {
            message = "The source or launch target changed. Save and choose Debug again."; return
        }
        if(test!=null&&!test.current()){sourceTestLaunch=null;test.rejected("Test Debug context changed before launch. No Start was sent.");return}
        val attach=try{nativeAttachProfile(profile)}catch(e:Exception){message=e.message.orEmpty();return};attaching=attach!=null;attachReading=attach?.notice
        val preparation=epoch;val ticket=++launchTicket;val namespace=sourceLineage.epoch;val primarySource=sourceSnapshot(buffer)
        val candidates=if(attaching)emptyList() else breakpointModel.intents.values.filter{intent->val current=currentBreakpointSource(intent.source.identity);current!=null&&current.saved&&breakpointPaths[current.path]==current.identity&&breakpointModel.matches(intent,current)}
        val hashes=kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default){candidates.associate{it.source.identity to debugHash(it.source.text)} to debugHash(primarySource.text)}
        if((test!=null&&!test.current())||sourceLineage.epoch!=namespace||sourceSnapshot(buffer)!=primarySource||epoch!=preparation||ticket!=launchTicket||active||buffer.text!=launchSource||buffer.dirty||buffer.saving||candidates.any{intent->val current=currentBreakpointSource(intent.source.identity);current==null||!current.saved||!breakpointModel.matches(intent,current)||breakpointModel.intents[intent.source.identity]?.revision!=intent.revision}){message="Source or breakpoint intentions changed while preparing launch. Review and choose Debug again.";sourceTestLaunch=null;test?.rejected?.invoke(message);return}
        for(intent in candidates)breakpointModel.stamp(intent.source.identity,intent.revision,hashes.first.getValue(intent.source.identity))
        launchHash=hashes.second
        launchSourceBindings=candidates.associate{it.source.identity to (it.source to hashes.first.getValue(it.source.identity))}+(buffer.debugIdentity to (sourceSnapshot(buffer) to hashes.second))
        if(attaching){launchSourceBindings=emptyMap();sourceLineage.clear()}else sourceLineage.begin(launchSourceBindings.values.toList())
        retainedProgramProfile = profile.takeIf { test == null && !attaching && !recordedMessages }
        if (retainedProgramProfile != null) {
            launchPreferenceKey(catalog, run = false)?.let { launchPreferences[it] = profile.getString("id") }
        }
        val address = test?.plan?.sourceURI ?: debugURI(owner)
        startWire(address) { requestID ->
            val request = JSONObject().put("op", "start").put("request_id",requestID).put("source_hash",launchHash).put("doc", address)
                .put("profile", JSONObject().put("id", profile.getString("id")).put("fingerprint", catalog.getString("fingerprint")))
            if(!attaching)launchProgram?.let { request.put("program", it) }
            exceptionFilters?.let {
                request.put("exception_filters", JSONArray(it.filters.sorted()))
                if (it.conditions.isNotEmpty()) request.put("exception_filter_options", it.wireOptions())
            }
            if (functions.isNotEmpty()) request.put("function_breakpoints", JSONArray(functions.map { it.wire() }))
            val sources=JSONObject();val sourceHashes=JSONObject();var primary=JSONArray()
            for(intent in candidates){val source=currentBreakpointSource(intent.source.identity) ?: continue;breakpointModel.request(source,"pending-start",requestID);if(source.path==owner)primary=JSONArray(intent.enabledMarks) else {sources.put(debugURI(source.path),JSONArray(intent.enabledMarks));sourceHashes.put(debugURI(source.path),hashes.first.getValue(source.identity))}}
            request.put("breakpoints",primary).put("sources",sources).put("source_hashes",sourceHashes)
            if(test!=null){request.put("op","start_test").put("source_test",test.body);request.remove("profile");request.remove("program")}
            if(test!=null)waitForSourceTest(requestID,30_000,preparing=false)
            request
        }
    }

    private fun startWire(address: String, request: (String) -> JSONObject) {
        status = "starting"; message = ""; profiles = emptyList(); values = emptyMap(); variables = emptyList(); frames = emptyList(); pausedLine = null; offer = null
        val requestID = UUID.randomUUID().toString()
        launchRequest = requestID
        launchDocument = address
        val current = epoch
        if (emitForTest == null) socket = debugHTTP.newWebSocket(Request.Builder().url(engine.debugURL).build(), object : WebSocketListener() {
            override fun onMessage(webSocket: WebSocket, bytes: ByteString) {
                val data = bytes.toByteArray()
                if (data.size < 2 || data[0] != 3.toByte()) return
                val event = runCatching { JSONObject(data.copyOfRange(1, data.size).toString(Charsets.UTF_8)) }.getOrNull() ?: return
                scope.launch { if (epoch == current) receive(event) else if(event.optString("event")=="started")cleanupRetiredLaunch(event) }
            }
            override fun onFailure(webSocket: WebSocket, failure: Throwable, response: Response?) {
                scope.launch { if (epoch == current) fail("Debugger disconnected: ${failure.message}. Reconnect explicitly; commands were not retried.") }
            }
            override fun onClosing(webSocket: WebSocket, code: Int, reason: String) { webSocket.close(code, reason) }
            override fun onClosed(webSocket: WebSocket, code: Int, reason: String) {
                scope.launch { if (epoch == current && active) fail("Debugger connection closed. Reconnect explicitly; commands were not retried.") }
            }
        })
        send(request(requestID))
    }
    private fun waitForSourceTest(request:String,milliseconds:Long,preparing:Boolean) {
        sourceTestDeadline?.cancel()
        sourceTestPreparing=preparing
        sourceTestDeadline=scope.launch {
            kotlinx.coroutines.delay(milliseconds)
            expireSourceTestPreparation(request,preparing)
        }
    }
    internal fun expireSourceTestPreparation(request:String,preparing:Boolean=false) {
        if(request!=launchRequest||sourceTestLaunch==null||sessionID!=null||sourceTestPreparing!=preparing)return
        val phase=if(preparing)"Test Debug session was not confirmed within the preparation wait."
                 else "Test Debug admission was not confirmed within 30 seconds."
        fail("$phase No request was retried. A late owned session will be stopped.")
    }
    private fun send(request: JSONObject) {
        observeRequestForTest?.invoke(JSONObject(request.toString()))
        emitForTest?.let { it(request); return }
        if (socket?.send((byteArrayOf(3) + request.toString().toByteArray(Charsets.UTF_8)).toByteString()) != true) fail("Debugger command was not sent. Reconnect explicitly; it was not retried.")
    }
    private fun retireThreads(forgetStop:Boolean=false){retireExpressionSuggestions();retireDisassembly();retireVariableEdit();retireExceptionRead();retireSmartStep();adapterSources.retire();variableTree.clear();threadReading=null;threadNotice="";threadBusy=false;threadRequest=null;selectingThread=null;pendingValues.clear();frameRequest=null;frameNotice="";framesCurrent=false;if(forgetStop){stoppedGeneration=null;stoppedThread=null;selectedFrame=null}}
    private fun retireLaunch(){pauseRequest=null;supportsPause=false;resetSessionControls();sourceTestPreparing=false;val id=launchRequest;val doc=launchDocument;if(id!=null&&doc!=null){retiredLaunches[id]=doc;while(retiredLaunches.size>64)retiredLaunches.remove(retiredLaunches.keys.first())};launchRequest=null;launchDocument=null}
    private fun cleanupRetiredLaunch(event:JSONObject):Boolean {
        val request=event.optional("request_id") ?: return false
        if(retiredLaunches[request]!=event.optString("doc"))return false
        retiredLaunches.remove(request)
        val session=event.optional("session") ?: return true
        if(session==sessionID)return true
        val stop=JSONObject().put("op","stop").put("session",session);val emit=emitForTest
        if(emit!=null)emit(stop) else if(socket?.send((byteArrayOf(3)+stop.toString().toByteArray(Charsets.UTF_8)).toByteString())!=true)message="Cleanup of retired owned debugger session $session was not confirmed. Inspect it before further debug work; no cleanup command was retried."
        return true
    }
    private fun fail(detail: String) { restartSession=null;retainedProgramProfile=null; releaseRecordedContext();sourceTestDeadline?.cancel();sourceTestDeadline=null;val pending=sourceTestLaunch;sourceTestLaunch=null;pending?.rejected?.invoke(detail);sessionID?.let{sourceTestOutcome?.invoke(it,"failed",null)};sourceTestOutcome=null;sourceLineage.clear();movement=null;retireLaunch();retireThreads(true);breakpointModel.retireSession();runSourceHashes=emptyMap();status = "failed"; message = detail; sessionID = null; pausedLine = null; variables = emptyList(); frames = emptyList(); values = emptyMap() }
    fun close() { restartSession=null;retainedProgramProfile=null;preparingRun=false;launchAnchor=null;terminalOutputJob?.cancel();terminalOutputJob=null;commandProfileRevision=null;releaseRecordedContext();recordedLaunch=null;attaching=false;attachReading=null;sourceTestDeadline?.cancel();sourceTestDeadline=null;sourceTestLaunch?.rejected?.invoke("Test Debug preparation closed. No replacement was requested.");sourceTestLaunch=null;sessionID?.let{sourceTestOutcome?.invoke(it,"closed",null)};sourceTestOutcome=null;sourceLineage.clear();catalogNotices=emptyList();movement=null;launchTicket++;retireLaunch();retireThreads(true);breakpointModel.retireSession();runSourceHashes=emptyMap();stopPending = false; epoch = UUID.randomUUID(); socket?.cancel(); socket = null; sessionID = null; status = "idle"; pausedLine = null; frames = emptyList(); variables = emptyList(); values = emptyMap(); profiles = emptyList() }
    fun receive(event: JSONObject) {
        val kind = event.optString("event")
        if(kind=="test_preparing"){
            val request=launchRequest ?: return
            val test=sourceTestLaunch ?: return
            val wait=debugInteger(event.opt("wait_ms")) ?: return
            if(sourceTestPreparing||status !in listOf("starting","stopping")||
               !test.current()||event.optional("request_id")!=request||event.optional("doc")!=launchDocument||
               event.has("session")||wait !in 30_001L..180_000L||
               !test.plan.admits(event.optJSONObject("source_test"),test.facts))return
            waitForSourceTest(request,wait+5_000,preparing=true)
            if(status=="starting")message="Preparing the saved test. Waiting for the debugger session…"
            return
        }
        if(kind=="started"){
            val request=event.optional("request_id");val doc=event.optString("doc")
            if(request!=launchRequest||doc!=launchDocument){
                cleanupRetiredLaunch(event)
                return
            }
            if(request==null||status !in listOf("starting","stopping"))return
        }else if(kind=="build"||(kind=="failed"&&event.isNull("session"))){
            if(event.optional("request_id")==null||event.optional("request_id")!=launchRequest||event.optString("doc")!=launchDocument)return
            if(kind=="build"&&!active||kind=="failed"&&status !in listOf("starting","stopping"))return
        } else if (event.optional("session") == null || event.optional("session") != sessionID) return
        if (restartSession != null && kind !in listOf("ended", "finished", "failed")) return
        when (kind) {
            "started" -> {
                val test=sourceTestLaunch
                if(test!=null&&(!test.current()||!test.plan.admits(event.optJSONObject("source_test"),test.facts))){fail("Test Debug receipt or source context changed. The owned session was not adopted.");cleanupRetiredLaunch(event);return}
                if (recordedLaunch?.current?.invoke() == false) {
                    fail("The recorded message changed during Debug preparation. The owned session was not adopted.")
                    cleanupRetiredLaunch(event)
                    return
                }
                if((!attaching&&event.optString("source_hash")!=launchHash)||(attaching&&!event.isNull("source_hash")&&event.optString("source_hash")!=launchHash)){fail("Debugger source receipt does not match this launch. Its owned session was not adopted; review source and launch again.");cleanupRetiredLaunch(event);return}
                releaseRecordedContext()
                pauseRequest = null
                supportsPause = event.opt("can_pause") == true
                resetSessionControls()
                functionBreakpoints = nativeFunctionBreakpoints(event.optJSONArray("function_breakpoints")).orEmpty()
                supportsBreakpointMute = !attaching && event.opt("can_mute_breakpoints") == true
                retireThreads(true);message=""; sessionID = event.getString("session");capabilities = event.optJSONObject("capabilities") ?: JSONObject();status = "running"
                exceptionSelection = decodeExceptionSelection(event, "exception_filters", "exception_filter_options")
                runSourceHashes=launchSourceBindings.values.associate{it.first.path to it.second};sourceSnapshots=launchSourceBindings.values.associate{it.first.path to it.first.text};breakpointModel.adoptStart(launchRequest!!,sessionID!!);bind(event,owner)
                if(test!=null){sourceTestDeadline?.cancel();sourceTestDeadline=null;sourceTestPreparing=false;sourceTestLaunch=null;sourceTestOutcome=test.outcome;test.admitted(sessionID!!)}
                terminalID = event.optional("terminal_id")?.takeIf { it.matches(Regex("term-[0-9a-f]{32}")) }
                if (!stopPending) terminalID?.let { onTerminal?.invoke(it, launchBuffer) }
                if(stopPending){stopPending=false;stop()}
            }
            "stopped" -> {
                if(status=="stopping")return
                val stop=debugStop(event.opt("stop"));val thread=debugInteger(event.opt("thread"));val previous=stoppedGeneration
                if(previous!=null&&(stop==null||java.math.BigInteger(stop)<java.math.BigInteger(previous)||(stop==previous&&status!="paused")))return
                pauseRequest = null
                retireExpressionSuggestions()
                retireDisassembly()
                retireSmartStep()
                retireExceptionRead()
                retireVariableEdit()
                exceptionStop = event.opt("exception_stop") == true
                val previousAdapterSource=adapterSourceBinding()
                val changed=stop!=previous||thread!=stoppedThread
                val selectedReply=stop!=null&&thread!=null&&selectingThread==thread&&threadRequest!=null&&threadBusy
                if(changed){message="";threadReading=null;values=emptyMap();pendingValues.clear();frameRequest=null;if(!selectedReply){threadRequest=null;selectingThread=null;threadBusy=false}}
                stoppedGeneration=stop;stoppedThread=thread
                if(movement?.let{stop!=it.stop}==true)movement=null
                val stackError=event.optional("stack_error");val variablesError=event.optional("variables_error")
                if(stackError!=null){values=emptyMap();pendingValues.clear();frameRequest=null}
                frameNotice=listOfNotNull(stackError?.let{"Stack unavailable: $it"},variablesError?.let{"Frame locals unavailable: $it"}).joinToString("\n")
                status = "paused";if(stackError==null)frames = event.optJSONArray("frames")?.objects().orEmpty();framesCurrent=stackError==null&&stop!=null&&thread!=null
                variables = if(stackError==null&&variablesError==null)event.optJSONArray("variables")?.objects().orEmpty() else emptyList();topVariables = variables
                pausedLine = if (event.isNull("line")) null else event.getInt("line"); selectedFrame = if (!changed&&frames.any{debugInteger(it.opt("id"))==selectedFrame})selectedFrame else if (!event.isNull("selected_frame")) event.getLong("selected_frame") else frames.firstOrNull()?.let{debugInteger(it.opt("id"))}
                if(!framesCurrent)selectedFrame=null
                variables=if(selectedFrame==frames.firstOrNull()?.let{debugInteger(it.opt("id"))})topVariables else emptyList()
                syncVariableTree()
                if(previousAdapterSource!=adapterSourceBinding())adapterSources.retire()
                val top = frames.firstOrNull().takeIf{framesCurrent}; val path = top?.optional("source"); val line = top?.let { if (it.isNull("source_line")) null else it.getInt("source_line") }
                if(top?.let{(it.opt("source_reference") as? Number)?.toDouble()?.let{reference->reference>0}==true}!=true){
                 if (path != null && line != null && !path.startsWith('/') && ':' !in path) onLocation?.invoke(path, line)
                 else if(framesCurrent)pausedLine?.let { onLocation?.invoke(owner, it) }
                }
                watches.forEach { evaluate(it, true) }
                if(stop==null||thread==null)threadNotice="Thread inspection requires a current engine pause observation. Reconnect with the updated engine; the paused stack remains readable."
                else if(!selectedReply&&changed)readThreads()
            }
            "threads" -> {
                if(status!="paused"||event.optional("request_id")!=threadRequest||threadRequest==null)return
                try{threadReading=nativeThreadReading(event,sessionID!!,stoppedGeneration ?: return,stoppedThread ?: return,threadRequest!!);threadNotice="${threadReading!!.threads.size} reported threads for this pause."}
                catch(error:IllegalArgumentException){threadNotice=error.message.orEmpty()}
                threadRequest=null;selectingThread=null;threadBusy=false
            }
            "variable_set" -> {
                val edit = variableEdit ?: return
                if (event.optional("request_id") != edit.request || !edit.scope.matches(event) ||
                    event.optJSONObject("variable")?.opt("name") != edit.name) return
                retireVariableEdit()
            }
            "expression_completions" -> receiveExpressionSuggestions(event)
            "disassembly" -> {
                val request = disassemblyRequest ?: return
                if (event.optional("request_id") != request.id || request.scope != variableScope() ||
                    !request.scope.matches(event)) return
                disassemblyRequest = null
                val rows = runCatching {
                    val payload = event.getJSONArray("instructions")
                    require(payload.length() <= 48)
                    (0 until payload.length()).map { index ->
                        val row = payload.getJSONObject(index)
                        val address = row.get("address") as String
                        val instruction = row.get("instruction") as String
                        val details = listOf("bytes", "symbol").mapNotNull { key ->
                            if (row.isNull(key)) null else row.get(key) as String
                        }
                        (listOf(address) + details + instruction).joinToString("  ")
                    }
                }.getOrNull()
                disassembly = rows
                disassemblyNotice = if (rows == null) "The adapter returned invalid instructions." else ""
            }
            "exception_info" -> {
                val request = exceptionRequest ?: return
                if (!canReadException || event.optional("request_id") != request ||
                    debugStop(event.opt("stop")) != stoppedGeneration ||
                    debugInteger(event.opt("thread")) != stoppedThread) return
                retireExceptionRead()
                val details = event.optJSONObject("details")
                val id = details?.opt("id") as? String
                val mode = details?.opt("break_mode") as? String
                if (details == null || id.isNullOrBlank() || mode.isNullOrBlank()) {
                    exceptionNotice = "The adapter returned invalid exception details."
                    return
                }
                exceptionDetails = ExceptionDetails(
                    (details.opt("type_name") as? String) ?: id,
                    (details.opt("message") as? String) ?: (details.opt("description") as? String),
                    mode, details.opt("stack_trace") as? String
                )
            }
            "step_targets" -> {
                val pending = smartStepRequest ?: return
                if (!smartStepPending || !canSmartStep || event.optional("request_id") != pending ||
                    debugStop(event.opt("stop")) != stoppedGeneration || debugInteger(event.opt("thread")) != stoppedThread ||
                    debugInteger(event.opt("frame")) != selectedFrame) return
                val rows = event.optJSONArray("targets")
                val targets = rows?.takeIf { it.length() <= 256 }?.let { array ->
                    (0 until array.length()).mapNotNull(array::optJSONObject)
                }?.mapNotNull { row ->
                    val id = debugInteger(row.opt("id"))
                    val label = (row.opt("label") as? String)?.takeIf { it.isNotBlank() }
                    if (id == null || label == null) null else SmartStepTarget(id, label)
                }
                if (targets == null || targets.size != rows?.length() || targets.map { it.id }.toSet().size != targets.size) {
                    retireSmartStep()
                    message = "The adapter returned invalid Smart Step Into targets."
                    return
                }
                smartStepTargets = targets
                smartStepPending = false
            }
            "frame_variables" -> {
                val request=frameRequest ?: return
                if(status!="paused"||!framesCurrent||event.optional("request_id")!=request||debugStop(event.opt("stop"))!=stoppedGeneration||debugInteger(event.opt("thread"))!=stoppedThread||debugInteger(event.opt("frame"))!=selectedFrame)return
                try{val rows=event.optJSONArray("variables");require(rows!=null&&rows.length()<=4096){"Frame locals exceed the supported reading. Choose another frame or evaluate a named value."};val next=(0 until rows!!.length()).map{rows.optJSONObject(it) ?: error("Malformed frame locals. Read this frame again.")};variables=next;syncVariableTree();frameNotice="${next.size} reported locals for this frame."}
                catch(error:Exception){frameNotice=error.message.orEmpty()};frameRequest=null
            }
            "adapter_source" -> scope.launch{adapterSources.receive(event){adapterSourceBinding().takeIf{capabilities.opt("source_content")==true}}}
            "children" -> variableTree.admit(event)
            "breakpoints" -> bind(event,owner)
            "source_breakpoints" -> event.optional("source")?.let{SemanticLocation(it,0,0).path}?.let{bind(event,it)}
            "value" -> if (status == "paused") {
                val expression=event.optString("expression")
                if(pendingValues[expression]==null||debugStop(event.opt("stop"))!=stoppedGeneration||debugInteger(event.opt("thread"))!=stoppedThread||debugInteger(event.opt("frame"))!=selectedFrame||event.optional("request_id")!=pendingValues[expression])return
                pendingValues.remove(expression);values = values + (expression to event.getString("value"));variableTree.replace(variableScope(),"eval:$expression",listOf(JSONObject().put("name",expression).put("value",event.getString("value")).put("variables_reference",event.opt("reference"))))
            }
            "exception_breakpoints" -> {
                val request = exceptionFilterRequest ?: return
                if (event.optional("request_id") != request.first) return
                exceptionFilterRequest = null
                if (decodeExceptionSelection(event, "filters", "options") == request.second) {
                    exceptionSelection = request.second
                } else exceptionFilterNotice = "The debugger did not confirm the exception filters."
            }
            "modules" -> {
                if (modulesRequest == null || event.optional("request_id") != modulesRequest) return
                modulesRequest = null
                val reading = runCatching { NativeModuleInventory.decode(event.getJSONObject("inventory")) }.getOrNull()
                if (reading != null) moduleInventory = reading
                modulesNotice = if (reading == null) "The debugger returned an invalid module inventory." else ""
            }
            "function_breakpoints" -> {
                val held = functionBreakpointRequest ?: return
                if (event.optional("request_id") != held.first) return
                functionBreakpointRequest = null
                functionBreakpointsPending = false
                if (nativeFunctionBreakpoints(event.optJSONArray("names")) != held.second) {
                    message = "The debugger did not confirm the requested function breakpoints."
                    return
                }
                functionBreakpoints = held.second
            }
            "breakpoints_muted" -> {
                val request = muteRequest ?: return
                if (event.optional("request_id") != request) return
                val muted = event.opt("muted") as? Boolean ?: return
                muteRequest = null
                breakpointsMuted = muted
            }
            "finished", "ended" -> {
                val restart = retainedProgramProfile?.takeIf { restartSession != null && restartSession == sessionID }
                val functions = functionBreakpoints
                val filters = exceptionSelection?.takeIf { (capabilities.optJSONArray("exception_filters")?.length() ?: 0) > 0 }
                restartSession = null
                pauseRequest = null; supportsPause = false; resetSessionControls()
                sessionID?.let { sourceTestOutcome?.invoke(it, kind, if (event.isNull("exit_code")) null else event.optInt("exit_code")) }
                sourceTestOutcome = null; movement = null; retireThreads(true)
                status = "finished"; sessionID = null; pausedLine = null
                frames = emptyList(); variables = emptyList(); values = emptyMap()
                if (restart != null) {
                    retireLaunch()
                    val connection = UUID.randomUUID()
                    val ticket = launchTicket
                    epoch = connection
                    socket?.cancel()
                    socket = null
                    scope.launch {
                        if (epoch == connection && launchTicket == ticket && retainedProgramProfile === restart) launch(restart, null, restarting = true, functions = functions, exceptionFilters = filters)
                    }
                }
            }
            "failed" -> {
                if (event.optString("about") == "complete_expression") {
                    val request = expressionSuggestionRequest
                    if (request != null && request.scope == variableScope() && event.optional("request_id") == request.id) {
                        expressionSuggestionRequest = null
                        expressionSuggestionsNotice = event.optString("message", "Could not read expression suggestions.")
                    }
                    return
                }
                if (event.optString("about") == "disassemble") {
                    val request = disassemblyRequest
                    if (request != null && event.optional("request_id") == request.id &&
                        request.scope == variableScope()) {
                        disassemblyRequest = null
                        disassemblyNotice = event.optString("message", "Could not read disassembly.")
                    }
                    return
                }
                if (event.optString("about") == "exception_breakpoints") {
                    val request = exceptionFilterRequest
                    if (request != null && event.optional("request_id") == request.first) {
                        exceptionFilterRequest = null
                        exceptionFilterNotice = event.optString("message", "Could not change exception filters.")
                    }
                    return
                }
                if (event.optString("about") == "modules") {
                    if (modulesRequest != null && event.optional("request_id") == modulesRequest) {
                        modulesRequest = null
                        modulesNotice = event.optString("message", "Could not read loaded modules.")
                    }
                    return
                }
                if (event.optString("about") == "function_breakpoints") {
                    val held = functionBreakpointRequest
                    if (held != null && event.optional("request_id") == held.first) {
                        functionBreakpointRequest = null
                        functionBreakpointsPending = false
                        message = event.optString("message")
                    }
                    return
                }
                if (event.optString("about") == "mute_breakpoints") {
                    if (muteRequest != null && event.optional("request_id") == muteRequest) {
                        muteRequest = null
                        message = event.optString("message", "The debugger could not change breakpoint mute.")
                    }
                    return
                }
                if (event.optString("about") == "pause") {
                    if (pauseRequest != null && event.optional("request_id") == pauseRequest) {
                        pauseRequest = null
                        message = event.optString("message", "The adapter refused Pause.")
                    }
                    return
                }
                if (event.optString("about") in listOf("set_variable", "set_expression")) {
                    val edit = variableEdit
                    if (edit != null && event.optional("request_id") == edit.request) {
                        retireVariableEdit()
                        message = event.optString("message")
                    }
                    return
                }
                if (event.optString("about") == "exception_info") {
                    if (exceptionRequest != null && event.optional("request_id") == exceptionRequest) {
                        retireExceptionRead()
                        exceptionNotice = event.optString("message")
                    }
                    return
                }
                if (event.optString("about") == "smart_step" && smartStepRequest != null &&
                    event.optional("request_id") == smartStepRequest) {
                    retireSmartStep()
                    message = event.optString("message")
                    return
                }
                val request=event.optional("request_id");if(request!=null&&adapterSources.refuse(request,event.optString("message")))return;if(request!=null&&sessionID?.let{breakpointModel.refuse(it,request,event.optString("message"))}==true){message="Breakpoint update refused: "+event.optString("message")+" Review the current source before applying again.";return};if(request!=null&&variableTree.refuse(request,event.optString("message")+" Expand again explicitly; the paused stack is retained."))return;val expression=pendingValues.entries.firstOrNull{it.value==request}?.key
                movement?.takeIf{request==it.request}?.let{old->if(event.optBoolean("scope_retired")){movement=null;retireThreads(true);status="running";variables=emptyList();values=emptyMap();message=event.optString("message")+" Movement resumed execution, but a new pause is not confirmed. Historical frames are readable; positions and evaluation are unavailable. Stop remains available.";return};movement=null;status="paused";stoppedGeneration=old.stop;stoppedThread=old.thread;selectedFrame=old.frame;framesCurrent=old.current;variables=old.variables;threadReading=old.reading;syncVariableTree();message=event.optString("message")+" The move was refused; the prior reported pause is retained. Inspect it before another move.";return}
                if(request!=null&&request!=threadRequest&&request!=frameRequest&&request!=launchRequest&&expression==null)return
                if(request!=null&&request==threadRequest){threadRequest=null;selectingThread=null;threadBusy=false;threadNotice=event.optString("message")+" Read threads again; the paused stack is retained.";return}
                if(request!=null&&request==frameRequest){frameRequest=null;frameNotice=event.optString("message")+" Read locals again or choose another current frame/thread; the paused stack is retained.";return}
                expression?.let{pendingValues.remove(it);message=event.optString("message")+" Choose another current frame/thread or evaluate at a later pause.";return}
                offer = event.optJSONObject("offer_install"); if (sessionID == null) fail(event.optString("message", "Debug launch failed. Check adapter installation and try again.")) else message = event.optString("message") + " Review the paused state before trying again."
            }
            "build" -> message = event.optJSONArray("events")?.objects()?.joinToString("") { it.optString("data") }.orEmpty()
        }
    }
    private fun bind(event:JSONObject,path:String){
        if(attaching)return
        val identity=breakpointPaths[path] ?: return;val source=currentBreakpointSource(identity) ?: return
        val session=sessionID ?: return;val request=event.optional("request_id") ?: return;val hash=event.optional("source_hash") ?: return
        if(runSourceHashes[path]!=hash)return
        breakpointModel.admit(source,event,session,request,hash)
    }
    fun toggle(buffer:DocumentBuffer,line:Int,condition:String?=null,hitCondition:String?=null,logMessage:String?=null,enabled:Boolean?=null){
        registerSource(buffer);val source=sourceSnapshot(buffer)
        val intent=try{breakpointModel.toggle(source,line,condition,hitCondition,logMessage,enabled)}catch(error:Exception){message=error.message.orEmpty();return}
        val connection=epoch;val session=sessionID
        scope.launch{
            val hash=kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default){debugHash(source.text)}
            val current=currentBreakpointSource(source.identity) ?: return@launch
            if(epoch!=connection||!breakpointModel.matches(intent,current)||breakpointModel.intents[source.identity]?.revision!=intent.revision)return@launch
            breakpointModel.stamp(source.identity,intent.revision,hash)
            if(session==null||sessionID!=session||!current.saved||runSourceHashes[source.path]!=hash||!sourceMatches(buffer))return@launch
            val id=UUID.randomUUID().toString();val request=breakpointModel.request(current,session,id) ?: return@launch
            send(JSONObject().put("op",if(source.path==owner)"breakpoints" else "source_breakpoints").put("session",session).put("source",debugURI(source.path)).put("source_hash",hash).put("request_id",id).put("breakpoints",JSONArray(breakpointModel.intents.getValue(request.identity).enabledMarks)))
        }
    }
    fun readThreads() {
        if(selectingThread!=null){threadNotice="Wait for the selected thread's paused stack before refreshing threads.";return}
        val session=sessionID;val stop=stoppedGeneration;val thread=stoppedThread
        if(status!="paused"||session==null||stop==null||thread==null){threadNotice="Pause with a current engine observation before reading threads.";return}
        val request=UUID.randomUUID().toString();threadRequest=request;selectingThread=null;threadBusy=true;threadNotice="Reading reported threads…"
        send(JSONObject().put("op","threads").put("session",session).put("request_id",request))
    }
    fun selectThread(reading:NativeThreadReading,thread:Long) {
        if(threadBusy||status!="paused"||threadReading!==reading||reading.session!=sessionID||reading.stop!=stoppedGeneration||reading.selected!=stoppedThread||reading.threads.none{it.id==thread}){threadNotice="Thread selection changed. Read the current thread list and choose again.";return}
        if(thread==reading.selected)return
        retireExpressionSuggestions()
        retireDisassembly()
        retireVariableEdit()
        retireExceptionRead()
        retireSmartStep()
        adapterSources.retire("Thread selection requested; captured adapter source is historical.");variableTree.clear();val request=UUID.randomUUID().toString();threadRequest=request;selectingThread=thread;threadBusy=true;threadNotice="Reading the selected thread's paused stack…"
        send(JSONObject().put("op","select_thread").put("session",reading.session).put("thread",thread).put("stop",java.math.BigInteger(reading.stop)).put("request_id",request))
    }
    data class ExpressionSuggestion(val label: String, val text: String, val start: Int, val length: Int,
                                    val selectionStart: Int, val selectionLength: Int)
    private data class ExpressionSuggestionRequest(val id: String, val scope: NativeDebugScope, val draft: String)
    private var expressionSuggestionRequest by mutableStateOf<ExpressionSuggestionRequest?>(null)
    val expressionSuggestionsPending get() = expressionSuggestionRequest != null
    var expressionSuggestionDraft by mutableStateOf<Pair<String, Int>?>(null); private set
    var expressionSuggestions by mutableStateOf<List<ExpressionSuggestion>?>(null); private set
    var expressionSuggestionsNotice by mutableStateOf(""); private set
    val canSuggestExpressions get() = variableScope() != null

    fun retireExpressionSuggestions() {
        expressionSuggestionRequest = null
        expressionSuggestionDraft = null
        expressionSuggestions = null
        expressionSuggestionsNotice = ""
    }

    fun suggestExpression(draft: String, cursor: Int) {
        val scope = variableScope() ?: return
        if (expressionSuggestionsPending || cursor !in 0..draft.length || draft.toByteArray(Charsets.UTF_8).size > 4096) return
        retireExpressionSuggestions()
        expressionSuggestionDraft = draft to cursor
        if (capabilities.opt("expression_completions") != true) {
            expressionSuggestions = variables.mapNotNull { it.opt("name") as? String }
                .distinct().filter { it.isNotBlank() && it.startsWith(draft) }.take(64)
                .map { ExpressionSuggestion(it, it, 0, draft.length, it.length, 0) }
            return
        }
        val request = UUID.randomUUID().toString()
        expressionSuggestionRequest = ExpressionSuggestionRequest(request, scope, draft)
        send(JSONObject().put("op", "complete_expression").put("session", scope.session)
            .put("stop", java.math.BigInteger(scope.stop)).put("thread", scope.thread).put("frame", scope.frame)
            .put("request_id", request).put("text", draft).put("cursor", cursor))
    }

    private fun receiveExpressionSuggestions(event: JSONObject) {
        val request = expressionSuggestionRequest ?: return
        if (event.optional("request_id") != request.id || request.scope != variableScope() ||
            !request.scope.matches(event)) return
        expressionSuggestionRequest = null
        val rows = event.optJSONArray("items")
        if (rows == null || rows.length() > 64) {
            expressionSuggestionsNotice = "The adapter returned invalid expression suggestions."
            return
        }
        expressionSuggestions = (0 until rows.length()).mapNotNull { index ->
            val row = rows.optJSONObject(index) ?: return@mapNotNull null
            val label = row.opt("label") as? String ?: return@mapNotNull null
            val text = row.opt("text") as? String ?: return@mapNotNull null
            fun offset(key: String, limit: Int) = debugInteger(row.opt(key))?.takeIf { it in 0..limit.toLong() }?.toInt()
            val start = offset("start", request.draft.length) ?: return@mapNotNull null
            val length = offset("length", request.draft.length - start) ?: return@mapNotNull null
            val selectionStart = offset("selection_start", text.length) ?: return@mapNotNull null
            val selectionLength = offset("selection_length", text.length - selectionStart) ?: return@mapNotNull null
            ExpressionSuggestion(label, text, start, length, selectionStart, selectionLength)
        }
    }

    private data class DisassemblyRequest(val id: String, val scope: NativeDebugScope)
    private var disassemblyRequest by mutableStateOf<DisassemblyRequest?>(null)
    val disassemblyPending get() = disassemblyRequest != null
    var disassembly by mutableStateOf<List<String>?>(null); private set
    var disassemblyNotice by mutableStateOf(""); private set
    val canReadDisassembly get() = capabilities.opt("disassemble") == true && variableScope() != null

    private fun retireDisassembly() {
        disassemblyRequest = null
        disassembly = null
        disassemblyNotice = ""
    }

    fun readDisassembly() {
        if (!canReadDisassembly || disassemblyPending) return
        val scope = variableScope() ?: return
        retireDisassembly()
        val request = UUID.randomUUID().toString()
        disassemblyRequest = DisassemblyRequest(request, scope)
        send(JSONObject().put("op", "disassemble").put("session", scope.session)
            .put("stop", java.math.BigInteger(scope.stop)).put("thread", scope.thread)
            .put("frame", scope.frame).put("request_id", request))
    }

    private data class ExceptionSelection(val filters: Set<String>, val conditions: Map<String, String>) {
        fun wireOptions() = JSONArray(conditions.toSortedMap().map { (id, condition) ->
            JSONObject().put("filter_id", id).put("condition", condition)
        })
    }

    private fun decodeExceptionSelection(event: JSONObject, filtersKey: String, optionsKey: String): ExceptionSelection? {
        val rows = event.optJSONArray(filtersKey) ?: return null
        val filters = (0 until rows.length()).map { rows.opt(it) as? String ?: return null }.toSet()
        if (filters.size != rows.length()) return null
        val options = if (event.isNull(optionsKey)) JSONArray() else event.optJSONArray(optionsKey) ?: return null
        val conditions = mutableMapOf<String, String>()
        for (index in 0 until options.length()) {
            val row = options.optJSONObject(index) ?: return null
            val id = row.opt("filter_id") as? String ?: return null
            val condition = row.opt("condition") as? String ?: return null
            if (id in filters || condition.isBlank() || conditions.put(id, condition) != null) return null
        }
        return ExceptionSelection(filters, conditions)
    }

    private var exceptionSelection by mutableStateOf<ExceptionSelection?>(null)
    val activeExceptionFilters get() = exceptionSelection?.filters
    val exceptionConditions get() = exceptionSelection?.conditions.orEmpty()
    val supportsExceptionConditions get() = capabilities.opt("exception_filter_options") == true
    private var exceptionFilterRequest by mutableStateOf<Pair<String, ExceptionSelection>?>(null)
    val exceptionFiltersPending get() = exceptionFilterRequest != null
    var exceptionFilterNotice by mutableStateOf(""); private set
    val exceptionFilterChoices: Map<String, String> get() {
        if (activeExceptionFilters == null || status !in listOf("paused", "running")) return emptyMap()
        val rows = capabilities.optJSONArray("exception_filters") ?: return emptyMap()
        return (0 until rows.length()).mapNotNull { index ->
            val row = rows.optJSONObject(index) ?: return@mapNotNull null
            val id = row.opt("id") as? String ?: return@mapNotNull null
            val label = row.opt("label") as? String ?: return@mapNotNull null
            id to label
        }.toMap()
    }

    fun toggleExceptionFilter(id: String) {
        val active = exceptionSelection ?: return
        if (id !in exceptionFilterChoices || id in active.conditions) return
        val filters = if (id in active.filters) active.filters - id else active.filters + id
        replaceExceptionSelection(active.copy(filters = filters))
    }

    fun setExceptionCondition(id: String, condition: String) {
        val active = exceptionSelection ?: return
        if (!supportsExceptionConditions || exceptionFiltersPending || id !in exceptionFilterChoices) return
        val text = condition.trim()
        if (text.toByteArray(Charsets.UTF_8).size > 4096) {
            exceptionFilterNotice = "Use an exception filter condition up to 4096 bytes."
            return
        }
        val conditions = if (text.isEmpty()) active.conditions - id else active.conditions + (id to text)
        replaceExceptionSelection(ExceptionSelection(if (text.isEmpty()) active.filters else active.filters - id, conditions))
    }

    private fun replaceExceptionSelection(selection: ExceptionSelection) {
        val session = sessionID ?: return
        if (exceptionFiltersPending) return
        val request = UUID.randomUUID().toString()
        exceptionFilterNotice = ""
        exceptionFilterRequest = request to selection
        val wire = JSONObject().put("op", "exception_breakpoints").put("session", session)
            .put("request_id", request).put("filters", JSONArray(selection.filters.sorted()))
        if (selection.conditions.isNotEmpty()) wire.put("options", selection.wireOptions())
        send(wire)
    }

    private var modulesRequest by mutableStateOf<String?>(null)
    val modulesPending get() = modulesRequest != null
    var moduleInventory by mutableStateOf<NativeModuleInventory?>(null); private set
    var modulesNotice by mutableStateOf(""); private set
    val supportsModules get() = sessionID != null && status in listOf("paused", "running") &&
        capabilities.opt("module_inventory") == true

    fun readModules() {
        val session = sessionID ?: return
        if (!supportsModules || modulesPending) return
        val request = UUID.randomUUID().toString()
        modulesRequest = request
        modulesNotice = ""
        send(JSONObject().put("op", "modules").put("session", session).put("request_id", request))
    }

    private var functionBreakpointRequest: Pair<String, List<NativeFunctionBreakpoint>>? = null
    var functionBreakpoints by mutableStateOf<List<NativeFunctionBreakpoint>>(emptyList()); private set
    var functionBreakpointsPending by mutableStateOf(false); private set
    val supportsFunctionBreakpoints get() = sessionID != null && (status == "paused" || status == "running") &&
        capabilities.optBoolean("function_breakpoints")

    fun replaceFunctionBreakpoints(names: List<NativeFunctionBreakpoint>) {
        val session = sessionID ?: return
        if (!supportsFunctionBreakpoints || functionBreakpointsPending) return
        val request = UUID.randomUUID().toString()
        functionBreakpointRequest = request to names.toList()
        functionBreakpointsPending = true
        send(JSONObject().put("op", "function_breakpoints").put("session", session)
            .put("request_id", request).put("names", JSONArray(names.map { it.wire() })))
    }

    private fun resetSessionControls() {
        exceptionSelection = null
        exceptionFilterRequest = null
        exceptionFilterNotice = ""
        modulesRequest = null
        moduleInventory = null
        modulesNotice = ""
        functionBreakpointRequest = null
        functionBreakpoints = emptyList()
        functionBreakpointsPending = false
        supportsBreakpointMute = false
        breakpointsMuted = false
        muteRequest = null
    }

    fun toggleBreakpointMute() {
        if (!canMuteBreakpoints) return
        val session = sessionID ?: return
        val request = UUID.randomUUID().toString()
        muteRequest = request
        send(JSONObject().put("op", "mute_breakpoints").put("session", session)
            .put("request_id", request).put("muted", !breakpointsMuted))
    }

    fun pause() {
        val session = sessionID ?: return
        if (!canPause) return
        val request = UUID.randomUUID().toString()
        pauseRequest = request
        send(JSONObject().put("op", "pause").put("session", session).put("request_id", request))
    }
    fun readExceptionDetails() {
        if (!canReadException || exceptionPending) return
        val session = sessionID ?: return
        val stop = stoppedGeneration ?: return
        val thread = stoppedThread ?: return
        val request = UUID.randomUUID().toString()
        retireExceptionRead()
        exceptionRequest = request
        exceptionPending = true
        send(JSONObject().put("op", "exception_info").put("session", session).put("stop", java.math.BigInteger(stop))
            .put("thread", thread).put("request_id", request))
    }

    fun readSmartStep() {
        if (!canSmartStep) return
        val session = sessionID ?: return
        val stop = stoppedGeneration ?: return
        val thread = stoppedThread ?: return
        val frame = selectedFrame ?: return
        val request = UUID.randomUUID().toString()
        smartStepRequest = request
        smartStepTargets = null
        smartStepPending = true
        send(JSONObject().put("op", "smart_step").put("session", session).put("stop", java.math.BigInteger(stop))
            .put("thread", thread).put("frame", frame).put("request_id", request))
    }

    fun chooseSmartStep(target: SmartStepTarget) {
        val reading = smartStepRequest ?: return
        if (!canSmartStep || smartStepTargets?.any { it === target } != true) return
        dispatchStep("in", JSONObject().put("request_id", reading).put("target", target.id))
    }

    val canRestartFrame get() = capabilities.opt("restart_frame") == true && variableScope() != null

    fun step(how: String) = dispatchStep(how)

    private fun dispatchStep(how: String, selection: JSONObject? = null) {
        val id = sessionID ?: return; if (status != "paused") return
        if (how == "drop_frame" && !canRestartFrame) return
        if(selectingThread!=null){message="Wait for the selected thread's paused stack before stepping, or inspect a reported selection failure.";return}
        val stop=stoppedGeneration;val thread=stoppedThread
        if(stop==null||thread==null){message="A current paused thread observation is required before moving.";return}
        val request=UUID.randomUUID().toString();val frame=selectedFrame.takeIf{framesCurrent};movement=Movement(request,stop,thread,frame,framesCurrent,variables,threadReading)
        retireThreads()
        status = "running"; pausedLine = null; variables = emptyList(); values = emptyMap()
        send(JSONObject().put("op", if (selection == null) "step" else "smart_step")
            .put("session", id).put("stop", java.math.BigInteger(stop)).put("thread", thread).put("request_id", request)
            .apply {
                frame?.let { put("frame", it) }
                if (selection == null) put("how", how) else put("selection", selection)
            })
    }
    fun movementSourceBlock(buffer: DocumentBuffer, jump: Boolean = false): String? {
        if (status != "paused" || selectingThread != null || !framesCurrent ||
            sessionID == null || stoppedGeneration == null || stoppedThread == null) {
            return "Pause the debugger at a current stop."
        }
        if (buffer.file.path != owner || buffer.dirty || buffer.saving ||
            runSourceHashes[owner] == null || !positionSourceMatches(buffer)) {
            return "Choose a line in the saved, captured primary source."
        }
        if (!capabilities.optBoolean(if (jump) "goto_targets" else "run_to")) {
            return if (jump) "This adapter does not support moving the instruction pointer."
                else "This adapter does not support Run to Cursor."
        }
        return null
    }
    fun runToCursor(buffer: DocumentBuffer, force: Boolean = false) {
        val line = languagePosition(buffer.text, buffer.state.selection.end).getInt("line")
        moveTo(buffer, line, force = force)
    }
    fun moveTo(buffer:DocumentBuffer,line:Int,jump:Boolean=false,force:Boolean=false){
        if (force && (jump || !capabilities.optBoolean("force_run_to"))) return
        movementSourceBlock(buffer, jump)?.let { message = it; return }
        if (languageOffset(buffer.text, JSONObject().put("line", line).put("character", 0)) == null) {
            message = "Choose a line in the saved source."
            return
        }
        val session = sessionID ?: return
        val stop = stoppedGeneration ?: return
        val thread = stoppedThread ?: return
        val hash = runSourceHashes[owner] ?: return
        val request=UUID.randomUUID().toString();movement=Movement(request,stop,thread,selectedFrame,framesCurrent,variables,threadReading);retireThreads();status="running";variables=emptyList();values=emptyMap()
        send(JSONObject().put("op",if(jump)"jump" else "run_to").put("session",session).put("stop",java.math.BigInteger(stop)).put("thread",thread).put("request_id",request).put("source_hash",hash).put("line",line).apply { if (force) put("force", true) })
    }
    fun restart() {
        if (!canRestart) return
        restartSession = sessionID
        requestStop()
    }

    fun stop() {
        restartSession = null
        launchTicket++
        requestStop()
    }

    private fun requestStop() {
        pauseRequest = null
        muteRequest = null
        val id = sessionID ?: run { if (status in listOf("starting", "stopping")) { stopPending = true; status = "stopping"; message = "Stopping as soon as the adapter acknowledges launch…" }; return }
        movement=null;retireThreads();status = "stopping"; pausedLine = null; variables = emptyList(); values = emptyMap(); send(JSONObject().put("op", "stop").put("session", id))
    }
    fun evaluate(expression: String, watch: Boolean = false) {
        val id = sessionID ?: return; if (status != "paused" || expression.isBlank()) return
        if(selectingThread!=null){message="Wait for the selected thread's paused stack before evaluating an expression.";return}
        if(stoppedGeneration==null||stoppedThread==null||!framesCurrent||selectedFrame==null){message="A current frame is unavailable. Choose another reported thread or wait for a fresh pause before evaluating.";return}
        if (watch && expression !in watches) watches = watches + expression
        val request=UUID.randomUUID().toString();pendingValues[expression]=request;values=values-expression
        send(JSONObject().put("op", "eval").put("session", id).put("expression", expression).put("request_id",request).put("context", if (watch) "watch" else "repl").apply { selectedFrame?.let { put("frame", it) };stoppedGeneration?.let{put("stop",java.math.BigInteger(it))};stoppedThread?.let{put("thread",it)} })
    }
    fun removeWatch(expression: String) { variableTree.remove("eval:$expression"); watches = watches - expression; values = values - expression;pendingValues.remove(expression) }
    fun select(frame: JSONObject) {
        if(selectingThread!=null){message="Wait for the selected thread's paused stack before choosing a frame.";return}
        if(status!="paused"||!framesCurrent||frames.none{it===frame}){message="Frame observation changed. Select a frame from the current paused stack.";return}
        retireExpressionSuggestions()
        retireDisassembly()
        retireVariableEdit()
        retireSmartStep()
        adapterSources.retire("Frame selection changed; captured adapter source is historical.")
        selectedFrame = debugInteger(frame.opt("id")) ?: return
        variableTree.clear()
        variables = if (selectedFrame == frames.firstOrNull()?.optLong("id")) topVariables else emptyList(); values = emptyMap();pendingValues.clear()
        watches.forEach { evaluate(it, true) }
        readFrameVariables()
        if((frame.opt("source_reference") as? Number)?.toDouble()?.let{it>0}==true)return
        val path = frame.optional("source")
        if (path != null && !path.startsWith('/') && ':' !in path && !frame.isNull("source_line")) onLocation?.invoke(path, frame.getInt("source_line"))
        else if (!frame.isNull("line")) onLocation?.invoke(owner, frame.getInt("line"))
    }
    fun adapterSourceBinding():NativeAdapterSourceBinding? {
        val current=variableScope() ?: return null
        val frame=frames.filter{debugInteger(it.opt("id"))==current.frame}.singleOrNull() ?: return null
        val reference=debugInteger(frame.opt("source_reference"))?.takeIf{it>0} ?: return null
        return NativeAdapterSourceBinding(current,reference)
    }
    fun readAdapterSource(inspection:String){adapterSources.begin(adapterSourceBinding(),capabilities.opt("source_content"),inspection)?.let{send(it)}}
    private fun variableScope():NativeDebugScope? {val session=sessionID ?: return null;val stop=stoppedGeneration ?: return null;val thread=stoppedThread ?: return null;val frame=selectedFrame ?: return null;return if(status=="paused"&&framesCurrent&&selectingThread==null)NativeDebugScope(session,stop,thread,frame) else null}
    private fun syncVariableTree(){variableTree.replace(variableScope(),"locals",variables)}
    fun editVariable(node: NativeVariableNode, inspection: String, value: String) {
        if (!capabilities.optBoolean("set_variable") || variableEditPending || variableScope() != node.scope) return
        val container = variableTree.writable(node, inspection) ?: return
        if (value.toByteArray(Charsets.UTF_8).size > 16_384) {
            message = "Variable edit exceeds 16 KiB."
            return
        }
        sendValueEdit(node.scope, node.name, JSONObject().put("op", "set_variable")
            .put("container", container).put("name", node.name).put("value", value))
    }

    val canSetExpression get() = capabilities.optBoolean("set_expression") && variableScope() != null

    fun setExpression(expression: String, value: String) {
        val scope = variableScope() ?: return
        val target = expression.trim()
        if (!canSetExpression || variableEditPending || target.isEmpty()) return
        if (target.toByteArray(Charsets.UTF_8).size > 4096 || value.toByteArray(Charsets.UTF_8).size > 16_384) {
            message = "Use an expression up to 4 KiB and a value up to 16 KiB."
            return
        }
        sendValueEdit(scope, target, JSONObject().put("op", "set_expression")
            .put("expression", target).put("value", value))
    }

    private fun sendValueEdit(scope: NativeDebugScope, name: String, body: JSONObject) {
        val id = UUID.randomUUID().toString()
        variableEdit = ValueEdit(scope, id, name)
        variableEditPending = true
        send(scope.put(body.put("request_id", id)))
    }

    fun expandVariable(node:NativeVariableNode,inspection:String){
        if(variableScope()!=node.scope){message="Variable scope changed. Read the current frame before expanding.";return}
        val request=variableTree.expand(node,inspection) ?: return
        send(node.scope.put(JSONObject().put("op","children").put("reference",node.reference).put("request_id",request.request)))
    }
    fun readFrameVariables(){
        val session=sessionID;val stop=stoppedGeneration;val thread=stoppedThread;val frame=selectedFrame
        if(status!="paused"||!framesCurrent||selectingThread!=null||session==null||stop==null||thread==null||frame==null){frameNotice="Choose a current paused frame before reading its locals.";return}
        if(!capabilities.optBoolean("frame_locals")){frameNotice="Frame locals are unavailable from this engine. Reconnect with the updated engine; the paused stack remains readable.";return}
        val request=UUID.randomUUID().toString();frameRequest=request;frameNotice="Reading this frame's locals…"
        send(JSONObject().put("op","state").put("session",session).put("frame",frame).put("stop",java.math.BigInteger(stop)).put("thread",thread).put("request_id",request))
    }
    suspend fun install() {
        val offer = offer ?: return; val current = epoch
        try { engine.request("POST", "/api/install", JSONObject().put("kind", offer.getString("kind")).put("language", offer.getString("language")))
            if (epoch == current) { this.offer = null; message = "Debugger installed. Choose Debug again to launch the current saved source." }
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (failure: Exception) { if (epoch == current) message = "${failure.message} Check adapter installation and retry." }
    }
}
</ui:copy>

## Attach the real language channel after readable text

Each buffer owns a channel-2 JSON-RPC session. WebSocket callbacks re-enter the workspace scope, reject old connection epochs, and fail pending requests on teardown. Snapshot observation synchronizes inactive documents too. Semantic colors, diagnostics, hover, signature help, inlay hints and completions have independent source guards; an unsupported request cannot prevent another capability from attaching. Unversioned diagnostics remain non-positional messages. Completion acceptance uses the same guarded undo transaction as search.

Typing must not tear down language features. Keep a display cache per buffer and rebase unchanged UTF-16 prefix/suffix spans before the debounce. Retain a tentative classification for a single-line edit contained inside one token, resizing its range; discard spans crossed by the replacement. Null or failed reads retain the cache; an explicit empty array can clear it after startup retries. Inspection and completion text remain available while refreshing; only exact source/selection matches authorize actions. Inspection replies replace each capability independently; the panel labels cached text as last received information.

Dependency definitions use a second, position-bound read through the same provider. Publish the preview only while the original source revision, cursor and navigation request still match. The preview is temporary display state with no workspace file identity.

## Keep semantic results independent of Compose

The pure query vocabulary and location decoder are constructed in the shared intelligence model included by the frontend reading. This adapter owns connection and buffer snapshots, independently of Compose.

A provider can answer with locations, nested document symbols, flat workspace symbols or call-hierarchy items. Normalize those shapes to named source locations once. Outlines inherit the queried document identity; workspace symbols and calls must carry their own identity. Caller/callee reads prepare provider items before asking for incoming/outgoing calls. Bound ambiguous preparation and nesting, retain explicit limits, and do not infer absent call relationships.

Use the same four source-position queries as the Apple and browser clients. Normalize Location and LocationLink into one location value and deduplicate provider results. URI identities remain displayable even when they cannot safely open an authored workspace file. The coroutine session owns request generations; Compose only renders its result and delegates opening to the workspace.



Rename and formatting first prepare the exact captured source through `hick/captureDocument`. Their custom queries carry its hash and opaque preparation revision, then return the complete action envelope to workspace review. The language adapter does not turn a provider response into edit authority: the review model validates all source proofs. Local monotonic edit identity, source address, selection, provider epoch and writable state remain fixed across both waits, so an edit followed by Undo cannot renew an earlier query. Other read/action queries retain their existing result shapes.

Caret reads use the open buffer subscription and the same mapped UTF-16
positions as explicit language actions. The mounted editor owns the request
lifetime, so editing or changing the active caret retires both the decoration
and its pending reply. A completion result still enters the guarded edit path
before it can change the draft.

Inlay requests synchronize the live draft through the ordinary read path.
Their range and returned labels use the authored buffer's UTF-16 line index.
The receiver checks provider and source identity before returning any marks.
The minimap uses the same admission check for document symbols and keeps
that read separate from commands that explicitly prepare source.
Positioned diagnostics keep their own display state. Reports without source
authority can update the readable messages while the editor retains the
last proven marks for that draft. Draft changes and transport failures
retire their marks.
Symbol documentation reads only the provider's hover response. It can
read a pointer position independently of the caret, while the draft,
selection and provider must still match when the reply arrives.

<ui:copy id="simple-android-language-service">
data class NativeLanguageSpan(val from: Int, val to: Int, val kind: String)
data class NativeOccurrence(val from: Int, val to: Int, val write: Boolean)
internal fun nativeLanguageLineStarts(source: String): List<Int> = buildList {
    add(0)
    source.forEachIndexed { index, char -> if (char == '\n') add(index + 1) }
}

internal fun nativeLanguageLineEnd(source: String, starts: List<Int>, line: Int): Int {
    val end = starts.getOrNull(line + 1)?.minus(1) ?: source.length
    return if (end > starts[line] && source[end - 1] == '\r') end - 1 else end
}

internal fun nativeInlayLabels(reply: Any, source: String, starts: List<Int>, rows: IntRange): Map<Int, String> {
    val hints = reply as? JSONArray ?: return emptyMap()
    val byLine = mutableMapOf<Int, MutableList<Pair<Int, String>>>()
    fun integer(value: Any?): Int? = (value as? Number)?.let { number ->
        number.toInt().takeIf { it >= 0 && it.toDouble() == number.toDouble() }
    }
    for (index in 0 until minOf(hints.length(), 400)) {
        val hint = hints.optJSONObject(index) ?: continue
        val position = hint.optJSONObject("position") ?: continue
        val line = integer(position.opt("line")) ?: continue
        if (line !in rows || line !in starts.indices) continue
        val column = integer(position.opt("character")) ?: continue
        if (column > nativeLanguageLineEnd(source, starts, line) - starts[line]) continue
        val offset = starts[line] + column
        if (offset < source.length && Character.isLowSurrogate(source[offset])) continue
        val label = when (val value = hint.opt("label")) {
            is String -> value
            is JSONArray -> value.objects().mapNotNull { it.opt("value") as? String }.joinToString("")
            else -> continue
        }.take(120)
        if (label.isNotEmpty() && label.none { Character.isISOControl(it) }) {
            byLine.getOrPut(line) { mutableListOf() }.add(column to label)
        }
    }
    return byLine.mapValues { (_, labels) -> labels.sortedBy { it.first }.joinToString("  ") { it.second }.take(240) }
}

internal fun nativeOccurrenceTarget(marks: List<NativeOccurrence>, caret: Int, forward: Boolean): NativeOccurrence? {
    val others = marks.filter { caret !in it.from until it.to }
    return if (forward) others.firstOrNull { it.from > caret } ?: others.firstOrNull()
        else others.lastOrNull { it.from < caret } ?: others.lastOrNull()
}
data class NativeCallHint(val label: String, val active: IntRange?)

private fun nativeCallHint(reply: JSONObject?): NativeCallHint? {
    val signature = reply?.optJSONArray("signatures")?.optJSONObject(reply.optInt("activeSignature", 0)) ?: return null
    val label = signature.optString("label").takeIf { it.isNotEmpty() } ?: return null
    val parameter = signature.optJSONArray("parameters")?.optJSONObject(signature.optInt("activeParameter", reply.optInt("activeParameter", 0)))?.opt("label")
    val range = when (parameter) {
        is String -> {
            val from = label.indexOf(parameter, label.indexOf('(') + 1)
            if (from >= 0) from until from + parameter.length else null
        }
        is JSONArray -> {
            val from = parameter.optInt(0, -1)
            val to = parameter.optInt(1, -1)
            if (from >= 0 && from < to && to <= label.length) from until to else null
        }
        else -> null
    }
    return NativeCallHint(label, range)
}

private fun matchesNativeCompletion(prefix: String, label: String): Boolean {
    var index = 0
    for (character in label.lowercase()) {
        if (index < prefix.length && prefix[index] == character) index++
    }
    return index == prefix.length
}
data class NativeLanguageDiagnostic(val message: String, val from: Int?, val to: Int?, val severity: Int = 1, val location: SemanticLocation? = null)
internal data class NativeDiagnosticMark(val from: Int, val to: Int, val severity: Int)
internal fun nativeCompletionDocumentation(item: JSONObject): String? {
    val raw = item.opt("documentation")
    return (raw as? String ?: (raw as? JSONObject)?.opt("value") as? String)
        ?.takeUnless(String::isBlank)
}

data class NativeLanguageCompletion(val label: String, val detail: String, val edit: NativeSourceEdit, val source: String, val selection: androidx.compose.ui.text.TextRange,val original:JSONObject?=null,val sourceRevision:Long?=null,val group:NativeCompletionGroupCapture?=null) {
    val kind get() = original?.optInt("kind",1) ?: 1
    val kindMark get() = mapOf(2 to "ƒ",3 to "ƒ",4 to "+",5 to "◇",6 to "𝑥",7 to "C",8 to "I",9 to "▦",10 to "▪",13 to "E",14 to "K",15 to "↹",21 to "π")[kind] ?: "·"
    val kindRole get() = when(kind) {
        2,3,4 -> "method"
        5,6,10,21 -> "property"
        7,8,13,22,25 -> "type"
        14 -> "keyword"
        else -> "text"
    }
    val displayLabel get() = "$kindMark $label" + if(kind in 2..4) original?.optJSONObject("labelDetails")?.optString("detail").orEmpty() else ""
    val displayDetail get() = if(kind in 2..4 && !displayLabel.contains("(") && !detail.contains("(")) "$detail · Parameters unavailable" else detail
}
data class NativeCompletionGroupCapture(val ranges:List<NativeSourceEdit>,val revision:Long,val file:FileNode,val epoch:Int,val snippetIntent:Int)

private fun nativeCompletionPrefix(source:String,at:Int):Int {
    var offset=at
    while(offset>0){
        val codePoint=source.codePointBefore(offset)
        if(!Character.isLetterOrDigit(codePoint)&&codePoint!='_'.code)break
        offset-=Character.charCount(codePoint)
    }
    return offset
}

private fun completionOfferIdentity(item:JSONObject):List<Any?> {
    val details=item.optJSONObject("labelDetails")
    fun field(value:Any?)=value.takeUnless { it==JSONObject.NULL }
    return listOf(item.opt("label"),item.opt("kind"),item.opt("detail"),details?.opt("detail"),details?.opt("description"))
        .map(::field)
}

private data class CompletionGroupProof(val token:String,val revision:String)
private fun completionGroupProof(item:JSONObject,hash:String,revision:String?=null):CompletionGroupProof {
    check(item.isNull("command")){"A grouped completion cannot execute a provider command."}
    groupCompletionFormat(item)
    val data=item.optJSONObject("data")
    val proof=data?.optJSONObject("hickory_context")
    val token=data?.opt("hickory_completion") as? String
    val currentRevision=proof?.opt("source_revision") as? String
    check(!token.isNullOrEmpty()&&proof?.opt("source_hash")==hash&&currentRevision!=null&&
        currentRevision.matches(Regex("[a-f0-9]{64}"))&&(revision==null||revision==currentRevision)){
        "Completion proof changed across carets. Request the completions again."
    }
    return CompletionGroupProof(token,currentRevision)
}
fun languageURI(path: String): String = java.net.URI("hick", "", "/" + path.trimStart('/'), null).toASCIIString()
fun languageOffset(source: String, position: JSONObject): Int? {
    val line = position.optInt("line", -1); val column = position.optInt("character", -1)
    val rows = source.split('\n')
    if (line !in rows.indices || column < 0 || column > rows[line].length) return null
    return rows.take(line).sumOf { it.length + 1 } + column
}
fun languagePosition(source: String, offset: Int): JSONObject {
    val prefix = source.take(offset.coerceIn(0, source.length))
    return JSONObject().put("line", prefix.count { it == '\n' }).put("character", prefix.length - prefix.lastIndexOf('\n') - 1)
}
fun nativeMarkupText(value: Any?): String = when (value) {
    is String -> value
    is JSONArray -> (0 until value.length()).map { nativeMarkupText(value.opt(it)) }.filter { it.isNotEmpty() }.joinToString("\n\n")
    is JSONObject -> value.optString("value", value.optString("label", ""))
    else -> ""
}
fun decodeNativeDiagnostics(
    params: JSONObject, source: String, expectedVersion: Int, allowVersion: Boolean = true,
): List<NativeLanguageDiagnostic> {
    val items = (params.optJSONArray("diagnostics") ?: JSONArray()).objects()
    val hasEvidence = items.any { it.optJSONObject("data")?.has("hickory") == true }
    val digest = if (hasEvidence) "sha256:" + java.security.MessageDigest.getInstance("SHA-256").digest(source.toByteArray(Charsets.UTF_8)).joinToString("") { "%02x".format(it) } else ""
    val versionBound = allowVersion && params.opt("version") == expectedVersion
    fun offset(position: JSONObject?): Int? = position?.let {
        runCatching { sourceChangeOffset(source, it) }.getOrNull()?.takeUnless { point ->
            point in 1 until source.length && source[point - 1] == '\r' && source[point] == '\n'
        }
    }
    return items.map { item ->
        val data = item.optJSONObject("data")
        val located = if (data?.has("hickory") == true) data.optJSONObject("hickory")?.optString("source_hash")?.lowercase() == digest else versionBound
        val range = item.optJSONObject("range")
        val from = if (located) offset(range?.optJSONObject("start")) else null
        val to = if (located) offset(range?.optJSONObject("end")) else null
        val position = range?.optJSONObject("start")
        val uri = params.optString("uri")
        val location = if (located && from != null && to != null && from <= to && position != null && uri.isNotEmpty()) SemanticLocation(uri, position.getInt("line"), position.getInt("character")) else null
        NativeLanguageDiagnostic(item.optString("message", "Language diagnostic"), from?.takeIf { to != null && it <= to }, to?.takeIf { from != null && from <= it }, item.optInt("severity", 1), location)
    }
}
// UTF-16 display cache, never an authority for completion edits or navigation.
fun rebaseNativeTokens(tokens: List<NativeLanguageSpan>, old: String, new: String): List<NativeLanguageSpan> {
    var prefix = 0; var suffix = 0
    while (prefix < minOf(old.length, new.length) && old[prefix] == new[prefix]) prefix++
    while (suffix < minOf(old.length, new.length) - prefix && old[old.length - suffix - 1] == new[new.length - suffix - 1]) suffix++
    val end = old.length - suffix; val shift = new.length - old.length
    return tokens.mapNotNull { token ->
        when {
            token.from < 0 || token.to <= token.from || token.to > old.length -> null
            token.to <= prefix -> token
            token.from <= prefix && token.to >= end && token.to - token.from + shift > 0 &&
                !new.substring(prefix, new.length - suffix).contains('\n') -> token.copy(to = token.to + shift)
            token.from >= end -> token.copy(from = token.from + shift, to = token.to + shift)
            else -> null
        }
    }
}
internal fun validateNativeSourcePreparation(raw:JSONObject,source:String,requireParsed:Boolean=false) {
 val processed=raw.opt("processed") as? Boolean;val current=raw.opt("current") as? Boolean;val parsed=raw.opt("parsed") as? Boolean;val modified=raw.opt("source_files_modified") as? Boolean
 val count=(raw.opt("open_files") as? Number)?.toString();val countValid=count!=null&&count.matches(Regex("0|[1-9][0-9]{0,19}"))&&java.math.BigInteger(count)<=java.math.BigInteger("18446744073709551615")
 check(processed==true&&current==true&&parsed!=null&&modified==false&&(!requireParsed||parsed)&&countValid&&raw.opt("source_hash")=="sha256:"+debugHash(source)&&(raw.opt("source_revision") as? String)?.matches(Regex("[a-f0-9]{64}"))==true){"Source preparation is unsupported, superseded or incomplete. Retry language services and prepare again."}
}
data class NativeDependencyReading(val title: String, val lines: List<String>, val definitionLine: Int?)

class NativeLanguage(
    private val engine: Engine,
    private val buffer: DocumentBuffer,
    private val scope: CoroutineScope,
    sharedConnection: NativeLanguageConnection? = null,
    private val ownerCurrent: () -> Boolean = { true },
) {
    private val workspaceConnection = sharedConnection.takeUnless { buffer.isAgentDraft }
    val connection = workspaceConnection ?: NativeLanguageConnection(engine, scope)
    private val ownsConnection = workspaceConnection == null
    private var subscription: UUID? = null
    var symbolQuery by mutableStateOf("")
    var locations by mutableStateOf<List<SemanticLocation>>(emptyList())
    private var dependencyReading by mutableStateOf<NativeDependencyReading?>(null)
    val currentDependencyReading get() = dependencyReading?.takeIf {
        buffer.text == locationSource && buffer.state.selection == locationSelection
    }
    var locationStatus by mutableStateOf("")
    private var locationSymbolQuery: String? = null
    var locationSource by mutableStateOf("")
    var locationSelection by mutableStateOf(androidx.compose.ui.text.TextRange.Zero)
    private var navigation = 0
    private var locationOpening = 0L
    var status by mutableStateOf("Language server connecting…")
    var tokens by mutableStateOf<List<NativeLanguageSpan>>(emptyList())
    var tokenSource by mutableStateOf("")
    var diagnostics by mutableStateOf<List<NativeLanguageDiagnostic>>(emptyList())
    var diagnosticSource by mutableStateOf("")
    private var positionedDiagnostics by mutableStateOf<Pair<String, List<NativeDiagnosticMark>>?>(null)
    internal val diagnosticMarks: List<NativeDiagnosticMark>
        get() = positionedDiagnostics?.takeIf {
            it.first == buffer.text && buffer.file.path == sourcePath && !buffer.resourceDeleted
        }?.second.orEmpty()
    var versionedEmptyDiagnostics by mutableStateOf<String?>(null)
        private set
    var suggestions by mutableStateOf<List<NativeLanguageCompletion>>(emptyList())
    var hover by mutableStateOf("")
    var signature by mutableStateOf("")
    var inlays by mutableStateOf<List<String>>(emptyList())
    var inspectionSource by mutableStateOf("")
    var inspectionSelection by mutableStateOf(androidx.compose.ui.text.TextRange.Zero)
    // The local edit plan retains the editor path. The provider sees the
    // separate, connection-owned address of the unsent message.
    private val sourcePath = buffer.file.path
    private val sourceURI = languageURI(sourcePath)
    private val uri = if (buffer.isAgentDraft) "hick-draft:///${UUID.randomUUID().toString().replace("-", "")}.md" else sourceURI
    private var epoch = 0
    private var inspection = 0
    private var completion = 0
    private var version = 1
    private var sent = ""
    private var legend = emptyList<String>()
    var completionTriggers by mutableStateOf<Set<String>>(emptySet())
        private set
    var caretProviderVersion by mutableIntStateOf(0)
        private set
    internal var supportsInlineHints by mutableStateOf(false)
        private set
    internal var supportsMinimapLandmarks by mutableStateOf(false)
        private set
    private val opened get() = ownerCurrent() && subscription != null && connection.active
    private var diagnosticTicket = 0
    private var refresh: kotlinx.coroutines.Job? = null
    private var watcher: kotlinx.coroutines.Job? = null
    fun start() {
        close();sent=buffer.text;version=1;status="Language server connecting…"
        subscription=connection.attach(uri,sent,version,{receive(it)},{failure ->
            epoch++;inspection++;completion++;navigation++;diagnosticTicket++
            completionTriggers = emptySet()
            supportsInlineHints = false
            supportsMinimapLandmarks = false
            caretProviderVersion++
            positionedDiagnostics = null
            versionedEmptyDiagnostics = null
            status="Language services unavailable: ${failure.message}. Retry language services."
            dependencyReading = null
            if(locations.isNotEmpty()) locationStatus="Provider connection changed. Run the query again."
        })
        changed()
        watcher=scope.launch {androidx.compose.runtime.snapshotFlow {buffer.text}.collect {changed()}}
    }
    fun close() {
        cancelCompletion();completionNotice=""
        dependencyReading = null
        navigation++;locations=emptyList();locationStatus=""
        epoch++;inspection++;completion++;refresh?.cancel();watcher?.cancel()
        completionTriggers = emptySet()
        supportsInlineHints = false
        supportsMinimapLandmarks = false
        caretProviderVersion++
        val token=subscription;subscription=null;if(token!=null) connection.detach(token)
        if(ownsConnection) connection.close()
        tokens=emptyList();diagnostics=emptyList();suggestions=emptyList();hover="";signature="";inlays=emptyList()
        positionedDiagnostics = null
        versionedEmptyDiagnostics = null
    }
    private suspend fun request(method:String,params:JSONObject):Any {
        if (!ownerCurrent()) throw CancellationException()
        val owner = subscription ?: error("Language source is closed. Retry language services.")
        val result = connection.request(method, params, owner)
        if (!ownerCurrent() || subscription != owner) throw CancellationException()
        return result
    }
    private fun doc() = JSONObject().put("uri", uri)
    private fun sync() {
        if (sent == buffer.text) return
        sent = buffer.text; version++
        subscription?.let {connection.change(it,sent,version)}
    }
    private fun receive(message: JSONObject) {
        if (message.optString("method") == "hick/serverCapabilities") {
            val caps = message.optJSONObject("params")?.optJSONObject("capabilities")
            val raw = caps?.optJSONObject("semanticTokensProvider")?.optJSONObject("legend")?.optJSONArray("tokenTypes")
            val triggers = caps?.optJSONObject("completionProvider")?.optJSONArray("triggerCharacters") ?: JSONArray()
            completionTriggers = (0 until triggers.length()).mapNotNull { triggers.opt(it) as? String }.toSet()
            val inlayCapability = caps?.opt("inlayHintProvider")
            supportsInlineHints = inlayCapability == true || inlayCapability is JSONObject
            val outlineCapability = caps?.opt("documentSymbolProvider")
            supportsMinimapLandmarks = outlineCapability == true || outlineCapability is JSONObject
            caretProviderVersion++
            legend = if (raw == null) emptyList() else (0 until raw.length()).map { raw.getString(it) }
            status = "LSP connected"; changed()
        } else if (message.optString("method") == "textDocument/publishDiagnostics") {
            val params = message.optJSONObject("params") ?: return
            val evidence = (params.optJSONArray("diagnostics") ?: JSONArray()).objects().any { it.optJSONObject("data")?.has("hickory") == true }
            if (params.optString("uri") != uri || !evidence && (sent != buffer.text || params.has("version") && params.optInt("version", -1) != version)) return
            val source = buffer.text; val expectedVersion = version; val identity = epoch; val request = ++diagnosticTicket
            val revision = buffer.sourceRevision
            diagnosticSource = ""
            versionedEmptyDiagnostics = null
            val versioned = sent == source && params.opt("version") == expectedVersion
            val versionedEmpty = params.optJSONArray("diagnostics")?.length() == 0 && versioned
            diagnostics = (params.optJSONArray("diagnostics") ?: JSONArray()).objects().map { NativeLanguageDiagnostic(it.optString("message","Language diagnostic"),null,null,it.optInt("severity",1)) }
            scope.launch {
                val decoded = withContext(Dispatchers.Default) { decodeNativeDiagnostics(params, source, expectedVersion, allowVersion = versioned) }
                if (epoch == identity && diagnosticTicket == request && buffer.sourceRevision == revision &&
                    buffer.text == source && (evidence || sent == source)) {
                    diagnostics = decoded
                    diagnosticSource = source
                    if (versionedEmpty) versionedEmptyDiagnostics = source
                    if ((versioned && !evidence) || decoded.any { it.from != null }) {
                        val marks = decoded.asSequence().mapNotNull { diagnostic ->
                            val from = diagnostic.from ?: return@mapNotNull null
                            val to = diagnostic.to ?: return@mapNotNull null
                            if (from < to) NativeDiagnosticMark(from, to, diagnostic.severity) else null
                        }.take(200).sortedByDescending { it.severity }.toList()
                        positionedDiagnostics = if (marks.isEmpty()) null else source to marks
                    }
                }
            }
        }
    }
    fun changed() {
        if (positionedDiagnostics?.first != buffer.text) positionedDiagnostics = null
        refresh?.cancel(); inspection++; completion++; navigation++
        dependencyReading = null
        if (locationStatus == "Searching…") locationStatus = "Source or provider changed. Run the query again."
        tokens = rebaseNativeTokens(tokens, tokenSource, buffer.text); tokenSource = buffer.text
        if (!opened) return
        val current = epoch
        refresh = scope.launch {
            kotlinx.coroutines.delay(300); sync(); val source = buffer.text
            if (inspectionSource.isNotEmpty()) scope.launch { inspect() }
            try {
                for (attempt in 0 until 5) {
                val result = request("textDocument/semanticTokens/full", JSONObject().put("textDocument", doc())) as? JSONObject
                if (epoch != current || buffer.text != source) return@launch
                val data = result?.optJSONArray("data") ?: JSONArray(); var line = 0; var column = 0
                val spans = mutableListOf<NativeLanguageSpan>()
                if (data.length() % 5 == 0) for (index in 0 until data.length() step 5) {
                    val delta = data.optInt(index, -1); val start = data.optInt(index + 1, -1); val length = data.optInt(index + 2, -1); val type = data.optInt(index + 3, -1)
                    if (delta < 0 || start < 0 || delta > source.length || start > source.length) { spans.clear(); break }
                    line += delta; column = if (delta == 0) column + start else start
                    if (length <= 0 || length > source.length || type !in legend.indices) continue
                    val from = languageOffset(source, JSONObject().put("line", line).put("character", column)) ?: continue
                    val to = languageOffset(source, JSONObject().put("line", line).put("character", column + length)) ?: continue
                    spans.add(NativeLanguageSpan(from, to, legend[type]))
                }
                if (spans.isNotEmpty() || (attempt == 4 && result?.optJSONArray("data")?.length() == 0)) {
                    tokens = spans; tokenSource = source
                }
                status = "LSP · ${tokens.size} semantic spans"
                if (spans.isNotEmpty() || attempt == 4) break
                kotlinx.coroutines.delay(700)
                }
            } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
            catch (error: Exception) { if (epoch == current) status = "Language colors unavailable: ${error.message}. Retry language services." }
        }
    }
    private fun currentBackgroundReading(source: String, revision: Long, provider: Int) =
        opened && !buffer.isAgentDraft && !buffer.resourceDeleted && buffer.language === this &&
            buffer.text == source && buffer.sourceRevision == revision &&
            caretProviderVersion == provider && languageURI(buffer.file.path) == sourceURI

    internal suspend fun readMinimapLandmarks(source: String, revision: Long, provider: Int): List<SemanticLocation> {
        fun current() = supportsMinimapLandmarks && currentBackgroundReading(source, revision, provider)
        if (!current()) return emptyList()
        return try {
            sync()
            val result = request("textDocument/documentSymbol", JSONObject().put("textDocument", doc()))
            if (!current()) return emptyList()
            val landmarks = withContext(Dispatchers.Default) {
                val starts = nativeLanguageLineStarts(source)
                val kinds = setOf(2, 3, 4, 5, 6, 9, 10, 11, 12, 23)
                semanticLocations(result, uri).asSequence().filter { symbol ->
                    symbol.uri == uri && !symbol.name.isNullOrEmpty() && symbol.kind in kinds &&
                        symbol.line in starts.indices && symbol.character <=
                        nativeLanguageLineEnd(source, starts, symbol.line) - starts[symbol.line]
                }.take(200).toList()
            }
            if (current()) landmarks else emptyList()
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (_: Exception) { emptyList() }
    }

    internal suspend fun readVisibleInlays(
        source: String, revision: Long, provider: Int, starts: List<Int>, rows: IntRange,
    ): Map<Int, String> {
        fun current() = supportsInlineHints && currentBackgroundReading(source, revision, provider)
        if (rows.isEmpty() || rows.first !in starts.indices || rows.last !in starts.indices || !current()) return emptyMap()
        val lastColumn = nativeLanguageLineEnd(source, starts, rows.last) - starts[rows.last]
        val range = JSONObject().put("start", JSONObject().put("line", rows.first).put("character", 0))
            .put("end", JSONObject().put("line", rows.last).put("character", lastColumn))
        return try {
            sync()
            val result = request("textDocument/inlayHint", JSONObject().put("textDocument", doc()).put("range", range))
            if (current()) nativeInlayLabels(result, source, starts, rows) else emptyMap()
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (_: Exception) { emptyMap() }
    }
    // A read-only background query must not open UI or depend on the caret.
    suspend fun readOutline(source:String):List<SemanticLocation> {
        check(!buffer.isAgentDraft&&languageURI(buffer.file.path)==sourceURI&&buffer.text==source) {"Source changed before analysis. Run again."}
        sync();val current=epoch
        val ack=request("hick/captureDocument",JSONObject().put("textDocument",JSONObject().put("uri",uri).put("languageId","hick").put("version",version).put("text",source))) as? JSONObject ?: error("Source preparation acknowledgment is unavailable.")
        check(epoch==current&&languageURI(buffer.file.path)==sourceURI&&buffer.text==source){"Source or provider changed during preparation. Run again."}
        validateNativeSourcePreparation(ack,source,requireParsed=buffer.file.docID!=null)
        val result=request("textDocument/documentSymbol",JSONObject().put("textDocument",doc()))
        check(epoch==current && languageURI(buffer.file.path)==sourceURI && buffer.text==source) {"Source or provider changed during analysis. Run again."}
        return semanticLocations(result,uri).filter {it.uri==uri}
    }
    suspend fun navigate(query: SemanticQuery) {
        val source = buffer.text; val selection = buffer.state.selection; val current = epoch; val id = ++navigation
        val revision = buffer.sourceRevision
        fun currentReadingRequest() = navigation == id && epoch == current &&
            buffer.sourceRevision == revision && buffer.text == source && buffer.state.selection == selection
        dependencyReading = null
        locationSource = source; locationSelection = selection; locations = emptyList(); locationStatus = "Searching…"
        locationSymbolQuery = if (query == SemanticQuery.Symbols) symbolQuery else null
        try {
            sync()
            var params = JSONObject().put("textDocument", doc()).put("position", languagePosition(source, selection.min))
            if (query == SemanticQuery.References) params.put("context", JSONObject().put("includeDeclaration", true))
            if (query == SemanticQuery.Symbols) params = JSONObject().put("query", locationSymbolQuery)
            if (query == SemanticQuery.Outline) params = JSONObject().put("textDocument", doc())
            var result = request(query.method, params)
            val followup=query.hierarchyFollowup
            if (followup != null) {
                val items = result as? JSONArray ?: JSONArray()
                check(items.length() <= 32) { "Too many call targets. Choose a more specific symbol." }
                val answers = JSONArray()
                for (index in 0 until items.length()) {
                    if (navigation != id || epoch != current || buffer.text != source || buffer.state.selection != selection) {
                        if(navigation==id&&epoch==current)locationStatus="Source or cursor changed. Run the query again."
                        return
                    }
                    answers.put(request(followup, JSONObject().put("item", items.get(index))))
                }
                result = answers
            }
            if (navigation != id || epoch != current || buffer.text != source || buffer.state.selection != selection) {
                if (navigation == id && epoch == current) locationStatus = "Source or cursor changed. Run the query again."
                return
            }
            val targets = semanticLocations(result, if (query == SemanticQuery.Outline) uri else null)
            val target = targets.firstOrNull()?.uri
            if (query == SemanticQuery.Definition && target != null &&
                target.substringBefore(':') !in setOf("file", "hick", "hick-output", "hick-project") && ':' in target &&
                currentReadingRequest()) {
                val reading = try {
                    request("hick/definitionReading", params.put("targetUri", target)) as? JSONObject
                } catch (cancelled: kotlinx.coroutines.CancellationException) {
                    throw cancelled
                } catch (_: Exception) {
                    null
                }
                if (!currentReadingRequest()) {
                    if (navigation == id && epoch == current) locationStatus = "Source or cursor changed. Run the query again."
                    return
                }
                val title = reading?.opt("title") as? String
                val content = reading?.opt("source") as? String
                if (title != null && content != null) {
                    val lines = content.split('\n')
                    val definitionLine = reading?.optJSONObject("range")?.optJSONObject("start")
                        ?.optInt("line", -1)?.takeIf { it in lines.indices }
                    dependencyReading = NativeDependencyReading(title, lines, definitionLine)
                    locations = targets.drop(1)
                    locationStatus = ""
                    return
                }
            }
            locations = targets
            locationStatus = if (locations.isEmpty()) "No results. The provider may still be indexing or may not support this query. Retry or choose another symbol." else "${locations.size} locations" + if (locations.size >= 10000) "; narrow the query for more" else ""
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (failure: Exception) {
            if (navigation == id && epoch == current && buffer.text == source && buffer.state.selection == selection)
                locationStatus = "${query.label} unavailable: ${failure.message}. Retry language services."
        }
    }
    fun open(location: SemanticLocation): Boolean {
        if (buffer.text != locationSource || buffer.state.selection != locationSelection || location !in locations || location.path == null || locationSymbolQuery != null && locationSymbolQuery != symbolQuery) {
            locationStatus = "Location is stale or outside authored workspace files. Run the query again."; return false
        }
        if (location.path == buffer.file.path) {
            val offset = languageOffset(buffer.text, JSONObject().put("line", location.line).put("character", location.character)) ?: return false
            if (!buffer.selectSourceRange(offset, offset, buffer.text)) return false
            val position = languagePosition(locationSource, locationSelection.min)
            buffer.rememberNavigation?.invoke(SemanticLocation(uri, position.getInt("line"), position.getInt("character")), location)
            buffer.focusSource?.invoke()
            locationOpening++
        } else {
            val opening = ++locationOpening
            val query = navigation
            val connection = epoch
            val source = locationSource
            val revision = buffer.sourceRevision
            val selection = locationSelection
            val symbols = locationSymbolQuery
            val file = buffer.file
            buffer.openSemanticLocation?.invoke(location) {
                locationOpening == opening && navigation == query && epoch == connection && buffer.file === file &&
                    buffer.sourceRevision == revision && buffer.text == source && buffer.state.selection == selection &&
                    location in locations && (symbols == null || symbols == symbolQuery)
            }
        }
        return true
    }
    private suspend fun readCaret(method: String, source: String, at: Int): Any? {
        if (!opened || buffer.text != source || buffer.state.selection != androidx.compose.ui.text.TextRange(at)) return null
        val provider = epoch
        sync()
        return try {
            val result = request(method, JSONObject().put("textDocument", doc()).put("position", languagePosition(source, at)))
            if (epoch == provider) result else null
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (_: Exception) { null }
    }

    suspend fun readOccurrences(source: String, at: Int): List<NativeOccurrence> {
        val reply = readCaret("textDocument/documentHighlight", source, at) as? JSONArray ?: return emptyList()
        return reply.objects().take(4000).mapNotNull {
            val range = it.optJSONObject("range") ?: return@mapNotNull null
            val from = languageOffset(source, range.optJSONObject("start") ?: return@mapNotNull null) ?: return@mapNotNull null
            val to = languageOffset(source, range.optJSONObject("end") ?: return@mapNotNull null) ?: return@mapNotNull null
            if (from < to) NativeOccurrence(from, to, it.optInt("kind") == 3) else null
        }.sortedBy { it.from }
    }

    suspend fun readCallHint(source: String, at: Int): NativeCallHint? =
        nativeCallHint(readCaret("textDocument/signatureHelp", source, at) as? JSONObject)

    internal suspend fun readSymbolDocumentation(source: String, at: Int): String? {
        val provider = epoch
        val revision = buffer.sourceRevision
        val selection = buffer.state.selection
        fun current() = opened && buffer.language === this && !buffer.resourceDeleted &&
            epoch == provider && buffer.sourceRevision == revision &&
            buffer.text == source && buffer.state.selection == selection && buffer.state.composition == null
        if (!current() || at !in 0..source.length || source.getOrNull(at)?.isLowSurrogate() == true) return null
        sync()
        return try {
            val params = JSONObject().put("textDocument", doc()).put("position", languagePosition(source, at))
            val reply = request("textDocument/hover", params) as? JSONObject
            if (current()) nativeMarkupText(reply?.opt("contents")).trim().take(6000).takeIf { it.isNotEmpty() }
            else null
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (_: Exception) { null }
    }

    suspend fun inspect() {
        if (!opened) return
        sync(); val source = buffer.text; val selection = buffer.state.selection; val current = epoch; val id = ++inspection
        inspectionSource = source; inspectionSelection = selection
        kotlinx.coroutines.coroutineScope {
            for (method in listOf("textDocument/hover", "textDocument/signatureHelp", "textDocument/inlayHint")) launch {
                val params = JSONObject().put("textDocument", doc()).put("position", languagePosition(source, selection.min))
                if (method == "textDocument/inlayHint") params.put("range", JSONObject().put("start", languagePosition(source, 0)).put("end", languagePosition(source, source.length)))
                val result = try { request(method, params) } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled } catch (_: Exception) { return@launch }
                if (result == JSONObject.NULL || epoch != current || inspection != id || buffer.text != source || buffer.state.selection != selection) return@launch
                when (method) {
                    "textDocument/hover" -> { hover = nativeMarkupText((result as? JSONObject)?.opt("contents")) }
                    "textDocument/signatureHelp" -> { signature = ((result as? JSONObject)?.optJSONArray("signatures") ?: JSONArray()).objects().joinToString("\n") { it.optString("label") } }
                    else -> { inlays = ((result as? JSONArray) ?: JSONArray()).objects().take(200).mapNotNull { hint ->
                        val pos = hint.optJSONObject("position") ?: return@mapNotNull null
                        if (languageOffset(source, pos) == null) return@mapNotNull null
                        val label = hint.opt("label"); val text = if (label is JSONArray) label.objects().joinToString("") { it.optString("value") } else label?.toString().orEmpty()
                        "Line ${pos.optInt("line") + 1}: $text"
                    } }
                }
            }
        }
    }
    val proposalIdentity: Int get() = epoch
    suspend fun propose(kind: String, name: String): Any {
        check(opened && !buffer.isAgentDraft && !buffer.readOnly && !buffer.resourceDeleted && !buffer.saving && languageURI(buffer.file.path)==sourceURI) { "Choose writable source with a connected language provider." }
        sync(); val source = buffer.text; val selection = buffer.state.selection; val identity = epoch;val revision=buffer.sourceRevision;val owner=buffer.file
        fun current()=epoch==identity&&buffer.sourceRevision==revision&&buffer.file===owner&&languageURI(buffer.file.path)==sourceURI&&buffer.text==source&&buffer.state.selection==selection&&!buffer.readOnly&&!buffer.resourceDeleted&&!buffer.saving&&buffer.state.composition==null
        val params = JSONObject().put("textDocument",doc())
        val method = when(kind) {
            "rename" -> { params.put("position",languagePosition(source,selection.min)).put("newName",name); "hick/rename" }
            "references" -> { params.put("position",languagePosition(source,selection.min)).put("context",JSONObject().put("includeDeclaration",true)); "textDocument/references" }
            "format" -> { params.put("options",JSONObject().put("tabSize",4).put("insertSpaces",source.lines().none { it.startsWith("\t") })); "hick/formatting" }
            "fixAll" -> { params.put("range",JSONObject().put("start",languagePosition(source,0)).put("end",languagePosition(source,source.length))).put("context",JSONObject().put("diagnostics",JSONArray()).put("only",JSONArray().put("source.fixAll"))); "textDocument/codeAction" }
            "sourceActions" -> { params.put("range",JSONObject().put("start",languagePosition(source,0)).put("end",languagePosition(source,source.length))).put("context",JSONObject().put("diagnostics",JSONArray()).put("only",JSONArray().put("source"))); "textDocument/codeAction" }
            "organizeImports" -> { params.put("range",JSONObject().put("start",languagePosition(source,0)).put("end",languagePosition(source,source.length))).put("context",JSONObject().put("diagnostics",JSONArray()).put("only",JSONArray().put("source.organizeImports"))); "textDocument/codeAction" }
            else -> { params.put("range",JSONObject().put("start",languagePosition(source,selection.min)).put("end",languagePosition(source,selection.max))).put("context",JSONObject().put("diagnostics",JSONArray())); "textDocument/codeAction" }
        }
        if(kind=="rename"||kind=="format"){
            val ack=request("hick/captureDocument",JSONObject().put("textDocument",JSONObject().put("uri",uri).put("languageId","hick").put("version",version).put("text",source))) as? JSONObject ?: error("Source preparation proof is unavailable. Prepare again.")
            check(current()){"Source, selection or provider changed during preparation. Prepare again."}
            validateNativeSourcePreparation(ack,source,requireParsed=buffer.file.docID!=null)
            params.put("expected",JSONObject().put("source_hash",ack.getString("source_hash")).put("source_revision",ack.getString("source_revision")))
        }
        val result = request(method,params)
        check(current()) { "Source, selection or provider changed. Prepare again." }
        return result
    }
</ui:copy>

## Resolve held provider actions on android

Resolution synchronizes the originating document and retains its exact source, selection and provider identity across the request. Eager legacy edits need no unsupported RPC. The complete resolved value returns to the change model; this language adapter never executes a command or applies source.

<ui:copy id="native-provider-action-resolution-android">
    suspend fun resolveProposal(action:JSONObject):JSONObject {
        val held=action.optJSONObject("data")?.opt("hickory_action") is String
        if(!held&&(!action.isNull("edit")||action.isNull("data")))return action
        check(opened&&!buffer.isAgentDraft&&!buffer.readOnly){"Choose writable source with a connected language provider."}
        sync();val source=buffer.text;val selection=buffer.state.selection;val identity=epoch
        val params=JSONObject(action.toString()).put("textDocument",doc());val result=request("codeAction/resolve",params)
        check(epoch==identity&&buffer.text==source&&buffer.state.selection==selection){"Source, selection or provider changed. Prepare actions again."}
        check(result is JSONObject&&result.opt("title") is String){"Provider did not resolve this action. Prepare actions again."};return result
    }
</ui:copy>

Continue the independent completion service after the action-resolution boundary.

A delayed grouped completion read can arrive after acceptance starts a linked
template. Clear the old suggestions and keep the applied or active template
status. An unsupported ordinary selection count still needs its own message.

<ui:copy id="native-language-after-action-resolution-android">
    private fun completionRanges(source:String):List<NativeSourceEdit> =
        if(buffer.multiSource==source&&buffer.multiRanges.size>1)buffer.multiRanges else emptyList()

    private suspend fun queryCompletionItems(source:String,at:Int,trigger:String?=null):List<JSONObject>? {
        val params = JSONObject().put("textDocument",doc())
            .put("position",languagePosition(source,at))
            .put("transform_program_versions",JSONArray(supportedSnippetTransformPrograms))
        if (trigger != null) params.put("context", JSONObject().put("triggerKind", 2).put("triggerCharacter", trigger))
        val result = request("hick/completion", params)
        if(result==JSONObject.NULL)return null
        val items = result as? JSONArray ?: (result as? JSONObject)?.optJSONArray("items") ?: JSONArray()
        return items.objects()
    }

    suspend fun complete(trigger: String? = null, atCaret: Boolean = false) {
        if (!opened || buffer.readOnly || buffer.saving || buffer.state.composition != null || buffer.snippets.inMarkedInput) return
        sync()
        val source=buffer.text;val selection=buffer.state.selection;val identity=epoch;val revision=buffer.sourceRevision
        val id=++completion;val owner=buffer.file
        val ranges=completionRanges(source)
        val group=ranges.takeIf { it.isNotEmpty() }?.let { NativeCompletionGroupCapture(it,buffer.multiSelectionRevision,owner,identity,buffer.snippets.intent) }
        fun current() = epoch==identity&&completion==id&&buffer.sourceRevision==revision&&buffer.file===owner&&
            !buffer.readOnly&&!buffer.saving&&!buffer.resourceDeleted&&languageURI(buffer.file.path)==sourceURI&&
            buffer.text==source&&buffer.state.selection==selection&&completionRanges(source)==ranges&&
            (group==null||buffer.multiSelectionRevision==group.revision&&buffer.snippets.intent==group.snippetIntent)&&buffer.state.composition==null&&!buffer.snippets.inMarkedInput
        try {
            if (!atCaret) kotlinx.coroutines.delay(120)
            if(!current())return
            if(group!=null&&buffer.snippets.isActive){
                suggestions=emptyList()
                return
            }
            if(group!=null&&ranges.size !in 2..16){
                suggestions=emptyList()
                completionNotice="Choose 2 to 16 ordinary carets for a completion group."
                return
            }
            val at=group?.ranges?.first()?.to ?: selection.min
            val prefix=nativeCompletionPrefix(source,selection.min)
            val typed=if(group!=null&&!selection.collapsed)"" else source.substring(prefix,selection.min).lowercase()
            val items=queryCompletionItems(source,at,trigger) ?: return
            if(!current())return
            val duplicates=if(group!=null)items.groupingBy(::completionOfferIdentity).eachCount() else emptyMap()
            suggestions=items.mapNotNull { item ->
                val label=item.opt("label") as? String ?: return@mapNotNull null
                if(!matchesNativeCompletion(typed, item.opt("filterText") as? String ?: label))return@mapNotNull null
                if(group!=null&&duplicates[completionOfferIdentity(item)]!=1)return@mapNotNull null
                val labels = item.optJSONObject("labelDetails")
                val detail = listOfNotNull(item.opt("detail") as? String, labels?.opt("detail") as? String,
                    labels?.opt("description") as? String).filter { it.isNotBlank() }.joinToString(" · ")
                NativeLanguageCompletion(label,detail,NativeSourceEdit(prefix,selection.max,item.optString("insertText",label)),source,selection,JSONObject(item.toString()),revision,group)
            }.take(100)
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (error: Exception) { if(current())status="Completion unavailable: ${error.message}. Retry language services." }
    }
</ui:copy>

## Accept complete android source proposals

Retain each offered provider item and its source/selection. Resolve before planning, keep a latest acceptance identity and reject changed source, selection, provider, saving or permissions. Dismissal retires pending acceptance. Commit the complete source/import edit and resulting selection through the existing editor batch boundary; no command or save is executed. Source-local legacy suggestions retain their guarded eager path.

Use the same held-item request to read deferred documentation. Check the
selected offer against the live source, provider and suggestion set before
and after the request. The preview reads only documentation from the reply.
Acceptance still resolves its own edit and negotiates any snippet context.

A multi-caret choice captures the logical roster when the popup receives
the primary offer. Resolve the exact matching offer at each peer's head.
Every token must be distinct and bound to the same source hash and
provider revision. Source, caret and composition checks run after every
provider suspension so a changed secondary range cannot enter the draft.

The grouped resolver binds one clock and random snapshot to each captured
selection. Resolve each offer before querying the next caret so large offer
lists cannot retire a token before its first resolve. Assemble the projected
ranges and shared edits from all first replies before reading the clipboard.
Only the corresponding rotated tokens continue that negotiation, and the
retry must preserve its projected edit roles. A lazy provider may disclose
the completion format on its first reply.

<ui:copy id="native-completion-acceptance-android">
    var completionNotice by mutableStateOf("")
    private var acceptingCompletion=0
    private var completionPending=false
    fun cancelCompletion(){acceptingCompletion++;if(completionPending)completionNotice="Completion cancelled.";completionPending=false}
    private suspend fun requestResolvedCompletion(item: JSONObject): JSONObject {
        val result = request("completionItem/resolve", JSONObject(item.toString()).put("textDocument", doc()))
        check(result is JSONObject && result.opt("label") is String) {
            "Provider did not resolve this completion. Request again."
        }
        return result
    }

    internal suspend fun resolveCompletionDocumentation(offer: NativeLanguageCompletion): String? {
        val item = offer.original ?: return null
        if (item.optJSONObject("data")?.opt("hickory_can_resolve") != true) return null
        val owner = buffer.file
        val provider = caretProviderVersion
        val query = completion
        fun current() = opened && buffer.file === owner && caretProviderVersion == provider &&
            completion == query && suggestions.any { it === offer } && canAcceptCompletion(offer)
        if (!current()) return null
        val resolved = try {
            requestResolvedCompletion(item)
        } catch (cancelled: kotlinx.coroutines.CancellationException) {
            throw cancelled
        } catch (_: Exception) {
            return null
        }
        if (!current() || resolved.opt("label") != offer.label) return null
        return nativeCompletionDocumentation(resolved)
    }

    suspend fun resolveCompletion(item:JSONObject):JSONObject {
        if(item.isNull("data"))return item
        check(opened&&!buffer.readOnly&&!buffer.saving&&!buffer.resourceDeleted){"Choose writable source with a connected language provider."}
        sync();val source=buffer.text;val selection=buffer.state.selection;val identity=epoch;val revision=buffer.sourceRevision;val acceptance=acceptingCompletion;val owner=buffer.file
        fun current()=opened&&epoch==identity&&acceptingCompletion==acceptance&&buffer.file===owner&&buffer.sourceRevision==revision&&!buffer.readOnly&&!buffer.saving&&!buffer.resourceDeleted&&languageURI(buffer.file.path)==sourceURI&&buffer.text==source&&buffer.state.selection==selection
        return resolveSnippetCompletion(item,source,selection.min,selection.max,::current,request=::requestResolvedCompletion,clipboard=engine.snippetClipboardReader)
    }
    internal fun canAcceptCompletion(item:NativeLanguageCompletion):Boolean {
        val group=item.group
        if(!ownerCurrent()||buffer.language!==this||buffer.readOnly||buffer.saving||buffer.resourceDeleted||buffer.state.composition!=null||buffer.snippets.inMarkedInput||
            item.sourceRevision?.let{it!=buffer.sourceRevision}==true||buffer.text!=item.source||buffer.state.selection!=item.selection)return false
        val ranges=completionRanges(item.source)
        if(group==null)return ranges.isEmpty()
        val primary=ranges.firstOrNull() ?: return false
        return ranges.size in 2..16&&group.ranges==ranges&&buffer.multiSelectionRevision==group.revision&&
            buffer.file===group.file&&epoch==group.epoch&&buffer.snippets.intent==group.snippetIntent&&!buffer.snippets.isActive&&
            item.selection.min==primary.from&&item.selection.max==primary.to
    }

    private suspend fun resolveCompletionGroup(
        item:NativeLanguageCompletion,original:JSONObject,valid:()->Boolean,
        query:suspend (Int)->List<JSONObject>,resolve:suspend (JSONObject)->JSONObject,
    ):Pair<AndroidCompletionGroup,String> {
        val ranges=checkNotNull(item.group).ranges
        val hash="sha256:"+debugHash(item.source)
        val identity=completionOfferIdentity(original)
        val revision=completionGroupProof(original,hash).revision
        val tokens=mutableSetOf<String>()
        fun requireCurrent(){check(valid()){"Source, carets or provider changed. Request completions again."}}

        val ordinals=ranges.indices.sortedWith(compareBy({ranges[it].from},{ranges[it].to}))
            .withIndex().associate { (ordinal,index)->index to ordinal }
        val snapshot=SnippetVariableSnapshot.capture()
        suspend fun resolveCaret(index:Int,held:JSONObject,token:String,context:SnippetVariableSnapshot):JSONObject {
            requireCurrent()
            val range=ranges[index]
            val params=bindSnippetCompletionItem(held,item.source,range.from,range.to,context,
                SnippetCompletionCaret(ordinals.getValue(index),ranges.size))
            val result=resolve(params)
            requireCurrent()
            val proof=completionGroupProof(result,hash,revision)
            val data=result.getJSONObject("data")
            val demand=data.has("hickory_context_request")
            check(result.opt("label")==item.label&&(if(demand)proof.token!=token else proof.token==token)){
                "The provider returned a different completion. Request the completions again."
            }
            if(demand)check(context.clipboard==null&&groupCompletionFormat(result)==2&&!data.has("hickory_snippet")&&
                validSnippetClipboardRequest(data)&&tokens.add(proof.token)){
                "Unsupported or repeated completion context request. No edits were applied."
            }
            return result
        }
        val staged=ranges.mapIndexed { index,range ->
            requireCurrent()
            check(validSnippetContextSelection(item.source,range.from,range.to)){
                "A completion caret is outside a valid source boundary."
            }
            val matches=if(index==0)listOf(original) else query(range.to).filter{completionOfferIdentity(it)==identity}
            requireCurrent()
            check(matches.size==1){"A caret has no unique matching completion. Choose a different completion."}
            val offer=matches.single()
            val proof=completionGroupProof(offer,hash,revision)
            check(tokens.add(proof.token)){"Each caret requires its own provider completion offer."}
            resolveCaret(index,offer,proof.token,snapshot)
        }
        fun needsClipboard(result:JSONObject)=result.getJSONObject("data").has("hickory_context_request")
        fun capture(index:Int,result:JSONObject):CapturedAndroidCompletion {
            val range=ranges[index]
            return CapturedAndroidCompletion(result,range.from,range.to,
                nativeCompletionPrefix(item.source,range.from).takeIf{range.from==range.to})
        }
        val clipboardCarets=staged.indices.filter {needsClipboard(staged[it])}.toSet()
        val source=SourceSnapshot(item.source,true)
        val preserving=if(clipboardCarets.isEmpty())null else
            preflightCompletionGroup(uri,source,staged.mapIndexed(::capture),clipboardCarets)
        val context=if(preserving!=null){
            requireCurrent()
            snapshot.copy(clipboard=captureSnippetClipboard(engine.snippetClipboardReader)).also{requireCurrent()}
        }else snapshot
        val resolved=staged.mapIndexed { index,held ->
            val result=if(needsClipboard(held))
                resolveCaret(index,held,completionGroupProof(held,hash,revision).token,context) else held
            check(groupCompletionFormat(result)==groupCompletionFormat(held)){
                "The provider changed a completion during context negotiation."
            }
            capture(index,result)
        }
        val notice=resolved.map {snippetContextNotice(it.item)}.filter {it.isNotEmpty()}.distinct().joinToString(" ")
        return planCompletionGroup(sourceURI,source,resolved,preserving) to notice
    }

    suspend fun accept(item:NativeLanguageCompletion,resolution:(suspend (JSONObject)->JSONObject)?=null):Boolean =
        accept(item,resolution,null)

    suspend fun accept(item: NativeLanguageCompletion, insertAtCaret: Boolean, punctuation: String? = null): Boolean =
        accept(item, null, null, insertAtCaret, punctuation)

    internal suspend fun accept(item:NativeLanguageCompletion,resolution:(suspend (JSONObject)->JSONObject)?,
                                query:(suspend (Int)->List<JSONObject>)?,insertAtCaret:Boolean=false,punctuation:String?=null):Boolean {
        if(!canAcceptCompletion(item)){completionNotice="Suggestion is out of date. Request completions again.";return false}
        val original=item.original
        if(original==null){
            if(item.group!=null){completionNotice="Each caret requires a provider completion offer.";return false}
            cancelCompletion()
            val applied=if(buffer.snippets.active!=null)buffer.snippets.applyInput(item.source,item.edit.from,item.edit.to,item.edit.text)
                else buffer.applySourceEdits(listOf(item.edit),item.source)
            completionNotice=if(applied)"Completion selected" else "Editor refused the completion. Finish composition or request again."
            return applied
        }
        val requestID=++acceptingCompletion;val identity=epoch;val revision=buffer.sourceRevision
        val snippetIntent=buffer.snippets.intent;val owner=buffer.file
        fun current()=acceptingCompletion==requestID&&epoch==identity&&buffer.sourceRevision==revision&&buffer.file===owner&&
            languageURI(buffer.file.path)==sourceURI&&buffer.snippets.intent==snippetIntent&&canAcceptCompletion(item)
        completionPending=true;completionNotice="Resolving completion…"
        try {
            if(item.group!=null){
                val (group,contextNotice)=resolveCompletionGroup(item,original,::current,query ?: { queryCompletionItems(item.source,it).orEmpty() },
                    resolution ?: { offer ->
                        val result=request("completionItem/resolve",offer.put("textDocument",doc()))
                        result as? JSONObject ?: error("Provider did not resolve this completion. Request again.")
                    })
                check(current()){"Source, carets or provider changed. Request completions again."}
                check(buffer.snippets.applyCompletionGroup(group,item.source)){
                    "Editor refused the completion group. Finish composition or request again."
                }
                completionNotice=(if(group.plan.patches.isEmpty())"Completion selected" else "Completion applied · draft")+
                    if(contextNotice.isEmpty())"" else " · "+contextNotice
                return true
            }
            val resolved=(resolution ?: {resolveCompletion(it)})(original)
            if(acceptingCompletion!=requestID)return false
            check(current()){"Source, cursor or provider changed. Request completions again."}
            val contextNotice=snippetContextNotice(resolved)
            val initialDraft=planCompletion(sourceURI,resolved,SourceSnapshot(item.source,!buffer.readOnly&&!buffer.saving),item.edit.from,item.edit.to,completionExpansion(resolved),insertAtCaret,punctuation)
            val draft=buffer.snippets.prepareCompletion(initialDraft)
            val edits=draft.plan.patches.firstOrNull()?.edits.orEmpty().map{NativeSourceEdit(it.from,it.to,it.text)}
            val snippetBefore=buffer.snippets.captureBefore(draft.before,buffer.state.selection,true)!!;val snippetRecord=buffer.snippets.recordSerial
            check(buffer.applySourceEdits(edits,draft.before,androidx.compose.ui.text.TextRange(draft.selection.from,draft.selection.to))){"Editor refused the complete completion. Finish composition or request again."}
            buffer.snippets.attachCompletionContext(snippetBefore,draft.continuing ?: beginSnippet(buffer.text,draft.fields),snippetRecord)
            completionNotice=(if(draft.plan.patches.isEmpty())"Completion selected" else "Completion applied · draft")+(if(contextNotice.isEmpty())"" else " · "+contextNotice)
            return true
        }catch(cancelled:kotlinx.coroutines.CancellationException){if(acceptingCompletion==requestID)completionNotice="Completion cancelled.";throw cancelled}
        catch(error:Exception){if(acceptingCompletion==requestID)completionNotice=error.message.orEmpty();return false}
        finally{if(acceptingCompletion==requestID)completionPending=false}
    }
</ui:copy>

Resume the remaining platform services after the completion acceptance boundary.

<ui:copy id="native-completion-acceptance-android-tail">

}
</ui:copy>

## Keep source intentions separate from provider receipts

Edit a line breakpoint’s condition, hit condition or log message independently.
An edit through a relocated marker still addresses the original requested line.
Send the resulting intention through the same saved-source and receipt checks.
Disabled marks stay at the requested source line. Every adapter update sends
and confirms only the enabled marks.

The renderer supplies an immutable source snapshot with its retained editor
identity. A breakpoint intention belongs to that exact text and address; saving
unchanged text can make it publishable, but editing or reusing the address does
not silently rebase its lines. A confirmed receipt additionally names the live
session, request, source hash and intention revision. A held same-line condition
reply cannot bind a later intention. Any correlated setter failure retires all
bound receipts and outstanding binding tickets while preserving intentions,
paused history and a readable failure; a held unrelated status cannot restore
authority afterward. The model performs no provider IO. Catalog input notices are retained separately
from transient launch status, so automatic launch does not erase an unsupported
or unreadable physical-input explanation.

A runtime address is also bound to the exact retained editor identity. Equal
text in a newly created same-spelling occupant cannot acquire that authority.
Resource publication retires positional proof before changing editor addresses;
a guarded receipt may reattach an original identity at its immutable runtime
address with matching saved text. Unknown source proof cannot be learned after
the launch namespace epoch changes. Runtime controls and readable stack history
have a separate lifetime, so a move or deletion does not force a relaunch.

Expandable values carry opaque node identities within a reported pause, thread
and frame. A refresh creates new nodes even if an adapter reuses the numeric
reference. Children require the current inspector lifetime and the latest exact
request; collapsing, closing, moving or selecting another frame retires held
replies. Bounded pages keep recursive readings inside the existing floating
inspector, with explicit pending, empty and failed states.

Keep local breakpoint wishes separate from adapter binding. Explicit placement on edited source archives older wishes instead of forcing their destruction. Hashing may finish in the background, but runtime sends still require the original source identity and saved captured bytes. Complete setter receipts must cover each requested line exactly once; malformed or partial rows retain wishes without granting positional authority.

<ui:copy id="simple-android-debug-model-core">
package com.hickorydocs.simple
import androidx.compose.runtime.*
import org.json.JSONObject
import org.json.JSONArray
import java.util.UUID
internal fun debugInteger(value:Any?):Long?=(value as? Number)?.toString()?.toLongOrNull()?.takeIf{it in Int.MIN_VALUE.toLong()..Int.MAX_VALUE.toLong()}
internal fun debugStop(value:Any?):String? {
 val text=(value as? Number)?.toString() ?: return null
 if(!text.matches(Regex("0|[1-9][0-9]{0,19}")))return null
 return text.takeIf{java.math.BigInteger(it)<=java.math.BigInteger("18446744073709551615")}
}
internal fun debugHash(text:String)=java.security.MessageDigest.getInstance("SHA-256").digest(text.toByteArray(Charsets.UTF_8)).joinToString(""){"%02x".format(it)}
internal fun nativeCatalogNotices(catalog:JSONObject):List<String> {
 if(!catalog.has("notices")||catalog.isNull("notices"))return emptyList()
 val rows=catalog.optJSONArray("notices") ?: return listOf("Launch input notices could not be read. Inspect the current launch catalog before relying on complete input coverage.")
 return (0 until minOf(rows.length(),64)).map{(rows.opt(it) as? String)?.take(4096) ?: "An unreadable launch input notice was reported."} + if(rows.length()>64)listOf("More launch input notices are available from the workspace server.") else emptyList()
}
data class NativeDebugScope(val session:String,val stop:String,val thread:Long,val frame:Long){
 fun matches(event:JSONObject)=event.optString("session")==session&&debugStop(event.opt("stop"))==stop&&debugInteger(event.opt("thread"))==thread&&debugInteger(event.opt("frame"))==frame
 fun put(body:JSONObject):JSONObject=body.put("session",session).put("stop",java.math.BigInteger(stop)).put("thread",thread).put("frame",frame)
}
data class NativeSourceSnapshot(val identity:String,val path:String,val text:String,val saved:Boolean,val writable:Boolean)
data class NativeBreakpointIntent(val source:NativeSourceSnapshot,val revision:Long,val marks:List<JSONObject>,val hash:String?=null) {
    val enabledMarks get() = marks.filter { it.opt("enabled") != false }
}
data class NativeBreakpointRequest(val identity:String,val path:String,val text:String,val revision:Long,val hash:String,val session:String,val request:String)
data class NativeBreakpointReceipt(val request:NativeBreakpointRequest,val marks:List<JSONObject>)
data class NativeBreakpointReading(val identity:String,val path:String,val revision:Long,val hash:String?,val marks:List<JSONObject>,val historical:Boolean)
data class NativeBreakpointReadingLine(val identity:String,val path:String,val revision:Long,val hash:String?,val historical:Boolean,val line:Int,val condition:String?,val hitCondition:String?,val logMessage:String?)
data class NativeBreakpointReadingPage(val total:Int,val page:Int,val rows:List<NativeBreakpointReadingLine>)

class NativeBreakpointModel {
 var refusals by mutableStateOf<Map<String,String>>(emptyMap());private set
 var intents by mutableStateOf<Map<String,NativeBreakpointIntent>>(emptyMap());private set
 var receipts by mutableStateOf<Map<String,NativeBreakpointReceipt>>(emptyMap());private set
 private val pending=mutableMapOf<String,NativeBreakpointRequest>();private var revision=0L
 private var history by mutableStateOf<List<NativeBreakpointReading>>(emptyList())
 private fun archive(intent:NativeBreakpointIntent){if(intent.marks.isNotEmpty())history=(history+NativeBreakpointReading(intent.source.identity,intent.source.path,intent.revision,intent.hash,intent.marks.map{JSONObject(it.toString())},true)).takeLast(32)}
 fun readings(source:NativeSourceSnapshot):List<NativeBreakpointReading> {
  val archived=history.filter{it.identity==source.identity||it.path==source.path}
  val current=intents.values.filter{it.source.identity==source.identity||it.source.path==source.path}.map{NativeBreakpointReading(it.source.identity,it.source.path,it.revision,it.hash,it.marks,!matches(it,source))}
  return (archived+current).map{it.copy(marks=it.marks.map{mark->JSONObject(mark.toString())})}
 }

 fun readingPage(source:NativeSourceSnapshot,requested:Int):NativeBreakpointReadingPage {
  val groups=history.filter{it.identity==source.identity||it.path==source.path}+intents.values.filter{it.source.identity==source.identity||it.source.path==source.path}.map{NativeBreakpointReading(it.source.identity,it.source.path,it.revision,it.hash,it.marks,!matches(it,source))}
  val total=groups.sumOf{it.marks.size};val page=requested.coerceIn(0,maxOf(0,(total-1)/64));var offset=0;val rows=mutableListOf<NativeBreakpointReadingLine>()
  for(group in groups){val first=maxOf(0,page*64-offset);val last=minOf(group.marks.size,(page+1)*64-offset);for(index in first until last){val mark=group.marks[index];rows.add(NativeBreakpointReadingLine(group.identity,group.path,group.revision,group.hash,group.historical,mark.optInt("line"),mark.opt("condition") as? String,mark.opt("hit_condition") as? String,mark.opt("log_message") as? String))};offset+=group.marks.size;if(offset>=(page+1)*64)break};return NativeBreakpointReadingPage(total,page,rows)
 }
 fun matches(intent:NativeBreakpointIntent,source:NativeSourceSnapshot)=intent.source.identity==source.identity&&intent.source.path==source.path&&intent.source.text==source.text&&source.writable
 fun toggle(source:NativeSourceSnapshot,line:Int,condition:String?=null,hitCondition:String?=null,logMessage:String?=null,enabled:Boolean?=null):NativeBreakpointIntent {
  require(source.writable&&line>=0&&line<source.text.split('\n').size){"Choose a writable source line before setting a breakpoint."}
  val original=intents[source.identity];val previous=original?.takeIf{matches(it,source)}
  if(original!=null&&previous==null)archive(original)
  val requested=receipts[source.identity]?.takeIf{it.request.revision==previous?.revision}?.marks?.firstOrNull{it.optInt("line",-1)==line}?.optInt("requested_line",line) ?: line
  val marks=previous?.marks.orEmpty().map{JSONObject(it.toString())}.toMutableList();val index=marks.indexOfFirst{it.optInt("line",-1)==requested}
  require(enabled == null || index >= 0) { "Choose an existing breakpoint before changing whether it is enabled." }
  if(index>=0 && condition==null && hitCondition==null && logMessage==null && enabled==null) {
      marks.removeAt(index)
  } else {
      val mark = marks.getOrNull(index) ?: JSONObject().put("line", requested)
      for ((key, value) in listOf("condition" to condition, "hit_condition" to hitCondition, "log_message" to logMessage)) {
          if (value != null) {
              if (value.isBlank()) mark.remove(key) else mark.put(key, value)
          }
      }
      if (enabled == false) mark.put("enabled", false)
      if (enabled == true) mark.remove("enabled")
      if (index < 0) marks.add(mark)
  }
  require(marks.size<=4096){"Too many breakpoint intentions for one source; earlier wishes are retained."}
  val next=NativeBreakpointIntent(source,++revision,marks,previous?.hash);refusals=refusals-source.identity;intents=intents+(source.identity to next);receipts=receipts-source.identity;pending.remove(source.identity);return next
 }
 fun stamp(identity:String,expectedRevision:Long,hash:String):NativeBreakpointIntent? {
  val old=intents[identity]?.takeIf{it.revision==expectedRevision} ?: return null
  require(hash.matches(Regex("[0-9a-f]{64}"))){"Invalid breakpoint source stamp. Prepare the source again."}
  return old.copy(hash=hash).also{intents=intents+(identity to it)}
 }
 fun request(source:NativeSourceSnapshot,session:String,id:String):NativeBreakpointRequest? {
  val intent=intents[source.identity]?.takeIf{matches(it,source)&&source.saved} ?: return null
  val hash=intent.hash ?: return null
  return NativeBreakpointRequest(source.identity,source.path,source.text,intent.revision,hash,session,id).also{pending[source.identity]=it;refusals=refusals-source.identity;receipts=receipts-source.identity}
 }
 fun admit(source:NativeSourceSnapshot,event:JSONObject,session:String,request:String,hash:String):Boolean {
  val expected=pending[source.identity] ?: return false;val intent=intents[source.identity] ?: return false
  if(!matches(intent,source)||!source.saved||intent.revision!=expected.revision||expected.session!=session||expected.request!=request||expected.hash!=hash||expected.path!=source.path)return false
  val rows=event.optJSONArray("breakpoints") ?: return false
  val sent = intent.enabledMarks
  if(rows.length()>4096||rows.length()!=sent.size)return false
  val marks=(0 until rows.length()).map{rows.optJSONObject(it) ?: return false}
  if(marks.any{debugInteger(it.opt("line"))?.let{line->line<0}!=false||it.has("moved_to")&&!it.isNull("moved_to")&&debugInteger(it.opt("moved_to"))?.let{line->line<0}!=false})return false
  val requested=sent.map{it.getInt("line")}.toSet()
  if(requested.size!=sent.size||marks.map{it.getInt("line")}.toSet()!=requested||marks.size!=requested.size||marks.any{it.opt("state") !in listOf("pending","bound","refused")||!it.isNull("message")&&it.opt("message") !is String||it.optInt("moved_to",it.getInt("line"))>=source.text.split('\n').size})return false
  val merged=marks.map{state->JSONObject(sent.firstOrNull{it.optInt("line",-1)==state.optInt("line",-2)}?.toString() ?: "{}").also{mark->mark.put("requested_line",state.getInt("line"));state.keys().forEach{key->mark.put(key,state.get(key))};if(!state.isNull("moved_to"))mark.put("line",state.getInt("moved_to"))}}
  receipts=receipts+(source.identity to NativeBreakpointReceipt(expected,merged));pending.remove(source.identity);return true
 }
 fun refuse(session:String,request:String,message:String):Boolean {
  val expected=pending.values.firstOrNull{it.session==session&&it.request==request} ?: return false
  val intent=intents[expected.identity]?.takeIf{it.revision==expected.revision} ?: return false
  // A provider failure leaves the applied set uncertain. Other held receipts
  // cannot grant authority again, even if their source text still matches.
  pending.clear();refusals=intents.keys.associateWith{message};receipts=mapOf(expected.identity to NativeBreakpointReceipt(expected,intent.enabledMarks.map{JSONObject(it.toString()).put("state","refused").put("message",message)}));return true
 }
 fun rows(source:NativeSourceSnapshot,session:String?,runHash:String?):List<JSONObject> {
  val intent=intents[source.identity]?.takeIf{matches(it,source)&&source.saved} ?: return emptyList()
  if(session!=null&&intent.hash!=runHash)return emptyList()
  val receipt=receipts[source.identity]?.takeIf{session!=null&&it.request.session==session&&it.request.revision==intent.revision&&it.request.hash==runHash}
  val enabled = receipt?.marks ?: intent.enabledMarks.map{JSONObject(it.toString()).put("state","pending")}
  return enabled + intent.marks.filter { it.opt("enabled") == false }.map { JSONObject(it.toString()).put("state", "disabled") }
 }
 fun notice(source:NativeSourceSnapshot,session:String?,runHash:String?):String {
  val intent=intents[source.identity] ?: return ""
  if(!matches(intent,source)||!source.saved)return "${intent.marks.size} breakpoint intentions retained from a different source snapshot. Positional marks and provider effects are unavailable; place new intentions explicitly on current text; earlier wishes remain readable, and runtime binding still requires a matching saved launch."
  if(session!=null&&intent.hash!=runHash)return "Breakpoint intentions are readable, but this source is not bound to the running snapshot. Restart from saved source before applying positions."
  return refusals[source.identity]?.let{"Breakpoint update refused: $it Review the current source and explicitly apply the desired condition again."} ?: "${intent.marks.size} source-bound breakpoint intentions. Adapter binding requires a matching receipt."
 }
 fun discard(identity:String){intents[identity]?.let(::archive);refusals=refusals-identity;intents=intents-identity;receipts=receipts-identity;pending.remove(identity)}
 fun readdress(source:NativeSourceSnapshot){val old=intents[source.identity] ?: return;if(old.source.path!=source.path&&old.source.text==source.text&&source.writable){intents=intents+(source.identity to old.copy(source=source,revision=++revision));refusals=refusals-source.identity;receipts=receipts-source.identity;pending.remove(source.identity)}}
 fun adoptStart(id:String,session:String){pending.keys.toList().forEach{identity->val request=pending.getValue(identity);if(request.request==id&&request.session=="pending-start")pending[identity]=request.copy(session=session)}}
 fun retireSession(){refusals=emptyMap();receipts=emptyMap();pending.clear()}
}
data class NativeSourceRoute(val identity:String,val from:String?,val to:String?,val text:String?,val saved:Boolean)
data class NativeRuntimeSource(val runtime:String,val identity:String,val text:String,val hash:String,val address:String?,val bound:Boolean)
class NativeSourceLineage {
 var epoch by mutableStateOf(0L);private set
 private var launched=0L
 var sources by mutableStateOf<Map<String,NativeRuntimeSource>>(emptyMap());private set
 fun clear(){sources=emptyMap();launched=epoch}
 fun begin(captured:List<Pair<NativeSourceSnapshot,String>>){launched=epoch;sources=captured.associate{(source,hash)->source.path to NativeRuntimeSource(source.path,source.identity,source.text,hash,source.path,true)}}
 fun matches(source:NativeSourceSnapshot):Boolean=source.saved&&sources.values.any{it.bound&&it.identity==source.identity&&it.address==source.path&&it.runtime==source.path&&it.text==source.text}
 fun hash(source:NativeSourceSnapshot):String?=sources.values.firstOrNull{it.bound&&it.identity==source.identity&&it.address==source.path&&it.runtime==source.path&&it.text==source.text&&source.saved}?.hash
 fun learn(runtime:String,source:NativeSourceSnapshot,hash:String,expectedEpoch:Long):Boolean {
  if(epoch!=expectedEpoch||runtime!=source.path||!source.saved)return false
  val known=sources[runtime]
  if(known!=null)return known.bound&&known.identity==source.identity&&known.address==source.path&&known.text==source.text&&known.hash==hash
  if(epoch!=launched)return false
  sources=sources+(runtime to NativeRuntimeSource(runtime,source.identity,source.text,hash,source.path,true));return true
 }
 fun transition(routes:List<NativeSourceRoute>){
  if(routes.isEmpty())return
  epoch++
  // A namespace transition retires all positional authority. Only this guarded
  // receipt can prove an original identity back at its immutable runtime address.
  sources=sources.mapValues{(_,source)->
   val route=routes.firstOrNull{it.identity==source.identity}
   if(route==null)source.copy(bound=false) else source.copy(address=route.to,bound=route.to==source.runtime&&route.text==source.text&&route.saved)
  }
 }
}

data class NativeLoadedModule(val name: String, val details: List<String>)
data class NativeModuleInventory(val modules: List<NativeLoadedModule>, val snapshot: Boolean, val truncated: Boolean) {
    companion object {
        fun decode(wire: JSONObject): NativeModuleInventory {
            val rows = wire.getJSONArray("modules")
            require(rows.length() <= 512)
            val modules = (0 until rows.length()).map { index ->
                val row = rows.getJSONObject(index)
                val details = listOf("path", "version", "symbol_status", "symbol_file").mapNotNull { field ->
                    if (row.isNull(field)) null else row.get(field) as String
                }
                NativeLoadedModule(row.get("name") as String, details)
            }
            return NativeModuleInventory(modules, wire.get("snapshot") as Boolean, wire.get("truncated") as Boolean)
        }
    }
}

data class NativeFunctionBreakpoint(val name: String, val condition: String? = null, val hitCondition: String? = null) {
 fun wire(): Any = if (condition == null && hitCondition == null) name else JSONObject().put("name", name)
  .put("condition", condition).put("hit_condition", hitCondition)
}

internal fun nativeFunctionBreakpoints(rows: JSONArray?): List<NativeFunctionBreakpoint>? {
 if (rows == null || rows.length() > 128) return null
 return (0 until rows.length()).map { index ->
  when (val row = rows.opt(index)) {
   is String -> NativeFunctionBreakpoint(row)
   is JSONObject -> {
    if (listOf("condition", "hit_condition").any { !row.isNull(it) && row.opt(it) !is String }) return null
    NativeFunctionBreakpoint(
     row.opt("name") as? String ?: return null,
     row.opt("condition") as? String, row.opt("hit_condition") as? String
    )
   }
   else -> return null
  }
 }
}

data class NativeVariableNode(val id:String,val scope:NativeDebugScope,val name:String,val value:String,val reference:Long?,val depth:Int,val writableContainer:Long?=null)
data class NativeVariableExpansion(val pending:String?=null,val children:List<NativeVariableNode> = emptyList(),val message:String="")
data class NativeVariableRequest(val node:NativeVariableNode,val request:String,val inspection:String)
class NativeVariableTree {
 var notice by mutableStateOf("");private set
 var scope by mutableStateOf<NativeDebugScope?>(null);private set
 var groups by mutableStateOf<Map<String,List<NativeVariableNode>>>(emptyMap());private set
 var expansions by mutableStateOf<Map<String,NativeVariableExpansion>>(emptyMap());private set
 private var inspection:String?=null
 private val pending=mutableMapOf<String,NativeVariableRequest>()
 fun open():String=UUID.randomUUID().toString().also{inspection=it;pending.clear();expansions=emptyMap()}
 fun close(token:String){if(inspection==token){inspection=null;pending.clear();expansions=emptyMap()}}
 fun clear(){notice="";scope=null;groups=emptyMap();expansions=emptyMap();pending.clear()}
 private fun nodes(scope:NativeDebugScope,rows:List<JSONObject>,depth:Int)=rows.map{row->NativeVariableNode(UUID.randomUUID().toString(),scope,row.optString("name"),row.optString("value"),debugInteger(row.opt("variables_reference"))?.takeIf{it>0},depth,debugInteger(row.opt("writable_container"))?.takeIf{it>0})}
 fun replace(scope:NativeDebugScope?,key:String,rows:List<JSONObject>){if(scope==null){clear();return};if(this.scope!=scope)clear();this.scope=scope;if(rows.size>4096||groups.filterKeys{it!=key}.values.sumOf{it.size}+rows.size>16384){groups=groups-key;pending.clear();expansions=emptyMap();notice="Too many variables; evaluate a named value.";return};notice="";groups=groups+(key to nodes(scope,rows,0));pending.clear();expansions=emptyMap()}
 fun remove(key:String){groups=groups-key;pending.clear();expansions=emptyMap()}
 private fun visible(node:NativeVariableNode):Boolean {
  fun has(rows:List<NativeVariableNode>):Boolean=rows.any{it===node||expansions[it.id]?.children?.let{children->has(children)}==true}
  return groups.values.any{has(it)}
 }
 fun writable(node: NativeVariableNode, token: String): Long? =
  node.writableContainer?.takeIf { inspection == token && node.scope == scope && visible(node) }

 fun expand(node:NativeVariableNode,token:String):NativeVariableRequest? {
  if(token!=inspection||node.scope!=scope||!visible(node)||node.reference==null)return null
  if(node.depth>=12||groups.values.sumOf{it.size}+expansions.values.sumOf{it.children.size}>=16384){expansions=expansions+(node.id to NativeVariableExpansion(message="Expansion limit reached. Evaluate a narrower expression."));return null}
  val request=NativeVariableRequest(node,UUID.randomUUID().toString(),token);pending.entries.removeAll{it.value.node.id==node.id};pending[request.request]=request;expansions=expansions+(node.id to NativeVariableExpansion(pending=request.request,message="Reading children…"));return request
 }
 fun collapse(node:NativeVariableNode,token:String){
  if(token!=inspection)return
  val discarded=mutableSetOf<String>();fun collect(id:String){if(!discarded.add(id))return;expansions[id]?.children?.forEach{collect(it.id)}};collect(node.id)
  expansions=expansions.filterKeys{it !in discarded};pending.entries.removeAll{it.value.node.id in discarded||!visible(it.value.node)}
 }
 fun admit(event:JSONObject):Boolean {
  val id=event.optString("request_id");val request=pending[id] ?: return false;val node=request.node
  if(inspection!=request.inspection||scope!=node.scope||!visible(node)||!node.scope.matches(event)||debugInteger(event.opt("reference"))!=node.reference||expansions[node.id]?.pending!=id)return false
  val rows=event.optJSONArray("variables") ?: return false
  if(rows.length()>4096||groups.values.sumOf{it.size}+expansions.values.sumOf{it.children.size}+rows.length()>16384)return refuse(id,"Children exceed the supported reading. Evaluate a narrower expression.")
  val values=(0 until rows.length()).map{rows.optJSONObject(it) ?: return refuse(id,"Malformed child reading. Expand again explicitly.")}
  pending.remove(id);expansions=expansions+(node.id to NativeVariableExpansion(children=nodes(node.scope,values,node.depth+1),message=if(values.isEmpty())"No reported children." else ""));return true
 }
 fun refuse(id:String,message:String):Boolean {val request=pending.remove(id) ?: return false;if(inspection!=request.inspection||scope!=request.node.scope||!visible(request.node))return false;expansions=expansions+(request.node.id to NativeVariableExpansion(message=message));return true}
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/NativeDebugModels.kt"><ui:paste select="#simple-android-debug-model-core"/></ui:file>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/Engine.kt"><ui:paste select="#simple-38d4bd61a8-0"/><ui:paste select="#simple-38d4bd61a8-1"/><ui:paste select="#simple-android-thread-observations"/><ui:paste select="#simple-android-debug-session"/><ui:paste select="#simple-android-language-service"/><ui:paste select="#native-provider-action-resolution-android"/><ui:paste select="#native-language-after-action-resolution-android"/><ui:paste select="#native-completion-acceptance-android"/><ui:paste select="#native-completion-acceptance-android-tail"/></ui:file>

</ui:doc>
