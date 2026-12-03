package com.hickorydocs.simple

import android.annotation.SuppressLint
import android.view.MotionEvent
import android.view.View
import android.webkit.WebView
import android.webkit.WebViewClient
import android.webkit.WebResourceRequest
import android.webkit.RenderProcessGoneDetail
import androidx.compose.runtime.Composable
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.viewinterop.AndroidView
import org.json.JSONObject

internal fun previewAppearanceScript(dark: Boolean, background: Int?): String {
    val hex = background?.let { "'#" + (it and 0xffffff).toString(16).padStart(6, '0') + "'" } ?: "null"
    return "globalThis.setPreviewAppearance?.($dark,$hex)"
}

private data class MathPreview(val revision: Int, val script: String)

private fun mathPreviewScript(source: String, renderer: String?, revision: Int, inlineBackground: Int?): String {
    val escaped = JSONObject.quote(source)
    if (inlineBackground != null) return "globalThis.renderMath($escaped,true,$revision)"
    return when (renderer) {
        "notebook" -> "globalThis.renderNotebookOutput($escaped)"
        "terminal" -> "globalThis.renderTerminal($escaped)"
        "source-output" -> "globalThis.renderSourceOutput($escaped,$revision)"
        null -> "globalThis.renderMath($escaped)"
        else -> "globalThis.renderDiagram($escaped,${JSONObject.quote(renderer)},$revision)"
    }
}

@SuppressLint("SetJavaScriptEnabled")
@Composable fun NativeMathView(source: String, modifier: Modifier = Modifier, diagramRenderer: String? = null,
    onReady: (() -> Unit)? = null, onLink: ((String) -> Unit)? = null, inlineBackground: Int? = null,
    inlineEditor: View? = null, onUnavailable: (() -> Unit)? = null,
) {
    val ready = rememberUpdatedState(onReady)
    val activateLink = rememberUpdatedState(onLink)
    val unavailable = rememberUpdatedState(onUnavailable)
    val background = inlineBackground ?: LocalIDEEditorPalette.current.background.toArgb().takeIf { diagramRenderer == null }
    val appearance = rememberUpdatedState(previewAppearanceScript(LocalWorkspaceDark.current, background))
    val readiness = if (inlineBackground == null) "!!document.querySelector('.katex')" else
        "!!document.querySelector('.katex') && new DOMMatrix(getComputedStyle(document.getElementById('formula')).transform).a >= .75"
    AndroidView(modifier = modifier, factory = { context ->
        val browser = if (inlineBackground == null) WebView(context) else object : WebView(context) {
            private fun forward(event: MotionEvent, dispatch: (View, MotionEvent) -> Boolean): Boolean {
                val editor = inlineEditor ?: return false
                val from = IntArray(2)
                val to = IntArray(2)
                getLocationOnScreen(from)
                editor.getLocationOnScreen(to)
                val translated = MotionEvent.obtain(event)
                return try {
                    translated.offsetLocation((from[0] - to[0]).toFloat(), (from[1] - to[1]).toFloat())
                    dispatch(editor, translated)
                } finally { translated.recycle() }
            }

            override fun onTouchEvent(event: MotionEvent): Boolean = forward(event, View::dispatchTouchEvent)
            override fun onGenericMotionEvent(event: MotionEvent): Boolean = forward(event, View::dispatchGenericMotionEvent)
        }.apply {
            isFocusable = false
            importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
        }
        browser.apply {
            settings.javaScriptEnabled = true; settings.allowFileAccess = false; settings.allowContentAccess = false; settings.blockNetworkLoads = true
            webViewClient = object : WebViewClient() {
                override fun onRenderProcessGone(view: WebView, detail: RenderProcessGoneDetail): Boolean {
                    unavailable.value?.invoke()
                    view.destroy()
                    return true
                }
                override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
                    val url = request.url
                    val preview = view.tag as? MathPreview
                    if (preview != null && request.isForMainFrame && url.scheme == "hickory-diagram" && url.host == "navigate" &&
                        url.getQueryParameter("revision") == preview.revision.toString()) {
                        url.pathSegments.singleOrNull()?.let { activateLink.value?.invoke(it) }
                    }
                    return url.toString() != "file:///android_asset/math.html"
                }
                override fun onPageFinished(view: WebView, url: String) {
                    if (url == "file:///android_asset/math.html") {
                        val preview = view.tag as? MathPreview ?: return
                        view.evaluateJavascript("globalThis.hickoryAndroidDiagram=true;${appearance.value};" + preview.script + ";" + readiness) {
                            if (it == "true" && view.tag === preview) ready.value?.invoke()
                        }
                    }
                }
            }
            tag = MathPreview(1, mathPreviewScript(source, diagramRenderer, 1, inlineBackground))
            loadUrl("file:///android_asset/math.html")
        }
    }, update = { view ->
        view.evaluateJavascript(appearance.value, null)
        val current = view.tag as? MathPreview ?: return@AndroidView
        if (current.script != mathPreviewScript(source, diagramRenderer, current.revision, inlineBackground)) {
            val revision = current.revision + 1
            val preview = MathPreview(revision, mathPreviewScript(source, diagramRenderer, revision, inlineBackground))
            view.tag = preview
            view.evaluateJavascript("if(globalThis.renderDiagram){" + preview.script + "};" + readiness) {
                if (it == "true" && view.tag === preview) ready.value?.invoke()
            }
        }
    }, onRelease = { it.stopLoading(); it.destroy() })
}
