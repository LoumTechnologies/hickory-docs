package com.hickorydocs.simple

import android.os.Looper
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputConnectionWrapper
import android.view.inputmethod.TextAttribute
import androidx.annotation.RequiresApi
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.ExperimentalComposeUiApi
import androidx.compose.ui.platform.InterceptPlatformTextInput
import androidx.compose.ui.platform.PlatformTextInputInterceptor
import androidx.compose.ui.platform.PlatformTextInputMethodRequest

@OptIn(ExperimentalComposeUiApi::class)
@Composable
internal fun SourceSnippetInputSession(
    buffer: DocumentBuffer,
    pairInput: AndroidPairInput,
    content: @Composable () -> Unit,
) {
    // A stable interceptor keeps Compose's input session attached when field
    // context, diagnostics or the rest of the editor recomposes.
    val interceptor = remember(buffer, pairInput) {
        PlatformTextInputInterceptor { original, next ->
            val request = PlatformTextInputMethodRequest { attributes ->
                MarkedSnippetConnection(original.createInputConnection(attributes), buffer, pairInput)
            }
            next.startInputMethod(request)
        }
    }
    InterceptPlatformTextInput(interceptor, content)
}

private class MarkedSnippetConnection(
    target: InputConnection,
    private val buffer: DocumentBuffer,
    private val pairInput: AndroidPairInput,
) : InputConnectionWrapper(target, false) {
    private val snippets get() = buffer.snippets
    private var batchOffer: AndroidPairInput.Offer? = null
    private var batchHasEdit = false
    private val identity = Any()
    private var batchDepth = 0
    private var markedBatch = false

    // Binder requests are marshalled to the view thread by the platform.
    // If a host delegates a call elsewhere, let the native editor own it.
    private inline fun native(
        markedEvent: Boolean = false,
        before: () -> Unit = {},
        body: () -> Boolean,
    ): Boolean {
        if (Looper.myLooper() != Looper.getMainLooper()) return body()
        if (markedEvent && batchDepth > 0) {
            markedBatch = true
            invalidateBatchOffer()
        }
        if (markedEvent) snippets.enteringMarkedEvent()
        val accepted = try {
            before()
            body()
        } finally {
            if (markedEvent) snippets.leavingMarkedEvent()
        }
        if (batchDepth == 0) snippets.settleMarkedInput(identity)
        return accepted
    }

    private fun invalidateBatchOffer() {
        batchHasEdit = true
        pairInput.retire(batchOffer)
        batchOffer = null
    }

    private inline fun typed(key: AndroidPairKey?, body: () -> Boolean): Boolean {
        if (Looper.myLooper() != Looper.getMainLooper()) return body()
        val eligible = key?.takeIf { !markedBatch && !snippets.inMarkedInput && buffer.state.composition == null }
        if (batchDepth > 0 && (batchHasEdit || eligible == null)) {
            invalidateBatchOffer()
            return body()
        }
        val offered = eligible?.let { pairInput.offer(buffer.state.selection, buffer.sourceRevision, it) }
        if (batchDepth > 0) {
            batchHasEdit = true
            batchOffer = offered
            return body()
        }
        return try { body() } finally { pairInput.retire(offered) }
    }

    private fun inserted(text: CharSequence?, newCursorPosition: Int): AndroidPairKey? =
        text?.toString()?.takeIf { it.isNotEmpty() && newCursorPosition == 1 }?.let { AndroidPairKey.Insert(it) }

    private fun deleted(before: Int, after: Int): AndroidPairKey? =
        AndroidPairKey.Backspace.takeIf { before == 1 && after == 0 && buffer.state.selection.collapsed }

    private fun starts() = snippets.beginMarkedInput(identity)
    private fun startsRegion(start: Int, end: Int) =
        snippets.beginMarkedInput(identity, CompletionSelection(minOf(start, end), maxOf(start, end)))

    override fun setComposingText(text: CharSequence?, newCursorPosition: Int): Boolean =
        native(markedEvent = true, before = ::starts) { super.setComposingText(text, newCursorPosition) }

    @RequiresApi(33)
    override fun setComposingText(text: CharSequence, newCursorPosition: Int, textAttribute: TextAttribute?): Boolean =
        native(markedEvent = true, before = ::starts) { super.setComposingText(text, newCursorPosition, textAttribute) }

    override fun setComposingRegion(start: Int, end: Int): Boolean =
        native(markedEvent = true, before = { startsRegion(start, end) }) { super.setComposingRegion(start, end) }

    @RequiresApi(33)
    override fun setComposingRegion(start: Int, end: Int, textAttribute: TextAttribute?): Boolean =
        native(markedEvent = true, before = { startsRegion(start, end) }) { super.setComposingRegion(start, end, textAttribute) }

    override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean =
        typed(inserted(text, newCursorPosition)) {
            native(before = { snippets.markCommitRequested(identity) }) { super.commitText(text, newCursorPosition) }
        }

    @RequiresApi(33)
    override fun commitText(text: CharSequence, newCursorPosition: Int, textAttribute: TextAttribute?): Boolean =
        typed(inserted(text, newCursorPosition)) {
            native(before = { snippets.markCommitRequested(identity) }) { super.commitText(text, newCursorPosition, textAttribute) }
        }

    override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean =
        typed(deleted(beforeLength, afterLength)) { super.deleteSurroundingText(beforeLength, afterLength) }

    override fun deleteSurroundingTextInCodePoints(beforeLength: Int, afterLength: Int): Boolean =
        typed(deleted(beforeLength, afterLength)) { super.deleteSurroundingTextInCodePoints(beforeLength, afterLength) }

    override fun performContextMenuAction(id: Int): Boolean =
        typed(null) { super.performContextMenuAction(id) }

    override fun finishComposingText(): Boolean =
        typed(null) {
            native(before = { snippets.markCommitRequested(identity) }) { super.finishComposingText() }
        }

    override fun beginBatchEdit(): Boolean {
        val accepted = super.beginBatchEdit()
        if (accepted && Looper.myLooper() == Looper.getMainLooper()) batchDepth++
        return accepted
    }

    override fun endBatchEdit(): Boolean {
        if (Looper.myLooper() != Looper.getMainLooper()) return super.endBatchEdit()
        if (batchDepth > 0) batchDepth--
        val marked = markedBatch
        if (batchDepth > 0) return native(markedEvent = marked) { super.endBatchEdit() }
        markedBatch = false
        return try {
            native(markedEvent = marked) { super.endBatchEdit() }
        } finally {
            pairInput.retire(batchOffer)
            batchOffer = null
            batchHasEdit = false
        }
    }

    override fun closeConnection() {
        super.closeConnection()
        if (Looper.myLooper() == Looper.getMainLooper()) {
            pairInput.retire(batchOffer)
            snippets.settleMarkedInput(identity, closing = true)
        }
    }
}
