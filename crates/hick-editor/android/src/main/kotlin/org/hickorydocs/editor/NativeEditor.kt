package org.hickorydocs.editor

import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.json.JSONArray

internal object NativeEditor {
    init { System.loadLibrary("hick_editor_jni") }

    external fun open(source: ByteArray): Long
    external fun close(handle: Long)
    external fun capture(handle: Long): Long
    external fun release(handle: Long)
    external fun matches(first: Long, second: Long): Boolean
    external fun sameText(first: Long, second: Long): Boolean
    external fun length(snapshot: Long): Long
    external fun byteLength(snapshot: Long): Long
    external fun lines(snapshot: Long): Long
    external fun line(snapshot: Long, line: Long): LongArray?
    external fun lineAt(snapshot: Long, offset: Long): Long
    external fun literalMatches(snapshot: Long, start: Int, end: Int, needle: ByteArray, limit: Int): IntArray?
    external fun readUtf16(snapshot: Long, start: Long, end: Long): String?
    external fun markdownBlocks(snapshot: Long): ByteArray?
    external fun wrapLine(utf8: ByteArray, advances: IntArray, width: Int, indent: Int, code: Boolean): IntArray?
    external fun indexCode(snapshot: Long): Long
    external fun closeCodeIndex(index: Long)
    external fun wrapCodeWindow(index: Long, start: Long, end: Long, utf8: ByteArray, advances: IntArray,
                                width: Int, indent: Int): IntArray?
    external fun literalMarkdownCell(replacement: ByteArray): Boolean
    external fun replace(handle: Long, snapshot: Long, start: Long, end: Long, text: ByteArray): Boolean
    external fun replaceMany(handle: Long, snapshot: Long, batch: ByteArray, count: Int): Boolean
    external fun supportsReplica(): Boolean
    external fun replicaOpen(client: Int): Long
    external fun replicaCanReplay(handle: Long, undo: Boolean): Boolean
    external fun replicaReplay(handle: Long, undo: Boolean): ByteArray?
    external fun replicaClose(handle: Long)
    external fun replicaCapture(handle: Long): Long
    external fun replicaReplace(handle: Long, base: Long, start: Long, end: Long, text: ByteArray): ByteArray?
    external fun replicaReplaceMany(handle: Long, base: Long, batch: ByteArray, count: Int): ByteArray?
    external fun replicaVector(handle: Long): ByteArray?
    external fun replicaDiff(handle: Long, vector: ByteArray): ByteArray?
    external fun replicaApply(handle: Long, update: ByteArray): Int
    external fun replicaAnchor(handle: Long, base: Long, offset: Long, right: Boolean): ByteArray?
    external fun replicaResolve(handle: Long, anchor: ByteArray): Long
}

internal data class SourceSpan(val start: Long, val end: Long)

/** One replacement over half-open UTF-16 offsets in the batch's base snapshot. */
data class SourceReplacement(val start: Long, val end: Long, val text: String)

data class EditorMarkdownCell(val text: String, val start: Long?, val end: Long?)
data class EditorMarkdownBlock(val firstLine: Long, val endLine: Long, val equation: String?,
    val rows: List<List<EditorMarkdownCell>>, val inline: LongRange? = null)

class EditorBuffer private constructor(private var handle: Long, replica: Boolean,
                                       private var onUpdate: (ByteArray) -> Unit) : AutoCloseable {
    internal var isReplica = replica
        private set
    internal var requiresRoomAdmission = false
    internal var roomAdmitted = false
    private var savedPreview = 0L
    internal val hasSavedPreview get() = savedPreview != 0L
    internal val acceptsLocalEdits get() = handle != 0L && !hasSavedPreview && (!requiresRoomAdmission || roomAdmitted)
    constructor(source: ByteArray) : this(NativeEditor.open(source).also {
        require(it != 0L) { "The editor requires valid UTF-8 source." }
    }, false, {})

    companion object {
        /** Use one unique actor ID per replica. Send updates after the view's current input event. */
        fun collaborative(clientID: UInt, onUpdate: (ByteArray) -> Unit): EditorBuffer {
            check(NativeEditor.supportsReplica()) { "Rebuild the Android editor with collaboration enabled." }
            val handle = NativeEditor.replicaOpen(clientID.toInt())
            check(handle != 0L) { "The editor replica could not open." }
            return EditorBuffer(handle, true, onUpdate)
        }
    }

    fun snapshot(): EditorSnapshot {
        val snapshot = when {
            hasSavedPreview -> NativeEditor.capture(savedPreview)
            isReplica -> NativeEditor.replicaCapture(handle)
            else -> NativeEditor.capture(handle)
        }
        check(snapshot != 0L) { "The editor document is closed." }
        return EditorSnapshot(this, snapshot)
    }

    internal fun replace(base: EditorSnapshot, span: SourceSpan, text: String): Boolean {
        if (!acceptsLocalEdits || !base.belongsTo(this) || !Charsets.UTF_8.newEncoder().canEncode(text)) return false
        val bytes = text.toByteArray(Charsets.UTF_8)
        return if (isReplica) publish(NativeEditor.replicaReplace(handle, base.handle, span.start, span.end, bytes))
        else NativeEditor.replace(handle, base.handle, span.start, span.end, bytes)
    }

    /** Apply sorted replacements atomically to the document model. */
    fun replaceMany(base: EditorSnapshot, replacements: List<SourceReplacement>): Boolean {
        if (!acceptsLocalEdits || !base.belongsTo(this)) return false
        if (replacements.isEmpty()) return snapshot().use { it.matches(base) }
        val encoder = Charsets.UTF_8.newEncoder()
        val texts = replacements.map {
            if (it.start !in 0L..0xffff_ffffL || it.end !in it.start..0xffff_ffffL ||
                !encoder.canEncode(it.text)
            ) return false
            it.text.toByteArray(Charsets.UTF_8)
        }
        val size = replacements.size.toLong() * 16L + texts.sumOf { it.size.toLong() }
        if (size > Int.MAX_VALUE) return false
        val batch = ByteBuffer.allocate(size.toInt()).order(ByteOrder.LITTLE_ENDIAN)
        var offset = 0
        replacements.forEachIndexed { index, replacement ->
            val length = texts[index].size
            batch.putInt(replacement.start.toInt()).putInt(replacement.end.toInt()).putInt(offset).putInt(length)
            offset += length
        }
        for (text in texts) batch.put(text)
        return if (isReplica) publish(NativeEditor.replicaReplaceMany(handle, base.handle, batch.array(), replacements.size))
        else NativeEditor.replaceMany(handle, base.handle, batch.array(), replacements.size)
    }

    private fun publish(update: ByteArray?): Boolean {
        if (update == null) return false
        if (update.isNotEmpty()) onUpdate(update)
        return true
    }

    fun stateVector(): ByteArray? = if (isReplica) NativeEditor.replicaVector(handle) else null

    /** An empty vector requests the complete integrated history. */
    fun updateSince(vector: ByteArray): ByteArray? = if (isReplica) NativeEditor.replicaDiff(handle, vector) else null

    internal fun applyUpdate(update: ByteArray): Int = if (isReplica) NativeEditor.replicaApply(handle, update) else -1

    internal fun canReplayHistory(undo: Boolean): Boolean =
        isReplica && acceptsLocalEdits && NativeEditor.replicaCanReplay(handle, undo)

    internal fun replayHistory(undo: Boolean): Int {
        if (!canReplayHistory(undo)) return -1
        val update = NativeEditor.replicaReplay(handle, undo) ?: return -1
        if (update.isEmpty()) return 0
        onUpdate(update)
        return 1
    }

    internal fun anchor(base: EditorSnapshot, offset: Long, right: Boolean): ByteArray? =
        if (isReplica && base.belongsTo(this)) NativeEditor.replicaAnchor(handle, base.handle, offset, right) else null

    internal fun resolve(anchor: ByteArray): Long? =
        if (isReplica) NativeEditor.replicaResolve(handle, anchor).takeIf { it >= 0 } else null

    internal fun showSavedPreview(source: ByteArray) {
        check(isReplica && handle != 0L && !hasSavedPreview)
        val preview = NativeEditor.open(source)
        require(preview != 0L) { "The saved preview requires valid UTF-8 source." }
        savedPreview = preview
    }

    internal fun stageSavedSnapshot(expected: EditorSnapshot, clientID: UInt, emit: (ByteArray) -> Unit): Boolean {
        if (isReplica || handle == 0L || !expected.belongsTo(this) ||
            !snapshot().use { it.matches(expected) } || !NativeEditor.supportsReplica()
        ) return false
        val replica = NativeEditor.replicaOpen(clientID.toInt())
        if (replica == 0L) return false
        savedPreview = handle
        handle = replica
        isReplica = true
        requiresRoomAdmission = true
        onUpdate = emit
        return true
    }

    internal fun admitSavedPreview(): Boolean {
        if (!hasSavedPreview) return true
        val saved = NativeEditor.capture(savedPreview)
        val replica = NativeEditor.replicaCapture(handle)
        val matches = try {
            NativeEditor.sameText(saved, replica)
        } finally {
            NativeEditor.release(saved)
            NativeEditor.release(replica)
        }
        if (!matches) return false
        NativeEditor.close(savedPreview)
        savedPreview = 0
        return true
    }

    override fun close() {
        if (hasSavedPreview) {
            NativeEditor.close(savedPreview)
            savedPreview = 0
        }
        if (isReplica) NativeEditor.replicaClose(handle) else NativeEditor.close(handle)
        handle = 0
    }
}

class EditorSnapshot internal constructor(private val owner: EditorBuffer, handle: Long) : AutoCloseable {
    internal var handle = handle
        private set

    val length: Long get() = NativeEditor.length(handle)
    internal val byteLength: Long get() = NativeEditor.byteLength(handle)
    val lineCount: Long get() = NativeEditor.lines(handle)

    /** Compare exact revisions, including when Undo restores equal text. */
    fun matches(other: EditorSnapshot): Boolean =
        belongsTo(other.owner) && other.handle != 0L && NativeEditor.matches(handle, other.handle)

    internal fun belongsTo(buffer: EditorBuffer): Boolean = owner === buffer && handle != 0L
    internal fun line(index: Long): SourceSpan? =
        NativeEditor.line(handle, index)?.let { SourceSpan(it[0], it[1]) }

    internal fun lineAt(offset: Long): Long? = NativeEditor.lineAt(handle, offset).takeIf { it >= 0 }
    internal fun read(span: SourceSpan): String? =
        NativeEditor.readUtf16(handle, span.start, span.end)

    /** Read an exact range in UTF-16 units. Invalid or split-scalar ranges return null. */
    fun read(start: Long, end: Long): String? = read(SourceSpan(start, end))

    /** Scan one UTF-16 window and return at most limit nonoverlapping matches as start/end pairs. */
    fun literalMatches(start: Int, end: Int, needle: ByteArray, limit: Int): IntArray? =
        NativeEditor.literalMatches(handle, start, end, needle, limit)

    /** Round a position down to a scalar boundary before requesting a window. */
    fun utf16Boundary(offset: Int): Int =
        if (lineAt(offset.toLong()) != null) offset else offset - 1

    /** The authored UTF-16 extent, including the line terminator. */
    fun lineOffsets(index: Long): LongRange? = line(index)?.let { it.start until it.end }

    fun readLine(index: Long): String? = line(index)?.let(::read)

    /** Read only complete opening rows. The resulting blocks grant no write authority. */
    fun openingMarkdownBlocks(): List<EditorMarkdownBlock> {
        val limit = 32_768L
        if (length <= limit) return emptyList()
        val boundary = lineAt(limit) ?: lineAt(limit - 1) ?: return emptyList()
        val end = line(minOf(boundary, 128))?.start ?: return emptyList()
        if (end <= 0) return emptyList()
        val leading = read(0, end) ?: return emptyList()
        val first = leading.substringBefore('\n').trimEnd('\r').trimStart('\uFEFF')
        if (first == "---") return emptyList()
        var complete = 0
        var start = 0
        while (start < leading.length) {
            val newline = leading.indexOf('\n', start)
            if (newline < 0) break
            if (leading.subSequence(start, newline).isBlank()) complete = newline + 1
            start = newline + 1
        }
        if (complete == 0) return emptyList()
        val prefix = leading.substring(0, complete)
        return EditorBuffer(prefix.toByteArray(Charsets.UTF_8)).use { document ->
            document.snapshot().use { it.markdownBlocks() }
        }
    }

    /** Scan a retained revision on the host's worker. Rows and offsets refer to this snapshot. */
    fun markdownBlocks(): List<EditorMarkdownBlock> {
        check(handle != 0L) { "The editor snapshot is closed." }
        val bytes = try { NativeEditor.markdownBlocks(handle) } catch (_: UnsatisfiedLinkError) { null }
        val blocks = bytes?.let { JSONArray(it.toString(Charsets.UTF_8)) } ?: return emptyList()
        return List(blocks.length()) { index ->
            val block = blocks.getJSONObject(index)
            val rows = block.optJSONArray("rows")
            val inline = block.optJSONArray("inline")?.let { it.getLong(0) until it.getLong(1) }
            EditorMarkdownBlock(block.getLong("first"), block.getLong("end"),
                block.optString("equation").takeIf { it.isNotEmpty() }, List(rows?.length() ?: 0) { rowIndex ->
                    val row = checkNotNull(rows).getJSONArray(rowIndex)
                    List(row.length()) { column ->
                        val cell = row.getJSONObject(column)
                        val range = cell.optJSONArray("range")
                        EditorMarkdownCell(cell.getString("text"), range?.getLong(0), range?.getLong(1))
                    }
                }, inline)
        }
    }

    override fun close() {
        NativeEditor.release(handle)
        handle = 0
    }
}
