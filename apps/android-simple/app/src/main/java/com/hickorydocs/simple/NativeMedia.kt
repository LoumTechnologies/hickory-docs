package com.hickorydocs.simple

import android.app.Activity
import android.content.ClipData
import android.content.ContentResolver
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.ImageDecoder
import android.net.Uri
import android.os.Build
import android.provider.MediaStore
import android.provider.OpenableColumns
import android.text.TextUtils
import android.webkit.WebView
import android.widget.MediaController
import android.widget.VideoView
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.FileProvider
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.InputStream
import java.net.URLEncoder
import java.util.Base64
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

data class NativeAgentMedia(val name: String, val type: String, val index: Int)

internal data class NativeMediaAttachment(val name: String, val type: String, val bytes: ByteArray) {
    val video get() = type.startsWith("video/")
    val encodedSize get() = (bytes.size + 2) / 3 * 4
    fun wire() = JSONObject().put("name", name).put("media_type", type)
        .put("data", Base64.getEncoder().encodeToString(bytes))
}

internal fun mediaType(path: String): String? = when (path.substringAfterLast('.', "").lowercase()) {
    "mp4", "m4v" -> "video/mp4"
    "mov" -> "video/quicktime"
    "webm" -> "video/webm"
    "ogv" -> "video/ogg"
    "png", "jpg", "jpeg", "gif", "webp", "svg", "avif", "bmp", "ico", "tif", "tiff", "heic", "heif" -> "image/*"
    else -> null
}

internal fun Engine.mediaUrl(path: String): Uri =
    Uri.parse(origin.resolve("/api/asset?path=" + URLEncoder.encode(path, "UTF-8")).toString())

internal fun Engine.attachmentUrl(turn: String, index: Int): Uri =
    Uri.parse(origin.toString()).buildUpon().path("/api/docs/workspace/agent/turns")
        .appendPath(turn).appendPath("attachments").appendPath(index.toString()).build()

private const val VIDEO_LIMIT = 8 * 1024 * 1024

private fun InputStream.boundedBytes(limit: Int): ByteArray = use {
    val result = ByteArrayOutputStream()
    val chunk = ByteArray(65536)
    while (true) {
        val count = read(chunk)
        if (count < 0) break
        check(count <= limit - result.size()) { "Choose a smaller file or record a shorter clip." }
        result.write(chunk, 0, count)
    }
    check(result.size() != 0) { "The file is empty. Choose another file." }
    result.toByteArray()
}

private fun prepareMedia(name: String, type: String?, input: InputStream): NativeMediaAttachment {
    val kind = mediaType(name)
    val video = kind?.takeIf { it.startsWith("video/") } ?: type?.takeIf {
        it in setOf("video/mp4", "video/quicktime", "video/webm", "video/ogg")
    }
    val safeName = name.substringAfterLast('/').take(56)
    if (video != null) return NativeMediaAttachment(safeName, video, input.boundedBytes(VIDEO_LIMIT))
    val raw = input.boundedBytes(25 * 1024 * 1024)
    check(type?.startsWith("image/") == true || kind == "image/*") { "Choose an image or an MP4, MOV, WebM or Ogg video." }
    val image = if (Build.VERSION.SDK_INT >= 28) {
        ImageDecoder.decodeBitmap(ImageDecoder.createSource(java.nio.ByteBuffer.wrap(raw))) { decoder, info, _ ->
            decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
            val scale = minOf(1.0, 1024.0 / maxOf(info.size.width, info.size.height))
            decoder.setTargetSize(maxOf(1, (info.size.width * scale).toInt()), maxOf(1, (info.size.height * scale).toInt()))
        }
    } else {
        val info = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(raw, 0, raw.size, info)
        val longEdge = maxOf(info.outWidth, info.outHeight)
        check(longEdge > 0) { "Could not read the image. Choose a PNG or JPEG." }
        val sample = Integer.highestOneBit(maxOf(1, longEdge / 1024)) * 2
        BitmapFactory.decodeByteArray(raw, 0, raw.size, BitmapFactory.Options().apply { inSampleSize = if (longEdge <= 1024) 1 else sample })
            ?: error("Could not read the image. Choose a PNG or JPEG.")
    }
    try {
        for (edge in listOf(1024, 768, 512, 256)) {
            val scale = minOf(1.0, edge.toDouble() / maxOf(image.width, image.height))
            val bitmap = Bitmap.createScaledBitmap(image, maxOf(1, (image.width * scale).toInt()),
                maxOf(1, (image.height * scale).toInt()), true)
            val bytes = ByteArrayOutputStream()
            try { bitmap.compress(Bitmap.CompressFormat.PNG, 100, bytes) }
            finally { if (bitmap !== image) bitmap.recycle() }
            if (bytes.size() <= 128 * 1024) {
                return NativeMediaAttachment(safeName.substringBeforeLast('.') + ".png", "image/png", bytes.toByteArray())
            }
        }
    } finally { image.recycle() }
    error("Could not prepare the photo. Crop it or choose a smaller picture.")
}

private fun ContentResolver.prepareMedia(uri: Uri): NativeMediaAttachment {
    val name = query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use {
        if (it.moveToFirst()) it.getString(0) else null
    } ?: uri.lastPathSegment ?: "Attachment"
    val type = getType(uri)
    return prepareMedia(name, type, openInputStream(uri) ?: error("Cannot read this file. Choose it again."))
}

@Composable
internal fun NativeAttachmentButton(session: AgentSession, enabled: Boolean, current: () -> Boolean) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val active by rememberUpdatedState(current)
    var expanded by remember { mutableStateOf(false) }
    var pending by remember { mutableStateOf<File?>(null) }
    var pendingTip by remember { mutableStateOf<String?>(null) }
    fun prepare(tip: String?, read: () -> NativeMediaAttachment) {
        if (!active() || session.tip != tip || session.running || session.preparingMedia) return
        session.preparingMedia = true
        scope.launch {
            try {
                val file = withContext(Dispatchers.IO) { read() }
                if (active() && session.tip == tip && !session.running) session.attach(file)
            } catch (cancelled: CancellationException) { throw cancelled }
            catch (failure: Exception) {
                if (active() && session.tip == tip) session.error = failure.message ?: "Could not attach media. Choose another file."
            } finally { session.preparingMedia = false }
        }
    }
    val documents = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) prepare(pendingTip) { context.contentResolver.prepareMedia(uri) }
    }
    val capture = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        val file = pending
        pending = null
        if (file != null) {
            if (result.resultCode == Activity.RESULT_OK && active() && session.tip == pendingTip && !session.running && !session.preparingMedia) {
                prepare(pendingTip) {
                    try { if (file.length() == 0L && result.data?.data != null) context.contentResolver.prepareMedia(result.data!!.data!!)
                        else prepareMedia(if (file.extension == "mp4") "camera-video.mp4" else "camera-photo.jpg", null, file.inputStream()) }
                    finally { file.delete() }
                }
            } else file.delete()
        }
    }
    DisposableEffect(Unit) { onDispose { pending?.delete() } }

    fun camera(video: Boolean) {
        expanded = false
        try {
            val folder = File(context.cacheDir, "camera").apply { mkdirs() }
            val file = File.createTempFile("capture-", if (video) ".mp4" else ".jpg", folder)
            pending = file; pendingTip = session.tip
            val output = FileProvider.getUriForFile(context, "${context.packageName}.agent-camera", file)
            val intent = Intent(if (video) MediaStore.ACTION_VIDEO_CAPTURE else MediaStore.ACTION_IMAGE_CAPTURE)
                .putExtra(MediaStore.EXTRA_OUTPUT, output)
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
            intent.clipData = ClipData.newRawUri("Agent attachment", output)
            if (video) intent.putExtra(MediaStore.EXTRA_DURATION_LIMIT, 15)
                .putExtra(MediaStore.EXTRA_SIZE_LIMIT, VIDEO_LIMIT.toLong()).putExtra(MediaStore.EXTRA_VIDEO_QUALITY, 0)
            capture.launch(intent)
        } catch (_: Exception) {
            pending?.delete(); pending = null
            session.error = "Could not open the camera. Check that a camera app is available or attach an existing file."
        }
    }

    Box {
        IconButton(enabled = enabled, onClick = { expanded = true }) {
            Text("📎", Modifier.semantics { contentDescription = "Attachments" })
        }
        DropdownMenu(expanded = expanded && enabled, onDismissRequest = { expanded = false }) {
            DropdownMenuItem(text = { Text("Attach media…") }, onClick = {
                expanded = false
                pendingTip = session.tip
                documents.launch(arrayOf("image/*", "video/*"))
            })
            DropdownMenuItem(text = { Text("Take picture") }, onClick = { camera(false) })
            DropdownMenuItem(text = { Text("Record video") }, onClick = { camera(true) })
        }
    }
}

@Composable
internal fun NativeMediaPreview(uri: Uri?, name: String, video: Boolean, modifier: Modifier, draft: NativeMediaAttachment? = null) {
    val context = LocalContext.current
    var staged by remember(draft) { mutableStateOf<Uri?>(null) }
    var failed by remember(uri, draft) { mutableStateOf(false) }
    LaunchedEffect(draft) {
        if (draft?.video != true) return@LaunchedEffect
        val copy = withContext(Dispatchers.IO) {
            File.createTempFile("preview-", ".${draft.name.substringAfterLast('.', "mp4")}", context.cacheDir)
        }
        try {
            withContext(Dispatchers.IO) { copy.writeBytes(draft.bytes) }
            staged = Uri.fromFile(copy)
            kotlinx.coroutines.awaitCancellation()
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (_: Exception) { failed = true }
        finally { copy.delete() }
    }
    val address = if (video) uri ?: staged else uri ?: draft?.let {
        Uri.parse("data:image/png;base64," + Base64.getEncoder().encodeToString(it.bytes))
    }
    when {
        failed -> Text("Could not display $name. Check the file or try another format.", modifier)
        address == null -> if (draft != null) CircularProgressIndicator(modifier.size(20.dp))
            else Text("Media is unavailable. Reconnect and try again.", modifier)
        video -> key(address) {
            AndroidView(factory = { host -> VideoView(host).apply {
                contentDescription = name
                val media = MediaController(host)
                media.setAnchorView(this)
                setMediaController(media)
                setOnErrorListener { _, _, _ -> failed = true; true }
                setOnPreparedListener { seekTo(1) }
                setVideoURI(address)
            } }, modifier = modifier, onRelease = { it.stopPlayback() })
        }
        else -> key(address) {
            AndroidView(factory = { host -> WebView(host).apply {
                contentDescription = name
                settings.javaScriptEnabled = false
                settings.allowFileAccess = false
                settings.allowContentAccess = false
                setBackgroundColor(android.graphics.Color.TRANSPARENT)
                val base = if (address.scheme == "http") "http://hickory-media.invalid/" else "https://hickory-media.invalid/"
                loadDataWithBaseURL(base, """
                    <!doctype html><meta name="viewport" content="width=device-width,initial-scale=1">
                    <meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src https: http: data:; style-src 'unsafe-inline'">
                    <style>html,body{margin:0;height:100%}img{width:100%;height:100%;object-fit:contain}</style>
                    <img src="${TextUtils.htmlEncode(address.toString())}" alt="${TextUtils.htmlEncode(name)}">
                """.trimIndent(), "text/html", "UTF-8", null)
            } }, modifier = modifier, onRelease = { it.destroy() })
        }
    }
}

@Composable
internal fun EmbeddedMedia(buffer: DocumentBuffer, engine: Engine?, isMessage: Boolean = false) {
    if (engine == null || buffer.inlineMarkup.source != buffer.text) return
    val text = buffer.text
    val embeds = buffer.inlineMarkup.media.mapNotNull { link ->
        val path = workspaceLinkTarget(link.href, if (isMessage) "" else buffer.file.path)?.path
        val uri = path?.let(engine::mediaUrl) ?: Uri.parse(link.href).takeIf { it.scheme in listOf("http", "https") && it.host != null }
            ?: return@mapNotNull null
        Triple(uri, text.substring(link.from, link.to), mediaType(path ?: uri.path.orEmpty())?.startsWith("video/") == true)
    }
    if (embeds.isEmpty()) return
    LazyRow(Modifier.fillMaxWidth().height(142.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        items(embeds) { (uri, name, video) -> NativeMediaPreview(uri, name, video, Modifier.width(224.dp).height(142.dp)) }
    }
}
