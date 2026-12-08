<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Share Android language transport across source buffers

For maintainers changing workspace services independently of the editor renderer.

Language knowledge belongs to source buffers, while wire lifetime belongs to the workspace. One shared connection owns request IDs, pending replies, document snapshots and reconnection replay. Notifications route by source URI; capability announcements fan out. Each URI has one source session in a workspace; views borrow it. Detaching a source cancels only its requests and closes its document. Duplicate sessions cannot overwrite the held source or borrow another owner's request authority. A failed connection invalidates every subscriber before replies resume, retaining readable source. The next read may reconnect and replay all held full-text documents. This ordinary transport object can be replaced without rewriting editor widgets.

Every shared transport map, request ID and epoch is admitted through one short monitor. Socket sends only enqueue into OkHttp; no coroutine waits under that monitor. Deferred completions, subscriber callbacks and socket retirement execute afterward. Subscriber failure notifications precede pending-reply completion, including synchronous continuation resumption. Failure delivery temporarily blocks reconnection, so a new wire cannot publish replies before old subscribers are invalidated. Cancellation cleanup re-enters the same monitor instead of racing teardown iteration. Callback exceptions are reported after the remaining notifications drain rather than hiding a collection race.

<ui:copy id="simple-android-language-connection">
package com.hickorydocs.simple
import kotlinx.coroutines.*
import okhttp3.*
import okio.ByteString
import okio.ByteString.Companion.toByteString
import org.json.JSONObject
import org.json.JSONArray
import java.util.UUID
class NativeLanguageConnection(private val engine:Engine,private val scope:CoroutineScope,private val openSocket:(Request,WebSocketListener)->WebSocket={request,listener->client.newWebSocket(request,listener)}) {
 private data class Subscriber(val uri:String,val receive:(JSONObject)->Unit,val failed:(Throwable)->Unit)
 private data class Document(val text:String,val version:Int)
 private data class Pending(val owner:UUID,val reply:CompletableDeferred<Any>)
 private class Effects {
  val actions=mutableListOf<()->Unit>();val failures=linkedMapOf<UUID,Pair<Subscriber,Throwable>>();val finish=mutableListOf<()->Unit>()
  fun deliver(){var error:Throwable?=null;fun perform(action:()->Unit){try{action()}catch(cause:Throwable){if(error==null)error=cause else if(error!==cause)error!!.addSuppressed(cause)}};for((subscriber,cause)in failures.values)perform{subscriber.failed(cause)};for(action in actions)perform(action);for(action in finish)perform(action);error?.let{throw it}}
 }
 private val gate=Any();private var activeEffects:Effects?=null
 private val subscribers=linkedMapOf<UUID,Subscriber>();private val documents=linkedMapOf<String,Document>();private val pending=mutableMapOf<Int,Pending>()
 private var nextID=1;private var epoch=0L;private var retryAfter:Long?=null;private var invalidating=false;private var socket:WebSocket?=null
 private fun <T> state(block:(Effects)->T):T {if(Thread.holdsLock(gate))return block(checkNotNull(activeEffects));val effects=Effects();var failure:Throwable?=null;try{return synchronized(gate){activeEffects=effects;try{block(effects)}finally{activeEffects=null}}}catch(error:Throwable){failure=error;throw error}finally{try{effects.deliver()}catch(error:Throwable){if(failure==null)throw error else if(failure!==error)failure.addSuppressed(error)}}}
 val active get()=synchronized(gate){socket!=null}
 fun attach(uri:String,source:String,version:Int,receive:(JSONObject)->Unit,failed:(Throwable)->Unit):UUID=state{effects->
  val token=UUID.randomUUID();val subscriber=Subscriber(uri,receive,failed)
  if(documents.containsKey(uri)){effects.failures[token]=subscriber to IllegalStateException("Reuse the workspace language session for this source: $uri");return@state token}
  subscribers[token]=subscriber;documents[uri]=Document(source,version)
  try{if(!startLocked(effects))sendDocumentLocked(uri,false,effects)}catch(error:Throwable){effects.failures.putIfAbsent(token,subscriber to error)};token
 }
 fun detach(token:UUID):Unit=state{effects->
  val entry=subscribers.remove(token) ?: return@state
  val abandoned=pending.filterValues{it.owner==token};for((id,request)in abandoned){pending.remove(id);effects.actions.add{request.reply.cancel()}}
  documents.remove(entry.uri)
  if(socket!=null)try{sendLocked(JSONObject().put("jsonrpc","2.0").put("method","textDocument/didClose").put("params",JSONObject().put("textDocument",JSONObject().put("uri",entry.uri))),effects)}catch(_:IllegalStateException){/* sendLocked already retired the failed wire and scheduled every remaining owner. */}
  if(subscribers.isEmpty())closeLocked(effects)
 }
 fun change(owner:UUID,source:String,version:Int):Unit=state{effects->
  val subscriber=subscribers[owner] ?: return@state
  if(subscriber.uri !in documents)return@state;documents[subscriber.uri]=Document(source,version)
  try{if(!startLocked(effects))sendDocumentLocked(subscriber.uri,true,effects)}catch(error:Throwable){effects.failures.putIfAbsent(owner,subscriber to error)}
 }
 suspend fun request(method:String,params:JSONObject,owner:UUID):Any {
  val context=currentCoroutineContext()
  val (id,answer)=state{effects->
   context.ensureActive();val subscriber=subscribers[owner] ?: error("Language source is closed. Retry language services.")
   params.optJSONObject("textDocument")?.let{check(it.opt("uri") is String&&it.getString("uri")==subscriber.uri){"Language request source identity changed."}}
   startLocked(effects);check(nextID<Int.MAX_VALUE){"Language request capacity exhausted. Reopen language services."}
   val id=nextID++;val answer=CompletableDeferred<Any>();pending[id]=Pending(owner,answer)
   try{sendLocked(JSONObject().put("jsonrpc","2.0").put("id",id).put("method",method).put("params",params),effects)}catch(error:Throwable){pending.remove(id);effects.actions.add{answer.completeExceptionally(error)};throw error};id to answer
  }
  try{return withTimeout(12000){answer.await()}}finally{state{pending.remove(id)}}
 }
 fun close()=state{effects->closeLocked(effects)}
 private fun closeLocked(effects:Effects){
  epoch++;val old=socket;socket=null;retryAfter=null;invalidating=false
  for(request in pending.values)effects.actions.add{request.reply.cancel()};pending.clear()
  for((id,subscriber)in subscribers)effects.failures[id]=subscriber to CancellationException("Language connection closed");subscribers.clear();documents.clear()
  if(old!=null)effects.actions.add{old.close(1000,"closed");Unit}
 }
 private fun incoming(action:()->Unit){scope.launch(Dispatchers.Default){withContext(scope.coroutineContext.minusKey(Job)){action()}}}
 private fun startLocked(effects:Effects):Boolean {
  if(socket!=null)return false
  check(!invalidating){"Language connection invalidation is still being delivered. Retry language services shortly."}
  check(retryAfter?.let{System.nanoTime()-it>=0} ?: true){"Language connection unavailable. Retry language services shortly."}
  val current=++epoch
  try{val created=openSocket(Request.Builder().url(engine.debugURL).build(),object:WebSocketListener(){
   override fun onMessage(webSocket:WebSocket,bytes:ByteString){val raw=bytes.toByteArray();if(raw.size<2||raw[0]!=2.toByte())return;val message=runCatching{JSONObject(raw.copyOfRange(1,raw.size).toString(Charsets.UTF_8))}.getOrNull() ?: return;incoming{receive(current,message)}}
   override fun onFailure(webSocket:WebSocket,t:Throwable,response:Response?){incoming{fail(current,t)}}
   override fun onClosing(webSocket:WebSocket,code:Int,reason:String){incoming{state{effects->if(epoch==current){effects.actions.add{webSocket.close(code,reason);Unit};failLocked(IllegalStateException("Language connection closing: $reason"),effects)}}}}
   override fun onClosed(webSocket:WebSocket,code:Int,reason:String){incoming{fail(current,IllegalStateException("Language connection closed: $reason"))}}
  });if(epoch!=current){effects.actions.add{created.cancel()};throw IllegalStateException("Language connection retired during opening.")};socket=created;for(uri in documents.keys.sorted())sendDocumentLocked(uri,false,effects)}catch(error:Throwable){if(epoch==current)failLocked(error,effects);throw error};return true
 }
 private fun sendDocumentLocked(uri:String,change:Boolean,effects:Effects){val document=documents[uri] ?: return;val params=JSONObject().put("textDocument",JSONObject().put("uri",uri).put("version",document.version));if(change)params.put("contentChanges",JSONArray().put(JSONObject().put("text",document.text)))else params.getJSONObject("textDocument").put("languageId","hick").put("text",document.text);sendLocked(JSONObject().put("jsonrpc","2.0").put("method",if(change)"textDocument/didChange" else "textDocument/didOpen").put("params",params),effects)}
 private fun sendLocked(message:JSONObject,effects:Effects){val wire=socket ?: error("Language connection is closed. Retry language services.");if(!wire.send((byteArrayOf(2)+message.toString().toByteArray(Charsets.UTF_8)).toByteString())){val error=IllegalStateException("Language connection is closed. Retry language services.");failLocked(error,effects);throw error}}
 private fun receive(current:Long,message:JSONObject)=state{effects->
  if(epoch!=current)return@state
  if(message.has("id")&&!message.has("method")){val id=message.opt("id") as? Int ?: return@state;val request=pending.remove(id) ?: return@state;if(request.owner !in subscribers){effects.actions.add{request.reply.cancel()};return@state};if(message.has("error")){val error=IllegalStateException(message.optJSONObject("error")?.optString("message") ?: "Language request refused");effects.actions.add{request.reply.completeExceptionally(error)}}else{val result=message.opt("result") ?: JSONObject.NULL;effects.actions.add{request.reply.complete(result)}};return@state}
  if(message.has("id")&&message.has("method")){val response=JSONObject().put("jsonrpc","2.0").put("id",message.get("id"));if(message.optString("method")=="workspace/applyEdit")response.put("result",JSONObject().put("applied",false).put("failureReason","A source preview is required."))else response.put("error",JSONObject().put("code",-32601).put("message","Client method unavailable"));sendLocked(response,effects);return@state}
  val target=if(message.optString("method")=="textDocument/publishDiagnostics")message.optJSONObject("params")?.optString("uri") else null
  for((id,listener)in subscribers)if(target==null||target==listener.uri)effects.actions.add{val valid=synchronized(gate){epoch==current&&subscribers[id]===listener};if(valid)listener.receive(message)}
 }
 private fun fail(current:Long,error:Throwable):Unit=state{effects->if(epoch==current)failLocked(error,effects)}
 private fun failLocked(error:Throwable,effects:Effects){
  val retired=++epoch;val old=socket;socket=null;retryAfter=System.nanoTime()+1_000_000_000L;invalidating=true
  for(request in pending.values)effects.actions.add{request.reply.completeExceptionally(error)};pending.clear()
  for((id,subscriber)in subscribers)effects.failures[id]=subscriber to error
  if(old!=null)effects.actions.add{old.cancel()}
  effects.finish.add{synchronized(gate){if(epoch==retired)invalidating=false}}
 }
 companion object{private val client=OkHttpClient.Builder().retryOnConnectionFailure(false).build()}
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/LanguageConnection.kt"><ui:paste select="#simple-android-language-connection"/></ui:file>
## Reproduce teardown races without relying on scheduler luck

The fake socket is an enqueue-only boundary around the real connection. A coordinated start races already-pending requests with close, responses and cancellation across 24 generations. Independent owners attach/change/detach concurrently; stale wire epochs cannot deliver into a replacement source. A synchronous factory retirement and a throwing subscriber prove that callbacks run after admission releases, remaining listeners drain, and reconnect invalidation is released even on failure. The existing real WebSocket fixture and the five-case TypeScript host flow remain separate usable-path acceptance.

A held dependency reply exercises the same wire through Go to Definition. The test matches the origin and provider target on the follow-up, then moves the cursor before a second reply to prove that the old preview cannot appear.

The inlay witness holds a source-bound reply while the draft changes, then
sends the current reply and releases the old one. It also checks the exact
requested viewport range and the handling of multipart labels and invalid
UTF-16 positions.
The outline witness repeats the out-of-order delivery and keeps only the
current document's structural symbols. The installed Python fixture checks
both features on the same draft before and after an unsaved insertion.
The diagnostic witness keeps a proven mark through an unbound report and
retires it after a source edit. It checks version ordering, stale hash
evidence and ranges at Unicode boundaries on the shared language wire.
The hover witness requests a pointer position while the caret is elsewhere,
then moves the caret and rejects the older reply after the new one arrives.

<ui:copy id="android-language-connection-concurrency-tests">
package com.hickorydocs.simple
import org.junit.Test
import org.junit.Assert.*
import kotlinx.coroutines.*
import okhttp3.*
import okio.ByteString
import okio.ByteString.Companion.toByteString
import org.json.JSONObject
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
class LanguageConnectionConcurrencyTest {
 private class Wire(val listener:WebSocketListener,val auto:Boolean=false):WebSocket {
  val messages=LinkedBlockingQueue<JSONObject>();val accepting=AtomicBoolean(true);val closed=AtomicInteger();val cancelled=AtomicInteger()
  override fun request()=Request.Builder().url("http://127.0.0.1:1/debug").build()
  override fun queueSize()=0L
  override fun send(text:String)=false
  override fun send(bytes:ByteString):Boolean {if(!accepting.get())return false;val raw=bytes.toByteArray();val message=JSONObject(raw.copyOfRange(1,raw.size).toString(Charsets.UTF_8));messages.add(message);if(auto&&message.has("id"))reply(message.getInt("id"));return true}
  override fun close(code:Int,reason:String?):Boolean{closed.incrementAndGet();return true}
  override fun cancel(){cancelled.incrementAndGet()}
  fun reply(id:Int,result:Any=JSONObject().put("ok",true)){listener.onMessage(this,(byteArrayOf(2)+JSONObject().put("jsonrpc","2.0").put("id",id).put("result",result).toString().toByteArray()).toByteString())}
  fun diagnostics(uri:String){listener.onMessage(this,(byteArrayOf(2)+JSONObject().put("jsonrpc","2.0").put("method","textDocument/publishDiagnostics").put("params",JSONObject().put("uri",uri)).toString().toByteArray()).toByteString())}
  fun publishDiagnostics(params:JSONObject) {
   val message=JSONObject().put("jsonrpc","2.0").put("method","textDocument/publishDiagnostics").put("params",params)
   listener.onMessage(this,(byteArrayOf(2)+message.toString().toByteArray()).toByteString())
  }
  fun readingCapabilities(){
   val params=JSONObject().put("capabilities",JSONObject().put("inlayHintProvider",true).put("documentSymbolProvider",true))
   val message=JSONObject().put("jsonrpc","2.0").put("method","hick/serverCapabilities").put("params",params)
   listener.onMessage(this,(byteArrayOf(2)+message.toString().toByteArray()).toByteString())
  }
 }
 private fun params(uri:String)=JSONObject().put("textDocument",JSONObject().put("uri",uri))
 private suspend fun until(message:String,test:()->Boolean){withTimeout(5000){while(!test())delay(2)};assertTrue(message,test())}
 @Test(timeout=15000) fun inlayRepliesAreBoundToTheCurrentSourceAndVisibleRows()=runBlocking {
  val engine=Engine("http://127.0.0.1:1")
  lateinit var wire:Wire
  val connection=NativeLanguageConnection(engine,this){_,listener->Wire(listener).also{wire=it}}
  val source="🙂x\r\nother\n"
  val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
  val language=NativeLanguage(engine,buffer,this,connection)
  buffer.language=language
  fun hint(row:Int,column:Int,label:Any)=JSONObject().put("position",JSONObject().put("line",row).put("character",column)).put("label",label)
  suspend fun next():JSONObject {
   until("Inlay request was not sent"){wire.messages.any{it.optString("method")=="textDocument/inlayHint"}}
   return wire.messages.first{it.optString("method")=="textDocument/inlayHint"}.also{wire.messages.remove(it)}
  }
  try {
   language.start()
   wire.readingCapabilities()
   until("Inlay capability was not delivered"){language.supportsInlineHints}
   val first=async{language.readVisibleInlays(source,buffer.sourceRevision,language.caretProviderVersion,nativeLanguageLineStarts(source),0..0)}
   val held=next()
   val range=held.getJSONObject("params").getJSONObject("range")
   assertEquals(0,range.getJSONObject("start").getInt("line"))
   assertEquals(3,range.getJSONObject("end").getInt("character"))
   buffer.state.edit { replace(0,0,"# draft\n") }
   buffer.advanceSourceRevision()
   val draft=buffer.text
   val second=async{language.readVisibleInlays(draft,buffer.sourceRevision,language.caretProviderVersion,nativeLanguageLineStarts(draft),1..1)}
   val current=next()
   val parts=org.json.JSONArray().put(JSONObject().put("value",": ")).put(JSONObject().put("value","Book"))
   wire.reply(current.getInt("id"),org.json.JSONArray().put(hint(1,3,"amount=")).put(hint(1,1,"invalid"))
    .put(hint(1,2,parts)).put(hint(2,0,"off-screen")))
   assertEquals(mapOf(1 to ": Book  amount="),second.await())
   wire.reply(held.getInt("id"),org.json.JSONArray().put(hint(0,3,"old")))
   assertTrue(first.await().isEmpty())
   assertEquals("# draft\n"+source,buffer.text)
   assertEquals(source,buffer.base)
  } finally {
   language.close()
   connection.close()
  }
 }
 @Test(timeout=15000) fun minimapLandmarksRejectAnOlderSourceReply()=runBlocking {
  val engine=Engine("http://127.0.0.1:1")
  lateinit var wire:Wire
  val connection=NativeLanguageConnection(engine,this){_,listener->Wire(listener).also{wire=it}}
  val source="def title():\n    pass\n"
  val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
  val language=NativeLanguage(engine,buffer,this,connection)
  buffer.language=language
  suspend fun next():JSONObject {
   val method="textDocument/documentSymbol"
   until("Outline request was not sent"){wire.messages.any{it.optString("method")==method}}
   return wire.messages.first{it.optString("method")==method}.also{wire.messages.remove(it)}
  }
  fun symbol(name:String,line:Int,column:Int,kind:Int,uri:String?=null):JSONObject {
   val start=JSONObject().put("line",line).put("character",column)
   return JSONObject().put("name",name).put("kind",kind)
    .put("selectionRange",JSONObject().put("start",start).put("end",start))
    .apply { if(uri!=null) put("uri",uri) }
  }
  try {
   language.start()
   wire.readingCapabilities()
   until("Outline capability was not delivered"){language.supportsMinimapLandmarks}
   val first=async{language.readMinimapLandmarks(source,buffer.sourceRevision,language.caretProviderVersion)}
   val held=next()
   buffer.state.edit { replace(0,0,"# draft\n");selection=androidx.compose.ui.text.TextRange(8) }
   buffer.advanceSourceRevision()
   val draft=buffer.text
   val second=async{language.readMinimapLandmarks(draft,buffer.sourceRevision,language.caretProviderVersion)}
   val current=next()
   wire.reply(current.getInt("id"),org.json.JSONArray()
    .put(symbol("title",1,4,12)).put(symbol("foreign",0,0,12,"hick:///other.py"))
    .put(symbol("invalid",1,100,12)).put(symbol("value",0,0,13)))
   assertEquals(listOf(SemanticLocation("hick:///a.py",1,4,"title",12)),second.await())
   wire.reply(held.getInt("id"),org.json.JSONArray().put(symbol("title",0,4,12)))
   assertTrue(first.await().isEmpty())
   assertEquals(androidx.compose.ui.text.TextRange(8),buffer.state.selection)
   assertEquals(source,buffer.base)
  } finally {
   language.close()
   connection.close()
  }
 }
 @Test(timeout=15000) fun diagnosticMarksKeepOnlyPositionsProvenForTheCurrentDraft()=runBlocking {
  val engine=Engine("http://127.0.0.1:1")
  lateinit var wire:Wire
  val connection=NativeLanguageConnection(engine,this){_,listener->Wire(listener).also{wire=it}}
  val source="cost = \"wrong\"\r\n"
  val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
  val language=NativeLanguage(engine,buffer,this,connection)
  buffer.language=language
  fun diagnostic(message:String,line:Int,from:Int,to:Int):JSONObject =
   JSONObject().put("message",message).put("severity",1).put("range",JSONObject()
    .put("start",JSONObject().put("line",line).put("character",from))
    .put("end",JSONObject().put("line",line).put("character",to)))
  fun report(version:Int?,vararg items:JSONObject) {
   val params=JSONObject().put("uri","hick:///a.py").put("diagnostics",org.json.JSONArray(items.toList()))
   if(version!=null) params.put("version",version)
   wire.publishDiagnostics(params)
  }
  try {
   language.start()
   report(1,diagnostic("current",0,7,14))
   until("The current range was not admitted"){language.diagnosticMarks==listOf(NativeDiagnosticMark(7,14,1))}
   report(null,diagnostic("unbound text",0,0,4))
   until("Unbound text was not available"){language.diagnostics.singleOrNull()?.message=="unbound text"}
   assertEquals(listOf(NativeDiagnosticMark(7,14,1)),language.diagnosticMarks)
   assertNull(language.diagnostics.single().from)

   val prefix="# 🐝\n"
   buffer.state.edit { replace(0,0,prefix);selection=androidx.compose.ui.text.TextRange(prefix.length) }
   buffer.advanceSourceRevision()
   assertTrue(language.diagnosticMarks.isEmpty())
   report(1,diagnostic("old while draft is unsent",0,0,1))
   val staleProof=JSONObject().put("hickory",JSONObject().put("source_hash","sha256:"+("0".repeat(64))))
   report(1,diagnostic("stale proof",0,0,1).put("data",staleProof),diagnostic("unbound version",0,0,1))
   until("The mixed report did not decode"){language.diagnostics.size==2&&language.diagnosticSource==buffer.text}
   assertTrue(language.diagnosticMarks.isEmpty())
   until("The draft was not synchronized"){wire.messages.any{it.optString("method")=="textDocument/didChange"}}
   report(2,diagnostic("inside emoji",0,3,4),diagnostic("inside CRLF",1,15,15),diagnostic("current draft",1,7,14))
   val shifted=NativeDiagnosticMark(prefix.length+7,prefix.length+14,1)
   until("The shifted error was not admitted"){language.diagnosticMarks==listOf(shifted)}
   assertTrue(language.diagnostics.filter{it.message!="current draft"}.all{it.from==null})
   report(2)
   until("The versioned empty report did not clear the underline"){language.diagnosticMarks.isEmpty()}
   assertEquals(androidx.compose.ui.text.TextRange(prefix.length),buffer.state.selection)
   assertEquals(source,buffer.base)
  } finally {
   language.close()
   connection.close()
  }
 }
 @Test(timeout=15000) fun symbolDocumentationUsesItsRequestedPositionAndRejectsAnOlderCaretReply()=runBlocking {
  val engine=Engine("http://127.0.0.1:1")
  lateinit var wire:Wire
  val connection=NativeLanguageConnection(engine,this){_,listener->Wire(listener).also{wire=it}}
  val source="outer = inner()\n"
  val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
  val language=NativeLanguage(engine,buffer,this,connection)
  buffer.language=language
  suspend fun next():JSONObject {
   val method="textDocument/hover"
   until("Hover request was not sent"){wire.messages.any{it.optString("method")==method}}
   return wire.messages.first{it.optString("method")==method}.also{wire.messages.remove(it)}
  }
  fun column(request:JSONObject)=request.getJSONObject("params").getJSONObject("position").getInt("character")
  fun reply(request:JSONObject,text:String)=wire.reply(request.getInt("id"),
   JSONObject().put("contents",JSONObject().put("kind","plaintext").put("value",text)))
  try {
   language.start()
   val inner=source.indexOf("inner")
   val before=buffer.state.selection
   val pointer=async{language.readSymbolDocumentation(source,inner)}
   val pointerRequest=next()
   assertEquals(inner,column(pointerRequest))
   reply(pointerRequest,"Inner documentation")
   assertEquals("Inner documentation",pointer.await())
   assertEquals(before,buffer.state.selection)

   val outer=async{language.readSymbolDocumentation(source,0)}
   val older=next()
   assertEquals(0,column(older))
   val selection=androidx.compose.ui.text.TextRange(inner)
   buffer.state.edit{this.selection=selection}
   buffer.advanceSourceRevision()
   val caret=async{language.readSymbolDocumentation(source,inner)}
   val current=next()
   assertEquals(inner,column(current))
   reply(current,"Inner documentation")
   assertEquals("Inner documentation",caret.await())
   reply(older,"Outer documentation")
   assertNull(outer.await())
   assertEquals(selection,buffer.state.selection)
   assertEquals(source,buffer.text)
  } finally {
   language.close()
   connection.close()
  }
 }
 @Test(timeout=15000) fun installedPythonProviderReturnsHintsAndLandmarksForTheLiveAndroidDraft()=runBlocking {
  val origin=System.getenv("HICKORY_ANDROID_INLAY_ORIGIN")
  org.junit.Assume.assumeTrue("Run --android-inline-reading-only",origin!=null)
  val engine=Engine(checkNotNull(origin))
  val file=engine.files().second.single{it.path=="inline_reading.py"}
  val loaded=engine.file(file)
  val buffer=DocumentBuffer(file,loaded)
  val language=NativeLanguage(engine,buffer,this)
  buffer.language=language
  suspend fun read(rows:IntRange,argumentLine:Int):Map<Int,String> {
   until("The Python provider has no inline hints"){language.supportsInlineHints}
   return withTimeout(5000){
    var result:Map<Int,String>
    do {
     val source=buffer.text
     result=language.readVisibleInlays(source,buffer.sourceRevision,language.caretProviderVersion,nativeLanguageLineStarts(source),rows)
     if(result[argumentLine]?.contains("amount=")!=true)delay(90)
    } while(result[argumentLine]?.contains("amount=")!=true)
    result
   }
  }
  try {
   language.start()
   val initial=read(5..6,6)
   assertEquals(": Book",initial[5])
   assertEquals(setOf(5,6),initial.keys)
   assertEquals(listOf(0 to "Book",2 to "checkout",72 to "tail"),
    language.readMinimapLandmarks(buffer.text,buffer.sourceRevision,language.caretProviderVersion).map{it.line to it.name})
   val errorOffset=loaded.content.indexOf("\"wrong\"")
   val error=NativeDiagnosticMark(errorOffset,errorOffset+7,1)
   until("Basedpyright did not mark the error"){error in language.diagnosticMarks}
   val book=buffer.text.indexOf("book =")
   val originalCaret=buffer.state.selection
   assertTrue(language.readSymbolDocumentation(buffer.text,book)?.contains("book: Book")==true)
   assertEquals(originalCaret,buffer.state.selection)
   buffer.state.edit { replace(0,0,"# draft\n");selection=androidx.compose.ui.text.TextRange(8) }
   buffer.advanceSourceRevision()
   assertTrue(language.diagnosticMarks.isEmpty())
   val shifted=read(6..7,7)
   assertEquals(": Book",shifted[6])
   assertEquals(setOf(6,7),shifted.keys)
   assertEquals(listOf(1 to "Book",3 to "checkout",73 to "tail"),
    language.readMinimapLandmarks(buffer.text,buffer.sourceRevision,language.caretProviderVersion).map{it.line to it.name})
   val shiftedError=NativeDiagnosticMark(error.from+8,error.to+8,1)
   until("Basedpyright did not move the error"){shiftedError in language.diagnosticMarks}
   assertFalse(error in language.diagnosticMarks)
   assertTrue(language.readSymbolDocumentation(buffer.text,book+8)?.contains("book: Book")==true)
   assertEquals(androidx.compose.ui.text.TextRange(8),buffer.state.selection)
   assertEquals(loaded.content,engine.file(file).content)
  } finally {
   language.close()
   buffer.language=null
  }
 }
 @Test(timeout=15000) fun dependencyDefinitionReadingKeepsTheOriginAndRejectsALateReply()=runBlocking {
  val engine = Engine("http://127.0.0.1:1")
  lateinit var wire: Wire
  val connection = NativeLanguageConnection(engine, this) { _, listener -> Wire(listener).also { wire = it } }
  val buffer = DocumentBuffer(FileNode("a.md", "a.md", false, emptyList(), null, null), FileText("Console", "base"))
  val language = NativeLanguage(engine, buffer, this, connection)
  val target = "provider:/library/Console"
  val position = JSONObject().put("line", 0).put("character", 0)
  val range = JSONObject().put("start", position).put("end", position)
  val definition = JSONObject().put("uri", target).put("range", range)
  val definitionStart = JSONObject().put("line", 1).put("character", 13)
  val reading = JSONObject().put("title", "Console").put("source", "// library\npublic class Console {}")
   .put("range", JSONObject().put("start", definitionStart).put("end", definitionStart))
  suspend fun next(method: String): JSONObject {
   until("Expected " + method) { wire.messages.any { it.optString("method") == method } }
   return wire.messages.first { it.optString("method") == method }.also { wire.messages.remove(it) }
  }
  try {
   language.start()
   buffer.state.edit { selection = androidx.compose.ui.text.TextRange.Zero }
   val query = async { language.navigate(SemanticQuery.Definition) }
   val lookup = next("textDocument/definition")
   wire.reply(lookup.getInt("id"), definition)
   val read = next("hick/definitionReading")
   assertEquals(target, read.getJSONObject("params").getString("targetUri"))
   assertEquals(lookup.getJSONObject("params").getJSONObject("textDocument").toString(),
    read.getJSONObject("params").getJSONObject("textDocument").toString())
   assertEquals(lookup.getJSONObject("params").getJSONObject("position").toString(),
    read.getJSONObject("params").getJSONObject("position").toString())
   wire.reply(read.getInt("id"), reading)
   query.await()
   assertEquals(
    NativeDependencyReading("Console", listOf("// library", "public class Console {}"), 1),
    language.currentDependencyReading
   )
   val lateQuery = async { language.navigate(SemanticQuery.Definition) }
   wire.reply(next("textDocument/definition").getInt("id"), definition)
   val lateRead = next("hick/definitionReading")
   buffer.state.edit { selection = androidx.compose.ui.text.TextRange(1) }
   wire.reply(lateRead.getInt("id"), reading)
   lateQuery.await()
   assertNull(language.currentDependencyReading)
   assertEquals("Console", buffer.text)
  } finally {
   language.close()
   connection.close()
  }
 }
 @Test(timeout=60000) fun closeResponseCancellationAndFinallyCleanupShareOneStateAdmission()=runBlocking {
  repeat(24){
   val errors=CopyOnWriteArrayList<Throwable>();val scope=CoroutineScope(SupervisorJob()+Dispatchers.Default+CoroutineExceptionHandler{_,error->errors.add(error)});val wires=CopyOnWriteArrayList<Wire>();val failed=AtomicInteger();val connection=NativeLanguageConnection(Engine("http://127.0.0.1:1"),scope){_,listener->Wire(listener).also{wires.add(it)}}
   try{val uri="hick:///a.py";val owner=connection.attach(uri,"original",1,{},{failed.incrementAndGet()});val wire=wires.single();val jobs=(0 until 64).map{scope.async{runCatching{connection.request("fixture/block",params(uri),owner)}}};until("Every request must be admitted before teardown"){wire.messages.count{it.has("id")}==64};val ids=wire.messages.filter{it.has("id")}.map{it.getInt("id")};assertEquals(64,ids.toSet().size)
    val start=CompletableDeferred<Unit>();val close=scope.async{start.await();connection.close()};val replies=scope.async{start.await();ids.forEach { wire.reply(it) }};val cancellations=scope.async{start.await();jobs.filterIndexed{index,_->index%2==0}.forEach{it.cancel()}};start.complete(Unit);awaitAll(close,replies,cancellations);jobs.forEach{runCatching{it.await()}};assertTrue(jobs.all{it.isCompleted});assertFalse(connection.active);assertEquals(1,failed.get());assertTrue(errors.toString(),errors.isEmpty());assertTrue(runCatching{connection.request("fixture/late",params(uri),owner)}.isFailure)
   }finally{connection.close();scope.cancel()}
  }
 }
 @Test(timeout=15000) fun failureInvalidatesOwnersBeforePendingContinuationsResume()=runBlocking {
  val errors=CopyOnWriteArrayList<Throwable>();val scope=CoroutineScope(SupervisorJob()+Dispatchers.Default+CoroutineExceptionHandler{_,error->errors.add(error)});val wires=CopyOnWriteArrayList<Wire>();val connection=NativeLanguageConnection(Engine("http://127.0.0.1:1"),scope){_,listener->Wire(listener).also{wires.add(it)}};val intent=AtomicInteger();val observed=AtomicInteger(-1);val held=java.util.concurrent.atomic.AtomicReference<Deferred<Result<Any>>?>()
  try{val uri="hick:///a.py";val owner=connection.attach(uri,"source",1,{},{if(it.message=="owned ordering failure"){assertFalse("A pending continuation resumed before owner invalidation",held.get()?.isCompleted ?: false);intent.incrementAndGet()}});val query=scope.async(Dispatchers.Unconfined){val result=runCatching{connection.request("fixture/hold",params(uri),owner)};observed.set(intent.get());result};held.set(query);val wire=wires.single();until("Request not pending"){wire.messages.any{it.has("id")}};wire.listener.onFailure(wire,IllegalStateException("owned ordering failure"),null);assertTrue(query.await().isFailure);assertEquals(1,observed.get());until("Failure callbacks did not finish"){!connection.active};assertTrue(errors.toString(),errors.isEmpty())
  }finally{connection.close();scope.cancel()}
 }
 @Test(timeout=30000) fun concurrentSourceOwnersCannotOverwriteDetachOrReuseAnotherSource()=runBlocking {
  val errors=CopyOnWriteArrayList<Throwable>();val scope=CoroutineScope(SupervisorJob()+Dispatchers.Default+CoroutineExceptionHandler{_,error->errors.add(error)});val wires=CopyOnWriteArrayList<Wire>();val connection=NativeLanguageConnection(Engine("http://127.0.0.1:1"),scope){_,listener->Wire(listener,true).also{wires.add(it)}}
  try{val anchor=connection.attach("hick:///anchor.py","anchor",1,{},{})
   (0 until 128).map{index->scope.async{val uri="hick:///source$index.py";val owner=connection.attach(uri,"$index",1,{},{});connection.change(owner,"new$index",2);assertTrue(runCatching{connection.request("fixture/wrong",params("hick:///foreign.py"),owner)}.isFailure);val query=async{runCatching{connection.request("fixture/fast",params(uri),owner)}};yield();connection.detach(owner);query.await();assertTrue(runCatching{connection.request("fixture/late",params(uri),owner)}.isFailure)}}.awaitAll()
   assertTrue(connection.active);assertTrue((connection.request("fixture/fast",params("hick:///anchor.py"),anchor) as JSONObject).getBoolean("ok"));val ids=wires.flatMap{it.messages.filter{row->row.has("id")}.map{row->row.getInt("id")}};assertEquals(ids.size,ids.toSet().size);assertTrue(errors.toString(),errors.isEmpty())
  }finally{connection.close();scope.cancel()}
 }
 @Test(timeout=15000) fun fastFactoryRetirementCannotPublishItsOldWireAndCallbacksRunOutsideTheMonitor()=runBlocking {
  val scope=CoroutineScope(SupervisorJob()+Dispatchers.Unconfined);lateinit var connection:NativeLanguageConnection;val wires=CopyOnWriteArrayList<Wire>();val failed=AtomicInteger()
  connection=NativeLanguageConnection(Engine("http://127.0.0.1:1"),scope){_,listener->connection.close();Wire(listener).also{wires.add(it)}}
  try{val owner=connection.attach("hick:///a.py","text",1,{},{failed.incrementAndGet();assertFalse(CompletableFuture.supplyAsync{connection.active}.get(2,TimeUnit.SECONDS))});assertFalse(connection.active);assertEquals(1,failed.get());assertEquals(1,wires.single().cancelled.get());assertTrue(runCatching{connection.request("fixture/late",params("hick:///a.py"),owner)}.isFailure)}finally{connection.close();scope.cancel()}
 }
 @Test(timeout=20000) fun staleEpochRepliesAndDiagnosticsCannotReachReattachedSource()=runBlocking {
  val scope=CoroutineScope(SupervisorJob()+Dispatchers.Default);val wires=CopyOnWriteArrayList<Wire>();val connection=NativeLanguageConnection(Engine("http://127.0.0.1:1"),scope){_,listener->Wire(listener).also{wires.add(it)}}
  try{val uri="hick:///a.py";connection.attach(uri,"old",1,{},{});val old=wires.single();connection.close();val notifications=AtomicInteger();val owner=connection.attach(uri,"new",1,{notifications.incrementAndGet()},{});val wire=wires.last();val query=scope.async{connection.request("fixture/hold",params(uri),owner)};until("Current request not queued"){wire.messages.any{it.has("id")}};val id=wire.messages.first{it.has("id")}.getInt("id");old.reply(id);old.diagnostics(uri);delay(50);assertFalse(query.isCompleted);assertEquals(0,notifications.get());wire.reply(id);assertTrue((query.await() as JSONObject).getBoolean("ok"));wire.diagnostics(uri);until("Current diagnostics not delivered"){notifications.get()==1}
  }finally{connection.close();scope.cancel()}
 }
 @Test(timeout=20000) fun throwingFailureListenerCannotStrandPendingRepliesOrReconnectionInvalidation()=runBlocking {
  val errors=CopyOnWriteArrayList<Throwable>();val scope=CoroutineScope(SupervisorJob()+Dispatchers.Default+CoroutineExceptionHandler{_,error->errors.add(error)});val wires=CopyOnWriteArrayList<Wire>();val connection=NativeLanguageConnection(Engine("http://127.0.0.1:1"),scope){_,listener->Wire(listener).also{wires.add(it)}};val failed=AtomicInteger()
  try{val a=connection.attach("hick:///a.py","a",1,{},{if(it.message=="owned wire failure")throw IllegalStateException("owned listener failure")});val b=connection.attach("hick:///b.py","b",1,{},{failed.incrementAndGet()});val qa=scope.async{runCatching{connection.request("fixture/hold",params("hick:///a.py"),a)}};val qb=scope.async{runCatching{connection.request("fixture/hold",params("hick:///b.py"),b)}};val old=wires.single();until("Both requests must be pending"){old.messages.count{it.has("id")}==2};old.listener.onFailure(old,IllegalStateException("owned wire failure"),null);assertTrue(qa.await().isFailure);assertTrue(qb.await().isFailure);until("All listeners must be notified despite one failure"){failed.get()==1&&errors.size==1};assertEquals("owned listener failure",errors.single().message);delay(1100);val next=scope.async{connection.request("fixture/retry",params("hick:///b.py"),b)};until("New wire request not queued"){wires.size==2&&wires.last().messages.any{it.has("id")}};val wire=wires.last();wire.reply(wire.messages.first{it.has("id")}.getInt("id"));assertTrue((next.await() as JSONObject).getBoolean("ok"));connection.detach(a)
  }finally{connection.close();scope.cancel()}
 }
}
</ui:copy>
<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/LanguageConnectionConcurrencyTest.kt"><ui:paste select="#android-language-connection-concurrency-tests"/></ui:file>

</ui:doc>
