package org.hickorydocs.editor

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.graphics.Typeface
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Rect
import android.icu.text.BreakIterator
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.text.Selection
import android.text.Spanned
import android.text.SpannableString
import android.text.TextDirectionHeuristic
import android.text.StaticLayout
import android.text.Editable
import android.text.InputType
import android.text.TextWatcher
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputConnectionWrapper
import android.view.inputmethod.TextAttribute
import android.widget.EditText
import android.widget.Toast
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Modifier
import androidx.compose.ui.viewinterop.AndroidView
import java.text.Bidi
import kotlin.math.roundToInt
import kotlin.concurrent.thread

@Composable
fun RustEditor(
    buffer: EditorBuffer,
    modifier: Modifier = Modifier,
    softWrap: SoftWrap = SoftWrap.OFF,
    mounted: (RustEditorView) -> Unit = {},
) = RustEditor(buffer, modifier, allowSourceChange = { true }, softWrap = softWrap, mounted = mounted)

/** The host can refuse each mutation before Rust applies it and observe only committed changes. */
@Composable
fun RustEditor(
    buffer: EditorBuffer,
    modifier: Modifier = Modifier,
    allowSourceChange: (SourceChange) -> Boolean,
    onSourceChange: (SourceChange) -> Unit = {},
    softWrap: SoftWrap = SoftWrap.OFF,
    mounted: (RustEditorView) -> Unit = {},
) {
    val admit by rememberUpdatedState(allowSourceChange)
    val publish by rememberUpdatedState(onSourceChange)
    key(buffer) {
        AndroidView(
            factory = { context ->
                RustEditorView(context, buffer).also {
                    it.admitSourceChange = { change -> admit(change) }
                    it.didChangeSource = { change -> publish(change) }
                    it.setSoftWrap(softWrap)
                    mounted(it)
                }
            },
            modifier = modifier,
            onRelease = { it.release() },
            update = { it.setSoftWrap(softWrap) },
        )
    }
}

/** Apply the editor's default native paint and input settings to an EditText. */
fun configureSourceEdit(view: EditText) {
    view.contentDescription = "Source editor"
    view.inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or
        InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
    view.setHorizontallyScrolling(true)
    view.gravity = Gravity.TOP or Gravity.START
    view.typeface = Typeface.MONOSPACE
    view.textSize = 15f
}

private const val OVER_SCAN = 28L
private const val MAX_WINDOW_UNITS = 32_768L
private const val MAX_PAGE_MEASUREMENT_UNITS = 128 * 1024L

enum class SoftWrap { OFF, PROSE, CODE }

/** Directed selection in authored UTF-16 units. A collapsed caret can prefer the row before a wrap. */
data class SourceSelection(val anchor: Long, val caret: Long, val beforeWrap: Boolean = false) {
    fun touches(source: LongRange): Boolean = minOf(anchor, caret) <= source.last + 1 &&
        maxOf(anchor, caret) >= source.first
}

/** Authored rows and UTF-16 source units that intersect the native viewport. */
data class SourceViewport(val lines: LongRange, val offsets: LongRange)

enum class ReplicaUpdate { APPLIED, UNCHANGED, BUSY, REFUSED }

/** An exact source replacement, with a zero-based UTF-16 start offset. */
data class SourceChange(val start: Long, val removed: String, val inserted: String)

private class WrapMarker(val text: String)
private data class DisplayBreak(val offset: Int, val marker: WrapMarker)
private data class MeasuredWrap(val offsets: IntArray, val direction: Char? = null)

private class TextWindow(val first: Long, val last: Long, val start: Long, private val raw: String,
                         private val clippedCrlf: Boolean, private val clippedStart: Boolean = false,
                         private val clippedEnd: Boolean = false, breaks: List<DisplayBreak> = emptyList()) {
    data class Seam(val raw: Int, val start: Int, val end: Int, val marker: WrapMarker)
    private val crlf = mutableListOf<Int>()
    private val authoredRows = mutableListOf(0)
    private val seams = ArrayList<Seam>(breaks.size)
    val hasWraps get() = seams.isNotEmpty()

    private val authored = buildString(raw.length) {
        var i = 0
        while (i < raw.length) {
            val ch = raw[i++]
            if (ch == '\r' && i < raw.length && raw[i] == '\n') {
                crlf.add(length)
                append('\n')
                authoredRows.add(length)
                i++
            } else {
                append(if (ch == '\r') '\u240d' else ch)
                if (ch == '\n') authoredRows.add(length)
            }
        }
    }

    val text = if (breaks.isEmpty()) authored else buildString(authored.length + breaks.sumOf { it.marker.text.length }) {
        var previous = 0
        for ((at, marker) in breaks) {
            if (at <= previous || at >= authored.length) continue
            append(authored, previous, at)
            val start = length
            append(marker.text)
            seams.add(Seam(at, start, length, marker))
            previous = at
        }
        append(authored, previous, authored.length)
    }

    fun projected(indent: Int, limit: Int, measure: (String, SourceSpan) -> MeasuredWrap): TextWindow {
        val breaks = mutableListOf<DisplayBreak>()
        val spaces = " ".repeat(indent)
        for (index in authoredRows.indices) {
            if (index == 0 && clippedStart || index == authoredRows.lastIndex && clippedEnd) continue
            val at = authoredRows[index]
            val stop = authoredRows.getOrNull(index + 1)?.minus(1) ?: authored.length
            if (stop <= at || stop - at > MAX_WINDOW_UNITS) continue
            val next = authoredRows.getOrNull(index + 1) ?: authored.length
            val measured = measure(authored.substring(at, stop), SourceSpan(source(at), source(next)))
            if (measured.offsets.isEmpty()) continue
            val marker = "\n" + (measured.direction?.toString() ?: "") + spaces
            for (offset in measured.offsets) breaks.add(DisplayBreak(at + offset, WrapMarker(marker)))
        }
        if (breaks.isEmpty()) return this
        val projected = TextWindow(first, last, start, raw, clippedCrlf, clippedStart, clippedEnd, breaks)
        if (projected.text.length <= limit) return projected
        val cut = if (splitPair(projected.text, limit)) limit - 1 else limit
        val last = projected.sourceLine(cut)
        val firstEnding = authoredRows.getOrNull(1)?.minus(1)
        val keepsCrlf = clippedCrlf || last == first && firstEnding != null && crlf.firstOrNull() == firstEnding
        return TextWindow(first, last, start, raw.take((projected.source(cut) - start).toInt()),
            keepsCrlf, clippedStart, true, breaks)
    }

    fun widgetText(): CharSequence = if (!hasWraps) text else SpannableString(text).apply {
        for (seam in seams) setSpan(seam.marker, seam.start, seam.end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
    }

    fun retainingProjection(edited: Editable): TextWindow? {
        val markers = edited.getSpans(0, edited.length, WrapMarker::class.java).sortedBy(edited::getSpanStart)
        var extra = 0
        val breaks = markers.map { marker ->
            DisplayBreak(edited.getSpanStart(marker) - extra, marker).also { extra += marker.text.length }
        }
        return TextWindow(first, last, start, raw, clippedCrlf, clippedStart, clippedEnd, breaks)
            .takeIf { it.text.contentEquals(edited) }
    }

    private fun previousSeam(local: Int): Seam? {
        var low = 0
        var high = seams.size
        while (low < high) {
            val middle = (low + high) ushr 1
            if (seams[middle].start <= local) low = middle + 1 else high = middle
        }
        return seams.getOrNull(low - 1)
    }

    fun seam(local: Int): Seam? = previousSeam(local)?.takeIf { local <= it.end }

    private fun authoredOffset(local: Int): Int =
        previousSeam(local)?.let { it.raw + maxOf(0, local - it.end) } ?: local

    fun sourceLine(local: Int): Long {
        val raw = authoredOffset(local)
        val found = authoredRows.binarySearch(raw)
        return (first + if (found >= 0) found else -found - 2).coerceIn(first, last)
    }

    fun source(local: Int): Long {
        val display = authoredOffset(local)
        var low = 0
        var high = crlf.size
        while (low < high) {
            val middle = (low + high) ushr 1
            if (crlf[middle] < display) low = middle + 1 else high = middle
        }
        return start + display + low
    }

    fun local(offset: Long, beforeSeam: Boolean = false): Int? {
        var low = 0
        var high = text.length
        while (low < high) {
            val middle = (low + high) ushr 1
            if (source(middle) < offset) low = middle + 1 else high = middle
        }
        if (source(low) != offset) return null
        return if (beforeSeam) low else seam(low)?.end ?: low
    }

    fun selection(anchor: Int, caret: Int): SourceSelection = SourceSelection(
        source(anchor), source(caret), anchor == caret && seam(caret)?.start == caret,
    )

    fun localAnchor(selection: SourceSelection): Int? = local(
        selection.anchor,
        beforeSeam = if (selection.anchor == selection.caret) selection.beforeWrap else selection.anchor > selection.caret,
    )

    fun localCaret(selection: SourceSelection): Int? = local(
        selection.caret,
        beforeSeam = if (selection.anchor == selection.caret) selection.beforeWrap else selection.caret > selection.anchor,
    )

    fun replacement(text: String): String =
        if (crlf.isEmpty() && !clippedCrlf) text else text.replace("\n", "\r\n")
}

private data class Edit(val start: Int, val end: Int, val replacement: String)

private fun splitPair(value: String, offset: Int): Boolean =
    offset > 0 && offset < value.length && value[offset - 1].isHighSurrogate() && value[offset].isLowSurrogate()

private fun difference(before: String, after: String, target: IntArray?): Edit {
    if (target != null) {
        val (start, removed, added) = target
        val end = start + removed
        val newEnd = start + added
        if (start in 0..end && end <= before.length && start <= newEnd && newEnd <= after.length &&
            before.regionMatches(0, after, 0, start) &&
            before.length - end == after.length - newEnd &&
            before.regionMatches(end, after, newEnd, before.length - end) &&
            !splitPair(before, start) && !splitPair(after, start) &&
            !splitPair(before, end) && !splitPair(after, newEnd)
        ) return Edit(start, end, after.substring(start, newEnd))
    }
    var start = 0
    val common = minOf(before.length, after.length)
    while (start < common && before[start] == after[start]) start++
    if (splitPair(before, start) || splitPair(after, start)) start--
    var suffix = 0
    while (suffix < common - start && before[before.lastIndex - suffix] == after[after.lastIndex - suffix]) suffix++
    if (splitPair(before, before.length - suffix) || splitPair(after, after.length - suffix)) suffix--
    return Edit(start, before.length - suffix, after.substring(start, after.length - suffix))
}

data class SourceOccurrenceHighlight(val from: Long, val to: Long, val color: Int)

// The loaded window records its actual coverage after the UTF-16 cap.
class RustEditorView(context: Context, private val buffer: EditorBuffer) : EditText(context) {
    internal var roomDetached: (() -> Unit)? = null
    internal var roomCaretChanged: ((SourceSelection?) -> Unit)? = null
    private var peerCarets = emptyMap<UInt, Long>()
    private val peerPaint = Paint()
    private var secondaryBase: EditorSnapshot? = null
    private var secondarySelections = emptyList<SourceSelection>()
    private val secondaryPaint = Paint()
    private val secondaryPath = Path()
    private var occurrenceBase: EditorSnapshot? = null
    private var occurrenceCaret: Long? = null
    private var occurrenceHighlights = emptyList<SourceOccurrenceHighlight>()

    /** Paint authored ranges for this exact revision without altering the native primary selection. */
    fun presentSecondarySelections(expected: EditorSnapshot, ranges: List<SourceSelection>): Boolean {
        if (!active || !snapshot.matches(expected)) return false
        if (ranges.isEmpty() && secondarySelections.isEmpty()) return true
        if (ranges.any { !visibleBoundary(it.anchor) || !visibleBoundary(it.caret) }) return false
        if (secondaryBase === snapshot && secondarySelections == ranges) return true
        secondaryBase = snapshot.takeIf { ranges.isNotEmpty() }
        secondarySelections = ranges.toList()
        invalidate()
        return true
    }

    /** Draw provider highlights only for this source revision and caret. */
    fun presentOccurrences(expected: EditorSnapshot, caret: Long, marks: List<SourceOccurrenceHighlight>) {
        if (!active || !snapshot.matches(expected)) return
        val valid = marks.takeIf { isFocusedAt(caret) }.orEmpty().filter {
            it.from < it.to && visibleBoundary(it.from) && visibleBoundary(it.to)
        }
        if (occurrenceBase === snapshot && occurrenceCaret == caret && occurrenceHighlights == valid) return
        if (valid.isEmpty()) {
            clearOccurrences()
            return
        }
        occurrenceBase = snapshot
        occurrenceCaret = caret
        occurrenceHighlights = valid
        invalidate()
    }

    private fun isFocusedAt(caret: Long): Boolean {
        if (!hasFocus() || hasSourceComposition) return false
        val selected = sourceSelection()
        return selected.anchor == caret && selected.caret == caret
    }

    private fun clearOccurrences() {
        if (occurrenceHighlights.isEmpty()) return
        occurrenceBase = null
        occurrenceCaret = null
        occurrenceHighlights = emptyList()
        invalidate()
    }

    internal fun setRoomCarets(carets: Map<UInt, Long>) {
        if (peerCarets == carets) return
        peerCarets = carets
        invalidate()
    }

    override fun onDraw(canvas: Canvas) {
        val textLayout = layout
        val showSecondary = secondaryBase === snapshot && composition == null &&
            BaseInputConnection.getComposingSpanStart(editableText) < 0
        val showOccurrences = occurrenceBase === snapshot && occurrenceCaret?.let(::isFocusedAt) == true
        if ((showSecondary || showOccurrences) && textLayout != null) {
            val saved = clipTextViewport(canvas)
            if (showOccurrences) drawOccurrences(canvas, textLayout)
            if (showSecondary) drawSecondarySelections(canvas, textLayout)
            canvas.restoreToCount(saved)
        }
        super.onDraw(canvas)
        if (peerCarets.isEmpty() || textLayout == null) return
        val saved = clipTextViewport(canvas)
        for ((client, offset) in peerCarets) {
            val local = window.local(offset) ?: continue
            val row = textLayout.getLineForOffset(local)
            val x = totalPaddingLeft + textLayout.getPrimaryHorizontal(local)
            val y = totalPaddingTop + textLayout.getLineTop(row)
            val bottom = totalPaddingTop + textLayout.getLineBottom(row)
            peerPaint.color = when ((client % 3u).toInt()) {
                0 -> Color.rgb(11, 101, 180)
                1 -> Color.rgb(150, 41, 126)
                else -> Color.rgb(5, 120, 86)
            }
            canvas.drawRect(x, y.toFloat(), x + resources.displayMetrics.density * 2, bottom.toFloat(), peerPaint)
        }
        canvas.restoreToCount(saved)
    }

    private fun clipTextViewport(canvas: Canvas): Int {
        val saved = canvas.save()
        canvas.clipRect(scrollX + totalPaddingLeft, scrollY + totalPaddingTop,
            scrollX + width - totalPaddingRight, scrollY + height - totalPaddingBottom)
        return saved
    }

    private fun drawSecondarySelections(canvas: Canvas, textLayout: android.text.Layout) {
        val start = window.source(0)
        val end = window.source(window.text.length)
        val saved = canvas.save()
        canvas.translate(totalPaddingLeft.toFloat(), totalPaddingTop.toFloat())
        for (range in secondarySelections) {
            if (range.anchor == range.caret) {
                val at = window.local(range.caret, range.beforeWrap) ?: continue
                val row = textLayout.getLineForOffset(at)
                val x = textLayout.getPrimaryHorizontal(at)
                secondaryPaint.color = highlightColor or Color.BLACK
                canvas.drawRect(x, textLayout.getLineTop(row).toFloat(),
                    x + resources.displayMetrics.density * 2, textLayout.getLineBottom(row).toFloat(), secondaryPaint)
            } else {
                val from = maxOf(start, minOf(range.anchor, range.caret))
                val to = minOf(end, maxOf(range.anchor, range.caret))
                if (from >= to) continue
                val left = window.local(from) ?: continue
                val right = window.local(to, beforeSeam = true) ?: continue
                secondaryPath.reset()
                textLayout.getSelectionPath(left, right, secondaryPath)
                secondaryPaint.color = highlightColor
                canvas.drawPath(secondaryPath, secondaryPaint)
            }
        }
        canvas.restoreToCount(saved)
    }

    private fun drawOccurrences(canvas: Canvas, textLayout: android.text.Layout) {
        val start = window.source(0)
        val end = window.source(window.text.length)
        val saved = canvas.save()
        canvas.translate(totalPaddingLeft.toFloat(), totalPaddingTop.toFloat())
        for (mark in occurrenceHighlights) {
            val from = maxOf(start, mark.from)
            val to = minOf(end, mark.to)
            if (from >= to) continue
            val left = window.local(from) ?: continue
            val right = window.local(to, beforeSeam = true) ?: continue
            secondaryPath.reset()
            textLayout.getSelectionPath(left, right, secondaryPath)
            secondaryPaint.color = mark.color
            canvas.drawPath(secondaryPath, secondaryPaint)
        }
        canvas.restoreToCount(saved)
    }
    internal fun ownsBuffer(candidate: EditorBuffer): Boolean = active && buffer === candidate
    internal data class SelectionGroupChange(
        val before: List<SourceSelection>,
        val after: List<SourceSelection>,
    )

    internal data class SourceEdit(
        val changes: List<SourceChange>,
        val before: SourceSelection,
        val after: SourceSelection,
        val selectionGroup: SelectionGroupChange? = null,
    ) {
        fun inverse(): List<SourceChange> {
            var shift = 0L
            return changes.map { change ->
                SourceChange(change.start + shift, change.inserted, change.removed).also {
                    shift += change.inserted.length - change.removed.length
                }
            }
        }
    }

    private var wrapPolicy = SoftWrap.OFF
    private var requestedWrap = SoftWrap.OFF
    private var rewrapAfterComposition = false
    private data class ReadingAnchor(val offset: Long, val inset: Int)
    private var pendingReadingAnchor: ReadingAnchor? = null
    private class CompositionDraft(val before: SourceSelection) {
        var firstTarget: IntArray? = null
    }
    private var composition: CompositionDraft? = null
    private var inputConnectionGeneration = 0L
    private var wrapWidth = 0
    private var wrapPaint: Paint? = null
    private var wrapDirection: TextDirectionHeuristic? = null
    private val wrapCache = LinkedHashMap<Pair<String, Long?>, MeasuredWrap>()
    private var wrapCacheUnits = 0
    private var codeIndexRevision: EditorSnapshot? = null
    private var codeIndex = 0L
    private var codeIndexPending = false
    private var snapshot = buffer.snapshot()
    private var window = readWindow(0, minOf(snapshot.lineCount - 1, OVER_SCAN * 2), 0)
    private var parked: SourceSelection? = null
    private var active = false
    private var installing = false
    private var target: IntArray? = null
    private var priorSelection: SourceSelection? = null
    private var inputSelection: SourceSelection? = null
    class SourceHistory internal constructor(internal val owner: EditorBuffer) {
        internal val edits = mutableListOf<SourceEdit>()
        internal var position = 0
        internal var savedPosition: Int? = null
        val isAtSavedPosition get() = position == savedPosition
        fun markSavedPosition() { savedPosition = position }
    }

    private var journal = SourceHistory(buffer)
    private val history get() = journal.edits
    private var historyPosition: Int
        get() = journal.position
        set(value) { journal.position = value }

    fun retainSourceHistory(): SourceHistory = journal

    /** The host has confirmed that the current source equals its saved baseline. */
    fun markCurrentSourceSaved() {
        journal.markSavedPosition()
    }

    /** Reattach history only to a new view over the same workspace document. */
    fun restoreSourceHistory(saved: SourceHistory): Boolean {
        if (saved.owner !== buffer || history.isNotEmpty()) return false
        journal = saved
        return true
    }
    private var scrollQueued = false
    private var layoutGeneration = 0L
    private data class PendingViewport(val generation: Long, val line: Long, val inset: Int)
    private var pendingViewport: PendingViewport? = null
    private data class PlainResize(val revision: EditorSnapshot, val generation: Long,
                                   val selection: SourceSelection, val x: Int, val y: Int)
    private var plainResize: PlainResize? = null
    private fun PlainResize.current(): Boolean = active && revision === snapshot &&
        generation == layoutGeneration && selection == sourceSelection() && wrapPolicy == SoftWrap.OFF

    private var reportingSelection = false
    private var inSourceCallback = false
    private var restoringRejectedEdit = false
    private var pendingWrapSelection: SourceSelection? = null
    internal var admitSourceChange: (SourceChange) -> Boolean = { true }
    internal var didChangeSource: (SourceChange) -> Unit = {}
    var onSourceSelectionChange: ((SourceSelection) -> Unit)? = null
    /** One notification per multi-range commit, with offsets in its previous revision. */
    var onSourceTransaction: ((List<SourceChange>) -> Unit)? = null
    /** Null leaves a single-selection input to Android. False refuses a grouped commit. */
    var commitSelectionInput: ((String) -> Boolean?)? = null
    /** Use the same admission result for an unmodified backward or forward delete. */
    var deleteSelectionInput: ((backward: Boolean) -> Boolean?)? = null
    var onNativeCompositionStart: (() -> Unit)? = null
    var onTypedSourceInsertion: ((String) -> Unit)? = null
    var handleSourceKeyDown: ((KeyEvent) -> Boolean)? = null
    /** The exact group after a source transaction, in authored offsets. */
    var onSourceSelectionGroupChange: ((List<SourceSelection>) -> Unit)? = null
    /** Guard live replay against the host's current source and write authority. */
    var admitReplicaHistoryReplay: () -> Boolean = { true }
    /** A causal replay can change several disjoint ranges in one revision. */
    var onReplicaHistoryReplay: (() -> Unit)? = null

    init {
        configureSourceEdit(this)
        // API 35's ink-bounds line breaker can repeatedly scan an oversized
        // Unicode run. Retain native shaping with advance-width layout.
        if (Build.VERSION.SDK_INT >= 35) setUseBoundsForWidth(false)
        setText(window.text)
        addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) {
                priorSelection = if (!installing && active) inputSelection ?: sourceSelection() else null
            }

            override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) {
                target = if (installing) null else intArrayOf(start, before, count)
            }

            override fun afterTextChanged(s: Editable?) {
                if (installing || !active || s == null) return
                val draft = composition
                if (draft == null) commit(s)
                else {
                    if (draft.firstTarget == null) draft.firstTarget = target
                    priorSelection = null
                    target = null
                }
            }
        })
        active = true
    }

    val sourceLineCount: Long get() = snapshot.lineCount

    fun readSourceLine(line: Long): String? = snapshot.readLine(line)

    /** Zero-based line and UTF-16 column in the retained source. */
    fun sourcePosition(offset: Long): Pair<Long, Long>? {
        if (!active) return null
        val line = snapshot.lineAt(offset) ?: return null
        val start = snapshot.line(line)?.start ?: return null
        return line to (offset - start)
    }

    val firstVisibleSourceLine: Long get() = topLine()
    val firstVisibleSourceLineInset: Int
        get() = layout?.let { rows ->
            val native = if (window.hasWraps) nativeRow(topLine(), rows) else rows.getLineForVertical(scrollY)
            scrollY - rows.getLineTop(native)
        } ?: 0

    private fun nativeRow(line: Long, rows: android.text.Layout): Int {
        val relative = (line - window.first).toInt().coerceIn(0, rows.lineCount - 1)
        if (!window.hasWraps) return relative
        val offset = snapshot.line(line)?.start?.let { window.local(it) } ?: return relative
        return rows.getLineForOffset(offset.coerceAtMost(rows.text.length))
    }

    /** Conservative source bounds for preview lookup before exact pixel checks. */
    fun visibleSourceViewport(base: EditorSnapshot): SourceViewport? {
        if (!canUseSnapshot(base) || height == 0) return null
        val rows = layout ?: return null
        if (rows.text.length != window.text.length || rows.height == 0) return null
        val top = scrollY - totalPaddingTop
        val bottom = top + height - 1
        if (bottom < 0 || top >= rows.height) return null
        val firstRow = rows.getLineForVertical(top.coerceAtLeast(0))
        val lastRow = rows.getLineForVertical(bottom.coerceAtMost(rows.height - 1))
        val start = rows.getLineStart(firstRow)
        val lastStart = rows.getLineStart(lastRow)
        val end = rows.getLineEnd(lastRow)
        return SourceViewport(window.sourceLine(start)..window.sourceLine(lastStart),
            window.source(start) until window.source(end))
    }

    /** Pixel origin for a complete row currently projected in the native viewport. */
    fun visibleSourceLineTop(line: Long): Int? {
        if (!active || line !in window.first..window.last) return null
        val rows = layout ?: return null
        val local = nativeRow(line, rows)
        if (local !in 0 until rows.lineCount) return null
        val y = totalPaddingTop + rows.getLineTop(local) - scrollY
        return y.takeIf { it >= 0 && it + lineHeight <= height }
    }

    fun revealsInlineSource(source: LongRange): Boolean = sourceSelection().touches(source)

    val hasSourceComposition: Boolean
        get() = composition != null || BaseInputConnection.getComposingSpanStart(editableText) >= 0

    /** The native scroller can put the line-end caret on the right clipping edge.
     *  Anchor its popup one pixel inside that edge so an end-of-line offer stays usable. */
    fun visibleSourceCaretRect(): Rect? {
        if (!active || !hasFocus() || hasSourceComposition || parked != null ||
            pendingWrapSelection != null || selectionStart < 0 || selectionStart != selectionEnd) return null
        val rows = layout ?: return null
        if (rows.text.length != window.text.length || selectionStart > rows.text.length) return null
        val row = rows.getLineForOffset(selectionStart)
        val x = (rows.getPrimaryHorizontal(selectionStart) + totalPaddingLeft - scrollX).toInt()
        val y = totalPaddingTop - scrollY
        val top = rows.getLineTop(row) + y
        val bottom = rows.getLineBottom(row) + y
        val right = width - totalPaddingRight
        if (right <= totalPaddingLeft || x < totalPaddingLeft || x > right || top < 0 || bottom > height) return null
        val left = minOf(x, right - 1)
        return Rect(left, top, left + 1, bottom)
    }

    /** Native bounds for a fully visible left-to-right source span. */
    fun visibleInlineSourceRect(base: EditorSnapshot, source: LongRange): Rect? {
        if (source.isEmpty() || !canUseSnapshot(base)) return null
        val end = source.last + 1
        val start = window.local(source.first) ?: return null
        val stop = window.local(end, beforeSeam = true) ?: return null
        val rows = layout ?: return null
        if (start >= stop) return null
        val row = rows.getLineForOffset(start)
        if (rows.getLineForOffset(stop - 1) != row || rows.getParagraphDirection(row) != 1 ||
            (start until stop).any { rows.isRtlCharAt(it) }) return null
        val x = totalPaddingLeft - scrollX
        val left = kotlin.math.floor(rows.getPrimaryHorizontal(start) + x).toInt()
        val right = kotlin.math.ceil(rows.getPrimaryHorizontal(stop) + x).toInt()
        val top = totalPaddingTop + rows.getLineTop(row) - scrollY
        val bottom = top + rows.getLineBottom(row) - rows.getLineTop(row)
        return Rect(left, top, right, bottom).takeIf {
            left >= totalPaddingLeft && right > left && right <= width - totalPaddingRight && top >= 0 && bottom <= height
        }
    }

    fun replaceMarkdownCell(base: EditorSnapshot, cell: EditorMarkdownCell, replacement: String): Boolean {
        val start = cell.start ?: return false
        val end = cell.end ?: return false
        if (!canUseSnapshot(base) || base.read(start, end) != cell.text || !Charsets.UTF_8.newEncoder().canEncode(replacement)) return false
        val literal = try { NativeEditor.literalMarkdownCell(replacement.toByteArray(Charsets.UTF_8)) }
            catch (_: UnsatisfiedLinkError) { false }
        if (!literal) return false
        val selection = sourceSelection()
        fun shift(offset: Long) = when {
            offset <= start -> offset
            offset >= end -> offset + replacement.length - (end - start)
            else -> start + replacement.length
        }
        return replaceSourceMany(base, listOf(SourceReplacement(start, end, replacement)),
            SourceSelection(shift(selection.anchor), shift(selection.caret)))
    }

    private class LiteralFontSpan : android.text.style.MetricAffectingSpan() {
        override fun updateDrawState(paint: android.text.TextPaint) { paint.typeface = Typeface.MONOSPACE }
        override fun updateMeasureState(paint: android.text.TextPaint) { paint.typeface = Typeface.MONOSPACE }
    }
    private var typographySnapshot: EditorSnapshot? = null
    private var literalRanges = emptyList<LongRange>()

    fun presentLiteralFont(expected: EditorSnapshot, ranges: List<LongRange>) {
        if (!snapshot.matches(expected)) return
        typographySnapshot?.close()
        typographySnapshot = if (ranges.isEmpty()) null else buffer.snapshot()
        literalRanges = ranges
        paintLiteralFont()
    }

    private fun paintLiteralFont() {
        val editable = text ?: return
        if (composition != null) return
        editable.getSpans(0, editable.length, LiteralFontSpan::class.java).forEach(editable::removeSpan)
        if (typographySnapshot?.matches(snapshot) != true) return
        val stop = window.source(window.text.length)
        for (range in literalRanges) {
            if (range.last < window.start) continue
            if (range.first >= stop) break
            val from = window.local(maxOf(range.first, window.start)) ?: continue
            val to = window.local(minOf(range.last + 1, stop), beforeSeam = true) ?: continue
            if (from < to) editable.setSpan(LiteralFontSpan(), from, to, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
    }

    private class AuthorshipSpan(color: Int) : android.text.style.ForegroundColorSpan(color)
    private var authorshipSnapshot: EditorSnapshot? = null
    private var authorshipRanges = emptyList<LongRange>()
    private var authorshipColor = 0

    /** Paint a verified snapshot without replacing the native editable window. */
    fun presentAuthorship(expected: EditorSnapshot, ranges: List<LongRange>, color: Int) {
        if (!snapshot.matches(expected)) return
        if (authorshipSnapshot?.matches(snapshot) == true && authorshipRanges == ranges && authorshipColor == color) return
        if (authorshipSnapshot == null && ranges.isEmpty()) return
        authorshipSnapshot?.close()
        authorshipSnapshot = if (ranges.isEmpty()) null else buffer.snapshot()
        authorshipRanges = ranges
        authorshipColor = color
        paintAuthorship()
    }

    private fun paintAuthorship() {
        val editable = text ?: return
        editable.getSpans(0, editable.length, AuthorshipSpan::class.java).forEach(editable::removeSpan)
        if (authorshipSnapshot?.matches(snapshot) != true || composition != null) return
        val stop = window.source(window.text.length)
        for (range in authorshipRanges) {
            if (range.last < window.start) continue
            if (range.first >= stop) break
            val from = window.local(maxOf(range.first, window.start)) ?: continue
            val to = window.local(minOf(range.last + 1, stop), beforeSeam = true) ?: continue
            if (from < to) editable.setSpan(AuthorshipSpan(authorshipColor), from, to, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
    }

    fun sourceSnapshot(): EditorSnapshot = buffer.snapshot()

    internal fun stageReplicaPreview(expected: EditorSnapshot, clientID: UInt,
                                     emit: (ByteArray) -> Unit): EditorBuffer? {
        if (!canUseSnapshot(expected) || expected.byteLength !in 0L..(4 * 1024 * 1024L)) return null
        if (!buffer.stageSavedSnapshot(expected, clientID, emit)) return null
        // The preview is a saved baseline. A prior local observation or
        // correction of that baseline must not become an edit in the room.
        clearSourceHistory()
        return buffer
    }

    /** Merge on the UI thread. Retry a busy update after the current native input event. */
    fun applyReplicaUpdate(update: ByteArray): ReplicaUpdate {
        if (!active || !buffer.isReplica) return ReplicaUpdate.REFUSED
        if (!canUseSnapshot(snapshot)) return ReplicaUpdate.BUSY
        if (buffer.hasSavedPreview) return replicaResult(buffer.applyUpdate(update))
        return applyReplicaChange { buffer.applyUpdate(update) }
    }

    private fun replicaResult(result: Int): ReplicaUpdate = when (result) {
        1 -> ReplicaUpdate.APPLIED
        0 -> ReplicaUpdate.UNCHANGED
        else -> ReplicaUpdate.REFUSED
    }

    private fun applyReplicaChange(mutate: () -> Int): ReplicaUpdate {
        val before = sourceSelection()
        // Frames can arrive together, before Android lays out the last window.
        // Anchor the source viewport that was requested for that window.
        val pending = pendingViewport?.takeIf { it.generation == layoutGeneration }
        val top = pending?.line ?: topLine()
        val inset = pending?.inset ?: firstVisibleSourceLineInset
        val hasSource = snapshot.length > 0
        val start = before.anchor <= before.caret
        val anchor = if (hasSource) buffer.anchor(snapshot, before.anchor, start) else null
        val caret = if (before.anchor == before.caret) anchor
            else buffer.anchor(snapshot, before.caret, !start)
        val viewport = if (hasSource) snapshot.line(top)?.let { buffer.anchor(snapshot, it.start, true) } else null
        val result = replicaResult(mutate())
        if (result != ReplicaUpdate.APPLIED) return result
        snapshot.close()
        snapshot = buffer.snapshot()

        fun translated(relative: ByteArray?, offset: Long, right: Boolean): Long {
            var result = (relative?.let(buffer::resolve) ?: offset).coerceIn(0, snapshot.length)
            if (snapshot.lineAt(result) == null || splitsCrlf(result)) result += if (right) 1 else -1
            return result
        }
        val anchorOffset = translated(anchor, before.anchor, start)
        val caretOffset = if (before.anchor == before.caret) anchorOffset else translated(caret, before.caret, !start)
        val newTop = viewport?.let(buffer::resolve)?.let(snapshot::lineAt)
            ?: top.coerceIn(0, snapshot.lineCount - 1)
        pageLayout = null
        install(newTop, before.copy(anchor = anchorOffset, caret = caretOffset), topInset = inset, restoreDirection = true)
        return ReplicaUpdate.APPLIED
    }

    internal fun admitReplicaPreview(): Boolean {
        if (!buffer.hasSavedPreview) return true
        if (!buffer.admitSavedPreview()) return false
        snapshot.close()
        snapshot = buffer.snapshot()
        pageLayout = null
        return true
    }

    private fun clearSourceHistory() {
        history.clear()
        historyPosition = 0
        journal.savedPosition = null
    }

    /** Install a directed selection only while its source snapshot is current. */
    fun selectSource(base: EditorSnapshot, selection: SourceSelection): Boolean {
        if (!canUseSnapshot(base) || !visibleBoundary(selection.anchor) || !visibleBoundary(selection.caret)) return false
        installNearSelection(selection, restoreDirection = true)
        return true
    }

    /** Apply exact source text against a retained revision and record it in editor history. */
    fun replaceSource(base: EditorSnapshot, start: Long, end: Long, replacement: String): Boolean {
        if (!canUseSnapshot(base) || !canEditSource() || !visibleBoundary(start) || !visibleBoundary(end)) return false
        val range = SourceSpan(start, end)
        val original = snapshot.read(range) ?: return false
        val before = sourceSelection()
        val change = SourceChange(start, original, replacement)
        if (original != replacement && !writeSource(change)) return false
        val caret = start + replacement.length
        val projected = if (splitsCrlf(caret)) caret + 1 else caret
        val after = SourceSelection(projected, projected)
        if (original != replacement) record(SourceEdit(listOf(change), before, after))
        installNearSelection(after)
        if (original != replacement) publishSourceChange(change)
        return true
    }

    /** Record one undo step for sorted ranges. Use the requested result selection if it fits. */
    fun replaceSourceMany(
        base: EditorSnapshot,
        replacements: List<SourceReplacement>,
        resultSelection: SourceSelection? = null,
    ): Boolean = replaceSourceMany(base, replacements, resultSelection, groupBefore = null)

    /** Replace the current primary and secondary selections with one local history entry. */
    fun replaceSourceSelections(base: EditorSnapshot, replacements: List<SourceReplacement>): Boolean {
        if (replacements.size !in 2..256) return false
        val primary = sourceSelection()
        val first = replacements.first()
        if (selectionRange(primary) != SourceSpan(first.start, first.end)) return false
        val original = listOf(primary) + replacements.drop(1).map { SourceSelection(it.start, it.end) }
        return replaceSourceMany(base, replacements, resultSelection = null, groupBefore = original)
    }

    fun deleteSourceSelections(base: EditorSnapshot, selections: List<SourceSelection>, backward: Boolean): Boolean {
        if (!canUseSnapshot(base) || !canEditSource() || selections.size !in 2..256 ||
            selections.first() != sourceSelection()) return false
        val graphemes = BreakIterator.getCharacterInstance()
        var segmentedRow: SourceSpan? = null
        val deletions = ArrayList<SourceSpan>(selections.size)
        var through = 0L
        for (selected in selections) {
            val span = selectionRange(selected)
            if (span.start < through || !visibleBoundary(span.start) || !visibleBoundary(span.end)) return false
            through = span.end
            if (span.start != span.end) {
                deletions.add(span)
                continue
            }
            val at = span.start
            val line = snapshot.lineAt(at) ?: return false
            val containing = snapshot.line(line) ?: return false
            val row = if (backward && at == containing.start && line > 0) snapshot.line(line - 1) ?: return false
                      else containing
            if (row != segmentedRow) {
                graphemes.setText(snapshot.read(row) ?: return false)
                segmentedRow = row
            }
            val position = (at - row.start).toInt()
            val onBoundary = graphemes.isBoundary(position)
            val start = if (backward || !onBoundary) graphemes.preceding(position) else position
            val end = if (!backward || !onBoundary) graphemes.following(position) else position
            deletions.add(if (start == BreakIterator.DONE || end == BreakIterator.DONE) span
                          else SourceSpan(row.start + start, row.start + end))
        }
        if (deletions.all { it.start == it.end }) return true
        val merged = ArrayList<SourceReplacement>(deletions.size)
        for (span in deletions.sortedBy { it.start }) {
            val previous = merged.lastOrNull()
            if (previous != null && span.start <= previous.end) {
                merged[merged.lastIndex] = previous.copy(end = maxOf(previous.end, span.end))
            } else {
                merged.add(SourceReplacement(span.start, span.end, ""))
            }
        }
        return replaceSourceMany(base, merged, resultSelection = null, groupBefore = selections.toList())
    }

    private fun replaceSourceMany(
        base: EditorSnapshot,
        replacements: List<SourceReplacement>,
        resultSelection: SourceSelection?,
        groupBefore: List<SourceSelection>?,
    ): Boolean {
        if (!canUseSnapshot(base) || !canEditSource()) return false
        val before = sourceSelection()
        val changes = ArrayList<SourceChange>(replacements.size)
        var through = 0L
        for (replacement in replacements) {
            val (start, end, text) = replacement
            if (start < through || end < start || !visibleBoundary(start) || !visibleBoundary(end)) return false
            val removed = snapshot.read(SourceSpan(start, end)) ?: return false
            if (removed != text) changes.add(SourceChange(start, removed, text))
            through = end
        }
        val first = changes.firstOrNull()
        if (first == null) {
            val selected = if (groupBefore != null) replacementCarets(replacements).first() else resultSelection
            return selected == null || selectSource(base, selected)
        }
        if (!writeSourceChanges(changes)) return false
        val caret = first.start + first.inserted.length
        val boundary = if (splitsCrlf(caret)) caret + 1 else caret
        val group = groupBefore?.let { SelectionGroupChange(it, replacementCarets(replacements)) }
        val requested = group?.after?.first() ?: resultSelection
        val after = requested?.takeIf { visibleBoundary(it.anchor) && visibleBoundary(it.caret) }
            ?: SourceSelection(boundary, boundary)
        record(SourceEdit(changes, before, after, group))
        installNearSelection(after)
        publishSourceChanges(changes)
        group?.let { publishSelectionGroup(it.after) }
        return true
    }

    private fun replacementCarets(replacements: List<SourceReplacement>): List<SourceSelection> {
        var delta = 0L
        return replacements.map { replacement ->
            val at = replacement.start + delta + replacement.text.length
            delta += replacement.text.length - (replacement.end - replacement.start)
            val boundary = if (splitsCrlf(at)) at + 1 else at
            SourceSelection(boundary, boundary)
        }.distinct()
    }

    private fun canUseSnapshot(base: EditorSnapshot): Boolean =
        active && !installing && !inSourceCallback && !restoringRejectedEdit &&
            composition == null &&
            BaseInputConnection.getComposingSpanStart(text) < 0 &&
            snapshot.matches(base) && buffer.snapshot().use { it.matches(base) }

    private fun splitsCrlf(offset: Long): Boolean =
        offset > 0 && offset < snapshot.length && snapshot.read(SourceSpan(offset - 1, offset + 1)) == "\r\n"

    private fun visibleBoundary(offset: Long): Boolean = snapshot.lineAt(offset) != null && !splitsCrlf(offset)

    fun revealSourceOffset(offset: Long): Boolean {
        if (!active) return false
        val line = snapshot.lineAt(offset) ?: return false
        if (splitsCrlf(offset)) return false
        install(line, SourceSelection(offset, offset), followCaret = true)
        return parked == null
    }

    fun scrollToSourceLine(line: Long, moveCaret: Boolean = false, inset: Int = 0) {
        if (!active) return
        val top = line.coerceIn(0, snapshot.lineCount - 1)
        val offset = snapshot.line(top)?.start ?: return
        install(top, if (moveCaret) SourceSelection(offset, offset) else sourceSelection(),
            followCaret = moveCaret, topInset = inset.coerceIn(0, maxOf(0,
                if (wrapPolicy == SoftWrap.OFF) lineHeight - 1 else layout?.height ?: height)), restoreDirection = true)
    }

    internal fun release() {
        active = false
        retireCodeIndex()
        authorshipSnapshot?.close()
        authorshipSnapshot = null
        typographySnapshot?.close()
        typographySnapshot = null
        snapshot.close()
        val detach = roomDetached
        roomDetached = null
        detach?.invoke()
    }

    private fun readWindow(first: Long, last: Long, start: Long, limit: Long = MAX_WINDOW_UNITS,
                           wrap: Boolean = true): TextWindow {
        val requestedEnd = snapshot.line(last)?.end ?: snapshot.length
        var stop = minOf(requestedEnd, start + limit)
        var raw = snapshot.read(SourceSpan(start, stop))
        if (raw == null && stop > start) raw = snapshot.read(SourceSpan(start, --stop))
        if (raw?.endsWith('\r') == true && stop < snapshot.length &&
            snapshot.read(SourceSpan(stop, stop + 1)) == "\n"
        ) {
            raw = raw.dropLast(1)
            stop--
        }
        val actualLast = minOf(last, snapshot.lineAt(stop) ?: first)
        val head = snapshot.line(first)
        val clippedCrlf = head != null && stop < head.end && head.end - head.start >= 2 &&
            snapshot.read(SourceSpan(head.end - 2, head.end)) == "\r\n"
        val window = TextWindow(first, actualLast, start, raw.orEmpty(), clippedCrlf,
            clippedStart = head != null && start > head.start, clippedEnd = stop < requestedEnd)
        return if (!wrap || wrapPolicy == SoftWrap.OFF) window else projectWrap(window, limit.toInt())
    }

    fun setSoftWrap(policy: SoftWrap) {
        requestedWrap = policy
        if (!active || wrapPolicy == policy) return
        refreshWrap()
    }

    private fun refreshWrap() {
        if (!active) return
        if (composition != null || BaseInputConnection.getComposingSpanStart(editableText) >= 0) {
            rewrapAfterComposition = true
            return
        }
        rewrapAfterComposition = false
        val inset = firstVisibleSourceLineInset
        val reading = if (requestedWrap == SoftWrap.OFF) null else pendingReadingAnchor ?: readingAnchor()
        val top = reading?.let { snapshot.lineAt(it.offset) } ?: topLine()
        if (wrapPolicy != requestedWrap) {
            clearWrapCache()
            if (requestedWrap != SoftWrap.CODE) retireCodeIndex()
        }
        wrapPolicy = requestedWrap
        pageLayout = null
        install(top, sourceSelection(), topInset = if (wrapPolicy == SoftWrap.OFF) {
            inset.coerceIn(0, maxOf(0, lineHeight - 1))
        } else inset, restoreDirection = true, reading = reading)
    }

    private fun readingAnchor(): ReadingAnchor? {
        val rows = layout ?: return null
        if (rows.text.length != window.text.length) return null
        val y = scrollY - totalPaddingTop
        val row = rows.getLineForVertical(y.coerceAtLeast(0))
        return ReadingAnchor(window.source(rows.getLineStart(row)), y - rows.getLineTop(row))
    }

    private fun anchorBeforeMeasure(): ReadingAnchor? =
        if (active && !installing && wrapPolicy != SoftWrap.OFF && pendingReadingAnchor == null &&
            composition == null && BaseInputConnection.getComposingSpanStart(editableText) < 0
        ) readingAnchor() else null

    override fun setTextSize(unit: Int, size: Float) {
        val anchor = anchorBeforeMeasure()
        val previousSize = textSize
        super.setTextSize(unit, size)
        if (anchor != null && textSize != previousSize) pendingReadingAnchor = anchor
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val anchor = anchorBeforeMeasure()
        val previousWidth = width
        if (active && !installing && wrapPolicy == SoftWrap.OFF && width > 0 && height > 0 &&
            composition == null && BaseInputConnection.getComposingSpanStart(editableText) < 0 &&
            android.view.View.MeasureSpec.getSize(widthMeasureSpec) != width
        ) {
            if (plainResize?.current() != true)
                plainResize = PlainResize(snapshot, layoutGeneration, sourceSelection(), scrollX, scrollY)
        }
        super.onMeasure(widthMeasureSpec, heightMeasureSpec)
        if (anchor != null && measuredWidth != previousWidth) pendingReadingAnchor = anchor
    }

    override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
        super.onLayout(changed, left, top, right, bottom)
        if (active && !installing && wrapPolicy == SoftWrap.OFF) {
            val retained = plainResize ?: return
            post {
                if (plainResize === retained) {
                    plainResize = null
                    if (retained.current()) {
                        installing = true
                        try { scrollTo(retained.x, retained.y) } finally { installing = false }
                    }
                }
            }
            return
        }
        if (!active || installing || wrapPolicy == SoftWrap.OFF) return
        if (wrapMetricsMatch(wrapWidthUnits())) {
            pendingReadingAnchor = null
            return
        }
        post {
            if (active && wrapPolicy != SoftWrap.OFF && !wrapMetricsMatch(wrapWidthUnits())) refreshWrap()
        }
    }

    private fun wrapWidthUnits(): Int =
        ((width - totalPaddingLeft - totalPaddingRight) * 64L).coerceIn(0, Int.MAX_VALUE.toLong()).toInt()

    @Suppress("DEPRECATION")
    private fun wrapMetricsMatch(width: Int): Boolean {
        val previous = wrapPaint ?: return false
        if (width != wrapWidth) return false
        if (Build.VERSION.SDK_INT >= 29 && wrapDirection != textDirectionHeuristic) return false
        if (Build.VERSION.SDK_INT >= 28) return paint.equalsForTextMeasurement(previous)
        // Earlier Android versions do not expose the native comparison.
        return previous.typeface == paint.typeface && previous.textSize == paint.textSize &&
            previous.textScaleX == paint.textScaleX && previous.textSkewX == paint.textSkewX &&
            previous.letterSpacing == paint.letterSpacing && previous.flags == paint.flags &&
            previous.hinting == paint.hinting && previous.textLocales == paint.textLocales &&
            previous.isElegantTextHeight == paint.isElegantTextHeight &&
            previous.fontFeatureSettings == paint.fontFeatureSettings &&
            previous.fontVariationSettings == paint.fontVariationSettings
    }

    private fun clearWrapCache() {
        wrapCache.clear()
        wrapCacheUnits = 0
    }

    private fun retireCodeIndex() {
        if (codeIndex != 0L) NativeEditor.closeCodeIndex(codeIndex)
        codeIndexRevision = null
        codeIndex = 0
    }

    private fun indexCode(source: EditorSnapshot): Long = try {
        NativeEditor.indexCode(source.handle)
    } catch (_: UnsatisfiedLinkError) { 0 }

    private fun currentCodeIndex(): Long {
        if (snapshot === codeIndexRevision) return codeIndex
        retireCodeIndex()
        if (snapshot.lineCount <= 1) return 0
        if (snapshot.length <= 262_144L) {
            codeIndexRevision = snapshot
            codeIndex = indexCode(snapshot)
            clearWrapCache()
            return codeIndex
        }
        if (codeIndexPending) return 0
        val revision = snapshot
        val source = buffer.snapshot()
        val main = Handler(Looper.getMainLooper())
        codeIndexPending = true
        thread(isDaemon = true, name = "Hickory code wrap") {
            val built = source.use(::indexCode)
            if (!main.post {
                    codeIndexPending = false
                    if (!active || wrapPolicy != SoftWrap.CODE || revision !== snapshot) {
                        if (built != 0L) NativeEditor.closeCodeIndex(built)
                        if (active && wrapPolicy == SoftWrap.CODE) currentCodeIndex()
                    } else {
                        codeIndexRevision = revision
                        codeIndex = built
                        clearWrapCache()
                        if (built != 0L) refreshWrap()
                    }
                } && built != 0L) NativeEditor.closeCodeIndex(built)
        }
        return 0
    }

    private fun projectWrap(window: TextWindow, limit: Int): TextWindow {
        val width = wrapWidthUnits()
        if (!wrapMetricsMatch(width)) {
            wrapWidth = width
            wrapPaint = Paint(paint)
            if (Build.VERSION.SDK_INT >= 29) wrapDirection = textDirectionHeuristic
            clearWrapCache()
        }
        if (width < 24 * 64) return window
        val code = wrapPolicy == SoftWrap.CODE
        val spaces = if (code) 2 else 0
        val indent = if (code) (paint.measureText("  ") * 64).roundToInt() else 0
        if (indent >= width) return window
        val index = if (code) currentCodeIndex() else 0L
        return window.projected(spaces, limit) { row, source ->
            val key = row to source.start.takeIf { index != 0L }
            wrapCache[key] ?: measureWrapLine(row, width, indent, code, index, source).also {
                val units = row.length + 2 * it.offsets.size
                while (wrapCache.size >= 512 || wrapCacheUnits + units > 192 * 1024) {
                    val oldest = wrapCache.entries.first()
                    wrapCacheUnits -= oldest.key.first.length + 2 * oldest.value.offsets.size
                    wrapCache.remove(oldest.key)
                }
                wrapCache[key] = it
                wrapCacheUnits += units
            }
        }
    }

    private fun measureWrapLine(row: String, width: Int, indent: Int, code: Boolean, index: Long,
                                source: SourceSpan): MeasuredWrap {
        val literal = MeasuredWrap(IntArray(0))
        if (row.any { it == '\t' || it in '\u2028'..'\u202e' || it in '\u2066'..'\u2069' } ||
            paint.measureText(row) * 64 <= width
        ) return literal
        val chars = row.toCharArray()
        val mixed = Bidi.requiresBidi(chars, 0, chars.size)
        if (mixed && Build.VERSION.SDK_INT < 29) return literal
        val advances = FloatArray(chars.size)
        var direction: Char? = null
        if (Build.VERSION.SDK_INT >= 29) {
            if (mixed) {
                val rtl = textDirectionHeuristic.isRtl(row, 0, row.length)
                direction = if (rtl) '\u200f' else '\u200e'
                val bidi = Bidi(row, if (rtl) Bidi.DIRECTION_RIGHT_TO_LEFT else Bidi.DIRECTION_LEFT_TO_RIGHT)
                for (run in 0 until bidi.runCount) {
                    val start = bidi.getRunStart(run)
                    val length = bidi.getRunLimit(run) - start
                    val runRtl = bidi.getRunLevel(run) % 2 != 0
                    paint.getTextRunAdvances(chars, start, length, start, length, runRtl, advances, start)
                }
            } else {
                paint.getTextRunAdvances(chars, 0, chars.size, 0, chars.size, false, advances, 0)
            }
        } else {
            paint.getTextWidths(chars, 0, chars.size, advances)
        }
        var pixels = 0f
        val prefix = IntArray(chars.size + 1)
        for (index in advances.indices) {
            pixels += advances[index]
            if (!pixels.isFinite() || pixels < 0 || pixels > Int.MAX_VALUE / 64f) return literal
            prefix[index + 1] = (pixels * 64).roundToInt()
        }
        return try {
            val bytes = row.toByteArray(Charsets.UTF_8)
            val authored = if (index == 0L) null else if ('\u240d' in row)
                snapshot.read(source.start, source.start + row.length)?.toByteArray(Charsets.UTF_8) else bytes
            val contextual = authored?.let {
                NativeEditor.wrapCodeWindow(index, source.start, source.end, it, prefix, width, indent)
            }
            (contextual ?: NativeEditor.wrapLine(bytes, prefix, width, indent, code))
                ?.let { MeasuredWrap(it, direction) } ?: literal
        } catch (_: UnsatisfiedLinkError) { literal }
    }

    fun sourceSelection(): SourceSelection {
        (composition?.before ?: pendingWrapSelection ?: parked)?.let { return it }
        return window.selection(selectionStart.coerceAtLeast(0), selectionEnd.coerceAtLeast(0))
    }

    private fun projectSelection(selected: SourceSelection) {
        val collapsed = selected.anchor == selected.caret
        val anchor = window.localAnchor(selected)
        val caret = if (collapsed) anchor else window.localCaret(selected)
        parked = if (anchor == null || caret == null) selected else null
        setSelection(anchor ?: clippedEndpoint(selected.anchor, collapsed), caret ?: clippedEndpoint(selected.caret, collapsed))
        scheduleSelectionReport()
    }

    override fun onSelectionChanged(selStart: Int, selEnd: Int) {
        super.onSelectionChanged(selStart, selEnd)
        if (occurrenceCaret?.let(::isFocusedAt) == false) clearOccurrences()
        scheduleSelectionReport()
    }

    override fun onFocusChanged(focused: Boolean, direction: Int, previouslyFocusedRect: Rect?) {
        super.onFocusChanged(focused, direction, previouslyFocusedRect)
        if (!focused && occurrenceCaret != null) clearOccurrences()
        scheduleSelectionReport()
    }

    private fun scheduleSelectionReport() {
        if (!active || reportingSelection || (onSourceSelectionChange == null && roomCaretChanged == null)) return
        reportingSelection = true
        post {
            reportingSelection = false
            if (active && !installing && !restoringRejectedEdit) {
                val selected = sourceSelection()
                onSourceSelectionChange?.invoke(selected)
                roomCaretChanged?.invoke(selected.takeIf { hasFocus() })
            }
        }
    }

    private fun clippedEndpoint(offset: Long, collapsed: Boolean = false): Int =
        if (collapsed || offset <= window.start) 0 else window.text.length

    private fun topLine(): Long {
        val rows = layout ?: return window.first
        val native = rows.getLineForVertical(scrollY)
        return if (window.hasWraps) window.sourceLine(rows.getLineStart(native))
        else window.first + native
    }

    private fun install(top: Long, selected: SourceSelection, followCaret: Boolean = false,
                        nativeCaretScroll: Boolean = false, topInset: Int = 0, restoreDirection: Boolean = false,
                        reading: ReadingAnchor? = null) {
        if (composition != null) return
        plainResize = null
        pendingReadingAnchor = null
        val visible = maxOf(1, height / maxOf(1, lineHeight)).toLong()
        var first = maxOf(0, top - OVER_SCAN)
        var start = snapshot.line(first)?.start ?: return
        val visibleStart = snapshot.line(top)?.start ?: return
        if (visibleStart - start >= MAX_WINDOW_UNITS / 2) {
            first = top
            start = visibleStart
        }
        val last = minOf(snapshot.lineCount - 1, top + visible + OVER_SCAN)
        if (followCaret && selected.caret - start >= MAX_WINDOW_UNITS - 2) {
            val caretLine = snapshot.lineAt(selected.caret)
            if (caretLine != null && caretLine in top until top + visible) {
                val row = snapshot.line(caretLine) ?: return
                first = caretLine
                start = maxOf(row.start, selected.caret - MAX_WINDOW_UNITS / 2)
                if (snapshot.lineAt(start) == null) start++
            }
        }
        val generation = ++layoutGeneration
        pendingViewport = PendingViewport(generation, top, topInset)
        installing = true
        try {
            pendingWrapSelection = null
            window = readWindow(first, last, start)
            if (followCaret && selected.caret > window.source(window.text.length)) {
                val caretLine = snapshot.lineAt(selected.caret)
                val row = caretLine?.let(snapshot::line)
                if (caretLine != null && row != null && caretLine in top until top + visible) {
                    var nearby = maxOf(row.start, selected.caret - MAX_WINDOW_UNITS / 2)
                    if (snapshot.lineAt(nearby) == null) nearby++
                    if (nearby > start) window = readWindow(caretLine, last, nearby)
                }
            }
            if (text.toString() != window.text || window.hasWraps) setText(window.widgetText())
            paintAuthorship()
            paintLiteralFont()
            projectSelection(selected)
        } finally {
            installing = false
        }
        post {
            if (active && generation == layoutGeneration) {
                installing = true
                try {
                    layout?.let { laidOut ->
                        val readingRow = reading?.let { window.local(it.offset) }?.let(laidOut::getLineForOffset)
                        val row = readingRow ?: nativeRow(top, laidOut)
                        val maxY = maxOf(0, laidOut.height - (height - totalPaddingTop - totalPaddingBottom))
                        if (followCaret && parked == null && !nativeCaretScroll) bringPointIntoView(selectionEnd)
                        val rowTop = laidOut.getLineTop(row)
                        val inset = if (readingRow == null) topInset.coerceAtLeast(0) else {
                            val rowHeight = laidOut.getLineBottom(row) - rowTop
                            totalPaddingTop + checkNotNull(reading).inset.coerceAtMost(maxOf(0, rowHeight - 1))
                        }
                        val y = (rowTop + inset).coerceIn(0, maxY)
                        scrollTo(scrollX, y)
                        if (nativeCaretScroll) {
                            window.localCaret(selected)?.let { super.bringPointIntoView(it) }
                        } else if (followCaret && window.hasWraps && parked == null) {
                            super.bringPointIntoView(selectionEnd)
                        }
                        // A new Editable can normalize a backward selection
                        // during layout. Restore it only if the extent still matches.
                        if (restoreDirection && selected.anchor > selected.caret &&
                            sourceSelection() == SourceSelection(selected.caret, selected.anchor)
                        ) projectSelection(selected)
                    }
                } finally {
                    installing = false
                    pendingViewport = null
                }
            }
        }
    }

    override fun bringPointIntoView(offset: Int): Boolean =
        if (active && (parked != null || plainResize?.current() == true)) false else super.bringPointIntoView(offset)

    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        if (event.actionMasked == MotionEvent.ACTION_SCROLL) plainResize = null
        return super.onGenericMotionEvent(event)
    }

    override fun onScrollChanged(left: Int, top: Int, oldLeft: Int, oldTop: Int) {
        super.onScrollChanged(left, top, oldLeft, oldTop)
        if (!active || installing || scrollQueued || top == oldTop) return
        val row = topLine()
        val visible = maxOf(1, height / maxOf(1, lineHeight))
        if ((window.first > 0 && row < window.first + 4) ||
            (window.last < snapshot.lineCount - 1 && row + visible > window.last - 4)
        ) {
            scrollQueued = true
            val generation = layoutGeneration
            post {
                scrollQueued = false
                if (active && generation == layoutGeneration) install(topLine(), sourceSelection(),
                    topInset = if (wrapPolicy == SoftWrap.OFF) 0 else firstVisibleSourceLineInset)
            }
        }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (event.actionMasked == MotionEvent.ACTION_DOWN) {
            plainResize = null
            flushWrapProjection()
            parked = null
            pageLayout = null
        }
        return super.onTouchEvent(event)
    }

    private fun handleSelectionKey(event: KeyEvent): Boolean {
        if (!active || event.action != KeyEvent.ACTION_DOWN || !event.hasNoModifiers()) return false
        val selected = parked ?: return false
        if (selected.anchor == selected.caret) return false
        when (event.keyCode) {
            KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT -> {
                val range = selectionRange(selected)
                val edge = if (event.keyCode == KeyEvent.KEYCODE_DPAD_LEFT) range.start else range.end
                installNearSelection(SourceSelection(edge, edge))
            }
            KeyEvent.KEYCODE_DEL, KeyEvent.KEYCODE_FORWARD_DEL -> replaceParked("")
            else -> return false
        }
        return true
    }

    override fun onKeyPreIme(keyCode: Int, event: KeyEvent): Boolean =
        routeSelectionDelete(event) || handleSelectionKey(event) || super.onKeyPreIme(keyCode, event)

    private fun flushWrapProjection() {
        val saved = pendingWrapSelection ?: return
        if (BaseInputConnection.getComposingSpanStart(editableText) < 0) installNearSelection(saved)
    }

    private fun eraseWrapBoundary(backward: Boolean): Boolean {
        if (!canEditSource() || !window.hasWraps || parked != null || selectionStart != selectionEnd ||
            BaseInputConnection.getComposingSpanStart(editableText) >= 0) return false
        val local = selectionStart
        val seam = window.seam(local) ?: return false
        if (if (backward) local <= seam.start else local >= seam.end) return false
        val at = window.source(local)
        val row = snapshot.lineAt(at)?.let(snapshot::line) ?: return false
        val value = snapshot.read(row) ?: return false
        val position = (at - row.start).toInt()
        val graphemes = BreakIterator.getCharacterInstance().apply { setText(value) }
        val adjacent = if (backward) graphemes.preceding(position) else graphemes.following(position)
        if (adjacent == BreakIterator.DONE) return false
        val edge = row.start + adjacent
        return replaceSourceSelection(SourceSelection(edge, at), "", before = sourceSelection())
    }

    private fun handleWrapKey(event: KeyEvent): Boolean {
        if (!event.hasNoModifiers() || parked != null || selectionStart != selectionEnd ||
            BaseInputConnection.getComposingSpanStart(editableText) >= 0) return false
        val seam = window.seam(selectionStart) ?: return false
        val rightToLeft = seam.marker.text.getOrNull(1) == '\u200f'
        val edge = when (event.keyCode) {
            KeyEvent.KEYCODE_DEL -> return eraseWrapBoundary(true)
            KeyEvent.KEYCODE_FORWARD_DEL -> return eraseWrapBoundary(false)
            KeyEvent.KEYCODE_DPAD_LEFT -> if (rightToLeft) seam.end else seam.start
            KeyEvent.KEYCODE_DPAD_RIGHT -> if (rightToLeft) seam.start else seam.end
            else -> return false
        }
        if (edge == selectionStart) return false
        setSelection(edge)
        return true
    }

    // EditText can handle the shortcut itself when it holds the whole
    // source. For a windowed document, keep the anchor in source units and
    // install the window at the new caret before the next key reaches Android.
    private fun moveToDocumentEdge(event: KeyEvent): Boolean {
        if (event.keyCode != KeyEvent.KEYCODE_MOVE_HOME && event.keyCode != KeyEvent.KEYCODE_MOVE_END) return false
        val extend = event.hasModifiers(KeyEvent.META_CTRL_ON or KeyEvent.META_SHIFT_ON)
        if (!extend && !event.hasModifiers(KeyEvent.META_CTRL_ON)) return false
        if (parked == null && window.start == 0L && window.source(window.text.length) == snapshot.length) return false
        if (BaseInputConnection.getComposingSpanStart(editableText) >= 0) return false
        val end = event.keyCode == KeyEvent.KEYCODE_MOVE_END
        val edge = if (end) snapshot.length else 0L
        val selection = SourceSelection(if (extend) sourceSelection().anchor else edge, edge)
        // Retain a screen of preceding rows at EOF so EditText can pin the
        // document tail to the bottom of the viewport.
        val rowHeight = maxOf(1, lineHeight)
        val contentHeight = maxOf(1, height - totalPaddingTop - totalPaddingBottom)
        val rows = (contentHeight - 1) / rowHeight + 1
        val top = if (end) (snapshot.lineCount - rows).coerceAtLeast(0) else 0L
        install(top, selection, followCaret = true, nativeCaretScroll = true)
        return true
    }

    // Let EditText move within its editable window. Across the edge, ask
    // Android's Selection to move over a bounded read of the adjacent rows.
    // Keep a Shift selection's source anchor even when that anchor is parked.
    private fun moveSourceArrow(event: KeyEvent): Boolean {
        val down = event.keyCode == KeyEvent.KEYCODE_DPAD_DOWN
        if (!down && event.keyCode != KeyEvent.KEYCODE_DPAD_UP) return false
        val extend = event.hasModifiers(KeyEvent.META_SHIFT_ON)
        if (!extend && !event.hasNoModifiers()) return false
        if (BaseInputConnection.getComposingSpanStart(editableText) >= 0) return false
        val selected = sourceSelection()
        val origin = snapshot.lineAt(selected.caret) ?: return false
        val adjacent = (origin + if (down) 1 else -1).coerceIn(0, snapshot.lineCount - 1)
        val line = snapshot.line(adjacent) ?: return false
        if (parked == null && window.local(line.start) != null && window.local(line.end) != null) return false
        val frame = Rect()
        if (!getGlobalVisibleRect(frame) || frame.height() <= 0) return false
        val rows = ((frame.height() - 1) / maxOf(1, lineHeight) + 1).toLong()

        if (!extend && selected.anchor != selected.caret) {
            val edge = if (down) maxOf(selected.anchor, selected.caret) else minOf(selected.anchor, selected.caret)
            return installVerticalTarget(origin, rows, SourceSelection(edge, edge), preserveInset = true)
        }
        val first = minOf(origin, adjacent)
        val last = maxOf(origin, adjacent)
        val start = snapshot.line(first)?.start ?: return false
        val sample = readWindow(first, last, start, MAX_PAGE_MEASUREMENT_UNITS)
        val at = sample.local(selected.caret) ?: return false
        if (sample.local(line.end) == null) return false
        val moving = SpannableString(sample.text)
        Selection.setSelection(moving, at)
        val measured = measureVertical(moving)
        if (down) Selection.moveDown(moving, measured) else Selection.moveUp(moving, measured)
        val caret = sample.source(Selection.getSelectionEnd(moving))
        return installVerticalTarget(origin, rows, SourceSelection(if (extend) selected.anchor else caret, caret),
            preserveInset = true)
    }

    private fun measureVertical(text: SpannableString): StaticLayout =
        StaticLayout.Builder.obtain(text, 0, text.length, paint, 1_048_576)
            .setIncludePad(includeFontPadding).setLineSpacing(lineSpacingExtra, lineSpacingMultiplier).build()

    private class PageLayout(
        val revision: EditorSnapshot,
        val sample: TextWindow,
        val moving: SpannableString,
        val measured: StaticLayout,
    )

    private var pageLayout: PageLayout? = null

    private fun moveSourcePage(event: KeyEvent): Boolean {
        val down = event.keyCode == KeyEvent.KEYCODE_PAGE_DOWN
        if (!down && event.keyCode != KeyEvent.KEYCODE_PAGE_UP) return false
        val extend = event.hasModifiers(KeyEvent.META_SHIFT_ON)
        if (!extend && !event.hasNoModifiers()) return false
        if (parked == null && window.start == 0L && window.source(window.text.length) == snapshot.length) return false
        if (BaseInputConnection.getComposingSpanStart(editableText) >= 0) return false
        val frame = Rect()
        if (!getGlobalVisibleRect(frame) || frame.height() <= 0) return false

        val selected = sourceSelection()
        val origin = snapshot.lineAt(selected.caret) ?: return false
        val rows = ((frame.height() - 1) / maxOf(1, lineHeight) + 1).toLong()
        val first = if (down) origin else (origin - rows - 3).coerceAtLeast(0)
        val last = if (down) (origin + rows + 3).coerceAtMost(snapshot.lineCount - 1) else origin
        val start = snapshot.line(first)?.start ?: return false
        // Selection remembers its preferred horizontal coordinate on the
        // Spannable. Preserve that object while consecutive pages fit within
        // the same bounded measurement, independently of the editable window.
        val retained = pageLayout?.takeIf {
            it.revision === snapshot && it.sample.first <= first && it.sample.last >= last &&
                it.sample.local(selected.caret) == Selection.getSelectionEnd(it.moving)
        }
        val page = retained ?: run {
            val sample = readWindow(first, last, start, MAX_PAGE_MEASUREMENT_UNITS)
            val moving = SpannableString(sample.text)
            PageLayout(snapshot, sample, moving, measureVertical(moving))
        }
        val (sample, moving, measured) = Triple(page.sample, page.moving, page.measured)
        val localCaret = sample.local(selected.caret) ?: return false
        val localRow = measured.getLineForOffset(localCaret)
        val goal = measured.getLineTop(localRow) + if (down) frame.height() else -frame.height()
        // A plain movement collapses a selection toward the requested edge
        // before continuing toward the page target. Shift keeps its source anchor.
        var destination = selected.caret
        if (!extend && selected.anchor != selected.caret) {
            val edge = if (down) maxOf(selected.anchor, selected.caret) else minOf(selected.anchor, selected.caret)
            val local = sample.local(edge)
            if (edge == selected.caret || local == null ||
                if (down) measured.getLineTop(measured.getLineForOffset(local)) >= goal
                else measured.getLineTop(measured.getLineForOffset(local)) <= goal
            ) {
                destination = edge
                Selection.removeSelection(moving)
            } else Selection.setSelection(moving, local)
        } else if (retained == null) Selection.setSelection(moving, localCaret)
        if (Selection.getSelectionEnd(moving) >= 0) {
            while (true) {
                val before = Selection.getSelectionEnd(moving)
                if (down) Selection.moveDown(moving, measured) else Selection.moveUp(moving, measured)
                val after = Selection.getSelectionEnd(moving)
                val top = measured.getLineTop(measured.getLineForOffset(after))
                if (before == after || if (down) top >= goal else top <= goal) break
            }
            destination = sample.source(Selection.getSelectionEnd(moving))
        }
        pageLayout = page.takeIf { Selection.getSelectionEnd(moving) >= 0 }
        return installVerticalTarget(origin, rows, SourceSelection(if (extend) selected.anchor else destination, destination))
    }

    private fun installVerticalTarget(origin: Long, rows: Long, selection: SourceSelection,
                                      preserveInset: Boolean = false): Boolean {
        val targetRow = snapshot.lineAt(selection.caret) ?: return false
        val currentTop = topLine()
        val top = if (origin in currentTop until currentTop + rows) currentTop else origin
        val requestedTop = when {
            targetRow < top -> targetRow
            targetRow >= top + rows -> targetRow - rows + 1
            else -> top
        }
        // A preceding oversized row can consume the entire editable window.
        // Drop such a row from the new viewport when it would hide the caret.
        val targetStart = snapshot.line(targetRow)?.start ?: return false
        val visibleStart = snapshot.line(requestedTop)?.start ?: return false
        val clipped = targetStart - visibleStart >= MAX_WINDOW_UNITS / 2
        val visibleTop = if (clipped) {
            val earliest = (targetStart - MAX_WINDOW_UNITS / 2).coerceAtLeast(visibleStart)
            val preceding = snapshot.lineAt(earliest) ?: snapshot.lineAt(earliest - 1) ?: requestedTop
            (preceding + 1).coerceAtMost(targetRow)
        } else requestedTop
        // The stock view can be partly through the first visible row,
        // especially at EOF. A movement within that viewport keeps the inset.
        val inset = if (preserveInset && visibleTop == currentTop) {
            layout?.let { scrollY - it.getLineTop(it.getLineForVertical(scrollY)) } ?: 0
        } else 0
        install(visibleTop, selection, followCaret = true, nativeCaretScroll = true, topInset = inset)
        return true
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.action == KeyEvent.ACTION_DOWN) plainResize = null
        if (active && event.action == KeyEvent.ACTION_DOWN) {
            flushWrapProjection()
            if (handleSourceKeyDown?.invoke(event) == true) return true
            if (routeSelectionDelete(event)) return true
            if (handleWrapKey(event)) return true
        }
        if (handleSelectionKey(event)) {
            pageLayout = null
            return true
        }
        if (active && event.action == KeyEvent.ACTION_DOWN) {
            if (moveSourcePage(event)) return true
            if (!KeyEvent.isModifierKey(event.keyCode)) pageLayout = null
            if (moveSourceArrow(event)) return true
            if (moveToDocumentEdge(event)) return true
            if (event.hasModifiers(KeyEvent.META_CTRL_ON)) {
                val clipboardAction = when (event.keyCode) {
                    KeyEvent.KEYCODE_A -> android.R.id.selectAll
                    KeyEvent.KEYCODE_C -> android.R.id.copy
                    KeyEvent.KEYCODE_X -> android.R.id.cut
                    KeyEvent.KEYCODE_V -> android.R.id.paste
                    else -> null
                }
                if (clipboardAction != null && sourceAction(clipboardAction) != null) return true
            }
            when {
                event.keyCode == KeyEvent.KEYCODE_MOVE_HOME || event.keyCode == KeyEvent.KEYCODE_MOVE_END -> {
                    val extend = event.hasModifiers(KeyEvent.META_SHIFT_ON)
                    if ((extend || event.hasNoModifiers()) &&
                        moveToSourceLineEdge(event.keyCode == KeyEvent.KEYCODE_MOVE_END, extend)
                    ) return true
                }
                event.keyCode == KeyEvent.KEYCODE_Z && event.hasModifiers(KeyEvent.META_CTRL_ON) -> {
                    undoSource()
                    return true
                }
                (event.keyCode == KeyEvent.KEYCODE_Y && event.hasModifiers(KeyEvent.META_CTRL_ON)) ||
                    (event.keyCode == KeyEvent.KEYCODE_Z && event.hasModifiers(KeyEvent.META_CTRL_ON or KeyEvent.META_SHIFT_ON)) -> {
                    redoSource()
                    return true
                }
            }
            if (!event.isCtrlPressed && !event.isAltPressed && !event.isMetaPressed && !event.isSymPressed) {
                val codePoint = event.unicodeChar
                if (codePoint > 0 && Character.isValidCodePoint(codePoint) && !Character.isISOControl(codePoint) &&
                    trySelectionInput(String(Character.toChars(codePoint))) != null) return true
            }
        }
        if (active && parked != null && event.action == KeyEvent.ACTION_DOWN && !KeyEvent.isModifierKey(event.keyCode)) {
            val saved = parked
            if (saved != null && saved.anchor != saved.caret) {
                when (event.keyCode) {
                    KeyEvent.KEYCODE_DEL, KeyEvent.KEYCODE_FORWARD_DEL -> replaceParked("")
                    KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER -> replaceParked("\n")
                    else -> {
                        val character = event.unicodeChar
                        if (!event.isCtrlPressed && !event.isMetaPressed && character > 0 &&
                            Character.isValidCodePoint(character) && !Character.isISOControl(character)
                        ) replaceParked(String(Character.toChars(character)))
                    }
                }
                return true
            }
            // Restore the editable before Android starts dispatching the key,
            // so the native key listener reads selection from the new window.
            revealParked()
            if (parked != null) return true
        }
        return if (event.action == KeyEvent.ACTION_DOWN) preservingInputSelection { super.dispatchKeyEvent(event) }
        else super.dispatchKeyEvent(event)
    }

    override fun onTextContextMenuItem(id: Int): Boolean = when (id) {
        android.R.id.undo -> undoSource()
        android.R.id.redo -> redoSource()
        else -> sourceAction(id) ?: preservingInputSelection { super.onTextContextMenuItem(id) }
    }

    private fun sourceAction(id: Int): Boolean? {
        if (!active || installing) return null
        if (id == android.R.id.selectAll) {
            val all = SourceSelection(0, snapshot.length)
            if (window.local(0) != null && window.local(all.caret) != null) return null
            installing = true
            try {
                projectSelection(all)
            } finally {
                installing = false
            }
            return true
        }
        val selected = parked ?: sourceSelection()
        val projected = parked != null || window.hasWraps
        if (id == android.R.id.paste || id == android.R.id.pasteAsPlainText) {
            if (!canEditSource()) return if (projected) false else null
            val plain = clipboard()?.primaryClip?.takeIf { it.itemCount > 0 }?.getItemAt(0)?.text
            if (plain == null) return if (projected) false else null
            if (!projected) {
                val retainedUnits = length() - kotlin.math.abs(selectionStart - selectionEnd)
                if (BaseInputConnection.getComposingSpanStart(editableText) >= 0 ||
                    plain.length.toLong() + retainedUnits <= MAX_WINDOW_UNITS) return null
            }
            return replaceSourceSelection(selected, plain.toString())
        }
        if (!projected) return null
        return when (id) {
            android.R.id.copy -> {
                if (selected.anchor == selected.caret) return false
                val original = snapshot.read(selectionRange(selected)) ?: return false
                copySource(original)
            }
            android.R.id.cut -> selected.anchor != selected.caret && replaceSourceSelection(selected, "", cut = true)
            else -> null
        }
    }

    private fun clipboard(): ClipboardManager? = context.getSystemService(ClipboardManager::class.java)

    private fun copySource(value: String): Boolean {
        val target = clipboard() ?: return false
        return try {
            target.setPrimaryClip(ClipData.newPlainText("Source", value))
            true
        } catch (_: RuntimeException) {
            Toast.makeText(context, "Android could not copy this source selection.", Toast.LENGTH_SHORT).show()
            false
        }
    }

    private fun selectionRange(selected: SourceSelection) = SourceSpan(
        minOf(selected.anchor, selected.caret), maxOf(selected.anchor, selected.caret),
    )

    private fun replaceParked(input: String, cut: Boolean = false): Boolean {
        val selected = parked ?: return false
        return replaceSourceSelection(selected, input, cut)
    }

    private fun replaceSourceSelection(selected: SourceSelection, input: String, cut: Boolean = false,
                                       before: SourceSelection = selected): Boolean {
        if (!canEditSource()) return false
        val range = selectionRange(selected)
        val original = snapshot.read(range) ?: return false
        val row = snapshot.lineAt(range.start)?.let(snapshot::line)
        val useCrlf = row != null && row.end - row.start >= 2 &&
            snapshot.read(SourceSpan(row.end - 2, row.end)) == "\r\n"
        val replacement = if (useCrlf) input.replace("\r\n", "\n").replace("\n", "\r\n") else input
        val caret = range.start + replacement.length
        val after = SourceSelection(caret, caret)
        val change = SourceChange(range.start, original, replacement)
        if (original != replacement) {
            if (!writeSource(change) { !cut || copySource(original) }) return false
            record(SourceEdit(listOf(change), before, after))
        }
        installNearSelection(after)
        if (original != replacement) publishSourceChange(change)
        return true
    }

    private inline fun <T> preservingInputSelection(action: () -> T): T {
        flushWrapProjection()
        val prior = inputSelection
        if (prior == null && active && !installing) inputSelection = sourceSelection()
        return try { action() } finally { inputSelection = prior }
    }

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection? {
        val native = super.onCreateInputConnection(outAttrs) ?: return null
        val generation = ++inputConnectionGeneration
        return object : InputConnectionWrapper(native, false) {
            override fun finishComposingText(): Boolean {
                val result = super.finishComposingText()
                if (result) finishNativeComposition()
                return result
            }

            override fun closeConnection() {
                super.closeConnection()
                if (generation == inputConnectionGeneration) finishNativeComposition()
            }

            private inline fun commitCandidate(text: CharSequence?, newCursorPosition: Int, action: () -> Boolean): Boolean {
                if (!text.isNullOrEmpty() && newCursorPosition == 1) {
                    flushWrapProjection()
                    trySelectionInput(text.toString())?.let { return it }
                }
                val result = if (parked?.let { it.anchor != it.caret } == true) {
                    text != null && newCursorPosition == 1 && replaceParked(text.toString())
                } else preservingInputSelection(action)
                if (result) finishNativeComposition()
                return result
            }

            override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean =
                commitCandidate(text, newCursorPosition) { super.commitText(text, newCursorPosition) }

            override fun commitText(text: CharSequence, newCursorPosition: Int, textAttribute: TextAttribute?): Boolean =
                commitCandidate(text, newCursorPosition) { super.commitText(text, newCursorPosition, textAttribute) }

            override fun replaceText(start: Int, end: Int, text: CharSequence, newCursorPosition: Int,
                                     textAttribute: TextAttribute?): Boolean {
                val result = preservingInputSelection { super.replaceText(start, end, text, newCursorPosition, textAttribute) }
                if (result) finishNativeComposition()
                return result
            }

            override fun setComposingText(text: CharSequence?, newCursorPosition: Int): Boolean =
                editComposition { super.setComposingText(text, newCursorPosition) }

            override fun setComposingText(text: CharSequence, newCursorPosition: Int, textAttribute: TextAttribute?): Boolean =
                editComposition { super.setComposingText(text, newCursorPosition, textAttribute) }

            override fun setComposingRegion(start: Int, end: Int): Boolean =
                editComposition { super.setComposingRegion(start, end) }

            override fun setComposingRegion(start: Int, end: Int, textAttribute: TextAttribute?): Boolean =
                editComposition { super.setComposingRegion(start, end, textAttribute) }

            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean =
                trySelectionDelete(beforeLength, afterLength)
                ?: if (parked?.let { it.anchor != it.caret } == true) false
                else preservingInputSelection {
                    deleteOneAtSeam(beforeLength, afterLength) || super.deleteSurroundingText(beforeLength, afterLength)
                }

            override fun deleteSurroundingTextInCodePoints(beforeLength: Int, afterLength: Int): Boolean =
                trySelectionDelete(beforeLength, afterLength)
                ?: if (parked?.let { it.anchor != it.caret } == true) false
                else preservingInputSelection {
                    deleteOneAtSeam(beforeLength, afterLength) || super.deleteSurroundingTextInCodePoints(beforeLength, afterLength)
                }
        }
    }

    private fun trySelectionInput(text: String): Boolean? {
        if (composition != null || BaseInputConnection.getComposingSpanStart(editableText) >= 0) return null
        return commitSelectionInput?.invoke(text)
    }

    private fun routeSelectionDelete(event: KeyEvent): Boolean {
        if (!active || event.action != KeyEvent.ACTION_DOWN || !event.hasNoModifiers()) return false
        return when (event.keyCode) {
            KeyEvent.KEYCODE_DEL -> trySelectionDelete(1, 0) != null
            KeyEvent.KEYCODE_FORWARD_DEL -> trySelectionDelete(0, 1) != null
            else -> false
        }
    }

    private fun trySelectionDelete(before: Int, after: Int): Boolean? {
        val delete = deleteSelectionInput ?: return null
        if (composition != null || BaseInputConnection.getComposingSpanStart(editableText) >= 0) return null
        if (!((before == 1 && after == 0) || (before == 0 && after == 1))) return null
        flushWrapProjection()
        return delete(before == 1)
    }

    private inline fun editComposition(action: () -> Boolean): Boolean {
        if (parked?.let { it.anchor != it.caret } == true) return false
        revealParked()
        return preservingInputSelection {
            val opening = composition == null
            if (opening) {
                if (!canEditSource()) return false
                composition = CompositionDraft(sourceSelection())
            }
            val result = action()
            if (opening && !result) composition = null
            else if (result && BaseInputConnection.getComposingSpanStart(editableText) < 0) finishNativeComposition()
            else if (opening && result) {
                clearOccurrences()
                onNativeCompositionStart?.invoke()
            }
            result
        }
    }

    private fun finishNativeComposition() {
        val draft = composition
        composition = null
        if (active && draft != null) {
            val edited = editableText
            priorSelection = draft.before
            // The final candidate can have a different length from the first native edit.
            target = draft.firstTarget?.let { (start, removed) ->
                val added = edited.length - window.text.length + removed
                if (added >= 0) intArrayOf(start, removed, added) else null
            }
            commit(edited)
            scheduleSelectionReport()
        }
        if (rewrapAfterComposition) post { refreshWrap() }
    }

    private fun deleteOneAtSeam(before: Int, after: Int): Boolean =
        (before == 1 && after == 0 && eraseWrapBoundary(true)) ||
            (before == 0 && after == 1 && eraseWrapBoundary(false))

    private fun revealParked() {
        val saved = parked ?: return
        val line = snapshot.lineAt(saved.caret) ?: return
        install(line, saved, followCaret = true)
    }

    private fun moveToSourceLineEdge(end: Boolean, extend: Boolean): Boolean {
        if (BaseInputConnection.getComposingSpanStart(editableText) >= 0) return false
        val selected = sourceSelection()
        val line = snapshot.lineAt(selected.caret) ?: return false
        val row = snapshot.line(line) ?: return false
        val destination = if (end) {
            // The displayed line ending is one newline. A source caret at
            // the visual end belongs before both characters of a CRLF.
            var edge = row.end
            if (edge > row.start && snapshot.read(SourceSpan(edge - 1, edge)) == "\n") {
                edge--
                if (edge > row.start && snapshot.read(SourceSpan(edge - 1, edge)) == "\r") edge--
            }
            edge
        } else row.start
        if (parked == null && window.local(destination) != null) return false
        installNearSelection(SourceSelection(if (extend) selected.anchor else destination, destination), nativeCaretScroll = true)
        return true
    }

    private fun commit(edited: Editable) {
        val next = edited.toString()
        val reported = target
        val before = priorSelection
        priorSelection = null
        target = null
        if (next == window.text || restoringRejectedEdit || pendingWrapSelection != null) return
        val top = topLine()
        val inset = if (wrapPolicy == SoftWrap.OFF) 0 else firstVisibleSourceLineInset
        val edit = difference(window.text, next, reported)
        parked?.let { saved ->
            val range = selectionRange(saved)
            val first = window.local(range.start) ?: clippedEndpoint(range.start)
            val last = window.local(range.end) ?: clippedEndpoint(range.end)
            val replacesProjection = before == saved && first < last &&
                reported?.get(0) == first && reported.get(1) == last - first &&
                edit.start == first && edit.end == last
            val revision = snapshot
            post {
                if (active && snapshot === revision && parked == saved) {
                    if (saved.anchor != saved.caret) {
                        if (!replacesProjection || !replaceParked(edit.replacement)) install(topLine(), saved)
                        return@post
                    }
                    revealParked()
                    if (parked == null && edit.start == 0 && edit.end == 0 && edit.replacement.isNotEmpty()) {
                        val start = minOf(selectionStart, selectionEnd)
                        val end = maxOf(selectionStart, selectionEnd)
                        text.replace(start, end, edit.replacement)
                        setSelection(minOf(start + edit.replacement.length, length()))
                    }
                }
            }
            return
        }
        val range = SourceSpan(window.source(edit.start), window.source(edit.end))
        val replacement = window.replacement(edit.replacement)
        val nativeEnd = edit.start + edit.replacement.length
        val movedProjection = window.hasWraps && edit.start < nativeEnd &&
            edited.getSpans(edit.start, nativeEnd, WrapMarker::class.java).any {
                edited.getSpanStart(it) < nativeEnd && edited.getSpanEnd(it) > edit.start
            }
        val seamOnly = window.hasWraps && range.start == range.end && replacement.isEmpty()
        val original = if (canEditSource() && !movedProjection && !seamOnly) snapshot.read(range) else null
        val previous = before ?: SourceSelection(range.start, range.end)
        val change = original?.let { SourceChange(range.start, it, replacement) }
        if (change == null || !writeSource(change)) {
            val revision = snapshot
            restoringRejectedEdit = true
            post {
                try {
                    if (active && snapshot === revision) install(top, previous, topInset = inset)
                } finally {
                    restoringRejectedEdit = false
                }
            }
            return
        }
        val rows = change.inserted.count { it == '\n' } - change.removed.count { it == '\n' }
        val last = (window.last + rows).coerceIn(window.first, snapshot.lineCount - 1)
        val keepComposition = wrapPolicy != SoftWrap.OFF && BaseInputConnection.getComposingSpanStart(edited) >= 0
        val latest = readWindow(window.first, last, window.start, wrap = !keepComposition)
        if (keepComposition) rewrapAfterComposition = true
        window = if (keepComposition) latest.retainingProjection(edited)
            ?: latest else latest
        val caret = range.start + replacement.length
        val after = if (next == window.text) sourceSelection() else SourceSelection(caret, caret)
        record(SourceEdit(listOf(change), previous, after))
        if (next != window.text) {
            if (wrapPolicy != SoftWrap.OFF) pendingWrapSelection = after
            val generation = ++layoutGeneration
            post {
                if (active && generation == layoutGeneration && (!keepComposition ||
                    BaseInputConnection.getComposingSpanStart(editableText) < 0)) {
                    install(top, after, followCaret = true, topInset = inset)
                }
            }
        }
        if (authorshipSnapshot?.matches(snapshot) == false) paintAuthorship()
        if (typographySnapshot?.matches(snapshot) == false) paintLiteralFont()
        publishSourceChange(change)
        if (change.removed.isEmpty() && change.inserted.length in 1..2 &&
            previous.anchor == change.start && previous.caret == change.start &&
            after.anchor == caret && after.caret == caret && !hasSourceComposition) {
            onTypedSourceInsertion?.invoke(change.inserted)
        }
    }

    private fun canEditSource(allowComposition: Boolean = false): Boolean =
        active && buffer.acceptsLocalEdits && (allowComposition || composition == null) && !installing && !inSourceCallback &&
            !restoringRejectedEdit && isEnabled && keyListener != null

    private fun record(edit: SourceEdit) {
        if (buffer.isReplica) return
        if (journal.savedPosition?.let { it > historyPosition } == true) journal.savedPosition = null
        history.subList(historyPosition, history.size).clear()
        history.add(edit)
        if (history.size > 256) {
            history.removeAt(0)
            journal.savedPosition = journal.savedPosition?.takeIf { it > 0 }?.minus(1)
        }
        historyPosition = history.size
    }

    private fun writeSource(change: SourceChange, beforeCommit: () -> Boolean = { true }): Boolean {
        if (!canEditSource() || !withSourceCallback { admitSourceChange(change) } || !canEditSource()) return false
        val range = SourceSpan(change.start, change.start + change.removed.length)
        if (!beforeCommit() || !buffer.replace(snapshot, range, change.inserted)) return false
        snapshot.close()
        snapshot = buffer.snapshot()
        return true
    }

    private fun writeSourceChanges(changes: List<SourceChange>): Boolean {
        if (changes.size == 1) return writeSource(changes.single())
        if (!canEditSource() || (!buffer.isReplica && onSourceTransaction == null) ||
            !withSourceCallback { changes.all(admitSourceChange) } ||
            !canEditSource() || (!buffer.isReplica && onSourceTransaction == null)
        ) return false
        val replacements = changes.map {
            SourceReplacement(it.start, it.start + it.removed.length, it.inserted)
        }
        if (!buffer.replaceMany(snapshot, replacements)) return false
        snapshot.close()
        snapshot = buffer.snapshot()
        return true
    }

    private fun publishSourceChanges(changes: List<SourceChange>) {
        if (changes.size == 1) publishSourceChange(changes.single())
        else withSourceCallback { onSourceTransaction?.invoke(changes) }
    }

    private fun publishSourceChange(change: SourceChange) = withSourceCallback { didChangeSource(change) }

    private fun publishSelectionGroup(group: List<SourceSelection>) =
        withSourceCallback { onSourceSelectionGroupChange?.invoke(group) }

    private inline fun <T> withSourceCallback(action: () -> T): T {
        inSourceCallback = true
        return try { action() } finally { inSourceCallback = false }
    }

    fun canUndoSource(): Boolean = canReplay(undo = true)
    fun canRedoSource(): Boolean = canReplay(undo = false)
    fun undoSource(): Boolean = replay(undo = true)
    fun redoSource(): Boolean = replay(undo = false)

    private fun canReplay(undo: Boolean): Boolean {
        // A correction-region marker has not changed the authored candidate.
        if (!canEditSource(allowComposition = composition?.firstTarget == null)) return false
        if (!buffer.isReplica) return if (undo) historyPosition > 0 else historyPosition < history.size
        return canUseSnapshot(snapshot) && buffer.canReplayHistory(undo) &&
            withSourceCallback { admitReplicaHistoryReplay() }
    }

    private fun replay(undo: Boolean): Boolean {
        val composing = composition != null || BaseInputConnection.getComposingSpanStart(editableText) >= 0
        if (composing) {
            if (!canEditSource(allowComposition = true)) return false
            BaseInputConnection.removeComposingSpans(editableText)
            finishNativeComposition()
        }
        return try { replayCommitted(undo) } finally {
            if (composing) context.getSystemService(InputMethodManager::class.java).restartInput(this)
        }
    }

    private fun replayCommitted(undo: Boolean): Boolean {
        if (!canReplay(undo)) return false
        if (buffer.isReplica) {
            if (!canUseSnapshot(snapshot) || !canEditSource() ||
                applyReplicaChange { buffer.replayHistory(undo) } != ReplicaUpdate.APPLIED
            ) return false
            withSourceCallback { onReplicaHistoryReplay?.invoke() }
            return true
        }
        val edit = history[if (undo) historyPosition - 1 else historyPosition]
        val changes = if (undo) edit.inverse() else edit.changes
        if (changes.any { snapshot.read(SourceSpan(it.start, it.start + it.removed.length)) != it.removed } ||
            !writeSourceChanges(changes)
        ) return false
        historyPosition += if (undo) -1 else 1
        installNearSelection(if (undo) edit.before else edit.after, restoreDirection = edit.selectionGroup != null)
        publishSourceChanges(changes)
        edit.selectionGroup?.let { publishSelectionGroup(if (undo) it.before else it.after) }
        return true
    }

    private fun installNearSelection(selected: SourceSelection, nativeCaretScroll: Boolean = false,
                                     restoreDirection: Boolean = false) {
        val top = topLine().coerceIn(0, snapshot.lineCount - 1)
        val visible = maxOf(1, height / maxOf(1, lineHeight))
        val line = snapshot.lineAt(selected.caret) ?: top
        install(if (line < top || line >= top + visible) line else top, selected, followCaret = true,
            nativeCaretScroll = nativeCaretScroll, restoreDirection = restoreDirection)
    }
}
