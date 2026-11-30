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
