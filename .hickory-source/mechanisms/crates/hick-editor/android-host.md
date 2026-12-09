<androideditor:doc xmlns:androideditor="http://www.hickorydocs.com/1.0">
# Embed the Rust editor in Jetpack Compose

For maintainers mounting a large document in an Android application.
Compose places a native EditText in the app. It holds the visible source
window and delegates guarded document edits to Rust over JNI.

## Connect the JVM to the native buffer

Pass file bytes directly into Rust. JNI byte arrays preserve UTF-8 exactly,
including embedded NUL characters. The host only keeps opaque Rust handles.

<androideditor:copy id="editor-android-jni-lifetimes">
#include "hick_editor.h"

#include <jni.h>
#include <stdint.h>
#include <stdlib.h>

#define NATIVE(name) Java_org_hickorydocs_editor_NativeEditor_##name

static HickEditorBuffer *buffer(jlong handle) {
    return (HickEditorBuffer *)(uintptr_t)handle;
}

static HickEditorSnapshot *snapshot(jlong handle) {
    return (HickEditorSnapshot *)(uintptr_t)handle;
}

JNIEXPORT jlong JNICALL NATIVE(open)(JNIEnv *env, jobject self, jbyteArray source) {
    (void)self;
    const jsize length = (*env)->GetArrayLength(env, source);
    jbyte *input = length == 0 ? NULL : (*env)->GetByteArrayElements(env, source, NULL);
    if (length != 0 && input == NULL) return 0;
    const jlong handle = (jlong)(uintptr_t)hick_editor_open((const uint8_t *)input, (size_t)length);
    if (input != NULL) (*env)->ReleaseByteArrayElements(env, source, input, JNI_ABORT);
    return handle;
}

JNIEXPORT void JNICALL NATIVE(close)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    hick_editor_close(buffer(handle));
}

JNIEXPORT jlong JNICALL NATIVE(capture)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    return (jlong)(uintptr_t)hick_editor_snapshot(buffer(handle));
}

JNIEXPORT void JNICALL NATIVE(release)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    hick_editor_release(snapshot(handle));
}

JNIEXPORT jboolean JNICALL NATIVE(matches)(JNIEnv *env, jobject self, jlong first, jlong second) {
    (void)env; (void)self;
    return hick_editor_snapshot_matches(snapshot(first), snapshot(second)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL NATIVE(sameText)(JNIEnv *env, jobject self, jlong first, jlong second) {
    (void)env; (void)self;
    return hick_editor_snapshot_equal(snapshot(first), snapshot(second)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jlong JNICALL NATIVE(length)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    return (jlong)hick_editor_utf16_length(snapshot(handle));
}

JNIEXPORT jlong JNICALL NATIVE(byteLength)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    HickEditorSnapshot *source = snapshot(handle);
    HickEditorRange range;
    return hick_editor_utf8_range(source, 0, hick_editor_utf16_length(source), &range) == HICK_EDITOR_OK
        ? (jlong)range.end : -1;
}

JNIEXPORT jlong JNICALL NATIVE(lines)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    return (jlong)hick_editor_line_count(snapshot(handle));
}

</androideditor:copy>

Translate native UTF-16 ranges using the retained snapshot. JNI only copies the
requested bytes. Literal Find returns capped UTF-16 pairs from the same
addressing scheme, so the exact-case search needs no Java copy of the source.
The replacement path sends the same snapshot so Rust can reject stale edits.

<androideditor:copy id="editor-android-jni-slices">
JNIEXPORT jlongArray JNICALL NATIVE(line)(JNIEnv *env, jobject self, jlong handle, jlong row) {
    (void)self;
    HickEditorRange range;
    if (row < 0 || (uint64_t)row > SIZE_MAX ||
        hick_editor_line_utf16(snapshot(handle), (size_t)row, &range) != HICK_EDITOR_OK) return NULL;
    jlongArray result = (*env)->NewLongArray(env, 2);
    if (result != NULL) {
        jlong bounds[] = {(jlong)range.start, (jlong)range.end};
        (*env)->SetLongArrayRegion(env, result, 0, 2, bounds);
    }
    return result;
}

JNIEXPORT jlong JNICALL NATIVE(lineAt)(JNIEnv *env, jobject self, jlong handle, jlong offset) {
    (void)env; (void)self;
    size_t line;
    if (offset < 0 || (uint64_t)offset > SIZE_MAX ||
        hick_editor_line_at(snapshot(handle), (size_t)offset, &line) != HICK_EDITOR_OK) return -1;
    return (jlong)line;
}

typedef struct {
    jint *pairs;
    jsize used;
    jsize capacity;
} LiteralMatches;

static bool collect_literal(void *context, HickEditorRange range) {
    LiteralMatches *matches = context;
    matches->pairs[matches->used++] = (jint)range.start;
    matches->pairs[matches->used++] = (jint)range.end;
    return matches->used < matches->capacity;
}

JNIEXPORT jintArray JNICALL NATIVE(literalMatches)(JNIEnv *env, jobject self, jlong handle,
                                                    jint start, jint end, jbyteArray needle, jint limit) {
    (void)self;
    if (start < 0 || end < start || limit < 1 || limit > 10001) return NULL;
    LiteralMatches matches = {NULL, 0, 2 * limit};
    matches.pairs = malloc((size_t)matches.capacity * sizeof(jint));
    if (matches.pairs == NULL) return NULL;
    jbyte *input = (*env)->GetByteArrayElements(env, needle, NULL);
    jintArray result = NULL;
    if (input != NULL) {
        int32_t status = hick_editor_visit_literal_utf16(snapshot(handle), (size_t)start, (size_t)end,
            (const uint8_t *)input, (size_t)(*env)->GetArrayLength(env, needle),
            &matches, collect_literal);
        (*env)->ReleaseByteArrayElements(env, needle, input, JNI_ABORT);
        if (status == HICK_EDITOR_OK) {
            result = (*env)->NewIntArray(env, matches.used);
            if (result != NULL) (*env)->SetIntArrayRegion(env, result, 0, matches.used, matches.pairs);
        }
    }
    free(matches.pairs);
    return result;
}

JNIEXPORT jstring JNICALL NATIVE(readUtf16)(JNIEnv *env, jobject self, jlong handle,
                                       jlong start, jlong end) {
    (void)self;
    if (start < 0 || end < start || (uint64_t)end > SIZE_MAX || end - start > INT32_MAX)
        return NULL;
    const size_t length = (size_t)(end - start);
    if (length > SIZE_MAX / sizeof(jchar)) return NULL;
    if (hick_editor_utf8_range(snapshot(handle), (size_t)start, (size_t)end, &(HickEditorRange){0}) != HICK_EDITOR_OK)
        return NULL;
    jchar local[1024];
    jchar *units = length <= sizeof(local) / sizeof(local[0]) ? local : malloc(length * sizeof(*units));
    if (units == NULL) return NULL;
    const int32_t status = hick_editor_read_utf16(snapshot(handle), (size_t)start, (size_t)end, units, length);
    jstring result = status == HICK_EDITOR_OK ? (*env)->NewString(env, units, (jsize)length) : NULL;
    if (units != local) free(units);
    return result;
}

enum { wrap_units_limit = 32768, wrap_bytes_limit = wrap_units_limit * 3 };

typedef struct {
    int *byte_to_utf16;
    jint *advances;
    size_t bytes;
} WrapMetrics;

static bool measured_advance(void *context, size_t byte, uint32_t *out) {
    const WrapMetrics *metrics = context;
    if (byte > metrics->bytes) return false;
    const int offset = metrics->byte_to_utf16[byte];
    if (offset < 0 || metrics->advances[offset] < 0) return false;
    *out = (uint32_t)metrics->advances[offset];
    return true;
}

static jintArray wrap_line(JNIEnv *env, jbyteArray utf8, jintArray advances, jint width, jint indent,
                           bool code, const HickEditorCodeWrapIndex *index, jlong start, jlong end) {
    const jsize len = (*env)->GetArrayLength(env, utf8);
    const jsize count = (*env)->GetArrayLength(env, advances);
    if (len <= 0 || len > wrap_bytes_limit || count <= 1 || count > wrap_units_limit + 1 ||
        width <= 0 || indent < 0 || indent >= width) return NULL;
    const jlong ending = index != NULL ? end - start - (count - 1) : 0;
    if (ending < 0 || ending > 2) return NULL;
    const size_t bytes_count = (size_t)len + (size_t)ending;
    uint8_t *bytes = malloc((size_t)len);
    WrapMetrics metrics = { malloc((bytes_count + 1) * sizeof(int)), malloc((size_t)count * sizeof(jint)), bytes_count };
    HickEditorWrap *rows = NULL;
    jintArray result = NULL;
    if (bytes == NULL || metrics.byte_to_utf16 == NULL || metrics.advances == NULL) goto cleanup;
    (*env)->GetByteArrayRegion(env, utf8, 0, len, (jbyte *)bytes);
    (*env)->GetIntArrayRegion(env, advances, 0, count, metrics.advances);
    if ((*env)->ExceptionCheck(env)) goto cleanup;
    for (size_t byte = 0; byte <= bytes_count; ++byte) metrics.byte_to_utf16[byte] = -1;
    int utf16 = 0;
    for (int byte = 0; byte < len; ) {
        const uint8_t first = bytes[byte];
        const int size = first < 0x80 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
        if (byte + size > len || utf16 >= count - 1) goto cleanup;
        metrics.byte_to_utf16[byte] = utf16;
        byte += size;
        utf16 += size == 4 ? 2 : 1;
    }
    if (utf16 != count - 1 || metrics.advances[0] != 0) goto cleanup;
    for (size_t byte = (size_t)len; byte <= bytes_count; ++byte) metrics.byte_to_utf16[byte] = utf16;
    // The Rust entry points validate UTF-8 and only ask about scalar boundaries.
    rows = index != NULL
        ? hick_editor_code_wrap_window(index, (size_t)start, (size_t)end, width, indent, &metrics, measured_advance)
        : code
        ? hick_editor_wrap_code(bytes, len, width, indent, &metrics, measured_advance)
        : hick_editor_wrap_prose(bytes, len, width, true, &metrics, measured_advance);
    if (rows == NULL) goto cleanup;
    // Measurement is finished. Reuse its buffer for the returned UTF-16 offsets.
    size_t used = 0;
    const size_t total = hick_editor_wrap_count(rows);
    for (size_t i = 0; i + 1 < total && used < (size_t)count; ++i) {
        HickEditorWrapRow row;
        if (!hick_editor_wrap_row(rows, i, &row) || row.next >= (size_t)len || metrics.byte_to_utf16[row.next] < 0)
            break;
        metrics.advances[used++] = metrics.byte_to_utf16[row.next];
    }
    result = (*env)->NewIntArray(env, (jsize)used);
    if (result != NULL && used != 0) (*env)->SetIntArrayRegion(env, result, 0, (jsize)used, metrics.advances);
cleanup:
    if (rows != NULL) hick_editor_wrap_close(rows);
    free(metrics.advances);
    free(metrics.byte_to_utf16);
    free(bytes);
    return result;
}

JNIEXPORT jintArray JNICALL NATIVE(wrapLine)(JNIEnv *env, jobject self, jbyteArray utf8,
                                            jintArray advances, jint width, jint indent, jboolean code) {
    (void)self;
    return wrap_line(env, utf8, advances, width, indent, code, NULL, 0, 0);
}

JNIEXPORT jlong JNICALL NATIVE(indexCode)(JNIEnv *env, jobject self, jlong source) {
    (void)env; (void)self;
    const HickEditorSnapshot *base = snapshot(source);
    return (jlong)(uintptr_t)hick_editor_code_wrap_index_snapshot(base, 0, hick_editor_utf16_length(base));
}

JNIEXPORT void JNICALL NATIVE(closeCodeIndex)(JNIEnv *env, jobject self, jlong index) {
    (void)env; (void)self;
    hick_editor_code_wrap_index_close((HickEditorCodeWrapIndex *)(uintptr_t)index);
}

JNIEXPORT jintArray JNICALL NATIVE(wrapCodeWindow)(JNIEnv *env, jobject self, jlong index, jlong start, jlong end,
                                                  jbyteArray utf8, jintArray advances, jint width, jint indent) {
    (void)self;
    if (index == 0 || start < 0 || end < start || (uint64_t)end > SIZE_MAX) return NULL;
    return wrap_line(env, utf8, advances, width, indent, true,
                     (const HickEditorCodeWrapIndex *)(uintptr_t)index, start, end);
}

JNIEXPORT jbyteArray JNICALL NATIVE(markdownBlocks)(JNIEnv *env, jobject self, jlong base) {
    (void)self;
    HickEditorMarkdownTables *index = hick_editor_markdown_rich(snapshot(base));
    if (index == NULL) return NULL;
    size_t length = 0;
    const uint8_t *bytes = hick_editor_markdown_tables_data(index, &length);
    jbyteArray result = bytes != NULL && length <= INT32_MAX ? (*env)->NewByteArray(env, (jsize)length) : NULL;
    if (result != NULL && length != 0)
        (*env)->SetByteArrayRegion(env, result, 0, (jsize)length, (const jbyte *)bytes);
    hick_editor_markdown_tables_close(index);
    return result;
}

JNIEXPORT jboolean JNICALL NATIVE(literalMarkdownCell)(JNIEnv *env, jobject self, jbyteArray replacement) {
    (void)self;
    const jsize length = (*env)->GetArrayLength(env, replacement);
    if (length == 0) return JNI_FALSE;
    jbyte *input = (*env)->GetByteArrayElements(env, replacement, NULL);
    if (input == NULL) return JNI_FALSE;
    const bool literal = hick_editor_markdown_cell_is_literal((const uint8_t *)input, (size_t)length);
    (*env)->ReleaseByteArrayElements(env, replacement, input, JNI_ABORT);
    return literal ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL NATIVE(replace)(JNIEnv *env, jobject self, jlong document, jlong base,
                                           jlong start, jlong end, jbyteArray replacement) {
    (void)self;
    if (start < 0 || end < start || (uint64_t)end > SIZE_MAX) return JNI_FALSE;
    const jsize length = (*env)->GetArrayLength(env, replacement);
    jbyte *input = length == 0 ? NULL : (*env)->GetByteArrayElements(env, replacement, NULL);
    if (length != 0 && input == NULL) return JNI_FALSE;
    const int32_t status = hick_editor_replace(buffer(document), snapshot(base), (size_t)start, (size_t)end,
                                                (const uint8_t *)input, (size_t)length);
    if (input != NULL) (*env)->ReleaseByteArrayElements(env, replacement, input, JNI_ABORT);
    return status == HICK_EDITOR_OK ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL NATIVE(replaceMany)(JNIEnv *env, jobject self, jlong document,
                                               jlong base, jbyteArray batch, jint count) {
    (void)self;
    if (count < 0) return JNI_FALSE;
    const jsize length = (*env)->GetArrayLength(env, batch);
    jbyte *input = (*env)->GetByteArrayElements(env, batch, NULL);
    if (input == NULL) return JNI_FALSE;
    const int32_t status = hick_editor_replace_utf16_many(buffer(document), snapshot(base),
            (const uint8_t *)input, (size_t)length, (size_t)count);
    (*env)->ReleaseByteArrayElements(env, batch, input, JNI_ABORT);
    return status == HICK_EDITOR_OK ? JNI_TRUE : JNI_FALSE;
}
</androideditor:copy>

An opt-in JNI build exposes the same replica and batch ABI as the other
hosts. Copy an outgoing blob before releasing it. A null blob means the
mutation was refused. A valid, empty blob means the document did not change.

<androideditor:copy id="editor-android-jni-replica">
JNIEXPORT jboolean JNICALL NATIVE(supportsReplica)(JNIEnv *env, jobject self) {
    (void)env; (void)self;
#ifdef HICKORY_EDITOR_COLLABORATION
    return JNI_TRUE;
#else
    return JNI_FALSE;
#endif
}

#ifdef HICKORY_EDITOR_COLLABORATION
static HickEditorReplica *replica(jlong handle) {
    return (HickEditorReplica *)(uintptr_t)handle;
}

static jbyteArray copy_blob(JNIEnv *env, HickEditorBlob *blob) {
    if (!blob) return NULL;
    const size_t len = hick_editor_blob_len(blob);
    jbyteArray out = len <= INT32_MAX ? (*env)->NewByteArray(env, (jsize)len) : NULL;
    if (out != NULL && len != 0)
        (*env)->SetByteArrayRegion(env, out, 0, (jsize)len, (const jbyte *)hick_editor_blob_data(blob));
    hick_editor_blob_close(blob);
    return out;
}

JNIEXPORT jlong JNICALL NATIVE(replicaOpen)(JNIEnv *env, jobject self, jint client) {
    (void)env; (void)self;
    return (jlong)(uintptr_t)hick_editor_replica_open_with_history((uint32_t)client);
}

JNIEXPORT jboolean JNICALL NATIVE(replicaCanReplay)(JNIEnv *env, jobject self, jlong handle, jboolean undo) {
    (void)env; (void)self;
    return hick_editor_replica_can_replay_history(replica(handle), undo) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jbyteArray JNICALL NATIVE(replicaReplay)(JNIEnv *env, jobject self, jlong handle, jboolean undo) {
    (void)self;
    return copy_blob(env, hick_editor_replica_replay_history(replica(handle), undo));
}

JNIEXPORT void JNICALL NATIVE(replicaClose)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    hick_editor_replica_close(replica(handle));
}

JNIEXPORT jlong JNICALL NATIVE(replicaCapture)(JNIEnv *env, jobject self, jlong handle) {
    (void)env; (void)self;
    return (jlong)(uintptr_t)hick_editor_replica_snapshot(replica(handle));
}

JNIEXPORT jbyteArray JNICALL NATIVE(replicaReplace)(JNIEnv *env, jobject self, jlong handle, jlong base,
                                                  jlong start, jlong end, jbyteArray input) {
    (void)self;
    if (start < 0 || end < start || (uint64_t)end > SIZE_MAX) return NULL;
    const jsize len = (*env)->GetArrayLength(env, input);
    jbyte *bytes = len ? (*env)->GetByteArrayElements(env, input, NULL) : NULL;
    if (len && !bytes) return NULL;
    HickEditorBlob *blob = hick_editor_replica_replace(replica(handle), snapshot(base),
        (size_t)start, (size_t)end, (const uint8_t *)bytes, (size_t)len);
    if (bytes != NULL) (*env)->ReleaseByteArrayElements(env, input, bytes, JNI_ABORT);
    return copy_blob(env, blob);
}

JNIEXPORT jbyteArray JNICALL NATIVE(replicaReplaceMany)(JNIEnv *env, jobject self, jlong handle,
                                                       jlong base, jbyteArray input, jint count) {
    (void)self;
    if (count <= 0) return NULL;
    const jsize len = (*env)->GetArrayLength(env, input);
    jbyte *bytes = (*env)->GetByteArrayElements(env, input, NULL);
    if (!bytes) return NULL;
    HickEditorBlob *blob = hick_editor_replica_replace_utf16_many(replica(handle), snapshot(base),
        (const uint8_t *)bytes, (size_t)len, (size_t)count);
    (*env)->ReleaseByteArrayElements(env, input, bytes, JNI_ABORT);
    return copy_blob(env, blob);
}

JNIEXPORT jbyteArray JNICALL NATIVE(replicaVector)(JNIEnv *env, jobject self, jlong handle) {
    (void)self;
    return copy_blob(env, hick_editor_replica_vector(replica(handle)));
}

JNIEXPORT jbyteArray JNICALL NATIVE(replicaDiff)(JNIEnv *env, jobject self, jlong handle, jbyteArray vector) {
    (void)self;
    const jsize len = (*env)->GetArrayLength(env, vector);
    jbyte *bytes = len ? (*env)->GetByteArrayElements(env, vector, NULL) : NULL;
    if (len && !bytes) return NULL;
    HickEditorBlob *blob = hick_editor_replica_diff(replica(handle), (const uint8_t *)bytes, (size_t)len);
    if (bytes != NULL) (*env)->ReleaseByteArrayElements(env, vector, bytes, JNI_ABORT);
    return copy_blob(env, blob);
}

JNIEXPORT jint JNICALL NATIVE(replicaApply)(JNIEnv *env, jobject self, jlong handle, jbyteArray input) {
    (void)self;
    const jsize len = (*env)->GetArrayLength(env, input);
    jbyte *bytes = len ? (*env)->GetByteArrayElements(env, input, NULL) : NULL;
    if (len && !bytes) return -1;
    const jint result = hick_editor_replica_apply(replica(handle), (const uint8_t *)bytes, (size_t)len);
    if (bytes != NULL) (*env)->ReleaseByteArrayElements(env, input, bytes, JNI_ABORT);
    return result;
}

JNIEXPORT jbyteArray JNICALL NATIVE(replicaAnchor)(JNIEnv *env, jobject self, jlong handle,
                                                 jlong base, jlong offset, jboolean right) {
    (void)self;
    if (offset < 0 || (uint64_t)offset > SIZE_MAX) return NULL;
    return copy_blob(env, hick_editor_replica_anchor(replica(handle), snapshot(base), (size_t)offset, right));
}

JNIEXPORT jlong JNICALL NATIVE(replicaResolve)(JNIEnv *env, jobject self, jlong handle, jbyteArray anchor) {
    (void)self;
    const jsize len = (*env)->GetArrayLength(env, anchor);
    jbyte *bytes = (*env)->GetByteArrayElements(env, anchor, NULL);
    if (!bytes) return -1;
    size_t offset;
    const int32_t result = hick_editor_replica_resolve(replica(handle), (const uint8_t *)bytes, (size_t)len, &offset);
    (*env)->ReleaseByteArrayElements(env, anchor, bytes, JNI_ABORT);
    return result == HICK_EDITOR_OK ? (jlong)offset : -1;
}
#endif
</androideditor:copy>

Wrap handles with explicit close operations. Before Kotlin encodes an edit,
refuse malformed UTF-16 and snapshots owned by a different document.
A host can submit sorted replacements against one captured revision. Only the
replacement text crosses JNI. Rust validates the complete batch together
before publishing one new revision.
Snapshot reads stay in UTF-16 across JNI. Create the Java string from native
scratch space so reading a large workspace draft does not first allocate
another full copy on the Java heap.
Use the same Compose entry point for a standalone buffer and a replica. The
replica exposes state-vector exchange to its owning host. The host delivers
incoming packets on the UI thread and sends each accepted local batch as one
packet.

<androideditor:copy id="editor-android-kotlin-ownership">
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
</androideditor:copy>

## Mount a bounded text control using AndroidView

Keep the Android View across recomposition while its buffer identity is
stable. Compose owns the view's lifecycle. The owning application keeps the
buffer alive until the view releases its snapshot.
Before integrating a remote update, anchor the visible row and both selection
ends in the replica. Resolve them after merging and reinstall the bounded
window in the same view. Undo and Redo replay only local transactions, then
resolve the same anchors and send the resulting update to peers. Duplicate
packets leave history alone.

Draw secondary selections behind the native glyphs. Project authored offsets
through the current window so CRLF and soft-wrap breaks use native layout
geometry. A source change or active composition hides the previous overlay
without changing the native selection or the input connection. The mounted
fixture checks painted pixels and refuses to reuse an edited snapshot.

<androideditor:copy id="editor-android-compose-mount">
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

</androideditor:copy>

Record where CRLF was normalized for display. Convert local Android positions
back to source UTF-16 positions before applying an edit. Prefer the range
reported by Android's TextWatcher and fall back to a bounded comparison for
broader edits. Neither path may split a surrogate pair.

In the optional wrap modes, shape each eligible authored line with Android
and send its advances to Rust. The EditText receives the chosen visual
newlines and continuation spaces as marked ranges. Both sides of these
markers name the same source boundary. Carry the before-wrap side of a
collapsed caret through reflow, Undo and peer edits so reconstructing the
native selection keeps its visual row when the break still exists.
Markers let a native replacement
refuse any ambiguous move of display text into the source. Keep the existing
projection and original source selection while the input method edits its
private Android text. Commit the last candidate as one guarded source change
and measure the new projection after composition ends.
Reuse row breaks for identical source only while the viewport width and
measurement paint still match. Layout can change after a font update with
the same view width. Rebuild from the current source selection once Android
lays out the view, and defer the rebuild while an input candidate is active.
Measure mixed-direction runs with Android's text paint. Keep the paragraph
direction on continuations with a directional mark that shares the synthetic
newline's source boundary. Retain literal layout for explicit bidi embeddings
and Android versions without directional run measurements.
Keep the source offset at the start of the first visible continuation and the
pixel inset within that row. Capture it before Android changes font metrics or
measures the control at a new width.
After reflow, the row containing that offset goes back to the top of the view.

<androideditor:copy id="editor-android-window">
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

</androideditor:copy>

Read at most 32,768 UTF-16 units for the viewport. Keep source offsets for
a selection outside the window. Post the final scroll adjustment after view
layout and ignore it if a newer window has been mounted.
Measure complete rows within that window. Keep partial source rows literal
so a clipped code token cannot invent break opportunities. Count inserted
separators and indent against the input limit, and cut at a source boundary
when the projection would overflow. Preserve the authored line ending even
when the first row's ending fell beyond the cut.
In code mode, the Rust index keeps context from preceding authored rows.
Build large indexes off the UI thread and attach only the matching revision.
While it builds, keep isolated wrapping and ordinary input available. Use
the authored row as the contextual cache key, and give its original ending
zero display width in the JNI measurement callback.
Retain source edits separately from the EditText undo stack, which can be lost
when a viewport replaces the editable. Each entry keeps the exact text on both
sides of the edit and the two source selections.
The workspace can retain a snapshot for a command such as replace or search
navigation. The view compares Rust revision identity before projecting that
selection or admitting the replacement. Equal text after Undo still belongs to
a newer revision.

Multi-range commands record one undo entry. Run admission on every range before
changing the buffer and report the committed ranges together. Undo maps the
inverse ranges through the preceding replacements, so length changes earlier
in the document cannot shift the wrong span.

Android targets 35 and later default to ink-bounds width calculation. On the
API 36 emulator, a huge Unicode line's bounded window failed a 90-second
benchmark deadline; its sampled UI stack was in Minikin's overhang-bounds line
breaker. Select the
platform's advance-width layout for the source editor on API 35+, retaining
native glyph shaping and the same window capacity. This is an intentional
configuration difference from a current stock default; the stock comparison
keeps its default flag. Test Unicode rendering and source mappings rather than
claiming identical overhang/clipping behavior for every font.

An unwrapped width change can make TextView reveal a visible caret again and
move the reader up part of a source row. Capture its native scroll before
measurement, suppress that redundant caret reveal during layout and restore the
same viewport afterward. Bind the pending correction to snapshot identity,
window generation and directed selection. Source installs and new key, touch or
wheel navigation cancel it; an intervening edit or selection makes it obsolete.
Do not recreate the editor or add a history action to preserve a viewport.

A grouped replacement stores its before and after selections in the same
bounded journal entry as the source edits. Use the original authored ranges
and project a caret for every replacement, including unchanged ranges. A
caret between a newly joined CRLF pair advances past the separator. Local
history publishes the saved group only after its source changes commit.

For deletion, use the exact selected range or one whole grapheme beside
each caret. Inspect the previous authored row when Backspace starts at
a line boundary so it removes a CRLF as one character. Merge intersecting
or touching deletions before committing, and preserve the original group
separately so Undo can restore selections whose edits merged.

Completion uses the actual projected caret for popup placement. A hidden
caret, a stale wrap projection or active composition cannot anchor the
popup. Read the position from the EditText layout so scrolling moves the
anchor without changing the document or selection. Android can scroll a
line-end caret to the right clipping edge. Place its anchor in the last
visible pixel so typing the final character still leaves the popup usable.

Reference highlights use the same native text layout as secondary selections.
Bind them to the exact source snapshot and collapsed caret. Retire the marks
when the view loses focus or starts composing. Painting the visible part of
a range leaves the editable, viewport and selection in place.

Apply the font through Android's native metric span so painting and hit
testing use the same widths. Clip the revision-bound source ranges to
the installed editor window and leave composition spans alone.

<androideditor:copy id="editor-android-view">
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

</androideditor:copy>

Rebase the window at the edge of loaded rows. A touch can create a new caret.
A hardware key first restores a parked selection. An edit that can be
reconciled with the current Android text leaves the native control in place.
Route history keys and Android history action IDs to the source history before
revealing a parked selection. The Rust snapshot must still contain the expected
text before undo or redo can replace it.

Select All keeps the source endpoints even when only the middle of the selection
is visible. Android's pre-draw requests to reveal a projected endpoint are
skipped while the real caret is outside the window or the selection is clipped.
Clipboard and replacement commands use the source endpoints. Left and Right
collapse the selection to its corresponding endpoint. Handle these navigation
and deletion keys before the input method can act on the clipped selection.
If Android edits the native field directly, the watcher can promote an edit
that replaces exactly the projected selection. Other edits against the
clipped field are discarded and the view is restored from the source.
All source writes, including Undo and Redo, ask the host to admit the exact
delta. Report the delta only after Rust accepts it and history is updated.
An admission or notification callback can inspect source but cannot start a
second view edit while the first edit is in flight.
When admission refuses an EditText change, wait for its native callback to
finish before reinstalling the source. Block further writes during that short
interval so the next native event cannot republish the rejected text.

A real keyboard can reopen the preceding word as a composing region after
Undo removes a space. Treat an explicit Undo/Redo as a request to finish that
native composition first; otherwise every later history command would be
rejected as composing. Require the ordinary active/enabled/write and callback
boundaries before finishing, commit any actual candidate through the existing
source guard, then replay only validated source history. Restart IME input after
the action so its next connection observes the resulting source and selection.
An unchanged correction-region marker must also leave history availability
visible; a draft with native text edits still keeps the conservative query.
The real LatinIME replay covers this correction-region case; this does not
permit a peer refresh or background layout to force composition to commit.

Publish a short typed insertion only after its authored edit and caret are
committed. History replay, paste and workspace edits take other paths. The
front end can use this notification to request suggestions without treating an
Undo or a provider edit as a new keystroke.

<androideditor:copy id="editor-android-native-input">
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
</androideditor:copy>

## Connect the Compose editor to a Hickory room

Open an optional preview directly from the saved UTF-8. Sync into the replica
while that snapshot remains displayed. Only admit editing when the replica
matches the preview byte for byte, including line endings. Keep the laid-out
view and replace just its backing snapshot. A mismatch keeps the preview
read-only and reports a conflict to the host. When an editor was already
mounted before the room address was known, stage its exact current revision
as the saved preview. Keep the original buffer identity and native view.

Only an initial Sync Step 2 reply can admit writes. After admission, the
same mounted replica accepts edits offline and uses state vectors to catch
up. Keep transport callbacks on the main thread. Queue inbound frames in
order while the native view is busy with a composition. If the queue grows
too large, discard that socket and let a fresh sync recover the changes.

Send the focused caret as a Yrs relative position in the same awareness field
used by the SwiftUI and React hosts. Resolve it again after source changes.
The caret can arrive before its source history. Keep it hidden until it
resolves, and remove it when the peer leaves or its lease expires.

<androideditor:copy id="editor-android-room">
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
</androideditor:copy>

## Build the native Android library

Use the NDK's API 26 compiler for each requested Rust Android target. The
same library can load on 4 KB and 16 KB devices when its ELF load segments
use 16 KB alignment. Set that alignment explicitly so changing NDK versions
or target ABIs does not change the packaging requirement.
[Android page size guidance](https://developer.android.com/guide/practices/page-sizes)

<androideditor:copy id="editor-android-link">
#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 2 ]]; then
    echo "Usage: bash build-jni.sh NDK_DIRECTORY SCRATCH_DIRECTORY [arm64-v8a | x86_64]..." >&2
    exit 2
fi

example="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd -- "$example/../../../.." && pwd)"
ndk="$(cd -- "$1" && pwd)"
mkdir -p -- "$2"
scratch="$(cd -- "$2" && pwd)"
shift 2
if [[ $# -eq 0 ]]; then set -- arm64-v8a; fi
case "$(uname -s)" in
    Darwin) host=darwin-x86_64 ;;
    Linux) host=linux-x86_64 ;;
    *) echo "Use an Android NDK on macOS or Linux for this script." >&2; exit 2 ;;
esac
features=ffi,markdown
defines=()
if [[ "${HICKORY_EDITOR_COLLABORATION:-}" == 1 ]]; then
    features=ffi,markdown,collaboration
    defines=(-DHICKORY_EDITOR_COLLABORATION)
fi
for abi in "$@"; do
    case "$abi" in
        arm64-v8a) target=aarch64-linux-android; linker=CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER ;;
        x86_64) target=x86_64-linux-android; linker=CARGO_TARGET_X86_64_LINUX_ANDROID_LINKER ;;
        *) echo "Unsupported editor Android ABI: $abi" >&2; exit 2 ;;
    esac
    clang="$ndk/toolchains/llvm/prebuilt/$host/bin/${target}26-clang"
    if [[ ! -x "$clang" ]]; then
        echo "Android NDK compiler missing at $clang. Pass the NDK installation directory." >&2
        exit 1
    fi
    env CARGO_TARGET_DIR="$scratch/rust" "$linker=$clang" \
        cargo rustc --manifest-path "$repo/Cargo.toml" --locked --release -p hick-editor \
          --features "$features" --target "$target" --lib --crate-type staticlib

    out="$scratch/jni/$abi"
    mkdir -p -- "$out"
    "$clang" -std=c17 -Wall -Wextra -Werror -fPIC -shared -Wl,--no-undefined \
        -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384 \
        "${defines[@]+${defines[@]}}" -I "$repo/crates/hick-editor/include" "$example/editor_jni.c" \
        "$scratch/rust/$target/release/libhick_editor.a" -ldl -lm -llog \
        -o "$out/libhick_editor_jni.so"
done
</androideditor:copy>

Use the Android and Kotlin build toolchain from the existing Simple app.
This fixture can build independently of the workspace application's APK.

<androideditor:copy id="editor-android-gradle-repositories">
pluginManagement {
    repositories { google(); mavenCentral(); gradlePluginPortal() }
    plugins {
        id("com.android.application") version "9.1.1"
        id("com.android.library") version "9.1.1"
        id("org.jetbrains.kotlin.plugin.compose") version "2.2.10"
    }
}
dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories { google(); mavenCentral() }
}

rootProject.name = "HickEditorAndroid"
include(":editor")
project(":editor").projectDir = file("../../android")
</androideditor:copy>

Build the reusable Kotlin surface and Rust JNI binary as an Android library.
The app fixture depends on the library the same way another Gradle host can.
Keep JNI method names stable when the consuming application enables shrinking.
Reject a stale or misfiled prebuilt library before it reaches the AAR. Check
the ABI from the ELF machine field and the alignment of each loadable segment.

<androideditor:copy id="editor-android-library-build">
import java.nio.ByteBuffer
import java.nio.ByteOrder

plugins {
    id("com.android.library")
    id("org.jetbrains.kotlin.plugin.compose")
}

providers.gradleProperty("editorBuildDir").orNull?.let {
    layout.buildDirectory.set(file(it).resolveSibling("editor"))
}
val editorJniDir = rootProject.file(providers.gradleProperty("editorJniDir").get())

android {
    namespace = "org.hickorydocs.editor"
    compileSdk { version = release(37) { minorApiLevel = 0 } }
    defaultConfig {
        minSdk = 26
        consumerProguardFiles("consumer-rules.pro")
    }
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    sourceSets["main"].jniLibs.srcDir(editorJniDir)
}

val verifyEditorJni by tasks.registering {
    val binaries = fileTree(editorJniDir) { include("*/libhick_editor_jni.so") }
    inputs.files(binaries)
    doLast {
        check(!binaries.isEmpty) {
            "No libhick_editor_jni.so found below $editorJniDir. Run build-jni.sh and pass its jni directory."
        }
        binaries.forEach { binary ->
            val machine = mapOf("arm64-v8a" to 183, "x86_64" to 62)[binary.parentFile.name]
            val elf = ByteBuffer.wrap(binary.readBytes()).order(ByteOrder.LITTLE_ENDIAN)
            check(machine != null && elf.capacity() >= 64 && elf.getInt(0) == 0x464c457f &&
                elf.get(4).toInt() == 2 && elf.get(5).toInt() == 1 &&
                elf.getShort(16).toInt() == 3 && elf.getShort(18).toInt() == machine
            ) { "Expected an Android ELF64 shared library for ${binary.parentFile.name}: $binary" }

            // The fixed-width ELF64 header points to a table of program headers.
            val start = elf.getLong(32)
            val stride = elf.getShort(54).toInt() and 0xffff
            val size = elf.getShort(56).toInt() and 0xffff
            check(start in 64L..elf.capacity().toLong() && stride >= 56 && size > 0 &&
                start + stride.toLong() * size <= elf.capacity()
            ) { "Invalid ELF program header table: $binary" }
            val loads = (0 until size).map { start.toInt() + it * stride }.filter { elf.getInt(it) == 1 }
            val page = 16_384L
            check(loads.isNotEmpty() && loads.all { offset ->
                val alignment = elf.getLong(offset + 48)
                alignment >= page && (alignment and (alignment - 1)) == 0L &&
                    ((elf.getLong(offset + 8) xor elf.getLong(offset + 16)) and (page - 1)) == 0L
            }) { "ELF load segments in $binary must be 16 KB aligned. Rebuild with build-jni.sh." }
        }
    }
}
tasks.named("preBuild").configure { dependsOn(verifyEditorJni) }

kotlin { compilerOptions { jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17) } }

dependencies {
    api(platform("androidx.compose:compose-bom:2025.10.01"))
    api("androidx.compose.ui:ui")
    implementation("com.squareup.okhttp3:okhttp:4.12.0")
}
</androideditor:copy>

<androideditor:copy id="editor-android-consumer-rules">
-keepclasseswithmembernames class org.hickorydocs.editor.NativeEditor {
    native <methods>;
}
</androideditor:copy>

Keep the fixture activity and its trace commands in the application. The
application uses the library's source snapshot and selection APIs for evidence.

<androideditor:copy id="editor-android-gradle-build">
plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

layout.buildDirectory.set(file(providers.gradleProperty("editorBuildDir").get()))
val editorJniDir = rootProject.file(providers.gradleProperty("editorJniDir").get())
val richMathDir = layout.buildDirectory.dir("generated/rich-math").get().asFile
val richMathSources = tasks.register<Sync>("prepareRichMathRenderer") {
    from(rootProject.file("../../../../apps/android-simple/app/src/main/java/com/hickorydocs/simple/InlineMath.kt"))
    into(richMathDir)
}


android {
    namespace = "org.hickorydocs.editor.fixture"
    compileSdk { version = release(37) { minorApiLevel = 0 } }
    defaultConfig {
        applicationId = "org.hickorydocs.editor"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "0.1.0"
        ndk {
            abiFilters.addAll(listOf("arm64-v8a", "x86_64").filter {
                editorJniDir.resolve("$it/libhick_editor_jni.so").isFile
            })
        }
    }
    sourceSets["main"].kotlin.directories.add(richMathDir.absolutePath)
    sourceSets["main"].assets.srcDir(rootProject.file("../../../../apps/apple-simple/Sources/Resources"))
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

kotlin { compilerOptions { jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17) } }

dependencies {
    implementation(project(":editor"))
    implementation(platform("androidx.compose:compose-bom:2025.10.01"))
    implementation("androidx.activity:activity-compose:1.11.0")
    implementation("androidx.compose.foundation:foundation")
    implementation("androidx.compose.ui:ui")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.10.2")
}

tasks.matching { it.name == "preBuild" }.configureEach { dependsOn(richMathSources) }
</androideditor:copy>

Enable AndroidX for Compose and limit the fixture build heap.

<androideditor:copy id="editor-android-gradle-properties">
android.useAndroidX=true
org.gradle.jvmargs=-Xmx1536m -Dfile.encoding=UTF-8
</androideditor:copy>

The source and capture data live in the fixture's application sandbox.
Android can also bind its optional test keyboard through the system IME
permission. The test keyboard has no input view. On an owned emulator it
lets hardware key events reach Compose without the regular input method
consuming them. The replay restores the original keyboard at exit.

<androideditor:copy id="editor-android-fixture-manifest">
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android">
    <uses-permission android:name="android.permission.INTERNET"/>
    <application android:label="Hickory editor fixture"
                 android:usesCleartextTraffic="true"
                 android:theme="@android:style/Theme.Material.Light.NoActionBar">
        <activity android:name=".FixtureActivity" android:exported="true"
                  android:launchMode="singleTop" android:windowSoftInputMode="adjustResize">
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>
        <service android:name=".FixtureKeyboard" android:exported="true"
                 android:permission="android.permission.BIND_INPUT_METHOD">
            <intent-filter><action android:name="android.view.InputMethod"/></intent-filter>
            <meta-data android:name="android.view.im" android:resource="@xml/fixture_keyboard"/>
        </service>
    </application>
</manifest>
</androideditor:copy>

<androideditor:copy id="editor-android-fixture-keyboard">
<input-method xmlns:android="http://schemas.android.com/apk/res/android"
              android:supportsSwitchingToNextInputMethod="false"/>
</androideditor:copy>

## Replay the same native input events through both hosts

The Activity mounts either a stock EditText or the Rust-backed Compose
component. Configure the same font, input options and viewport on both sides.
The large case opens the supplied UTF-8 before mounting the control.
The replica case mounts two Compose editors. Seed one from the other's state
vector, hold a grouped edit and a peer append, then deliver both packets.
Inspect the same Android views for exact text, a backwards selection, a
stable top row and the absence of update echoes.
The wrap replay also scrolls within one authored line. Its visible source
range should leave the early formula behind while admitting the later formula,
even though both formulas still belong to the same source row.

Give each editor the column's width explicitly: `weight` fills height but an
AndroidView can otherwise keep EditText's narrow intrinsic width. For two
mounted replicas, require the directed selection's source span to have a
fully visible native rectangle after scrolling. A fixed top-row range depends on
font metrics and device geometry and can reject a valid wrapped selection. Keep
the settled top row as the baseline and require exact equality after remote
updates and local history replay; a geometry-aware setup must not relax that
preservation check.

<androideditor:copy id="editor-android-fixture-mount">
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

</androideditor:copy>

## Recover two mounted Android room clients

Mount independent `EditorRoom` sessions in two full-width Compose editors.
The fixture accepts two endpoints so the external driver can interrupt one
transport while the other keeps editing. Commands perform a single guarded edit
or history action; later records only sample, so a slow reply cannot duplicate
input. Keep native identities, exact source, history availability, directed
selection and resolved peer carets beside screenshots of both running views.
Capture each view from the composed window with `PixelCopy`, including its
backdrop; drawing a transparent child alone omits the window behind its glyphs.
The receipt follows both asynchronous image writes. Command and copy exceptions
are recorded as failures rather than leaving the driver to infer success from a
stale file. Activity destruction also releases both room owners.

<androideditor:copy id="editor-android-live-pair">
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

</androideditor:copy>

Continue the original one-editor profiles with their native readiness and
initial-selection checks; they do not share the live pair's buffer ownership.

The service-IME profiles select café in stock EditText and the Rust view, with
the same prediction-capable native input type. This explicit fixture configuration
allows LatinIME to supply a composing word; the normal source-control default
still disables suggestions. A show command only requests the real system keyboard.
State reads expose composing spans, native text, allocated width and stable view
identity without calling an input connection or authoring an edit. After the
third real key, shrink both controls to 60 percent width and restore them before
continuing. The native composing text and spans must survive both allocations;
Rust must also retain its private source and original selected range. Compare the
captured native viewport PNGs byte for byte at both widths; real keyboard
screenshots remain separate from these editor-only PixelCopy captures. Source CRLF stays exact on the
Rust side; the stock comparison uses native LF.

<androideditor:copy id="editor-android-fixture-open">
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

</androideditor:copy>

Capture the view itself so system bars and timestamps are outside the
comparison. For the large case, read only the authoritative tail line.
The selection fixture also records the platform clipboard and the source row
at the top of the viewport to check both exact copying and scroll stability.
The host fixture submits commands through the public API and records the same
deltas a workspace would receive.

The accessibility profiles capture the actual native node's text, class, edit
state, UTF-16 selection, movement granularities and advertised action IDs.
The fixture invokes native accessibility actions on stock and embedded controls;
all edits still pass through the real Rust source authority. The device driver
also runs UIAutomator's event listener while sending actions, verifies the
accessibility manager is enabled and retains traversal events. A stock
movement action can throw when accessibility is off, so that prerequisite is
checked before input. Stop only the recorded listener process before obtaining
an external UIAutomator hierarchy after replacement. This is not
TalkBack, a full accessibility-service gesture replay, or whole-source exposure
through a bounded window. Keep those acceptance gaps explicit.

## Mount native rich controls against retained source

The rich fixture uses the component's real Markdown index and guarded cell-edit
API. Its first worker waits behind a test latch, leaving the native editor
readable and editable. A result captured before an edit must be discarded; a
current reading supplies source-line anchors and inline source geometry.
Keep old readings owned until the activity closes so retained native controls
can exercise stale-revision refusal without dereferencing a released handle.

A native GridLayout contains labels for markup and editable literal cells.
The IME Done action commits through `replaceMarkdownCell`, retaining source
selection semantics and history. Preview rendering reuses the Simple frontend's
maintained NativeMathView and local assets through a build copy, rather than a
second renderer implementation. Popups follow the source line, and math readiness
is admitted only while its captured source and opened block remain current.
The fixture exposes no new product toolbar or sidebar.

<androideditor:copy id="editor-android-fixture-rich">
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

</androideditor:copy>

## Measure Android operations through submitted native frames

The benchmark runs one fresh process per open sample. Time file reading
separately, then compute the expected hash outside measurement. Construct the
source on a worker, mount the same Compose RustEditor, then measure seek,
input-connection typing, Undo, source-row scrolling and width changes on the UI
thread. End samples at Android's frame-commit callback; resize waits until the
new width is observable before accepting a committed frame. A forced redraw
makes even an unchanged scroll submit a frame. These are native command-to-frame
measurements, not ADB transport timings or physical touch/IME latency. A final
layout listener navigates to source zero during resize, before the deferred
restore runs; that newer request must win before a committed frame is accepted.

Keep verification outside the timed intervals. Type one character and Undo it
in separate samples, then stream the final snapshot through bounded UTF-16
reads on a worker and require its UTF-8 hash to match the input. Capture the
submitted surface with PixelCopy afterward. Read RSS and peak RSS before that
verification/capture allocation, without forced GC. The input file's decoded
source and the framework's memory are part of this fresh-process observation;
this is not an isolated Rope allocation benchmark. Refuse older/nonaccelerated
rendering rather than counting a missing frame callback as success.

<androideditor:copy id="editor-android-fixture-benchmark">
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

</androideditor:copy>

<androideditor:copy id="editor-android-fixture-record">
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
</androideditor:copy>

Send keys through Android's input dispatcher. Test navigation, selection,
deletion and Return against the stock view. Also exercise CRLF on a
supplementary character and edit the end of the repeated Blazor fixture.
Select beyond both window edges and compare the original source, clipboard
and undo state after the native commands. The fixture includes accented and
supplementary characters to catch mismatched offsets and altered line endings.
Check guarded workspace edits through the consumer app. In particular, Undo
returns the original bytes but invalidates the snapshot captured before the edit.
Use `--native-parity-only` to retain just the six stock/embedded dispatcher
states and their pixel comparison. Save each accepted full observable state
beside its PNG; retain only the accepted poll rather than repeating input. Write
the summary receipt only after all native assertions pass; longer source/window
checks remain separately selectable.

<androideditor:copy id="editor-android-adb-replay">
"""Drive the installed Compose fixture through Android's input dispatcher."""
import argparse
import asyncio
import json
import re
import os
from pathlib import Path
import subprocess
import sys
import time

PACKAGE = "org.hickorydocs.editor"
ACTIVITY = PACKAGE + "/org.hickorydocs.editor.fixture.FixtureActivity"


</androideditor:copy>

## Drive real Android room recovery from outside the app

Reuse the GTK fixture's workspace host port discovery and transparent TCP fault
proxy. Launch this disposable host in its own process session so process-group
cleanup cannot target the driving shell.
Both Android endpoints pass through a proxy to retain the host's loopback Host
validation; only the second is interrupted. Stop the clients before exiting the
async server contexts: server shutdown waits for active transports, so deferring
app cleanup until after that wait would deadlock even a successful scenario. Run ADB calls on workers so the async
proxy continues forwarding while an Activity command waits. Every command has
one unique receipt token, and polling never repeats edits. Check two distinct
attached views, a resolved peer caret, partitioned edits, both actors' local
Undo/Redo, convergence and exact persisted Unicode/CRLF. Keep the disposable
workspace, all sampled states and both view images in the fresh output directory.
The emulator's `10.0.2.2` alias is explicit; this mode is not a physical-device
network setup. Capture the final state and verify persistence before the main
driver stops the disposable app. Never query buffers after closing their owners.
A final receipt is written only after the whole scenario succeeds.

<androideditor:copy id="editor-android-room-replay">
async def replay_live_pair(args, adb, shell, read):
    # Reuse the established workspace host and real TCP fault proxy; no fake Yrs server.
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "gtk"))
    from verify_room import RoomProxy, host_port, wait_for_room, stop

    workspace = args.output / "workspace"
    workspace.mkdir()
    seed = "one 😀\r\nsecond line\r\n"
    document = workspace / "room.md"
    document.write_bytes(seed.encode())
    env = {**os.environ, "HICKORY_STATE_DIR": str((args.output / "state").resolve())}
    log = (args.output / "host.log").open("wb")
    host = await asyncio.create_subprocess_exec(str(args.room_host.resolve()), "--workspace-host", str(workspace.resolve()), "0",
        env=env, stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=log, start_new_session=True)
    serial = 0
    records = []

    async def snapshot(label, *extras):
        nonlocal serial
        serial += 1
        token = f"pair-{serial}-{label}"
        await asyncio.to_thread(shell, "am", "start", "-W", "-n", ACTIVITY, "--es", "record", token, *extras)
        state = await asyncio.to_thread(read, token)
        assert "error" not in state, state
        for index in range(2):
            image = await asyncio.to_thread(adb, "exec-out", "run-as", PACKAGE, "cat", f"files/{token}-{index}.png")
            assert image.stdout.startswith(b"\x89PNG\r\n\x1a\n")
            (args.output / f"{token}-{index}.png").write_bytes(image.stdout)
        (args.output / f"{token}.json").write_text(json.dumps(state, ensure_ascii=False, indent=2) + "\n")
        records.append(dict(label=label, token=token))
        return state

    async def wait(label, predicate, seconds=35):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            state = await snapshot(label)
            if predicate(state): return state
            await asyncio.sleep(0.2)
        raise AssertionError(f"Android live pair did not reach {label}: {state}")

    def sources(state, expected):
        return all(a["source"] == expected for a in state["actors"])

    async def action(label, actor, command, *extras):
        state = await snapshot(label, "--ei", "actor", str(actor), "--es", "pairAction", command, *extras)
        assert state["actionAccepted"], state
        return state

    try:
        port = await asyncio.wait_for(host_port(host), 20)
        entry = await asyncio.wait_for(wait_for_room(port), 20)
        route = f"/api/ws?doc=doc:{entry}"
        first, second = RoomProxy(port), RoomProxy(port)
        first_server = await asyncio.start_server(first.connect, "127.0.0.1", 0)
        second_server = await asyncio.start_server(second.connect, "127.0.0.1", 0)
        async with first_server, second_server:
            try:
                endpoints = [f"ws://10.0.2.2:{server.sockets[0].getsockname()[1]}{route}" for server in (first_server, second_server)]
                await asyncio.to_thread(shell, "am", "start", "-W", "-n", ACTIVITY, "--es", "profile", "live-pair",
                                        "--es", "firstEndpoint", endpoints[0], "--es", "secondEndpoint", endpoints[1])
                await asyncio.to_thread(read, "ready")
                joined = await wait("joined", lambda s: sources(s, seed) and all(a["roomState"] == "SYNCED" for a in s["actors"]))
                identities = [a["view"] for a in joined["actors"]]
                assert len(set(identities)) == 2 and all(a["attached"] and a["width"] > 500 for a in joined["actors"])
                await action("caret", 1, "select", "--el", "from", "6", "--el", "to", "6")
                await wait("peer-caret", lambda s: 6 in s["actors"][0]["peers"].values())
                second.interrupt(args.room_fault)
                await wait("offline", lambda s: s["actors"][1]["roomState"] in ("OFFLINE", "CONNECTING"), 40)
                await action("offline-edit", 1, "insert", "--el", "from", "0", "--es", "pairText", "O")
                await action("online-edit", 0, "insert", "--ez", "tail", "true", "--es", "pairText", "N")
                await wait("partitioned", lambda s: [a["source"] for a in s["actors"]] == [seed + "N", "O" + seed])
                await asyncio.wait_for(second.refused.wait(), 6)
                second.blocked = False
                merged = "O" + seed + "N"
                await wait("reconnected", lambda s: sources(s, merged) and all(a["roomState"] == "SYNCED" for a in s["actors"]))
                await wait("peer-caret-restored", lambda s: 1 in s["actors"][0]["peers"].values())
                await action("second-undo", 1, "undo")
                await wait("second-undone", lambda s: sources(s, seed + "N"))
                await action("second-redo", 1, "redo")
                await wait("second-redone", lambda s: sources(s, merged))
                await action("first-undo", 0, "undo")
                await wait("first-undone", lambda s: sources(s, "O" + seed))
                await action("first-redo", 0, "redo")
                final = await wait("converged", lambda s: sources(s, merged))
                assert [a["view"] for a in final["actors"]] == identities and all(a["attached"] for a in final["actors"])
                deadline = time.monotonic() + 12
                while document.read_bytes() != merged.encode() and time.monotonic() < deadline: await asyncio.sleep(0.1)
                assert document.read_bytes() == merged.encode(), "Android room source did not persist exact Unicode and CRLF"
                (args.output / "live-room.json").write_text(json.dumps(dict(fault=args.room_fault, records=records, final=final,
                    persisted=merged, endpoints=endpoints), ensure_ascii=False, indent=2) + "\n")
                print(f"Verified two Android room views, peer caret, offline edits, local Undo/Redo and exact persistence after {args.room_fault}.")
            finally:
                # Server.wait_closed waits for active transports, so stop clients
                # before exiting the server contexts, including failed scenarios.
                try:
                    await asyncio.to_thread(shell, "am", "force-stop", PACKAGE)
                finally:
                    for proxy in (first, second):
                        for writer in list(proxy.clients): writer.transport.abort()
    finally:
        await stop(host)
        log.close()


</androideditor:copy>

Select this focused room scenario before the independent native/window replays.
Require an explicit workspace-host binary rather than discovering or reusing a
server that might own a developer's real project.

Use `--accessibility-only` for five matching stock/embedded node and viewport
states. Keep UIAutomator's event listener alive while invoking actions, require
an enabled accessibility manager and a traversal event, then stop that exact
remote process before dumping the external hierarchy. A sampled native UTF-16
selection must map across authored CRLF without changing source. Apply each
action once; poll only the resulting state. This focused mode does not run the
broader device suite or claim TalkBack and whole-source accessibility coverage.

Run `--service-ime-only` on the dedicated Android 16 AOSP emulator with LatinIME
and its en_US QWERTY layout. The driver discovers the actual keyboard touch
region, taps observed relative key centers, and requires each native composing
word before sending the next tap. It never calls `setComposingText` or
`commitText`. Retain full keyboard screenshots, service state and source/native
receipts. Temporarily allow the software keyboard beside the emulator's hardware
keyboard, then restore that exact setting even on failure. This profile changes
no input-method selection or dictionary preference. Its geometry is intentionally
specific to this observed keyboard, and mismatched text fails the replay.

<androideditor:copy id="editor-android-adb-main">
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adb", type=Path)
    parser.add_argument("serial")
    parser.add_argument("apk", type=Path)
    parser.add_argument("readme", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--expect-page-size", type=int, choices=(4096, 16384))
    parser.add_argument("--room-host", type=Path)
    parser.add_argument("--room-fault", choices=("disconnect", "silent"), default="disconnect")
    focus = parser.add_mutually_exclusive_group()
    focus.add_argument("--service-ime-only", action="store_true")
    focus.add_argument("--rich-only", action="store_true")
    focus.add_argument("--benchmark-only", action="store_true")
    focus.add_argument("--accessibility-only", action="store_true")
    focus.add_argument("--native-parity-only", action="store_true")
    focus.add_argument("--live-room-only", action="store_true")
    focus.add_argument("--long-line-only", action="store_true")
    focus.add_argument("--selection-only", action="store_true")
    focus.add_argument("--large-paste-only", action="store_true")
    focus.add_argument("--arrows-only", action="store_true")
    focus.add_argument("--host-only", action="store_true")
    focus.add_argument("--secondary-selection-only", action="store_true")
    focus.add_argument("--grouped-input-only", action="store_true")
    focus.add_argument("--replicas-only", action="store_true")
    focus.add_argument("--wrapped-replicas-only", action="store_true")
    focus.add_argument("--wrap-only", action="store_true")
    focus.add_argument("--wrapped-touch-only", action="store_true")
    focus.add_argument("--wrap-font-only", action="store_true")
    focus.add_argument("--wrap-complete-only", action="store_true")
    focus.add_argument("--wrap-context-only", action="store_true")
    focus.add_argument("--wrap-anchor-only", action="store_true")
    focus.add_argument("--wrap-bidi-only", action="store_true")
    args = parser.parse_args()
    if args.live_room_only and args.room_host is None:
        parser.error("--live-room-only needs --room-host for an isolated workspace")
    args.output.mkdir()

    def adb(*command, data=None, check=True):
        return subprocess.run(
            [args.adb, "-s", args.serial, *command], input=data, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE, check=check, timeout=45
        )

    def shell(*command):
        return adb("shell", *command).stdout

    def read(name):
        for _ in range(40):
            reply = adb("exec-out", "run-as", PACKAGE, "cat", f"files/{name}.json", check=False)
            if reply.returncode == 0 and reply.stdout.startswith(b"{"):
                return json.loads(reply.stdout)
            time.sleep(0.15)
        raise RuntimeError(f"Android fixture did not write {name}.json")

    def activate(profile):
        shell("am", "force-stop", PACKAGE)
        shell("run-as", PACKAGE, "rm", "-f", "files/ready.json")
        shell("am", "start", "-W", "-n", ACTIVITY, "--es", "profile", profile)
        return read("ready")

    def record(name, *extras, accept=None, composed_pixels=False):
        # A shell input command may return before the input connection commits.
        # Sample only. Never repeat the edit while waiting for the expected state.
        for attempt in range(12):
            token = name if attempt == 0 else f"{name}-poll-{attempt}"
            capture = ("--ez", "composedPixels", "true") if composed_pixels else ()
            shell("am", "start", "-W", "-n", ACTIVITY, "--es", "record", token, *capture, *extras)
            state = read(token)
            if "captureError" in state:
                raise RuntimeError(f"Unable to capture Android editor window for {name}: {state['captureError']}")
            if (not composed_pixels or state.get("caretHit") is not None) and (accept is None or accept(state)):
                image = adb("exec-out", "run-as", PACKAGE, "cat", f"files/{token}.png").stdout
                assert image.startswith(b"\x89PNG\r\n\x1a\n"), f"Missing editor image for {name}"
                (args.output / f"{name}.png").write_bytes(image)
                if args.native_parity_only or args.accessibility_only or args.rich_only or args.service_ime_only:
                    (args.output / f"{name}.json").write_text(json.dumps(state, ensure_ascii=False, indent=2) + "\n")
                return state
            extras = ()
        details = {field: value for field, value in state.items() if field not in ("source", "clipboard", "wrappedText")}
        raise AssertionError(f"Android fixture did not reach {name}: {details}")

    def key(*event):
        shell("input", *event)

    def verify_wrapped_touch(evidence):
        original = activate("wrap-prose")["source"]
        projected = record("rust-touch-projection", accept=lambda state: state["nativeRows"] > 2)
        display = projected["wrappedText"]
        second = projected["secondRowStart"]
        # The authored break is the last newline. The two controls should
        # shape the same projection, with native offsets on the stock side.
        assert display.replace("\n", "") == original.replace("\r\n", "")
        end = display.index("\n", second)
        word_at = second
        while word_at < end and display[word_at].isspace():
            word_at += 1
        word_end = word_at
        while word_end < end and display[word_end].isalpha():
            word_end += 1
        assert word_end > word_at + 1
        target = word_at + (word_end - word_at) // 2

        def authored(offset):
            return offset - display.count("\n", 0, offset)

        aimed = record("rust-touch-coordinate", "--el", "reveal", str(authored(target)),
                       accept=lambda state: state["sourceSelection"] == [authored(target)] * 2)
        assert aimed["caretHit"][1] > projected["caretHit"][1]
        x, y = map(str, aimed["caretHit"])
        adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/native-wrap-touch.txt'", data=display.encode())
        for profile, label in (("native-wrap-touch", "native"), ("wrap-prose", "rust")):
            assert activate(profile)["source"] == (display if label == "native" else original)
            native = label == "native"
            selection_key = "selection" if native else "sourceSelection"
            selection_at = (lambda offset: offset) if native else authored
            key("tap", x, y)
            tap = record(f"{label}-wrapped-tap",
                         accept=lambda state: state[selection_key] == [selection_at(target)] * 2)
            key("swipe", x, y, x, y, "800")
            selected = [selection_at(word_at), selection_at(word_end)]
            press = record(f"{label}-wrapped-long-press",
                           accept=lambda state: state[selection_key] == selected)
            assert tap["source"] == press["source"] == (display if native else original)
            assert tap["caretHit"] == aimed["caretHit"]
            evidence[label] = {"tap": tap[selection_key], "longPress": press[selection_key],
                               "caretHit": tap["caretHit"]}
        for gesture in ("tap", "long-press"):
            reference = (args.output / f"native-wrapped-{gesture}.png").read_bytes()
            actual = (args.output / f"rust-wrapped-{gesture}.png").read_bytes()
            assert reference == actual, f"Android continuation differed after {gesture}"
        print("Matched Android taps, native word selection and viewport pixels on a wrapped continuation.")

    def verify_wrap_font(evidence):
        original = activate("wrap-prose")["source"]
        first = record("font-before", "--el", "reveal", "36", accept=lambda state: state["nativeRows"] > 2)
        assert first["sourceSelection"] == [36, 36]
        grown = record("font-grown", "--ef", "wrapFontPx", str(first["fontPx"] * 1.6),
                       accept=lambda state: state["nativeRows"] > first["nativeRows"]
                       and state["wrappedText"] != first["wrappedText"])
        restored = record("font-restored", "--ef", "wrapFontPx", str(first["fontPx"]),
                          accept=lambda state: state["wrappedText"] == first["wrappedText"]
                          and state["nativeRows"] == first["nativeRows"])
        for state in (grown, restored):
            assert state["contentWidth"] == first["contentWidth"] and state["source"] == original
            assert state["sourceSelection"] == first["sourceSelection"]
        assert (args.output / "font-before.png").read_bytes() == (args.output / "font-restored.png").read_bytes()
        evidence["fontReflow"] = {name: {key: state[key] for key in ("contentWidth", "fontPx", "nativeRows")}
                                  for name, state in (("before", first), ("grown", grown), ("restored", restored))}
        print("Verified Android font reflow at the same width with exact source and caret.")

    def verify_wrap_bidi(evidence):
        rtl = "مرحبا بالعالم אבגדה note123 🐝 example " * 6
        ltr = "Hello אבגדה مرحبا بالعالم notes 🐝 example " * 5
        original = rtl + "\r\n" + ltr + "\r\nFollowing row."
        assert activate("wrap-bidi")["source"] == original
        wrapped = record("bidi-wrap", accept=lambda state: state["nativeRows"] > 5 and state["windowFocused"])
        assert wrapped["wrappedText"].endswith("Following row.")
        direction_changes = sum(a != b for a, b in zip(wrapped["directions"], wrapped["directions"][1:]))
        assert wrapped["directions"][0] == -1 and wrapped["directions"][-1] == 1 and direction_changes == 1
        assert wrapped["wrappedText"].replace("\n", "").replace("\u200e", "").replace("\u200f", "") == original.replace("\r\n", "")
        first = wrapped["wrappedText"].split("\n", 1)[0]
        seam = len(first.encode("utf-16-le")) // 2
        record("bidi-seam", "--el", "reveal", str(seam),
               accept=lambda state: state["sourceSelection"] == [seam] * 2 and state["selection"] == [seam + 2] * 2)
        key("keyevent", "KEYCODE_DPAD_RIGHT")
        record("bidi-seam-right", accept=lambda state: state["selection"] == [seam] * 2
               and state["sourceSelection"] == [seam] * 2)
        key("keyevent", "KEYCODE_DPAD_LEFT")
        record("bidi-seam-left", accept=lambda state: state["selection"] == [seam + 2] * 2
               and state["sourceSelection"] == [seam] * 2)
        at = len(rtl[:rtl.index("مرحبا", 80) + 2].encode("utf-16-le")) // 2
        shown = record("bidi-reveal", "--el", "reveal", str(at),
                       accept=lambda state: state["sourceSelection"] == [at, at])
        key("tap", *map(str, shown["caretHit"]))
        record("bidi-tap", accept=lambda state: state["sourceSelection"] == [at, at])
        expected = original.encode("utf-16-le")
        expected = (expected[:at * 2] + "!".encode("utf-16-le") + expected[at * 2:]).decode("utf-16-le")
        record("bidi-insert", "--es", "wrapCommit", "!",
               accept=lambda state: state["source"] == expected and state["sourceSelection"] == [at + 1] * 2)
        undo = record("bidi-undo", "--es", "history", "undo",
                      accept=lambda state: state["source"] == original and state["sourceSelection"] == [at] * 2)
        assert undo["wrappedText"] == wrapped["wrappedText"]
        record("bidi-all", "--es", "clipboardAction", "all")
        record("bidi-copy", "--es", "clipboardAction", "copy",
               accept=lambda state: state["clipboard"] == original)
        evidence["bidi"] = {"directions": wrapped["directions"], "caret": shown["sourceSelection"]}
        print("Verified Android bidi wrapping, seam arrows, tap, input, Undo and exact CRLF copy.")

    def verify_wrap_anchor(evidence):
        original = activate("wrap-complete")["source"]
        record("anchor-ready", accept=lambda state: state["nativeRows"] > 200)
        first = record("anchor-before", "--ei", "wrapScrollRow", "180")
        assert first["readingOffset"] > 1_000 and first["readingInset"] == 3
        grown = record("anchor-grown", "--ef", "wrapFontPx", str(first["fontPx"] * 1.2),
                       accept=lambda state: state["nativeRows"] > first["nativeRows"])
        assert grown["contentWidth"] == first["contentWidth"]
        narrowed = record("anchor-narrowed", "--ef", "wrapWidthFraction", "0.75",
                          accept=lambda state: state["nativeRows"] > grown["nativeRows"])
        assert narrowed["contentWidth"] < grown["contentWidth"] and narrowed["fontPx"] == grown["fontPx"]
        for before, after in ((first, grown), (grown, narrowed)):
            assert after["source"] == original and after["sourceSelection"] == first["sourceSelection"]
            # The old top offset may become an interior offset of the new first row.
            drift = before["readingOffset"] - after["readingOffset"]
            assert 0 <= drift < after["readingRowUnits"], (before["readingOffset"], after["readingOffset"])
            assert after["readingInset"] == before["readingInset"]
        evidence["readingPosition"] = {
            label: {key: state[key] for key in ("readingOffset", "readingRowUnits", "readingInset", "fontPx", "contentWidth")}
            for label, state in (("before", first), ("grown", grown), ("narrowed", narrowed))
        }
        print("Verified Android font and width reflow keep the reading position inside the first visible wrapped row.")

    def verify_oversized_row_pages(evidence, middle):
        native = activate("native-long-line")["source"].encode("utf-16-le")

        def source_offset(display):
            complete_newlines = native[:display * 2].decode("utf-16-le").count("\n")
            return display + complete_newlines

        # Start both controls deep in the wide row. The measured native
        # offsets define where the caret should move among short rows.
        moves = ((True, "DOWN"), (True, "UP"), (False, "DOWN"), (False, "UP"))
        traces = {}
        for profile in ("native-long-line", "long-line"):
            native_control = profile == "native-long-line"
            if not native_control:
                activate(profile)
            selection = "selection" if native_control else "sourceSelection"
            record(f"{profile}-page-middle", "--el", "reveal", str(middle),
                   accept=lambda state: state[selection] == [middle, middle])
            results = []
            for index, (shift, direction) in enumerate(moves):
                button = f"KEYCODE_PAGE_{direction}"
                if shift:
                    key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", button)
                else:
                    key("keyevent", button)
                expected = None if native_control else traces["native-long-line"][index]
                state = record(f"{profile}-page-wide-{index}",
                               accept=None if expected is None else lambda state: state[selection] == expected)
                if native_control:
                    results.append(list(map(source_offset, state[selection])))
                else:
                    assert state["windowUnits"] <= 32768
                    if direction == "DOWN":
                        assert state["windowPrefix"].startswith(("First short row", "Following row"))
                        assert state["sourcePosition"][0] > 0
                    results.append(state[selection])
            traces[profile] = results
        assert traces["native-long-line"] == traces["long-line"], traces
        evidence["pagesAcrossWideRow"] = traces
        print("Matched native page and Shift-page selection from a 95,000-unit line.")

    def verify_long_line(evidence):
        # A giant row may consume the native span. Its middle, true end,
        # and later source rows still need valid navigation and exact edits.
        long_row = ("Android long head:" + "x" * 40_000 + "😀middle" + "y" * 55_000 + "Android long tail")
        length = len(long_row.encode("utf-16-le")) // 2
        middle = len("Android long head:") + 40_000
        verify_oversized_row_pages(evidence, middle)
        opened = activate("long-line")
        assert opened["windowUnits"] <= 32768 and opened["windowPrefix"].startswith("Android long head:")
        middle_state = record("long-middle", "--el", "reveal", str(middle),
                              accept=lambda state: state["sourceSelection"] == [middle, middle])
        assert middle_state["windowUnits"] <= 32768 and middle_state["source"] == long_row + "\r\n"
        assert middle_state["sourcePosition"] == [0, middle]
        pair = record("long-split-pair", "--el", "reveal", str(middle + 1))
        assert pair["sourceSelection"] == [middle, middle], pair["sourceSelection"]
        split_crlf = record("long-split-crlf", "--el", "reveal", str(length + 1))
        assert split_crlf["sourceSelection"] == [middle, middle], split_crlf["sourceSelection"]
        key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", "KEYCODE_MOVE_END")
        record("long-select-end", accept=lambda state: state["sourceSelection"] == [middle, length])
        key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", "KEYCODE_MOVE_HOME")
        record("long-select-home", accept=lambda state: state["sourceSelection"] == [middle, 0])
        key("keyevent", "KEYCODE_MOVE_END")
        end = record("long-end", accept=lambda state: state["sourceSelection"] == [length, length])
        assert end["sourcePosition"] == [0, length]
        key("keyevent", "KEYCODE_Z")
        record("long-type", accept=lambda state: state["source"] == long_row + "z\r\n")
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        record("long-undo", accept=lambda state: state["source"] == long_row + "\r\n")
        key("keyevent", "KEYCODE_MOVE_HOME")
        record("long-home", accept=lambda state: state["sourceSelection"] == [0, 0])
        key("keyevent", "KEYCODE_ENTER")
        record("long-crlf", accept=lambda state: state["source"] == "\r\n")
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        record("long-home-again", accept=lambda state: state["source"] == long_row + "\r\n"
               and state["sourceSelection"] == [0, 0])
        after = record("long-scroll-past", "--el", "top", "1",
                       accept=lambda state: state["windowPrefix"].startswith("First short row\n"))
        assert after["windowUnits"] <= 32768
        key("keyevent", "KEYCODE_X")
        record("long-return-to-caret", accept=lambda state: state["source"] == "x" + long_row + "\r\n")
        next_row = length + 3  # The inserted x and the source CRLF.
        next_state = record("long-next-row-position", "--el", "reveal", str(next_row),
                            accept=lambda state: state["sourceSelection"] == [next_row, next_row])
        assert next_state["sourcePosition"] == [1, 0]
        evidence["longLine"] = {"sourceUnits": length, "nativeWindowCap": 32768}
        print("Verified Compose source jumps, native line edges, CRLF and edits on a 95,000-unit row.")

    def verify_document_boundaries(evidence):
        # EditText consumes Control+Home/End. With Shift, its ordered
        # selection endpoints retain the original anchor through reversal.
        native = activate("native-selection")
        units = len(native["source"].encode("utf-16-le")) // 2
        anchor = native["selection"][0]
        steps = ((True, "END", [anchor, units]), (True, "HOME", [anchor, 0]),
                 (False, "END", [units, units]), (False, "HOME", [0, 0]))
        traces, positions = {}, {}
        for profile in ("native-selection", "selection"):
            if profile == "selection":
                initial = activate(profile)
                assert initial["source"] == native["source"] and units > initial["windowUnits"]
            selection = "selection" if profile == "native-selection" else "sourceSelection"
            states, caret_hits = [], []
            for shift, edge, expected in steps:
                modifiers = ("KEYCODE_CTRL_LEFT", "KEYCODE_SHIFT_LEFT") if shift else ("KEYCODE_CTRL_LEFT",)
                key("keycombination", "-t", "80", *modifiers, f"KEYCODE_MOVE_{edge}")
                state = record(f"{profile}-edge-{edge.lower()}-{int(shift)}", composed_pixels=True,
                               accept=lambda current: current[selection] == expected)
                assert state["source"] == native["source"]
                if profile == "selection":
                    assert state["windowUnits"] <= 32768
                states.append(state[selection])
                caret_hits.append(state["caretHit"])
            traces[profile] = states
            positions[profile] = caret_hits
        assert traces["native-selection"] == traces["selection"]
        assert positions["native-selection"] == positions["selection"], positions
        matching_images = []
        for shift, edge, _ in steps:
            tail = f"edge-{edge.lower()}-{int(shift)}.png"
            native_image = (args.output / f"native-selection-{tail}").read_bytes()
            rust_image = (args.output / f"selection-{tail}").read_bytes()
            assert native_image == rust_image, f"Rendered Android editor differs at {tail}"
            matching_images.append(tail)
        evidence["documentBoundaries"] = {
            "selections": traces, "caretCoordinates": positions, "byteIdenticalImages": matching_images,
        }
        print(f"Matched native Control+Home/End and Shift selection across {units} UTF-16 units "
              f"with {len(matching_images)} byte-identical editor images.")

    def verify_line_boundaries(evidence):
        native = activate("native-selection-lf")["source"]
        source = native.replace("\n", "\r\n")
        source_bytes = source.encode("utf-16-le")
        crlf = "\r\n".encode("utf-16-le")
        lf = "\n".encode("utf-16-le")
        end = len(source_bytes) // 2
        first_line_end = source_bytes.index(crlf) // 2

        def visible_offset(offset):
            prefix = source_bytes[:offset * 2]
            return len(prefix.replace(crlf, lf)) // 2

        steps = [
            (("CTRL_LEFT", "MOVE_END"), [end, end]),
            (("CTRL_LEFT", "SHIFT_LEFT", "MOVE_HOME"), [end, 0]),
            (("SHIFT_LEFT", "MOVE_END"), [end, first_line_end]),
            (("SHIFT_LEFT", "MOVE_HOME"), [end, 0]),
            (("MOVE_END",), [first_line_end, first_line_end]),
        ]
        traces = {}
        for profile in ("native-selection-lf", "selection"):
            windows = profile == "selection"
            if windows:
                assert activate(profile)["source"] == source
            selection = "sourceSelection" if windows else "selection"
            states = []
            for index, (keys, expected) in enumerate(steps):
                event = ("keyevent",) if len(keys) == 1 else ("keycombination", "-t", "80")
                key(*event, *(f"KEYCODE_{name}" for name in keys))
                # Compare the native control with exactly the same display
                # lines. Separately require the Rust source to keep its CRLF.
                visible = list(map(visible_offset, expected))
                state = record(f"{profile}-line-edge-{index}", composed_pixels=True,
                               accept=lambda current: current[selection] == (expected if windows else visible))
                assert state["source"] == (source if windows else native)
                states.append({"selection": visible, "caret": state["caretHit"]})
            traces[profile] = states
        assert traces["native-selection-lf"] == traces["selection"], traces
        for index in range(len(steps)):
            native_image = args.output / f"native-selection-lf-line-edge-{index}.png"
            rust_image = args.output / f"selection-line-edge-{index}.png"
            assert native_image.read_bytes() == rust_image.read_bytes(), f"Rendered Android line edge differs at step {index}"
        evidence["lineBoundaries"] = traces
        print("Matched native line-edge selection and rendered pixels across virtual windows.")

    def verify_arrows(evidence):
        native = activate("native-selection-lf")["source"]
        source = native.replace("\n", "\r\n")
        raw = source.encode("utf-16-le")
        crlf, lf = "\r\n".encode("utf-16-le"), "\n".encode("utf-16-le")

        def display(offset):
            return len(raw[:offset * 2].replace(crlf, lf)) // 2

        steps = [
            ("CTRL_LEFT", "MOVE_END"), ("CTRL_LEFT", "SHIFT_LEFT", "MOVE_HOME"),
            ("SHIFT_LEFT", "DPAD_DOWN"), ("SHIFT_LEFT", "DPAD_DOWN"), ("SHIFT_LEFT", "DPAD_UP"),
            ("DPAD_UP",), ("CTRL_LEFT", "SHIFT_LEFT", "MOVE_END"),
            ("SHIFT_LEFT", "DPAD_UP"), ("SHIFT_LEFT", "DPAD_UP"), ("SHIFT_LEFT", "DPAD_DOWN"),
            ("DPAD_DOWN",),
        ]
        traces = {}
        for mode in ("native-selection-lf", "selection"):
            windowed = mode == "selection"
            if windowed:
                assert activate(mode)["source"] == source
            states = []
            for index, keys in enumerate(steps):
                event = ("keyevent",) if len(keys) == 1 else ("keycombination", "-t", "80")
                key(*event, *(f"KEYCODE_{name}" for name in keys))
                expected = traces["native-selection-lf"][index] if windowed else None
                state = record(f"{mode}-arrow-{index}", composed_pixels=True, accept=None if expected is None
                               else lambda current: list(map(display, current["sourceSelection"])) == expected)
                assert state["source"] == (source if windowed else native)
                states.append(list(map(display, state["sourceSelection"])) if windowed else state["selection"])
            traces[mode] = states
        assert traces["native-selection-lf"] == traces["selection"], traces
        assert traces["selection"][2][1] > traces["selection"][1][1], traces
        assert traces["selection"][7][1] < traces["selection"][6][1], traces
        for index in range(len(steps)):
            native_image = args.output / f"native-selection-lf-arrow-{index}.png"
            rust_image = args.output / f"selection-arrow-{index}.png"
            assert native_image.read_bytes() == rust_image.read_bytes(), f"Rendered Android arrow movement differs at step {index}"
        evidence["verticalArrows"] = traces
        print(f"Matched native Up/Down, Shift selection and directed collapse in {len(steps)} byte-identical editor images.")

    def verify_pages(evidence):
        movements = ((False, "down"), (True, "down"), (True, "down"), (True, "up"), (False, "up"), (False, "up"))
        native = activate("native-selection-lf")
        initial = native["selection"]
        source = native["source"].replace("\n", "\r\n")
        encoded = source.encode("utf-16-le")
        crlf = "\r\n".encode("utf-16-le")
        lf = "\n".encode("utf-16-le")

        def display(offset):
            return len(encoded[:offset * 2].replace(crlf, lf)) // 2

        traces = {}
        for mode in ("native-selection-lf", "selection"):
            windowed = mode == "selection"
            if windowed:
                assert activate(mode)["source"] == source
            states = []
            for index, (shift, direction) in enumerate(movements):
                button = f"KEYCODE_PAGE_{direction.upper()}"
                if shift:
                    key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", button)
                else:
                    key("keyevent", button)
                expected = traces["native-selection-lf"][index]["selection"] if windowed else None
                state = record(f"{mode}-page-{index}", composed_pixels=True, accept=None if expected is None
                               else lambda value: list(map(display, value["sourceSelection"])) == expected)
                assert state["source"] == (source if windowed else native["source"])
                if windowed:
                    assert state["windowUnits"] <= 32768
                selection = list(map(display, state["sourceSelection"])) if windowed else state["selection"]
                states.append({"selection": selection, "caret": state["caretHit"]})
            traces[mode] = states
        assert initial == traces["selection"][-1]["selection"]
        assert traces["native-selection-lf"] == traces["selection"], traces
        for index, _ in enumerate(movements):
            native_image = args.output / f"native-selection-lf-page-{index}.png"
            rust_image = args.output / f"selection-page-{index}.png"
            assert native_image.read_bytes() == rust_image.read_bytes(), f"Rendered Android page movement differs at step {index}"
        evidence["pageMovement"] = traces
        print("Matched native Page Up/Down, Shift selection and rendered pixels across virtual windows.")

    def verify_document_selection(evidence):
        verify_document_boundaries(evidence)
        verify_line_boundaries(evidence)
        verify_pages(evidence)
        verify_arrows(evidence)
        original = activate("selection")["source"]
        units = len(original.encode("utf-16-le")) // 2
        entire = [0, units]
        scroll = record("selection-scroll", "--el", "top", "2000")
        assert scroll["sourceTopLine"] == 2000, scroll["sourceTopLine"]

        def shortcut(letter):
            key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", f"KEYCODE_{letter}")

        def restored(state):
            return state["source"] == original and state["sourceSelection"] == entire

        shortcut("A")
        selected = record("selection-all-key", accept=restored)
        assert selected["sourceTopLine"] == scroll["sourceTopLine"]
        assert 0 <= selected["selection"][0] < selected["selection"][1] <= selected["windowUnits"] <= 32768
        record("selection-all-menu", "--es", "clipboardAction", "all", accept=restored)
        record("selection-copy-menu", "--es", "clipboardAction", "copy",
               accept=lambda state: restored(state) and state["clipboard"] == original)

        key("keyevent", "KEYCODE_X")
        record("selection-type", accept=lambda state: state["source"] == "x" and
               state["sourceSelection"] == [1, 1])
        shortcut("Z")
        record("selection-type-undo", accept=restored)

        record("selection-paste", "--ez", "fixturePaste", "true", "--es", "clipboardAction", "paste",
               accept=lambda state: state["source"] == "replacement 🐾\r\nnext")
        shortcut("Z")
        record("selection-paste-undo", accept=restored)
        shortcut("X")
        record("selection-cut-key", accept=lambda state: state["source"] == "" and
               state["clipboard"] == original and state["sourceSelection"] == [0, 0])
        shortcut("Z")
        record("selection-cut-undo", accept=restored)

        key("keyevent", "KEYCODE_DEL")
        record("selection-delete", accept=lambda state: state["source"] == "")
        shortcut("Z")
        record("selection-delete-undo", accept=restored)
        readonly = record("selection-read-only", "--ez", "readOnly", "true",
                          "--ez", "fixturePaste", "true", "--es", "clipboardAction", "cut")
        assert readonly["source"] == original and readonly["clipboard"] == "replacement 🐾\nnext"
        readonly = record("selection-read-only-paste", "--es", "clipboardAction", "paste")
        assert readonly["source"] == original
        key("keyevent", "KEYCODE_DPAD_RIGHT")
        record("selection-collapse-right", accept=lambda state: state["sourceSelection"] == [units, units])
        shortcut("A")
        record("selection-before-left", accept=restored)
        key("keyevent", "KEYCODE_DPAD_LEFT")
        record("selection-collapse-left", accept=lambda state: state["sourceSelection"] == [0, 0])
        evidence["selection"] = {"sourceUnits": units, "nativeWindowUnits": selected["windowUnits"]}
        print(f"Verified document selection, clipboard, replacement and undo over {units} UTF-16 units.")

    def verify_host_commands(evidence):
        sample = "a😀\r\nsecond café\r\n"
        assert activate("host")["source"] == sample
        assert record("host-atomic-model-edits", "--es", "sourceCommand", "atomic-model-edits")["sourceCommandResult"]
        record("host-retain", "--es", "sourceCommand", "retain")

        def command(label, action, start, end):
            return record(label, "--es", "sourceCommand", action, "--el", "from", str(start), "--el", "to", str(end))

        selected = command("host-directed-selection", "select", 11, 5)
        assert selected["sourceCommandResult"] and selected["sourceSelection"] == [11, 5]
        for index in (2, 4):
            split = command(f"host-split-{index}", "replace", index, index)
            assert not split["sourceCommandResult"] and split["source"] == sample and not split["sourceChanges"]
        record("host-deny", "--ez", "denyEdits", "true")
        refused = command("host-denied-command", "replace", 5, 11)
        assert not refused["sourceCommandResult"] and refused["source"] == sample
        key("keyevent", "KEYCODE_X")
        refused_key = record("host-denied-key", accept=lambda state: state["selection"] == [10, 4])
        assert refused_key["source"] == sample and not refused_key["sourceChanges"]
        rollback = record("host-change-permission", "--es", "sourceCommand", "change-permission-during-rollback")
        assert rollback["source"] == sample and not rollback["sourceChanges"]
        applied = command("host-replace", "replace", 5, 11)
        expected = "a😀\r\nthird🐝 café\r\n"
        forward = [5, "second", "third🐝"]
        reverse = [5, "third🐝", "second"]
        assert applied["sourceCommandResult"] and applied["source"] == expected
        assert applied["sourceChanges"] == [forward] and applied["sourceSelection"] == [12, 12]
        refused = record("host-refuse-undo", "--ez", "denyEdits", "true", "--es", "history", "undo")
        assert refused["source"] == expected and refused["sourceChanges"] == [forward]
        undone = record("host-undo", "--ez", "denyEdits", "false", "--es", "history", "undo")
        assert undone["source"] == sample and undone["sourceSelection"] == [11, 5]
        assert undone["sourceChanges"] == [forward, reverse]
        for action in ("replace", "select"):
            stale = command(f"host-same-text-stale-{action}", action, 5, 11)
            assert not stale["sourceCommandResult"] and stale["source"] == sample
            assert stale["sourceSelection"] == [11, 5] and stale["sourceChanges"] == [forward, reverse]
        redone = record("host-redo", "--es", "history", "redo")
        assert redone["source"] == expected and redone["sourceChanges"] == [forward, reverse, forward]
        key("keyevent", "KEYCODE_Y")
        typed = record("host-typing", accept=lambda state: state["source"] == "a😀\r\nthird🐝y café\r\n")
        assert typed["sourceChanges"] == [forward, reverse, forward, [12, "", "y"]]
        evidence["hostChanges"] = typed["sourceChanges"]

        assert activate("host")["source"] == sample
        record("host-batch-retain", "--es", "sourceCommand", "retain")
        command("host-batch-selection", "select", 11, 5)
        blocked = record("host-batch-block-second", "--es", "sourceCommand", "batch", "--el", "denyOffset", "5")
        assert not blocked["sourceCommandResult"] and blocked["source"] == sample
        assert blocked["sourceSelection"] == [11, 5] and not blocked["sourceTransactions"]
        applied = record("host-batch-commit", "--es", "sourceCommand", "batch", "--el", "denyOffset", "-1")
        expected = "zero😀\r\n🐝 café\r\n"
        forward = [[0, "a", "zero"], [5, "second", "🐝"]]
        inverse = [[0, "zero", "a"], [8, "🐝", "second"]]
        assert applied["sourceCommandResult"] and applied["source"] == expected
        assert applied["sourceTransactions"] == [forward] and not applied["sourceChanges"]
        denied_undo = record("host-batch-block-undo", "--es", "history", "undo", "--el", "denyOffset", "8")
        assert denied_undo["source"] == expected and denied_undo["sourceTransactions"] == [forward]
        undone = record("host-batch-undo", "--es", "history", "undo", "--el", "denyOffset", "-1")
        assert undone["source"] == sample and undone["sourceSelection"] == [11, 5]
        assert undone["sourceTransactions"] == [forward, inverse]
        stale = record("host-batch-stale", "--es", "sourceCommand", "batch")
        assert not stale["sourceCommandResult"] and stale["source"] == sample
        redone = record("host-batch-redo", "--es", "history", "redo")
        assert redone["source"] == expected and redone["sourceTransactions"] == [forward, inverse, forward]
        evidence["hostTransactions"] = redone["sourceTransactions"]
        print("Verified guarded Android host commands, revision identity and atomic Undo and Redo.")

    page_size = int(shell("getconf", "PAGE_SIZE"))
    if args.expect_page_size is not None:
        assert page_size == args.expect_page_size, f"Android reports page size {page_size}"
    adb("install", "-r", str(args.apk))
    shell("pm", "clear", PACKAGE)
    evidence = {"pageSize": page_size}
    try:
        if args.service_ime_only:
            original = "one café 🐝\r\nsecond line\r\n"
            prior = shell("settings", "get", "secure", "show_ime_with_hard_keyboard").decode().strip()
            method = shell("settings", "get", "secure", "default_input_method").decode().strip()
            assert method == "com.android.inputmethod.latin/.LatinIME", method
            evidence["inputMethod"] = method
            evidence["showImeWithHardwareBefore"] = prior
            try:
                shell("settings", "put", "secure", "show_ime_with_hard_keyboard", "1")
                for profile in ("native-service-ime", "service-ime"):
                    native = profile.startswith("native")
                    expected_original = original.replace("\r\n", "\n") if native else original
                    initial = activate(profile)
                    assert initial["source"] == expected_original and initial["selection"] == [4, 8]
                    shown = record(profile + "-shown", "--ez", "showServiceIme", "true")
                    limit = time.monotonic() + 10
                    while True:
                        method_state = shell("dumpsys", "input_method").decode()
                        if "mIsInputViewShown=true" in method_state: break
                        assert time.monotonic() < limit, "LatinIME input view did not show"
                        time.sleep(.1)
                    assert "mLocale = en_US" in method_state and "shouldShowSuggestions" in method_state
                    (args.output / (profile + "-input-method.txt")).write_text(method_state)
                    windows = shell("dumpsys", "window", "windows").decode()
                    region = windows.split(" InputMethod}:", 1)[1].split("\n  Window #", 1)[0]
                    bounds = re.search(r"touchable region=SkRegion\(\((\d+),(\d+),(\d+),(\d+)\)\)", region)
                    assert bounds, region
                    left, top, right, bottom = map(int, bounds.groups())
                    width, height = right - left, bottom - top
                    assert width > 0 and height > 0
                    # Observed Android 16 AOSP en_US QWERTY geometry, relative to
                    # the actual IME touch region including its candidate strip.
                    locations = {"h": (.60, .46), "e": (.25, .25), "l": (.90, .46),
                                 "o": (.85, .25), "space": (.50, .88)}
                    states = []
                    for index, letter in enumerate("hello", 1):
                        x, y = locations[letter]
                        shell("input", "tap", str(round(left + width * x)), str(round(top + height * y)))
                        candidate = "hello"[:index]
                        pending = record(f"{profile}-preedit-{index}", accept=lambda state:
                            state["nativeText"] == original.replace("\r\n", "\n").replace("café", candidate)
                            and state["composingStart"] == 4 and state["composingEnd"] == 4 + index)
                        assert pending["control"] == shown["control"] and pending["windowFocused"]
                        if not native:
                            assert pending["source"] == original and pending["sourceSelection"] == [4, 8]
                        states.append(pending)
                        if index == 3:
                            for step, fraction in enumerate((.6, 1.0)):
                                resized = record(f"{profile}-preedit-resize-{step}", "--ef", "wrapWidthFraction", str(fraction),
                                    accept=lambda state: abs(state["width"] - shown["width"] * fraction) <= 1)
                                assert resized["nativeText"] == pending["nativeText"]
                                assert (resized["composingStart"], resized["composingEnd"]) == (4, 7)
                                assert resized["control"] == shown["control"]
                                if not native:
                                    assert resized["source"] == original and resized["sourceSelection"] == [4, 8]
                                states.append(resized)
                    (args.output / (profile + "-preedit-screen.png")).write_bytes(adb("exec-out", "screencap", "-p").stdout)
                    x, y = locations["space"]
                    shell("input", "tap", str(round(left + width * x)), str(round(top + height * y)))
                    expected = expected_original.replace("café", "hello ")
                    committed = record(profile + "-committed", accept=lambda state:
                        state["source"] == expected and state["composingStart"] == -1)
                    assert committed["control"] == shown["control"]
                    undos = 0
                    undone = committed
                    while undone["source"] != expected_original and undos < 3:
                        undos += 1
                        undone = record(f"{profile}-undo-{undos}", "--es", "history", "undo")
                        if not native and undos == 1:
                            correction = record(profile + "-correction-region", accept=lambda state:
                                state["composingStart"] == 4 and state["composingEnd"] == 9)
                            assert correction["source"] == original.replace("café", "hello")
                            assert correction["canUndo"] is True
                    assert undone["source"] == expected_original, undone
                    if not native: assert undone["sourceSelection"] == [4, 8]
                    for number in range(undos):
                        redone = record(f"{profile}-redo-{number}", "--es", "history", "redo")
                    assert redone["source"] == expected and redone["control"] == shown["control"]
                    evidence[profile] = {"bounds": [left, top, right, bottom], "undoCommands": undos,
                        "pending": states, "committed": committed, "redone": redone}
                    key("keyevent", "KEYCODE_BACK")
                for step in range(2):
                    reference = (args.output / f"native-service-ime-preedit-resize-{step}.png").read_bytes()
                    actual = (args.output / f"service-ime-preedit-resize-{step}.png").read_bytes()
                    assert actual == reference, "Resized real-IME viewport pixels differ from stock EditText"
                evidence["resizePixelPairs"] = 2
                activate("service-ime")
                readonly = record("service-ime-readonly-shown", "--ez", "showServiceIme", "true")
                limit = time.monotonic() + 10
                while "mIsInputViewShown=true" not in shell("dumpsys", "input_method").decode():
                    assert time.monotonic() < limit, "LatinIME did not reopen for the read-only guard"
                    time.sleep(.1)
                left, top, right, bottom = evidence["service-ime"]["bounds"]
                shell("input", "tap", str(round(left + (right - left) * .60)), str(round(top + (bottom - top) * .46)))
                record("service-ime-readonly-preedit", accept=lambda state:
                    state["nativeText"] == original.replace("\r\n", "\n").replace("café", "h")
                    and state["composingStart"] == 4)
                denied = record("service-ime-readonly-undo", "--ez", "readOnly", "true", "--es", "history", "undo")
                assert denied["source"] == original and denied["canUndo"] is False and denied["canRedo"] is False
                assert denied["control"] == readonly["control"]
                evidence["readOnlyHistory"] = denied
                key("keyevent", "KEYCODE_BACK")
            finally:
                if prior == "null": shell("settings", "delete", "secure", "show_ime_with_hard_keyboard")
                else: shell("settings", "put", "secure", "show_ime_with_hard_keyboard", prior)
                restored = shell("settings", "get", "secure", "show_ime_with_hard_keyboard").decode().strip()
                assert restored == prior
                evidence["showImeWithHardwareRestored"] = restored
                (args.output / "service-ime.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
            print("Compared actual LatinIME touch composition, commit and history against stock Android EditText.")
            return
        if args.live_room_only:
            asyncio.run(replay_live_pair(args, adb, shell, read))
            return
        if args.rich_only:
            initial = activate("rich")
            original = initial["source"]
            identity = initial["richView"]
            assert initial["richPending"] and initial["richBlocks"] == 0
            record("rich-head", "--el", "reveal", "0")
            key("keyevent", "KEYCODE_X")
            typed = record("rich-input-while-pending", accept=lambda state: state["source"] == "x" + original)
            assert typed["richPending"] and typed["richBlocks"] == 0 and typed["richView"] == identity
            released = record("rich-current", "--es", "richAction", "release-index",
                              accept=lambda state: state["richCurrent"] and state["richStale"] > 0)
            assert released["richBlocks"] >= 3 and not released.get("richError")
            record("rich-undo-pending-input", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original and state["richCurrent"])
            selected = record("rich-code-selected", "--es", "richAction", "select-code")
            selected = record("rich-code-copied", "--es", "clipboardAction", "copy")
            assert selected["clipboard"] == "`code`"
            selected_source = selected["sourceSelection"]
            table = record("rich-table", "--es", "richAction", "open-table",
                           accept=lambda state: state["richOpen"] and state.get("richCellKinds", []).count("android.widget.EditText") == 1)
            (args.output / "table-screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
            refused = record("rich-refuse-syntax", "--es", "richAction", "commit-cell", "--ez", "invalidRichCell", "true")
            assert refused["richCommit"] is False and refused["source"] == original
            record("rich-focus-cell", "--es", "richAction", "focus-cell", accept=lambda state: state["richEntryFocused"])
            key("text", "value42")
            draft = record("rich-native-cell-draft", accept=lambda state: state.get("richDraft") == "value42")
            assert draft["source"] == original
            changed = original.replace("| 🐝 |", "| value42 |")
            committed = record("rich-cell-committed", "--es", "richAction", "commit-cell",
                               accept=lambda state: state["source"] == changed and state["richCurrent"])
            assert committed["richCommit"] and committed["sourceSelection"] == selected_source
            stale = record("rich-old-cell-refused", "--es", "richAction", "stale-cell")
            assert stale["richCommit"] is False and stale["source"] == changed
            record("rich-cell-undone", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original and state["richCurrent"])
            stale = record("rich-equal-bytes-stale-cell", "--es", "richAction", "stale-cell")
            assert stale["richCommit"] is False and stale["source"] == original
            inline = record("rich-inline-math", "--es", "richAction", "open-inline",
                            accept=lambda state: state.get("richTypeset") == "\\frac{a}{b}")
            assert inline["richRect"][2] > inline["richRect"][0] and inline["richRect"][3] > inline["richRect"][1]
            raw = original.encode("utf-16-le")
            a, b = inline["richInline"]
            assert "\\frac{a}{b}" in raw[a * 2:b * 2].decode("utf-16-le")
            (args.output / "inline-math-screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
            record("rich-reveal-inline", "--es", "richAction", "reveal-inline")
            key("keyevent", "KEYCODE_X")
            edited = original.replace("\\frac", "x\\frac", 1)
            record("rich-adjacent-input", accept=lambda state: state["source"] == edited and state["richCurrent"])
            record("rich-current-inline-math", "--es", "richAction", "open-inline",
                   accept=lambda state: state.get("richTypeset") == "x\\frac{a}{b}")
            record("rich-math-undone", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original and state["richCurrent"])
            display = record("rich-display-math", "--es", "richAction", "open-display",
                             accept=lambda state: state.get("richTypeset", "").strip() == "x^2+y^2")
            assert display["richView"] == identity
            (args.output / "display-math-screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
            record("rich-close-math", "--es", "richAction", "close-preview")
            readonly = record("rich-readonly-table", "--ez", "denyEdits", "true", "--es", "richAction", "open-table",
                              accept=lambda state: bool(state.get("richCellKinds")) and all(kind == "android.widget.TextView" for kind in state["richCellKinds"]))
            denied = record("rich-denied-cell", "--es", "richAction", "denied-cell")
            assert denied["richCommit"] is False and denied["source"] == original
            evidence.update(sourceExact=True, view=identity, staleResults=denied["richStale"], typeset=["\\frac{a}{b}", "x\\frac{a}{b}", "x^2+y^2"])
            (args.output / "rich.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
            (args.output / "webview.txt").write_bytes(shell("dumpsys", "webviewupdate"))
            print("Android native table edits, stale/denied refusal, local math typesetting and source mappings passed with the mounted editor retained.")
            return
        if args.benchmark_only:
            import hashlib
            source = args.readme.read_bytes()
            expected = hashlib.sha256(source).hexdigest()
            shell("am", "start", "-W", "-n", ACTIVITY)
            shell("am", "force-stop", PACKAGE)
            adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/benchmark.md'", data=source)
            results = []
            for run in range(3):
                shell("am", "force-stop", PACKAGE)
                shell("run-as", PACKAGE, "rm", "-f", "files/benchmark.json")
                shell("am", "start", "-W", "-n", ACTIVITY, "--es", "profile", "benchmark")
                limit = time.monotonic() + 90
                while True:
                    reply = adb("exec-out", "run-as", PACKAGE, "cat", "files/benchmark.json", check=False)
                    if reply.returncode == 0 and reply.stdout.startswith(b"{"):
                        result = json.loads(reply.stdout)
                        break
                    assert time.monotonic() < limit, "Android benchmark did not finish"
                    assert shell("pidof", PACKAGE).strip(), "Android benchmark process exited"
                    time.sleep(.2)
                (args.output / f"run-{run}.json").write_text(json.dumps(result, indent=2) + "\n")
                assert "error" not in result, result
                assert result["sourceExact"] and result["sha256"] == expected and result["inputBytes"] == len(source)
                assert {name: len(values) for name, values in result["samplesMs"].items()} == {
                    "read": 1, "open": 1, "seek": 5, "typing": 5, "undo": 5, "scroll": 5, "resize": 5, "resizeNavigation": 1,
                }
                (args.output / f"run-{run}.png").write_bytes(adb("exec-out", "run-as", PACKAGE, "cat", "files/benchmark.png").stdout)
                for attempt in range(3):
                    memory = adb("shell", "dumpsys", "meminfo", PACKAGE, check=False)
                    if memory.returncode == 0:
                        break
                    (args.output / f"run-{run}-meminfo-error-{attempt}.txt").write_bytes(memory.stdout + memory.stderr)
                    time.sleep(.2)
                memory.check_returncode()
                (args.output / f"run-{run}-meminfo.txt").write_bytes(memory.stdout)
                results.append(result)
            summary = {}
            for name in results[0]["samplesMs"]:
                values = sorted(value for result in results for value in result["samplesMs"][name])
                import math
                summary[name] = {"samplesMs": values, "p50Ms": values[(len(values) - 1) // 2],
                                 "p95Ms": values[math.ceil(len(values) * .95) - 1], "maxMs": values[-1]}
            evidence.update(input=str(args.readme), inputBytes=len(source), sha256=expected, runs=results, operations=summary)
            (args.output / "benchmark.json").write_text(json.dumps(evidence, indent=2) + "\n")
            print(f"Android measured native frame-committed operations on {len(source)} bytes in three fresh processes; exact source retained.")
            return
        if args.accessibility_only:
            traces = {}
            original = "one 😀\r\nsecond café e\u0301\r\n"
            for profile in ("native-accessibility", "accessibility"):
                pid_path = "/data/local/tmp/hick-editor-accessibility-events.pid"
                shell("rm", "-f", pid_path)
                events_log = (args.output / (profile + "-events.txt")).open("wb")
                events = subprocess.Popen([str(args.adb), "-s", args.serial, "shell",
                    "echo $$ > " + pid_path + "; exec uiautomator events"], stdout=events_log, stderr=events_log)
                try:
                    ready = activate(profile)
                    states = [record(profile + "-initial", accept=lambda state: state["accessibility"]["serviceEnabled"])]
                    for label, extras in (
                        ("select", ("--es", "accessibilityAction", "select", "--ei", "from", "4", "--ei", "to", "6")),
                        ("copy", ("--es", "accessibilityAction", "copy")),
                        ("next", ("--es", "accessibilityAction", "next")),
                        ("text", ("--es", "accessibilityAction", "text", "--es", "accessibilityText", "changed🐝café")),
                    ):
                        state = record(profile + "-" + label, *extras)
                        assert state["accessibilityActionResult"], (profile, label, state)
                        assert state["accessibility"]["selection"] == state["selection"]
                        if label == "copy":
                            assert state["clipboard"] == "😀"
                        if label != "text":
                            assert state["source"] == (original if profile == "accessibility" else original.replace("\r\n", "\n"))
                            if profile == "accessibility":
                                text = state["accessibility"]["text"].encode("utf-16-le")
                                mapped = [at + text[:2 * at].decode("utf-16-le").count("\n") for at in state["selection"]]
                                assert state["sourceSelection"] == mapped
                        else:
                            assert state["source"] == "changed🐝café"
                        states.append(state)
                    assert all(state["accessibility"]["editable"] and state["accessibility"]["enabled"] for state in states)
                    traces[profile] = [state["accessibility"] for state in states]
                finally:
                    # Only terminate the remote shell process this invocation recorded.
                    pid = adb("exec-out", "cat", pid_path, check=False).stdout.strip()
                    if pid.isdigit():
                        adb("shell", "kill", "-TERM", pid.decode(), check=False)
                    try:
                        events.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        events.kill()
                        events.wait()
                    events_log.close()
                    (args.output / (profile + "-listener.json")).write_text(json.dumps({
                        "remotePid": pid.decode(), "adbExit": events.returncode,
                    }, indent=2) + "\n")
                events_text = (args.output / (profile + "-events.txt")).read_text(errors="replace")
                assert "TYPE_VIEW_TEXT_TRAVERSED_AT_MOVEMENT_GRANULARITY" in events_text, events_text
                shell("rm", "-f", "/sdcard/hick-editor-accessibility.xml")
                shell("uiautomator", "dump", "/sdcard/hick-editor-accessibility.xml")
                xml = adb("exec-out", "cat", "/sdcard/hick-editor-accessibility.xml").stdout
                (args.output / (profile + "-hierarchy.xml")).write_bytes(xml)
                import xml.etree.ElementTree as ET
                nodes = [node for node in ET.fromstring(xml).iter("node") if node.get("class") == "android.widget.EditText"]
                assert any(node.get("text") == "changed🐝café" for node in nodes), xml
            assert traces["native-accessibility"] == traces["accessibility"], traces
            for step in ("initial", "select", "copy", "next", "text"):
                assert (args.output / ("native-accessibility-" + step + ".png")).read_bytes() == \
                    (args.output / ("accessibility-" + step + ".png")).read_bytes(), step
            (args.output / "accessibility.json").write_text(json.dumps(traces, ensure_ascii=False, indent=2) + "\n")
            print("Android native accessible text, selections, Copy, movement and replacement matched stock EditText; external hierarchy retained exact Unicode.")
            return
        if args.wrapped_touch_only:
            verify_wrapped_touch(evidence)
            (args.output / "wrapped-touch.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.wrap_font_only:
            verify_wrap_font(evidence)
            (args.output / "wrap-font.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.wrap_anchor_only:
            verify_wrap_anchor(evidence)
            (args.output / "wrap-anchor.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.wrap_bidi_only:
            verify_wrap_bidi(evidence)
            (args.output / "wrap-bidi.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.large_paste_only:
            original = activate("selection")["source"]
            pieces = original.splitlines(keepends=True)
            prefix = "".join(pieces[:2_000])
            target = len(prefix.encode("utf-16-le")) // 2
            record("paste-caret", "--el", "reveal", str(target),
                   accept=lambda state: state["sourceSelection"] == [target, target])
            pasted = "paste 🐾\r\n" * 5_000
            expected = prefix + pasted + original[len(prefix):]
            caret = target + len(pasted.encode("utf-16-le")) // 2
            applied = record("paste-oversized", "--ez", "largeFixturePaste", "true", "--es", "clipboardAction", "paste")
            assert applied["source"] == expected and applied["sourceSelection"] == [caret, caret]
            assert applied["immediatePasteUnits"] <= 32_768 and applied["windowUnits"] <= 32_768
            undone = record("paste-undo", "--es", "history", "undo")
            assert undone["source"] == original and undone["sourceSelection"] == [target, target]
            print("Verified oversized Android Paste, bounded native text, and exact Undo.")
            return
        if args.wrap_complete_only:
            for profile, prefix in (
                ("wrap-complete", 'send(first, "keep, 😀 intact", /* protected */ next); ' * 470),
                ("wrap-capped", "run(alpha, beta, gamma, delta); " * 1020),
            ):
                original = prefix + "exactTail\r\nFollowing row."
                units = len(prefix.encode("utf-16-le")) // 2
                assert activate(profile)["source"] == original
                layout = record(profile, accept=lambda state: state["nativeRows"] > 100)
                assert layout["windowUnits"] <= 32_768 and "\n  " in layout["wrappedText"], profile
                if profile == "wrap-complete":
                    assert layout["wrappedText"].count('"keep, 😀 intact"') == 470
                else:
                    assert "exactTail" not in layout["wrappedText"]
                reached = record(profile + "-tail", "--el", "reveal", str(units),
                                 accept=lambda state: state["sourceSelection"] == [units] * 2)
                assert reached["windowUnits"] <= 32_768
                record(profile + "-edit", "--es", "wrapCommit", "x",
                       accept=lambda state: state["source"] == prefix + "xexactTail\r\nFollowing row.")
                record(profile + "-undo", "--es", "history", "undo", accept=lambda state: state["source"] == original)
                if profile == "wrap-complete":
                    shown = record("wrap-complete-key-reveal", "--el", "reveal", str(units),
                                   accept=lambda state: state["sourceSelection"] == [units] * 2)
                    key("tap", *map(str, shown["caretHit"]))
                    record("wrap-complete-key-caret", accept=lambda state: state["sourceSelection"] == [units] * 2)
                    key("keyevent", "KEYCODE_X")
                    record("wrap-complete-key-edit",
                           accept=lambda state: state["source"] == prefix + "xexactTail\r\nFollowing row.")
                    record("wrap-complete-key-undo", "--es", "history", "undo",
                           accept=lambda state: state["source"] == original)
                print(f"Android wrapped {units} authored units, preserved the text limit, and edited and restored the source tail.")
            return
        if args.wrap_context_only:
            marker = "alpha,beta," * 16 + "🐝tail"
            assert activate("wrap-context")["source"] == marker + "\r\n"
            intact = "\n" + marker + "\n*/\n"
            caret = 4 + 36_000 * len("quoted, text.\r\n") + 5
            state = record("wrap-context", accept=lambda state:
                           intact in state["wrappedText"] and
                           marker not in state["wrappedText"].split(intact, 1)[1])
            assert state["sourceSelection"] == [caret, caret]
            assert state["source"] == marker + "\r\n"
            print("Android built a large code index without moving the caret or changing CRLF.")
            return
        if args.wrap_only:
            original = ("aa bb cc dddd eeeeee " * 10).rstrip() + "\r\nlast 😀"
            assert activate("wrap-prose")["source"] == original
            ready = record("wrap-prose", accept=lambda state: state["nativeRows"] > 2)
            first = ready["secondRowStart"] - 1
            assert ready["wrappedText"][first] == "\n" and original[first] != "\r"
            for upstream in (True, False):
                edge = "upstream" if upstream else "downstream"
                local = first if upstream else first + 1
                record(f"wrap-affinity-{edge}", "--el", "reveal", str(first),
                       accept=lambda state: state["selection"] == [first + 1] * 2)
                if upstream:
                    key("keyevent", "KEYCODE_DPAD_LEFT")
                initial = record(f"wrap-affinity-hit-{edge}", accept=lambda state:
                                 state["sourceSelection"] == [first] * 2 and state["selection"] == [local] * 2)
                key("tap", *map(str, initial["caretHit"]))
                tapped = record(f"wrap-affinity-tap-{edge}",
                                accept=lambda state: state["selection"] == [local] * 2)
                resized = record(f"wrap-affinity-reflow-{edge}", "--ef", "wrapWidthFraction", "0.998" if upstream else "1.0",
                                 accept=lambda state: state["contentWidth"] != tapped["contentWidth"] and
                                 state["selection"] == [local] * 2)
                assert resized["wrappedText"] == ready["wrappedText"]
                key("keyevent", "KEYCODE_X")
                record(f"wrap-affinity-edit-{edge}", accept=lambda state:
                       state["source"] == original[:first] + "x" + original[first:])
                record(f"wrap-affinity-undo-{edge}", "--es", "history", "undo", accept=lambda state:
                       state["source"] == original and state["sourceSelection"] == [first] * 2 and
                       state["selection"] == [local] * 2)
            before = record("wrap-caret", "--el", "reveal", str(first + 2),
                            accept=lambda state: state["sourceSelection"] == [first + 2] * 2)
            assert before["caretHit"][1] > ready["caretHit"][1]
            key("tap", *map(str, before["caretHit"]))
            key("keyevent", "KEYCODE_X")
            changed = original[:first + 2] + "x" + original[first + 2:]
            record("wrap-edit", accept=lambda state: state["source"] == changed)
            record("wrap-undo", "--es", "history", "undo", accept=lambda state: state["source"] == original)
            record("wrap-boundary", "--el", "reveal", str(first),
                   accept=lambda state: state["sourceSelection"] == [first] * 2)
            key("keyevent", "KEYCODE_DEL")
            removed = original[:first - 1] + original[first:]
            record("wrap-delete", accept=lambda state: state["source"] == removed)
            record("wrap-delete-undo", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original)
            record("wrap-select", "--es", "clipboardAction", "all")
            record("wrap-copy", "--es", "clipboardAction", "copy",
                   accept=lambda state: state["clipboard"] == original)
            inserted = first + 2
            composed = original[:inserted] + "界" + original[inserted:]
            for method, options in (("commit", ()), ("finish", ("--ez", "wrapImeFinish", "true"))):
                record(f"wrap-compose-{method}", "--el", "reveal", str(inserted), "--ez", "wrapIme", "true", *options,
                       accept=lambda state: state["imeHeld"] and not state["composing"] and state["nativeRows"] > 2 and
                       state["source"] == composed)
                record(f"wrap-compose-{method}-undo", "--es", "history", "undo",
                       accept=lambda state: state["source"] == original and state["sourceSelection"] == [inserted] * 2)

            wrapped = "$early$ " + "aa bb cc dddd eeeeee " * 65 + "$late$\r\nlast 😀"
            tail_offset = len(wrapped.encode("utf-16-le")) // 2
            activate("wrap-viewport")
            top = record("wrap-viewport-top", accept=lambda state: "viewport" in state)
            assert top["source"] == wrapped and top["viewport"][:3] == [0, 0, 0]
            assert top["viewport"][3] < wrapped.index("$late$") and top["onscreenEquations"] == ["$early$"]
            tail_view = record("wrap-viewport-tail", "--el", "reveal", str(tail_offset),
                               accept=lambda state: state.get("viewport", [0, 0, 0, 0])[3] == tail_offset)
            first_line, last_line, first_offset, _ = tail_view["viewport"]
            assert (first_line, last_line) == (0, 1) and len("$early$") < first_offset <= wrapped.index("$late$")
            assert tail_view["onscreenEquations"] == ["$late$"] and tail_view["source"] == wrapped

            code = 'send(firstArgument, "keep, 😀 intact", thirdArgument, fourthArgument, last)'
            source = args.readme.read_bytes() * 128 + b"\r\n" + code.encode()
            shell("run-as", PACKAGE, "mkdir", "-p", "files")
            adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/demo.md'", data=source)
            assert activate("wrap-large")["source"] == code
            tail = record("wrap-large", accept=lambda state: '\n  ' in state["wrappedText"])
            projected = tail["wrappedText"].split("send(", 1)[1]
            assert "\n  " in projected and '"keep, 😀 intact"' in projected and tail["windowUnits"] < 65536
            key("keyevent", "KEYCODE_X")
            record("wrap-large-edit", accept=lambda state: state["source"] == "x" + code)
            print(f"Android native wrapping edited a {len(source)}-byte file and kept the bounded viewport.")
            return
        if args.grouped_input_only:
            assert activate("host")["source"] == "a😀\r\nsecond café\r\n"
            result = record("host-grouped-input", "--es", "sourceCommand", "grouped-input")
            assert result["sourceCommandResult"], result
            (args.output / "grouped-input.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            print("Verified grouped IME commit, one-step native history and primary-only marked composition.")
            deleted = record("host-grouped-delete", "--es", "sourceCommand", "grouped-delete")
            assert deleted["sourceCommandResult"], deleted
            (args.output / "grouped-delete.json").write_text(json.dumps(deleted, ensure_ascii=False, indent=2) + "\n")
            print("Verified grouped Backspace and IME Forward Delete across graphemes and CRLF.")
            return
        if args.secondary_selection_only:
            assert activate("host")["source"] == "a😀\r\nsecond café\r\n"
            result = record("host-secondary-selections", "--es", "sourceCommand", "secondary-selections")
            assert result["sourceCommandResult"], result
            (args.output / "secondary-selections.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            print("Verified painted secondary ranges and carets, an unchanged primary, and stale revision refusal.")
            return
        if args.host_only:
            verify_host_commands(evidence)
            (args.output / "host.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2))
            return
        if args.replicas_only or args.wrapped_replicas_only:
            shell("am", "force-stop", PACKAGE)
            shell("run-as", PACKAGE, "rm", "-f", "files/replicas.json")
            shell("am", "start", "-W", "-n", ACTIVITY, "--es", "profile", "replicas",
                  "--ez", "wrapReplicas", str(args.wrapped_replicas_only).lower())
            result = read("replicas")
            assert "error" not in result, result
            assert result["outgoing"] == [1, 3] and result["top"] > 0 and result["selectedVisible"], result
            assert result["source"].startswith("title 😀\r\n") and result["source"].endswith("tail\r\n"), result
            assert result["selection"][0] > result["selection"][1], result
            assert result["wrapped"] == args.wrapped_replicas_only, result
            (args.output / "replicas.json").write_text(json.dumps(result, indent=2))
            mode = "Wrapped" if args.wrapped_replicas_only else "Mounted"
            print(f"{mode} Compose replicas preserved peer edits through native Undo and Redo, along with selection, scroll and CRLF source.")
            return
        if args.arrows_only:
            verify_arrows(evidence)
            (args.output / "arrows.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.selection_only:
            verify_document_selection(evidence)
            (args.output / "selection.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.long_line_only:
            verify_long_line(evidence)
            (args.output / "long-line.json").write_text(json.dumps(evidence, indent=2))
            return
        for profile in ("native", "rust"):
            activate(profile)
            states = []
            keys = [(), ("keyevent", "KEYCODE_X"), ("keyevent", "KEYCODE_DPAD_LEFT"),
                    ("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", "KEYCODE_DPAD_RIGHT"),
                    ("keyevent", "KEYCODE_DEL"), ("keyevent", "KEYCODE_ENTER")]
            for step, event in enumerate(keys):
                if event:
                    key(*event)
                expected = evidence["native"][step] if profile == "rust" else None
                state = record(f"{profile}-{step}", accept=None if expected is None else
                               lambda result: [result["source"], result["selection"]] == expected)
                states.append([state["source"], state["selection"]])
            evidence[profile] = states
        assert evidence["rust"] == evidence["native"], evidence
        assert evidence["rust"][-1][0] == "one\n café 😀\nsecond line\n", evidence
        exact_pixels = sum(
            (args.output / f"native-{step}.png").read_bytes() ==
            (args.output / f"rust-{step}.png").read_bytes()
            for step in range(6)
        )
        evidence["byteIdenticalImages"] = exact_pixels
        assert exact_pixels == len(evidence["native"]), evidence
        print(f"Matched six Android text and selection states with {exact_pixels} byte-identical PNGs.", flush=True)
        if args.native_parity_only:
            (args.output / "native-parity.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
            return

        activate("crlf")
        key("keyevent", "KEYCODE_X")
        key("keyevent", "KEYCODE_ENTER")
        assert record("crlf")["source"] == "ax\r\n\r\nb\r\n"
        assert record("crlf-action-undo", "--es", "history", "undo")["source"] == "ax\r\nb\r\n"
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        undone = record("crlf-key-undo", accept=lambda state: state["source"] == "a😀\r\nb\r\n")
        assert undone["source"] == "a😀\r\nb\r\n" and undone["selection"] == [1, 3], undone
        redone = record("crlf-action-redo", "--es", "history", "redo")
        assert redone["source"] == "ax\r\nb\r\n" and redone["selection"] == [2, 2], redone
        refused = record("crlf-read-only", "--ez", "readOnly", "true", "--es", "history", "undo")
        assert refused["source"] == "ax\r\nb\r\n", refused
        print("Replaced a supplementary character and preserved CRLF.", flush=True)

        source = args.readme.read_bytes() * 128 + b"\nAndroid workload end"
        shell("run-as", PACKAGE, "mkdir", "-p", "files")
        adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/demo.md'", data=source)
        size = int(shell("run-as", PACKAGE, "wc", "-c", "files/demo.md").split()[0])
        assert size == len(source), f"Fixture transfer has {size} of {len(source)} bytes"
        large = activate("large")
        assert large["tailVisible"] and large["windowUnits"] <= 32768, large
        key("tap", *map(str, large["caretHit"]))
        record("large-tapped", accept=lambda state: state["focused"] and state["sourceSelection"] == large["sourceSelection"])
        key("keyevent", "KEYCODE_X")
        tail = record("large-tail", accept=lambda state: state["source"] == "xAndroid workload end")
        assert tail["source"] == "xAndroid workload end", tail
        assert not record("large-away", "--ez", "away", "true")["tailVisible"]
        key("keyevent", "KEYCODE_Y")
        tail = record("large-return", accept=lambda state: state["source"] == "xyAndroid workload end")
        assert tail["source"] == "xyAndroid workload end", tail
        assert tail["windowUnits"] <= 32768, tail
        assert not record("large-away-for-undo", "--ez", "away", "true")["tailVisible"]
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        undone = record("large-undo", accept=lambda state: state["source"] == "xAndroid workload end")
        assert undone["source"] == "xAndroid workload end" and undone["tailVisible"], undone
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        assert record("large-undo-first")["source"] == "Android workload end"
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Y")
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_SHIFT_LEFT", "KEYCODE_Z")
        assert record("large-redo")["source"] == "xyAndroid workload end"
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        key("keyevent", "KEYCODE_Z")
        assert record("large-new-branch", "--es", "history", "redo")["source"] == "xzAndroid workload end"
        print("Verified exact Android undo and redo across viewport windows.", flush=True)
        print(f"Edited {len(source)} bytes with a {large['windowUnits']}-unit native window "
              f"and resumed the parked caret. Mount plus tail preparation {large['initialRenderMs']:.2f} ms.")
        evidence["large"] = large

        verify_long_line(evidence)
        verify_document_selection(evidence)
        verify_host_commands(evidence)
        (args.output / "trace.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
        (args.output / "screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
    finally:
        active_error = sys.exc_info()[0] is not None
        for attempt in range(3):
            cleanup = adb("shell", "am", "force-stop", PACKAGE, check=False)
            if cleanup.returncode == 0:
                break
            time.sleep(.2)
        if cleanup.returncode:
            print("Android fixture cleanup failed: " + cleanup.stderr.decode(errors="replace"), file=sys.stderr)
            if not active_error:
                cleanup.check_returncode()


if __name__ == "__main__":
    main()
</androideditor:copy>

<androideditor:file path="crates/hick-editor/examples/android/editor_jni.c"><androideditor:paste select="#editor-android-jni-lifetimes"/><androideditor:paste select="#editor-android-jni-slices"/><androideditor:paste select="#editor-android-jni-replica"/></androideditor:file>
<androideditor:file path="crates/hick-editor/android/src/main/kotlin/org/hickorydocs/editor/NativeEditor.kt"><androideditor:paste select="#editor-android-kotlin-ownership"/></androideditor:file>
<androideditor:file path="crates/hick-editor/android/src/main/kotlin/org/hickorydocs/editor/RustEditor.kt"><androideditor:paste select="#editor-android-compose-mount"/><androideditor:paste select="#editor-android-window"/><androideditor:paste select="#editor-android-view"/><androideditor:paste select="#editor-android-native-input"/></androideditor:file>
<androideditor:file path="crates/hick-editor/android/src/main/kotlin/org/hickorydocs/editor/EditorRoom.kt"><androideditor:paste select="#editor-android-room"/></androideditor:file>
<androideditor:file path="crates/hick-editor/android/build.gradle.kts"><androideditor:paste select="#editor-android-library-build"/></androideditor:file>
<androideditor:file path="crates/hick-editor/android/consumer-rules.pro"><androideditor:paste select="#editor-android-consumer-rules"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/build-jni.sh"><androideditor:paste select="#editor-android-link"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/settings.gradle.kts"><androideditor:paste select="#editor-android-gradle-repositories"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/build.gradle.kts"><androideditor:paste select="#editor-android-gradle-build"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/gradle.properties"><androideditor:paste select="#editor-android-gradle-properties"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/src/main/AndroidManifest.xml"><androideditor:paste select="#editor-android-fixture-manifest"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/src/main/res/xml/fixture_keyboard.xml"><androideditor:paste select="#editor-android-fixture-keyboard"/></androideditor:file>
The fixture shares the math renderer with the workspace. Supply the light
preview defaults locally so the fixture can build without the workspace shell.

<androideditor:copy id="editor-android-fixture-math-appearance">
package com.hickorydocs.simple

import androidx.compose.runtime.compositionLocalOf
import androidx.compose.ui.graphics.Color

internal data class FixtureEditorPalette(val background: Color)
internal val LocalIDEEditorPalette = compositionLocalOf { FixtureEditorPalette(Color.White) }
internal val LocalWorkspaceDark = compositionLocalOf { false }
</androideditor:copy>

<androideditor:file path="crates/hick-editor/examples/android/src/main/kotlin/com/hickorydocs/simple/FixtureMathAppearance.kt"><androideditor:paste select="#editor-android-fixture-math-appearance"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/src/main/kotlin/org/hickorydocs/editor/fixture/FixtureActivity.kt"><androideditor:paste select="#editor-android-fixture-mount"/><androideditor:paste select="#editor-android-live-pair"/><androideditor:paste select="#editor-android-fixture-open"/><androideditor:paste select="#editor-android-fixture-rich"/><androideditor:paste select="#editor-android-fixture-benchmark"/><androideditor:paste select="#editor-android-fixture-record"/></androideditor:file>
<androideditor:file path="crates/hick-editor/examples/android/verify.py"><androideditor:paste select="#editor-android-adb-replay"/><androideditor:paste select="#editor-android-room-replay"/><androideditor:paste select="#editor-android-adb-main"/></androideditor:file>

From the repository root, set `ANDROID_HOME` and `ANDROID_NDK_HOME`, use Java
21 with Gradle 9.5 and Android SDK 37.0. Install the Rust target for each ABI
you want to build. Run against an Android device or emulator dedicated to the
fixture.

```sh
rustup target add aarch64-linux-android x86_64-linux-android
bash crates/hick-editor/examples/android/build-jni.sh "$ANDROID_NDK_HOME" target/editor-android arm64-v8a x86_64
gradle -p crates/hick-editor/examples/android --project-cache-dir "$PWD/target/editor-android/gradle" \
  -Pkotlin.project.persistent.dir="$PWD/target/editor-android/kotlin" \
  -PeditorBuildDir="$PWD/target/editor-android/app" -PeditorJniDir="$PWD/target/editor-android/jni" :assembleDebug :editor:assembleRelease
python3 crates/hick-editor/examples/android/verify.py "$ANDROID_HOME/platform-tools/adb" DEVICE_SERIAL \
  target/editor-android/app/outputs/apk/debug/HickEditorAndroid-debug.apk \
  examples/projects/blazor-todos/README.md target/editor-android/capture
```

Pass `--wrap-only` to drive the optional modes with native taps, keys and
input method calls. The replay checks both sides of a wrap across resize
and Undo. It also checks CRLF copy and editing, then seeks
to a wrapped code line near the end of the repeated .NET source.
Pass `--wrapped-touch-only` to send the same tap and long press to Hickory and
a stock EditText. Give both controls the same projected rows so the test can
compare native word selection, caret placement and viewport pixels. Check the
stock selection in display coordinates and Hickory's in authored coordinates.
Pass `--wrap-font-only` to change the mounted editor's font size at a fixed
viewport width and check its visual breaks, source and caret.
Pass `--wrap-anchor-only` to start deep inside a wrapped line and verify that
both a font change and a narrower Compose viewport retain the reading position.
Pass `--wrap-bidi-only` to check mixed Arabic, Hebrew and Latin continuations
in both paragraph directions. Send arrow keys across a right-to-left seam,
tap the text, edit through Android's input connection, then undo and
copy the exact CRLF source.
Pass `--wrap-complete-only` to wrap complete long code lines, test the native
text limit and edit the source tail even when its projection was clipped.
Pass `--wrap-context-only` to exercise a background index over 36,000 lines.
Check identical text inside and outside a multiline comment and preserve the
source caret and CRLF through reflow.
`--large-paste-only` invokes Android's Paste action at a distant authored
caret. Plain-text paste that exceeds the window budget uses the guarded source
transaction so the native `EditText` never holds the oversized string. The
replay samples its length before posted layout, then checks CRLF, caret and Undo.

Use a fresh output directory. The library AAR is under
`target/editor-android/editor/outputs/aar/`. A Gradle host can also include
the library project directly and depend on it so Gradle resolves the Compose
dependencies. Configure the Android library and Kotlin Compose plugins in the
host build at compatible versions. The AAR contains the native ABIs staged in
`editorJniDir`. The APK only advertises staged editor ABIs. Gradle validates
the binaries before packaging either artifact. Pass `--expect-page-size 16384`
to require a 16 KB device before replay. Every capture records the page size
reported by the device.
Build JNI with `HICKORY_EDITOR_COLLABORATION=1` to opt into Yrs. Run
`verify.py` with `--replicas-only` against that APK for the mounted exchange.
For a Hickory WebSocket endpoint, create an `EditorRoom`, mount its buffer
with `RustEditor` and pass the returned view to `room.attach`. Release the
room after the view is removed. A custom transport can use state vectors
directly and retry a `BUSY` receive after native composition ends.
This fixture uses an unwrapped profile.
The source-offset API and native Home and End can seek into an oversized row.
Loading later rows drops earlier overscan when it would consume the budget.
The fixture checks a middle offset beside an emoji, true line ends, CRLF
insertion before a clipped line ending and undo. Select All and replacement
commands can span the document with a bounded native view. The fixture checks
copy and cut against the Android clipboard, paste with the source line ending,
and undo back to the full selection. Continuous horizontal scrolling and drag
selection across windows, native undo grouping, composition over a document-wide
selection, inline equation projection and default Android Simple production
wiring remain open. The opt-in Android Simple host scans standalone equations
and Markdown tables on a retained Rust snapshot and opens them from the gutter.
The `--arrows-only` replay compares both directions of a selection that extends
past the editable window, then checks where the native vertical key collapses it.

</androideditor:doc>
