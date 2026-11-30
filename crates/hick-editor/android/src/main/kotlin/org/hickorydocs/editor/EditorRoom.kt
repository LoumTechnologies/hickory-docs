package org.hickorydocs.editor

import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okio.ByteString
import okio.ByteString.Companion.toByteString
import org.json.JSONArray
import org.json.JSONObject
import org.json.JSONTokener
import java.io.ByteArrayOutputStream
import java.security.SecureRandom
import java.util.concurrent.TimeUnit

/** One UI-thread room session. Release it after its mounted view is removed. */
class EditorRoom private constructor(endpoint: String, private val changed: (State) -> Unit,
                                     openBuffer: (UInt, (ByteArray) -> Unit) -> EditorBuffer) : AutoCloseable {
    enum class State { CONNECTING, SYNCED, OFFLINE, PREVIEW_CONFLICT, FAILED, CLOSED }

    constructor(endpoint: String, savedPreview: ByteArray? = null, changed: (State) -> Unit = {}) :
        this(endpoint, changed, { id, emit ->
            EditorBuffer.collaborative(id, emit).also { buffer ->
                buffer.requiresRoomAdmission = true
                if (savedPreview != null) {
                    try {
                        buffer.showSavedPreview(savedPreview)
                    } catch (error: Exception) {
                        buffer.close()
                        throw error
                    }
                }
            }
        })

    private val request = Request.Builder().url(endpoint).build()
    private val handler = Handler(Looper.getMainLooper())
    private val frames = ArrayDeque<Frame>()
    private var queuedBytes = 0L
    private var editor: RustEditorView? = null
    private var socket: WebSocket? = null
    private var suspended = false
    private var locallyEdited = false
    private val reconnect = Runnable { connect() }
    private val syncDeadline = Runnable { socket?.let(::disconnected) }
    private val drain = Runnable { drainFrames() }
    private val heartbeat = Runnable { refreshPresence() }
    private val peers = LinkedHashMap<UInt, Peer>()
    private val clientID = SecureRandom().nextInt().toUInt()
    private var clock = 0L
    private var lastPresence = 0L
    private var localCaret: ByteArray? = null

    var peerCaretOffsets: Map<UInt, Long> = emptyMap()
        private set

    val buffer = openBuffer(clientID) { update ->
        locallyEdited = true
        send(UPDATE, update)
        updatePeerCarets()
    }
    var state = State.OFFLINE
        private set
    var onRemoteSourceChange: (() -> Unit)? = null
    var sourceIsCurrent: () -> Boolean = { true }

    fun attach(view: RustEditorView) {
        mainThread()
        check(state != State.CLOSED && view.ownsBuffer(buffer))
        check(editor == null || editor === view)
        editor = view
        view.roomCaretChanged = { selection -> publishCaret(selection?.caret) }
        view.roomDetached = { detach(view) }
        connect()
    }

    fun detach(view: RustEditorView) {
        mainThread()
        if (editor !== view) return
        retireSocket(graceful = true)
        editor = null
        onRemoteSourceChange = null
        view.roomCaretChanged = null
        view.roomDetached = null
        if (!terminal()) transition(State.OFFLINE)
    }

    fun suspend() {
        mainThread()
        if (terminal()) return
        suspended = true
        retireSocket(graceful = true)
        transition(State.OFFLINE)
    }

    fun resume() {
        mainThread()
        suspended = false
        connect()
    }

    private fun connect() {
        if (editor == null || socket != null || suspended || terminal()) return
        if (!sourceIsCurrent()) { fail(); return }
        handler.removeCallbacks(reconnect)
        transition(State.CONNECTING)
        if (state != State.CONNECTING || suspended || socket != null) return
        socket = client.newWebSocket(request, object : WebSocketListener() {
            override fun onOpen(webSocket: WebSocket, response: Response) {
                handler.post {
                    if (socket !== webSocket) return@post
                    val vector = buffer.stateVector() ?: run { fail(); return@post }
                    send(STEP_ONE, vector)
                }
            }

            override fun onMessage(webSocket: WebSocket, bytes: ByteString) {
                handler.post { if (socket === webSocket) receive(bytes.toByteArray()) }
            }

            override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) {
                handler.post { disconnected(webSocket) }
            }

            override fun onClosing(webSocket: WebSocket, code: Int, reason: String) {
                handler.post { disconnected(webSocket) }
            }

            override fun onClosed(webSocket: WebSocket, code: Int, reason: String) {
                handler.post { disconnected(webSocket) }
            }
        })
        handler.postDelayed(syncDeadline, 8_000)
    }

    private fun send(kind: Int, payload: ByteArray) {
        if (socket == null) return
        if (!sourceIsCurrent()) { fail(); return }
        val packet = ByteArrayOutputStream()
        packet.write(0) // Hickory Yjs channel
        packet.write(0) // sync envelope
        packet.write(kind)
        packet.payload(payload)
        sendPacket(packet)
    }

    private fun sendPacket(packet: ByteArrayOutputStream) {
        val connection = socket ?: return
        if (!connection.send(packet.toByteArray().toByteString())) disconnected(connection)
    }

    private fun receive(bytes: ByteArray) {
        if (!sourceIsCurrent()) { fail(); return }
        if (bytes.isEmpty() || bytes[0] != 0.toByte()) return
        if (queuedBytes + bytes.size > MAX_PENDING) {
            socket?.let(::disconnected)
            return
        }
        val reader = RoomReader(bytes)
        try {
            while (reader.more) {
                when (reader.number()) {
                    0 -> {
                        val kind = reader.number()
                        if (kind !in STEP_ONE..UPDATE) break
                        val payload = reader.payload()
                        frames.addLast(Frame(kind, payload))
                        queuedBytes += payload.size + FRAME_OVERHEAD
                    }
                    1 -> receivePresence(reader.payload())
                    else -> break
                }
                if (queuedBytes > MAX_PENDING) {
                    socket?.let(::disconnected)
                    return
                }
            }
        } catch (_: IllegalArgumentException) {
            fail()
            return
        }
        drainFrames()
    }

    private fun drainFrames() {
        handler.removeCallbacks(drain)
        val target = editor ?: return
        val connection = socket ?: return
        while (socket === connection && frames.isNotEmpty()) {
            if (!sourceIsCurrent()) { fail(); return }
            val frame = frames.first()
            if (frame.kind == STEP_ONE) {
                frames.removeFirst()
                queuedBytes -= frame.data.size + FRAME_OVERHEAD
                if (locallyEdited) {
                    val diff = buffer.updateSince(frame.data) ?: run { fail(); return }
                    send(STEP_TWO, diff)
                }
                continue
            }
            val preview = buffer.hasSavedPreview
            when (val result = target.applyReplicaUpdate(frame.data)) {
                ReplicaUpdate.BUSY -> { handler.postDelayed(drain, 50); return }
                ReplicaUpdate.REFUSED -> { fail(); return }
                ReplicaUpdate.APPLIED, ReplicaUpdate.UNCHANGED -> {
                    frames.removeFirst()
                    queuedBytes -= frame.data.size + FRAME_OVERHEAD
                    if (frame.kind == STEP_TWO && state == State.CONNECTING) {
                        if (!target.admitReplicaPreview()) {
                            fail(State.PREVIEW_CONFLICT)
                            return
                        }
                        handler.removeCallbacks(syncDeadline)
                        buffer.roomAdmitted = true
                        transition(State.SYNCED)
                        if (socket === connection) refreshPresence()
                    }
                    updatePeerCarets()
                    if (!preview && result == ReplicaUpdate.APPLIED && socket === connection) onRemoteSourceChange?.invoke()
                }
            }
        }
    }

    private fun disconnected(connection: WebSocket) {
        if (socket !== connection) return
        retireSocket()
        transition(State.OFFLINE)
        if (!suspended && state == State.OFFLINE) handler.postDelayed(reconnect, 1_000)
    }

    private fun retireSocket(graceful: Boolean = false) {
        handler.removeCallbacks(reconnect)
        handler.removeCallbacks(syncDeadline)
        handler.removeCallbacks(drain)
        handler.removeCallbacks(heartbeat)
        val old = socket
        socket = null
        if (old != null) {
            if (graceful && state == State.SYNCED && old.send(presencePacket(removing = true))) old.close(1000, null)
            else old.cancel()
        }
        frames.clear()
        queuedBytes = 0
        localCaret = null
        lastPresence = 0
        peers.clear()
        updatePeerCarets()
    }

    private fun fail(reason: State = State.FAILED) {
        retireSocket()
        buffer.roomAdmitted = false
        transition(reason)
    }

    private fun terminal(): Boolean =
        state == State.FAILED || state == State.PREVIEW_CONFLICT || state == State.CLOSED

    private fun transition(next: State) {
        if (state == next) return
        state = next
        changed(next)
    }

    override fun close() {
        mainThread()
        if (state == State.CLOSED) return
        retireSocket(graceful = true)
        editor?.roomDetached = null
        editor?.roomCaretChanged = null
        editor = null
        onRemoteSourceChange = null
        buffer.close()
        transition(State.CLOSED)
    }

    private fun mainThread() {
        check(Looper.myLooper() === handler.looper)
    }

    private fun publishCaret(offset: Long?) {
        if (state != State.SYNCED) return
        val next = offset?.let { at -> buffer.snapshot().use { buffer.anchor(it, at, true) } }
        if (localCaret.contentEquals(next)) return
        localCaret = next
        sendPresence()
    }

    private fun refreshPresence() {
        if (state != State.SYNCED) return
        if (!sourceIsCurrent()) { fail(); return }
        val now = SystemClock.elapsedRealtime()
        var expired = false
        // Retain recent clocks so a delayed packet cannot resurrect a caret.
        peers.values.removeAll { it.position == null && now - it.seen >= 60_000 }
        for (peer in peers.values) {
            if (peer.position != null && now - peer.seen >= 30_000) {
                peer.position = null
                expired = true
            }
        }
        if (expired) updatePeerCarets()
        if (lastPresence == 0L) publishCaret(editor?.takeIf { it.hasFocus() }?.sourceSelection()?.caret)
        if (now - lastPresence >= 15_000 || lastPresence == 0L) sendPresence()
        if (state == State.SYNCED) handler.postDelayed(heartbeat, 3_000)
    }

    private fun sendPresence() {
        val connection = socket ?: return
        lastPresence = SystemClock.elapsedRealtime()
        if (!connection.send(presencePacket(removing = false))) disconnected(connection)
    }

    private fun presencePacket(removing: Boolean): ByteString {
        val state = if (removing) "null" else JSONObject().apply {
            localCaret?.let { put(CARET_FIELD, JSONArray(it.map { byte -> byte.toInt() and 255 })) }
        }.toString()
        val awareness = ByteArrayOutputStream()
        awareness.unsigned(1)
        awareness.unsigned(clientID.toLong())
        awareness.unsigned(++clock)
        awareness.payload(state.toByteArray(Charsets.UTF_8))
        return ByteArrayOutputStream().apply {
            write(0)
            write(1)
            payload(awareness.toByteArray())
        }.toByteArray().toByteString()
    }

    private fun receivePresence(data: ByteArray) {
        if (data.size > MAX_AWARENESS_BYTES) return
        val now = SystemClock.elapsedRealtime()
        try {
            val reader = RoomReader(data, 0)
            val count = reader.number()
            if (count > MAX_PEERS) return
            repeat(count) {
                val actor = reader.unsigned()
                val counter = reader.unsigned()
                val json = reader.payload()
                if (actor > UInt.MAX_VALUE.toLong() || actor.toUInt() == clientID) return@repeat
                val id = actor.toUInt()
                val value = JSONTokener(json.toString(Charsets.UTF_8)).nextValue()
                val gone = value == JSONObject.NULL
                val prior = peers[id]
                if (prior == null && peers.size >= MAX_PEERS) return@repeat
                if (prior != null && (counter < prior.clock || counter == prior.clock && !gone)) return@repeat
                val position = (value as? JSONObject)?.optJSONArray(CARET_FIELD)?.let(::caretBytes)
                peers[id] = Peer(counter, now, position)
            }
        } catch (_: IllegalArgumentException) {
            // Presence can be dropped without risking source state.
        } catch (_: org.json.JSONException) {
            // An invalid peer profile has no source authority.
        }
        updatePeerCarets()
    }

    private fun caretBytes(array: JSONArray): ByteArray? {
        if (array.length() !in 1..64) return null
        return ByteArray(array.length()) { index ->
            val number = (array.opt(index) as? Number)?.toDouble() ?: return null
            if (number !in 0.0..255.0 || number != number.toInt().toDouble()) return null
            number.toInt().toByte()
        }
    }

    private fun updatePeerCarets() {
        peerCaretOffsets = buildMap {
            if (!buffer.hasSavedPreview) {
                for ((id, peer) in peers) peer.position?.let(buffer::resolve)?.let { put(id, it) }
            }
        }
        editor?.setRoomCarets(peerCaretOffsets)
    }

    private fun ByteArrayOutputStream.unsigned(value: Long) {
        var left = value
        while (left >= 128) {
            write((left.toInt() and 127) or 128)
            left = left ushr 7
        }
        write(left.toInt())
    }

    private fun ByteArrayOutputStream.payload(value: ByteArray) {
        unsigned(value.size.toLong())
        write(value)
    }

    private data class Peer(val clock: Long, val seen: Long, var position: ByteArray?)
    private data class Frame(val kind: Int, val data: ByteArray)

    private class RoomReader(private val bytes: ByteArray, private var offset: Int = 1) {
        val more get() = offset < bytes.size

        fun number(): Int = unsigned().also { require(it <= Int.MAX_VALUE) }.toInt()

        fun unsigned(): Long {
            var result = 0L
            for (shift in 0..49 step 7) {
                require(more)
                val byte = bytes[offset++].toInt() and 255
                result = result or ((byte.toLong() and 127) shl shift)
                if (byte < 128) return result
            }
            throw IllegalArgumentException("Invalid room frame")
        }

        fun payload(): ByteArray {
            val start = offsetAfterLength()
            return bytes.copyOfRange(start, offset)
        }

        private fun offsetAfterLength(): Int {
            val length = number()
            require(length <= bytes.size - offset)
            val start = offset
            offset += length
            return start
        }
    }

    companion object {
        /** Stage an existing mounted revision for admission without replacing the native view. */
        fun adoptingSavedSource(endpoint: String, view: RustEditorView, expected: EditorSnapshot,
                                changed: (State) -> Unit = {}): EditorRoom? = try {
            EditorRoom(endpoint, changed) { id, emit ->
                view.stageReplicaPreview(expected, id, emit) ?: throw PreviewUnavailable()
            }
        } catch (_: PreviewUnavailable) {
            null
        }

        private class PreviewUnavailable : Exception()
        private const val STEP_ONE = 0
        private const val STEP_TWO = 1
        private const val UPDATE = 2
        private const val MAX_PENDING = 16 * 1024 * 1024L
        private const val FRAME_OVERHEAD = 16L
        private const val MAX_PEERS = 512
        private const val MAX_AWARENESS_BYTES = 256 * 1024
        private const val CARET_FIELD = "hickoryRustCaret"
        private val client = OkHttpClient.Builder().pingInterval(12, TimeUnit.SECONDS).build()
    }
}
