import AVFoundation
import AVKit
import ImageIO
import SwiftUI
import WebKit
import UniformTypeIdentifiers
#if os(macOS)
import AppKit
#else
import UIKit
#endif

struct NativeAgentMedia: Decodable, Identifiable {
    let name: String
    let media_type: String
    let index: Int
    var id: Int { index }
}

struct NativeMediaAttachment: Identifiable {
    let id = UUID()
    let name: String
    let type: String
    let bytes: Data
    var video: Bool { type.hasPrefix("video/") }
    var wire: [String: Any] { ["name": name, "media_type": type, "data": bytes.base64EncodedString()] }

    static func read(_ url: URL) async throws -> Self {
        try await Task.detached(priority: .userInitiated) {
            let access = url.startAccessingSecurityScopedResource()
            defer { if access { url.stopAccessingSecurityScopedResource() } }
            let values = try url.resourceValues(forKeys: [.fileSizeKey, .contentTypeKey])
            guard let size = values.fileSize, size > 0, size <= 25 * 1024 * 1024 else {
                throw EngineError(message: "Choose a nonempty image or video smaller than 25 MiB.")
            }
            let handle = try FileHandle(forReadingFrom: url)
            defer { try? handle.close() }
            if let type = nativeMediaKind(url.lastPathComponent), type.hasPrefix("video/") {
                let bytes = try handle.read(upToCount: 8 * 1024 * 1024 + 1) ?? Data()
                return try Self.video(url.lastPathComponent, type, bytes)
            }
            guard values.contentType?.conforms(to: .image) == true || nativeMediaKind(url.lastPathComponent)?.hasPrefix("image/") == true else {
                throw EngineError(message: "Choose an image or an MP4, MOV, WebM or Ogg video.")
            }
            let bytes = try handle.read(upToCount: 25 * 1024 * 1024 + 1) ?? Data()
            guard bytes.count <= 25 * 1024 * 1024 else { throw EngineError(message: "Choose an image smaller than 25 MiB.") }
            return try Self.photo(url.lastPathComponent, bytes)
        }.value
    }

    static func video(_ name: String, _ type: String, _ bytes: Data) throws -> Self {
        guard !bytes.isEmpty, bytes.count <= 8 * 1024 * 1024 else {
            throw EngineError(message: "Choose a nonempty video of at most 8 MiB or record a shorter clip.")
        }
        return Self(name: name, type: type, bytes: bytes)
    }

    static func photo(_ name: String, _ bytes: Data) throws -> Self {
        guard let image = CGImageSourceCreateWithData(bytes as CFData, nil) else {
            throw EngineError(message: "Could not read the image. Try a PNG or JPEG.")
        }
        for size in [1024, 768, 512, 256] {
            let options: [String: Any] = [
                kCGImageSourceCreateThumbnailFromImageAlways as String: true,
                kCGImageSourceCreateThumbnailWithTransform as String: true,
                kCGImageSourceThumbnailMaxPixelSize as String: size,
            ]
            guard let thumbnail = CGImageSourceCreateThumbnailAtIndex(image, 0, options as CFDictionary) else { break }
            let png = NSMutableData()
            guard let encoder = CGImageDestinationCreateWithData(png as CFMutableData, UTType.png.identifier as CFString, 1, nil) else { break }
            CGImageDestinationAddImage(encoder, thumbnail, nil)
            if CGImageDestinationFinalize(encoder), png.length <= 128 * 1024 {
                let stem = (name as NSString).deletingPathExtension
                return Self(name: String(stem.prefix(60)) + ".png", type: "image/png", bytes: png as Data)
            }
        }
        throw EngineError(message: "Could not prepare the photo. Crop it or choose a smaller picture.")
    }
}

func nativeMediaKind(_ path: String) -> String? {
    switch (path as NSString).pathExtension.lowercased() {
    case "mp4", "m4v": "video/mp4"
    case "mov": "video/quicktime"
    case "webm": "video/webm"
    case "ogv": "video/ogg"
    case "png", "jpg", "jpeg", "gif", "webp", "svg", "avif", "bmp", "ico", "tif", "tiff", "heic", "heif": "image/*"
    default: nil
    }
}

extension Engine {
    func mediaURL(_ path: String) -> URL? {
        var url = URLComponents(url: origin, resolvingAgainstBaseURL: false)
        url?.path = "/api/asset"
        url?.queryItems = [URLQueryItem(name: "path", value: path)]
        return url?.url
    }

    func attachmentURL(_ turn: String, _ index: Int) -> URL? {
        guard !turn.isEmpty, turn.utf8.allSatisfy({ (48...57).contains($0) || (97...122).contains($0) || $0 == 45 }) else { return nil }
        return URL(string: "/api/docs/workspace/agent/turns/\(turn)/attachments/\(index)", relativeTo: origin)?.absoluteURL
    }
}

private func mediaHTML(_ url: String, name: String, video: Bool) -> String {
    func escape(_ value: String) -> String {
        value.replacingOccurrences(of: "&", with: "&amp;").replacingOccurrences(of: "\"", with: "&quot;")
            .replacingOccurrences(of: "<", with: "&lt;")
    }
    let src = escape(url), label = escape(name)
    let element = video
        ? "<video controls playsinline preload=metadata src=\"\(src)\" aria-label=\"\(label)\"></video>"
        : "<img src=\"\(src)\" alt=\"\(label)\">"
    return """
    <!doctype html><meta name="viewport" content="width=device-width, initial-scale=1">
    <meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src https: http: data:; media-src https: http: data:; style-src 'unsafe-inline'">
    <style>html,body{margin:0;height:100%;color-scheme:light dark}body{display:grid;place-items:center}img,video{width:100%;height:100%;object-fit:contain}</style>
    \(element)
    """
}

#if os(macOS)
private struct NativeWebMedia: NSViewRepresentable {
    let address: String
    let name: String
    var video = false
    func makeNSView(context: Context) -> WKWebView { makeMediaWebView(address, name: name, video: video) }
    func updateNSView(_ view: WKWebView, context: Context) {}
}
#else
private struct NativeWebMedia: UIViewRepresentable {
    let address: String
    let name: String
    var video = false
    func makeUIView(context: Context) -> WKWebView { makeMediaWebView(address, name: name, video: video) }
    func updateUIView(_ view: WKWebView, context: Context) {}
}
#endif

@MainActor private func makeMediaWebView(_ address: String, name: String, video: Bool) -> WKWebView {
    let config = WKWebViewConfiguration()
    #if os(iOS)
    config.allowsInlineMediaPlayback = true
    #endif
    config.defaultWebpagePreferences.allowsContentJavaScript = false
    config.websiteDataStore = .nonPersistent()
    let view = WKWebView(frame: .zero, configuration: config)
    view.loadHTMLString(mediaHTML(address, name: name, video: video), baseURL: nil)
    return view
}

struct NativeMediaPreview: View {
    let url: URL?
    let name: String
    let video: Bool
    var draft: NativeMediaAttachment? = nil
    @State private var player: AVPlayer?
    @State private var temporary: URL?
    @State private var notice: String?
    @State private var fallback = false

    var body: some View {
        Group {
            if let notice { Text(notice).font(.caption) }
            else if fallback, let address = draft.map({ "data:\($0.type);base64,\($0.bytes.base64EncodedString())" }) ?? url?.absoluteString {
                NativeWebMedia(address: address, name: name, video: true).id(address).accessibilityLabel(name)
            } else if video {
                if let player { VideoPlayer(player: player).accessibilityLabel(name) }
                else { ProgressView().accessibilityLabel("Opening \(name)") }
            } else if let address = draft.map({ "data:image/png;base64,\($0.bytes.base64EncodedString())" }) ?? url?.absoluteString {
                NativeWebMedia(address: address, name: name).id(address).accessibilityLabel(name)
            } else { Text("Media is unavailable. Reconnect to the workspace and try again.") }
        }
        .task(id: draft?.id.uuidString ?? url?.absoluteString) {
            guard video else { return }
            fallback = false; notice = nil
            do {
                var target = url
                if let draft {
                    let ext = (draft.name as NSString).pathExtension
                    let copy = FileManager.default.temporaryDirectory.appendingPathComponent("hickory-\(UUID()).\(ext)")
                    try draft.bytes.write(to: copy, options: .atomic)
                    temporary = copy
                    target = copy
                }
                guard let target else { throw EngineError(message: "Video is unavailable. Refresh the conversation.") }
                let item = AVPlayerItem(url: target)
                player = AVPlayer(playerItem: item)
                if !(try await item.asset.load(.isPlayable)), !Task.isCancelled {
                    player = nil
                    fallback = true
                }
            } catch {
                if !Task.isCancelled {
                    player = nil
                    if url != nil || draft != nil { fallback = true }
                    else { notice = "Could not open \(name). Check the file and try again." }
                }
            }
        }.onDisappear {
            player?.pause(); player = nil
            if let temporary { try? FileManager.default.removeItem(at: temporary) }
            temporary = nil
        }
    }
}

struct NativeEmbeddedMedia: View {
    let buffer: DocumentBuffer
    let engine: Engine?
    var isMessage = false

    private struct Embed: Identifiable {
        let id: Int
        let url: URL
        let name: String
        let video: Bool
    }

    private var embeds: [Embed] {
        let markup = buffer.inlineMarkup
        guard let engine, exactUTF8(markup.source, buffer.text) else { return [] }
        let text = buffer.text as NSString
        let path = isMessage ? "" : buffer.file.path
        return markup.media.compactMap { link in
            let start = link.sourceRange.location
            guard NSMaxRange(link.range) <= text.length else { return nil }
            let local = workspaceLinkTarget(link.href, relativeTo: path)?.path
            let remote = URL(string: link.href).flatMap { ["https", "http"].contains($0.scheme ?? "") && $0.host != nil ? $0 : nil }
            guard let url = local.flatMap(engine.mediaURL) ?? remote else { return nil }
            return Embed(id: start, url: url, name: text.substring(with: link.range),
                         video: nativeMediaKind(local ?? url.path)?.hasPrefix("video/") == true)
        }
    }

    var body: some View {
        let reading = embeds
        if !reading.isEmpty {
            ScrollView(.horizontal) {
                LazyHStack {
                    ForEach(reading) { item in
                        NativeMediaPreview(url: item.url, name: item.name, video: item.video)
                            .frame(width: 224, height: 142)
                    }
                }
            }.frame(height: 142)
        }
    }
}

enum NativeCameraMode: String, Identifiable {
    case photo, video
    var id: Self { self }
}

@MainActor
private final class NativeCamera: NSObject, ObservableObject, AVCapturePhotoCaptureDelegate, AVCaptureFileOutputRecordingDelegate {
    let session = AVCaptureSession()
    let photoOutput = AVCapturePhotoOutput()
    let movieOutput = AVCaptureMovieFileOutput()
    private let queue = DispatchQueue(label: "com.hickorydocs.camera-session")
    @Published private(set) var ready = false
    @Published private(set) var recording = false
    @Published private(set) var notice: String?
    private var active = true
    var deliver: ((NativeMediaAttachment) -> Void)?

    func open(_ mode: NativeCameraMode) async {
        let allowed = await AVCaptureDevice.requestAccess(for: .video)
        guard active, !Task.isCancelled else { return }
        guard allowed, let device = AVCaptureDevice.default(for: .video) else {
            notice = "Allow camera access in Settings or attach an existing file."; return
        }
        var microphone: AVCaptureDevice?
        if mode == .video, let device = AVCaptureDevice.default(for: .audio),
           await AVCaptureDevice.requestAccess(for: .audio) { microphone = device }
        guard active, !Task.isCancelled else { return }
        let configured = await withCheckedContinuation { (result: CheckedContinuation<Bool, Never>) in
            let session = session, photo = photoOutput, movie = movieOutput, mic = microphone
            queue.async {
                guard let camera = try? AVCaptureDeviceInput(device: device), session.canAddInput(camera) else {
                    result.resume(returning: false); return
                }
                session.beginConfiguration()
                if session.canSetSessionPreset(.vga640x480) { session.sessionPreset = .vga640x480 }
                session.addInput(camera)
                let output: AVCaptureOutput = mode == .photo ? photo : movie
                guard session.canAddOutput(output) else {
                    session.commitConfiguration(); result.resume(returning: false); return
                }
                session.addOutput(output)
                if let mic, let input = try? AVCaptureDeviceInput(device: mic), session.canAddInput(input) { session.addInput(input) }
                session.commitConfiguration()
                session.startRunning()
                result.resume(returning: session.isRunning)
            }
        }
        guard active else { return }
        ready = configured
        if !configured { notice = "Could not start the camera. Try again or attach an existing file." }
    }

    func capture(_ mode: NativeCameraMode) {
        guard ready, active else { return }
        if mode == .photo {
            ready = false
            photoOutput.capturePhoto(with: AVCapturePhotoSettings(), delegate: self)
        } else if recording {
            movieOutput.stopRecording()
        } else {
            let url = FileManager.default.temporaryDirectory.appendingPathComponent("hickory-camera-\(UUID()).mov")
            movieOutput.maxRecordedDuration = CMTime(seconds: 15, preferredTimescale: 600)
            movieOutput.maxRecordedFileSize = 8 * 1024 * 1024
            recording = true
            movieOutput.startRecording(to: url, recordingDelegate: self)
        }
    }

    func close() {
        active = false; ready = false; deliver = nil
        if movieOutput.isRecording { movieOutput.stopRecording() }
        let session = session
        queue.async { if session.isRunning { session.stopRunning() } }
    }

    nonisolated func photoOutput(_ output: AVCapturePhotoOutput, didFinishProcessingPhoto photo: AVCapturePhoto, error: Error?) {
        let bytes = photo.fileDataRepresentation()
        Task { @MainActor in
            guard active else { return }
            do {
                guard let bytes, error == nil else { throw EngineError(message: "Could not take a picture. Try again.") }
                deliver?(try NativeMediaAttachment.photo("camera-photo.png", bytes))
            } catch { notice = error.localizedDescription; ready = true }
        }
    }

    nonisolated func fileOutput(_ output: AVCaptureFileOutput, didFinishRecordingTo url: URL,
                               from connections: [AVCaptureConnection], error: Error?) {
        Task { @MainActor in
            defer { try? FileManager.default.removeItem(at: url) }
            guard active else { return }
            recording = false
            do {
                if let error, (error as NSError).userInfo[AVErrorRecordingSuccessfullyFinishedKey] as? Bool != true { throw error }
                deliver?(try NativeMediaAttachment.video("camera-video.mov", "video/quicktime", Data(contentsOf: url)))
            } catch { notice = "Could not save the recording. Try a shorter clip or attach a video." }
        }
    }
}

#if os(macOS)
private struct NativeCameraPreview: NSViewRepresentable {
    let session: AVCaptureSession
    final class Surface: NSView {
        let camera = AVCaptureVideoPreviewLayer()
        override func layout() { super.layout(); camera.frame = bounds }
    }
    func makeNSView(context: Context) -> Surface {
        let view = Surface()
        view.wantsLayer = true; view.layer?.addSublayer(view.camera)
        view.camera.session = session; view.camera.videoGravity = .resizeAspect
        return view
    }
    func updateNSView(_ view: Surface, context: Context) {}
}
#else
private struct NativeCameraPreview: UIViewRepresentable {
    let session: AVCaptureSession
    final class Surface: UIView {
        override class var layerClass: AnyClass { AVCaptureVideoPreviewLayer.self }
    }
    func makeUIView(context: Context) -> Surface {
        let view = Surface()
        if let layer = view.layer as? AVCaptureVideoPreviewLayer { layer.session = session; layer.videoGravity = .resizeAspect }
        return view
    }
    func updateUIView(_ view: Surface, context: Context) {}
}
#endif

struct NativeCameraSheet: View {
    let mode: NativeCameraMode
    let accept: (NativeMediaAttachment) -> Void
    @Environment(\.dismiss) private var dismiss
    @StateObject private var camera = NativeCamera()

    var body: some View {
        VStack(spacing: 12) {
            NativeCameraPreview(session: camera.session).frame(minWidth: 260, minHeight: 210, idealHeight: 360)
            if let notice = camera.notice { Text(notice) }
            HStack {
                Button("Cancel") { dismiss() }
                Button(mode == .photo ? "Use photo" : camera.recording ? "Stop and use video" : "Start recording") {
                    camera.capture(mode)
                }.disabled(!camera.ready)
            }
        }.padding().task {
            camera.deliver = { file in accept(file); dismiss() }
            await camera.open(mode)
        }.onDisappear { camera.close() }
    }
}
