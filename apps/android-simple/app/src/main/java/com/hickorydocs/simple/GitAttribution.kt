package com.hickorydocs.simple
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.json.JSONObject
import kotlinx.coroutines.launch
import kotlinx.coroutines.CancellationException
import java.net.URLEncoder

data class AttributionLine(val line:Int,val commit:String,val fullCommit:String?,val author:String,val summary:String,val uncommitted:Boolean,val provider:String?,val text:String?){val immutableCommit:String? get()=fullCommit?.takeIf{!uncommitted&&it.matches(Regex("([0-9a-f]{40}|[0-9a-f]{64})"))}}
data class AttributionReading(val path:String,val lines:List<AttributionLine>)
fun attributionReading(raw:JSONObject):AttributionReading {val rows=raw.getJSONArray("lines");return AttributionReading(raw.getString("path"),(0 until rows.length()).map{val row=rows.getJSONObject(it);AttributionLine(row.getInt("line"),row.getString("commit"),if(row.isNull("full_commit"))null else row.getString("full_commit"),row.getString("author"),row.getString("summary"),row.getBoolean("uncommitted"),if(row.isNull("provider"))null else row.getString("provider"),if(row.isNull("text"))null else row.getString("text"))})}
class GitAttributionModel(val path:String){
 var lines by mutableStateOf<List<AttributionLine>>(emptyList());var notice by mutableStateOf("");var page by mutableIntStateOf(0);var loading by mutableStateOf(false);private var ticket=0L
 fun close(){ticket++;loading=false;lines=emptyList();notice=""}
 suspend fun refresh(load:suspend (String)->AttributionReading){val id=++ticket;lines=emptyList();page=0;loading=true;notice="Reading saved-file attribution…"
  try{val value=load(path);if(ticket!=id)return;check(value.path==path){"Attribution identity changed. Refresh the saved file."};check(value.lines.all{it.line>0}&&value.lines.map{it.line}.distinct().size==value.lines.size){"Ambiguous attribution lines. Refresh the saved file."};lines=value.lines.sortedBy{it.line};notice=if(lines.isEmpty())"No saved Git or recorded attribution is available." else "Captured saved attribution · draft line positions may differ."}catch(error:CancellationException){throw error}catch(error:Exception){if(ticket==id)notice=error.message.orEmpty()}finally{if(ticket==id)loading=false}
 }
}

internal const val recordedAgentOpacity = .76f

internal data class RecordedAuthorship(
    val total: Int, val human: Int, val agent: Int, val ranges: List<IntRange>,
    val instructionTrace: List<RecordedInstructionTrace>? = null,
)

internal data class RecordedPrompt(
    val session: String, val line: Int, val start: Int, val end: Int, val digest: String,
    val turn: String?, val sha256: String,
) {
    fun wire(): JSONObject = JSONObject().put("session", session).put("session_line", line)
        .put("start_byte", start).put("end_byte", end).put("element_sha256", digest)
        .put("turn", turn ?: JSONObject.NULL).put("sha256", sha256)

    fun matches(source: String): Boolean {
        val bytes = source.toByteArray(Charsets.UTF_8)
        if (line <= 0 || start < 0 || end <= start || end > bytes.size) return false
        if (1 + (0 until start).count { bytes[it] == 10.toByte() } != line) return false
        val sha = java.security.MessageDigest.getInstance("SHA-256")
        sha.update(bytes, start, end - start)
        return sha.digest().joinToString("") { "%02x".format(it) } == digest
    }
}

internal data class RecordedInstructionTrace(
    val session: String, val first: Int, val last: Int, val immediate: RecordedPrompt?,
    val branch: RecordedPrompt?, val goal: RecordedPrompt?, val ambiguous: Boolean,
)

internal fun promptRef(raw: JSONObject, key: String): RecordedPrompt? {
    if (!raw.has(key)) throw IllegalArgumentException("Missing recorded prompt field")
    if (raw.isNull(key)) return null
    val value = raw.getJSONObject(key)
    val session = value.getString("session")
    require(SemanticLocation(languageURI(session), 0, 0).path == session) { "Invalid recorded session path." }
    return RecordedPrompt(session, value.getInt("session_line"), value.getInt("start_byte"),
        value.getInt("end_byte"), value.getString("element_sha256"),
        if (value.isNull("turn")) null else value.getString("turn"), value.getString("sha256"))
}

internal fun recordedAuthorship(raw: JSONObject, path: String, source: String): RecordedAuthorship? {
    val reading = raw.optJSONObject("authorship") ?: return null
    val total = source.count { it == '\n' } + 1
    if (raw.optString("path") != path || reading.optInt("total") != total || reading.optString("source_hash") != debugHash(source)) return null
    val human = reading.optInt("human", -1)
    val agent = reading.optInt("agent", -1)
    if (human !in 0..total || agent !in 0..total) return null
    val rows = reading.optJSONArray("agent_ranges") ?: return null
    var previous = 0
    val ranges = (0 until rows.length()).map { index ->
        val pair = rows.optJSONArray(index) ?: return null
        val start = pair.optInt(0, -1)
        val end = pair.optInt(1, -1)
        if (pair.length() != 2 || start < previous || start >= end || end > source.length) return null
        previous = end
        start until end
    }
    val trace = reading.optJSONArray("instruction_trace")?.let { entries ->
        (0 until entries.length()).map { index ->
            val item = entries.optJSONObject(index) ?: return null
            val session = item.optString("session")
            if (SemanticLocation(languageURI(session), 0, 0).path != session) return null
            val lines = item.optJSONArray("lines") ?: return null
            val first = lines.optInt(0, -1)
            val last = lines.optInt(1, -1)
            if (lines.length() != 2 || first !in 1..total || last !in first..total) return null
            RecordedInstructionTrace(session, first, last, promptRef(item, "immediate_prompt"),
                promptRef(item, "branch_prompt"), promptRef(item, "originating_goal"), item.getBoolean("ambiguous"))
        }
    }
    return RecordedAuthorship(total, human, agent, ranges, trace)
}
@Composable fun GitAttributionView(workspace:Workspace,model:GitAttributionModel){
 val engine=workspace.engine;val scope=rememberCoroutineScope()
 suspend fun refresh(){if(engine==null){model.notice="Connect to a workspace server first.";return};model.refresh{attributionReading(engine.request("GET","/api/blame?path=${URLEncoder.encode(it,"UTF-8")}"))}}
 LaunchedEffect(engine,model){refresh()};DisposableEffect(model){onDispose{model.close()}}
 Column(Modifier.widthIn(max=680.dp).heightIn(max=680.dp).padding(16.dp).verticalScroll(rememberScrollState()),verticalArrangement=Arrangement.spacedBy(8.dp)){
  Text("Saved attribution · ${model.path}",style=MaterialTheme.typography.titleMedium);Row{TextButton(onClick={scope.launch{refresh()}}){Text("Refresh")};TextButton(onClick={workspace.showAttribution=false;workspace.currentBuffer?.focusSource?.invoke()}){Text("Close")}}
  Text(model.notice,fontSize=12.sp);Text("Saved-file lines only. Unsaved editor changes are not included.",fontSize=12.sp)
  model.lines.drop(model.page*50).take(50).forEach{line->Text("Saved line ${line.line} · ${line.author} · ${line.commit.ifEmpty{"No committed revision"}}",style=MaterialTheme.typography.titleSmall);SelectionContainer{Text("${line.summary} · ${line.provider ?: if(line.uncommitted)"Uncommitted saved line" else "Git blame"}",fontSize=12.sp)};SelectionContainer{Text(line.text?.take(2000) ?: "Line text unavailable.",fontFamily=FontFamily.Monospace,fontSize=12.sp)};if((line.text?.length ?: 0)>2000)Text("Line text abbreviated.",fontSize=12.sp)
   val sha=line.immutableCommit;if(sha!=null)TextButton(onClick={if(model.lines.any{it.line==line.line&&it.immutableCommit==sha}){workspace.gitHistory.close();workspace.gitHistory=GitHistoryModel(GitHistoryRequest.Commit(sha,"Commit from saved attribution · ${model.path}:${line.line}"));workspace.showAttribution=false;workspace.showReview=false;workspace.showHistory=true}}){Text("Read immutable commit for saved line ${line.line}")}else Text("Full immutable commit reference unavailable.",fontSize=12.sp)
  }
  Row{WithDisabledReason(if (model.page <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={model.page--}){Text("Previous")} };Text("${model.lines.size} reported lines · page ${model.page+1}");WithDisabledReason(if ((model.page+1)*50 >= model.lines.size) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={model.page++}){Text("Next")} }}
 }
}
