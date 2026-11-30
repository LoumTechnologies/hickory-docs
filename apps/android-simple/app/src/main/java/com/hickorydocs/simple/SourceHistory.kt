@file:OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
package com.hickorydocs.simple
import androidx.compose.runtime.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.OutputStream
import java.io.OutputStreamWriter
import java.io.Writer
import java.security.DigestOutputStream
import java.security.MessageDigest
import kotlinx.coroutines.launch
import org.json.JSONObject
import java.net.URLEncoder

data class SourceSaveAttempt(val engine:Engine,val path:String,val source:String,val base:String,val hash:String,val guard:String,val id:String=java.util.UUID.randomUUID().toString().replace("-","")){
 fun matches(engine:Engine,path:String,source:String,base:String,hash:String,guard:String)=this.engine===engine&&this.path==path&&this.source==source&&this.base==base&&this.hash==hash&&this.guard==guard
}
data class SourceSaveConfirmation(val hash:String,val guard:String,val notice:String)
private const val sourceSaveChunk = 8192

private fun Writer.writeSourceSaveString(source: String) {
    write('"'.code)
    var start = 0
    for (index in source.indices) {
        val character = source[index]
        val escaped = when {
            character == '"' -> "\\\""
            character == '\\' -> "\\\\"
            character == '\n' -> "\\n"
            character == '\r' -> "\\r"
            character == '\t' -> "\\t"
            character < ' ' -> "\\u" + character.code.toString(16).padStart(4, '0')
            else -> null
        }
        if (escaped != null) {
            write(source, start, index - start)
            write(escaped)
            start = index + 1
        } else if (index - start + 1 == sourceSaveChunk) {
            write(source, start, sourceSaveChunk)
            start = index + 1
        }
    }
    write(source, start, source.length - start)
    write('"'.code)
}

private fun sourceSaveHash(source: String): String {
    val digest = MessageDigest.getInstance("SHA-256")
    val discard = object : OutputStream() {
        override fun write(value: Int) = Unit
        override fun write(bytes: ByteArray, offset: Int, length: Int) = Unit
    }
    OutputStreamWriter(DigestOutputStream(discard, digest), Charsets.UTF_8.newEncoder()).use { writer ->
        for (start in source.indices step sourceSaveChunk) {
            writer.write(source, start, minOf(sourceSaveChunk, source.length - start))
        }
    }
    return digest.digest().joinToString("") { "%02x".format(it) }
}

suspend fun Engine.saveSourceWithHistory(file: FileNode, attempt: SourceSaveAttempt): SourceSaveConfirmation {
    check(attempt.engine === this && file.path == attempt.path && attempt.guard.isNotEmpty()) {
        "Save belongs to a different source or connection."
    }
    // Validate and hash the exact UTF-8 text before starting a publication.
    val sourceHash = withContext(Dispatchers.Default) { sourceSaveHash(attempt.source) }
    val route = file.docID?.let { "/api/source-history/docs/$it" } ?: "/api/source-history/file"
    val raw = requestGuardedSave(route) { writer ->
        writer.write("{\"version\":1,\"request_id\":")
        writer.writeSourceSaveString(attempt.id)
        writer.write(",\"save_guard\":")
        writer.writeSourceSaveString(attempt.guard)
        if (file.docID == null) {
            writer.write(",\"path\":")
            writer.writeSourceSaveString(file.path)
            writer.write(",\"content\":")
            writer.writeSourceSaveString(attempt.source)
            writer.write(",\"base_hash\":")
            writer.writeSourceSaveString(attempt.hash)
        } else {
            writer.write(",\"source\":")
            writer.writeSourceSaveString(attempt.source)
            writer.write(",\"expected\":{\"source\":")
            writer.writeSourceSaveString(attempt.base)
            writer.write(",\"disk\":")
            writer.writeSourceSaveString(attempt.base)
            writer.write("}")
        }
        writer.write("}")
    }
    check(raw.get("version") == 1 && raw.get("history_protocol") == 1 &&
        raw.getString("path") == attempt.path && raw.getString("request_id") == attempt.id &&
        raw.getString("source_hash") == sourceHash && raw.getString("save_guard").isNotEmpty()
    ) { "Save confirmation belongs to a different intention or physical source. Inspect local history before retrying." }
    val history = raw.getJSONObject("history")
    val available = history.get("available") as? Boolean ?: error("Malformed history availability.")
    check(history.getString("outcome") == "published") {
        "Save publication is not confirmed. The prior baseline and physical guard are retained."
    }
    return SourceSaveConfirmation(
        if (file.docID == null) raw.getString("hash") else attempt.hash,
        raw.getString("save_guard"),
        if (available) "" else history.optString("reason", "Source saved; durable local history is unavailable. Inspect current source before continuing."),
    )
}
data class SourceHistoryEntry(val id:String,val fingerprint:String,val outcome:String,val before:ResourceSaved,val after:ResourceSaved,val available:Boolean,val reason:String?,val at:Long=0)
data class SourceHistoryReading(val namespace:String,val workspace:String,val path:String,val current:ResourceSaved,val identity:String,val entries:List<SourceHistoryEntry>,val notices:List<String>,val restoreTarget:String)
data class LargeHistoryEntry(val id: String, val fingerprint: String, val outcome: String, val at: Long,
                             val beforeBytes: Int?, val afterBytes: Int)
data class LargeHistoryListing(val workspace: String, val entries: List<LargeHistoryEntry>, val next: String?,
                               val notices: List<String>)
data class LargeHistoryPreview(val entry: LargeHistoryEntry, val side: String, val offsets: List<Int>,
                               val text: String, val next: Int?)
fun sourceHistoryReading(raw:JSONObject,path:String,address:String):SourceHistoryReading{
 fun saved(value:JSONObject,missing:Boolean=false):ResourceSaved {val result=resourceSavedMap(JSONObject().put("entry",value)).getValue("entry");if(missing&&result.kind=="missing")return result;check(result.kind=="file"&&result.text!=null&&debugHash(result.text)==result.sha256){"Malformed historical source bytes."};return result}
 check(raw.get("version")==1&&raw.get("history_protocol")==1&&raw.getString("path")==path&&raw.getString("namespace")==address&&raw.getString("workspace").isNotEmpty()&&raw.getString("current_identity").isNotEmpty()){"Local history belongs to another source, workspace or protocol."}
 val rows=raw.getJSONArray("entries");check(rows.length()<=10000){"History exceeds bounded reading."};val seen=mutableSetOf<String>();val entries=(0 until rows.length()).map{val value=rows.getJSONObject(it);val id=value.getString("id");val fp=value.getString("fingerprint");val outcome=value.getString("outcome");val time=value.get("at");check((time is Int||time is Long)&&(time as Number).toLong()>=0){"Malformed save timestamp."};val available=value.get("available") as? Boolean ?: error("Malformed history availability.")
  check(id.matches(Regex("[a-f0-9]{32}"))&&seen.add(id)&&fp.matches(Regex("[a-f0-9]{64}"))&&outcome in listOf("prepared","published","failed","unknown")&&(!available||outcome=="published")){"History evidence identity is malformed."};SourceHistoryEntry(id,fp,outcome,saved(value.getJSONObject("before"),true),saved(value.getJSONObject("after"),true),available,if(value.isNull("reason"))null else value.getString("reason"),(time as Number).toLong())}
 val current=saved(raw.getJSONObject("current"),true);val target=raw.getString("restore_target");check(target==(if(current.kind=="missing")"missing-source-draft" else "current-source-draft")){"Unsupported history restoration target."};val notices=raw.getJSONArray("notices");return SourceHistoryReading(address,raw.getString("workspace"),path,current,raw.getString("current_identity"),entries,(0 until notices.length()).map{notices.getString(it)},target)
}
class SourceHistoryModel(private val transport:(suspend(String,String,JSONObject?)->JSONObject)?=null){
 var showing by mutableStateOf(false);private set
 var busy by mutableStateOf(false);private set
 var notice by mutableStateOf("");private set
 var reading by mutableStateOf<SourceHistoryReading?>(null);private set
 var largeListing by mutableStateOf<LargeHistoryListing?>(null);private set
 var largePreview by mutableStateOf<LargeHistoryPreview?>(null);private set
 var selected by mutableStateOf<SourceHistoryEntry?>(null);private set
 var side by mutableStateOf("before");private set
 private var ticket=0L
 private data class Capture(val w:Workspace,val engine:Engine,val epoch:java.util.UUID,val address:String,val buffer:DocumentBuffer,val path:String,val source:String?,val revision:Long,val selection:androidx.compose.ui.text.TextRange,val intent:Int){
  fun sameAddress() = w.engine===engine&&w.sourceNavigationEpoch==epoch&&engine.sourceRootAddress==address&&w.currentBuffer===buffer&&w.buffers[path]===buffer&&buffer.file.path==path
  fun current()=source!=null&&sameAddress()&&!buffer.resourceDeleted&&!buffer.readOnly&&!buffer.saving&&buffer.state.composition==null&&buffer.multiRanges.size<2&&buffer.sourceRevision==revision&&buffer.matchesSource(source)&&buffer.sourceSelection==selection&&buffer.snippets.intent==intent
 }
 private var capture:Capture?=null
 private suspend fun call(engine:Engine,method:String,path:String,body:JSONObject?=null)=transport?.invoke(method,path,body) ?: engine.request(method,path,body)
 fun close(){ticket++;showing=false;busy=false;selected=null;largeListing=null;largePreview=null;capture=null}
 suspend fun open(w:Workspace){close();showing=true;reading=null;val id=ticket;busy=true
  try{val b=w.currentBuffer ?: error("Open readable source before local history.");val engine=w.engine ?: error("Connect to the source workspace.");val address=engine.sourceRootAddress ?: error("Workspace address is unavailable. Refresh Files before local history.");check(!b.resourceDeleted&&!b.saving){"Source is deleted or saving; retain its text and inspect recovery."}
   val large = b.sourceLength > 8 * 1024 * 1024 || b.retainedDraft != null
   val draft = if (large) null else b.text
   val held=Capture(w,engine,w.sourceNavigationEpoch,address,b,b.file.path,draft,b.sourceRevision,b.sourceSelection,b.snippets.intent);capture=held
   if (large) {
    loadLargeHistory(held, id, null)
   } else {
    val raw = try {
     call(engine, "GET", "/api/source-history?path=${encode(held.path)}")
    } catch (error: Exception) {
     if (error.message?.contains("above the interactive history budget") != true) throw error
     if (ticket == id && showing) capture = held.copy(source = null)
     loadLargeHistory(held, id, null)
     return
    }
    if (ticket != id || !showing) return
    check(held.sameAddress()) { "Source lifetime changed. Read history again." }
    reading = sourceHistoryReading(raw, held.path, address)
    notice = "Local saves retained on this engine machine. Choose a side to compare; Restore changes only the current draft."
   }
  }catch(e:CancellationException){throw e}catch(e:Exception){if(id==ticket)notice=e.message.orEmpty()}finally{if(id==ticket)busy=false}
 }
 private fun encode(value: String) = URLEncoder.encode(value, "UTF-8")

 private fun checkLargeScope(raw: JSONObject, held: Capture) {
  check(held.sameAddress() && raw.get("version") == 1 && raw.getString("namespace") == held.address &&
   raw.getString("path") == held.path && raw.getString("workspace").isNotEmpty()) {
   "Large source history belongs to another source or workspace."
  }
 }

 private suspend fun loadLargeHistory(held: Capture, id: Long, after: String?) {
  val suffix = after?.let { "&after=${encode(it)}" }.orEmpty()
  val raw = call(held.engine, "GET", "/api/source-history/materials?path=${encode(held.path)}$suffix")
  if (id != ticket || !showing) return
  checkLargeScope(raw, held)
  val workspace = raw.getString("workspace")
  val prior = largeListing
  check(prior == null || prior.workspace == workspace) { "Source history workspace changed; reopen history." }
  val rows = raw.getJSONArray("entries")
  check(rows.length() <= 100) { "Large history page exceeds its record limit." }
  val entries = (0 until rows.length()).map { index ->
   val row = rows.getJSONObject(index)
   fun bytes(key: String): Int {
    val blob = row.getJSONObject(key)
    val count = blob.getInt("bytes")
    check(count in 0..40 * 1024 * 1024 && blob.getString("sha256").matches(Regex("[a-f0-9]{64}"))) {
     "Malformed large source material descriptor."
    }
    return count
   }
   val entry = LargeHistoryEntry(row.getString("id"), row.getString("fingerprint"), row.getString("outcome"),
    row.getLong("at"), if (row.isNull("before")) null else bytes("before"), bytes("after"))
   check(entry.id.matches(Regex("[a-f0-9]{32}")) && entry.fingerprint.matches(Regex("[a-f0-9]{64}")) &&
    entry.outcome in listOf("published", "failed", "prepared", "unknown")) { "Malformed large history record." }
   entry
  }
  val next = if (raw.isNull("next")) null else raw.getString("next")
  check(next == null || (next.matches(Regex("[a-f0-9]{32}")) && (after == null || next > after))) {
   "Large history cursor did not advance."
  }
  val notices = raw.getJSONArray("notices")
  largeListing = LargeHistoryListing(workspace, entries.sortedByDescending { it.at }, next,
   (0 until notices.length()).map { notices.getString(it) })
  largePreview = null
  notice = "Choose a retained revision to read."
 }

 suspend fun browseLargeHistory(after: String? = null) {
  val held = capture ?: return
  if (busy || !showing || !held.sameAddress()) return
  val id = ++ticket
  busy = true
  try {
   loadLargeHistory(held, id, after)
   if (ticket == id) selected = null
  } catch (error: CancellationException) { throw error }
  catch (error: Exception) { if (ticket == id) notice = error.message.orEmpty() }
  finally { if (ticket == id) busy = false }
 }

 suspend fun readLargeMaterial(entry: LargeHistoryEntry, materialSide: String, offsets: List<Int> = listOf(0)) {
  val held = capture ?: return
  val listing = largeListing ?: return
  val total = when (materialSide) { "before" -> entry.beforeBytes; "after" -> entry.afterBytes; else -> null } ?: return
  if (busy || !showing || !held.sameAddress() || entry !in listing.entries) return
  val offset = offsets.last()
  val id = ++ticket
  busy = true
  try {
   val route = "/api/source-history/material?path=${encode(held.path)}&id=${entry.id}" +
    "&fingerprint=${entry.fingerprint}&side=$materialSide&offset=$offset"
   val raw = call(held.engine, "GET", route)
   if (ticket != id || !showing) return
   checkLargeScope(raw, held)
   check(raw.getString("workspace") == listing.workspace && raw.getString("id") == entry.id &&
    raw.getString("fingerprint") == entry.fingerprint && raw.getString("side") == materialSide &&
    raw.getInt("offset") == offset) { "Retained source revision changed during preview." }
   val source = raw.getString("source")
   val bytes = source.toByteArray(Charsets.UTF_8).size
   val end = offset + bytes
   val next = if (raw.isNull("next")) null else raw.getInt("next")
   check(bytes <= 16 * 1024 && end <= total && (if (next == null) end == total else next == end && end in (offset + 1) until total)) {
    "Malformed retained source preview range."
   }
   selected = null
   largePreview = LargeHistoryPreview(entry, materialSide, offsets, source, next)
   notice = "Viewing a retained revision."
  } catch (error: CancellationException) { throw error }
  catch (error: Exception) { if (ticket == id) notice = error.message.orEmpty() }
  finally { if (ticket == id) busy = false }
 }
 fun choose(entry:SourceHistoryEntry,side:String){if(busy||side !in listOf("before","after")||reading?.entries?.contains(entry)!=true)return;largePreview=null;selected=entry;this.side=side;notice=entry.reason ?: "Preview only. Current unsaved text is retained until explicit Restore to draft."}
 val preview get()=selected?.let{if(side=="before")it.before.text else it.after.text}
 suspend fun restore():Boolean{val held=capture;val value=reading;val entry=selected;val source=preview;val draft=held?.source
  if(busy||held==null||draft==null||value==null||entry==null||source==null||!entry.available||!held.current()||(value.current.kind=="file"&&value.current.readonly!=false)){notice="History or editor is stale or read-only. Current draft retained.";return false};val id=++ticket;val chosen=side;busy=true;selected=null
  try{val body=JSONObject().put("version",1).put("namespace",value.namespace).put("workspace",value.workspace).put("path",value.path).put("id",entry.id).put("fingerprint",entry.fingerprint).put("current_identity",value.identity).put("current_hash",if(value.current.kind=="missing")"missing" else value.current.sha256).put("draft_hash",debugHash(draft)).put("side",chosen)
   val raw=call(held.engine,"POST","/api/source-history/restore-draft",body);check(id==ticket&&showing&&held.current()&&raw.get("version")==1&&raw.get("history_protocol")==1){"History or source changed while checking restoration."};for(key in listOf("namespace","workspace","path","id","fingerprint","current_identity","current_hash","draft_hash","side"))check(raw.getString(key)==body.getString(key)){"Foreign historical draft refused."};check(raw.getString("source")==source&&raw.getString("consequences")=="unknown"&&raw.getString("restore_target")==value.restoreTarget&&raw.get("source_effects")==false){"Historical draft bytes changed or unverified consequences claimed."}
   val plan=ChangePlan("Restore local history to draft",listOf(SourcePatch(held.path,draft,source,listOf(SourceReplacement(0,draft.length,source)))))
   check(held.buffer.applySourceEdits(listOf(NativeSourceEdit(0,draft.length,source)),draft)){"Native source transaction refused. Draft retained."};if(value.current.kind=="missing"){held.buffer.unmaterializedHistoryDraft=true;held.buffer.resourceDeleted=true;held.buffer.saveGuard=null;held.buffer.saveGuardReason="Unmaterialized restored draft. Use guarded Save As to publish to an unused path."};held.w.changes.recordDraftApplication(plan,held.w);notice=raw.getString("notice");close();held.buffer.focusSource?.invoke();return true
  }catch(e:CancellationException){throw e}catch(e:Exception){if(id==ticket)notice=e.message.orEmpty();return false}finally{if(id==ticket)busy=false}
 }
}
@Composable fun SourceHistoryView(w:Workspace){val m=w.sourceHistory;val scope=rememberCoroutineScope();var page by remember{mutableIntStateOf(0)}
 Column(Modifier.padding(12.dp).widthIn(max=600.dp).heightIn(max=640.dp).verticalScroll(rememberScrollState()),verticalArrangement=Arrangement.spacedBy(6.dp)){
  Text("Local source history");if(m.notice.isNotEmpty())Text(m.notice,fontSize=12.sp);m.reading?.let{value->value.notices.forEach{Text(it,fontSize=12.sp)};value.entries.forEach{entry->Text("${java.text.DateFormat.getDateTimeInstance().format(java.util.Date(entry.at))} · ${entry.outcome} · ${entry.id}",fontSize=12.sp);Row{WithDisabledReason(if (m.busy) "An operation is already in progress." else null) { available -> TextButton(modifier=Modifier.semantics{contentDescription="Read before source save ${entry.id} at ${entry.at}"},enabled = available,onClick={m.choose(entry,"before");page=0}){Text("Before save")} };WithDisabledReason(if (m.busy) "An operation is already in progress." else null) { available -> TextButton(modifier=Modifier.semantics{contentDescription="Read after source save ${entry.id} at ${entry.at}"},enabled = available,onClick={m.choose(entry,"after");page=0}){Text("After save")} }}}}
  if(m.selected!=null&&m.preview==null)Text("This historical side is absent. Removing a source requires guarded resource recovery; no empty text was substituted.",fontSize=12.sp)
  m.preview?.let{text->val count=((text.length+7999)/8000).coerceAtLeast(1);val current=page.coerceIn(0,count-1);Text(text.substring(current*8000,((current+1)*8000).coerceAtMost(text.length)),fontSize=12.sp);Row{WithDisabledReason(if (current <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={page=current-1}){Text("Previous text")} };Text("${current+1}/$count");WithDisabledReason(if (current >= count-1) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={page=current+1}){Text("Next text")} }};WithDisabledReason(if (m.busy) "An operation is already in progress." else if (m.selected?.available != true) "This save record has no retained source text." else null) { available -> TextButton(enabled = available,onClick={scope.launch{m.restore()}}){Text("Restore to draft · not saved")} }}
  LargeHistoryControls(m)
  TextButton(onClick={m.close();w.currentBuffer?.focusSource?.invoke()}){Text("Close local history")}
 }
}

@Composable
private fun LargeHistoryControls(model: SourceHistoryModel) {
 val scope = rememberCoroutineScope()
 val listing = model.largeListing
 if (listing == null) {
  if (model.reading?.notices?.any { it.startsWith("Large source material is retained") } == true) {
   TextButton(enabled = !model.busy, onClick = { scope.launch { model.browseLargeHistory() } }) {
    Text("Browse large revisions")
   }
  }
  return
 }
 listing.notices.forEach { Text(it, fontSize = 12.sp) }
 if (listing.entries.isEmpty()) Text("No large revisions on this page.", fontSize = 12.sp)
 for (entry in listing.entries) {
  val timestamp = java.text.DateFormat.getDateTimeInstance().format(java.util.Date(entry.at))
  Text("$timestamp · ${entry.outcome} · ${entry.id}", fontSize = 12.sp)
  Row {
   if (entry.beforeBytes != null) {
    TextButton(enabled = !model.busy, onClick = { scope.launch { model.readLargeMaterial(entry, "before") } }) {
     Text("Before save")
    }
   }
   TextButton(enabled = !model.busy, onClick = { scope.launch { model.readLargeMaterial(entry, "after") } }) {
    Text("After save")
   }
  }
 }
 listing.next?.let { next ->
  TextButton(enabled = !model.busy, onClick = { scope.launch { model.browseLargeHistory(next) } }) {
   Text("More retained revisions")
  }
 }
 model.largePreview?.let { preview ->
  Row {
   TextButton(enabled = !model.busy && preview.offsets.size > 1, onClick = {
    scope.launch { model.readLargeMaterial(preview.entry, preview.side, preview.offsets.dropLast(1)) }
   }) { Text("Previous text") }
   TextButton(enabled = !model.busy && preview.next != null, onClick = {
    preview.next?.let { next -> scope.launch { model.readLargeMaterial(preview.entry, preview.side, preview.offsets + next) } }
   }) { Text("Next text") }
  }
  Text(preview.text, fontSize = 12.sp)
 }
}
