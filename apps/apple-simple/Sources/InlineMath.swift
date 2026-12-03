import SwiftUI
import WebKit
@MainActor final class MathCoordinator: NSObject, WKNavigationDelegate, WKScriptMessageHandler {
    var source = ""
    var diagramRenderer: String?
    var inline = false
    var onSize: ((CGSize) -> Void)?
    var onLink: ((String) -> Void)?
    private var revision = 0
    private var displayed: String?
    var darkAppearance = false
    var previewTheme: IDEEditorTheme?
    private var appliedAppearance: String?
    var ready = false
    func display(_ view: WKWebView) {
        guard ready else { return }
        let appearance = previewTheme?.previewAppearanceScript ?? "globalThis.setPreviewAppearance?.(\(darkAppearance))"
        if appliedAppearance != appearance {
            appliedAppearance = appearance
            view.evaluateJavaScript(appearance, completionHandler: nil)
        }
        guard let bytes = try? JSONSerialization.data(withJSONObject: source, options: .fragmentsAllowed), let json = String(data: bytes, encoding: .utf8) else { return }
        let key = (diagramRenderer.map { "diagram:" + $0 } ?? "math") + "\0" + String(inline) + "\0" + source
        guard displayed != key else { return }
        displayed = key; revision += 1
        if diagramRenderer == "notebook" { view.evaluateJavaScript("globalThis.renderNotebookOutput(" + json + ")", completionHandler: nil) }
        else if diagramRenderer == "terminal" { view.evaluateJavaScript("globalThis.renderTerminal(" + json + ")", completionHandler: nil) }
        else if diagramRenderer == "source-output" { view.evaluateJavaScript("globalThis.renderSourceOutput(" + json + "," + String(revision) + ")", completionHandler: nil) }
        else if let renderer = diagramRenderer, let data = try? JSONSerialization.data(withJSONObject: renderer, options: .fragmentsAllowed), let engine = String(data: data, encoding: .utf8) {
            view.evaluateJavaScript("globalThis.renderDiagram(" + json + "," + engine + "," + String(revision) + ")", completionHandler: nil)
        } else { view.evaluateJavaScript("globalThis.renderMath(" + json + "," + String(inline) + "," + String(revision) + ")", completionHandler: nil) }
    }
    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        guard message.frameInfo.isMainFrame else { return }
        if message.name == "diagramLink" {
            guard let link = message.body as? [String: Any], link["revision"] as? Int == revision, let href = link["href"] as? String else { return }
            onLink?(href); return
        }
        guard
              let value = message.body as? [String: Any], value["revision"] as? Int == revision,
              let width = value["width"] as? Double, let height = value["height"] as? Double,
              width.isFinite, height.isFinite, width > 0, height > 0 else { return }
        onSize?(CGSize(width: width, height: height))
    }
    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        ready = true
        displayed = nil
        appliedAppearance = nil
        display(webView)
    }
    func webView(_ webView: WKWebView, decidePolicyFor navigationAction: WKNavigationAction, decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        let url = navigationAction.request.url
        decisionHandler(url?.isFileURL == true || url?.scheme == "about" ? .allow : .cancel)
    }
}
// Inspect bundles without touching SwiftPM's fatal Bundle.module accessor.
func nativeMathResource(roots: [URL], bundles: [Bundle] = [.main, Bundle(for: MathCoordinator.self)], requireSpreadsheet: Bool = false) -> URL? {
    // Resource-only SwiftPM bundles need not initialize as Foundation Bundles.
    // Inspect their installed directories too, including macOS Contents layout.
    let installed = roots.flatMap { root in
        [root, root.appendingPathComponent("HickorySimple_HickorySimple.bundle"), root.appendingPathComponent("HickorySimple_HickorySimple.resources")]
    } + bundles.flatMap { [$0.bundleURL] + [$0.resourceURL].compactMap { $0 } }
    #if SWIFT_PACKAGE
    let testResources = bundles.filter { $0.bundleURL.pathExtension == "xctest" }.map {
        $0.bundleURL.deletingLastPathComponent().appendingPathComponent("HickorySimple_HickorySimple.bundle")
    }
    #else
    let testResources: [URL] = []
    #endif
    for root in installed + testResources {
        for relative in ["HickoryAssets/Resources/math.html", "Resources/math.html", "Contents/Resources/Resources/math.html", "Contents/Resources/math.html", "math.html"] {
            let url = root.appendingPathComponent(relative)
            guard FileManager.default.isReadableFile(atPath: url.path) else { continue }
            if requireSpreadsheet {
                let table = url.deletingLastPathComponent().appendingPathComponent("node_modules/table.js")
                guard FileManager.default.isReadableFile(atPath: table.path) else { continue }
            }
            return url
        }
    }
    return nil
}
@MainActor func makeMathView(_ coordinator: MathCoordinator) -> WKWebView {
    let configuration = WKWebViewConfiguration(); configuration.websiteDataStore = .nonPersistent(); configuration.preferences.javaScriptCanOpenWindowsAutomatically = false
    configuration.userContentController.add(coordinator, name: "mathSize")
    configuration.userContentController.add(coordinator, name: "diagramLink")
    let view = WKWebView(frame: .zero, configuration: configuration); view.navigationDelegate = coordinator
    let owner = Bundle(for: MathCoordinator.self)
    let roots = [Bundle.main.resourceURL, Bundle.main.bundleURL, owner.resourceURL, owner.bundleURL,
        URL(fileURLWithPath: CommandLine.arguments[0]).deletingLastPathComponent()].compactMap { $0 }
    let url = nativeMathResource(roots: roots)
    if let url { view.loadFileURL(url, allowingReadAccessTo: url.deletingLastPathComponent()) }
    else { view.loadHTMLString("<body><p>Preview resources are missing. Rebuild the app with its bundled assets; source stays editable.</p><div id='math'></div><script>globalThis.renderMath=globalThis.renderDiagram=globalThis.renderTerminal=s=>document.getElementById('math').textContent=s</script></body>", baseURL: nil) }
    return view
}
#if os(macOS)
struct NativeMathView: NSViewRepresentable {
    @WorkspaceEditorPalette private var previewPalette: IDEEditorTheme
    var source: String
    var diagramRenderer: String? = nil
    var inline = false
    var onSize: ((CGSize) -> Void)? = nil
    var onLink: ((String) -> Void)? = nil
    @Environment(\.colorScheme) private var colorScheme

    func makeCoordinator() -> MathCoordinator { MathCoordinator() }
    func makeNSView(context: Context) -> WKWebView { context.coordinator.source = source; context.coordinator.diagramRenderer = diagramRenderer; context.coordinator.inline = inline; context.coordinator.darkAppearance = colorScheme == .dark; context.coordinator.previewTheme = diagramRenderer == nil ? previewPalette : nil; context.coordinator.onSize = onSize; context.coordinator.onLink = onLink; return makeMathView(context.coordinator) }
    func updateNSView(_ view: WKWebView, context: Context) { context.coordinator.source = source; context.coordinator.diagramRenderer = diagramRenderer; context.coordinator.inline = inline; context.coordinator.darkAppearance = colorScheme == .dark; context.coordinator.previewTheme = diagramRenderer == nil ? previewPalette : nil; context.coordinator.onSize = onSize; context.coordinator.onLink = onLink; context.coordinator.display(view) }
}
#else
struct NativeMathView: UIViewRepresentable {
    @WorkspaceEditorPalette private var previewPalette: IDEEditorTheme
    var source: String
    var diagramRenderer: String? = nil
    var inline = false
    var onSize: ((CGSize) -> Void)? = nil
    var onLink: ((String) -> Void)? = nil
    @Environment(\.colorScheme) private var colorScheme

    func makeCoordinator() -> MathCoordinator { MathCoordinator() }
    func makeUIView(context: Context) -> WKWebView { context.coordinator.source = source; context.coordinator.diagramRenderer = diagramRenderer; context.coordinator.inline = inline; context.coordinator.darkAppearance = colorScheme == .dark; context.coordinator.previewTheme = diagramRenderer == nil ? previewPalette : nil; context.coordinator.onSize = onSize; context.coordinator.onLink = onLink; return makeMathView(context.coordinator) }
    func updateUIView(_ view: WKWebView, context: Context) { context.coordinator.source = source; context.coordinator.diagramRenderer = diagramRenderer; context.coordinator.inline = inline; context.coordinator.darkAppearance = colorScheme == .dark; context.coordinator.previewTheme = diagramRenderer == nil ? previewPalette : nil; context.coordinator.onSize = onSize; context.coordinator.onLink = onLink; context.coordinator.display(view) }
}
#endif
// One read-only terminal surface for captured bytes and expect bodies.
struct NativeInlineTerminal: View {
    var text: String
    var editSource: (() -> Void)? = nil
    var sourceLinks: [String: Int] = [:]
    var onSource: ((Int) -> Void)? = nil
    var body: some View {
        VStack(spacing: 0) {
            HStack { Image(systemName: "terminal"); Text(text.contains("\u{1e}HICKORY_DISPLAY ") ? "Output" : "Terminal"); Spacer(); if let editSource { Button("Edit source text", action: editSource).buttonStyle(.plain) } }
                .font(.system(size: 11, design: .monospaced)).padding(6).background(.primary.opacity(0.06))
            if !sourceLinks.isEmpty, let json = try? JSONSerialization.data(withJSONObject: ["text": text, "links": sourceLinks]) {
                NativeMathView(source: String(decoding: json, as: UTF8.self), diagramRenderer: "source-output", onLink: { href in
                    if let line = Int(href), sourceLinks.values.contains(line) { onSource?(line) }
                })
            } else { NativeMathView(source: text, diagramRenderer: text.contains("\u{1e}HICKORY_DISPLAY ") ? "notebook" : "terminal") }
        }.foregroundStyle(.primary).background(.background)
            .clipShape(RoundedRectangle(cornerRadius: 6)).overlay(RoundedRectangle(cornerRadius: 6).stroke(.secondary.opacity(0.35)))
            .accessibilityElement(children: .contain).accessibilityLabel("Output terminal")
    }
}
struct NativeDiagramPreview: View {
    var diagram: InlineDiagram
    var buffer: DocumentBuffer
    var editSource: (() -> Void)? = nil
    @State private var architecture: String?
    @State private var architectureNotice = "Reading the code model…"
    @State private var architectureRefresh = 0
    private var current: Bool {
        buffer.sourceRevision.matches(buffer.inlineMarkup.source) &&
            buffer.inlineMarkup.diagrams.contains { $0.id == diagram.id && $0.body == diagram.body && $0.renderer == diagram.renderer }
    }
    var body: some View {
        if diagram.renderer == "terminal" {
            NativeInlineTerminal(text: diagram.body, editSource: editSource ?? { if current { buffer.sourceTable = diagram.id } })
        }
        else if diagram.renderer == "code-model" {
            ZStack(alignment: .topTrailing) {
                if let architecture { preview(architecture, renderer: "graph") }
                else { Text(architectureNotice).font(.caption).frame(maxWidth: .infinity, maxHeight: .infinity) }
                Button("Refresh diagram", systemImage: "arrow.clockwise") { architectureRefresh += 1 }.labelStyle(.iconOnly)
            }.task(id: [buffer.file.path, String(architectureRefresh), diagram.body]) {
                let path = buffer.file.path
                var revision: String?
                architecture = nil
                architectureNotice = "Reading the code model…"
                repeat {
                    do {
                        guard let engine = buffer.receiptEngine else {
                            architectureNotice = "Reconnect to the workspace and refresh."
                            return
                        }
                        var body: [String: Any] = ["uri": nativeDebugURI(path), "script": diagram.body]
                        if let revision { body["revision"] = revision }
                        let result: NativeTableJSON = try await engine.request("POST", "/api/diagram/model", body: body)
                        guard !Task.isCancelled, exactUTF8(path, buffer.file.path) else { return }
                        if let update = result.object as? [String: Any], let scene = update["scene"] as? [String: Any] {
                            architecture = String(decoding: try JSONSerialization.data(withJSONObject: scene, options: [.sortedKeys]), as: UTF8.self)
                            revision = update["revision"] as? String
                        }
                    } catch {
                        guard !Task.isCancelled, exactUTF8(path, buffer.file.path) else { return }
                        architectureNotice = error.localizedDescription
                        architecture = nil
                        revision = nil
                    }
                    try? await Task.sleep(for: .milliseconds(2500))
                } while !Task.isCancelled && exactUTF8(path, buffer.file.path)
            }
        } else { preview(diagram.body, renderer: diagram.renderer) }
    }

    private func preview(_ source: String, renderer: String) -> some View {
        NativeMathView(source: source, diagramRenderer: renderer, onSize: { size in
            guard current, buffer.diagramSizes[diagram.id] != size else { return }
            buffer.diagramSizes[diagram.id] = size; buffer.renderMarkup?()
        }, onLink: { href in if current { buffer.openDiagramFile?(href) } }).background(.background)
    }
}
struct InlineEquationControl: View {
    var equation: InlineEquation
    var source: String
    var buffer: DocumentBuffer
    @State private var draft = ""
    @State private var notice = ""
    var body: some View {
        VStack(alignment: .leading) {
            NativeMathView(source: draft).frame(height: 120)
            TextEditor(text: $draft).font(.system(.caption, design: .monospaced)).frame(height: 64).disabled(reason: buffer.readOnly ? "This source is read-only." : nil)
            Button("Apply equation") {
                if buffer.applySourceEdits?([NativeSourceEdit(range: equation.range, text: draft)], source) != true { notice = "Equation changed. Reopen this line and try again." }
            }.disabled(reason: buffer.readOnly ? "This source is read-only." : draft == equation.body ? "Edit the equation before applying it." : nil)
            if !notice.isEmpty { Text(notice).font(.caption) }
        }.onAppear { draft = equation.body }
    }
}
