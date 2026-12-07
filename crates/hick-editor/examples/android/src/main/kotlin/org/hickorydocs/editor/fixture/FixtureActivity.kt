package org.hickorydocs.editor.fixture

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Rect
import android.os.Bundle
import android.os.Build
import android.inputmethodservice.InputMethodService
import java.security.MessageDigest
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityManager
import android.os.Handler
import android.os.SystemClock
import android.util.TypedValue
import android.view.KeyEvent
import android.view.PixelCopy
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.text.InputType
import android.widget.EditText
import android.widget.GridLayout
import android.widget.TextView
import androidx.compose.foundation.layout.Box
import androidx.compose.runtime.mutableStateOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.window.Popup
import androidx.compose.ui.window.PopupProperties
import com.hickorydocs.simple.NativeMathView
import org.hickorydocs.editor.EditorMarkdownBlock
import java.util.concurrent.CountDownLatch
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.Column
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import org.hickorydocs.editor.EditorBuffer
import org.hickorydocs.editor.EditorRoom
import org.hickorydocs.editor.EditorSnapshot
import org.hickorydocs.editor.ReplicaUpdate
import org.hickorydocs.editor.RustEditor
import org.hickorydocs.editor.RustEditorView
import org.hickorydocs.editor.SoftWrap
import org.hickorydocs.editor.SourceChange
import org.hickorydocs.editor.SourceReplacement
import org.hickorydocs.editor.SourceSelection
import org.hickorydocs.editor.configureSourceEdit
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

class FixtureKeyboard : InputMethodService() {
    override fun onEvaluateInputViewShown(): Boolean = false
}

class FixtureActivity : ComponentActivity() {
    private var buffer: EditorBuffer? = null
    private var otherReplica: EditorBuffer? = null
    private var liveRoom: EditorRoom? = null
    private val pairRooms = mutableListOf<EditorRoom>()
    private val pairViews = arrayOfNulls<RustEditorView>(2)
    private var control: EditText? = null
    private var profile = "rust"
    private var initialRenderMs = 0.0
    private var retainedSource: EditorSnapshot? = null
    private var wrappingImeHeld = false
    private val widthFraction = mutableFloatStateOf(1f)
    private var accessibilityActionResult: Boolean? = null
    private var sourceCommandResult = false
    private var denyEdits = false
    private var denyOffset = -1L
    private val sourceChanges = mutableListOf<SourceChange>()
    private val sourceTransactions = mutableListOf<List<SourceChange>>()

    private val richOpened = mutableStateOf<EditorMarkdownBlock?>(null)
    private val richModels = mutableStateOf<List<EditorMarkdownBlock>>(emptyList())
    private var richBase: EditorSnapshot? = null
    private val richReadings = mutableListOf<EditorSnapshot>()
    private val richGate = CountDownLatch(1)
    private var richPending = false
    private var richStale = 0
    private var richGrid: GridLayout? = null
    private var richEntry: EditText? = null
    private var richStaleEntry: EditText? = null
    private var richCommit: Boolean? = null
    private var richOpen = false
    private var richTypeset: String? = null
    private var richError: String? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        profile = intent.getStringExtra("profile") ?: "rust"
        if (profile == "rich") { mountRich(); return }
        if (profile == "benchmark") { startBenchmark(); return }
        if (profile == "replicas") { mountReplicas(); return }
        if (profile == "live-pair") { mountLivePair(); return }
        if (profile == "live-room") {
            val staged = intent.getBooleanExtra("stageRoom", false)
            val preview = if (staged) File(filesDir, "saved-preview.md").readBytes() else null
            val room = EditorRoom(checkNotNull(intent.getStringExtra("endpoint")), preview)
            liveRoom = room
            buffer = room.buffer
            val start = SystemClock.elapsedRealtimeNanos()
            setContent {
                RustEditor(room.buffer, Modifier.fillMaxSize()) { view ->
                    if (!staged) room.attach(view)
                    check(view.sourceSnapshot().use { !view.replaceSource(it, 0, 0, "refused") })
                    check(room.buffer.snapshot().use { !room.buffer.replaceMany(it, listOf(SourceReplacement(0, 0, "refused"))) })
                    ready(view, start)
                }
            }
            return
        }
        val sample = when (profile) {
            "native-wrap-touch" -> File(filesDir, "native-wrap-touch.txt").readText()
            "wrap-prose" -> "aa bb cc dddd eeeeee ".repeat(10).trimEnd() + "\r\nlast 😀"
            "wrap-bidi" -> "مرحبا بالعالم אבגדה note123 🐝 example ".repeat(6) + "\r\n" +
                "Hello אבגדה مرحبا بالعالم notes 🐝 example ".repeat(5) + "\r\nFollowing row."
            "wrap-complete" -> "send(first, \"keep, 😀 intact\", /* protected */ next); ".repeat(470) + "exactTail\r\nFollowing row."
            "wrap-context" -> ("alpha,beta,".repeat(16) + "🐝tail").let { marker ->
                "/*\r\n" + "quoted, text.\r\n".repeat(36_000) + marker + "\r\n*/\r\n" + marker
            }
            "wrap-capped" -> "run(alpha, beta, gamma, delta); ".repeat(1020) + "exactTail\r\nFollowing row."
            "wrap-viewport" -> "\$early\$ " + "aa bb cc dddd eeeeee ".repeat(65) + "\$late\$\r\nlast 😀"
            "service-ime", "native-service-ime" -> "one café 🐝\r\nsecond line\r\n".let {
                if (profile.startsWith("native")) it.replace("\r\n", "\n") else it
            }
            "accessibility", "native-accessibility" -> "one 😀\r\nsecond café e\u0301\r\n".let {
                if (profile.startsWith("native")) it.replace("\r\n", "\n") else it
            }
            "crlf" -> "a😀\r\nb\r\n"
            "host" -> "a😀\r\nsecond café\r\n"
            "selection", "native-selection", "native-selection-lf" ->
                ("First 😀 row\r\n" + "Middle café row\r\n".repeat(4_000) + "Last 🐝 row\r\n").let {
                    if (profile == "native-selection-lf") it.replace("\r\n", "\n") else it
                }
            "long-line", "native-long-line" ->
                ("Android long head:" + "x".repeat(40_000) + "😀middle" + "y".repeat(55_000) +
                    "Android long tail\r\nFirst short row\r\n" + "Following row\r\n".repeat(80)).let {
                    if (profile == "native-long-line") it.replace("\r\n", "\n") else it
                }
            else -> "one café 😀\nsecond line\n"
        }
        if (profile.startsWith("native")) {
            val start = SystemClock.elapsedRealtimeNanos()
            setContent {
                AndroidView(
                    modifier = if (profile == "native-service-ime")
                        Modifier.fillMaxWidth(widthFraction.floatValue).fillMaxHeight() else Modifier.fillMaxSize(),
                    factory = { context ->
                        EditText(context).also {
                            configureSourceEdit(it)
                            it.setText(sample)
                            ready(it, start)
                        }
                    },
                )
            }
        } else if (profile == "large" || profile == "wrap-large") {
            Thread {
                val utf8 = File(filesDir, "demo.md").readBytes()
                val started = SystemClock.elapsedRealtimeNanos()
                val source = EditorBuffer(utf8)
                runOnUiThread {
                    if (isDestroyed) source.close() else mount(source, started)
                }
            }.start()
        } else {
            val start = SystemClock.elapsedRealtimeNanos()
            mount(EditorBuffer(sample.toByteArray(Charsets.UTF_8)), start)
        }
    }

    private fun mountReplicas() {
        val wrap = intent.getBooleanExtra("wrapReplicas", false)
        val sentA = mutableListOf<ByteArray>()
        val sentB = mutableListOf<ByteArray>()
        var replaysB = 0
        val left = EditorBuffer.collaborative(1u) { sentA.add(it) }
        val right = EditorBuffer.collaborative(2u) { sentB.add(it) }
        buffer = left
        otherReplica = right
        var first: RustEditorView? = null
        var second: RustEditorView? = null
        val prose = if (wrap) " keeps the same source offsets through a native continuation".repeat(2) else ""
        val seed = "header 😀\r\n" + (0..160).joinToString("") {
            "row %03d café%s\r\n".format(java.util.Locale.ROOT, it, prose)
        }
        fun source(editor: RustEditorView): String = editor.sourceSnapshot().use { it.read(0, it.length)!! }
        fun record(result: () -> JSONObject) {
            val receipt = runCatching(result).getOrElse { JSONObject().put("error", it.stackTraceToString()) }
            val temporary = File(filesDir, "replicas.tmp")
            temporary.writeText(receipt.toString())
            check(temporary.renameTo(File(filesDir, "replicas.json")))
        }
        fun ready() {
            val a = first ?: return
            val b = second ?: return
            fun afterViewport(action: () -> Unit) {
                b.post { b.postOnAnimation { action() } }
            }
            afterViewport setup@{
                val setup = runCatching {
                    check(a.sourceSnapshot().use { a.replaceSource(it, 0, 0, seed) })
                    check(sentA.size == 1)
                    check(b.applyReplicaUpdate(left.updateSince(right.stateVector()!!)!!) == ReplicaUpdate.APPLIED)
                    check(source(a) == seed && source(b) == seed && !b.canUndoSource())
                    b.onReplicaHistoryReplay = { replaysB += 1 }
                    sentA.clear()
                    val word = seed.indexOf("café", seed.indexOf("row 005")).toLong()
                    check(a.sourceSnapshot().use {
                        a.replaceSourceMany(it, listOf(SourceReplacement(0, 6, "title"), SourceReplacement(word, word + 4, "🐝")))
                    })
                    val end = seed.length.toLong()
                    check(b.sourceSnapshot().use { b.replaceSource(it, end, end, "tail\r\n") })
                    val start = seed.indexOf("row 090").toLong()
                    val selected = SourceSelection(start + 7, start)
                    b.scrollToSourceLine(87)
                    selected
                }
                if (setup.isFailure) { record { throw setup.exceptionOrNull()!! }; return@setup }
                val selected = setup.getOrThrow()
                // Measure the viewport after the queued native scroll restore.
                afterViewport select@{
                    if (!b.sourceSnapshot().use { b.selectSource(it, selected) }) {
                        record { error("The fixture could not set a directed source selection.") }
                        return@select
                    }
                    afterViewport {
                        val before = b.firstVisibleSourceLine
                        val merged = seed.replaceFirst("header", "title").replace("row 005 café", "row 005 🐝") + "tail\r\n"
                        val result = runCatching {
                            check(a.isAttachedToWindow && b.isAttachedToWindow)
                            // Android can scroll farther to expose the selected
                            // continuation. Compare replay with that settled row.
                            val selectedBounds = b.sourceSnapshot().use {
                                b.visibleInlineSourceRect(it, minOf(selected.anchor, selected.caret) until maxOf(selected.anchor, selected.caret))
                            }
                            check(before > 0 && selectedBounds != null) {
                                "Replica fixture did not expose the selected source span (top line $before; " +
                                        "native=${b.selectionStart}:${b.selectionEnd}, scroll=${b.scrollX}:${b.scrollY}, " +
                                        "size=${b.width}:${b.height}, padding=${b.totalPaddingTop}:${b.totalPaddingBottom}, " +
                                        "viewport=${b.sourceSnapshot().use { b.visibleSourceViewport(it) }}, " +
                                        "caretRow=${b.layout?.getLineForOffset(b.selectionEnd.coerceAtLeast(0))}, " +
                                        "caretY=${b.layout?.let { it.getLineTop(it.getLineForOffset(b.selectionEnd.coerceAtLeast(0))) }})"
                            }
                            check(sentA.size == 1 && sentB.size == 1)
                            check(b.sourceSelection() == selected) {
                                "Replica fixture expected selection $selected, found ${b.sourceSelection()}"
                            }
                            check(b.applyReplicaUpdate(byteArrayOf(-1)) == ReplicaUpdate.REFUSED)
                            check(b.canUndoSource())
                            check(b.applyReplicaUpdate(sentA.single()) == ReplicaUpdate.APPLIED)
                            check(b.canUndoSource())
                            check(b.applyReplicaUpdate(sentA.single()) == ReplicaUpdate.UNCHANGED)
                            check(a.applyReplicaUpdate(sentB.single()) == ReplicaUpdate.APPLIED)
                            check(sentA.size == 1 && sentB.size == 1)
                            check(source(a) == merged && source(b) == merged)
                            check(b.sourceSelection() == SourceSelection(selected.anchor - 3, selected.caret - 3))
                            b.admitReplicaHistoryReplay = { false }
                            check(!b.canUndoSource() && !b.undoSource() && sentB.size == 1)
                            b.admitReplicaHistoryReplay = { true }
                            fun historyKey(modifiers: Int) = KeyEvent(0, 0, KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_Z, 0, modifiers)
                            check(b.dispatchKeyEvent(historyKey(KeyEvent.META_CTRL_ON)))
                            check(replaysB == 1 && sentB.size == 2 && !b.canUndoSource() && b.canRedoSource())
                            check(a.applyReplicaUpdate(sentB.last()) == ReplicaUpdate.APPLIED)
                            check(source(a) == merged.removeSuffix("tail\r\n") && source(a) == source(b))
                            check(b.dispatchKeyEvent(historyKey(KeyEvent.META_CTRL_ON or KeyEvent.META_SHIFT_ON)))
                            check(replaysB == 2 && sentB.size == 3 && b.canUndoSource() && !b.canRedoSource())
                            check(a.applyReplicaUpdate(sentB.last()) == ReplicaUpdate.APPLIED)
                            check(source(a) == merged && source(b) == merged)
                            check(b.sourceSelection() == SourceSelection(selected.anchor - 3, selected.caret - 3))
                        }
                        afterViewport {
                            record {
                                result.getOrThrow()
                                check(a.isAttachedToWindow && b.isAttachedToWindow)
                                check(b.firstVisibleSourceLine == before) {
                                    "Replica replay moved the viewport from line $before to ${b.firstVisibleSourceLine}"
                                }
                                if (wrap) check((b.layout?.lineCount ?: 0) > 70)
                                JSONObject().put("source", merged).put("top", before).put("selectedVisible", true)
                                    .put("wrapped", wrap)
                                    .put("selection", JSONArray(listOf(b.sourceSelection().anchor, b.sourceSelection().caret)))
                                    .put("outgoing", JSONArray(listOf(sentA.size, sentB.size)))
                            }
                        }
                    }
                }
            }
        }
        setContent {
            Column(Modifier.fillMaxSize()) {
                val policy = if (wrap) SoftWrap.PROSE else SoftWrap.OFF
                RustEditor(left, Modifier.fillMaxWidth().weight(1f), softWrap = policy) { first = it; ready() }
                RustEditor(right, Modifier.fillMaxWidth().weight(1f), softWrap = policy) { second = it; ready() }
            }
        }
    }

    private fun mountLivePair() {
        pairRooms += EditorRoom(checkNotNull(intent.getStringExtra("firstEndpoint")))
        pairRooms += EditorRoom(checkNotNull(intent.getStringExtra("secondEndpoint")))
        setContent {
            Column(Modifier.fillMaxSize()) {
                pairRooms.forEachIndexed { index, room ->
                    RustEditor(room.buffer, Modifier.fillMaxWidth().weight(1f)) { view ->
                        pairViews[index] = view
                        view.showSoftInputOnFocus = false
                        view.isCursorVisible = false
                        room.attach(view)
                        if (pairViews.all { it != null }) view.postOnAnimation { recordLivePair("ready", null) }
                    }
                }
            }
        }
    }

    private fun recordLivePair(token: String, command: Intent?) {
        val views = pairViews.map { checkNotNull(it) }
        val actor = command?.getIntExtra("actor", 0) ?: 0
        val result = runCatching {
            require(actor in views.indices)
            val view = views[actor]
            when (command?.getStringExtra("pairAction")) {
                "select" -> {
                    view.requestFocus()
                    view.sourceSnapshot().use {
                        view.selectSource(it, SourceSelection(command.getLongExtra("from", -1), command.getLongExtra("to", -1)))
                    }
                }
                "insert" -> view.sourceSnapshot().use {
                    val at = if (command.getBooleanExtra("tail", false)) it.length else command.getLongExtra("from", 0)
                    view.replaceSource(it, at, at, checkNotNull(command.getStringExtra("pairText")))
                }
                "undo" -> view.undoSource()
                "redo" -> view.redoSource()
                else -> true
            }
        }
        views[0].postOnAnimation {
            val receipt = JSONObject().put("actionAccepted", result.getOrDefault(false))
            result.exceptionOrNull()?.let { receipt.put("error", it.stackTraceToString()) }
            val states = JSONArray()
            receipt.put("actors", states)
            var remaining = views.size
            fun complete() {
                if (--remaining != 0) return
                val temp = File(filesDir, "$token.tmp")
                temp.writeText(receipt.toString())
                check(temp.renameTo(File(filesDir, "$token.json")))
            }
            views.forEachIndexed { index, view ->
                val room = pairRooms[index]
                val state = JSONObject().put("roomState", room.state.name)
                    .put("view", System.identityHashCode(view)).put("attached", view.isAttachedToWindow)
                    .put("width", view.width).put("height", view.height)
                    .put("selection", JSONArray(listOf(view.sourceSelection().anchor, view.sourceSelection().caret)))
                    .put("top", view.firstVisibleSourceLine).put("canUndo", view.canUndoSource())
                    .put("canRedo", view.canRedoSource())
                    .put("peers", JSONObject(room.peerCaretOffsets.mapKeys { it.key.toString() }))
                view.sourceSnapshot().use { state.put("source", it.read(0, it.length)) }
                states.put(state)
                val bitmap = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888)
                val origin = IntArray(2)
                view.getLocationInWindow(origin)
                val bounds = Rect(origin[0], origin[1], origin[0] + view.width, origin[1] + view.height)
                try {
                    PixelCopy.request(window, bounds, bitmap, { status ->
                        try {
                            check(status == PixelCopy.SUCCESS) { "Pair PixelCopy failed: $status" }
                            File(filesDir, "$token-$index.png").outputStream().use {
                                check(bitmap.compress(Bitmap.CompressFormat.PNG, 100, it))
                            }
                        } catch (error: Exception) {
                            receipt.put("error", error.stackTraceToString())
                        } finally { bitmap.recycle(); complete() }
                    }, Handler(mainLooper))
                } catch (error: Exception) {
                    receipt.put("error", error.stackTraceToString())
                    bitmap.recycle()
                    complete()
                }
            }
        }
    }

    private fun mount(source: EditorBuffer, start: Long) {
        buffer = source
        val wrap = when (profile) {
            "wrap-prose", "wrap-bidi", "wrap-viewport" -> SoftWrap.PROSE
            "wrap-large", "wrap-complete", "wrap-capped", "wrap-context" -> SoftWrap.CODE
            else -> SoftWrap.OFF
        }
        setContent {
            val surface = when (profile) {
                "wrap-viewport" -> Modifier.width(300.dp).height(140.dp)
                "wrap-complete", "wrap-prose", "service-ime" -> Modifier.fillMaxWidth(widthFraction.floatValue).fillMaxHeight()
                else -> Modifier.fillMaxSize()
            }
            RustEditor(source, surface, allowSourceChange = { !denyEdits && it.start != denyOffset },
                onSourceChange = { if (profile == "host") sourceChanges += it }, softWrap = wrap) { view ->
                if (profile == "host") view.onSourceTransaction = { sourceTransactions += it }
                ready(view, start)
            }
        }
    }

    private fun ready(view: EditText, startup: Long) {
        check(control == null)
        control = view
        view.showSoftInputOnFocus = false
        view.isCursorVisible = false
        if (profile.endsWith("service-ime")) {
            // Opt both fixtures into the same prediction-capable IME configuration.
            view.setRawInputType(InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE)
        }
        view.post {
            view.requestFocus()
            if (profile == "wrap-context") {
                val editor = view as RustEditorView
                editor.revealSourceOffset(4L + 36_000L * "quoted, text.\r\n".length + 5)
            } else if (profile == "large" || profile == "wrap-large") {
                val editor = view as RustEditorView
                editor.scrollToSourceLine(editor.sourceLineCount - 1, moveCaret = true)
            } else if (profile == "crlf") {
                view.setSelection(1, 3)
            } else if (profile.endsWith("service-ime")) {
                if (view is RustEditorView) view.sourceSnapshot().use { view.selectSource(it, SourceSelection(4, 8)) }
                else view.setSelection(4, 8)
            } else if (profile != "live-room") {
                view.setSelection(3)
            }
            view.postOnAnimation {
                initialRenderMs = (SystemClock.elapsedRealtimeNanos() - startup) / 1_000_000.0
                record("ready")
            }
        }
    }

    private fun mountRich() {
        val initial = "😀 Math $\\frac{a}{b}$.\r\nLead **bold** and `code`.\r\n\r\n" +
            "| Item | Value |\r\n| --- | --- |\r\n| **sample** | 🐝 |\r\n\r\n" +
            "$$\r\nx^2+y^2\r\n$$\r\n"
        val document = EditorBuffer(initial.toByteArray(Charsets.UTF_8))
        buffer = document
        val started = SystemClock.elapsedRealtimeNanos()
        setContent {
            Box(Modifier.fillMaxSize()) {
                RustEditor(document, Modifier.fillMaxSize(), allowSourceChange = { !denyEdits },
                    onSourceChange = { requestRichIndex() }) { view ->
                    ready(view, started)
                    requestRichIndex()
                }
                val block = richOpened.value
                val base = richBase
                val view = control as? RustEditorView
                if (block != null && base != null && view != null) {
                    val y = view.visibleSourceLineTop(block.firstLine)
                    if (y != null) Popup(Alignment.TopEnd, IntOffset(0, y),
                        onDismissRequest = { richOpened.value = null }, properties = PopupProperties(focusable = true)) {
                        val equation = block.equation
                        if (equation != null) {
                            NativeMathView(equation, Modifier.width(300.dp).height(160.dp), onReady = {
                                if (richOpened.value == block && view.sourceSnapshot().use { it.matches(base) }) richTypeset = equation
                            }, onUnavailable = { richError = "Native math renderer unavailable" })
                        } else AndroidView(factory = { context ->
                            GridLayout(context).apply {
                                richGrid = this
                                setBackgroundColor(Color.WHITE)
                                columnCount = block.rows.firstOrNull()?.size ?: 1
                                block.rows.forEachIndexed { row, cells -> cells.forEachIndexed { column, cell ->
                                    val child = if (row > 0 && cell.start != null && cell.end != null && !denyEdits) {
                                        EditText(context).also { entry ->
                                            entry.setSingleLine(true)
                                            entry.showSoftInputOnFocus = false
                                            entry.imeOptions = EditorInfo.IME_ACTION_DONE
                                            entry.setText(cell.text)
                                            entry.contentDescription = "Table cell $row,$column"
                                            entry.setOnEditorActionListener { _, action, _ ->
                                                if (action != EditorInfo.IME_ACTION_DONE) false else {
                                                    richCommit = view.replaceMarkdownCell(base, cell, entry.text.toString())
                                                    if (richCommit == true) richOpened.value = null
                                                    true
                                                }
                                            }
                                            richEntry = entry
                                            if (richStaleEntry == null) richStaleEntry = entry
                                        }
                                    } else TextView(context).apply { text = cell.text; setPadding(12, 12, 12, 12) }
                                    addView(child, GridLayout.LayoutParams(GridLayout.spec(row), GridLayout.spec(column)).apply {
                                        width = (140 * resources.displayMetrics.density).toInt()
                                        height = android.view.ViewGroup.LayoutParams.WRAP_CONTENT
                                    })
                                } }
                            }
                        })
                    }
                }
            }
        }
    }

    private fun requestRichIndex() {
        richOpened.value = null
        richTypeset = null
        richModels.value = emptyList()
        richBase = null
        if (richPending || isDestroyed) return
        val view = control as? RustEditorView ?: return
        val base = view.sourceSnapshot()
        richPending = true
        Thread {
            try {
                richGate.await()
                val blocks = base.markdownBlocks()
                runOnUiThread {
                    richPending = false
                    if (isDestroyed) base.close()
                    else if (view.sourceSnapshot().use { it.matches(base) }) {
                        richReadings += base
                        richBase = base
                        richModels.value = blocks
                    } else {
                        richStale++
                        base.close()
                        requestRichIndex()
                    }
                }
            } catch (error: Throwable) {
                base.close()
                runOnUiThread { richPending = false; richError = error.toString() }
            }
        }.start()
    }

    private fun richCommand(command: Intent) {
        val view = control as? RustEditorView ?: return
        if (command.hasExtra("denyEdits")) denyEdits = command.getBooleanExtra("denyEdits", false)
        when (command.getStringExtra("richAction")) {
            "release-index" -> richGate.countDown()
            "close-preview" -> richOpened.value = null
            "denied-cell" -> richBase?.let { base ->
                richModels.value.firstOrNull { it.equation == null }?.rows?.getOrNull(1)?.getOrNull(1)?.let { cell ->
                    richCommit = view.replaceMarkdownCell(base, cell, "blocked")
                }
            }
            "open-table", "open-inline", "open-display" -> {
                val action = command.getStringExtra("richAction")
                val base = richBase
                val block = richModels.value.firstOrNull {
                    when (action) {
                        "open-table" -> it.equation == null
                        "open-inline" -> it.equation != null && it.inline != null
                        else -> it.equation != null && it.inline == null
                    }
                }
                richOpen = base != null && block != null && view.sourceSnapshot().use { it.matches(base) } &&
                    view.visibleSourceLineTop(block.firstLine) != null
                if (richOpen) { richTypeset = null; richOpened.value = block }
            }
            "focus-cell" -> { richEntry?.requestFocus(); richEntry?.selectAll() }
            "commit-cell" -> {
                if (command.getBooleanExtra("invalidRichCell", false)) richEntry?.setText("one|two")
                richEntry?.onEditorAction(EditorInfo.IME_ACTION_DONE)
            }
            "stale-cell" -> { richStaleEntry?.setText("Stale"); richStaleEntry?.onEditorAction(EditorInfo.IME_ACTION_DONE) }
            "select-code" -> richBase?.let { base ->
                val source = checkNotNull(base.read(0, base.length))
                val at = source.indexOf("`code`").toLong()
                richOpened.value = null
                check(view.selectSource(base, SourceSelection(at + 6, at)))
            }
            "reveal-inline" -> richModels.value.firstOrNull { it.inline != null }?.inline?.let { range ->
                richOpened.value = null
                check(view.revealSourceOffset(range.first + 1))
                view.requestFocus()
            }
        }
    }

    private fun startBenchmark() {
        check(Build.VERSION.SDK_INT >= 29) { "Frame benchmarks require Android 10 or newer" }
        val samples = JSONObject()
        fun memory(name: String): Long = File("/proc/self/status").useLines { lines ->
            lines.firstOrNull { it.startsWith("$name:") }?.trim()?.split(Regex("\\s+"))?.getOrNull(1)?.toLong() ?: -1
        }
        val baseline = memory("VmRSS")
        fun publish(value: JSONObject) {
            val pending = File(filesDir, "benchmark.tmp")
            pending.writeText(value.toString())
            check(pending.renameTo(File(filesDir, "benchmark.json")))
        }
        fun failed(error: Throwable) = publish(JSONObject().put("error", error.stackTraceToString()).put("samplesMs", samples))
        Thread {
            try {
                val reading = SystemClock.elapsedRealtimeNanos()
                val bytes = File(filesDir, "benchmark.md").readBytes()
                samples.put("read", JSONArray().put((SystemClock.elapsedRealtimeNanos() - reading) / 1_000_000.0))
                val byteCount = bytes.size
                val expectedHash = MessageDigest.getInstance("SHA-256").digest(bytes).joinToString("") { "%02x".format(it) }
                val started = SystemClock.elapsedRealtimeNanos()
                val source = EditorBuffer(bytes)
                runOnUiThread {
                    buffer = source
                    setContent {
                        RustEditor(source, Modifier.fillMaxWidth(widthFraction.floatValue).fillMaxHeight()) { view ->
                            control = view
                            view.showSoftInputOnFocus = false
                            view.isCursorVisible = false
                            view.post {
                                try {
                                    check(view.isHardwareAccelerated)
                                    view.requestFocus()
                                    fun sample(name: String, elapsed: Double) {
                                        val values = samples.optJSONArray(name) ?: JSONArray().also { samples.put(name, it) }
                                        values.put(elapsed)
                                    }
                                    val handler = Handler(mainLooper)
                                    fun frame(name: String, start: Long, ready: () -> Boolean = { true }, next: () -> Unit) {
                                        var finished = false
                                        lateinit var callback: Runnable
                                        val timeout = Runnable {
                                            if (!finished) {
                                                finished = true
                                                view.viewTreeObserver.unregisterFrameCommitCallback(callback)
                                                failed(IllegalStateException("No committed frame for $name"))
                                            }
                                        }
                                        callback = Runnable {
                                            view.post {
                                                if (!finished) {
                                                    try {
                                                        if (!ready()) {
                                                            view.viewTreeObserver.registerFrameCommitCallback(callback)
                                                            view.invalidate()
                                                        } else {
                                                            finished = true
                                                            handler.removeCallbacks(timeout)
                                                            sample(name, (SystemClock.elapsedRealtimeNanos() - start) / 1_000_000.0)
                                                            next()
                                                        }
                                                    } catch (error: Throwable) { failed(error) }
                                                }
                                            }
                                        }
                                        handler.postDelayed(timeout, 20_000)
                                        view.viewTreeObserver.registerFrameCommitCallback(callback)
                                        view.invalidate()
                                    }
                                    fun finish(mountedRss: Long, units: Long, lines: Long) {
                                        val rss = memory("VmRSS")
                                        val peak = memory("VmHWM")
                                        val retained = view.sourceSnapshot()
                                        Thread {
                                            try {
                                                val hash = MessageDigest.getInstance("SHA-256")
                                                retained.use { base ->
                                                    var at = 0L
                                                    while (at < base.length) {
                                                        val end = base.utf16Boundary(minOf(base.length, at + 65_536).toInt()).toLong()
                                                        check(end > at)
                                                        hash.update(checkNotNull(base.read(at, end)).toByteArray(Charsets.UTF_8))
                                                        at = end
                                                    }
                                                }
                                                val actual = hash.digest().joinToString("") { "%02x".format(it) }
                                                check(actual == expectedHash) { "Benchmark changed authored source bytes" }
                                                runOnUiThread {
                                                    val origin = IntArray(2)
                                                    view.getLocationInWindow(origin)
                                                    val bounds = Rect(origin[0], origin[1], origin[0] + view.width, origin[1] + view.height)
                                                    val image = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888)
                                                    PixelCopy.request(window, bounds, image, { result ->
                                                        try {
                                                            check(result == PixelCopy.SUCCESS) { "Benchmark surface capture failed: $result" }
                                                            File(filesDir, "benchmark.png").outputStream().use { image.compress(Bitmap.CompressFormat.PNG, 100, it) }
                                                            publish(JSONObject().put("samplesMs", samples).put("inputBytes", byteCount)
                                                                .put("sourceUtf16Units", units).put("sourceLines", lines)
                                                                .put("sha256", actual).put("sourceExact", true)
                                                                .put("baselineRssKiB", baseline).put("mountedRssKiB", mountedRss)
                                                                .put("finalRssKiB", rss).put("peakRssKiB", peak)
                                                                .put("nativeUnits", view.length()).put("frameProtocol", "registerFrameCommitCallback"))
                                                        } catch (error: Throwable) { failed(error) }
                                                        finally { image.recycle() }
                                                    }, handler)
                                                }
                                            } catch (error: Throwable) { runOnUiThread { failed(error) } }
                                        }.start()
                                    }
                                    frame("open", started) {
                                        val mounted = memory("VmRSS")
                                        val units = source.snapshot().use { it.length }
                                        val lines = source.snapshot().use { it.lineCount }
                                        val positions = source.snapshot().use { base ->
                                            (1..5).map { part ->
                                                var at = base.utf16Boundary((units * part / 6).toInt()).toLong()
                                                if (at > 0 && at < units && base.read(at - 1, at + 1) == "\r\n") ++at
                                                at
                                            }
                                        }
                                        var step = 0
                                        fun advance() {
                                            try {
                                                if (step == 25) {
                                                    val oldWidth = view.width
                                                    var navigated = false
                                                    val listener = object : android.view.View.OnLayoutChangeListener {
                                                        override fun onLayoutChange(v: android.view.View, left: Int, top: Int, right: Int, bottom: Int,
                                                                                    oldLeft: Int, oldTop: Int, oldRight: Int, oldBottom: Int) {
                                                            if (!navigated && right - left != oldRight - oldLeft) {
                                                                view.removeOnLayoutChangeListener(this)
                                                                navigated = true
                                                                check(view.revealSourceOffset(0))
                                                            }
                                                        }
                                                    }
                                                    view.addOnLayoutChangeListener(listener)
                                                    val start = SystemClock.elapsedRealtimeNanos()
                                                    widthFraction.floatValue = 1f
                                                    frame("resizeNavigation", start, {
                                                        navigated && view.width != oldWidth &&
                                                            view.sourceSelection().caret == 0L && view.firstVisibleSourceLine == 0L
                                                    }) { finish(mounted, units, lines) }
                                                    return
                                                }
                                                val current = step++
                                                val start = SystemClock.elapsedRealtimeNanos()
                                                var changedWidth: Int? = null
                                                var keptSelection: SourceSelection? = null
                                                var keptLine: Long? = null
                                                var keptInset: Int? = null
                                                val name = when (current) {
                                                    in 0..4 -> { check(view.revealSourceOffset(positions[current])); "seek" }
                                                    in 5..14 -> {
                                                        if (current % 2 == 1) {
                                                            check(checkNotNull(view.onCreateInputConnection(EditorInfo())).commitText("x", 1))
                                                            "typing"
                                                        } else { check(view.undoSource()); "undo" }
                                                    }
                                                    in 15..19 -> {
                                                        view.scrollToSourceLine((lines - 1) * (current - 14) / 6)
                                                        "scroll"
                                                    }
                                                    else -> {
                                                        changedWidth = view.width
                                                        keptSelection = view.sourceSelection()
                                                        keptLine = view.firstVisibleSourceLine
                                                        keptInset = view.firstVisibleSourceLineInset
                                                        widthFraction.floatValue = if (current % 2 == 0) 0.65f else 1f
                                                        "resize"
                                                    }
                                                }
                                                frame(name, start, { changedWidth == null || view.width != changedWidth }) {
                                                    check(view.length() <= 32_768)
                                                    if (name == "resize") {
                                                        check(view.sourceSelection() == keptSelection)
                                                        check(view.firstVisibleSourceLine == keptLine && view.firstVisibleSourceLineInset == keptInset) {
                                                            "Resize moved source $keptLine inset $keptInset to ${view.firstVisibleSourceLine} inset ${view.firstVisibleSourceLineInset}; nativeY=${view.scrollY}, width=${view.width}"
                                                        }
                                                    }
                                                    if (name == "typing") source.snapshot().use { check(it.length == units + 1) }
                                                    if (name == "undo") source.snapshot().use { check(it.length == units) }
                                                    advance()
                                                }
                                            } catch (error: Throwable) { failed(error) }
                                        }
                                        advance()
                                    }
                                } catch (error: Throwable) { failed(error) }
                            }
                        }
                    }
                }
            } catch (error: Throwable) { runOnUiThread { failed(error) } }
        }.start()
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        val token = intent.getStringExtra("record") ?: return
        if (!token.matches(Regex("[a-z0-9-]+"))) return
        if (profile == "live-pair") { recordLivePair(token, intent); return }
        val view = control ?: return
        val rust = view as? RustEditorView
        if (intent.getBooleanExtra("showServiceIme", false)) {
            check(profile.endsWith("service-ime"))
            view.showSoftInputOnFocus = true
            view.requestFocus()
            getSystemService(InputMethodManager::class.java).showSoftInput(view, InputMethodManager.SHOW_FORCED)
        }
        intent.getStringExtra("accessibilityAction")?.let { action ->
            val arguments = Bundle()
            val id = when (action) {
                "select" -> {
                    arguments.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, intent.getIntExtra("from", -1))
                    arguments.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, intent.getIntExtra("to", -1))
                    AccessibilityNodeInfo.ACTION_SET_SELECTION
                }
                "next" -> {
                    arguments.putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_MOVEMENT_GRANULARITY_INT,
                        AccessibilityNodeInfo.MOVEMENT_GRANULARITY_CHARACTER)
                    arguments.putBoolean(AccessibilityNodeInfo.ACTION_ARGUMENT_EXTEND_SELECTION_BOOLEAN, false)
                    AccessibilityNodeInfo.ACTION_NEXT_AT_MOVEMENT_GRANULARITY
                }
                "copy" -> AccessibilityNodeInfo.ACTION_COPY
                "text" -> {
                    arguments.putCharSequence(AccessibilityNodeInfo.ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE,
                        checkNotNull(intent.getStringExtra("accessibilityText")))
                    AccessibilityNodeInfo.ACTION_SET_TEXT
                }
                else -> error("Unknown accessibility action")
            }
            accessibilityActionResult = view.performAccessibilityAction(id, arguments)
        }
        liveRoom?.let { room ->
            when (intent.getStringExtra("roomAction")) {
                "join" -> room.attach(checkNotNull(rust))
                "select" -> checkNotNull(rust).sourceSnapshot().use { base ->
                    sourceCommandResult = rust.selectSource(base,
                        SourceSelection(intent.getLongExtra("from", -1), intent.getLongExtra("to", -1)))
                }
                "suspend" -> room.suspend()
                "resume" -> room.resume()
                "append" -> checkNotNull(rust).sourceSnapshot().use { base ->
                    sourceCommandResult = rust.replaceSource(base, base.length, base.length,
                        checkNotNull(intent.getStringExtra("roomText")) + "\r\n")
                }
            }
        }
        if (intent.getBooleanExtra("away", false)) {
            rust?.scrollToSourceLine(0)
        }
        if (intent.hasExtra("reveal")) {
            val offset = intent.getLongExtra("reveal", -1)
            if (rust != null) rust.revealSourceOffset(offset)
            else if (offset in 0L..view.length().toLong()) {
                view.setSelection(offset.toInt())
                view.bringPointIntoView(offset.toInt())
            }
        }
        if (intent.hasExtra("top")) rust?.scrollToSourceLine(intent.getLongExtra("top", 0))
        if (profile == "wrap-complete" && intent.hasExtra("wrapScrollRow")) {
            val rows = checkNotNull(view.layout)
            view.scrollTo(view.scrollX, rows.getLineTop(intent.getIntExtra("wrapScrollRow", 0)) + view.totalPaddingTop + 3)
        }
        if (profile.startsWith("wrap-") && intent.hasExtra("wrapFontPx")) {
            view.setTextSize(TypedValue.COMPLEX_UNIT_PX, intent.getFloatExtra("wrapFontPx", view.textSize))
        }
        if (profile in listOf("wrap-complete", "wrap-prose", "service-ime", "native-service-ime") && intent.hasExtra("wrapWidthFraction")) {
            widthFraction.floatValue = intent.getFloatExtra("wrapWidthFraction", 1f)
        }
        val wrapCommit = intent.getStringExtra("wrapCommit")
        if (wrapCommit != null && profile in listOf("wrap-complete", "wrap-capped", "wrap-bidi")) {
            view.post {
                check(checkNotNull(view.onCreateInputConnection(EditorInfo())).commitText(wrapCommit, 1))
                view.postOnAnimation { record(token) }
            }
            return
        }
        if (profile == "wrap-prose" && intent.getBooleanExtra("wrapIme", false)) {
            view.postDelayed({
                val connection = checkNotNull(view.onCreateInputConnection(EditorInfo()))
                val mounted = checkNotNull(rust)
                mounted.sourceSnapshot().use { base ->
                    check(connection.setComposingText("xy", 1))
                    check(mounted.sourceSnapshot().use { it.matches(base) })
                    check(if (android.os.Build.VERSION.SDK_INT >= 33) connection.setComposingText("界", 1, null)
                          else connection.setComposingText("界", 1))
                    check(mounted.sourceSnapshot().use { it.matches(base) })
                }
                view.postOnAnimation {
                    wrappingImeHeld = BaseInputConnection.getComposingSpanStart(view.editableText) >= 0
                    check(if (intent.getBooleanExtra("wrapImeFinish", false)) connection.finishComposingText()
                          else connection.commitText("界", 1))
                    view.postOnAnimation { record(token) }
                }
            }, 160)
            return
        }
        if (intent.getBooleanExtra("readOnly", false)) view.keyListener = null
        if (profile == "host" && rust != null) {
            if (intent.hasExtra("denyEdits")) denyEdits = intent.getBooleanExtra("denyEdits", false)
            if (intent.hasExtra("denyOffset")) denyOffset = intent.getLongExtra("denyOffset", -1)
            val from = intent.getLongExtra("from", -1)
            val to = intent.getLongExtra("to", -1)
            when (intent.getStringExtra("sourceCommand")) {
                "retain" -> { retainedSource?.close(); retainedSource = rust.sourceSnapshot() }
                "select" -> sourceCommandResult = retainedSource?.let {
                    rust.selectSource(it, SourceSelection(from, to))
                } == true
                "replace" -> sourceCommandResult = retainedSource?.let {
                    rust.replaceSource(it, from, to, "third🐝")
                } == true
                "atomic-model-edits" -> sourceCommandResult = verifyModelEdits()
                "secondary-selections" -> sourceCommandResult = verifySecondarySelections(rust)
                "grouped-input" -> sourceCommandResult = verifyGroupedInput(rust)
                "grouped-delete" -> sourceCommandResult = verifyGroupedDeletion(rust)
                "batch" -> sourceCommandResult = retainedSource?.let {
                    rust.replaceSourceMany(it, listOf(
                        SourceReplacement(0, 1, "zero"), SourceReplacement(5, 11, "🐝"),
                    ))
                } == true
                "change-permission-during-rollback" -> {
                    denyEdits = true
                    view.text.insert(0, "x")
                    denyEdits = false
                    view.text.insert(0, "y")
                }
            }
        }
        val largePaste = profile == "selection" && intent.getBooleanExtra("largeFixturePaste", false)
        if (profile == "selection" && (largePaste || intent.getBooleanExtra("fixturePaste", false))) {
            val value = if (largePaste) "paste 🐾\n".repeat(5_000) else "replacement 🐾\nnext"
            getSystemService(ClipboardManager::class.java)
                .setPrimaryClip(ClipData.newPlainText("Fixture", value))
        }
        when (intent.getStringExtra("clipboardAction")) {
            "all" -> view.onTextContextMenuItem(android.R.id.selectAll)
            "copy" -> view.onTextContextMenuItem(android.R.id.copy)
            "cut" -> view.onTextContextMenuItem(android.R.id.cut)
            "paste" -> view.onTextContextMenuItem(android.R.id.paste)
        }
        when (intent.getStringExtra("history")) {
            "undo" -> view.onTextContextMenuItem(android.R.id.undo)
            "redo" -> view.onTextContextMenuItem(android.R.id.redo)
        }
        if (profile == "rich") richCommand(intent)
        val composedPixels = intent.getBooleanExtra("composedPixels", false)
        val immediatePasteUnits = if (largePaste) view.length() else null
        view.postOnAnimation { view.postOnAnimation { record(token, composedPixels, immediatePasteUnits) } }
    }

    private fun verifySecondarySelections(view: RustEditorView): Boolean {
        val initial = "a😀\r\nsecond café\r\n"
        val primary = SourceSelection(0, 0)
        val range = SourceSelection(5, 11)
        val caret = SourceSelection(12, 12)
        val color = view.highlightColor
        val textColors = view.textColors

        fun pixels(): IntArray {
            val image = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888)
            return try {
                view.draw(Canvas(image))
                val pixels = IntArray(image.width * image.height)
                image.getPixels(pixels, 0, image.width, 0, 0, image.width, image.height)
                pixels
            } finally { image.recycle() }
        }

        try {
            view.setHighlightColor(Color.MAGENTA)
            view.setTextColor(Color.BLACK)
            return view.sourceSnapshot().use { base ->
                if (base.read(0, base.length) != initial || !view.selectSource(base, primary)) return false
                val unmarked = pixels()
                if (unmarked.any { it == Color.MAGENTA }) return false
                if (!view.presentSecondarySelections(base, listOf(range))) return false
                val marked = pixels()
                val highlight = marked.indices.filter { marked[it] == Color.MAGENTA }
                if (highlight.isEmpty()) return false
                val x = highlight.minOf { it % view.width }..highlight.maxOf { it % view.width }
                val y = highlight.first() / view.width..highlight.last() / view.width
                val glyphsReadable = y.any { row -> x.any { column ->
                    val at = row * view.width + column
                    unmarked[at] == Color.BLACK && marked[at] == Color.BLACK
                } }
                if (!glyphsReadable || !view.presentSecondarySelections(base, listOf(range, caret)) ||
                    pixels().count { it == Color.MAGENTA } <= highlight.size || view.sourceSelection() != primary ||
                    !view.sourceSnapshot().use { it.matches(base) }) return false
                if (!view.replaceSource(base, 0, 1, "z") ||
                    view.presentSecondarySelections(base, listOf(range, caret)) || pixels().any { it == Color.MAGENTA }) return false
                view.sourceSnapshot().use { it.read(0, it.length) == "z" + initial.drop(1) }
            }
        } finally {
            view.setHighlightColor(color)
            view.setTextColor(textColors)
        }
    }

    private fun verifyGroupedInput(view: RustEditorView): Boolean {
        val original = "a😀\r\nsecond café\r\n"
        val replaced = "🐝😀\r\n🐝 café\r\n"
        val originalGroup = listOf(SourceSelection(1, 0), SourceSelection(5, 11))
        val replacedGroup = listOf(SourceSelection(2, 2), SourceSelection(8, 8))
        fun source(): String? = view.sourceSnapshot().use { it.read(0, it.length) }
        if (source() != original ||
            !view.sourceSnapshot().use { view.selectSource(it, originalGroup.first()) }) return false
        val input = view.onCreateInputConnection(EditorInfo()) ?: return false
        var groupedCommits = 0
        var compositions = 0
        val restored = mutableListOf<List<SourceSelection>>()
        view.commitSelectionInput = { text ->
            groupedCommits++
            val replacements = listOf(SourceReplacement(0, 1, text), SourceReplacement(5, 11, text))
            view.sourceSnapshot().use { view.replaceSourceSelections(it, replacements) }
        }
        view.onNativeCompositionStart = { compositions++ }
        view.onSourceSelectionGroupChange = { restored.add(it) }
        try {
            if (!input.commitText("🐝", 1) || groupedCommits != 1 || source() != replaced ||
                view.sourceSelection() != SourceSelection(2, 2)) return false
            if (!view.undoSource() || source() != original || view.sourceSelection() != originalGroup.first() ||
                !view.redoSource() || source() != replaced || view.sourceSelection() != replacedGroup.first() ||
                !view.undoSource() || source() != original ||
                restored != listOf(replacedGroup, originalGroup, replacedGroup, originalGroup)) return false
            if (!input.setComposingText("候", 1) || compositions != 1 || source() != original) return false
            return input.commitText("候", 1) && groupedCommits == 1 && source() == "候😀\r\nsecond café\r\n"
        } finally {
            view.commitSelectionInput = null
            view.onNativeCompositionStart = null
            view.onSourceSelectionGroupChange = null
        }
    }

    private fun verifyGroupedDeletion(view: RustEditorView): Boolean {
        val original = "A👩‍💻\r\nBe\u0301!\r\n"
        val beforeBackspace = listOf(SourceSelection(6, 6), SourceSelection(8, 8), SourceSelection(10, 10), SourceSelection(11, 11))
        val afterBackspace = listOf(SourceSelection(1, 1), SourceSelection(2, 2))
        val beforeForwardDelete = listOf(SourceSelection(1, 1), SourceSelection(9, 9))
        val afterForwardDelete = listOf(SourceSelection(1, 1), SourceSelection(4, 4))
        fun source(): String? = view.sourceSnapshot().use { it.read(0, it.length) }
        fun select(group: List<SourceSelection>): Boolean =
            view.sourceSnapshot().use { view.selectSource(it, group.first()) }
        if (!view.sourceSnapshot().use { view.replaceSource(it, 0, it.length, original) } ||
            !select(beforeBackspace)) return false
        var group = beforeBackspace
        view.deleteSelectionInput = { backward ->
            view.sourceSnapshot().use { view.deleteSourceSelections(it, group, backward) }
        }
        view.onSourceSelectionGroupChange = { group = it }
        try {
            if (!view.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_DEL)) ||
                source() != "AB!\r\n" || group != afterBackspace ||
                !view.undoSource() || source() != original || group != beforeBackspace ||
                !view.redoSource() || source() != "AB!\r\n" || group != afterBackspace ||
                !view.undoSource() || !select(beforeForwardDelete)) return false
            group = beforeForwardDelete
            val input = view.onCreateInputConnection(EditorInfo()) ?: return false
            if (!input.deleteSurroundingTextInCodePoints(0, 1) ||
                source() != "A\r\nB!\r\n" || group != afterForwardDelete) return false
            return view.undoSource() && source() == original && group == beforeForwardDelete
        } finally {
            view.deleteSelectionInput = null
            view.onSourceSelectionGroupChange = null
        }
    }

    private fun verifyModelEdits(): Boolean {
        val initial = "a😀\r\nsecond café\r\n"
        EditorBuffer(initial.toByteArray()).use { document ->
            document.snapshot().use { base ->
                val first = SourceReplacement(0, 1, "z")
                val invalid = listOf(first, SourceReplacement(2, 3, "split"))
                if (document.replaceMany(base, invalid) ||
                    !document.snapshot().use { it.matches(base) && it.read(0, it.length) == initial }
                ) return false
                val overlapping = listOf(SourceReplacement(0, 3, "first"), SourceReplacement(1, 3, "overlap"))
                if (document.replaceMany(base, overlapping) ||
                    !document.snapshot().use { it.matches(base) }
                ) return false
                val valid = listOf(first, SourceReplacement(5, 11, "🐝"))
                if (!document.replaceMany(base, valid) || document.replaceMany(base, valid)) return false
                return document.snapshot().use { it.read(0, it.length) == "z😀\r\n🐝 café\r\n" }
            }
        }
    }

    private fun record(token: String, composedPixels: Boolean = false, immediatePasteUnits: Int? = null) {
        val view = control ?: return
        val rust = view as? RustEditorView
        val source = when {
            rust == null -> view.text.toString()
            profile == "wrap-context" -> rust.readSourceLine(36_001)
            profile == "large" || profile == "wrap-large" -> rust.readSourceLine(rust.sourceLineCount - 1)
            profile == "long-line" -> rust.readSourceLine(0)
            else -> checkNotNull(buffer).snapshot().use { it.read(0, it.length) }
        }
        if (view.width == 0 || view.height == 0) return
        val coordinates = IntArray(2)
        view.getLocationOnScreen(coordinates)
        val hit = view.layout?.let { layout ->
            val selected = rust?.sourceSelection()
            // Android may sort the clipped local selection for rendering.
            // Measure the endpoint that holds the editor's directed caret.
            val offset = when {
                selected == null -> view.selectionEnd
                selected.anchor > selected.caret -> minOf(view.selectionStart, view.selectionEnd)
                else -> maxOf(view.selectionStart, view.selectionEnd)
            }
            val position = offset.coerceIn(0, view.length())
            val row = layout.getLineForOffset(position)
            JSONArray(listOf(
                coordinates[0] + view.totalPaddingLeft + layout.getPrimaryHorizontal(position).toInt() - view.scrollX + 1,
                coordinates[1] + view.totalPaddingTop + (layout.getLineTop(row) + layout.getLineBottom(row)) / 2 - view.scrollY,
            ))
        }
        val trace = JSONObject()
            .put("source", source)
            .put("caretHit", hit)
            .put("focused", view.isFocused)
            .put("selection", JSONArray(listOf(view.selectionStart, view.selectionEnd)))
            .put("sourceSelection", rust?.sourceSelection()?.let { JSONArray(listOf(it.anchor, it.caret)) })
            .put("sourcePosition", rust?.let { editor ->
                editor.sourcePosition(editor.sourceSelection().caret)?.let { JSONArray(listOf(it.first, it.second)) }
            })
            .put("sourceTopLine", rust?.firstVisibleSourceLine)
            .put("windowPrefix", view.text.take(24).toString())
            .put("windowUnits", view.length())
            .put("immediatePasteUnits", immediatePasteUnits)
            .put("tailVisible", view.text.endsWith("Android workload end"))
            .put("initialRenderMs", initialRenderMs)
        if (profile.endsWith("service-ime")) {
            trace.put("width", view.width)
                .put("nativeText", view.text.toString())
                .put("composingStart", BaseInputConnection.getComposingSpanStart(view.editableText))
                .put("composingEnd", BaseInputConnection.getComposingSpanEnd(view.editableText))
                .put("control", System.identityHashCode(view))
                .put("canUndo", rust?.canUndoSource())
                .put("canRedo", rust?.canRedoSource())
                .put("windowFocused", view.hasWindowFocus())
        }
        if (profile.startsWith("wrap-")) {
            val rows = view.layout
            trace.put("nativeRows", rows?.lineCount ?: 0)
            trace.put("contentWidth", view.width - view.totalPaddingLeft - view.totalPaddingRight)
            trace.put("fontPx", view.textSize)
            trace.put("wrappedText", if (profile == "wrap-large") view.text.takeLast(350).toString() else view.text.toString())
            trace.put("secondRowStart", if (rows != null && rows.lineCount > 1) rows.getLineStart(1) else -1)
            trace.put("composing", BaseInputConnection.getComposingSpanStart(view.editableText) >= 0)
            trace.put("imeHeld", wrappingImeHeld)
            if (profile == "wrap-bidi" && rows != null) {
                trace.put("directions", JSONArray((0 until rows.lineCount).map(rows::getParagraphDirection)))
                trace.put("windowFocused", view.hasWindowFocus())
            }
            if (profile == "wrap-complete" && rust != null && rows != null) {
                rust.sourceSnapshot().use { base ->
                    val row = rows.getLineForVertical((view.scrollY - view.totalPaddingTop).coerceAtLeast(0))
                    trace.put("readingOffset", rust.visibleSourceViewport(base)?.offsets?.first)
                    trace.put("readingRowUnits", rows.getLineEnd(row) - rows.getLineStart(row))
                    trace.put("readingInset", view.scrollY - view.totalPaddingTop - rows.getLineTop(row))
                }
            }
        }
        if (profile == "wrap-viewport" && rust != null && source != null) {
            rust.sourceSnapshot().use { base ->
                val viewport = rust.visibleSourceViewport(base)
                if (viewport != null) trace.put("viewport", JSONArray(listOf(
                    viewport.lines.first, viewport.lines.last, viewport.offsets.first, viewport.offsets.last + 1,
                )))
                trace.put("onscreenEquations", JSONArray(listOf("\$early\$", "\$late\$").filter { equation ->
                    val start = source.indexOf(equation).toLong()
                    start >= 0 && rust.visibleInlineSourceRect(base, start until start + equation.length) != null
                }))
            }
        }
        if (profile.endsWith("accessibility")) {
            val node = view.createAccessibilityNodeInfo()
            trace.put("accessibility", JSONObject()
                .put("text", node.text?.toString())
                .put("class", node.className?.toString())
                .put("editable", node.isEditable).put("enabled", node.isEnabled)
                .put("serviceEnabled", getSystemService(AccessibilityManager::class.java).isEnabled)
                .put("selection", JSONArray(listOf(node.textSelectionStart, node.textSelectionEnd)))
                .put("granularities", node.movementGranularities)
                .put("actions", JSONArray(node.actionList.map { it.id }.sorted())))
            trace.put("accessibilityActionResult", accessibilityActionResult)
        }
        if (profile == "rich") {
            trace.put("richPending", richPending).put("richStale", richStale)
                .put("richCurrent", richBase?.let { base -> rust?.sourceSnapshot()?.use { it.matches(base) } } == true)
                .put("richBlocks", richModels.value.size).put("richOpen", richOpen)
                .put("richView", System.identityHashCode(view))
                .put("richCommit", richCommit).put("richTypeset", richTypeset)
                .put("richError", richError).put("richDraft", richEntry?.text?.toString())
                .put("richCellKinds", richGrid?.let { grid -> JSONArray((0 until grid.childCount).map { grid.getChildAt(it).javaClass.name }) })
                .put("richEntryFocused", richEntry?.hasFocus() == true)
            val base = richBase
            val inline = richModels.value.firstOrNull { it.inline != null }
            val inlineRange = inline?.inline
            if (base != null && inlineRange != null) {
                trace.put("richInline", JSONArray(listOf(inlineRange.first, inlineRange.last + 1)))
                trace.put("richRect", rust?.visibleInlineSourceRect(base, inlineRange)?.let {
                    JSONArray(listOf(it.left, it.top, it.right, it.bottom))
                })
            }
        }
        if (profile == "rich" || profile == "selection" || profile == "wrap-prose" || profile == "wrap-bidi" || profile.endsWith("accessibility")) {
            val clip = getSystemService(ClipboardManager::class.java).primaryClip
            trace.put("clipboard", clip?.getItemAt(0)?.text?.toString() ?: JSONObject.NULL)
        }
        if (profile == "host") {
            trace.put("sourceCommandResult", sourceCommandResult)
            trace.put("sourceChanges", JSONArray(sourceChanges.map {
                JSONArray(listOf(it.start, it.removed, it.inserted))
            }))
            trace.put("sourceTransactions", JSONArray(sourceTransactions.map { changes ->
                JSONArray(changes.map { JSONArray(listOf(it.start, it.removed, it.inserted)) })
            }))
        }
        liveRoom?.let { room ->
            trace.put("roomState", room.state.name)
            trace.put("roomEdit", sourceCommandResult)
            trace.put("view", System.identityHashCode(view))
            trace.put("peerCarets", JSONObject(room.peerCaretOffsets.mapKeys { it.key.toString() }))
        }
        val pixels = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888)
        fun writeTrace() {
            val temp = File(filesDir, "$token.tmp")
            temp.writeText(trace.toString())
            check(temp.renameTo(File(filesDir, "$token.json")))
        }
        fun publish() {
            File(filesDir, "$token.png").outputStream().use { pixels.compress(Bitmap.CompressFormat.PNG, 100, it) }
            pixels.recycle()
            writeTrace()
        }
        if (composedPixels) {
            // Draw the editor from the rendered window. A software Canvas
            // can drop native EditText glyphs at very large scroll offsets.
            val origin = IntArray(2)
            view.getLocationInWindow(origin)
            val bounds = Rect(origin[0], origin[1], origin[0] + view.width, origin[1] + view.height)
            PixelCopy.request(window, bounds, pixels, { result ->
                if (result == PixelCopy.SUCCESS) publish()
                else {
                    pixels.recycle()
                    trace.put("captureError", result)
                    writeTrace()
                }
            }, Handler(mainLooper))
        } else {
            pixels.eraseColor(Color.WHITE)
            view.draw(Canvas(pixels))
            publish()
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        richGate.countDown()
        richReadings.forEach { it.close() }
        richReadings.clear()
        pairRooms.forEach { it.close() }
        pairRooms.clear()
        val room = liveRoom
        if (room != null) room.close() else buffer?.close()
        otherReplica?.close()
        retainedSource?.close()
        buffer = null
    }
}
