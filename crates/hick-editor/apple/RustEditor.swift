import Foundation
import HickEditorABI
import SwiftUI
#if os(macOS)
import AppKit
import CoreText
#elseif os(iOS)
import UIKit
#endif

#if os(macOS)
/// Plain text host for the Rust buffer. The document view allocates layout for
/// the visible logical rows and leaves the full source in Rust.
public struct RustEditor: NSViewRepresentable {
    private let surface: RustEditorSurface

    public init(surface: RustEditorSurface) { self.surface = surface }

    public func makeNSView(context: Context) -> NSScrollView { surface.scroll }
    public func updateNSView(_ view: NSScrollView, context: Context) {}
}
#endif

public struct EditorReplacement: Sendable {
    let range: Range<Int>
    let text: String

    public init(range: Range<Int>, text: String) {
        self.range = range
        self.text = text
    }
}

public final class RustEditorDocument {
    private enum Storage {
        case plain(OpaquePointer)
        #if HICKORY_EDITOR_COLLABORATION
        case replica(RustEditorReplica)
        #endif
    }
    private var storage: Storage

    init?(_ text: String) {
        var text = text
        guard let handle = text.withUTF8({
            hick_editor_open($0.baseAddress, $0.count)
        }) else { return nil }
        storage = .plain(handle)
    }

    convenience init?(snapshot: RustEditorSnapshot) {
        self.init("")
        guard synchronize(snapshot, in: self.snapshot()) else { return nil }
    }

    #if HICKORY_EDITOR_COLLABORATION
    private var savedPreview: RustEditorSnapshot?

    fileprivate init(replica: RustEditorReplica, savedPreview: RustEditorSnapshot? = nil) {
        storage = .replica(replica)
        self.savedPreview = savedPreview
    }

    /// Keep the mounted document's exact snapshot while giving future edits
    /// to a fresh replica. The standalone handle has no remaining writer.
    fileprivate func stageSavedPreview(matching expected: RustEditorSnapshot) -> Bool {
        guard case .plain(let handle) = storage else { return false }
        let current = snapshot()
        guard current.matches(expected) else { return false }
        savedPreview = current
        storage = .replica(RustEditorReplica())
        hick_editor_close(handle)
        return true
    }

    fileprivate var hasSavedPreview: Bool { savedPreview != nil }

    fileprivate func admitSavedPreview() -> Bool {
        guard let savedPreview else { return true }
        guard let live = replica?.snapshot(), hick_editor_snapshot_equal(savedPreview.handle, live.handle) else { return false }
        self.savedPreview = nil
        return true
    }

    fileprivate var replica: RustEditorReplica? {
        if case .replica(let replica) = storage { return replica }
        return nil
    }
    #endif

    deinit { if case .plain(let handle) = storage { hick_editor_close(handle) } }

    public func snapshot() -> RustEditorSnapshot {
        // The document lives on the UI thread and owns a valid Rust handle.
        #if HICKORY_EDITOR_COLLABORATION
        if let savedPreview { return savedPreview }
        #endif
        switch storage {
        case .plain(let handle): return RustEditorSnapshot(hick_editor_snapshot(handle)!)
        #if HICKORY_EDITOR_COLLABORATION
        case .replica(let replica): return replica.snapshot()
        #endif
        }
    }

    func replace(_ range: Range<Int>, in snapshot: RustEditorSnapshot, with text: String) -> Data? {
        #if HICKORY_EDITOR_COLLABORATION
        if hasSavedPreview { return nil }
        #endif
        var text = text
        return text.withUTF8 { input in
            switch storage {
            case .plain(let handle):
                let result = hick_editor_replace(handle, snapshot.handle, range.lowerBound, range.upperBound, input.baseAddress, input.count)
                return result == HICK_EDITOR_OK ? Data() : nil
            #if HICKORY_EDITOR_COLLABORATION
            case .replica(let replica):
                return replica.replace(range, in: snapshot, bytes: input)
            #endif
            }
        }
    }

    fileprivate func replace(_ edits: [EditorReplacement], in snapshot: RustEditorSnapshot) -> Data? {
        #if HICKORY_EDITOR_COLLABORATION
        if hasSavedPreview { return nil }
        #endif
        var table = Data()
        var payload = Data()
        for edit in edits {
            guard let start = UInt32(exactly: edit.range.lowerBound),
                  let end = UInt32(exactly: edit.range.upperBound),
                  let offset = UInt32(exactly: payload.count),
                  let count = UInt32(exactly: edit.text.utf8.count) else { return nil }
            for value in [start, end, offset, count] {
                var little = value.littleEndian
                withUnsafeBytes(of: &little) { table.append(contentsOf: $0) }
            }
            payload.append(contentsOf: edit.text.utf8)
        }
        table.append(payload)
        return table.withUnsafeBytes { data in
            let input = data.bindMemory(to: UInt8.self)
            switch storage {
            case .plain(let handle):
                let result = hick_editor_replace_utf16_many(handle, snapshot.handle, input.baseAddress, input.count, edits.count)
                return result == HICK_EDITOR_OK ? Data() : nil
            #if HICKORY_EDITOR_COLLABORATION
            case .replica(let replica):
                return replica.replace(edits.count, in: snapshot, bytes: input)
            #endif
            }
        }
    }

    fileprivate func synchronize(_ text: String, in snapshot: RustEditorSnapshot) -> Bool {
        guard case .plain = storage else { return false }
        return replace(0..<snapshot.length, in: snapshot, with: text) != nil
    }

    fileprivate func synchronize(_ source: RustEditorSnapshot, in base: RustEditorSnapshot) -> Bool {
        guard case .plain(let handle) = storage else { return false }
        return hick_editor_restore(handle, base.handle, source.handle) == HICK_EDITOR_OK
    }
}

#if HICKORY_EDITOR_COLLABORATION
/// The host serializes access to a replica. A new document opens empty and joins the room's history.
public final class RustEditorReplica {
    private let handle: OpaquePointer
    public let clientID: UInt32
    fileprivate let usesLocalHistory: Bool

    public init(clientID: UInt32 = UInt32.random(in: 0...UInt32.max), localHistory: Bool = true) {
        self.clientID = clientID
        usesLocalHistory = localHistory
        handle = (localHistory ? hick_editor_replica_open_with_history(clientID) : hick_editor_replica_open(clientID))!
    }

    deinit { hick_editor_replica_close(handle) }

    fileprivate func snapshot() -> RustEditorSnapshot {
        RustEditorSnapshot(hick_editor_replica_snapshot(handle)!)
    }

    fileprivate func canReplayHistory(undo: Bool) -> Bool {
        hick_editor_replica_can_replay_history(handle, undo)
    }

    fileprivate func replayHistory(undo: Bool) -> Data? {
        copy(hick_editor_replica_replay_history(handle, undo))
    }

    public func stateVector() -> Data? { copy(hick_editor_replica_vector(handle)) }

    public func update(since vector: Data) -> Data? {
        vector.withUnsafeBytes { bytes in
            let input = bytes.bindMemory(to: UInt8.self)
            return copy(hick_editor_replica_diff(handle, input.baseAddress, input.count))
        }
    }

    fileprivate func replace(_ range: Range<Int>, in snapshot: RustEditorSnapshot,
                             bytes: UnsafeBufferPointer<UInt8>) -> Data? {
        copy(hick_editor_replica_replace(handle, snapshot.handle, range.lowerBound, range.upperBound, bytes.baseAddress, bytes.count))
    }

    fileprivate func replace(_ count: Int, in snapshot: RustEditorSnapshot,
                             bytes: UnsafeBufferPointer<UInt8>) -> Data? {
        copy(hick_editor_replica_replace_utf16_many(handle, snapshot.handle, bytes.baseAddress, bytes.count, count))
    }

    fileprivate func merge(_ update: Data) -> Int32 {
        update.withUnsafeBytes { bytes in
            let input = bytes.bindMemory(to: UInt8.self)
            return hick_editor_replica_apply(handle, input.baseAddress, input.count)
        }
    }

    public func relativePosition(in snapshot: RustEditorSnapshot, offset: Int, rightAffinity: Bool = true) -> Data? {
        guard offset >= 0 else { return nil }
        return copy(hick_editor_replica_anchor(handle, snapshot.handle, offset, rightAffinity))
    }

    public func resolve(_ position: Data) -> Int? {
        position.withUnsafeBytes { bytes in
            let input = bytes.bindMemory(to: UInt8.self)
            var offset = 0
            return hick_editor_replica_resolve(handle, input.baseAddress, input.count, &offset) == 0 ? offset : nil
        }
    }

    private func copy(_ blob: OpaquePointer?) -> Data? {
        guard let blob else { return nil }
        defer { hick_editor_blob_close(blob) }
        let length = hick_editor_blob_len(blob)
        if length == 0 { return Data() }
        guard let bytes = hick_editor_blob_data(blob) else { return nil }
        return Data(bytes: bytes, count: length)
    }
}
#endif

/// Rust stores an immutable Arc-backed rope. Reads hold this handle alive and
/// never mutate the document, so a worker may inspect a retained revision.
public final class RustEditorSnapshot: @unchecked Sendable {
    fileprivate let handle: OpaquePointer

    fileprivate init(_ handle: OpaquePointer) { self.handle = handle }
    deinit { hick_editor_release(handle) }

    /// Build the initial index on the calling thread and retain only its immutable snapshot.
    public static func prepare(text: String) -> RustEditorSnapshot? {
        RustEditorDocument(text)?.snapshot()
    }

    public var length: Int { hick_editor_utf16_length(handle) }
    public var lineCount: Int { hick_editor_line_count(handle) }

    /// True when both handles refer to the same native editing revision.
    public func matches(_ other: RustEditorSnapshot) -> Bool {
        hick_editor_snapshot_matches(handle, other.handle)
    }

    public func hasSameText(as other: RustEditorSnapshot) -> Bool {
        hick_editor_snapshot_equal(handle, other.handle)
    }

    public func matchesText(_ text: String) -> Bool {
        var utf8 = text
        return utf8.withUTF8 { hick_editor_snapshot_equal_bytes(handle, $0.baseAddress, $0.count) }
    }

    fileprivate func replacing(_ range: Range<Int>, with text: String) -> RustEditorSnapshot? {
        var text = text
        return text.withUTF8 { bytes in
            hick_editor_preview_replace(handle, range.lowerBound, range.upperBound, bytes.baseAddress, bytes.count)
                .map(RustEditorSnapshot.init)
        }
    }

    public func line(_ index: Int) -> Range<Int>? {
        var range = HickEditorRange()
        guard hick_editor_line_utf16(handle, index, &range) == HICK_EDITOR_OK else { return nil }
        return range.start..<range.end
    }

    public func line(at offset: Int) -> Int? {
        var line = 0
        guard hick_editor_line_at(handle, offset, &line) == HICK_EDITOR_OK else { return nil }
        return line
    }

    public func string(in range: Range<Int>) -> String? {
        var bytes = HickEditorRange()
        guard hick_editor_utf8_range(handle, range.lowerBound, range.upperBound, &bytes) == HICK_EDITOR_OK else {
            return nil
        }
        let count = bytes.end - bytes.start
        var succeeded = false
        let text = String(unsafeUninitializedCapacity: count) { output in
            succeeded = hick_editor_read_utf8(handle, bytes.start, bytes.end, output.baseAddress, output.count) == HICK_EDITOR_OK
            // Rust fills the entire range on success. Publish no bytes on failure.
            return succeeded ? count : 0
        }
        return succeeded ? text : nil
    }

    /// Report authored UTF-16 ranges without copying the window into Swift.
    public func visitLiteralMatches(_ literal: String, in range: Range<Int>, _ visit: (Range<Int>) -> Bool) -> Bool {
        guard range.lowerBound >= 0, range.upperBound <= length else { return false }
        var literal = literal
        return withoutActuallyEscaping(visit) { escaped in
            var callback = escaped
            return withUnsafeMutablePointer(to: &callback) { context in
                literal.withUTF8 { needle in
                    hick_editor_visit_literal_utf16(handle, range.lowerBound, range.upperBound, needle.baseAddress, needle.count,
                                                   context) { context, match in
                        guard let context else { return false }
                        return context.assumingMemoryBound(to: ((Range<Int>) -> Bool).self).pointee(match.start..<match.end)
                    } == HICK_EDITOR_OK
                }
            }
        }
    }

    func prefix(of range: Range<Int>, limit: Int) -> String {
        let end = min(range.lowerBound + limit, range.upperBound)
        // A cap in the middle of a surrogate pair rounds inward for display.
        return string(in: range.lowerBound..<end)
            ?? string(in: range.lowerBound..<max(range.lowerBound, end - 1))
            ?? ""
    }
}

// Rust only exposes shared borrows for window lookup and layout. The
// last Swift owner closes the immutable index after any worker using it returns.
private final class LongCodeWrapIndex: @unchecked Sendable {
    let handle: OpaquePointer

    init?(_ text: String) {
        var text = text
        guard let handle = text.withUTF8({ hick_editor_code_wrap_index_open($0.baseAddress, $0.count) }) else { return nil }
        self.handle = handle
    }

    init?(source: RustEditorSnapshot, range: Range<Int>) {
        guard let handle = hick_editor_code_wrap_index_snapshot(source.handle, range.lowerBound, range.upperBound)
        else { return nil }
        self.handle = handle
    }

    deinit { hick_editor_code_wrap_index_close(handle) }
}


#if os(macOS)
public struct EditorBlock {
    let lines: Range<Int>
    let height: CGFloat
    let draw: ((NSRect) -> Void)?
    let makeView: (@MainActor () -> NSView)?
    let viewID: String?

    public init(lines: Range<Int>, height: CGFloat, draw: @escaping (NSRect) -> Void) {
        self.lines = lines
        self.height = height
        self.draw = draw
        makeView = nil
        viewID = nil
    }

    public init(lines: Range<Int>, height: CGFloat, viewID: String, makeView: @escaping @MainActor () -> NSView) {
        self.lines = lines
        self.height = height
        draw = nil
        self.makeView = makeView
        self.viewID = viewID
    }
}

public struct EditorSpan {
    let range: Range<Int>
    let attributes: [NSAttributedString.Key: Any]

    public init(range: Range<Int>, attributes: [NSAttributedString.Key: Any]) {
        self.range = range
        self.attributes = attributes
    }
}
#endif

/// Ordered style spans validated against one immutable source revision.
/// Workers can prepare ranges without constructing native text attributes.
public struct EditorStyleIndex: Sendable {
    public struct Span: Sendable {
        public let range: Range<Int>
        let paletteIndex: Int

        public init(range: Range<Int>, paletteIndex: Int) {
            self.range = range
            self.paletteIndex = paletteIndex
        }
    }

    fileprivate let source: RustEditorSnapshot
    fileprivate let spans: [Span]
    fileprivate let ends: [Int]
    fileprivate let lastPaletteIndex: Int

    public init?(source: RustEditorSnapshot, spans: [Span]) {
        var previousStart = 0, farthestEnd = 0, lastPaletteIndex = -1
        var ends: [Int] = []
        ends.reserveCapacity(spans.count)
        for span in spans {
            guard !Task.isCancelled, span.range.lowerBound >= previousStart, !span.range.isEmpty,
                  span.paletteIndex >= 0, source.line(at: span.range.lowerBound) != nil,
                  source.line(at: span.range.upperBound) != nil else { return nil }
            previousStart = span.range.lowerBound
            farthestEnd = max(farthestEnd, span.range.upperBound)
            lastPaletteIndex = max(lastPaletteIndex, span.paletteIndex)
            ends.append(farthestEnd)
        }
        self.source = source
        self.spans = spans
        self.ends = ends
        self.lastPaletteIndex = lastPaletteIndex
    }

    public func retaining(in source: RustEditorSnapshot, map: (Range<Int>) -> Range<Int>?) -> EditorStyleIndex? {
        EditorStyleIndex(source: source, spans: spans.compactMap { span in
            map(span.range).map { Span(range: $0, paletteIndex: span.paletteIndex) }
        })
    }

    fileprivate func firstStyle(endingAfter offset: Int) -> Int {
        var left = 0
        var right = spans.count
        while left < right {
            let mid = left + (right - left) / 2
            if ends[mid] <= offset {
                left = mid + 1
            } else {
                right = mid
            }
        }
        return left
    }

    fileprivate func visitStyles(start sourceStart: Int, length: Int, destination: Int,
                                 _ visit: (Int, NSRange) throws -> Void) rethrows {
        let sourceEnd = sourceStart + length
        for index in firstStyle(endingAfter: sourceStart)..<spans.count {
            let span = spans[index]
            guard span.range.lowerBound < sourceEnd else { break }
            let start = max(span.range.lowerBound, sourceStart)
            let end = min(span.range.upperBound, sourceEnd)
            if start < end {
                try visit(span.paletteIndex, NSRange(location: destination + start - sourceStart, length: end - start))
            }
        }
    }
}

#if os(macOS)
public struct EditorInlineView {
    let line: Int
    let range: Range<Int>
    let id: String
    let makeView: @MainActor (@escaping @MainActor (CGSize) -> Void) -> NSView

    public init(line: Int, range: Range<Int>, id: String,
                makeView: @escaping @MainActor (@escaping @MainActor (CGSize) -> Void) -> NSView) {
        self.line = line
        self.range = range
        self.id = id
        self.makeView = makeView
    }
}

private struct ShapedEditorLine {
    let line: CTLine
    let xOrigin: CGFloat
    let sourceStart: Int
    let sourceLength: Int
    let replacements: [(source: Range<Int>, display: Int)]
    let inlineFrames: [(view: EditorInlineView, rect: NSRect)]

    func displayOffset(_ source: Int) -> Int {
        var removed = 0
        for item in replacements {
            if source < item.source.upperBound { return min(source - removed, item.display) }
            removed += item.source.count - 1
        }
        return source - removed
    }

    func sourceOffset(_ display: Int) -> Int {
        Self.sourceOffset(display, start: sourceStart, replacements: replacements)
    }

    static func sourceOffset(_ display: Int, start: Int,
                             replacements: [(source: Range<Int>, display: Int)]) -> Int {
        var removed = 0
        for item in replacements where item.display < display { removed += item.source.count - 1 }
        return start + display + removed
    }
}

private final class WrapMeasurements {
    let text: String
    let projection: ShapedEditorLine
    let width: CGFloat
    let inlineWidths: [CGFloat?]
    var geometry: WrapGeometry?

    init(text: String, projection: ShapedEditorLine, inlineWidths: [CGFloat?] = []) {
        self.text = text
        self.projection = projection
        self.inlineWidths = inlineWidths
        width = CTLineGetTypographicBounds(projection.line, nil, nil, nil)
    }

    var sourceUnits: Int { max(1, projection.sourceLength) }
}

// Store offsets and advances without retaining the shaped line or its native views.
private final class WrapGeometry: Sendable {
    struct Point: Sendable {
        let offset: Int32
        let width: UInt32
    }

    let bytes: [UInt8]
    private let prefix: [Point]
    let sourceStart: Int
    let replacements: [(source: Range<Int>, display: Int)]

    init(bytes: [UInt8], prefix: [Point], projection: ShapedEditorLine) {
        self.bytes = bytes
        self.prefix = prefix
        sourceStart = projection.sourceStart
        replacements = projection.replacements
    }

    func point(at byte: Int) -> Point? {
        guard byte >= 0, byte < prefix.count else { return nil }
        let point = prefix[byte]
        return point.offset >= 0 ? point : nil
    }

    func sourceOffset(_ display: Int) -> Int {
        ShapedEditorLine.sourceOffset(display, start: sourceStart, replacements: replacements)
    }
}

private enum WrapMeasurementKey: Hashable {
    case line(Int)
    case paragraph(Int)
}

private struct WrappedFragment: Sendable {
    let source: Range<Int>
    let indent: CGFloat

    static func index(at offset: Int, in rows: [Self], preferred: Int? = nil) -> Int? {
        if let preferred, rows.indices.contains(preferred) {
            let range = rows[preferred].source
            let end = preferred + 1 < rows.count ? rows[preferred + 1].source.lowerBound : range.upperBound
            if range.lowerBound <= offset && offset <= end { return preferred }
        }
        var lower = 0, upper = rows.count
        while lower < upper {
            let middle = lower + (upper - lower) / 2
            if rows[middle].source.lowerBound <= offset { lower = middle + 1 }
            else { upper = middle }
        }
        return lower == 0 ? nil : lower - 1
    }
}

private struct LongWrapInput: Sendable, Equatable {
    struct Attachment: Sendable, Equatable {
        let source: Range<Int>
        let width: CGFloat?
    }

    let line: Int
    let range: Range<Int>
    let code: Bool
    let attachments: [Attachment]
}

private struct LongWrapResult: Sendable {
    let request: UUID
    let input: LongWrapInput
    let fragments: [WrappedFragment]
}

private typealias MeasuredLongWrap = (row: LongWrapResult, measurement: LongWrapMeasurement?, codeIndex: LongCodeWrapIndex?)

private struct LongWrapMeasurement: Sendable {
    let input: LongWrapInput
    let text: String
    let fonts: [EditorWrapStyles.FontRun]
    let geometry: WrapGeometry
    let endingBytes: Int

    func matches(_ next: LongWrapInput, text newText: String, fonts newFonts: [EditorWrapStyles.FontRun]) -> Bool {
        guard input.code == next.code, input.range.count == next.range.count,
              input.attachments.count == next.attachments.count, fonts == newFonts,
              text.utf8.elementsEqual(newText.utf8) else { return false }
        let shift = next.range.lowerBound - input.range.lowerBound
        return zip(input.attachments, next.attachments).allSatisfy { previous, current in
            previous.width == current.width &&
                previous.source.lowerBound + shift == current.source.lowerBound &&
                previous.source.upperBound + shift == current.source.upperBound
        }
    }
}

private struct CodeWrapWindow {
    let index: LongCodeWrapIndex
    let range: Range<Int>
    let indent: UInt32?
    var endingBytes: Int = 0
}

private struct WrapMeasureContext {
    let geometry: WrapGeometry
    let endingBytes: Int

    func point(at byte: Int) -> WrapGeometry.Point? {
        let displayed = geometry.bytes.count
        guard byte <= displayed + endingBytes else { return nil }
        return geometry.point(at: min(displayed, byte))
    }
}

private struct CodeWrapScope: Sendable {
    let index: LongCodeWrapIndex
    let start: Int

    func window(_ source: Range<Int>, endingBytes: Int) -> CodeWrapWindow {
        let range = (source.lowerBound - start)..<(source.upperBound - start)
        return CodeWrapWindow(index: index, range: range, indent: nil, endingBytes: endingBytes)
    }
}

private struct CodeWrapRegion: Sendable, Equatable {
    static let immediateUnitLimit = 262_144
    let lines: Range<Int>
    let source: Range<Int>
}

private actor LargeCodeScopeWorker {
    func index(_ region: CodeWrapRegion, source: RustEditorSnapshot) -> CodeWrapScope? {
        guard !Task.isCancelled else { return nil }
        return LongCodeWrapIndex(source: source, range: region.source).map {
            CodeWrapScope(index: $0, start: region.source.lowerBound)
        }
    }
}

private final class WrappedLayout {
    let handle: OpaquePointer
    init(_ handle: OpaquePointer) { self.handle = handle }
    deinit { hick_editor_layout_close(handle) }

    func row(line: Int) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_for_line(handle, line, &row) == 1 ? row : nil
    }

    func row(y: UInt64) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_at(handle, y, &row) == 1 ? row : nil
    }
}

private final class MeasuredWrapLayout {
    private let handle: OpaquePointer
    private(set) var revision: UInt64 = 0

    init?(source: RustEditorSnapshot, lineHeight: UInt64) {
        guard let handle = hick_editor_live_layout_open(source.handle, lineHeight) else { return nil }
        self.handle = handle
    }

    deinit { hick_editor_live_layout_close(handle) }

    func matches(_ source: RustEditorSnapshot) -> Bool { hick_editor_live_layout_matches(handle, source.handle) == 1 }
    var height: UInt64 { hick_editor_live_layout_height(handle) }

    func set(_ lines: Range<Int>, height: UInt64) -> Bool {
        guard hick_editor_live_layout_set(handle, lines.lowerBound, lines.upperBound, height) == 1 else { return false }
        revision &+= 1
        return true
    }

    func remove(_ line: Int) -> Bool {
        guard hick_editor_live_layout_remove(handle, line) == 1 else { return false }
        revision &+= 1
        return true
    }

    func row(line: Int) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_live_layout_row_for_line(handle, line, &row) == 1 ? row : nil
    }

    func row(y: UInt64) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_live_layout_row_at(handle, y, &row) == 1 ? row : nil
    }
}

private func literalInlineWidth(_ text: NSAttributedString, range: NSRange) -> CGFloat {
    let literal = text.attributedSubstring(from: range)
    return max(1, CTLineGetTypographicBounds(CTLineCreateWithAttributedString(literal), nil, nil, nil))
}

private func inlineRun(width: CGFloat) -> CTRunDelegate? {
    let value = Unmanaged.passRetained(NSNumber(value: Double(width)))
    var callbacks = CTRunDelegateCallbacks(version: kCTRunDelegateCurrentVersion,
        dealloc: { Unmanaged<NSNumber>.fromOpaque($0).release() },
        getAscent: { _ in 0 }, getDescent: { _ in 0 },
        getWidth: { CGFloat(Unmanaged<NSNumber>.fromOpaque($0).takeUnretainedValue().doubleValue) })
    if let run = CTRunDelegateCreate(&callbacks, value.toOpaque()) { return run }
    value.release()
    return nil
}

/// The parser supplies whole authored line groups and the prefix to hide
/// after each soft break. An empty prefix still projects the line ending.
public struct EditorMarkdownProse: Sendable {
    public let paragraphs: [Range<Int>]
    public let prefixes: [Int: Int]

    public init(_ source: String) {
        var source = source
        let result = source.withUTF8 { hick_editor_markdown_prose($0.baseAddress, $0.count) }
        defer { if let result { hick_editor_markdown_tables_close(result) } }
        var length = 0
        let pairs: [[Int]]
        if let result, let bytes = hick_editor_markdown_tables_data(result, &length) {
            pairs = (try? JSONDecoder().decode([[Int]].self, from: Data(bytes: bytes, count: length))) ?? []
        } else {
            pairs = []
        }
        var paragraphs: [Range<Int>] = []
        var prefixes: [Int: Int] = [:]
        for pair in pairs where pair.count == 2 {
            let line = pair[0]
            prefixes[line] = pair[1]
            if let last = paragraphs.last, last.upperBound == line {
                paragraphs[paragraphs.count - 1] = last.lowerBound..<(line + 1)
            } else {
                paragraphs.append((line - 1)..<(line + 1))
            }
        }
        self.paragraphs = paragraphs
        self.prefixes = prefixes
    }
}

public struct EditorProseIndex: Sendable {
    fileprivate static let wrapUnitLimit = 8192
    private static let paragraphLineLimit = 64
    fileprivate let source: RustEditorSnapshot
    fileprivate let paragraphs: [(authored: Range<Int>, groups: Range<Int>)]
    private let groups: [Range<Int>]
    fileprivate let ordered: Bool
    fileprivate let prefixes: [Int: Int]

    public init?(source: RustEditorSnapshot, paragraphs: [Range<Int>], prefixes: [Int: Int] = [:]) {
        var entries: [(Range<Int>, Range<Int>)] = []
        var groups: [Range<Int>] = []
        var ordered = true
        var previousEnd = 0
        for lines in paragraphs {
            guard !Task.isCancelled else { return nil }
            guard lines.lowerBound >= 0, lines.upperBound <= source.lineCount, lines.count > 1 else { continue }
            ordered = ordered && lines.lowerBound >= previousEnd
            previousEnd = lines.upperBound
            let first = groups.count
            var start = lines.lowerBound
            while start < lines.upperBound - 1 {
                guard !Task.isCancelled else { return nil }
                let end = Self.paragraphGroupEnd(start: start, limit: lines.upperBound, source: source)
                if end - start > 1 { groups.append(start..<end) }
                start = end
            }
            entries.append((lines, first..<groups.count))
        }
        self.source = source
        self.paragraphs = entries
        self.groups = groups
        self.ordered = ordered
        self.prefixes = prefixes
    }

    fileprivate func group(at line: Int, excluding occupied: IndexSet) -> Range<Int>? {
        var lower = 0
        var upper = paragraphs.count
        while lower < upper {
            let middle = lower + (upper - lower) / 2
            let paragraph = paragraphs[middle]
            if line < paragraph.authored.lowerBound { upper = middle }
            else if line >= paragraph.authored.upperBound { lower = middle + 1 }
            else {
                guard !occupied.intersects(integersIn: paragraph.authored) else { return nil }
                return Self.group(at: line, in: groups[paragraph.groups])
            }
        }
        return nil
    }

    fileprivate static func group(at line: Int, in groups: ArraySlice<Range<Int>>) -> Range<Int>? {
        var lower = groups.startIndex
        var upper = groups.endIndex
        while lower < upper {
            let middle = lower + (upper - lower) / 2
            let group = groups[middle]
            if line < group.lowerBound { upper = middle }
            else if line >= group.upperBound { lower = middle + 1 }
            else { return group }
        }
        return nil
    }

    fileprivate func admittedGroups(excluding occupied: IndexSet) -> [Range<Int>] {
        var available: [Range<Int>] = []
        var previousEnd = 0
        for paragraph in paragraphs {
            let lines = paragraph.authored
            guard lines.lowerBound >= previousEnd, !occupied.intersects(integersIn: lines) else { continue }
            available.append(contentsOf: groups[paragraph.groups])
            previousEnd = lines.upperBound
        }
        return available
    }

    private static func paragraphGroupEnd(start: Int, limit: Int, source: RustEditorSnapshot) -> Int {
        let first = start + 1
        guard let offset = source.line(start)?.lowerBound else { return first }
        var upper = start + min(paragraphLineLimit, limit - start)
        if let last = source.line(upper - 1), last.upperBound - offset <= wrapUnitLimit { return upper }
        upper -= 1
        var lower = first
        while lower < upper {
            let end = lower + (upper - lower + 1) / 2
            if let last = source.line(end - 1), last.upperBound - offset <= wrapUnitLimit {
                lower = end
            } else {
                upper = end - 1
            }
        }
        return lower
    }
}

// The only reference in this palette is an immutable Core Text font. Keep
// AppKit views, colors and other attributes in the presentation on the UI thread.
private enum EditorWrapStyle: @unchecked Sendable {
    case inherited
    case font(CTFont)
    case unsupported

    init(_ attributes: [NSAttributedString.Key: Any]) {
        if attributes.keys.contains(where: { $0 != .foregroundColor && $0 != .font }) {
            self = .unsupported
        } else if let font = attributes[.font] as? NSFont {
            self = .font(font as CTFont)
        } else {
            self = attributes[.font] == nil ? .inherited : .unsupported
        }
    }

    var affectsGeometry: Bool {
        if case .inherited = self { return false }
        return true
    }
}

private struct EditorWrapStyles: Sendable {
    private enum Measurement: Error { case unsupported }
    // The Core Text font is immutable, like the font in EditorWrapStyle.
    struct FontRun: @unchecked Sendable, Equatable {
        let font: CTFont
        let range: NSRange

        static func == (lhs: Self, rhs: Self) -> Bool {
            lhs.range == rhs.range && CFEqual(lhs.font, rhs.font)
        }
    }
    let index: EditorStyleIndex
    let palette: [EditorWrapStyle]
    let affectsGeometry: Bool

    init(index: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]]) {
        self.index = index
        self.palette = palette.map(EditorWrapStyle.init)
        affectsGeometry = self.palette.contains(where: \.affectsGeometry)
    }

    func apply(to text: NSMutableAttributedString, start: Int) throws {
        try visitFonts(start: start, length: text.length) { font, range in
            text.addAttribute(.font, value: font, range: range)
        }
    }

    func fontRuns(start: Int, length: Int) throws -> [FontRun] {
        var runs: [FontRun] = []
        try visitFonts(start: start, length: length) { font, range in
            runs.append(FontRun(font: font, range: range))
        }
        return runs
    }

    private func visitFonts(start: Int, length: Int, _ visit: (CTFont, NSRange) -> Void) throws {
        guard affectsGeometry else { return }
        try index.visitStyles(start: start, length: length, destination: 0) { entry, range in
            try Task.checkCancellation()
            switch palette[entry] {
            case .inherited: break
            case .font(let font): visit(font, range)
            case .unsupported: throw Measurement.unsupported
            }
        }
    }
}

private final class EditorPresentation {
    private let handle: OpaquePointer
    private static let scale: CGFloat = 64
    let blocks: [EditorBlock]
    let inlineViews: [Int: [EditorInlineView]]
    let inlineIDs: Set<String>
    let codeLines: IndexSet
    private var recentCodeRegion: CodeWrapRegion?
    private var recentCodeScope: (region: CodeWrapRegion, scope: CodeWrapScope?)?
    fileprivate let proseIndex: EditorProseIndex
    private let occupied: IndexSet
    private let fallbackParagraphGroups: [Range<Int>]?
    private let paragraphInlineLines: Set<Int>
    var paragraphIndexEntryCount: Int {
        let groups = fallbackParagraphGroups ?? proseIndex.admittedGroups(excluding: occupied)
        return groups.count + paragraphInlineLines.count(where: { EditorProseIndex.group(at: $0, in: groups[...]) == nil })
    }
    let paragraphInlineIDs: Set<String>
    private let styles: EditorStyleIndex
    private let palette: [[NSAttributedString.Key: Any]]
    let wrapStyles: EditorWrapStyles

    func restyled(rowHeight: CGFloat, palette: [[NSAttributedString.Key: Any]]) -> EditorPresentation? {
        EditorPresentation(rowHeight: rowHeight, blocks: blocks, styles: styles, palette: palette,
                           inlineViews: inlineViews.values.flatMap { $0 }.sorted { $0.range.lowerBound < $1.range.lowerBound },
                           codeLines: codeLines, proseIndex: proseIndex)
    }

    init?(
        rowHeight: CGFloat, blocks: [EditorBlock], styles: EditorStyleIndex,
        palette: [[NSAttributedString.Key: Any]], inlineViews: [EditorInlineView], codeLines: IndexSet,
        proseIndex: EditorProseIndex
    ) {
        guard let units = Self.units(rowHeight), units > 0, styles.lastPaletteIndex < palette.count else { return nil }
        let source = styles.source
        var measured: [HickEditorBlock] = []
        var viewIDs = Set<String>()
        for block in blocks {
            guard block.lines.lowerBound >= 0, let height = Self.units(block.height), height > 0 else {
                return nil
            }
            if let id = block.viewID, !viewIDs.insert(id).inserted { return nil }
            measured.append(HickEditorBlock(first_line: block.lines.lowerBound,
                                           end_line: block.lines.upperBound, height: height))
        }
        var inlineIDs = Set<String>(), lastEnd = 0
        for view in inlineViews {
            guard view.range.lowerBound >= lastEnd, !view.range.isEmpty, viewIDs.insert(view.id).inserted,
                  let line = source.line(view.line), line.lowerBound <= view.range.lowerBound,
                  view.range.upperBound <= line.upperBound,
                  source.line(at: view.range.lowerBound) != nil, source.line(at: view.range.upperBound) != nil else { return nil }
            lastEnd = view.range.upperBound
            inlineIDs.insert(view.id)
        }
        guard let opened = measured.withUnsafeBufferPointer({
            hick_editor_layout_open(source.handle, units, $0.baseAddress, $0.count)
        }) else { return nil }
        handle = opened
        self.blocks = blocks
        self.styles = styles
        self.palette = palette
        wrapStyles = EditorWrapStyles(index: styles, palette: palette)
        self.inlineViews = Dictionary(grouping: inlineViews, by: \.line)
        self.inlineIDs = inlineIDs
        self.codeLines = codeLines
        // Rich rows and code retain their independent geometry.
        var occupied = codeLines
        for block in blocks { occupied.insert(integersIn: block.lines) }
        let fallbackGroups = proseIndex.ordered ? nil : proseIndex.admittedGroups(excluding: occupied)
        self.proseIndex = proseIndex
        self.occupied = occupied
        fallbackParagraphGroups = fallbackGroups
        // An inline widget needs the same projection on an isolated line.
        // Its measured width determines breaks and its source range stays atomic.
        var inlineLines = Set<Int>()
        var paragraphInlineIDs = Set<String>()
        for view in inlineViews {
            guard !occupied.contains(view.line) else { continue }
            inlineLines.insert(view.line)
            paragraphInlineIDs.insert(view.id)
        }
        self.paragraphInlineLines = inlineLines
        self.paragraphInlineIDs = paragraphInlineIDs
    }

    func paragraph(at line: Int) -> Range<Int>? {
        let group = if let fallbackParagraphGroups {
            EditorProseIndex.group(at: line, in: fallbackParagraphGroups[...])
        } else {
            proseIndex.group(at: line, excluding: occupied)
        }
        return group ?? (paragraphInlineLines.contains(line) ? line..<(line + 1) : nil)
    }

    deinit { hick_editor_layout_close(handle) }

    var height: CGFloat { Self.points(hick_editor_layout_height(handle)) }

    func matches(_ source: RustEditorSnapshot) -> Bool {
        hick_editor_layout_matches(handle, source.handle) == 1
    }

    // The editor has the committed ranges before the parser sees the new
    // revision. Retain only spans with unchanged bytes and whole-row bounds.
    func rebased(after edits: [EditorReplacement], onto source: RustEditorSnapshot,
                 rowHeight: CGFloat, selection: NSRange,
                 visibleProse: [Range<Int>] = [], visiblePrefixes: [Int: Int] = [:]) -> EditorPresentation? {
        func map(_ range: Range<Int>) -> Range<Int>? {
            var delta = 0
            for edit in edits {
                if range.upperBound <= edit.range.lowerBound { break }
                guard range.lowerBound >= edit.range.upperBound else { return nil }
                delta += edit.text.utf16.count - edit.range.count
            }
            return (range.lowerBound + delta)..<(range.upperBound + delta)
        }
        func rows(_ lines: Range<Int>) -> Range<Int>? {
            guard let first = styles.source.line(lines.lowerBound),
                  let last = styles.source.line(lines.upperBound - 1),
                  let range = map(first.lowerBound..<last.upperBound),
                  let start = source.line(at: range.lowerBound),
                  let end = source.line(at: max(range.lowerBound, range.upperBound - 1)),
                  source.line(start)?.lowerBound == range.lowerBound,
                  source.line(end)?.upperBound == range.upperBound else { return nil }
            return start..<(end + 1)
        }

        let blocks = blocks.compactMap { block -> EditorBlock? in
            guard let lines = rows(block.lines),
                  let start = source.line(at: selection.location),
                  let end = source.line(at: NSMaxRange(selection)),
                  !lines.overlaps(start..<(end + 1)) else { return nil }
            if let id = block.viewID, let makeView = block.makeView {
                return EditorBlock(lines: lines, height: block.height, viewID: id, makeView: makeView)
            }
            return block.draw.map { EditorBlock(lines: lines, height: block.height, draw: $0) }
        }
        let inline = inlineViews.values.flatMap { $0 }.compactMap { view -> EditorInlineView? in
            guard let range = map(view.range), let line = source.line(at: range.lowerBound) else { return nil }
            return EditorInlineView(line: line, range: range, id: view.id, makeView: view.makeView)
        }.sorted { $0.range.lowerBound < $1.range.lowerBound }
        var code = IndexSet()
        for line in codeLines { if let mapped = rows(line..<(line + 1)) { code.insert(integersIn: mapped) } }
        let paragraphs = Array(Set(proseIndex.paragraphs.compactMap { rows($0.authored) } + visibleProse))
            .sorted { $0.lowerBound < $1.lowerBound }
        var prefixes: [Int: Int] = [:]
        for (line, length) in proseIndex.prefixes where length > 0 {
            if let mapped = rows(line..<(line + 1)) { prefixes[mapped.lowerBound] = length }
        }
        prefixes.merge(visiblePrefixes) { _, fresh in fresh }
        guard let styles = styles.retaining(in: source, map: map),
              let prose = EditorProseIndex(source: source, paragraphs: paragraphs, prefixes: prefixes) else { return nil }
        return EditorPresentation(rowHeight: rowHeight, blocks: blocks, styles: styles, palette: palette,
                                  inlineViews: inline, codeLines: code, proseIndex: prose)
    }

    func codeWrapRegion(at line: Int, source: RustEditorSnapshot) -> CodeWrapRegion? {
        guard codeLines.contains(line), matches(source) else { return nil }
        if let recentCodeRegion, recentCodeRegion.lines.contains(line) { return recentCodeRegion }
        guard let lines = codeLines.rangeView.first(where: { $0.upperBound > line }) else { return nil }
        let last = min(source.lineCount, lines.upperBound) - 1
        guard let start = source.line(lines.lowerBound)?.lowerBound, let end = source.line(last)?.upperBound
        else { return nil }
        let region = CodeWrapRegion(lines: lines, source: start..<end)
        recentCodeRegion = region
        return region
    }

    func immediateCodeScope(_ region: CodeWrapRegion, source: RustEditorSnapshot) -> CodeWrapScope? {
        if recentCodeScope?.region == region { return recentCodeScope?.scope }
        let scope = LongCodeWrapIndex(source: source, range: region.source).map {
            CodeWrapScope(index: $0, start: region.source.lowerBound)
        }
        recentCodeScope = (region, scope)
        return scope
    }

    func row(forLine line: Int) -> HickEditorLayoutRow? {
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_for_line(handle, line, &row) == 1 ? row : nil
    }

    func row(at y: CGFloat) -> HickEditorLayoutRow? {
        guard let units = Self.units(y) else { return nil }
        var row = HickEditorLayoutRow()
        return hick_editor_layout_row_at(handle, units, &row) == 1 ? row : nil
    }

    func visitRows(in paint: NSRect, _ visit: (HickEditorLayoutRow, CGFloat, CGFloat) -> Void) {
        guard var y = Self.units(max(0, paint.minY)), paint.minY < height else { return }
        var row = HickEditorLayoutRow()
        while Self.points(y) < paint.maxY,
              hick_editor_layout_row_at(handle, y, &row) == 1 {
            visit(row, Self.points(row.top), Self.points(row.height))
            y = row.top + row.height
        }
    }

    func style(_ text: NSMutableAttributedString, sourceStart: Int, length: Int? = nil, destination: Int = 0) {
        styles.visitStyles(start: sourceStart, length: length ?? text.length, destination: destination) {
            text.addAttributes(palette[$0], range: $1)
        }
    }

    func changesGlyphGeometry(_ range: Range<Int>, line: Int) -> Bool {
        if inlineViews[line] != nil { return true }
        guard wrapStyles.affectsGeometry else { return false }
        let first = styles.firstStyle(endingAfter: range.lowerBound)
        for index in first..<styles.spans.count {
            let span = styles.spans[index]
            if span.range.lowerBound >= range.upperBound { break }
            if index - first == 128 { return true }
            if span.range.upperBound > range.lowerBound, wrapStyles.palette[span.paletteIndex].affectsGeometry { return true }
        }
        return false
    }

    static func points(_ units: UInt64) -> CGFloat { CGFloat(units) / scale }

    static func units(_ points: CGFloat) -> UInt64? {
        let value = points * scale
        guard value >= 0, value < CGFloat(UInt64.max) else { return nil }
        return UInt64(value)
    }
}

@MainActor
public final class RustEditorSurface {
    public let editor: RustEditorView
    public let scroll = NSScrollView()

    public convenience init?(text: String, font: NSFont, minimumLineHeight: CGFloat = 0) {
        guard let document = RustEditorDocument(text) else { return nil }
        self.init(document: document, font: font, minimumLineHeight: minimumLineHeight)
    }

    /// Mount an independently editable view sharing the saved rope nodes.
    public convenience init?(snapshot: RustEditorSnapshot, font: NSFont, minimumLineHeight: CGFloat = 0) {
        guard let document = RustEditorDocument(snapshot: snapshot) else { return nil }
        self.init(document: document, font: font, minimumLineHeight: minimumLineHeight)
    }

    #if HICKORY_EDITOR_COLLABORATION
    public convenience init(replica: RustEditorReplica, font: NSFont) {
        self.init(document: RustEditorDocument(replica: replica), font: font)
    }

    /// Display the saved text immediately without giving it a CRDT identity.
    public convenience init?(replica: RustEditorReplica, savedPreview: String, font: NSFont) {
        guard let source = RustEditorDocument(savedPreview)?.snapshot() else { return nil }
        self.init(document: RustEditorDocument(replica: replica, savedPreview: source), font: font)
        editor.roomAllowsEditing = false
    }
    #endif

    private init(document: RustEditorDocument, font: NSFont, minimumLineHeight: CGFloat = 0) {
        editor = RustEditorView(document: document, font: font, minimumLineHeight: minimumLineHeight)
        scroll.documentView = editor
        scroll.hasVerticalScroller = true
        scroll.autohidesScrollers = true
        scroll.borderType = .noBorder
        scroll.drawsBackground = false
        scroll.contentView.postsFrameChangedNotifications = true
        scroll.contentView.postsBoundsChangedNotifications = true
        NotificationCenter.default.addObserver(
            editor, selector: #selector(RustEditorView.resizeDocument),
            name: NSView.frameDidChangeNotification, object: scroll.contentView
        )
        NotificationCenter.default.addObserver(
            editor, selector: #selector(RustEditorView.updateBlockViews),
            name: NSView.boundsDidChangeNotification, object: scroll.contentView
        )
        editor.resizeDocument()
    }
}

private final class EditorInsertionIndicator: NSTextInsertionIndicator {
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
}

public final class RustEditorView: NSView, NSUserInterfaceValidations, NSDraggingSource, @preconcurrency NSTextInputClient {
    private static let shortcutMonitor = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { event in
        guard let editor = event.window?.firstResponder as? RustEditorView,
              editor.handleEditorShortcut(event) else { return event }
        return nil
    }
    public let document: RustEditorDocument
    private(set) var font: NSFont
    private let minimumLineHeight: CGFloat
    private var rowHeight: CGFloat
    private var baseline: CGFloat
    private let lineInset: CGFloat = 5
    private var viewportWidth: CGFloat { enclosingScrollView?.contentSize.width ?? bounds.width }
    public var blockViewportWidth: CGFloat { max(0, viewportWidth - 2 * lineInset) }
    private var columnBudget: Int { max(64, Int(viewportWidth / font.pointSize) * 8) }
    private var columnAdvance: CGFloat { horizontalFont.advance }
    private var horizontalFont: HorizontalFont

    private static func horizontalMetrics(for font: NSFont) -> HorizontalFont {
        HorizontalFont(
            core: font as CTFont, monospaced: font.fontDescriptor.symbolicTraits.contains(.monoSpace),
            systemMonospace: font.fontName == NSFont.monospacedSystemFont(ofSize: font.pointSize, weight: .regular).fontName,
            advance: max(1, ("M" as NSString).size(withAttributes: [.font: font]).width),
            tabInterval: NSParagraphStyle.default.tabStops.first?.location ?? 28
        )
    }
    /// Opt-in wrapping of authored lines. The unwrapped native profile remains the default.
    public var wrapsSourceLines = false {
        didSet {
            if oldValue != wrapsSourceLines {
                longLineWindow = nil
                refreshWrap(invalidating: true)
                resizeDocument()
            }
        }
    }
    private var wrapLayout: MeasuredWrapLayout?
    private var provisionalProse: EditorProseIndex?
    private var measuredLines: Set<Int> = []
    private var measuredParagraphs: Set<Int> = []
    private var wrappedLines: [Int: [WrappedFragment]] = [:]
    private var wrappedParagraphEnds: [Int: Int] = [:]
    private var paragraphReveals: [Int: Set<String>] = [:]
    private var dirtyParagraphs: Set<Int> = []
    private static let wrapMeasurementUnitLimit = 32_768
    private var wrapMeasurements: [WrapMeasurementKey: WrapMeasurements] = [:]
    private nonisolated static let wholeLineWrapLimit = 131_072
    private static let largeLineWrapLimit = 2_097_152
    private nonisolated static let largeLineShapeWindow = 32_768
    private nonisolated static let largeLineRowLimit = 65_536
    private static let longWrapViewportBudget = 2 * wholeLineWrapLimit
    private static let longWrapAttachmentLimit = 128
    private var longWrapRows: [Int: LongWrapResult] = [:]
    // Keep two layouts for one oversized line near the viewport. The
    // layouts depend on width and share the line's lexical index.
    private var recentLargeWraps: [(width: CGFloat, result: LongWrapResult, codeIndex: LongCodeWrapIndex?)] = []
    package var cachedLargeCodeWrapIndex: AnyObject? { recentLargeWraps.last?.codeIndex }
    private var longWrapGeometry: [Int: LongWrapMeasurement] = [:]
    private var recentLongWrapMeasurement: LongWrapMeasurement?
    package func cachedLongWrapGeometry(forSourceLine line: Int) -> AnyObject? {
        longWrapGeometry[line]?.geometry
    }
    private var installedLongWrap: [Int: UUID] = [:]
    private var longWrapRequest: (id: UUID, inputs: [LongWrapInput], task: Task<Void, Never>)?
    private var longWrapAnchor: (line: Int, offset: Int, visibleCaret: Int?)?
    private(set) package var wrapMeasurementUnits = 0
    package func cachedWrapMeasurement(forSourceLine line: Int) -> AnyObject? {
        wrapMeasurements[.line(line)]
    }
    package func cachedWrapMeasurement(forParagraphStartingAt line: Int) -> AnyObject? {
        wrapMeasurements[.paragraph(line)]
    }

    package var wrapCacheEntryCount: Int { max(measuredLines.count + measuredParagraphs.count, wrappedLines.count) }
    package var paragraphIndexEntryCount: Int { presentation?.paragraphIndexEntryCount ?? 0 }

    // Observe installed rows without shaping offscreen text.
    package func hasInstalledWrap(forSourceLine line: Int) -> Bool {
        let width = max(0, (enclosingScrollView?.contentSize.width ?? 0) - 2 * lineInset)
        return wrapsSourceLines && width == wrapWidth && wrapLayout?.matches(document.snapshot()) == true
            && (wrappedLines[line]?.count ?? 0) > 1
    }

    private func wrapOwner(_ line: Int) -> Int {
        wrapLayout?.row(line: line)?.first_line ?? line
    }
    private var wrapWidth: CGFloat = 0
    private var refreshingWrap = false
    private let largeCodeScopeWorker = LargeCodeScopeWorker()
    private var largeCodeScope: (region: CodeWrapRegion, scope: CodeWrapScope?)?
    private var largeCodeScopeRequest: (id: UUID, region: CodeWrapRegion, task: Task<Void, Never>)?
    private var codeScopeNeedsLayout = false
    package func hasLargeCodeWrapScope(forSourceLine line: Int) -> Bool {
        guard let largeCodeScope else { return false }
        return largeCodeScope.scope != nil && largeCodeScope.region.lines.contains(line) && !codeScopeNeedsLayout
    }
    /// Changes when the surface installs or retires a full presentation.
    public private(set) var presentationGeneration: UInt64 = 0
    public var hasPresentation: Bool { presentation != nil }
    private var presentation: EditorPresentation? {
        didSet {
            presentationGeneration &+= 1
            resetLargeCodeScope()
            if presentation != nil { provisionalProse = nil }
            if let presentation {
                inlineSizes = inlineSizes.filter { presentation.inlineIDs.contains($0.key) }
            } else {
                let hadViews = !blockViews.isEmpty
                for view in blockViews.values { view.removeFromSuperview() }
                blockViews.removeAll()
                inlineSizes.removeAll()
                inlineMounts.removeAll()
                if hadViews { window?.invalidateCursorRects(for: self) }
            }
            refreshWrap(invalidating: true)
        }
    }
    public var sourceBackgroundColor: NSColor? { didSet { needsDisplay = true } }
    public var sourceForegroundColor: NSColor? { didSet { needsDisplay = true } }

    public func recolorForeground(_ palette: [NSColor]) {
        guard let foreground else { return }
        _ = presentForeground(foreground.styles, palette: palette)
    }

    private var authoredRanges: (source: RustEditorSnapshot, ranges: [Range<Int>])?

    /// Fade painted text only while the installed snapshot is current.
    public func presentAuthorship(_ ranges: [Range<Int>], in snapshot: RustEditorSnapshot) {
        guard snapshot.matches(document.snapshot()) else { return }
        if let current = authoredRanges, current.source.matches(snapshot), current.ranges == ranges { return }
        if authoredRanges == nil && ranges.isEmpty { return }
        authoredRanges = ranges.isEmpty ? nil : (snapshot, ranges)
        needsDisplay = true
    }

    private var foreground: (styles: EditorStyleIndex, palette: [NSColor])?
    private var occurrences: (source: RustEditorSnapshot, marks: [(NSRange, Bool)])?
    private var diagnosticMarks: (source: RustEditorSnapshot, marks: [(NSRange, Int)])?

    public func presentOccurrences(_ marks: [(NSRange, Bool)], in source: RustEditorSnapshot) {
        guard source.matches(document.snapshot()) else { return }
        occurrences = marks.isEmpty ? nil : (source, marks)
        needsDisplay = true
    }

    public func presentDiagnosticMarks(_ marks: [(NSRange, Int)], in source: RustEditorSnapshot) {
        guard source.matches(document.snapshot()) else { return }
        let mapped = marks.filter { range, _ in
            range.location >= 0 && range.location < source.length &&
                range.length > 0 && range.length <= source.length - range.location
        }
        diagnosticMarks = mapped.isEmpty ? nil : (source, mapped)
        needsDisplay = true
    }
    private var blockViews: [String: NSView] = [:]
    private var inlineSizes: [String: CGSize] = [:]
    private var inlineMounts: [String: UUID] = [:]
    private var installingPresentation = false
    private var anchor = 0
    private var caret = 0
    private var insertionIndicator: EditorInsertionIndicator?
    private var insertionUpdatePending = false
    private var accessibilityUpdatePending = false
    private var accessibilityValueChanged = false
    private var lastAccessibilitySelection: NSRange?
    private var composition: MarkedComposition?
    private var compositionLayout: CompositionLayout?
    private var longLineWindow: (line: Int, start: Int, shift: CGFloat)?
    private var horizontalExtent: CGFloat = 0
    private var widestHorizontalLine: Int?
    private var horizontalMeasurements: [Int: HorizontalMetrics] = [:]
    private var horizontalRequest: HorizontalRequest?
    private var horizontalTask: Task<Void, Never>?
    private var lastHorizontalOrigin: CGFloat = 0
    private var lastVerticalOrigin: CGFloat = -1
    private var cursorViewport = NSRect.null
    private var verticalPosition: (x: CGFloat?, fragment: Int?)?
    public var isEditable = true { didSet { if oldValue != isEditable { refreshEditingAppearance() } } }
    public var permitsEdit: (() -> Bool)? { didSet { refreshEditingAppearance() } }
    package var privatePasteboard: NSPasteboard?
    public var didEdit: ((RustEditorSnapshot, NSRange) -> Void)?
    /// Offer keyboard input before it edits source. A nil value is Backspace.
    /// Paste, drop and marked-text commit keep their existing input paths.
    public var handleTypedSourceInput: ((String?) -> Bool)?
    public var handleSourceInput: ((Range<Int>, String, Int?) -> Bool)?
    public var handleInputCommand: ((Selector) -> Bool)?
    public var followSourceLink: ((NSRange) -> Bool)?
    #if HICKORY_EDITOR_COLLABORATION
    public var didProduceUpdate: ((Data) -> Void)?
    public var didApplyRemote: ((RustEditorSnapshot, NSRange) -> Void)?
    fileprivate var roomAllowsEditing = true { didSet { if oldValue != roomAllowsEditing { refreshEditingAppearance() } } }
    fileprivate var roomSelectionChanged: (() -> Void)?
    fileprivate var activeSourceCaret: Int { caret }
    private var peerCarets: [UInt32: Data] = [:]
    #endif
    public var didSelect: ((NSRange) -> Void)?
    public var didRevealProjectedSource: (() -> Void)?
    public var documentUndoManager: UndoManager?

    init(document: RustEditorDocument, font: NSFont, minimumLineHeight: CGFloat = 0) {
        self.document = document
        self.font = font
        self.minimumLineHeight = minimumLineHeight
        horizontalFont = Self.horizontalMetrics(for: font)
        (rowHeight, baseline) = Self.verticalMetrics(for: font, minimumLineHeight: minimumLineHeight)
        super.init(frame: .zero)
        registerForDraggedTypes([.string])
    }

    private static func verticalMetrics(for font: NSFont, minimumLineHeight: CGFloat) -> (CGFloat, CGFloat) {
        let layout = NSLayoutManager()
        let nativeHeight = layout.defaultLineHeight(for: font)
        let height = max(nativeHeight, minimumLineHeight)
        return (height, layout.defaultBaselineOffset(for: font) + (height - nativeHeight) / 2)
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) { fatalError("Use init(document:font:)") }


    public override var isFlipped: Bool { true }
    public override var isOpaque: Bool { true }
    public override var acceptsFirstResponder: Bool { true }
    public override var undoManager: UndoManager? { documentUndoManager ?? window?.undoManager }

    /// A live replica tracks source edits by transaction rather than absolute ranges.
    public var usesReplicaUndo: Bool {
        #if HICKORY_EDITOR_COLLABORATION
        document.replica?.usesLocalHistory == true
        #else
        false
        #endif
    }

    public var sourceSelection: NSRange {
        NSRange(location: min(anchor, caret), length: abs(caret - anchor))
    }

    public func setCaret(_ offset: Int) {
        guard document.snapshot().line(at: offset) != nil else { return }
        select(offset)
    }

    @discardableResult
    public func setSelection(_ range: NSRange, reveal: Bool = true) -> Bool {
        let snapshot = document.snapshot()
        guard range.location >= 0, range.location <= snapshot.length,
              range.length >= 0, range.length <= snapshot.length - range.location,
              snapshot.line(at: range.location) != nil, snapshot.line(at: NSMaxRange(range)) != nil else { return false }
        discardComposition()
        updateSelection(range, in: snapshot)
        if reveal { revealCaret() }
        updateBlockViews()
        needsDisplay = true
        scheduleAccessibilityUpdate()
        didSelect?(sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        roomSelectionChanged?()
        #endif
        return true
    }

    public func visibleSourceRows() -> [(line: Int, y: CGFloat, height: CGFloat)] {
        let viewport = visibleRect
        guard !viewport.isEmpty else { return [] }
        if wrapLayout != nil || presentation != nil {
            var rows: [(Int, CGFloat, CGFloat)] = []
            visitDisplayRows(in: viewport) { row, top, height in rows.append((row.first_line, top - viewport.minY, height)) }
            return rows
        }
        let start = max(0, Int(floor(viewport.minY / rowHeight)))
        let end = min(document.snapshot().lineCount, Int(ceil(viewport.maxY / rowHeight)))
        guard start < end else { return [] }
        return (start..<end).map { ($0, CGFloat($0) * rowHeight - viewport.minY, rowHeight) }
    }

    public func scroll(toLine line: Int) -> Bool {
        guard let source = document.snapshot().line(line) else { return false }
        func lineTop() -> CGFloat {
            displayRow(line: line).map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
        }
        if wrapsSourceLines, let scroll = enclosingScrollView {
            let clip = scroll.contentView
            func positionTarget() {
                let target = lineTop() + continuationOffset(line: line, caret: source.lowerBound)
                let y = min(target, max(0, frame.height - clip.bounds.height))
                guard y != clip.bounds.origin.y else { return }
                clip.scroll(to: NSPoint(x: clip.bounds.origin.x, y: y))
                scroll.reflectScrolledClipView(clip)
            }
            // The provisional clamp near the end of the document can land
            // before rows that grow when wrapped. Resolve the same authored
            // target again once the destination viewport has measurements.
            positionTarget()
            refreshWrap()
            positionTarget()
            return true
        }
        scrollToVisible(NSRect(x: visibleRect.minX, y: lineTop(), width: 1, height: rowHeight))
        return true
    }

    /// Adopt an authoritative workspace revision while keeping this view mounted.
    public func synchronize(source: String, selection: NSRange) {
        let base = document.snapshot()
        guard document.synchronize(source, in: base) else { return }
        didSynchronize(selection: selection)
    }

    public func synchronize(source: RustEditorSnapshot, selection: NSRange) {
        let base = document.snapshot()
        guard document.synchronize(source, in: base) else { return }
        didSynchronize(selection: selection)
    }

    private func didSynchronize(selection: NSRange) {
        discardComposition()
        undoManager?.removeAllActions(withTarget: self)
        presentation = nil
        foreground = nil
        updateSelection(selection, in: document.snapshot())
        longLineWindow = nil
        horizontalExtent = 0
        refreshLongLineWindow(source: document.snapshot())
        resizeDocument()
        scheduleAccessibilityUpdate(textChanged: true)
    }

    #if HICKORY_EDITOR_COLLABORATION
    /// Merge remote history on the UI thread without treating it as local input.
    @discardableResult
    public func applyRemote(_ update: Data) -> Bool {
        guard let replica = document.replica else { return false }
        // During admission, accumulate the server replica independently of
        // the mounted read-only preview. The handshake decides the handoff.
        if document.hasSavedPreview { return replica.merge(update) >= 0 }
        let result = applyReplicaChange(replica, mutate: { replica.merge(update) })
        if result > 0 { didApplyRemote?(document.snapshot(), sourceSelection) }
        return result >= 0
    }

    // Both peer updates and local history replay need the same relative
    // selection and viewport anchors before Yrs changes the visible snapshot.
    private func applyReplicaChange(_ replica: RustEditorReplica, mutate: () -> Int32) -> Int32 {
        let base = document.snapshot(), previousAnchor = anchor, previousCaret = caret
        let anchorPosition = base.length == 0 ? nil : replica.relativePosition(in: base, offset: anchor, rightAffinity: anchor <= caret)
        let caretPosition = anchor == caret ? anchorPosition : replica.relativePosition(in: base, offset: caret, rightAffinity: caret < anchor)
        let scroll = enclosingScrollView
        let origin = scroll?.contentView.bounds.origin ?? .zero
        let projected = displayRow(y: origin.y)
        let first = projected?.first_line ?? Int(floor(origin.y / rowHeight))
        let firstY = projected.map { EditorPresentation.points($0.top) } ?? CGFloat(first) * rowHeight
        let viewportPosition = base.length == 0 ? nil : base.line(first).flatMap { replica.relativePosition(in: base, offset: $0.lowerBound) }
        let result = mutate()
        guard result > 0 else {
            if result == 0 { needsDisplay = true } // A previously unknown anchor may resolve now.
            return result
        }
        discardComposition()
        let current = document.snapshot()
        verticalPosition = nil
        anchor = boundary(current, min(current.length, anchorPosition.flatMap(replica.resolve) ?? previousAnchor), movingBack: true)
        caret = boundary(current, min(current.length, caretPosition.flatMap(replica.resolve) ?? previousCaret), movingBack: true)
        // A replica that opted out of Yrs history still has absolute AppKit
        // records. Intervening changes can move those ranges.
        if !replica.usesLocalHistory { undoManager?.removeAllActions(withTarget: self) }
        presentation = nil
        foreground = nil
        longLineWindow = nil
        refreshLongLineWindow(source: current)
        resizeDocument()
        if let scroll, let offset = viewportPosition.flatMap(replica.resolve), let line = current.line(at: offset) {
            let clip = scroll.contentView
            let row = displayRow(line: line)
            let top = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
            let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
            let y = top + min(max(0, origin.y - firstY), max(0, height - 1))
            clip.scroll(to: NSPoint(x: origin.x, y: min(y, max(0, frame.height - clip.bounds.height))))
            scroll.reflectScrolledClipView(clip)
        }
        scheduleAccessibilityUpdate(textChanged: true)
        return result
    }

    public func setPeerCaret(clientID: UInt32, relativePosition: Data?) {
        guard let replica = document.replica, replica.clientID != clientID else { return }
        peerCarets[clientID] = relativePosition
        needsDisplay = true
    }

    public func peerCaretOffset(clientID: UInt32) -> Int? {
        guard let replica = document.replica, let position = peerCarets[clientID] else { return nil }
        return replica.resolve(position)
    }
    #endif

    private func updateSelection(_ selection: NSRange, in snapshot: RustEditorSnapshot) {
        verticalPosition = nil
        let start = min(max(0, selection.location), snapshot.length)
        let end = start + min(max(0, selection.length), snapshot.length - start)
        anchor = boundary(snapshot, start, movingBack: true)
        caret = boundary(snapshot, end, movingBack: true)
    }

    @discardableResult
    public func present(source: RustEditorSnapshot, blocks: [EditorBlock], styles: [EditorSpan],
                        inlineViews: [EditorInlineView] = [], codeLines: IndexSet = [],
                        proseParagraphs: [Range<Int>] = []) -> Bool {
        let spans = styles.enumerated().map { EditorStyleIndex.Span(range: $0.element.range, paletteIndex: $0.offset) }
        guard let indexed = EditorStyleIndex(source: source, spans: spans) else { return false }
        return present(blocks: blocks, styles: indexed, palette: styles.map(\.attributes), inlineViews: inlineViews,
                       codeLines: codeLines, proseParagraphs: proseParagraphs)
    }

    @discardableResult
    public func present(blocks: [EditorBlock], styles: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]],
                        inlineViews: [EditorInlineView] = [], codeLines: IndexSet = [],
                        proseParagraphs: [Range<Int>] = []) -> Bool {
        guard styles.source.matches(document.snapshot()),
              let prose = EditorProseIndex(source: styles.source, paragraphs: proseParagraphs) else { return false }
        return present(blocks: blocks, styles: styles, palette: palette, inlineViews: inlineViews,
                       codeLines: codeLines, proseIndex: prose)
    }

    @discardableResult
    public func present(blocks: [EditorBlock], styles: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]],
                        inlineViews: [EditorInlineView] = [], codeLines: IndexSet = [],
                        proseIndex: EditorProseIndex) -> Bool {
        guard styles.source.matches(proseIndex.source), styles.source.matches(document.snapshot()),
              let prepared = EditorPresentation(rowHeight: rowHeight, blocks: blocks, styles: styles,
                                                palette: palette, inlineViews: inlineViews, codeLines: codeLines,
                                                proseIndex: proseIndex),
              let line = styles.source.line(at: caret),
              prepared.row(forLine: line)?.is_block == 0 else { return false }
        installPresentation(prepared, source: styles.source)
        return true
    }

    /// Replace measured appearance on the mounted view, retaining its source and history.
    public func setSourceFont(_ value: NSFont, palette: [[NSAttributedString.Key: Any]]) {
        let (height, _) = Self.verticalMetrics(for: value, minimumLineHeight: minimumLineHeight)
        let updated = presentation?.restyled(rowHeight: height, palette: palette)
        guard presentation == nil || updated != nil else { return }
        guard font != value || updated != nil else { return }
        installPresentation(updated, source: document.snapshot(), font: value)
    }

    private func installPresentation(_ prepared: EditorPresentation?, source: RustEditorSnapshot, font newFont: NSFont? = nil) {
        let scroll = enclosingScrollView
        let origin = scroll?.contentView.bounds.origin ?? .zero
        let previous = displayRow(y: origin.y)
        let firstLine = previous?.first_line ?? Int(floor(origin.y / rowHeight))
        let previousTop = previous.map { EditorPresentation.points($0.top) } ?? CGFloat(firstLine) * rowHeight
        let displacement = max(0, origin.y - previousTop)
        let wasWrapped = wrappedLines[firstLine] != nil
        let anchor = wrappedLines[firstLine].map { fragments in
            fragments[min(fragments.count - 1, Int(displacement / rowHeight))].source.lowerBound
        } ?? source.line(firstLine)?.lowerBound
        let previousRowHeight = rowHeight
        installingPresentation = true
        defer {
            installingPresentation = false
            updateBlockViews()
        }
        if let newFont, newFont != font {
            font = newFont
            (rowHeight, baseline) = Self.verticalMetrics(for: font, minimumLineHeight: minimumLineHeight)
            horizontalFont = Self.horizontalMetrics(for: font)
            cancelHorizontalMeasurements()
            horizontalExtent = 0
            widestHorizontalLine = nil
            longLineWindow = nil
            compositionLayout = nil
        }
        presentation = prepared
        resizeDocument()
        if let scroll, let anchor, let line = source.line(at: anchor) {
            let clip = scroll.contentView
            let row = displayRow(line: line)
            let rowTop = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
            let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
            let within = wasWrapped || wrappedLines[wrapOwner(line)] != nil
                ? displacement.truncatingRemainder(dividingBy: previousRowHeight) : displacement
            let offset = min(continuationOffset(line: line, caret: anchor) + within, max(0, height - 1))
            let maximum = max(0, frame.height - clip.bounds.height)
            clip.scroll(to: NSPoint(x: origin.x, y: min(rowTop + offset, maximum)))
            scroll.reflectScrolledClipView(clip)
        }
        needsDisplay = true
    }

    /// A reconciled projection may reuse the current mounted attachment,
    /// after its host checks the content against the new parse.
    public func mountedBlock(at line: Int) -> (id: String, view: NSView)? {
        guard let presentation, let row = presentation.row(forLine: line), row.is_block == 1,
              row.first_line == line, let id = presentation.blocks[row.block_index].viewID,
              let view = blockViews[id] else { return nil }
        return (id, view)
    }

    public func mountedInline(line: Int, range: Range<Int>) -> (id: String, view: NSView)? {
        guard let id = presentation?.inlineViews[line]?.first(where: { $0.range == range })?.id,
              let view = blockViews[id] else { return nil }
        return (id, view)
    }

    /// Install colors for an exact source snapshot without changing row layout.
    @discardableResult
    public func presentForeground(_ styles: EditorStyleIndex?, palette: [NSColor] = []) -> Bool {
        if let styles {
            guard styles.source.matches(document.snapshot()), styles.lastPaletteIndex < palette.count else { return false }
            foreground = (styles, palette)
        } else {
            foreground = nil
        }
        needsDisplay = true
        return true
    }

    public override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        let notifications = NotificationCenter.default
        notifications.removeObserver(self, name: NSWindow.didBecomeKeyNotification, object: nil)
        notifications.removeObserver(self, name: NSWindow.didResignKeyNotification, object: nil)
        if let window {
            _ = Self.shortcutMonitor
            for name in [NSWindow.didBecomeKeyNotification, NSWindow.didResignKeyNotification] {
                notifications.addObserver(self, selector: #selector(insertionFocusChanged(_:)), name: name, object: window)
            }
        } else {
            largeCodeScopeRequest?.task.cancel()
            largeCodeScopeRequest = nil
        }
        updateBlockViews()
    }

    @objc func updateBlockViews() {
        guard !installingPresentation else { return }
        var cursorChanged = false
        defer {
            if cursorChanged { window?.invalidateCursorRects(for: self) }
            scheduleInsertionIndicator()
            if composition != nil { inputContext?.invalidateCharacterCoordinates() }
        }
        refreshWrap()
        refreshCompositionLayout()
        let viewport = visibleRect
        if cursorViewport != viewport {
            cursorViewport = viewport
            cursorChanged = true
        }
        if lastHorizontalOrigin != viewport.minX {
            lastHorizontalOrigin = viewport.minX
            needsDisplay = true
        }
        if lastVerticalOrigin != viewport.minY {
            lastVerticalOrigin = viewport.minY
            if refreshHorizontalExtent() { resizeDocument() }
        }
        guard let presentation, window != nil else {
            if !blockViews.isEmpty { cursorChanged = true }
            for view in blockViews.values { view.removeFromSuperview() }
            blockViews.removeAll()
            inlineSizes.removeAll()
            inlineMounts.removeAll()
            return
        }
        let snapshot = document.snapshot()
        var visible: [String: (frame: NSRect, make: @MainActor () -> NSView?, ready: Bool)] = [:]
        func collectInline(line index: Int, y: CGFloat, source: RustEditorSnapshot, fragment: WrappedFragment? = nil) {
            if fragment == nil {
                let sourceLines = composition.flatMap { source === $0.preview ? $0.sourceLines(forPreviewLine: index) : nil } ?? [index]
                guard sourceLines.contains(where: { presentation.inlineViews[$0] != nil }) else { return }
            }
            guard let line = shapeText(index, source: source, presentation: presentation, fragment: fragment?.source) else { return }
            for (attachment, rect) in line.inlineFrames {
                let frame = rect.offsetBy(dx: line.xOrigin + (fragment?.indent ?? 0), dy: y)
                guard frame.intersects(visibleRect) else { continue }
                visible[attachment.id] = (frame, { [weak self] in
                    let mount = UUID()
                    self?.inlineMounts[attachment.id] = mount
                    return attachment.makeView { size in
                        Task { @MainActor [weak self] in self?.measureInlineView(attachment.id, mount: mount, size: size) }
                    }
                }, inlineSizes[attachment.id] != nil)
            }
        }
        visitDisplayRows(in: visibleRect) { row, y, height in
            if let layout = compositionLayout, row.first_line == layout.sourceLines.lowerBound {
                layout.visitPreviewRows(in: viewport) { line, top in
                    if layout.foldedParagraph?.lowerBound == line, let fragments = layout.fragments[line] {
                        visitWrappedFragments(fragments, top: top, in: viewport) { fragment, y in
                            collectInline(line: line, y: y, source: layout.preview, fragment: fragment)
                        }
                    } else {
                        collectInline(line: line, y: top, source: layout.preview)
                    }
                }
            } else if let rich = presentation.row(forLine: row.first_line), rich.is_block == 1 {
                let block = presentation.blocks[rich.block_index]
                if let id = block.viewID {
                    visible[id] = (NSRect(x: visibleRect.minX + lineInset, y: y, width: blockViewportWidth, height: height), { block.makeView?() }, true)
                }
            } else if let fragments = wrappedLines[row.first_line] {
                let end = wrappedParagraphEnds[row.first_line] ?? row.end_line
                guard (row.first_line..<end).contains(where: { presentation.inlineViews[$0] != nil }) else { return }
                visitWrappedFragments(fragments, top: y, in: viewport) { fragment, top in
                    collectInline(line: row.first_line, y: top, source: snapshot, fragment: fragment)
                }
            } else {
                collectInline(line: row.first_line, y: y, source: snapshot)
            }
        }
        for id in Array(blockViews.keys) where visible[id] == nil {
            blockViews.removeValue(forKey: id)?.removeFromSuperview()
            cursorChanged = true
            if !presentation.paragraphInlineIDs.contains(id) { inlineSizes.removeValue(forKey: id) }
            inlineMounts.removeValue(forKey: id)
        }
        for (id, item) in visible {
            guard let view = blockViews[id] ?? item.make() else { continue }
            if view.frame != item.frame {
                view.frame = item.frame
                cursorChanged = true
            }
            let alpha: CGFloat = item.ready ? 1 : 0
            if view.alphaValue != alpha {
                view.alphaValue = alpha
                cursorChanged = true
            }
            if view.superview !== self {
                blockViews[id] = view
                addSubview(view)
                cursorChanged = true
            }
        }
    }

    private func measureInlineView(_ id: String, mount: UUID, size: CGSize) {
        guard inlineMounts[id] == mount, let presentation, presentation.matches(document.snapshot()),
              let attachment = presentation.inlineViews.values.lazy.flatMap({ $0 }).first(where: { $0.id == id }),
              size.width.isFinite, size.height.isFinite, size.width > 0, size.height > 0 else { return }
        let width = ceil(size.width * min(1, rowHeight / size.height))
        let measured = CGSize(width: max(1, width), height: min(rowHeight, size.height))
        guard inlineSizes[id] != measured else { return }
        inlineSizes[id] = measured
        if let lines = presentation.paragraph(at: attachment.line) { dirtyParagraphs.insert(lines.lowerBound) }
        if compositionLayout?.foldedParagraph?.contains(attachment.line) == true {
            compositionLayout = nil
            resizeDocument()
        }
        needsDisplay = true
        updateBlockViews()
    }

    @objc func resizeDocument() {
        refreshWrap()
        refreshCompositionLayout()
        _ = refreshHorizontalExtent()
        let viewport = enclosingScrollView?.contentSize ?? .zero
        let height = wrapLayout.map { EditorPresentation.points($0.height) }
            ?? presentation?.height ?? CGFloat(inputSnapshot.lineCount) * rowHeight
        let width = wrapsSourceLines ? viewport.width : max(viewport.width, horizontalExtent)
        let contentHeight = max(viewport.height, height + (compositionLayout?.heightDelta ?? 0))
        let shrink = frame.height - contentHeight
        // Keep one row of slack during a small marked-text shrink when the
        // difference is subpixel at scrollbar scale. The draft still has its
        // exact input geometry. Commit and cancellation restore the full size.
        let keepHeight = composition != nil && !wrapsSourceLines && width == frame.width
            && shrink > 0 && shrink <= rowHeight
            && shrink * viewport.height * (window?.backingScaleFactor ?? 1) < contentHeight
        let size = NSSize(width: width, height: keepHeight ? frame.height : contentHeight)
        if let scroll = enclosingScrollView, scroll.hasHorizontalScroller != (width > viewport.width) {
            scroll.hasHorizontalScroller = width > viewport.width
        }
        if frame.size != size {
            setFrameSize(size)
            updateBlockViews()
        }
        if let scroll = enclosingScrollView {
            let clip = scroll.contentView
            let origin = clip.bounds.origin
            let maximum = max(0, frame.width - clip.bounds.width)
            let x = min(maximum, max(0, origin.x))
            if origin.x != x {
                clip.scroll(to: NSPoint(x: x, y: origin.y))
                scroll.reflectScrolledClipView(clip)
            }
        }
        needsDisplay = true
        scheduleInsertionIndicator()
    }

    @discardableResult private func refreshHorizontalExtent() -> Bool {
        guard !wrapsSourceLines, let scroll = enclosingScrollView, scroll.contentSize.width > 0 else {
            cancelHorizontalMeasurements()
            return false
        }
        let source = document.snapshot()
        let top = scroll.contentView.bounds.minY
        let first = displayRow(y: top)?.first_line ?? max(0, Int(top / rowHeight))
        let count = min(64, Int(scroll.contentSize.height / rowHeight) + 2)
        let last = min(source.lineCount, first + count)
        let previous = horizontalExtent
        if first < last {
            prepareHorizontalMeasurements(in: source, lines: first..<last, minimum: max(8, Int(viewportWidth / (2 * font.pointSize))))
            for line in first..<last where presentation?.row(forLine: line)?.is_block != 1 {
                reserveHorizontalSpace(for: line, in: source)
            }
        }
        return previous != horizontalExtent
    }

    private func reserveHorizontalSpace(for line: Int, in source: RustEditorSnapshot) {
        guard let range = source.line(line) else { return }
        let width: CGFloat
        if let measured = horizontalMetrics(for: line, source: source) { width = measured.width }
        else { width = CGFloat(contentEnd(of: range, in: source) - range.lowerBound) * columnAdvance }
        if width + 2 * lineInset > horizontalExtent {
            horizontalExtent = width + 2 * lineInset
            widestHorizontalLine = line
        }
    }

    private func contentEnd(of line: Range<Int>, in source: RustEditorSnapshot) -> Int {
        let start = boundary(source, max(line.lowerBound, line.upperBound - 2), movingBack: true)
        let ending = source.string(in: start..<line.upperBound)
        let terminator = ending?.last.flatMap { $0.isNewline ? String($0).utf16.count : nil } ?? 0
        return line.upperBound - terminator
    }

    private func displayRow(line: Int) -> HickEditorLayoutRow? {
        sourceLayoutRow(line: line).map(adjustedForComposition)
    }

    private func sourceLayoutRow(line: Int) -> HickEditorLayoutRow? {
        guard let wrapLayout else { return presentation?.row(forLine: line) }
        return wrapLayout.row(line: line)
    }

    private func displayRow(y: CGFloat) -> HickEditorLayoutRow? {
        guard let draft = compositionLayout, y >= draft.top else { return sourceLayoutRow(y: y) }
        if y < draft.bottom { return draft.displayedRow }
        return sourceLayoutRow(y: y - draft.heightDelta).map(adjustedForComposition)
    }

    private func sourceLayoutRow(y: CGFloat) -> HickEditorLayoutRow? {
        guard let wrapLayout else { return presentation?.row(at: y) }
        return EditorPresentation.units(y).flatMap { wrapLayout.row(y: $0) }
    }

    private func visitDisplayRows(in rect: NSRect, body: (HickEditorLayoutRow, CGFloat, CGFloat) -> Void) {
        if wrapLayout == nil && compositionLayout == nil { presentation?.visitRows(in: rect, body); return }
        var y = max(0, rect.minY)
        while y < rect.maxY, let row = displayRow(y: y) {
            let top = EditorPresentation.points(row.top), height = EditorPresentation.points(row.height)
            body(row, top, height)
            y = top + height
        }
    }

    // A single authored row can fill many viewports after wrapping.
    // Derive its intersecting fragment indexes from the same row height
    // used for drawing and hit testing.
    private func visitWrappedFragments(_ fragments: [WrappedFragment], top: CGFloat, in rect: NSRect,
                                       _ visit: (WrappedFragment, CGFloat) -> Void) {
        let first = max(0, Int(floor((rect.minY - top) / rowHeight)))
        let end = min(fragments.count, Int(ceil((rect.maxY - top) / rowHeight)))
        guard first < end else { return }
        for index in first..<end {
            visit(fragments[index], top + CGFloat(index) * rowHeight)
        }
    }

    private func refreshWrap(invalidating: Bool = false) {
        guard !refreshingWrap else { return }
        let width = max(0, (enclosingScrollView?.contentSize.width ?? 0) - 2 * lineInset)
        guard wrapsSourceLines && width >= 1 || wrapLayout != nil else { return }
        refreshingWrap = true
        defer { refreshingWrap = false }
        let snapshot = document.snapshot()
        if let provisionalProse, !provisionalProse.source.matches(snapshot) { self.provisionalProse = nil }
        let clip = enclosingScrollView?.contentView
        let origin = clip?.bounds.origin ?? .zero
        let known = displayRow(y: origin.y)
        let first = min(snapshot.lineCount - 1, known?.first_line ?? Int(max(0, origin.y) / rowHeight))
        let firstY = known.map { EditorPresentation.points($0.top) } ?? CGFloat(first) * rowHeight
        let displacement = max(0, origin.y - firstY)
        let fallbackCaretLine = longLineWindow.flatMap { window -> Int? in
            guard window.line == snapshot.line(at: caret), wrappedLines[window.line] == nil,
                  let row = displayRow(line: window.line), let bounds = clip?.bounds else { return nil }
            let top = EditorPresentation.points(row.top)
            return top < bounds.maxY && top + rowHeight > bounds.minY ? window.line : nil
        }
        let oldFragment = wrappedLines[first].map { fragments in
            fragments[min(fragments.count - 1, Int(displacement / rowHeight))].source.lowerBound
        }
        // Width changes retire visual rows. Source and presentation changes
        // retire the mounted measurements. The worker can validate a recent
        // whole-line measurement against the new inputs before reusing it.
        let sourceChanged = wrapLayout.map { !$0.matches(snapshot) } ?? false
        let inputsChanged = invalidating || sourceChanged
        if sourceChanged || !wrapsSourceLines { resetLargeCodeScope() }
        let contextChanged = composition == nil && codeScopeNeedsLayout
        if contextChanged {
            codeScopeNeedsLayout = false
            recentLargeWraps.removeAll()
        }
        if inputsChanged || !wrapsSourceLines || width < 1 {
            wrapMeasurements.removeAll()
            longWrapGeometry.removeAll()
            recentLargeWraps.removeAll()
            wrapMeasurementUnits = 0
        }
        let clear = inputsChanged || contextChanged || width != wrapWidth
        if clear || !wrapsSourceLines {
            if sourceChanged || !wrapsSourceLines {
                longWrapAnchor = nil
            } else if longWrapRows[first] != nil, let rows = wrappedLines[first], let oldFragment {
                let visibleCaret = snapshot.line(at: caret) == first
                    && WrappedFragment.index(at: caret, in: rows).map { index in
                        let y = CGFloat(index) * rowHeight
                        return y + rowHeight > displacement && y < displacement + (clip?.bounds.height ?? 0)
                    } == true
                longWrapAnchor = (first, oldFragment, visibleCaret ? caret : nil)
            }
            longWrapRequest?.task.cancel()
            longWrapRequest = nil
            longWrapRows.removeAll()
            installedLongWrap.removeAll()
            verticalPosition = verticalPosition.map { ($0.x, nil) }
            measuredLines.removeAll(); measuredParagraphs.removeAll()
            wrappedLines.removeAll(); wrappedParagraphEnds.removeAll()
            paragraphReveals.removeAll(); dirtyParagraphs.removeAll()
            wrapLayout = nil
            if let pending = longWrapAnchor, pending.line == first {
                longLineWindow = (first, pending.offset, 0)
                if pending.visibleCaret != nil { refreshLongLineWindow(source: snapshot) }
            }
        }
        if longWrapAnchor?.line != first { longWrapAnchor = nil }
        guard wrapsSourceLines, width >= 1, let height = EditorPresentation.units(rowHeight) else {
            if clear || !wrapsSourceLines { resizeDocument() }
            return
        }
        wrapWidth = width
        let start = max(0, first - 8)
        let viewportHeight = clip?.bounds.height ?? 0
        let forward = viewportHeight + 16 * rowHeight
        let budget = max(1, Int(ceil(viewportHeight / rowHeight))) * 2 + 48
        var changed = false
        let layout: MeasuredWrapLayout
        if let existing = wrapLayout {
            layout = existing
        } else {
            guard let fresh = MeasuredWrapLayout(source: snapshot, lineHeight: height) else { return }
            for block in presentation?.blocks ?? [] {
                guard let units = EditorPresentation.units(block.height), fresh.set(block.lines, height: units) else { return }
            }
            layout = fresh
            changed = true
        }
        var retainedLines: Set<Int> = []
        var retainedParagraphs: Set<Int> = []
        var pendingLongRows: [LongWrapInput] = []
        var precedingLongRows: [(line: Int, units: Int)] = []
        var retainedLongUnits = 0
        var materialized = false
        var visibleCodeRegion: CodeWrapRegion?
        let selection = sourceSelection
        func install(_ rows: [WrappedFragment], for lines: Range<Int>) -> Bool {
            let measuredHeight = height * UInt64(rows.count)
            if let existing = layout.row(line: lines.lowerBound), existing.is_block == 1,
               existing.first_line == lines.lowerBound, existing.end_line == lines.upperBound,
               existing.height == measuredHeight {
                return true
            }
            guard layout.set(lines, height: measuredHeight) else { return false }
            changed = true
            return true
        }
        var line = start
        while retainedLines.count + retainedParagraphs.count < budget,
              let row = layout.row(line: line), let originRow = layout.row(line: first) {
            let anchored = EditorPresentation.points(originRow.top)
                + min(displacement, max(0, EditorPresentation.points(originRow.height) - 1))
            if line > first, EditorPresentation.points(row.top) >= anchored + forward { break }
            if let rich = presentation?.row(forLine: line), rich.is_block == 1 {
                line = rich.end_line
                continue
            }
            let sourceRange = snapshot.line(line)
            if visibleCodeRegion == nil, line >= first, EditorPresentation.points(row.top) < anchored + viewportHeight,
               let region = presentation?.codeWrapRegion(at: line, source: snapshot), region.lines.count > 1,
               region.source.count > CodeWrapRegion.immediateUnitLimit {
                visibleCodeRegion = region
            }
            let isLong = (sourceRange?.count ?? 0) > EditorProseIndex.wrapUnitLimit
            if let lines = wrapParagraph(at: line), lines.count > 1 || !isLong {
                let owner = lines.lowerBound
                if retainedParagraphs.insert(owner).inserted {
                    let views = lines.flatMap { presentation?.inlineViews[$0] ?? [] }
                    let revealed = Set(views.filter { Self.revealsInline($0, selection: selection) }.map(\.id))
                    let firstMeasure = measuredParagraphs.insert(owner).inserted
                    let dirty = dirtyParagraphs.remove(owner) != nil
                    if firstMeasure || dirty || paragraphReveals[owner] != revealed {
                        if !firstMeasure, let caretLine = snapshot.line(at: caret), lines.contains(caretLine) {
                            verticalPosition = verticalPosition.map { ($0.x, nil) }
                        }
                        paragraphReveals[owner] = revealed
                        if let rows = measureParagraph(lines, source: snapshot, width: width, views: views, reuse: true),
                           rows.count > 1 || lines.count > 1 && !rows.isEmpty,
                           install(rows, for: lines) {
                            wrappedLines[owner] = rows
                            wrappedParagraphEnds[owner] = lines.upperBound
                            materialized = true
                        } else if let existing = layout.row(line: owner), existing.is_block == 1,
                                  existing.first_line == owner, existing.end_line == lines.upperBound, layout.remove(owner) {
                            wrappedParagraphEnds.removeValue(forKey: owner)
                            wrappedLines.removeValue(forKey: owner)
                            measuredLines.subtract(lines)
                            changed = true
                        }
                    }
                }
                if wrappedParagraphEnds[owner] != nil {
                    line = lines.upperBound
                    continue
                }
            }
            retainedLines.insert(line)
            let firstMeasure = measuredLines.insert(line).inserted
            if let range = sourceRange, isLong {
                if line < first {
                    if longWrapRows[line] != nil { precedingLongRows.append((line, range.count)) }
                } else if let input = longWrapInput(line: line, range: range, selection: selection) {
                    if longWrapRows[line] == nil,
                       let previous = recentLargeWraps.first(where: { $0.width == width && $0.result.input == input }) {
                        longWrapRows[line] = previous.result
                    }
                    let cached = longWrapRows[line]
                    if cached != nil { retainedLongUnits += range.count }
                    if let cached, cached.input == input {
                        if composition == nil, installedLongWrap[line] != cached.request {
                            if cached.fragments.count > 1, install(cached.fragments, for: line..<(line + 1)) {
                                wrappedLines[line] = cached.fragments
                                materialized = true
                                changed = true // Equal-height reflow can still move the source anchor.
                            } else if layout.row(line: line)?.is_block == 1, layout.remove(line) {
                                wrappedLines.removeValue(forKey: line)
                                changed = true
                            }
                            installedLongWrap[line] = cached.request
                        }
                    } else {
                        pendingLongRows.append(input)
                    }
                }
            } else if firstMeasure, presentation?.inlineViews[line] == nil {
                let rows = measureWrap(line: line, source: snapshot, width: width, reuse: true)
                if rows.count > 1, install(rows, for: line..<(line + 1)) {
                    wrappedLines[line] = rows
                    materialized = true
                }
            }
            line += 1
        }
        let expiredLines = measuredLines.subtracting(retainedLines)
        for line in expiredLines {
            longWrapGeometry.removeValue(forKey: line)
            longWrapRows.removeValue(forKey: line)
            installedLongWrap.removeValue(forKey: line)
        }
        if let cachedLine = recentLargeWraps.first?.result.input.line, !retainedLines.contains(cachedLine) {
            recentLargeWraps.removeAll()
        }
        let expiredParagraphs = measuredParagraphs.subtracting(retainedParagraphs)
        measuredLines.subtract(expiredLines)
        measuredParagraphs.subtract(expiredParagraphs)
        for owner in expiredLines.union(expiredParagraphs) where !retainedLines.contains(owner) && !retainedParagraphs.contains(owner) {
            wrappedLines.removeValue(forKey: owner)
        }
        for owner in expiredParagraphs {
            wrappedParagraphEnds.removeValue(forKey: owner)
            paragraphReveals.removeValue(forKey: owner)
        }
        if clear || !expiredLines.isEmpty || !expiredParagraphs.isEmpty {
            for key in wrapMeasurements.keys {
                let retained: Bool
                switch key {
                case let .line(line): retained = retainedLines.contains(line)
                case let .paragraph(line): retained = retainedParagraphs.contains(line)
                }
                if !retained, let measurement = wrapMeasurements.removeValue(forKey: key) {
                    wrapMeasurementUnits -= measurement.sourceUnits
                }
            }
        }
        if clear {
            longWrapGeometry = longWrapGeometry.filter { retainedLines.contains($0.key) }
        }
        dirtyParagraphs.formIntersection(retainedParagraphs)
        var workerBudget = max(Self.longWrapViewportBudget, pendingLongRows.first?.range.count ?? 0)
        var availableLongUnits = Self.largeLineWrapLimit - retainedLongUnits
        let admittedLongRows = pendingLongRows.filter { candidate in
            let newUnits = longWrapRows[candidate.line] == nil ? candidate.range.count : 0
            guard newUnits <= availableLongUnits, candidate.range.count <= workerBudget else { return false }
            availableLongUnits -= newUnits
            workerBudget -= candidate.range.count
            return true
        }
        // Reserve space for the visible rows first. Keep nearby preceding
        // rows with the remaining space so a small reverse scroll stays warm.
        for prior in precedingLongRows.reversed() {
            if prior.units <= availableLongUnits {
                availableLongUnits -= prior.units
            } else {
                longWrapRows.removeValue(forKey: prior.line)
                longWrapGeometry.removeValue(forKey: prior.line)
                installedLongWrap.removeValue(forKey: prior.line)
                wrappedLines.removeValue(forKey: prior.line)
                if recentLargeWraps.first?.result.input.line == prior.line { recentLargeWraps.removeAll() }
            }
        }
        prepareLongWrap(admittedLongRows, source: snapshot, width: width)
        prepareLargeCodeScope(visibleCodeRegion, source: snapshot)
        if materialized { needsDisplay = true }
        guard changed else { return }
        wrapLayout = layout
        resizeDocument()
        if let clip, let row = displayRow(line: first) {
            let top = EditorPresentation.points(row.top), size = EditorPresentation.points(row.height)
            // A scroll jump can land inside a measured block whose fragments
            // were evicted. The retained block height still anchors that hit.
            let translated: CGFloat
            let pendingAnchor = longLineWindow.flatMap { window in
                window.line == first && longWrapRows[first]?.fragments.isEmpty == false ? window.start : nil
            }
            let recovered = longWrapRows[first] != nil ? longWrapAnchor : nil
            if recovered != nil { longWrapAnchor = nil }
            if let oldFragment = oldFragment ?? recovered?.offset ?? pendingAnchor {
                translated = continuationOffset(line: first, caret: oldFragment)
                    + displacement.truncatingRemainder(dividingBy: rowHeight)
            } else if known?.is_block == 1 {
                translated = displacement
            } else if let offset = snapshot.line(first)?.lowerBound {
                translated = continuationOffset(line: first, caret: offset) + displacement
            } else {
                translated = displacement
            }
            var y = top + min(translated, max(0, size - 1))
            let keptCaret = recovered?.visibleCaret ?? (recovered == nil && pendingAnchor != nil ? caret : nil)
            let focusLine = keptCaret == caret ? first : fallbackCaretLine
            if let focusLine, let focusRow = displayRow(line: focusLine),
               let rows = wrappedLines[focusLine], let index = WrappedFragment.index(at: caret, in: rows) {
                // Resizing can put more rows between the old top and a caret
                // that was visible. Shift the anchor only as far as it takes
                // to keep that caret on screen.
                let caretTop = EditorPresentation.points(focusRow.top) + CGFloat(index) * rowHeight
                y = min(caretTop, max(y, caretTop + rowHeight - clip.bounds.height))
            }
            clip.scroll(to: NSPoint(x: origin.x, y: min(y, max(0, frame.height - clip.bounds.height))))
            enclosingScrollView?.reflectScrolledClipView(clip)
        }
    }

    public override func draw(_ dirtyRect: NSRect) {
        let paint = dirtyRect.intersection(visibleRect)
        guard !paint.isEmpty else { return }
        (sourceBackgroundColor ?? NSColor.textBackgroundColor).setFill()
        paint.fill()
        guard let context = NSGraphicsContext.current?.cgContext else { return }
        let snapshot = document.snapshot()
        let carets = peerCaretsByLine(source: snapshot)
        if wrapLayout != nil || presentation != nil {
            func paintLine(_ line: Int, at y: CGFloat, source: RustEditorSnapshot,
                           fragments: [WrappedFragment]?, peers: [(offset: Int, color: NSColor)]) {
                if let fragments {
                    visitWrappedFragments(fragments, top: y, in: paint) { fragment, top in
                        drawText(line, at: top, source: source, context: context, presentation: presentation, peers: peers, fragment: fragment)
                    }
                } else {
                    drawText(line, at: y, source: source, context: context, presentation: presentation, peers: peers)
                }
            }
            visitDisplayRows(in: paint) { row, y, height in
                if let layout = compositionLayout, row.first_line == layout.sourceLines.lowerBound {
                    layout.visitPreviewRows(in: paint) { line, top in
                        paintLine(line, at: top, source: layout.preview, fragments: layout.fragments[line], peers: [])
                    }
                } else if let presentation, presentation.matches(snapshot),
                   let rich = presentation.row(forLine: row.first_line), rich.is_block == 1 {
                    let rect = NSRect(x: visibleRect.minX + lineInset, y: y, width: blockViewportWidth, height: height)
                    NSGraphicsContext.saveGraphicsState()
                    NSBezierPath(rect: rect).addClip()
                    presentation.blocks[rich.block_index].draw?(rect)
                    NSGraphicsContext.restoreGraphicsState()
                } else {
                    let line = row.first_line
                    paintLine(line, at: y, source: snapshot, fragments: wrappedLines[line], peers: carets[line] ?? [])
                }
            }
        } else {
            let displayed = composition?.preview ?? snapshot
            let first = max(0, Int(floor(paint.minY / rowHeight)))
            let end = min(displayed.lineCount, Int(ceil(paint.maxY / rowHeight)))
            guard first < end else { return }
            for index in first..<end {
                drawText(index, at: CGFloat(index) * rowHeight, source: displayed, context: context, presentation: nil,
                         peers: composition == nil ? carets[index] ?? [] : [])
            }
        }
        if let drop = textDrop, let offset = drop.offset, editingAllowed, !isComposingText, drop.source.matches(snapshot),
           let geometry = inputGeometry(NSRange(location: offset, length: 0), source: snapshot),
           geometry.rect.intersects(paint) {
            NSColor.controlAccentColor.setFill()
            NSRect(x: geometry.rect.minX, y: geometry.rect.minY, width: 2, height: geometry.rect.height).fill()
        }
    }

    private func peerCaretsByLine(source: RustEditorSnapshot) -> [Int: [(offset: Int, color: NSColor)]] {
        #if HICKORY_EDITOR_COLLABORATION
        guard let replica = document.replica else { return [:] }
        var rows: [Int: [(offset: Int, color: NSColor)]] = [:]
        for (client, position) in peerCarets {
            guard let offset = replica.resolve(position), let line = source.line(at: offset) else { continue }
            let color = NSColor(hue: CGFloat(client % 360) / 360, saturation: 0.85, brightness: 0.8, alpha: 1)
            rows[wrapOwner(line), default: []].append((offset, color))
        }
        return rows
        #else
        return [:]
        #endif
    }

    private func drawText(
        _ index: Int, at y: CGFloat, source: RustEditorSnapshot,
        context: CGContext, presentation: EditorPresentation?, peers: [(offset: Int, color: NSColor)], fragment: WrappedFragment? = nil
    ) {
        guard let shaped = shapeText(index, source: source, presentation: presentation, fragment: fragment?.source) else { return }
        let xOrigin = shaped.xOrigin + (fragment?.indent ?? 0)
        let line = shaped.line
        if composition == nil, let occurrences, occurrences.source.matches(source) {
            for (range, write) in occurrences.marks where range.location < shaped.sourceStart + shaped.sourceLength &&
                NSMaxRange(range) > shaped.sourceStart {
                let start = shaped.displayOffset(max(range.location - shaped.sourceStart, 0))
                let finish = shaped.displayOffset(min(NSMaxRange(range) - shaped.sourceStart, shaped.sourceLength))
                guard start < finish else { continue }
                let left = CTLineGetOffsetForStringIndex(line, start, nil)
                let right = CTLineGetOffsetForStringIndex(line, finish, nil)
                NSColor.controlAccentColor.withAlphaComponent(write ? 0.28 : 0.15).setFill()
                NSRect(x: xOrigin + min(left, right), y: y, width: abs(right - left), height: rowHeight).fill()
            }
        }
        let selection = composition.map { source === $0.preview ? $0.mark : NSRange(location: 0, length: 0) } ?? sourceSelection
        let start = shaped.displayOffset(max(selection.location - shaped.sourceStart, 0))
        let finish = shaped.displayOffset(min(NSMaxRange(selection) - shaped.sourceStart, shaped.sourceLength))
        if start < finish {
            let left = CTLineGetOffsetForStringIndex(line, start, nil)
            let right = CTLineGetOffsetForStringIndex(line, finish, nil)
            let fill = NSRect(x: xOrigin + min(left, right), y: y, width: abs(right - left), height: rowHeight)
            if composition != nil {
                // Match the stock marked-text tint and the three-point Quartz contour.
                NSColor.systemYellow.withSystemEffect(.disabled).setFill()
                let highlight = NSRect(x: fill.minX, y: fill.minY, width: max(1, fill.width - 1), height: fill.height)
                context.addPath(CGPath(roundedRect: highlight, cornerWidth: 3, cornerHeight: 3, transform: nil))
                context.fillPath()
            } else {
                NSColor.unemphasizedSelectedTextBackgroundColor.setFill()
                backingAlignedRect(fill, options: .alignAllEdgesOutward).fill()
            }
        }
        for (offset, color) in peers {
            let local = offset - shaped.sourceStart
            guard local >= 0, local <= shaped.sourceLength else { continue }
            let x = CTLineGetOffsetForStringIndex(line, shaped.displayOffset(local), nil)
            color.setFill()
            backingAlignedRect(NSRect(x: xOrigin + x, y: y, width: 2, height: rowHeight), options: .alignAllEdgesOutward).fill()
        }
        context.saveGState()
        context.translateBy(x: xOrigin, y: y + baseline)
        context.scaleBy(x: 1, y: -1)
        let previousTextMatrix = context.textMatrix
        context.textMatrix = .identity
        context.textPosition = .zero
        CTLineDraw(line, context)
        context.textMatrix = previousTextMatrix
        context.restoreGState()
        // Draw below the glyphs, independently of foreground and selection colors.
        if composition == nil, let diagnosticMarks, diagnosticMarks.source.matches(source) {
            context.saveGState()
            context.setLineWidth(1)
            context.setLineDash(phase: 0, lengths: [2, 2])
            let underline = y + min(baseline + 2, rowHeight - 1)
            for (range, severity) in diagnosticMarks.marks where range.location < shaped.sourceStart + shaped.sourceLength &&
                NSMaxRange(range) > shaped.sourceStart {
                let first = shaped.displayOffset(max(range.location - shaped.sourceStart, 0))
                let last = shaped.displayOffset(min(NSMaxRange(range) - shaped.sourceStart, shaped.sourceLength))
                guard first < last else { continue }
                let left = CTLineGetOffsetForStringIndex(line, first, nil)
                let right = CTLineGetOffsetForStringIndex(line, last, nil)
                let color: NSColor = severity == 1 ? .systemRed : severity == 2 ? .systemOrange : .secondaryLabelColor
                context.setStrokeColor(color.cgColor)
                context.move(to: CGPoint(x: xOrigin + min(left, right), y: underline))
                context.addLine(to: CGPoint(x: xOrigin + max(left, right), y: underline))
                context.strokePath()
            }
            context.restoreGState()
        }
    }

    private func shapeText(_ index: Int, source: RustEditorSnapshot,
                           presentation: EditorPresentation?, fragment: Range<Int>? = nil,
                           horizontalAnchor: CGFloat? = nil) -> ShapedEditorLine? {
        guard let authored = fragment ?? source.line(index) else { return nil }
        let range: Range<Int>
        let xOrigin: CGFloat
        if fragment == nil, !wrapsSourceLines, authored.count > columnBudget {
            let anchor = horizontalAnchor ?? visibleRect.minX
            let x = max(0, anchor - viewportWidth / 2 - lineInset)
            let checkpoint = horizontalMetrics(for: index, source: source)?.checkpoint { $0.x <= x }
            let column = checkpoint?.offset ?? Int(min(x / columnAdvance, CGFloat(authored.count - 1)))
            let start = boundary(source, authored.lowerBound + column, movingBack: true)
            range = start..<authored.upperBound
            xOrigin = lineInset + (checkpoint?.x ?? CGFloat(start - authored.lowerBound) * columnAdvance)
        } else if fragment == nil, wrappedLines[index] == nil, let current = longLineWindow, current.line == index {
            let start = min(authored.upperBound, max(authored.lowerBound, current.start))
            range = boundary(source, start, movingBack: true)..<authored.upperBound
            xOrigin = lineInset - longLineShift(line: index)
        } else {
            range = authored
            xOrigin = lineInset
        }
        var text = fragment == nil ? source.prefix(of: range, limit: columnBudget) : (source.string(in: range) ?? "")
        if text.last?.isNewline == true { text.removeLast() }
        let attributes: [NSAttributedString.Key: Any] = [.font: font, .foregroundColor: sourceForegroundColor ?? NSColor.textColor]
        let styled = NSMutableAttributedString(string: text, attributes: attributes)
        if !wrapsSourceLines, fragment == nil, text.contains("\t") {
            let style = Self.unwrappedTabStyle(interval: horizontalFont.tabInterval, origin: xOrigin - lineInset,
                                               span: CGFloat(styled.length) * max(2 * font.pointSize, horizontalFont.tabInterval))
            styled.addAttribute(.paragraphStyle, value: style, range: NSRange(location: 0, length: styled.length))
        }
        let draft = composition.flatMap { source === $0.preview ? $0 : nil }
        styleText(styled, start: range.lowerBound, source: source, draft: draft, presentation: presentation)
        let sourceLength = styled.length
        let displayedRange = range.lowerBound..<(range.lowerBound + sourceLength)
        let authoredLines: [Int]
        if let draft, fragment != nil, let first = source.line(at: displayedRange.lowerBound),
           let last = source.line(at: displayedRange.upperBound) {
            authoredLines = (first...last).flatMap { draft.sourceLines(forPreviewLine: $0) }
        } else if let draft {
            authoredLines = draft.sourceLines(forPreviewLine: index)
        } else if fragment != nil, let first = source.line(at: displayedRange.lowerBound),
                  let last = source.line(at: displayedRange.upperBound) {
            authoredLines = Array(first...last)
        } else {
            authoredLines = [index]
        }
        let views = authoredLines.flatMap { presentation?.inlineViews[$0] ?? [] }.compactMap { view -> EditorInlineView? in
            if let draft {
                guard let range = draft.previewRange(forUnedited: view.range) else { return nil }
                return EditorInlineView(line: view.line, range: range, id: view.id, makeView: view.makeView)
            }
            return view
        }.filter { displayedRange.lowerBound <= $0.range.lowerBound && $0.range.upperBound <= displayedRange.upperBound }
        let (replacements, positions) = projectText(styled, sourceText: text, sourceStart: range.lowerBound,
                                                    foldEndings: fragment != nil, source: source, draft: draft, views: views,
                                                    selection: draft == nil ? sourceSelection : nil, measuring: false)
        let line = CTLineCreateWithAttributedString(styled)
        let frames = positions.map { view, start, end in
            let leading = CTLineGetOffsetForStringIndex(line, start, nil)
            let trailing = CTLineGetOffsetForStringIndex(line, end, nil)
            return (view, NSRect(x: min(leading, trailing), y: 0, width: max(1, abs(trailing - leading)), height: rowHeight))
        }
        return ShapedEditorLine(line: line, xOrigin: xOrigin, sourceStart: range.lowerBound, sourceLength: sourceLength,
                                replacements: replacements, inlineFrames: frames)
    }

    private func longLineShift(line: Int) -> CGFloat {
        guard wrappedLines[line] == nil, let current = longLineWindow, current.line == line else { return 0 }
        return current.shift
    }

    private func shapeAtOffset(_ offset: Int, line: Int, source: RustEditorSnapshot,
                               fragment: Range<Int>? = nil) -> ShapedEditorLine? {
        let visible = shapeText(line, source: source, presentation: presentation, fragment: fragment)
        if let visible, (visible.sourceStart...(visible.sourceStart + visible.sourceLength)).contains(offset) { return visible }
        guard !wrapsSourceLines, fragment == nil, let range = source.line(line) else { return visible }
        let column = offset - range.lowerBound
        let checkpoint = horizontalMetrics(for: line, source: source)?.checkpoint { $0.offset <= column }
        let estimated = lineInset + (checkpoint?.x ?? 0) + CGFloat(column - (checkpoint?.offset ?? 0)) * columnAdvance
        return shapeText(line, source: source, presentation: presentation, horizontalAnchor: estimated - viewportWidth / 2)
    }

    private func refreshLongLineWindow(source: RustEditorSnapshot) {
        let budget = columnBudget
        guard wrapsSourceLines, let line = source.line(at: caret), let range = source.line(line),
              wrappedLines[wrapOwner(line)] == nil else {
            longLineWindow = nil
            return
        }
        let previous = longLineWindow.flatMap { $0.line == line ? $0 : nil }
        let candidate = max(range.lowerBound, previous?.start ?? range.lowerBound)
        let start = caret >= candidate && caret - candidate < budget - 2 ? candidate
            : boundary(source, max(range.lowerBound, caret - budget / 2), movingBack: true)
        let shift = start == previous?.start ? previous?.shift ?? 0 : 0
        longLineWindow = (line: line, start: start, shift: shift)
        guard let shaped = shapeText(line, source: source, presentation: presentation) else { return }
        let local = min(shaped.sourceLength, max(0, caret - shaped.sourceStart))
        let x = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(local), nil)
        let width = max(0, viewportWidth - 2 * lineInset)
        let nextShift = min(x, max(shift, x - width))
        if start == range.lowerBound && nextShift == 0 {
            longLineWindow = nil
        } else {
            longLineWindow?.shift = nextShift
        }
    }

    // Core Text permits immutable font objects on multiple queues. Layout objects stay local.
    private struct HorizontalFont: @unchecked Sendable {
        let core: CTFont
        let monospaced: Bool
        let systemMonospace: Bool
        let advance: CGFloat
        let tabInterval: CGFloat
    }

    private nonisolated static func unwrappedTabStyle(interval: CGFloat, origin: CGFloat = 0, span: CGFloat = 0) -> NSParagraphStyle {
        let style = NSMutableParagraphStyle()
        style.defaultTabInterval = interval
        let phase = origin.truncatingRemainder(dividingBy: interval)
        if phase != 0 {
            let count = max(1, Int(ceil((span + phase) / interval)))
            style.tabStops = (1...count).map {
                NSTextTab(textAlignment: .left, location: CGFloat($0) * interval - phase, options: [:])
            }
        }
        return style
    }

    private struct HorizontalMetrics: Sendable {
        struct Stop: Sendable { let offset: Int; let x: CGFloat }
        let width: CGFloat
        let stops: [Stop]

        func checkpoint(before belongs: (Stop) -> Bool) -> Stop {
            var left = 0, right = stops.count
            while left < right {
                let mid = left + (right - left) / 2
                if belongs(stops[mid]) { left = mid + 1 }
                else { right = mid }
            }
            return stops[max(0, left - 1)]
        }

        nonisolated static func measure(_ text: String, font: HorizontalFont) -> Self? {
            let hasTab = text.contains("\t")
            guard hasTab || !font.monospaced || text.utf8.contains(where: { $0 >= 128 }) else { return nil }
            var attributes: [NSAttributedString.Key: Any] = [.font: font.core]
            if hasTab { attributes[.paragraphStyle] = RustEditorView.unwrappedTabStyle(interval: font.tabInterval) }
            let contents = NSAttributedString(string: text, attributes: attributes)
            let line = CTLineCreateWithAttributedString(contents)
            let width = CTLineGetTypographicBounds(line, nil, nil, nil)
            var stops: [Stop] = [.init(offset: 0, x: 0)]
            for run in CTLineGetGlyphRuns(line) as! [CTRun] {
                guard !Task.isCancelled, CTRunGetStatus(run).intersection([.rightToLeft, .nonMonotonic]).isEmpty else { return nil }
                let count = CTRunGetGlyphCount(run)
                var indices = [CFIndex](repeating: 0, count: count)
                CTRunGetStringIndices(run, CFRange(location: 0, length: 0), &indices)
                for index in indices where index >= stops[stops.count - 1].offset + 24 {
                    guard !Task.isCancelled else { return nil }
                    let x = CTLineGetOffsetForStringIndex(line, index, nil)
                    guard x >= stops[stops.count - 1].x else { return nil }
                    stops.append(.init(offset: index, x: x))
                }
            }
            if contents.length > stops[stops.count - 1].offset { stops.append(.init(offset: contents.length, x: width)) }
            return Self(width: width, stops: stops)
        }

        nonisolated static func measureMonospacedTabs(_ range: Range<Int>, source: RustEditorSnapshot, font: HorizontalFont) -> Self? {
            var end = range.upperBound
            // Logical rows may end in CRLF, CR or LF. All other bytes must be printable ASCII or tabs.
            for _ in 0..<2 where end > range.lowerBound {
                guard let last = source.string(in: (end - 1)..<end) else { return nil }
                if last == "\n" || last == "\r" { end -= 1 }
                else { break }
            }
            var position = range.lowerBound
            var offset = 0
            var x: CGFloat = 0
            var hasTab = false
            var stops: [Stop] = [.init(offset: 0, x: 0)]
            while position < end {
                let next = min(end, position + 4096)
                guard !Task.isCancelled, let text = source.string(in: position..<next) else { return nil }
                for byte in text.utf8 {
                    switch byte {
                    case 9:
                        hasTab = true
                        x = (floor(x / font.tabInterval) + 1) * font.tabInterval
                    case 32...126: x += font.advance
                    default: return nil
                    }
                    offset += 1
                    if offset.isMultiple(of: 64) { stops.append(.init(offset: offset, x: x)) }
                }
                position = next
            }
            guard hasTab else { return nil }
            if offset > stops[stops.count - 1].offset { stops.append(.init(offset: offset, x: x)) }
            return Self(width: x, stops: stops)
        }
    }

    private struct HorizontalRequest {
        let id = UUID()
        let source: RustEditorSnapshot
        let presentation: EditorPresentation?
        let lines: Range<Int>
        let minimum: Int
    }

    private func horizontalMetrics(for line: Int, source: RustEditorSnapshot) -> HorizontalMetrics? {
        guard !wrapsSourceLines, let request = horizontalRequest, request.presentation === presentation,
              request.source.matches(source) else { return nil }
        return horizontalMeasurements[line]
    }

    private func cancelHorizontalMeasurements() {
        horizontalTask?.cancel()
        horizontalTask = nil
        horizontalRequest = nil
        horizontalMeasurements.removeAll()
    }

    private func prepareHorizontalMeasurements(in source: RustEditorSnapshot, lines: Range<Int>, minimum: Int) {
        if let request = horizontalRequest, request.source.matches(source), request.presentation === presentation {
            if request.lines == lines, request.minimum == minimum { return }
            horizontalMeasurements = horizontalMeasurements.filter { lines.contains($0.key) }
            horizontalTask?.cancel()
        } else {
            cancelHorizontalMeasurements()
        }
        let request = HorizontalRequest(source: source, presentation: presentation, lines: lines, minimum: minimum)
        horizontalRequest = request
        var candidates: [(line: Int, range: Range<Int>)] = []
        var glyphBudget = 65_536, asciiBudget = 2_097_152
        for line in lines where horizontalMeasurements[line] == nil && presentation?.row(forLine: line)?.is_block != 1 {
            guard let range = source.line(line), range.count >= minimum,
                  presentation?.changesGlyphGeometry(range, line: line) != true else { continue }
            if range.count <= 32_768, range.count <= glyphBudget {
                candidates.append((line, range))
                glyphBudget -= range.count
            } else if range.count > 32_768, horizontalFont.systemMonospace, range.count <= asciiBudget {
                candidates.append((line, range))
                asciiBudget -= range.count
            }
        }
        guard !candidates.isEmpty else { return }
        let inputFont = horizontalFont
        let id = request.id
        horizontalTask = Task { [weak self, candidates] in
            guard !Task.isCancelled else { return }
            let worker = Task.detached(priority: .utility) {
                var measured: [Int: HorizontalMetrics] = [:]
                for (line, range) in candidates {
                    guard !Task.isCancelled else { return [:] as [Int: HorizontalMetrics] }
                    if range.count > 32_768 {
                        measured[line] = HorizontalMetrics.measureMonospacedTabs(range, source: source, font: inputFont)
                        continue
                    }
                    guard var text = source.string(in: range) else { continue }
                    if text.last?.isNewline == true { text.removeLast() }
                    measured[line] = HorizontalMetrics.measure(text, font: inputFont)
                }
                return measured
            }
            let measured = await withTaskCancellationHandler { await worker.value } onCancel: { worker.cancel() }
            guard !Task.isCancelled, let self, self.horizontalRequest?.id == id,
                  source.matches(self.document.snapshot()) else { return }
            self.horizontalTask = nil
            if !measured.isEmpty { self.installHorizontalMeasurements(measured, source: source) }
        }
    }

    private func installHorizontalMeasurements(_ measured: [Int: HorizontalMetrics], source: RustEditorSnapshot) {
        guard !wrapsSourceLines, let scroll = enclosingScrollView else { return }
        let clip = scroll.contentView
        let oldX = clip.bounds.minX
        let row = source.line(at: caret).flatMap { measured[$0] == nil ? nil : $0 } ?? measured.keys.min()
        var anchor: (line: Int, offset: Int, screenX: CGFloat)?
        if oldX > 0, let row, let shape = shapeText(row, source: source, presentation: presentation) {
            let hit = CTLineGetStringIndexForPosition(shape.line, CGPoint(x: oldX + lineInset - shape.xOrigin, y: 0))
            let localCaret = caret - shape.sourceStart
            let caretX = (0...shape.sourceLength).contains(localCaret)
                ? shape.xOrigin + CTLineGetOffsetForStringIndex(shape.line, localCaret, nil) : -1
            let offset = caretX >= oldX && caretX < clip.bounds.maxX ? localCaret : hit
            if offset >= 0 && offset <= shape.sourceLength {
                let x = shape.xOrigin + CTLineGetOffsetForStringIndex(shape.line, offset, nil)
                anchor = (row, shape.sourceStart + offset, x - oldX)
            }
        }
        horizontalMeasurements.merge(measured) { _, updated in updated }
        if let widestHorizontalLine, measured[widestHorizontalLine] != nil { horizontalExtent = 0 }
        resizeDocument()
        if let anchor, let shape = shapeAtOffset(anchor.offset, line: anchor.line, source: source) {
            let local = anchor.offset - shape.sourceStart
            guard (0...shape.sourceLength).contains(local) else { return }
            let x = shape.xOrigin + CTLineGetOffsetForStringIndex(shape.line, local, nil) - anchor.screenX
            let bounded = min(max(0, frame.width - clip.bounds.width), max(0, x))
            clip.scroll(to: NSPoint(x: bounded, y: clip.bounds.minY))
            scroll.reflectScrolledClipView(clip)
        }
    }
    /// Refresh focus decoration when the host's edit guard changes externally.
    public func refreshEditingAppearance() {
        if composition != nil, !editingAllowed { discardComposition() }
        scheduleInsertionIndicator()
    }

    public override func becomeFirstResponder() -> Bool {
        let accepted = super.becomeFirstResponder()
        if accepted { scheduleInsertionIndicator() }
        return accepted
    }

    public override func resignFirstResponder() -> Bool {
        let resigned = super.resignFirstResponder()
        if resigned {
            unmarkText()
            insertionIndicator?.displayMode = .hidden
        }
        return resigned
    }

    @objc private func insertionFocusChanged(_ notification: Notification) {
        scheduleInsertionIndicator()
    }

    private func scheduleInsertionIndicator() {
        guard !insertionUpdatePending else { return }
        insertionUpdatePending = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.insertionUpdatePending = false
            self.updateInsertionIndicator()
        }
    }

    private func updateInsertionIndicator() {
        guard composition == nil, let window, window.isKeyWindow, window.firstResponder === self,
              anchor == caret, editingAllowed, let frame = insertionFrame(), frame.intersects(visibleRect) else {
            insertionIndicator?.displayMode = .hidden
            return
        }
        let indicator: EditorInsertionIndicator
        if let mounted = insertionIndicator {
            indicator = mounted
        } else {
            indicator = EditorInsertionIndicator(frame: frame)
            indicator.displayMode = .hidden
            indicator.automaticModeOptions = []
            indicator.setAccessibilityElement(false)
            addSubview(indicator)
            insertionIndicator = indicator
        }
        if indicator.frame != frame { indicator.frame = frame }
        if indicator.displayMode != .automatic { indicator.displayMode = .automatic }
    }

    private func insertionFrame() -> NSRect? {
        let source = document.snapshot()
        guard let row = source.line(at: caret), presentation?.row(forLine: row)?.is_block != 1 else { return nil }
        let geometry = displayRow(line: row)
        let top = geometry.map { EditorPresentation.points($0.top) } ?? CGFloat(row) * rowHeight
        let height = geometry.map { EditorPresentation.points($0.height) } ?? rowHeight
        let viewport = visibleRect
        // A distant jump preserves the caret. Skip shaping it, or rebuilding
        // an evicted wrapped paragraph, when its entire row is out of view.
        guard top <= viewport.maxY + 1, top + height >= viewport.minY - 1 else { return nil }
        let dy = caretRowOffset(line: row)
        guard top + dy <= viewport.maxY + 1, top + dy + rowHeight >= viewport.minY - 1 else { return nil }
        let fragment = wrappedLines[wrapOwner(row)].flatMap { fragments -> WrappedFragment? in
            let index = Int(dy / rowHeight)
            return fragments.indices.contains(index) ? fragments[index] : nil
        }
        guard let shaped = shapeText(row, source: source, presentation: presentation, fragment: fragment?.source) else { return nil }
        let local = caret - shaped.sourceStart
        guard local >= 0, local <= shaped.sourceLength || fragment != nil else { return nil }
        let x = shaped.xOrigin + (fragment?.indent ?? 0)
            + CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(min(local, shaped.sourceLength)), nil)
        return backingAlignedRect(NSRect(x: x, y: top + dy, width: 2, height: rowHeight), options: .alignAllEdgesNearest)
    }
    private struct PointerSelection {
        let source: RustEditorSnapshot
        let range: Range<Int>
        let paragraph: Bool
    }

    private var pointerGesture: PointerSelection?
    private var pointerExtension: (source: RustEditorSnapshot, press: Int, fixed: Int)?

    private struct PendingTextDrag {
        let source: RustEditorSnapshot
        let selection: NSRange
        let hit: TextHit
        let point: NSPoint
        let timestamp: TimeInterval
    }

    private final class DraggedText: NSObject, NSPasteboardItemDataProvider {
        let source: RustEditorSnapshot
        let range: Range<Int>

        init(source: RustEditorSnapshot, range: Range<Int>) {
            self.source = source
            self.range = range
        }

        func pasteboard(_ pasteboard: NSPasteboard?, item: NSPasteboardItem, provideDataForType type: NSPasteboard.PasteboardType) {
            if type == .string, let text = source.string(in: range) { item.setString(text, forType: type) }
        }
    }

    private var pendingTextDrag: PendingTextDrag?
    private var draggedText: DraggedText?

    package func stageSelectedTextDrag() -> NSPasteboardItem? {
        let selection = sourceSelection
        guard !isComposingText, selection.length > 0 else { return nil }
        let provider = DraggedText(source: document.snapshot(), range: selection.location..<NSMaxRange(selection))
        let item = NSPasteboardItem()
        guard item.setDataProvider(provider, forTypes: [.string]) else { return nil }
        draggedText = provider
        return item
    }

    public func draggingSession(_ session: NSDraggingSession, sourceOperationMaskFor context: NSDraggingContext) -> NSDragOperation {
        guard let draggedText, context == .withinApplication, editingAllowed,
              draggedText.source.matches(document.snapshot()) else { return .copy }
        return [.copy, .move]
    }

    public func draggingSession(_ session: NSDraggingSession, endedAt screenPoint: NSPoint, operation: NSDragOperation) {
        draggedText = nil
        textDrop = nil
    }

    private struct TextDrop {
        let source: RustEditorSnapshot
        let sequence: Int
        var offset: Int?
    }

    private var textDrop: TextDrop? {
        didSet {
            if oldValue?.offset != textDrop?.offset || oldValue?.sequence != textDrop?.sequence { needsDisplay = true }
        }
    }

    public override func draggingEntered(_ sender: any NSDraggingInfo) -> NSDragOperation {
        textDrop = nil
        guard acceptsTextDrop(sender) else { return [] }
        let offset = textDropOffset(sender)
        textDrop = TextDrop(source: document.snapshot(), sequence: sender.draggingSequenceNumber, offset: offset)
        return offset == nil ? [] : textDropOperation(sender)
    }

    public override func draggingUpdated(_ sender: any NSDraggingInfo) -> NSDragOperation {
        guard currentTextDrop(sender) else {
            textDrop = nil
            return []
        }
        let offset = textDropOffset(sender)
        if textDrop?.offset != offset { textDrop?.offset = offset }
        return offset == nil ? [] : textDropOperation(sender)
    }

    public override func draggingExited(_ sender: (any NSDraggingInfo)?) { textDrop = nil }

    public override func prepareForDragOperation(_ sender: any NSDraggingInfo) -> Bool {
        currentTextDrop(sender) && textDropOffset(sender) != nil
    }

    public override func performDragOperation(_ sender: any NSDraggingInfo) -> Bool {
        defer { textDrop = nil }
        guard let drop = textDrop, currentTextDrop(sender), let offset = textDropOffset(sender) else { return false }
        if textDropOperation(sender) == .move, let draggedText {
            guard draggedText.source.matches(drop.source),
                  let text = draggedText.source.string(in: draggedText.range) else { return false }
            let range = draggedText.range
            let insertion = EditorReplacement(range: offset..<offset, text: text)
            let removal = EditorReplacement(range: range, text: "")
            let edits = offset < range.lowerBound ? [insertion, removal] : [removal, insertion]
            let destination = offset < range.lowerBound ? offset : offset - range.count
            return replaceBatch(edits, in: drop.source, selection: NSRange(location: destination, length: range.count))
        }
        guard let text = sender.draggingPasteboard.string(forType: .string), !text.isEmpty else { return false }
        let selection = NSRange(location: offset, length: text.utf16.count)
        return applySourceInput(offset..<offset, in: drop.source, text: text, selection: selection,
                                undoSelection: NSRange(location: offset, length: 0))
    }

    private func currentTextDrop(_ sender: any NSDraggingInfo) -> Bool {
        guard let drop = textDrop, drop.sequence == sender.draggingSequenceNumber else { return false }
        return acceptsTextDrop(sender) && drop.source.matches(document.snapshot())
    }

    private func acceptsTextDrop(_ sender: any NSDraggingInfo) -> Bool {
        guard editingAllowed, !isComposingText, let window, sender.draggingDestinationWindow === window,
              !textDropOperation(sender).isEmpty,
              sender.draggingPasteboard.availableType(from: [.string]) != nil else { return false }
        if sender.draggingSource as? RustEditorView === self {
            return draggedText?.source.matches(document.snapshot()) == true
        }
        return true
    }

    private func textDropOperation(_ sender: any NSDraggingInfo) -> NSDragOperation {
        let allowed = sender.draggingSourceOperationMask
        if draggedText != nil, sender.draggingSource as? RustEditorView === self, allowed.contains(.move) { return .move }
        return allowed.contains(.copy) ? .copy : []
    }

    private func textDropOffset(_ sender: any NSDraggingInfo) -> Int? {
        let point = convert(sender.draggingLocation, from: nil)
        guard visibleRect.contains(point), !blockViews.values.contains(where: {
            !$0.isHidden && $0.alphaValue > 0 && $0.frame.contains(point)
        }) else { return nil }
        let offset = sourceOffset(at: point)
        if textDropOperation(sender) == .move, let range = draggedText?.range,
           (range.lowerBound...range.upperBound).contains(offset) { return nil }
        return offset
    }

    private struct TextHit {
        let offset: Int
        var wordOffset: Int? = nil
        var fragment: Int? = nil
    }

    public override func resetCursorRects() {
        for region in textCursorRegions() { addCursorRect(region, cursor: .iBeam) }
    }

    package func textCursorRegions() -> [NSRect] {
        let viewport = visibleRect
        guard !viewport.isEmpty else { return [] }
        var regions = [viewport]
        for view in blockViews.values where !view.isHidden && view.alphaValue > 0 {
            regions = regions.flatMap { region in
                let hole = region.intersection(view.frame)
                guard !hole.isEmpty else { return [region] }
                return [
                    NSRect(x: region.minX, y: region.minY, width: region.width, height: hole.minY - region.minY),
                    NSRect(x: region.minX, y: hole.maxY, width: region.width, height: region.maxY - hole.maxY),
                    NSRect(x: region.minX, y: hole.minY, width: hole.minX - region.minX, height: hole.height),
                    NSRect(x: hole.maxX, y: hole.minY, width: region.maxX - hole.maxX, height: hole.height),
                ].filter { !$0.isEmpty }
            }
        }
        return regions
    }

    public override func mouseDown(with event: NSEvent) {
        pointerGesture = nil
        pointerExtension = nil
        pendingTextDrag = nil
        if event.modifierFlags.intersection([.control, .option, .command, .shift]) == .control {
            showSourceMenu(for: event)
            return
        }
        let point = convert(event.locationInWindow, from: nil)
        if !isComposingText, event.modifierFlags.intersection([.control, .option, .command, .shift]) == .command,
           let followSourceLink, visibleRect.contains(point) {
            let hit = sourceHit(at: point, word: true)
            let offset = hit.wordOffset ?? hit.offset
            let snapshot = document.snapshot()
            if offset < snapshot.length {
                let end = boundary(snapshot, offset + 1, movingBack: false)
                let range = NSRange(location: offset, length: end - offset)
                if let glyph = inputGeometry(range, source: snapshot),
                   glyph.range.length > 0, glyph.rect.contains(point),
                   followSourceLink(NSRange(location: offset, length: 0)) { return }
            }
        }
        window?.makeFirstResponder(self)
        unmarkText()
        let extending = event.modifierFlags.contains(.shift)
        let hit = sourceHit(at: point, word: !extending && event.clickCount == 2)
        if extending, anchor != caret {
            let lower = min(anchor, caret)
            let upper = max(anchor, caret)
            anchor = hit.offset - lower < upper - hit.offset ? upper : lower
            pointerExtension = (document.snapshot(), hit.offset, anchor)
        }
        if event.clickCount == 1, event.modifierFlags.intersection([.control, .option, .command, .shift]).isEmpty,
           NSLocationInRange(hit.offset, sourceSelection) {
            pendingTextDrag = PendingTextDrag(source: document.snapshot(), selection: sourceSelection, hit: hit,
                                             point: event.locationInWindow, timestamp: event.timestamp)
            return
        }
        if !extending, event.clickCount >= 2 {
            let source = document.snapshot()
            let paragraph = event.clickCount >= 3
            if let range = pointerSelection(at: hit, paragraph: paragraph, source: source),
               setSelection(NSRange(location: range.lowerBound, length: range.count), reveal: false) {
                pointerGesture = PointerSelection(source: source, range: range, paragraph: paragraph)
                return
            }
        }
        selectPointer(hit, extending: extending)
    }

    private func selectPointer(_ hit: TextHit, extending: Bool = false) {
        select(hit.offset, extending: extending, vertical: hit.fragment.map { (nil, $0) })
    }

    private func pointerSelection(at hit: TextHit, paragraph: Bool, source: RustEditorSnapshot) -> Range<Int>? {
        let offset = hit.offset
        guard let index = source.line(at: offset), let line = source.line(index) else { return nil }
        if paragraph { return line }
        let wordOffset = hit.wordOffset ?? offset
        guard line.contains(wordOffset) else { return nil }
        // Ask AppKit to choose a word from a bounded slice around the hit.
        // At a clipped edge, continue using the editor's streamed word navigation.
        let reach = 4_096
        let lower = boundary(source, max(line.lowerBound, offset - reach), movingBack: true)
        let upper = boundary(source, offset + min(reach, line.upperBound - offset), movingBack: false)
        guard let text = source.string(in: lower..<upper) else { return nil }
        let word = NSAttributedString(string: text).doubleClick(at: wordOffset - lower)
        let start = word.location == 0 && lower > line.lowerBound
            ? wordBoundary(from: offset, backward: true, source: source) : lower + word.location
        let end = NSMaxRange(word) == upper - lower && upper < line.upperBound
            ? wordBoundary(from: offset, backward: false, source: source) : lower + NSMaxRange(word)
        return start..<end
    }

    public override func mouseDragged(with event: NSEvent) {
        if let pending = pendingTextDrag {
            let point = event.locationInWindow
            guard hypot(point.x - pending.point.x, point.y - pending.point.y) >= 3 else { return }
            pendingTextDrag = nil
            guard pending.source.matches(document.snapshot()), sourceSelection == pending.selection else { return }
            if event.timestamp - pending.timestamp >= 0.15, let item = stageSelectedTextDrag() {
                let image = NSImage(systemSymbolName: "doc.text", accessibilityDescription: "Selected text")
                let drag = NSDraggingItem(pasteboardWriter: item)
                let point = convert(event.locationInWindow, from: nil)
                let size = image?.size ?? NSSize(width: 16, height: 16)
                drag.setDraggingFrame(NSRect(origin: point, size: size), contents: image)
                beginDraggingSession(with: [drag], event: event, source: self)
                return
            }
            selectPointer(pending.hit)
        }
        autoscroll(with: event)
        let hit = sourceHit(at: convert(event.locationInWindow, from: nil), word: pointerGesture?.paragraph == false)
        if let extensionGesture = pointerExtension {
            guard extensionGesture.source.matches(document.snapshot()) else { return }
            let crossed = extensionGesture.press < extensionGesture.fixed
                ? hit.offset > extensionGesture.fixed : hit.offset < extensionGesture.fixed
            anchor = crossed ? extensionGesture.press : extensionGesture.fixed
            selectPointer(hit, extending: true)
            return
        }
        guard let gesture = pointerGesture else {
            selectPointer(hit, extending: true)
            return
        }
        let source = document.snapshot()
        guard gesture.source.matches(source) else { return }
        let target = pointerSelection(at: hit, paragraph: gesture.paragraph, source: source) ?? (hit.offset..<hit.offset)
        if hit.offset < gesture.range.lowerBound {
            anchor = gesture.range.upperBound
            select(min(target.lowerBound, gesture.range.lowerBound), extending: true, reveal: false)
        } else {
            anchor = gesture.range.lowerBound
            select(max(target.upperBound, gesture.range.upperBound), extending: true, reveal: false)
        }
    }

    public override func mouseUp(with event: NSEvent) {
        if let pending = pendingTextDrag, pending.source.matches(document.snapshot()), sourceSelection == pending.selection {
            selectPointer(pending.hit)
        }
        pendingTextDrag = nil
        pointerGesture = nil
        pointerExtension = nil
        super.mouseUp(with: event)
    }

    public override func rightMouseDown(with event: NSEvent) {
        pointerGesture = nil
        pointerExtension = nil
        pendingTextDrag = nil
        showSourceMenu(for: event)
    }

    private func showSourceMenu(for event: NSEvent) {
        window?.makeFirstResponder(self)
        guard let contextual = menu(for: event) else { return }
        NSMenu.popUpContextMenu(contextual, with: event, for: self)
    }

    public override func menu(for event: NSEvent) -> NSMenu? {
        if let supplied = super.menu(for: event) { return supplied }
        if !isComposingText, event.type == .rightMouseDown || event.modifierFlags.contains(.control) {
            let hit = sourceHit(at: convert(event.locationInWindow, from: nil), word: true)
            let selected = sourceSelection
            let glyph = hit.wordOffset ?? hit.offset
            if !NSLocationInRange(glyph, selected) {
                let range = pointerSelection(at: hit, paragraph: false, source: document.snapshot())
                    ?? (hit.offset..<hit.offset)
                _ = setSelection(NSRange(location: range.lowerBound, length: range.count), reveal: false)
            }
        }
        let contextual = NSMenu()
        let commands: [(String, Selector)] = [
            ("Cut", #selector(cut(_:))), ("Copy", #selector(copy(_:))), ("Paste", #selector(paste(_:))),
            ("Paste and Match Style", #selector(pasteAsPlainText(_:))),
        ]
        for (title, action) in commands {
            let item = NSMenuItem(title: title, action: action, keyEquivalent: "")
            item.target = self
            item.isEnabled = validateUserInterfaceItem(item)
            contextual.addItem(item)
        }
        return contextual
    }

    private func sourceOffset(at point: NSPoint) -> Int {
        sourceHit(at: point).offset
    }

    private func sourceHit(at point: NSPoint, word: Bool = false) -> TextHit {
        let snapshot = document.snapshot()
        let y = max(0, point.y)
        let row = displayRow(y: y)
        let index = row?.first_line ?? Int(y / rowHeight)
        guard index < snapshot.lineCount else { return TextHit(offset: snapshot.length) }
        if presentation?.row(forLine: index)?.is_block == 1 {
            return TextHit(offset: snapshot.line(index)?.lowerBound ?? caret)
        }
        if let row, let fragments = wrappedLines[index] {
            let visual = fragmentIndex(at: y, top: EditorPresentation.points(row.top), count: fragments.count)
            let next = visual + 1 < fragments.count ? fragments[visual + 1].source.lowerBound : nil
            var hit = sourceHit(x: point.x, line: index, fragment: fragments[visual], source: snapshot,
                                word: word, nextFragmentStart: next)
            hit.fragment = visual
            return hit
        }
        return sourceHit(x: point.x, line: index, fragment: nil, source: snapshot, word: word)
    }

    private func fragmentIndex(at y: CGFloat, top: CGFloat, count: Int) -> Int {
        min(count - 1, Int(max(0, y - top) / rowHeight))
    }

    private func sourceOffset(x: CGFloat, line index: Int, fragment: WrappedFragment?, source: RustEditorSnapshot) -> Int {
        sourceHit(x: x, line: index, fragment: fragment, source: source, word: false).offset
    }

    private func sourceHit(x: CGFloat, line index: Int, fragment: WrappedFragment?, source: RustEditorSnapshot,
                           word: Bool, nextFragmentStart: Int? = nil) -> TextHit {
        guard let shaped = shapeText(index, source: source, presentation: presentation, fragment: fragment?.source) else {
            return TextHit(offset: caret)
        }
        let textX = x - shaped.xOrigin - (fragment?.indent ?? 0)
        let fragmentX = fragment == nil ? textX : max(0, textX)
        let hit = CTLineGetStringIndexForPosition(shaped.line, CGPoint(x: fragmentX, y: 0))
        let offset = hit == kCFNotFound ? shaped.sourceStart + shaped.sourceLength : shaped.sourceOffset(hit)
        let insertion = boundary(source, offset, movingBack: true)
        if !word, let nextFragmentStart, insertion == shaped.sourceStart + shaped.sourceLength,
           insertion > shaped.sourceStart {
            let end = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(shaped.sourceLength), nil)
            let previous = boundary(source, insertion - 1, movingBack: true)
            let prior = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(previous - shaped.sourceStart), nil)
            if prior <= end ? textX >= end : textX <= end { return TextHit(offset: nextFragmentStart) }
        }
        guard word, hit > 0, insertion > shaped.sourceStart else { return TextHit(offset: insertion) }
        var alternate: CGFloat = 0
        let edge = CTLineGetOffsetForStringIndex(shaped.line, hit, &alternate)
        guard edge == alternate else { return TextHit(offset: insertion) }
        let previous = boundary(source, insertion - 1, movingBack: true)
        let previousIndex = shaped.displayOffset(previous - shaped.sourceStart)
        let previousEdge = CTLineGetOffsetForStringIndex(shaped.line, previousIndex, &alternate)
        guard previousEdge == alternate, previousEdge != edge else { return TextHit(offset: insertion) }
        let overPrevious = previousEdge < edge ? fragmentX < edge : fragmentX > edge
        return TextHit(offset: insertion, wordOffset: overPrevious ? previous : insertion)
    }

    public override func keyDown(with event: NSEvent) {
        if !handleEditorShortcut(event) { interpretKeyEvents([event]) }
    }

    private func handleEditorShortcut(_ event: NSEvent) -> Bool {
        guard composition == nil else { return false }
        let modifiers = event.modifierFlags.intersection([.command, .control, .option, .shift])
        if modifiers == .command || modifiers == [.command, .shift] {
            let key = event.charactersIgnoringModifiers
            if modifiers == [.command, .shift], key == "\r", followSourceLink?(sourceSelection) == true { return true }
            if usesReplicaUndo, key?.lowercased() == "z" {
                _ = replayUndo(redo: modifiers.contains(.shift))
                return true
            }
            if key == "\u{F702}" || key == "\u{F703}" {
                moveToLineEdge(end: key == "\u{F703}", extending: modifiers.contains(.shift))
                return true
            }
        }
        return false
    }

    public override func insertText(_ insertString: Any) {
        insertText(insertString, replacementRange: NSRange(location: NSNotFound, length: 0))
    }

    public override func doCommand(by selector: Selector) {
        if !isComposingText, handleInputCommand?(selector) == true { return }
        super.doCommand(by: selector)
    }

    public override func cancelOperation(_ sender: Any?) {
        if composition == nil { super.cancelOperation(sender); return }
        discardComposition()
    }

    public override func insertNewline(_ sender: Any?) { replaceSelection(with: "\n") }

    public override func moveLeft(_ sender: Any?) {
        select(sourceSelection.length > 0 ? sourceSelection.location : adjacent(before: true))
    }

    public override func moveRight(_ sender: Any?) {
        select(sourceSelection.length > 0 ? NSMaxRange(sourceSelection) : adjacent(before: false))
    }

    public override func moveRightAndModifySelection(_ sender: Any?) {
        select(adjacent(before: false), extending: true)
    }

    public override func moveLeftAndModifySelection(_ sender: Any?) {
        select(adjacent(before: true), extending: true)
    }

    public override func moveToBeginningOfLine(_ sender: Any?) { moveToLineEdge(end: false, extending: false) }
    public override func moveToEndOfLine(_ sender: Any?) { moveToLineEdge(end: true, extending: false) }
    public override func moveToBeginningOfLineAndModifySelection(_ sender: Any?) { moveToLineEdge(end: false, extending: true) }
    public override func moveToEndOfLineAndModifySelection(_ sender: Any?) { moveToLineEdge(end: true, extending: true) }
    public override func moveToLeftEndOfLine(_ sender: Any?) { moveToBeginningOfLine(sender) }
    public override func moveToRightEndOfLine(_ sender: Any?) { moveToEndOfLine(sender) }
    public override func moveToLeftEndOfLineAndModifySelection(_ sender: Any?) { moveToBeginningOfLineAndModifySelection(sender) }
    public override func moveToRightEndOfLineAndModifySelection(_ sender: Any?) { moveToEndOfLineAndModifySelection(sender) }

    private func moveToLineEdge(end: Bool, extending: Bool) {
        let source = document.snapshot()
        guard let line = source.line(at: caret), let range = source.line(line) else { return }
        if let rows = wrapFragments(at: line) {
            let index = Int(caretRowOffset(line: line) / rowHeight)
            if rows.indices.contains(index) {
                let fragment = rows[index]
                select(end ? fragment.source.upperBound : fragment.source.lowerBound, extending: extending,
                       vertical: (x: nil, fragment: index))
                return
            }
        }
        let tailStart = boundary(source, max(range.lowerBound, range.upperBound - 2), movingBack: true)
        let ending = source.string(in: tailStart..<range.upperBound)?.last
        let stop = range.upperBound - (ending.flatMap { $0.isNewline ? $0.utf16.count : nil } ?? 0)
        select(end ? stop : range.lowerBound, extending: extending)
    }

    private struct CompositionLayout {
        let preview: RustEditorSnapshot
        let width: CGFloat
        let presentation: EditorPresentation?
        let baseWrap: MeasuredWrapLayout?
        let baseWrapRevision: UInt64?
        let sourceLines: Range<Int>
        let previewLines: Range<Int>
        let foldedParagraph: Range<Int>?
        let displayedRow: HickEditorLayoutRow
        let previewOrigin: CGFloat
        let heightDelta: CGFloat
        let geometry: WrappedLayout
        let fragments: [Int: [WrappedFragment]]

        var top: CGFloat { EditorPresentation.points(displayedRow.top) }
        var bottom: CGFloat { top + EditorPresentation.points(displayedRow.height) }

        func previewTop(for row: HickEditorLayoutRow) -> CGFloat {
            top + EditorPresentation.points(row.top) - previewOrigin
        }

        func previewRow(at y: CGFloat) -> HickEditorLayoutRow? {
            guard y >= top, y < bottom else { return nil }
            return EditorPresentation.units(y - top + previewOrigin).flatMap { geometry.row(y: $0) }
        }

        func visitPreviewRows(in rect: NSRect, _ body: (Int, CGFloat) -> Void) {
            var y = max(top, rect.minY)
            let end = min(bottom, rect.maxY)
            while y < end, let row = previewRow(at: y) {
                let start = previewTop(for: row)
                body(row.first_line, start)
                y = start + EditorPresentation.points(row.height)
            }
        }
    }

    private struct MarkedComposition {
        let base: RustEditorSnapshot
        let preview: RustEditorSnapshot
        let sourceRange: Range<Int>
        let previewRange: Range<Int>
        let mark: NSRange
        let selection: NSRange

        var offsetDelta: Int { previewRange.count - sourceRange.count }
        var lineDelta: Int { preview.lineCount - base.lineCount }

        func sourceLines(forPreviewLine line: Int) -> [Int] {
            guard let range = preview.line(line) else { return [] }
            var lines: [Int] = []
            if range.lowerBound < previewRange.lowerBound, let leading = base.line(at: range.lowerBound) { lines.append(leading) }
            if range.upperBound > previewRange.upperBound,
               let trailing = base.line(at: max(range.lowerBound, previewRange.upperBound) - offsetDelta), trailing != lines.last {
                lines.append(trailing)
            }
            return lines
        }

        func previewRange(forUnedited range: Range<Int>) -> Range<Int>? {
            if range.upperBound <= sourceRange.lowerBound { return range }
            guard range.lowerBound >= sourceRange.upperBound else { return nil }
            return (range.lowerBound + offsetDelta)..<(range.upperBound + offsetDelta)
        }

        func visitUneditedSpans(start: Int, length: Int, _ visit: (Int, Int, Int) -> Void) {
            let end = start + length
            let leading = min(end, previewRange.lowerBound) - start
            if leading > 0 { visit(start, leading, 0) }
            let trailing = max(start, previewRange.upperBound)
            if trailing < end { visit(trailing - offsetDelta, end - trailing, trailing - start) }
        }

        func style(_ text: NSMutableAttributedString, start: Int, presentation: EditorPresentation) {
            visitUneditedSpans(start: start, length: text.length) {
                presentation.style(text, sourceStart: $0, length: $1, destination: $2)
            }
        }

        func replacing(_ range: Range<Int>, with text: String, selected: NSRange) -> Self? {
            guard let next = preview.replacing(range, with: text) else { return nil }
            let lower = min(range.lowerBound, previewRange.lowerBound)
            let upper = max(range.upperBound, previewRange.upperBound)
            let span = lower..<(upper + sourceRange.count - previewRange.count)
            let width = text.utf16.count
            let nextRange = lower..<(upper - range.count + width)
            let mark = NSRange(location: range.lowerBound, length: width)
            let start = selected.location == NSNotFound ? width : min(max(0, selected.location), width)
            let end = min(width - start, max(0, selected.length))
            let selection = NSRange(location: mark.location + start, length: end)
            guard next.line(at: selection.location) != nil, next.line(at: NSMaxRange(selection)) != nil else { return nil }
            return Self(base: base, preview: next, sourceRange: span, previewRange: nextRange,
                        mark: mark, selection: selection)
        }
    }

    private func refreshCompositionLayout() {
        guard let draft = composition else { compositionLayout = nil; return }
        let width = wrapsSourceLines ? wrapWidth : 0
        if let existing = compositionLayout, existing.preview === draft.preview, existing.width == width,
           existing.presentation === presentation, existing.baseWrap === wrapLayout,
           existing.baseWrapRevision == wrapLayout?.revision { return }
        compositionLayout = makeCompositionLayout(draft, width: width)
    }

    private func makeCompositionLayout(_ draft: MarkedComposition, width: CGFloat) -> CompositionLayout? {
        guard let first = draft.base.line(at: draft.sourceRange.lowerBound), let last = draft.base.line(at: draft.sourceRange.upperBound),
              let sourceFirst = sourceLayoutRow(line: first), let sourceLast = sourceLayoutRow(line: last),
              let units = EditorPresentation.units(rowHeight) else { return nil }
        let sourceLines = sourceFirst.first_line..<sourceLast.end_line
        let previewEnd = sourceLines.upperBound + draft.lineDelta
        guard sourceLines.lowerBound < previewEnd, previewEnd <= draft.preview.lineCount else { return nil }
        let previewLines = sourceLines.lowerBound..<previewEnd

        var fragments: [Int: [WrappedFragment]] = [:]
        var foldedParagraph: Range<Int>?
        if width > 0, first == last, draft.lineDelta == 0,
           draft.preview.line(at: draft.previewRange.lowerBound) == draft.preview.line(at: draft.previewRange.upperBound),
           sourceLines.count > 1, wrapParagraph(at: first) == sourceLines {
            let views = sourceLines.flatMap { presentation?.inlineViews[$0] ?? [] }.compactMap { view -> EditorInlineView? in
                guard let range = draft.previewRange(forUnedited: view.range) else { return nil }
                return EditorInlineView(line: view.line, range: range, id: view.id, makeView: view.makeView)
            }
            if let rows = measureParagraph(previewLines, source: draft.preview, width: width, views: views, draft: draft),
               !rows.isEmpty {
                fragments[previewLines.lowerBound] = rows
                foldedParagraph = previewLines
            }
        }
        if foldedParagraph == nil, width > 0, let active = draft.preview.line(at: draft.selection.location) {
            var nearby = Set<Int>()
            for line in [previewLines.lowerBound, active, previewLines.upperBound - 1] {
                nearby.formUnion(max(line - 8, previewLines.lowerBound)..<min(line + 9, previewLines.upperBound))
            }
            for line in nearby where draft.sourceLines(forPreviewLine: line).allSatisfy({ presentation?.inlineViews[$0] == nil }) {
                let rows = measureWrap(line: line, source: draft.preview, width: width, draft: draft)
                if rows.count > 1 { fragments[line] = rows }
            }
        }
        let blocks = fragments.sorted { $0.key < $1.key }.map { line, rows in
            HickEditorBlock(first_line: line, end_line: foldedParagraph?.upperBound ?? line + 1,
                            height: units * UInt64(rows.count))
        }
        guard let handle = blocks.withUnsafeBufferPointer({ hick_editor_layout_open(draft.preview.handle, units, $0.baseAddress, $0.count) }) else { return nil }
        let geometry = WrappedLayout(handle)
        guard let start = geometry.row(line: previewLines.lowerBound), let end = geometry.row(line: previewLines.upperBound - 1) else { return nil }
        let height = end.top + end.height - start.top
        let previousHeight = sourceLast.top + sourceLast.height - sourceFirst.top
        let row = HickEditorLayoutRow(first_line: sourceLines.lowerBound, end_line: sourceLines.upperBound,
                                      top: sourceFirst.top, height: height, block_index: 0, is_block: 0)
        return CompositionLayout(preview: draft.preview, width: width, presentation: presentation,
                                 baseWrap: wrapLayout, baseWrapRevision: wrapLayout?.revision,
                                 sourceLines: sourceLines, previewLines: previewLines, foldedParagraph: foldedParagraph,
                                 displayedRow: row,
                                 previewOrigin: EditorPresentation.points(start.top),
                                 heightDelta: EditorPresentation.points(height) - EditorPresentation.points(previousHeight),
                                 geometry: geometry, fragments: fragments)
    }

    private func adjustedForComposition(_ source: HickEditorLayoutRow) -> HickEditorLayoutRow {
        guard let draft = compositionLayout, source.first_line >= draft.sourceLines.lowerBound else { return source }
        if draft.sourceLines.contains(source.first_line) { return draft.displayedRow }
        var row = source
        row.top = EditorPresentation.units(max(0, EditorPresentation.points(row.top) + draft.heightDelta)) ?? row.top
        return row
    }

    private func inputFragments(line: Int) -> [WrappedFragment]? {
        if let layout = compositionLayout, layout.previewLines.contains(line) {
            return layout.geometry.row(line: line).flatMap { layout.fragments[$0.first_line] }
        }
        guard let fragments = wrapFragments(at: authoredLine(forInputLine: line)) else { return nil }
        guard let draft = composition else { return fragments }
        let mapped = fragments.compactMap { fragment in
            draft.previewRange(forUnedited: fragment.source).map { WrappedFragment(source: $0, indent: fragment.indent) }
        }
        return mapped.isEmpty ? nil : mapped
    }

    private func authoredLine(forInputLine line: Int) -> Int {
        if let layout = compositionLayout, let draft = composition, line >= layout.previewLines.upperBound { return line - draft.lineDelta }
        return line
    }

    private func topOfInputLine(_ line: Int) -> CGFloat {
        if let layout = compositionLayout, layout.previewLines.contains(line), let row = layout.geometry.row(line: line) {
            return layout.previewTop(for: row)
        }
        return displayRow(line: authoredLine(forInputLine: line)).map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
    }

    private var inputSnapshot: RustEditorSnapshot { composition?.preview ?? document.snapshot() }

    public var isComposingText: Bool { composition != nil }
    public func selectedRange() -> NSRange { composition?.selection ?? sourceSelection }
    public func hasMarkedText() -> Bool { composition.map { $0.mark.length > 0 } ?? false }
    public func markedRange() -> NSRange {
        guard let mark = composition?.mark, mark.length > 0 else { return NSRange(location: NSNotFound, length: 0) }
        return mark
    }
    public func validAttributesForMarkedText() -> [NSAttributedString.Key] { [] }

    private func inputText(_ value: Any) -> String? {
        (value as? NSAttributedString)?.string ?? value as? String
    }

    private func inputRange(_ range: NSRange, in source: RustEditorSnapshot) -> Range<Int>? {
        guard range.location >= 0, range.location <= source.length, range.length >= 0,
              range.length <= source.length - range.location, source.line(at: range.location) != nil,
              source.line(at: NSMaxRange(range)) != nil else { return nil }
        return range.location..<NSMaxRange(range)
    }

    private func replacementRange(_ requested: NSRange, in source: RustEditorSnapshot) -> Range<Int>? {
        inputRange(requested.location == NSNotFound ? composition?.mark ?? sourceSelection : requested, in: source)
    }

    public func setMarkedText(_ value: Any, selectedRange selected: NSRange, replacementRange requested: NSRange) {
        let preview = inputSnapshot
        guard editingAllowed, let text = inputText(value), let range = replacementRange(requested, in: preview) else { return }
        guard composition != nil || !text.isEmpty || !range.isEmpty else { return }
        let start = range.lowerBound..<range.lowerBound
        let draft = composition ?? MarkedComposition(base: preview, preview: preview, sourceRange: start,
                                                       previewRange: start, mark: sourceSelection, selection: sourceSelection)
        guard let changed = draft.replacing(range, with: text, selected: selected) else { return }
        composition = changed
        resizeDocument()
        if let rect = inputGeometry(changed.selection, source: changed.preview)?.rect {
            if !wrapsSourceLines { reserveHorizontalCaret(rect) }
            scrollToVisible(rect)
        }
        updateBlockViews()
        scheduleAccessibilityUpdate(textChanged: true)
    }

    public func insertText(_ value: Any, replacementRange requested: NSRange) {
        let preview = inputSnapshot
        guard editingAllowed, let text = inputText(value), let range = replacementRange(requested, in: preview) else { return }
        guard let draft = composition else {
            let selection = sourceSelection
            if range == selection.location..<NSMaxRange(selection),
               handleTypedSourceInput?(text) == true { return }
            applySourceInput(range, in: preview, text: text)
            return
        }
        let end = NSRange(location: text.utf16.count, length: 0)
        guard let committed = draft.replacing(range, with: text, selected: end) else { return }
        commitComposition(committed)
    }

    public func unmarkText() {
        if let composition { commitComposition(composition) }
    }

    private func discardComposition(notifyInputMethod: Bool = true) {
        guard composition != nil else { return }
        composition = nil
        compositionLayout = nil
        resizeDocument()
        if notifyInputMethod { inputContext?.discardMarkedText() }
        updateBlockViews()
        scheduleAccessibilityUpdate(textChanged: true)
        inputContext?.invalidateCharacterCoordinates()
    }

    private func commitComposition(_ draft: MarkedComposition) {
        discardComposition(notifyInputMethod: false)
        guard editingAllowed, let text = draft.preview.string(in: draft.previewRange) else { return }
        applySourceInput(draft.sourceRange, in: draft.base, text: text, selection: draft.selection,
                         undoSelection: NSRange(location: draft.sourceRange.upperBound, length: 0))
    }

    public func attributedSubstring(forProposedRange requested: NSRange, actualRange: NSRangePointer?) -> NSAttributedString? {
        let source = inputSnapshot
        guard requested.location >= 0, requested.location <= source.length, requested.length >= 0 else { return nil }
        let start = boundary(source, requested.location, movingBack: true)
        let cap = min(requested.length, 8192, source.length - requested.location)
        let end = boundary(source, requested.location + cap, movingBack: false)
        guard let text = source.string(in: start..<end) else { return nil }
        actualRange?.pointee = NSRange(location: start, length: end - start)
        return NSAttributedString(string: text, attributes: [.font: font])
    }

    public func firstRect(forCharacterRange range: NSRange, actualRange: NSRangePointer?) -> NSRect {
        guard let window, let result = inputGeometry(range, source: inputSnapshot) else { return .zero }
        actualRange?.pointee = result.range
        return window.convertToScreen(convert(result.rect, to: nil))
    }

    public func characterIndex(for point: NSPoint) -> Int {
        guard let window else { return NSNotFound }
        let local = convert(window.convertPoint(fromScreen: point), from: nil)
        guard let draft = composition else { return sourceOffset(at: local) }
        let row = inputLine(at: local.y)
        guard let range = draft.preview.line(row) else { return draft.preview.length }
        if compositionLayout?.previewLines.contains(row) != true,
           presentation?.row(forLine: authoredLine(forInputLine: row))?.is_block == 1 { return range.lowerBound }
        let fragment = inputFragments(line: row).flatMap { rows in
            rows[fragmentIndex(at: local.y, top: topOfInputLine(row), count: rows.count)]
        }
        return sourceOffset(x: local.x, line: row, fragment: fragment, source: draft.preview)
    }

    private func inputLine(at y: CGFloat) -> Int {
        if let layout = compositionLayout, let projected = layout.previewRow(at: y) { return projected.first_line }
        if let displayed = displayRow(y: y) {
            let afterDraft = compositionLayout.map { displayed.first_line >= $0.sourceLines.upperBound } ?? false
            return displayed.first_line + (afterDraft ? composition?.lineDelta ?? 0 : 0)
        }
        return max(0, Int(y / rowHeight))
    }

    private func inputGeometry(_ requested: NSRange, source: RustEditorSnapshot) -> (rect: NSRect, range: NSRange)? {
        guard let range = inputRange(requested, in: source), let row = source.line(at: range.lowerBound) else { return nil }
        let fragments = inputFragments(line: row)
        let preferred = composition == nil && range.isEmpty && range.lowerBound == caret ? verticalPosition?.fragment : nil
        let fragment = fragments.flatMap { WrappedFragment.index(at: range.lowerBound, in: $0, preferred: preferred) }
        let wrapped = fragment.flatMap { fragments?[$0] }
        guard let shaped = shapeAtOffset(range.lowerBound, line: row, source: source, fragment: wrapped?.source) else { return nil }
        let local = range.lowerBound - shaped.sourceStart
        guard local >= 0, local <= shaped.sourceLength || range.isEmpty && wrapped != nil else { return nil }
        let start = min(local, shaped.sourceLength)
        let end = min(range.upperBound - shaped.sourceStart, shaped.sourceLength)
        let left = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(start), nil)
        let right = CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(end), nil)
        let x = shaped.xOrigin + (wrapped?.indent ?? 0) + min(left, right)
        let top = topOfInputLine(row)
        let rect = NSRect(x: x, y: top + CGFloat(fragment ?? 0) * rowHeight,
                          width: max(1, abs(right - left)), height: rowHeight)
        return (rect, NSRange(location: range.lowerBound, length: end - start))
    }
    public override func isAccessibilityElement() -> Bool { true }
    public override func accessibilityRole() -> NSAccessibility.Role? { .textArea }
    public override func isAccessibilityFocused() -> Bool {
        window?.isKeyWindow == true && window?.firstResponder === self
    }
    public override func setAccessibilityFocused(_ focused: Bool) {
        if focused { window?.makeFirstResponder(self) }
        else if window?.firstResponder === self { window?.makeFirstResponder(nil) }
    }

    public override func accessibilityValue() -> Any? {
        // A client explicitly requesting AXValue gets the full string. Routine range queries use slices.
        let source = inputSnapshot
        return source.string(in: 0..<source.length)
    }

    public override func accessibilityNumberOfCharacters() -> Int { inputSnapshot.length }
    public override func accessibilitySelectedTextRange() -> NSRange { selectedRange() }
    public override func accessibilitySelectedTextRanges() -> [NSValue]? { [NSValue(range: selectedRange())] }
    public override func accessibilitySelectedText() -> String? { accessibilityString(for: selectedRange()) }

    public override func accessibilityString(for range: NSRange) -> String? {
        let source = inputSnapshot
        return inputRange(range, in: source).flatMap { source.string(in: $0) }
    }

    private func styleText(_ text: NSMutableAttributedString, start: Int, source: RustEditorSnapshot,
                           draft: MarkedComposition?, presentation: EditorPresentation?) {
        let layer = foreground.flatMap { $0.styles.source.matches(draft?.base ?? source) ? $0 : nil }
        let authored = authoredRanges.flatMap { $0.source.matches(draft?.base ?? source) ? $0.ranges : nil } ?? []
        guard presentation != nil || layer != nil || !authored.isEmpty else { return }
        func apply(_ start: Int, _ length: Int, _ destination: Int) {
            presentation?.style(text, sourceStart: start, length: length, destination: destination)
            if let layer {
                layer.styles.visitStyles(start: start, length: length, destination: destination) {
                    text.addAttribute(.foregroundColor, value: layer.palette[$0], range: $1)
                }
            }
            for range in authored where range.lowerBound < start + length && start < range.upperBound {
                let from = max(range.lowerBound, start), to = min(range.upperBound, start + length)
                let target = NSRange(location: destination + from - start, length: to - from)
                var colors: [(NSRange, NSColor)] = []
                text.enumerateAttribute(.foregroundColor, in: target) { value, part, _ in
                    if let color = value as? NSColor { colors.append((part, color)) }
                }
                for (part, color) in colors {
                    text.addAttribute(.foregroundColor, value: color.withAlphaComponent(color.alphaComponent * 0.76), range: part)
                }
            }
        }
        if let draft { draft.visitUneditedSpans(start: start, length: text.length, apply) }
        else { apply(start, text.length, 0) }
    }

    public override func accessibilityAttributedString(for range: NSRange) -> NSAttributedString? {
        let source = inputSnapshot
        guard let offsets = inputRange(range, in: source), let value = source.string(in: offsets) else { return nil }
        let attributed = NSMutableAttributedString(string: value, attributes: [.font: font, .foregroundColor: sourceForegroundColor ?? NSColor.textColor])
        styleText(attributed, start: offsets.lowerBound, source: source, draft: composition, presentation: presentation)
        return attributed
    }

    public override func accessibilityLine(for index: Int) -> Int {
        let source = inputSnapshot
        guard index >= 0, index <= source.length,
              let line = source.line(at: boundary(source, index, movingBack: true)) else { return NSNotFound }
        if index == source.length, source.line(line)?.isEmpty == true, line > 0 { return line - 1 }
        return line
    }

    public override func accessibilityRange(forLine line: Int) -> NSRange {
        let source = inputSnapshot
        guard line >= 0, let range = source.line(line), !range.isEmpty else { return NSRange() }
        return NSRange(location: range.lowerBound, length: range.count)
    }

    public override func accessibilityInsertionPointLineNumber() -> Int {
        let selected = selectedRange()
        return selected.length == 0 ? accessibilityLine(for: selected.location) : NSNotFound
    }

    public override func accessibilityRange(for index: Int) -> NSRange {
        let source = inputSnapshot
        guard index >= 0, index < source.length else { return NSRange() }
        let start = boundary(source, max(0, index - 128), movingBack: true)
        let end = boundary(source, index + min(128, source.length - index), movingBack: false)
        guard let text = source.string(in: start..<end) else { return NSRange() }
        let characters = text as NSString
        let sequence = characters.rangeOfComposedCharacterSequence(at: index - start)
        if (sequence.location == 0 && start != 0) || (NSMaxRange(sequence) == end - start && end != source.length) {
            return NSRange()
        }
        return NSRange(location: start + sequence.location, length: sequence.length)
    }

    public override func accessibilityRange(for point: NSPoint) -> NSRange {
        guard let window, visibleRect.contains(convert(window.convertPoint(fromScreen: point), from: nil)) else { return NSRange() }
        let offset = characterIndex(for: point)
        let insertion = firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
        if insertion.minY <= point.y && point.y <= insertion.maxY && point.x < insertion.minX && offset > 0 {
            return accessibilityRange(for: offset - 1)
        }
        return accessibilityRange(for: offset)
    }

    public override func isAccessibilitySelectorAllowed(_ selector: Selector) -> Bool {
        switch selector {
        case #selector(setAccessibilityValue(_:)), #selector(setAccessibilitySelectedText(_:)):
            return editingAllowed && !isComposingText
        case #selector(setAccessibilitySelectedTextRange(_:)), #selector(setAccessibilitySelectedTextRanges(_:)):
            return !isComposingText
        default: return super.isAccessibilitySelectorAllowed(selector)
        }
    }

    public override func setAccessibilityValue(_ value: Any?) {
        guard editingAllowed, !isComposingText, let text = value as? String else { return }
        let source = document.snapshot()
        _ = replace(0..<source.length, in: source, with: text)
    }

    public override func setAccessibilitySelectedText(_ value: String?) {
        guard editingAllowed, !isComposingText, let value else { return }
        replaceSelection(with: value)
    }

    public override func setAccessibilitySelectedTextRange(_ range: NSRange) {
        guard !isComposingText else { return }
        _ = setSelection(range)
    }

    public override func setAccessibilitySelectedTextRanges(_ ranges: [NSValue]?) {
        guard let ranges, ranges.count == 1, let value = ranges.first,
              String(cString: value.objCType) == String(cString: NSValue(range: NSRange()).objCType) else { return }
        setAccessibilitySelectedTextRange(value.rangeValue)
    }

    private struct AccessibleRow {
        let line: Int
        let range: Range<Int>
        let top: CGFloat
        let height: CGFloat
        let fragment: WrappedFragment?
        let isBlock: Bool
    }

    private func visitAccessibleRows(in source: RustEditorSnapshot, _ visit: (AccessibleRow) -> Void) {
        let viewport = visibleRect
        guard !viewport.isEmpty else { return }
        var y = viewport.minY
        while y < viewport.maxY {
            if wrapLayout != nil || presentation != nil, displayRow(y: y) == nil { break }
            let line = inputLine(at: y)
            guard let authored = source.line(line) else { break }
            let top = topOfInputLine(line)
            let row: AccessibleRow
            if compositionLayout?.previewLines.contains(line) != true,
               let projected = presentation?.row(forLine: authoredLine(forInputLine: line)), projected.is_block == 1 {
                let endLine = line + projected.end_line - projected.first_line - 1
                guard let last = source.line(endLine) else { break }
                row = AccessibleRow(line: line, range: authored.lowerBound..<last.upperBound, top: top,
                                    height: EditorPresentation.points(projected.height), fragment: nil, isBlock: true)
            } else if let fragments = inputFragments(line: line) {
                let index = fragmentIndex(at: y, top: top, count: fragments.count)
                let fragment = fragments[index]
                let owner = wrapOwner(authoredLine(forInputLine: line))
                let paragraphEnd: Int?
                if let layout = compositionLayout, layout.previewLines.contains(line) {
                    paragraphEnd = layout.foldedParagraph.flatMap { source.line($0.upperBound - 1)?.upperBound }
                } else {
                    paragraphEnd = wrappedParagraphEnds[owner].flatMap { source.line(line + $0 - owner - 1)?.upperBound }
                }
                let stop = index + 1 == fragments.count ? (paragraphEnd ?? authored.upperBound) : fragments[index + 1].source.lowerBound
                row = AccessibleRow(line: line, range: fragment.source.lowerBound..<stop,
                                    top: top + CGFloat(index) * rowHeight, height: rowHeight, fragment: fragment, isBlock: false)
            } else {
                row = AccessibleRow(line: line, range: authored, top: top, height: rowHeight, fragment: nil, isBlock: false)
            }
            let next = row.top + row.height
            guard next > y else { break }
            visit(row)
            y = next
        }
    }

    private func accessibleHorizontalRange(of row: AccessibleRow, in source: RustEditorSnapshot) -> Range<Int> {
        guard !row.isBlock, !wrapsSourceLines, frame.width > visibleRect.width else { return row.range }
        let left = sourceOffset(x: visibleRect.minX, line: row.line, fragment: row.fragment, source: source)
        let right = sourceOffset(x: visibleRect.maxX, line: row.line, fragment: row.fragment, source: source)
        let start = max(row.range.lowerBound, min(left, right))
        var end = min(row.range.upperBound, max(left, right))
        if start < end && end == contentEnd(of: row.range, in: source) { end = row.range.upperBound }
        return start < end ? start..<end : row.range.lowerBound..<row.range.lowerBound
    }

    public override func accessibilityVisibleCharacterRange() -> NSRange {
        let source = inputSnapshot
        var first: Int?, last = 0
        visitAccessibleRows(in: source) { row in
            let exposed = accessibleHorizontalRange(of: row, in: source)
            guard !exposed.isEmpty else { return }
            first = first ?? exposed.lowerBound
            last = exposed.upperBound
        }
        guard let first else { return NSRange() }
        return NSRange(location: first, length: last - first)
    }

    public override func accessibilityFrame(for requested: NSRange) -> NSRect {
        let source = inputSnapshot
        guard let window, let range = inputRange(requested, in: source) else { return .zero }
        if range.isEmpty {
            let rect = inputGeometry(requested, source: source)?.rect ?? .zero
            return rect.intersects(visibleRect) ? window.convertToScreen(convert(rect, to: nil)) : .zero
        }
        var union = NSRect.null
        visitAccessibleRows(in: source) { row in
            let exposed = accessibleHorizontalRange(of: row, in: source)
            let start = max(range.lowerBound, exposed.lowerBound)
            let end = min(range.upperBound, exposed.upperBound)
            guard start < end else { return }
            let rightEdge = visibleRect.maxX - lineInset
            let rect: NSRect
            if row.isBlock {
                rect = NSRect(x: visibleRect.minX + lineInset, y: row.top,
                              width: max(0, visibleRect.width - 2 * lineInset), height: row.height)
            } else {
                let endOfGlyphs = row.fragment?.source.upperBound ?? contentEnd(of: row.range, in: source)
                let first = min(start, endOfGlyphs)
                let last = min(end, endOfGlyphs)
                guard var frame = inputGeometry(NSRange(location: first, length: last - first), source: source)?.rect else { return }
                if end > endOfGlyphs { frame.size.width = max(frame.width, rightEdge - frame.minX) }
                rect = frame
            }
            let visible = rect.intersection(visibleRect)
            if !visible.isEmpty { union = union.union(visible) }
        }
        guard !union.isNull else { return .zero }
        return window.convertToScreen(convert(union, to: nil))
    }

    private func scheduleAccessibilityUpdate(textChanged: Bool = false) {
        accessibilityValueChanged = accessibilityValueChanged || textChanged
        guard !accessibilityUpdatePending else { return }
        accessibilityUpdatePending = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.accessibilityUpdatePending = false
            let textChanged = self.accessibilityValueChanged
            self.accessibilityValueChanged = false
            guard self.window != nil else { return }
            if textChanged { NSAccessibility.post(element: self, notification: .valueChanged) }
            let selection = self.selectedRange()
            if self.lastAccessibilitySelection != selection {
                self.lastAccessibilitySelection = selection
                NSAccessibility.post(element: self, notification: .selectedTextChanged)
            }
        }
    }
    public override func moveWordLeft(_ sender: Any?) {
        moveByWord(backward: true, extending: false)
    }

    public override func moveWordRight(_ sender: Any?) {
        moveByWord(backward: false, extending: false)
    }

    public override func moveWordLeftAndModifySelection(_ sender: Any?) {
        moveByWord(backward: true, extending: true)
    }

    public override func moveWordRightAndModifySelection(_ sender: Any?) {
        moveByWord(backward: false, extending: true)
    }

    private func moveByWord(backward: Bool, extending: Bool) {
        let start = extending ? caret : backward ? sourceSelection.location : NSMaxRange(sourceSelection)
        let target = wordBoundary(from: start, backward: backward, source: document.snapshot())
        if extending, backward ? target < anchor && anchor < caret : caret < anchor && anchor < target {
            anchor = caret
        }
        select(target, extending: extending)
    }

    private func wordBoundary(from origin: Int, backward: Bool, source: RustEditorSnapshot) -> Int {
        // Keep context around each seam and ignore boundaries inferred near the seam.
        let reach = 4096, overlap = 64
        let options: NSString.EnumerationOptions = backward
            ? [.byWords, .reverse, .substringNotRequired] : [.byWords, .substringNotRequired]
        let length = source.length
        let limit = backward ? 0 : length
        var cursor = origin
        while cursor != limit {
            let lower = boundary(source, cursor - min(cursor, backward ? reach : overlap), movingBack: true)
            let upper = boundary(source, cursor + min(length - cursor, backward ? overlap : reach), movingBack: false)
            guard let text = source.string(in: lower..<upper) else { return origin }
            var target: Int?
            (text as NSString).enumerateSubstrings(in: NSRange(location: 0, length: upper - lower), options: options) {
                _, word, _, stop in
                let edge = lower + (backward ? word.location : NSMaxRange(word))
                guard backward ? edge < cursor : edge > cursor else { return }
                target = edge
                stop.pointee = true
            }
            let finalWindow = backward ? lower == 0 : upper == length
            if let target, finalWindow || (backward ? target > lower + overlap / 2 : target < upper - overlap / 2) {
                return target
            }
            if finalWindow { break }
            cursor = backward ? lower + overlap : upper - overlap
        }
        return limit
    }
    public override func moveUp(_ sender: Any?) { moveVertically(up: true, extending: false) }
    public override func moveDown(_ sender: Any?) { moveVertically(up: false, extending: false) }
    public override func moveUpAndModifySelection(_ sender: Any?) { moveVertically(up: true, extending: true) }
    public override func moveDownAndModifySelection(_ sender: Any?) { moveVertically(up: false, extending: true) }

    private func moveVertically(up: Bool, extending: Bool) {
        let source = document.snapshot()
        let start = extending ? caret : up ? sourceSelection.location : NSMaxRange(sourceSelection)
        guard let line = source.line(at: start) else { return }
        let fragments = wrapFragments(at: line)
        let previous = start == caret ? verticalPosition?.fragment : nil
        let index = fragments.map { WrappedFragment.index(at: start, in: $0, preferred: previous) ?? 0 }
        let fragment = index.flatMap { fragments?[$0] }
        let rememberedX = verticalPosition?.x
        var x = rememberedX ?? lineInset
        if rememberedX == nil, let shaped = shapeAtOffset(start, line: line, source: source, fragment: fragment?.source) {
            let local = min(shaped.sourceLength, max(0, start - shaped.sourceStart))
            x = shaped.xOrigin + (fragment?.indent ?? 0)
                + CTLineGetOffsetForStringIndex(shaped.line, shaped.displayOffset(local), nil)
        }
        let top = displayRow(line: line).map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
        var y = top + (CGFloat(index ?? 0) + (up ? -0.5 : 1.5)) * rowHeight
        while y >= 0 {
            let row = displayRow(y: y)
            if row == nil, wrapLayout != nil || presentation != nil { break }
            let next = row?.first_line ?? Int(y / rowHeight)
            guard next < source.lineCount else { break }
            if let block = presentation?.row(forLine: next), block.is_block == 1 {
                let edge = up ? block.top : block.top + block.height
                y = EditorPresentation.points(edge) + (up ? -0.5 : 0.5) * rowHeight
                continue
            }
            let nextFragments = wrapFragments(at: next)
            let nextIndex = row.flatMap { row in
                nextFragments.map { fragmentIndex(at: y, top: EditorPresentation.points(row.top), count: $0.count) }
            }
            let target = sourceOffset(x: x, line: next, fragment: nextIndex.flatMap { nextFragments?[$0] }, source: source)
            select(target, extending: extending, vertical: (x, nextIndex))
            return
        }
        select(up ? 0 : source.length, extending: extending, vertical: (x, nil))
    }
    private var pasteboard: NSPasteboard { privatePasteboard ?? .general }

    private var editingAllowed: Bool {
        #if HICKORY_EDITOR_COLLABORATION
        guard roomAllowsEditing else { return false }
        #endif
        return isEditable && permitsEdit?() != false
    }

    public func validateUserInterfaceItem(_ item: any NSValidatedUserInterfaceItem) -> Bool {
        switch item.action {
        case #selector(undo(_:)): return canReplayUndo(redo: false)
        case #selector(redo(_:)): return canReplayUndo(redo: true)
        case #selector(copy(_:)): return !isComposingText && sourceSelection.length > 0
        case #selector(cut(_:)): return !isComposingText && sourceSelection.length > 0 && editingAllowed
        case #selector(paste(_:)), #selector(pasteAsPlainText(_:)):
            return editingAllowed && pasteboard.availableType(from: [.string]) != nil
        case #selector(selectAll(_:)): return document.snapshot().length > 0
        default: return true
        }
    }

    public func canReplayUndo(redo: Bool) -> Bool {
        guard editingAllowed, !isComposingText else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica, replica.usesLocalHistory {
            return !document.hasSavedPreview && replica.canReplayHistory(undo: !redo)
        }
        #endif
        return redo ? undoManager?.canRedo == true : undoManager?.canUndo == true
    }

    @discardableResult
    public func replayUndo(redo: Bool) -> Bool {
        guard canReplayUndo(redo: redo) else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica, replica.usesLocalHistory {
            var packet: Data?
            let result = applyReplicaChange(replica) {
                guard let update = replica.replayHistory(undo: !redo) else { return -1 }
                guard !update.isEmpty else { return 0 }
                packet = update
                return 1
            }
            guard result > 0, let packet else { return false }
            didEdit?(document.snapshot(), sourceSelection)
            didProduceUpdate?(packet)
            roomSelectionChanged?()
            return true
        }
        #endif
        if redo { undoManager?.redo() } else { undoManager?.undo() }
        return true
    }

    @objc public func undo(_ sender: Any?) { _ = replayUndo(redo: false) }
    @objc public func redo(_ sender: Any?) { _ = replayUndo(redo: true) }

    public override func selectAll(_ sender: Any?) {
        _ = setSelection(NSRange(location: 0, length: document.snapshot().length), reveal: false)
    }

    @objc public func copy(_ sender: Any?) {
        let range = sourceSelection
        guard !isComposingText, range.length > 0,
              let text = document.snapshot().string(in: range.location..<NSMaxRange(range)) else { return }
        _ = writeClipboard(text, to: pasteboard)
    }

    @objc public func cut(_ sender: Any?) {
        let range = sourceSelection
        guard !isComposingText, range.length > 0 else { return }
        let source = document.snapshot()
        let cut = range.location..<NSMaxRange(range)
        guard editingAllowed, let text = source.string(in: cut), writeClipboard(text, to: pasteboard) else { return }
        applySourceInput(cut, in: source, text: "")
    }

    @objc public func paste(_ sender: Any?) {
        guard editingAllowed, let text = pasteboard.string(forType: .string), !text.isEmpty else { return }
        replaceSelection(with: text)
    }

    @objc private func pasteAsPlainText(_ sender: Any?) { paste(sender) }

    private func writeClipboard(_ text: String, to board: NSPasteboard) -> Bool {
        board.clearContents()
        return board.setString(text, forType: .string)
    }

    public override func deleteBackward(_ sender: Any?) {
        if editingAllowed, !isComposingText, handleTypedSourceInput?(nil) == true { return }
        deleteAdjacent(before: true)
    }
    public override func deleteForward(_ sender: Any?) { deleteAdjacent(before: false) }

    private func deleteAdjacent(before: Bool) {
        guard sourceSelection.length == 0 else { replaceSelection(with: ""); return }
        let endpoint = adjacent(before: before)
        applySourceInput(min(endpoint, caret)..<max(endpoint, caret), in: document.snapshot(), text: "")
    }
    private func select(_ offset: Int, extending: Bool = false, vertical: (x: CGFloat?, fragment: Int?)? = nil,
                        reveal: Bool = true) {
        discardComposition()
        verticalPosition = vertical
        caret = offset
        if !extending { anchor = caret }
        if reveal { revealCaret() } else { needsDisplay = true }
        updateBlockViews()
        scheduleAccessibilityUpdate()
        didSelect?(sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        roomSelectionChanged?()
        #endif
    }

    private func revealCaret() {
        if presentation?.paragraphInlineIDs.isEmpty == false { refreshWrap() }
        let source = document.snapshot()
        if let row = source.line(at: caret) {
            var top = CGFloat(row) * rowHeight
            if let projected = displayRow(line: row) {
                if presentation?.row(forLine: row)?.is_block == 1 {
                    presentation = nil
                    resizeDocument()
                    didRevealProjectedSource?()
                } else {
                    top = EditorPresentation.points(projected.top) + caretRowOffset(line: row)
                }
            }
            refreshLongLineWindow(source: source)
            scrollToVisible(NSRect(x: visibleRect.minX, y: top, width: 1, height: rowHeight))
            if wrapsSourceLines, let measured = displayRow(line: row), wrappedLines[wrapOwner(row)] != nil {
                let y = EditorPresentation.points(measured.top) + caretRowOffset(line: row)
                scrollToVisible(NSRect(x: 0, y: y, width: 1, height: rowHeight))
            }
            if !wrapsSourceLines { revealHorizontalCaret(in: source) }
        }
        needsDisplay = true
        scheduleInsertionIndicator()
    }

    private func reserveHorizontalCaret(_ rect: NSRect) {
        let width = rect.maxX + lineInset
        if width > max(viewportWidth, horizontalExtent) {
            horizontalExtent = width
            resizeDocument()
        }
    }

    private func revealHorizontalCaret(in source: RustEditorSnapshot) {
        guard let scroll = enclosingScrollView,
              let rect = inputGeometry(NSRange(location: caret, length: 0), source: source)?.rect else { return }
        reserveHorizontalCaret(rect)
        let clip = scroll.contentView
        let bounds = clip.bounds
        let left = rect.minX - lineInset
        let right = rect.maxX + lineInset
        let x = max(0, left < bounds.minX ? left : max(bounds.minX, right - bounds.width))
        if x != bounds.minX {
            clip.scroll(to: NSPoint(x: x, y: bounds.minY))
            scroll.reflectScrolledClipView(clip)
            // Moving the estimated slice can change its position within the clip.
            // If that puts the caret outside the clip, center the new position.
            if let updated = inputGeometry(NSRange(location: caret, length: 0), source: source)?.rect,
               !updated.intersects(visibleRect) {
                reserveHorizontalCaret(updated)
                let maximum = max(0, frame.width - bounds.width)
                let centered = min(maximum, max(0, updated.midX - bounds.width / 2))
                clip.scroll(to: NSPoint(x: centered, y: clip.bounds.minY))
                scroll.reflectScrolledClipView(clip)
            }
        }
    }

    /// Resolve a previously measured offscreen row for explicit geometry
    /// queries without moving the viewport or growing the visible cache.
    private func wrapFragments(at line: Int) -> [WrappedFragment]? {
        guard let row = wrapLayout?.row(line: line), row.is_block == 1 else { return nil }
        if let cached = wrappedLines[row.first_line] { return cached }
        guard presentation?.row(forLine: row.first_line)?.is_block != 1,
              let units = EditorPresentation.units(rowHeight) else { return nil }
        let source = document.snapshot()
        guard wrapLayout?.matches(source) == true else { return nil }
        let rows: [WrappedFragment]
        if let lines = wrapParagraph(at: row.first_line) {
            let views = lines.flatMap { presentation?.inlineViews[$0] ?? [] }
            rows = measureParagraph(lines, source: source, width: wrapWidth, views: views) ?? []
        } else {
            rows = measureWrap(line: row.first_line, source: source, width: wrapWidth)
        }
        return units * UInt64(rows.count) == row.height ? rows : nil
    }

    private func wrapParagraph(at line: Int) -> Range<Int>? {
        presentation?.paragraph(at: line) ?? provisionalProse?.group(at: line, excluding: [])
    }

    private func continuationOffset(line: Int, caret: Int) -> CGFloat {
        let index = wrapFragments(at: line).flatMap { WrappedFragment.index(at: caret, in: $0) } ?? 0
        return CGFloat(index) * rowHeight
    }

    private func caretRowOffset(line: Int) -> CGFloat {
        if let preferred = verticalPosition?.fragment, let rows = wrappedLines[wrapOwner(line)],
           let index = WrappedFragment.index(at: caret, in: rows, preferred: preferred) {
            return CGFloat(index) * rowHeight
        }
        return continuationOffset(line: line, caret: caret)
    }

    private func replaceSelection(with text: String) {
        let selection = sourceSelection
        applySourceInput(selection.location..<NSMaxRange(selection), in: document.snapshot(), text: text)
    }

    @discardableResult
    private func applySourceInput(_ range: Range<Int>, in base: RustEditorSnapshot, text: String,
                                  selection: NSRange? = nil, undoSelection: NSRange? = nil) -> Bool {
        guard editingAllowed, !range.isEmpty || !text.isEmpty else { return false }
        if let handleSourceInput {
            guard base.matches(document.snapshot()) else { return false }
            let caret = selection.flatMap { $0.length == 0 ? $0.location : nil }
            if handleSourceInput(range, text, caret) { return true }
        }
        return applyEdit(range, in: base, text: text, restoring: selection, preserveViewport: false,
                         undoSelection: undoSelection)
    }

    @discardableResult
    public func replace(_ range: Range<Int>, in base: RustEditorSnapshot, with text: String,
                        selection: NSRange? = nil, preserveViewport: Bool = false) -> Bool {
        applyEdit(range, in: base, text: text, restoring: selection, preserveViewport: preserveViewport)
    }

    // Preserve the reading projection during the input transaction, not
    // after the asynchronous markup scan. Only the touched paragraph needs
    // local classification; unrelated paragraphs translate by the line delta.
    private func visibleProseAfterEdit(_ range: Range<Int>, in base: RustEditorSnapshot,
                                       removed: String, inserted: String) -> (paragraphs: [Range<Int>], prefixes: [Int: Int]) {
        guard wrapsSourceLines, !wrappedParagraphEnds.isEmpty else { return ([], [:]) }
        let delta = inserted.utf16.filter { $0 == 10 }.count - removed.utf16.filter { $0 == 10 }.count
        let previousPrefixes = (presentation?.proseIndex ?? provisionalProse)?.prefixes ?? [:]
        var retained: [Range<Int>] = []
        var prefixes: [Int: Int] = [:]
        func retain(_ lines: Range<Int>, shifting shift: Int) {
            retained.append((lines.lowerBound + shift)..<(lines.upperBound + shift))
            for line in lines.dropFirst() {
                prefixes[line + shift] = previousPrefixes[line]
            }
        }
        for first in wrappedParagraphEnds.keys.sorted() {
            guard let end = wrappedParagraphEnds[first], end - first > 1,
                  let head = base.line(first), let tail = base.line(end - 1) else { continue }
            let span = head.lowerBound..<tail.upperBound
            if span.upperBound <= range.lowerBound { retain(first..<end, shifting: 0); continue }
            if range.upperBound < span.lowerBound { retain(first..<end, shifting: delta); continue }
            guard span.lowerBound <= range.lowerBound, range.upperBound < span.upperBound,
                  let original = base.string(in: span), original.utf16.count + inserted.utf16.count <= 8192 else { continue }
            let fresh = (original as NSString).replacingCharacters(in: NSRange(location: range.lowerBound - span.lowerBound, length: range.count), with: inserted)
            let prose = EditorMarkdownProse(fresh)
            retained += prose.paragraphs.map { (first + $0.lowerBound)..<(first + $0.upperBound) }
            for (line, length) in prose.prefixes { prefixes[first + line] = length }
        }
        return (retained, prefixes)
    }

    private func applyEdit(_ range: Range<Int>, in base: RustEditorSnapshot,
                           text: String, restoring selection: NSRange?, preserveViewport: Bool,
                           undoSelection: NSRange? = nil) -> Bool {
        guard editingAllowed, !range.isEmpty || !text.isEmpty,
              let before = base.string(in: range) else { return false }
        let retainedProse = visibleProseAfterEdit(range, in: base, removed: before, inserted: text)
        let clip = preserveViewport ? enclosingScrollView?.contentView : nil
        let origin = clip?.bounds.origin ?? .zero
        let projected = clip.flatMap { _ in displayRow(y: origin.y) }
        let firstLine = projected?.first_line ?? Int(floor(origin.y / rowHeight))
        let firstTop = projected.map { EditorPresentation.points($0.top) } ?? CGFloat(firstLine) * rowHeight
        let firstOffset = clip == nil ? nil : base.line(firstLine)?.lowerBound
        guard let update = document.replace(range, in: base, with: text) else { return false }
        discardComposition()
        let previousSelection = undoSelection ?? sourceSelection
        let current = document.snapshot()
        provisionalProse = retainedProse.paragraphs.isEmpty ? nil : EditorProseIndex(
            source: current, paragraphs: retainedProse.paragraphs, prefixes: retainedProse.prefixes)
        let inserted = range.lowerBound..<(range.lowerBound + text.utf16.count)
        if !usesReplicaUndo {
            undoManager?.registerUndo(withTarget: self) { view in
                MainActor.assumeIsolated {
                    _ = view.applyEdit(inserted, in: view.document.snapshot(), text: before,
                                       restoring: previousSelection, preserveViewport: preserveViewport)
                }
            }
        }
        let nextSelection = selection ?? NSRange(location: inserted.upperBound, length: 0)
        updateSelection(nextSelection, in: current)
        if let presentation {
            self.presentation = presentation.rebased(after: [EditorReplacement(range: range, text: text)],
                                                      onto: current, rowHeight: rowHeight, selection: nextSelection,
                                                      visibleProse: retainedProse.paragraphs,
                                                      visiblePrefixes: retainedProse.prefixes)
        }
        foreground = nil
        resizeDocument()
        if let clip, let firstOffset {
            let moved = firstOffset < range.lowerBound ? firstOffset
                : firstOffset < range.upperBound ? range.lowerBound : firstOffset + inserted.count - range.count
            if let first = current.line(at: moved) {
                let row = displayRow(line: first)
                let top = row.map { EditorPresentation.points($0.top) } ?? CGFloat(first) * rowHeight
                let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
                let within = min(height - 1, max(0, origin.y - firstTop))
                clip.scroll(to: NSPoint(x: origin.x, y: min(top + within, max(0, frame.height - clip.bounds.height))))
                enclosingScrollView?.reflectScrolledClipView(clip)
            }
        } else {
            revealCaret()
        }
        scheduleAccessibilityUpdate(textChanged: true)
        didEdit?(current, sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty { didProduceUpdate?(update) }
        roomSelectionChanged?()
        #else
        _ = update
        #endif
        return true
    }

    /// Replace sorted source ranges as one edit with native Undo and Redo.
    @discardableResult
    public func replaceBatch(_ edits: [EditorReplacement], in base: RustEditorSnapshot,
                             selection: NSRange? = nil, preserveViewport: Bool = false) -> Bool {
        guard editingAllowed, !isComposingText, !edits.isEmpty, base.matches(document.snapshot()) else { return false }
        var forward: [EditorReplacement] = [], inverse: [EditorReplacement] = []
        let length = base.length
        var through = 0, delta = 0
        for edit in edits {
            guard edit.range.lowerBound >= through, edit.range.upperBound <= length,
                  let previous = base.string(in: edit.range) else { return false }
            through = edit.range.upperBound
            if previous.utf8.elementsEqual(edit.text.utf8) { continue }
            let (start, startOverflow) = edit.range.lowerBound.addingReportingOverflow(delta)
            let (end, endOverflow) = start.addingReportingOverflow(edit.text.utf16.count)
            guard !startOverflow, !endOverflow, start >= 0 else { return false }
            forward.append(edit)
            inverse.append(EditorReplacement(range: start..<end, text: previous))
            delta = end - edit.range.upperBound
        }
        guard let first = inverse.first else {
            return selection.map { setSelection($0) } ?? true
        }
        let previousSelection = sourceSelection
        let nextSelection = selection ?? NSRange(location: first.range.upperBound, length: 0)
        guard applyReviewedReplacements(forward, in: base, selection: nextSelection, preserveViewport: preserveViewport) else { return false }
        if !usesReplicaUndo, let manager = undoManager {
            let undoEdits = inverse
            let beginGroup = !manager.isUndoing && !manager.isRedoing
            if beginGroup { manager.beginUndoGrouping() }
            manager.registerUndo(withTarget: self) { view in
                MainActor.assumeIsolated {
                    _ = view.replaceBatch(undoEdits, in: view.document.snapshot(), selection: previousSelection,
                                          preserveViewport: preserveViewport)
                }
            }
            if beginGroup { manager.endUndoGrouping() }
        }
        return true
    }

    /// The host owns undo for this reviewed batch.
    public func applyReviewedReplacements(_ edits: [EditorReplacement], in base: RustEditorSnapshot,
                                          selection: NSRange, preserveViewport: Bool = false) -> Bool {
        guard editingAllowed, !isComposingText, !edits.isEmpty else { return false }
        var length = base.length
        for edit in edits {
            guard edit.range.lowerBound >= 0, edit.range.upperBound <= base.length else { return false }
            let (next, overflow) = length.addingReportingOverflow(edit.text.utf16.count - edit.range.count)
            guard !overflow else { return false }
            length = next
        }
        guard selection.location >= 0, selection.location <= length,
              selection.length >= 0, selection.length <= length - selection.location else { return false }
        let clip = preserveViewport ? enclosingScrollView?.contentView : nil
        let origin = clip?.bounds.origin ?? .zero
        let row = clip.flatMap { _ in displayRow(y: origin.y) }
        let line = row?.first_line ?? Int(floor(origin.y / rowHeight))
        let top = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
        let anchorOffset = clip == nil ? nil : base.line(line)?.lowerBound

        guard let update = document.replace(edits, in: base) else { return false }
        let current = document.snapshot()
        updateSelection(selection, in: current)
        presentation = presentation?.rebased(after: edits, onto: current, rowHeight: rowHeight, selection: selection)
        foreground = nil
        resizeDocument()
        if let clip, let anchorOffset {
            var delta = 0
            for edit in edits {
                if anchorOffset < edit.range.lowerBound { break }
                if anchorOffset < edit.range.upperBound {
                    delta += edit.range.lowerBound - anchorOffset
                    break
                }
                delta += edit.text.utf16.count - edit.range.count
            }
            if let line = current.line(at: anchorOffset + delta) {
                let row = displayRow(line: line)
                let destination = row.map { EditorPresentation.points($0.top) } ?? CGFloat(line) * rowHeight
                let height = row.map { EditorPresentation.points($0.height) } ?? rowHeight
                let offset = min(max(0, origin.y - top), max(0, height - 1))
                let y = min(destination + offset, max(0, frame.height - clip.bounds.height))
                clip.scroll(to: NSPoint(x: origin.x, y: y))
                enclosingScrollView?.reflectScrolledClipView(clip)
            }
        } else {
            revealCaret()
        }
        scheduleAccessibilityUpdate(textChanged: true)
        didEdit?(current, sourceSelection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty { didProduceUpdate?(update) }
        roomSelectionChanged?()
        #else
        _ = update
        #endif
        return true
    }

    private func adjacent(before: Bool) -> Int {
        let snapshot = document.snapshot()
        let begin = boundary(snapshot, max(0, caret - 128), movingBack: true)
        let end = boundary(snapshot, min(snapshot.length, caret + 128), movingBack: false)
        let unit = before ? caret - 1 : caret
        guard unit >= begin, unit < end, let text = snapshot.string(in: begin..<end) else { return caret }
        let characters = text as NSString
        let index = unit - begin
        let sequence: NSRange
        // Foundation reports CR and LF separately here. AppKit treats the pair as one step.
        if characters.character(at: index) == 13, index + 1 < characters.length, characters.character(at: index + 1) == 10 {
            sequence = NSRange(location: index, length: 2)
        } else if characters.character(at: index) == 10, index > 0, characters.character(at: index - 1) == 13 {
            sequence = NSRange(location: index - 1, length: 2)
        } else {
            sequence = characters.rangeOfComposedCharacterSequence(at: index)
        }
        if before, sequence.location == 0, begin != 0 { return caret }
        if !before, NSMaxRange(sequence) == end - begin, end != snapshot.length { return caret }
        return begin + (before ? sequence.location : NSMaxRange(sequence))
    }

    private func boundary(_ snapshot: RustEditorSnapshot, _ offset: Int, movingBack: Bool) -> Int {
        snapshot.line(at: offset) == nil ? offset + (movingBack ? -1 : 1) : offset
    }

    private static func revealsInline(_ view: EditorInlineView, selection: NSRange) -> Bool {
        selection.location < view.range.upperBound && NSMaxRange(selection) > view.range.lowerBound
    }

    private func measuredInlineWidth(_ view: EditorInlineView, revealed: Bool) -> CGFloat? {
        revealed ? nil : inlineSizes[view.id]?.width
    }

    private func projectText(_ styled: NSMutableAttributedString, sourceText: String, sourceStart: Int,
                             foldEndings: Bool, source: RustEditorSnapshot, draft: MarkedComposition?,
                             views: [EditorInlineView], selection: NSRange?, measuring: Bool)
        -> ([(source: Range<Int>, display: Int)], [(EditorInlineView, Int, Int)]) {
        var endings: [Range<Int>] = []
        if foldEndings {
            let prefixes = (presentation?.proseIndex ?? provisionalProse)?.prefixes ?? [:]
            var offset = 0
            for character in sourceText {
                let end = offset + character.utf16.count
                if character == "\r\n" || character == "\n" || character == "\r" {
                    let line = source.line(at: sourceStart + end)
                    let prefix = line.flatMap { line -> Int? in
                        if let draft {
                            guard let original = draft.sourceLines(forPreviewLine: line).first,
                                  let range = draft.base.line(original),
                                  let length = prefixes[original], length > 0,
                                  draft.previewRange(forUnedited: range.lowerBound..<(range.lowerBound + length))?.lowerBound
                                    == sourceStart + end else { return nil }
                            return length
                        }
                        return prefixes[line]
                    } ?? 0
                    endings.append(offset..<min(styled.length, end + prefix))
                }
                offset = end
            }
        }
        var replacements: [(source: Range<Int>, display: Int)] = []
        var positions: [(EditorInlineView, Int, Int)] = []
        var removed = 0, nextEnding = 0
        func replace(_ range: Range<Int>, with text: NSAttributedString) {
            let display = range.lowerBound - removed
            styled.replaceCharacters(in: NSRange(location: display, length: range.count), with: text)
            replacements.append((range, display))
            removed += range.count - 1
        }
        // Interleave the two replacements in source order. Both shaping and
        // hit testing then use the same index after a folded CRLF and a widget.
        func fold(before end: Int) {
            while nextEnding < endings.count, endings[nextEnding].lowerBound < end {
                let ending = endings[nextEnding]
                let attributes = styled.attributes(at: ending.lowerBound - removed, effectiveRange: nil)
                replace(ending, with: NSAttributedString(string: " ", attributes: attributes))
                nextEnding += 1
            }
        }
        for view in views {
            let local = (view.range.lowerBound - sourceStart)..<(view.range.upperBound - sourceStart)
            fold(before: local.lowerBound)
            // A malformed view cannot consume a paragraph's line ending.
            guard nextEnding == endings.count || endings[nextEnding].lowerBound >= local.upperBound else { continue }
            let start = local.lowerBound - removed
            let revealed = selection.map { Self.revealsInline(view, selection: $0) } ?? false
            if revealed && !measuring { continue }
            // Keep an equation atomic before its native measurement arrives
            // and while the user reads its literal source.
            let fallback = { () -> CGFloat in
                literalInlineWidth(styled, range: NSRange(location: start, length: local.count))
            }
            let width = measuredInlineWidth(view, revealed: revealed) ?? (measuring ? fallback() : nil)
            if let width, let run = inlineRun(width: width) {
                let placeholder = NSAttributedString(string: "\u{FFFC}", attributes: [
                    NSAttributedString.Key(kCTRunDelegateAttributeName as String): run,
                    .foregroundColor: NSColor.clear,
                ])
                replace(local, with: placeholder)
                positions.append((view, start, start + 1))
            } else {
                positions.append((view, start, start + local.count))
            }
        }
        fold(before: Int.max)
        return (replacements, positions)
    }

    // A revision fixes each paragraph's inline view order. Compare the widths
    // in that order. A revealed or still-unmeasured attachment falls back to
    // its literal source width. Marked text stays outside the source cache.
    private func wrapMeasurement(for key: WrapMeasurementKey?, inlineWidths: [CGFloat?] = [],
                                 shape: () -> WrapMeasurements?) -> WrapMeasurements? {
        if let key, let cached = wrapMeasurements[key] {
            if cached.inlineWidths == inlineWidths { return cached }
            wrapMeasurements.removeValue(forKey: key)
            wrapMeasurementUnits -= cached.sourceUnits
        }
        guard let measured = shape() else { return nil }
        if let key, measured.sourceUnits <= Self.wrapMeasurementUnitLimit - wrapMeasurementUnits {
            wrapMeasurements[key] = measured
            wrapMeasurementUnits += measured.sourceUnits
        }
        return measured
    }

    private func measureParagraph(_ lines: Range<Int>, source: RustEditorSnapshot, width: CGFloat,
                                  views: [EditorInlineView], draft: MarkedComposition? = nil,
                                  reuse: Bool = false) -> [WrappedFragment]? {
        guard let limit = EditorPresentation.units(width).flatMap(UInt32.init(exactly:)), limit > 0 else { return nil }
        let key: WrapMeasurementKey? = reuse && draft == nil ? .paragraph(lines.lowerBound) : nil
        let selection = draft == nil ? sourceSelection : nil
        let inlineWidths = views.map { view in
            measuredInlineWidth(view, revealed: selection.map { Self.revealsInline(view, selection: $0) } ?? false)
        }
        let measurement = wrapMeasurement(for: key, inlineWidths: inlineWidths) {
            guard let first = source.line(lines.lowerBound), let last = source.line(lines.upperBound - 1),
                  last.upperBound - first.lowerBound <= EditorProseIndex.wrapUnitLimit,
                  var authored = source.string(in: first.lowerBound..<last.upperBound) else { return nil }
            if authored.last?.isNewline == true { authored.removeLast() }
            let styled = NSMutableAttributedString(string: authored, attributes: [.font: font])
            if let draft, let presentation {
                draft.style(styled, start: first.lowerBound, presentation: presentation)
            } else {
                presentation?.style(styled, sourceStart: first.lowerBound)
            }
            let end = first.lowerBound + styled.length
            let nearby = views.filter { $0.range.upperBound <= end }
            let (replacements, _) = projectText(styled, sourceText: authored, sourceStart: first.lowerBound,
                                                foldEndings: true, source: source, draft: draft,
                                                views: nearby, selection: selection, measuring: true)
            let projection = ShapedEditorLine(line: CTLineCreateWithAttributedString(styled), xOrigin: 0,
                                              sourceStart: first.lowerBound, sourceLength: authored.utf16.count,
                                              replacements: replacements, inlineFrames: [])
            return WrapMeasurements(text: styled.string, projection: projection, inlineWidths: inlineWidths)
        }
        guard let measurement else { return nil }
        if measurement.width <= width {
            let source = measurement.projection.sourceStart
            return [WrappedFragment(source: source..<(source + measurement.projection.sourceLength), indent: 0)]
        }
        return measureRows(measurement, limit: limit, code: false)
    }

    private func measureWrap(line: Int, source: RustEditorSnapshot, width: CGFloat, draft: MarkedComposition? = nil,
                             reuse: Bool = false) -> [WrappedFragment] {
        guard let limit = EditorPresentation.units(width).flatMap(UInt32.init(exactly:)), limit > 0 else { return [] }
        let key: WrapMeasurementKey? = reuse && draft == nil ? .line(line) : nil
        guard let range = source.line(line), !range.isEmpty, range.count <= EditorProseIndex.wrapUnitLimit else { return [] }
        let measurement = wrapMeasurement(for: key) {
            guard var text = source.string(in: range) else { return nil }
            if text.last?.isNewline == true { text.removeLast() }
            let styled = NSMutableAttributedString(string: text, attributes: [.font: font])
            if let presentation {
                if let draft { draft.style(styled, start: range.lowerBound, presentation: presentation) }
                else { presentation.style(styled, sourceStart: range.lowerBound) }
            }
            let projection = ShapedEditorLine(line: CTLineCreateWithAttributedString(styled), xOrigin: 0,
                                              sourceStart: range.lowerBound, sourceLength: styled.length,
                                              replacements: [], inlineFrames: [])
            return WrapMeasurements(text: text, projection: projection)
        }
        guard let measurement, measurement.width > width else { return [] }
        let code = presentation?.codeLines.contains(draft.flatMap {
            $0.sourceLines(forPreviewLine: line).first ?? $0.base.line(at: $0.sourceRange.lowerBound)
        } ?? line) == true
        let ending = (range.lowerBound + measurement.projection.sourceLength)..<range.upperBound
        let window = draft == nil ? codeWrapScope(at: line, source: source).map { scope in
            scope.window(range, endingBytes: source.string(in: ending)?.utf8.count ?? 0)
        } : nil
        return measureRows(measurement, limit: limit, code: code, codeWindow: window)
    }

    private func codeWrapScope(at line: Int, source: RustEditorSnapshot) -> CodeWrapScope? {
        guard let presentation, let region = presentation.codeWrapRegion(at: line, source: source),
              region.lines.count > 1 else { return nil }
        if region.source.count <= CodeWrapRegion.immediateUnitLimit {
            return presentation.immediateCodeScope(region, source: source)
        }
        return largeCodeScope?.region == region && !codeScopeNeedsLayout ? largeCodeScope?.scope : nil
    }

    private func resetLargeCodeScope() {
        largeCodeScopeRequest?.task.cancel()
        largeCodeScopeRequest = nil
        largeCodeScope = nil
        codeScopeNeedsLayout = false
    }

    private func prepareLargeCodeScope(_ region: CodeWrapRegion?, source: RustEditorSnapshot) {
        if let region, largeCodeScopeRequest?.region == region { return }
        largeCodeScopeRequest?.task.cancel()
        largeCodeScopeRequest = nil
        guard let region, largeCodeScope?.region != region, window != nil else { return }
        let id = UUID(), generation = presentationGeneration, worker = largeCodeScopeWorker
        let task = Task.detached(priority: .utility) { [weak self] in
            try? await Task.sleep(for: .milliseconds(50))
            guard !Task.isCancelled else { return }
            let scope = await worker.index(region, source: source)
            guard !Task.isCancelled else { return }
            await self?.installLargeCodeScope(scope, region: region, request: id, generation: generation, source: source)
        }
        largeCodeScopeRequest = (id, region, task)
    }

    private func installLargeCodeScope(_ scope: CodeWrapScope?, region: CodeWrapRegion, request: UUID,
                                       generation: UInt64, source: RustEditorSnapshot) {
        guard largeCodeScopeRequest?.id == request, presentationGeneration == generation,
              source.matches(document.snapshot()) else { return }
        largeCodeScopeRequest = nil
        largeCodeScope = (region, scope)
        codeScopeNeedsLayout = scope != nil
        if codeScopeNeedsLayout && composition == nil { updateBlockViews() }
    }

    private func longWrapInput(line: Int, range: Range<Int>, selection: NSRange) -> LongWrapInput? {
        let views = presentation?.inlineViews[line] ?? []
        let code = presentation?.codeLines.contains(line) == true
        let maximum = code && !views.isEmpty ? Self.wholeLineWrapLimit : Self.largeLineWrapLimit
        guard range.count <= maximum, views.count <= Self.longWrapAttachmentLimit else { return nil }
        let attachments = views.map { view in
            LongWrapInput.Attachment(source: view.range,
                width: measuredInlineWidth(view, revealed: Self.revealsInline(view, selection: selection)))
        }
        return LongWrapInput(line: line, range: range, code: code, attachments: attachments)
    }

    // Keep a viewport-sized set of measurements across width changes and one
    // recent whole line across source revisions. Retain its exact text,
    // relative font runs and attachment geometry, with no old source snapshot.
    // Larger lines still shape in windows whose starts depend on the row breaks.
    // Their immutable lexical index survives a width change, and the existing
    // source and presentation invalidation retires it even for same-size edits.
    // Publish the leading result before measuring the rest. Its new height
    // can fill the viewport and remove the following lines from the request.
    private func prepareLongWrap(_ candidates: [LongWrapInput],
                                 source: RustEditorSnapshot, width: CGFloat) {
        if longWrapRequest?.inputs == candidates { return }
        longWrapRequest?.task.cancel()
        longWrapRequest = nil
        guard !candidates.isEmpty, let limit = EditorPresentation.units(width).flatMap(UInt32.init(exactly:)), limit > 0 else { return }
        let id = UUID(), font = horizontalFont, styles = presentation?.wrapStyles
        let cached = longWrapGeometry
        let recent = recentLongWrapMeasurement
        let recentLarge = recentLargeWraps.last
        let codeScopes = Dictionary(uniqueKeysWithValues: candidates.compactMap { input in
            input.code && input.attachments.isEmpty
                ? codeWrapScope(at: input.line, source: source).map { (input.line, $0) }
                : nil
        })
        let task = Task.detached(priority: .utility) { [weak self] in
            var results: [MeasuredLongWrap] = []
            for (index, input) in candidates.enumerated() {
                guard !Task.isCancelled else { return }
                let live = cached[input.line]
                let scope = codeScopes[input.line]
                let fragments: [WrappedFragment]
                let measurement: LongWrapMeasurement?
                let codeIndex: LongCodeWrapIndex?
                if let live, live.input == input {
                    fragments = Self.wrapMeasuredLongLine(live, limit: limit, pointSize: CTFontGetSize(font.core), scope: scope)
                    measurement = live
                    codeIndex = nil
                } else {
                    let indexed = recentLarge?.result.input == input ? recentLarge?.codeIndex : nil
                    (fragments, measurement, codeIndex) = Self.measureLongWrap(input, source: source, font: font,
                        styles: styles, limit: limit, cached: live ?? recent, codeIndex: indexed, scope: scope)
                }
                let result: MeasuredLongWrap = (LongWrapResult(request: id, input: input, fragments: fragments), measurement, codeIndex)
                if index == 0, candidates.count > 1 {
                    let remaining = Array(candidates.dropFirst())
                    guard await self?.installLongWrap([result], remaining: remaining, request: id,
                                                      source: source, width: width) == true else { return }
                } else {
                    results.append(result)
                }
            }
            _ = await self?.installLongWrap(results, remaining: [], request: id, source: source, width: width)
        }
        longWrapRequest = (id, candidates, task)
    }

    private func installLongWrap(_ results: [MeasuredLongWrap], remaining: [LongWrapInput],
                                 request: UUID, source: RustEditorSnapshot, width: CGFloat) -> Bool {
        guard !Task.isCancelled, longWrapRequest?.id == request,
              wrapWidth == width, source.matches(document.snapshot()) else { return false }
        if remaining.isEmpty { longWrapRequest = nil }
        else { longWrapRequest?.inputs = remaining }
        for (row, _, codeIndex) in results {
            longWrapRows[row.input.line] = row
            longWrapGeometry.removeValue(forKey: row.input.line)
            if row.input.range.count > Self.wholeLineWrapLimit, row.fragments.count > 1 {
                if recentLargeWraps.first?.result.input != row.input { recentLargeWraps.removeAll() }
                recentLargeWraps.removeAll { $0.width == width }
                recentLargeWraps.append((width, row, codeIndex))
                if recentLargeWraps.count > 2 { recentLargeWraps.removeFirst() }
            }
        }
        var available = Self.longWrapViewportBudget - longWrapGeometry.values.reduce(0) { $0 + $1.input.range.count }
        for (row, measurement, _) in results {
            if let measurement, row.input.range.count <= available {
                longWrapGeometry[row.input.line] = measurement
                recentLongWrapMeasurement = measurement
                available -= row.input.range.count
            }
        }
        updateBlockViews()
        return longWrapRequest?.id == request
    }

    private nonisolated static func measureLongWrap(_ input: LongWrapInput, source: RustEditorSnapshot,
                                                    font: HorizontalFont, styles: EditorWrapStyles?,
                                                    limit: UInt32, cached: LongWrapMeasurement?, codeIndex: LongCodeWrapIndex?,
                                                    scope: CodeWrapScope?)
        -> ([WrappedFragment], LongWrapMeasurement?, LongCodeWrapIndex?) {
        let pointSize = CTFontGetSize(font.core)
        let range = input.range
        guard var text = source.string(in: range) else { return ([], nil, nil) }
        let endingBytes = text.last.flatMap { $0.isNewline ? String($0).utf8.count : nil } ?? 0
        if endingBytes > 0 { text.removeLast() }
        if range.count <= wholeLineWrapLimit {
            let fonts: [EditorWrapStyles.FontRun]
            do { fonts = try styles?.fontRuns(start: range.lowerBound, length: text.utf16.count) ?? [] }
            catch { return ([], nil, nil) }
            let geometry: WrapGeometry
            if let cached, cached.matches(input, text: text, fonts: fonts) {
                geometry = cached.geometry
            } else if let measured = measureLongWrapChunk(text, start: range.lowerBound,
                       attachments: input.attachments[...], font: font, style: { styled in
                for run in fonts { styled.addAttribute(.font, value: run.font, range: run.range) }
            }) {
                geometry = measured
            } else { return ([], nil, nil) }
            let measurement = LongWrapMeasurement(input: input, text: text, fonts: fonts, geometry: geometry,
                                                  endingBytes: endingBytes)
            return (wrapMeasuredLongLine(measurement, limit: limit, pointSize: pointSize, scope: scope), measurement, nil)
        }
        let indexed = input.code && scope == nil ? (codeIndex ?? LongCodeWrapIndex(text)) : nil
        let window = scope?.window(range, endingBytes: endingBytes)
            ?? indexed.map { CodeWrapWindow(index: $0, range: 0..<text.utf16.count, indent: nil) }
        guard !input.code || window != nil else { return ([], nil, nil) }
        let rows = measureLargeLine(text as NSString, start: range.lowerBound, attachments: input.attachments,
                                    font: font, styles: styles, limit: limit, codeWindow: window)
        return (rows, nil, indexed)
    }

    private nonisolated static func wrapMeasuredLongLine(_ measurement: LongWrapMeasurement,
                                                         limit: UInt32, pointSize: CGFloat,
                                                         scope: CodeWrapScope?) -> [WrappedFragment] {
        let geometry = measurement.geometry
        let window = scope?.window(measurement.input.range, endingBytes: measurement.endingBytes)
        let rows = wrapLongGeometry(geometry, limit: limit, code: measurement.input.code, pointSize: pointSize,
                                    codeWindow: window)
        let shift = measurement.input.range.lowerBound - geometry.sourceStart
        guard shift != 0 else { return rows }
        return rows.map {
            WrappedFragment(source: ($0.source.lowerBound + shift)..<($0.source.upperBound + shift), indent: $0.indent)
        }
    }

    private nonisolated static func measureLargeLine(_ text: NSString, start: Int,
                                                     attachments: [LongWrapInput.Attachment],
                                                     font: HorizontalFont, styles: EditorWrapStyles?,
                                                     limit: UInt32, codeWindow: CodeWrapWindow?) -> [WrappedFragment] {
        let length = text.length
        var offset = 0
        var codeIndent: UInt32?
        var result: [WrappedFragment] = []
        while offset < length {
            guard !Task.isCancelled else { return [] }
            let remaining = attachments.drop { $0.source.upperBound <= start + offset }
            var end = min(length, offset + largeLineShapeWindow)
            if let codeWindow, end < length {
                let origin = codeWindow.range.lowerBound
                end = hick_editor_code_wrap_window_end(codeWindow.index.handle, origin + end) - origin
            } else if codeWindow == nil, end < length {
                end = text.rangeOfComposedCharacterSequence(at: end).location
                if let crossing = remaining.first(where: { $0.source.upperBound > start + end }),
                   crossing.source.lowerBound < start + end {
                    end = crossing.source.lowerBound - start
                }
            }
            guard end > offset else { return [] }
            let chunk = text.substring(with: NSRange(location: offset, length: end - offset))
            let views = remaining.prefix { $0.source.upperBound <= start + end }
            let window = codeWindow.map { window in
                let origin = window.range.lowerBound
                let final = end == length
                let upper = final ? window.range.upperBound : origin + end
                return CodeWrapWindow(index: window.index, range: (origin + offset)..<upper,
                                      indent: codeIndent, endingBytes: final ? window.endingBytes : 0)
            }
            guard let geometry = measureLongWrapChunk(chunk, start: start + offset, attachments: views, font: font,
                style: { try styles?.apply(to: $0, start: start + offset) }) else { return [] }
            let rows = wrapLongGeometry(geometry, limit: limit, code: window != nil,
                                        pointSize: CTFontGetSize(font.core), codeWindow: window)
            guard !rows.isEmpty else { return [] }
            let final = end == length
            let commit = final ? rows.count : max(1, rows.count - 8)
            guard result.count + commit <= largeLineRowLimit else { return [] }
            result.append(contentsOf: rows.prefix(commit))
            if final { return result }
            // Re-shape the uncommitted rows with the next window. A long
            // cluster, an unusual viewport, or missing metrics can leave no
            // complete row to commit. In that case keep the readable fallback.
            guard rows.indices.contains(commit), rows[commit].source.lowerBound > start + offset else { return [] }
            if window != nil, codeIndent == nil {
                codeIndent = EditorPresentation.units(rows[1].indent).flatMap(UInt32.init(exactly:))
            }
            offset = rows[commit].source.lowerBound - start
        }
        return result
    }

    private nonisolated static func measureLongWrapChunk(_ text: String, start: Int,
                                                         attachments: ArraySlice<LongWrapInput.Attachment>,
                                                         font: HorizontalFont, style: (NSMutableAttributedString) throws -> Void) -> WrapGeometry? {
        let styled = NSMutableAttributedString(string: text, attributes: [.font: font.core])
        do { try style(styled) } catch { return nil }
        let sourceLength = styled.length
        var replacements: [(source: Range<Int>, display: Int)] = []
        var removed = 0
        for attachment in attachments {
            guard !Task.isCancelled else { return nil }
            let local = (attachment.source.lowerBound - start)..<(attachment.source.upperBound - start)
            guard local.upperBound <= sourceLength else { continue }
            let display = local.lowerBound - removed
            let runRange = NSRange(location: display, length: local.count)
            let width = attachment.width ?? literalInlineWidth(styled, range: runRange)
            guard let run = inlineRun(width: width) else { return nil }
            let placeholder = NSAttributedString(string: "\u{FFFC}", attributes: [
                NSAttributedString.Key(kCTRunDelegateAttributeName as String): run,
            ])
            styled.replaceCharacters(in: runRange, with: placeholder)
            replacements.append((local, display))
            removed += local.count - 1
        }
        let projection = ShapedEditorLine(line: CTLineCreateWithAttributedString(styled), xOrigin: 0,
                                          sourceStart: start, sourceLength: sourceLength,
                                          replacements: replacements, inlineFrames: [])
        return wrapGeometry(styled.string, projection: projection)
    }

    private nonisolated static func wrapLongGeometry(_ geometry: WrapGeometry, limit: UInt32, code: Bool,
                                                      pointSize: CGFloat, codeWindow: CodeWrapWindow? = nil) -> [WrappedFragment] {
        let rows = measureRows(geometry, limit: limit, code: code, pointSize: pointSize, codeWindow: codeWindow)
        // The normal draw path shapes a full fragment. A single overwide token
        // must not turn that into a large synchronous text read and glyph pass.
        return rows.allSatisfy { $0.source.count <= EditorProseIndex.wrapUnitLimit } ? rows : []
    }

    private nonisolated static func wrapGeometry(_ text: String, projection: ShapedEditorLine) -> WrapGeometry? {
        let shaped = projection.line
        let units = text.utf16.count
        guard units <= Int(Int32.max) else { return nil }
        var advances = [CGFloat](repeating: 0, count: units + 1)
        var copiedIndices: [CFIndex] = []
        var copiedSizes: [CGSize] = []
        let entireRun = CFRange(location: 0, length: 0)
        for run in CTLineGetGlyphRuns(shaped) as! [CTRun] {
            let count = CTRunGetGlyphCount(run)
            guard count > 0 else { continue }
            let indices = CTRunGetStringIndicesPtr(run)
            let sizes = CTRunGetAdvancesPtr(run)
            if indices == nil {
                if copiedIndices.count < count { copiedIndices = [CFIndex](repeating: 0, count: count) }
                CTRunGetStringIndices(run, entireRun, &copiedIndices)
            }
            if sizes == nil {
                if copiedSizes.count < count { copiedSizes = [CGSize](repeating: .zero, count: count) }
                CTRunGetAdvances(run, entireRun, &copiedSizes)
            }
            withExtendedLifetime(run) {
                for glyph in 0..<count {
                    let index = indices?[glyph] ?? copiedIndices[glyph]
                    guard index >= 0, index < units else { continue }
                    let size = sizes?[glyph] ?? copiedSizes[glyph]
                    advances[index + 1] += max(0, size.width)
                }
            }
        }
        // Shape windows have bounded UTF-16 length. Index their compact
        // measurements by byte and leave non-boundary bytes invalid.
        let bytes = Array(text.utf8)
        var prefix = [WrapGeometry.Point](repeating: .init(offset: -1, width: 0), count: bytes.count + 1)
        prefix[0] = .init(offset: 0, width: 0)
        var byte = 0, offset = 0
        var advance: CGFloat = 0
        for scalar in text.unicodeScalars {
            byte += scalar.utf8.count
            let end = offset + scalar.utf16.count
            for index in (offset + 1)...end { advance += advances[index] }
            guard let measured = EditorPresentation.units(advance).flatMap(UInt32.init(exactly:)) else { return nil }
            offset = end
            prefix[byte] = .init(offset: Int32(offset), width: measured)
        }
        return WrapGeometry(bytes: bytes, prefix: prefix, projection: projection)
    }

    private func measureRows(_ measurements: WrapMeasurements, limit: UInt32, code: Bool,
                             codeWindow: CodeWrapWindow? = nil) -> [WrappedFragment] {
        if measurements.geometry == nil {
            measurements.geometry = Self.wrapGeometry(measurements.text, projection: measurements.projection)
        }
        guard let geometry = measurements.geometry else { return [] }
        return Self.measureRows(geometry, limit: limit, code: code, pointSize: font.pointSize, codeWindow: codeWindow)
    }

    private nonisolated static func measureRows(_ geometry: WrapGeometry, limit: UInt32, code: Bool,
                                                pointSize: CGFloat, codeWindow: CodeWrapWindow? = nil) -> [WrappedFragment] {
        let bytes = geometry.bytes
        guard !bytes.isEmpty else { return [] }
        let indentation = bytes.prefix { $0 == 32 || $0 == 9 }.count
        let fontStep = UInt32(clamping: EditorPresentation.units(pointSize) ?? 0)
        let indent = min(limit / 3, min(limit / 3, geometry.point(at: indentation)?.width ?? 0) + min(limit / 3, fontStep))
        let measureContext = WrapMeasureContext(geometry: geometry, endingBytes: codeWindow?.endingBytes ?? 0)
        let measure: HickEditorMeasurePrefix = { context, byte, out in
            guard let context, let out,
                  let point = context.assumingMemoryBound(to: WrapMeasureContext.self).pointee.point(at: byte)
            else { return false }
            out.pointee = point.width
            return true
        }
        let layout = bytes.withUnsafeBufferPointer { input in
            withUnsafePointer(to: measureContext) { pointer in
                let context = UnsafeMutableRawPointer(mutating: pointer)
                if let codeWindow {
                    return hick_editor_code_wrap_window(codeWindow.index.handle, codeWindow.range.lowerBound,
                        codeWindow.range.upperBound, limit, codeWindow.indent ?? indent, context, measure)
                }
                if code {
                    return hick_editor_wrap_code(input.baseAddress, input.count, limit, indent, context, measure)
                }
                return hick_editor_wrap_prose(input.baseAddress, input.count, limit, true, context, measure)
            }
        }
        guard let layout else { return [] }
        defer { hick_editor_wrap_close(layout) }
        return (0..<hick_editor_wrap_count(layout)).compactMap { index in
            var row = HickEditorWrapRow()
            guard hick_editor_wrap_row(layout, index, &row), let start = measureContext.point(at: row.start),
                  let end = measureContext.point(at: row.end) else { return nil }
            return WrappedFragment(source: geometry.sourceOffset(Int(start.offset))..<geometry.sourceOffset(Int(end.offset)),
                                   indent: EditorPresentation.points(UInt64(row.indent)))
        }
    }
}
#endif // os(macOS)
#if os(iOS)
private struct UIKitCodeWindow: Sendable {
    let scope: Range<Int>
    let visible: Range<Int>
}

private actor UIKitCodeWrapWorker {
    private var revision: RustEditorSnapshot?
    private var previous: (range: Range<Int>, index: LongCodeWrapIndex)?

    func runs(source: RustEditorSnapshot, windows: [UIKitCodeWindow], origin: Int) -> [Range<Int>] {
        if revision?.matches(source) != true {
            revision = source
            previous = nil
        }
        var result: [Range<Int>] = []
        for window in windows {
            guard !Task.isCancelled else { return [] }
            let scope = window.scope
            let index = previous?.range == scope ? previous?.index : LongCodeWrapIndex(source: source, range: scope)
            guard let index else { continue }
            previous = (scope, index)
            var local: [Range<Int>] = []
            withUnsafeMutablePointer(to: &local) { pointer in
                _ = hick_editor_code_wrap_visit_runs(index.handle, window.visible.lowerBound - scope.lowerBound,
                                                     window.visible.upperBound - scope.lowerBound, pointer) {
                    context, start, end in
                    guard let context else { return false }
                    context.assumingMemoryBound(to: [Range<Int>].self).pointee.append(start..<end)
                    return true
                }
            }
            let offset = scope.lowerBound - origin
            result += local.map { ($0.lowerBound + offset)..<($0.upperBound + offset) }
        }
        return result
    }
}

public struct RustEditor: UIViewRepresentable {
    private let surface: RustEditorSurface

    public init(surface: RustEditorSurface) { self.surface = surface }

    public func makeUIView(context: Context) -> UIView { surface.view }
    public func updateUIView(_ view: UIView, context: Context) {}
}

@MainActor
public final class RustEditorSurface: NSObject, UITextViewDelegate, UITextPasteDelegate {
    private static let targetUnits = 8_192
    private static let maximumUnits = 16_384
    private static let scrollWindowHistoryLimit = 16

    private let document: RustEditorDocument
    private let initialFont: UIFont
    private var sourceFont: UIFont?
    private var font: UIFont { sourceFont ?? initialFont }
    private let input = RustEditorTextView(frame: .zero, textContainer: nil)
    private let indicator = RustEditorScrollIndicator()
    private lazy var container = RustEditorContainer(editor: input, indicator: indicator)
    private var base: RustEditorSnapshot
    private var text = ""
    private var mountedUnits = 0
    private var origin = 0
    private var installed = false
    private var installing = false
    private var selectionIsMounted = false
    private var proposedInputEdit: RustEditorTextView.InputEdit?
    private var keepsDocumentEndVisible = false
    private var viewportSeek: ViewportAnchor?
    private var previousScrollWindows: [Range<Int>] = []
    private var undoEdits: [HistoryEdit] = []
    private var redoEdits: [HistoryEdit] = []
    private var styles: (index: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]])?
    private var occurrences: (source: RustEditorSnapshot, marks: [(NSRange, Bool)])?
    private var diagnosticMarks: (source: RustEditorSnapshot, marks: [(NSRange, Int)])?

    public func presentOccurrences(_ marks: [(NSRange, Bool)], in source: RustEditorSnapshot) {
        guard source.matches(base) else { return }
        occurrences = marks.isEmpty ? nil : (source, marks)
        refreshStyles()
    }

    public func presentDiagnosticMarks(_ marks: [(NSRange, Int)], in source: RustEditorSnapshot) {
        guard source.matches(base) else { return }
        let mapped = marks.filter { range, _ in
            range.location >= 0 && range.location < source.length &&
                range.length > 0 && range.length <= source.length - range.location
        }
        diagnosticMarks = mapped.isEmpty ? nil : (source, mapped)
        refreshStyles()
    }
    private var paintedStyles = false
    private var blockGaps: (source: RustEditorSnapshot, heights: [NSRange: CGFloat])?
    private var inlinePreviews: (source: RustEditorSnapshot, sizes: [NSRange: CGSize])?
    private let inlineLayout = RustInlineLayout()
    private let codeWrapWorker = UIKitCodeWrapWorker()
    private var codePresentation: (source: RustEditorSnapshot, lines: IndexSet)?
    private var codeRequestedRange: Range<Int>?
    private var codeRequest: UUID?
    private var codeTask: Task<Void, Never>?
    private var pendingCodeRuns: [Range<Int>]?
    private var stylePaintPending = false

    /// Let the host handle a committed caret gesture after admission and before native insertion.
    public var prepareSourceInput: ((NSRange, String) -> String?)?
    /// Offer committed typing and Backspace before the mounted input edits.
    public var handleTypedSourceInput: ((String?) -> Bool)?
    public var completionKeyAvailable: (() -> Bool)?
    public var handleCompletionKey: ((String) -> Bool)?
    /// Navigate an open host popup without passing arrows or Escape to source input.
    public var handleCompletionControl: ((String) -> Void)?
    /// Called after native and marked input settle, while the retained source
    /// still holds the bytes that preceded the edit.
    public var handleCommittedSourceInput: ((NSRange, String, NSRange) -> Bool)?
    public enum FieldCommand { case next, previous, finish }
    public var fieldCommandsAvailable: (() -> Bool)?
    public var handleFieldCommand: ((FieldCommand) -> Bool)?
    public var sourceForegroundColor: UIColor? { didSet { refreshStyles() } }

    /// Repaint the current text window without replacing its text or edit history.
    public func setSourceFont(_ value: UIFont) {
        guard value != font else { return }
        sourceFont = value
        refreshStyles()
    }
    public var sourceParagraphStyle: NSParagraphStyle? { didSet { refreshStyles() } }

    public var editor: UITextView { input }
    public var view: UIView { container }
    public var snapshot: RustEditorSnapshot { document.snapshot() }
    public var topVisibleSourceOffset: Int? { viewportAnchor()?.offset }
    public private(set) var sourceSelection = NSRange(location: 0, length: 0)
    public var isComposingText: Bool { input.hasMarkedInput }
    public var pasteboard = UIPasteboard.general
    public var permitsEdit: (() -> Bool)?
    public var didEdit: ((RustEditorSnapshot, NSRange) -> Void)?
    public var didSelect: ((NSRange) -> Void)?
    public var didLayoutViewport: (() -> Void)?

    #if HICKORY_EDITOR_COLLABORATION
    public var didProduceUpdate: ((Data) -> Void)?
    public var didApplyRemote: ((RustEditorSnapshot, NSRange) -> Void)?
    public var didChangeCaret: ((Data) -> Void)?
    private var peerCarets: [UInt32: Data] = [:]
    private var publishedCaret: Data?
    fileprivate var roomAllowsEditing = true
    private var roomDidProduceUpdate: ((Data) -> Void)?
    private var roomSelectionChanged: (() -> Void)?

    public convenience init?(replica: RustEditorReplica, font: UIFont = .monospacedSystemFont(ofSize: 14, weight: .regular)) {
        self.init(document: RustEditorDocument(replica: replica), font: font)
    }
    #endif

    public convenience init?(text: String, font: UIFont = .monospacedSystemFont(ofSize: 14, weight: .regular)) {
        guard let document = RustEditorDocument(text) else { return nil }
        self.init(document: document, font: font)
    }

    public convenience init?(snapshot: RustEditorSnapshot, font: UIFont = .monospacedSystemFont(ofSize: 14, weight: .regular)) {
        guard let document = RustEditorDocument(snapshot: snapshot) else { return nil }
        self.init(document: document, font: font)
    }

    private init?(document: RustEditorDocument, font: UIFont) {
        self.document = document
        self.initialFont = font
        base = document.snapshot()
        super.init()
        input.surface = self
        inlineLayout.admitsCodeRuns = { [weak input] in input?.hasMarkedInput == false }
        input.font = font
        input.showsVerticalScrollIndicator = false
        input.autocorrectionType = .no
        input.smartQuotesType = .no
        input.smartDashesType = .no
        input.delegate = self
        input.pasteDelegate = self
        input.revealInputSelection = { [weak self] in
            guard let self else { return false }
            return self.selectionIsMounted || self.showSelection(self.sourceSelection)
        }
        input.didUnmark = { [weak self] in
            self?.proposedInputEdit = nil
            self?.commitInput()
            if self?.stylePaintPending == true { self?.refreshStyles() }
            self?.requestCodeRuns()
            self?.applyPendingCodeRuns()
        }
        #if HICKORY_EDITOR_COLLABORATION
        input.didChangeMarkedInput = { [weak self] in self?.container.setNeedsLayout() }
        #endif
        input.history.canReplay = { [weak self] redo in self?.canReplay(redo: redo) == true }
        input.history.replay = { [weak self] redo in self?.replay(redo: redo) }
        indicator.seek = { [weak self] fraction in _ = self?.scroll(toDocumentFraction: fraction) }
        container.resizeEditor = { [weak self] frame in self?.resizeMountedEditor(to: frame) }
        container.didLayout = { [weak self] in
            self?.restoreSeekIfNeeded()
            self?.requestCodeRuns()
            self?.applyPendingCodeRuns()
            self?.refreshDocumentIndicator()
            #if HICKORY_EDITOR_COLLABORATION
            self?.refreshPeerCarets()
            #endif
            self?.didLayoutViewport?()
        }
        guard showSelection(sourceSelection) else { return nil }
    }

    @discardableResult
    public func presentStyles(_ index: EditorStyleIndex, palette: [[NSAttributedString.Key: Any]]) -> Bool {
        guard index.source.matches(base), index.lastPaletteIndex < palette.count else { return false }
        styles = index.spans.isEmpty ? nil : (index, palette)
        refreshStyles()
        return true
    }

    private var authoredRanges: (source: RustEditorSnapshot, ranges: [Range<Int>])?

    public func presentAuthorship(_ ranges: [Range<Int>], in snapshot: RustEditorSnapshot) {
        guard snapshot.matches(base) else { return }
        if let current = authoredRanges, current.source.matches(snapshot), current.ranges == ranges { return }
        if authoredRanges == nil && ranges.isEmpty { return }
        authoredRanges = ranges.isEmpty ? nil : (snapshot, ranges)
        refreshStyles()
    }

    public var mountedSourceRange: Range<Int> { origin..<(origin + mountedUnits) }

    /// Let TextKit use revision-bound lexical restrictions for authored code lines.
    @discardableResult
    public func presentCodeLines(_ lines: IndexSet, in source: RustEditorSnapshot) -> Bool {
        guard source.matches(base) else { return false }
        if codePresentation?.source.matches(source) == true && codePresentation?.lines == lines { return true }
        cancelCodeRuns()
        codePresentation = lines.isEmpty ? nil : (source, lines)
        requestCodeRuns()
        return true
    }

    private func cancelCodeRuns() {
        codeTask?.cancel()
        codeTask = nil
        codeRequestedRange = nil
        codeRequest = nil
        pendingCodeRuns = nil
    }

    private func requestCodeRuns() {
        guard let presentation = codePresentation, presentation.source.matches(base) else {
            codePresentation = nil
            if codeRequestedRange != nil || !inlineLayout.codeRuns.isEmpty {
                cancelCodeRuns()
                if !input.hasMarkedInput { inlineLayout.updateCodeRuns([], in: input.layoutManager) }
            }
            return
        }
        let mounted = mountedSourceRange
        guard !mounted.isEmpty, codeRequestedRange != mounted,
              let first = base.line(at: mounted.lowerBound),
              let last = base.line(at: mounted.upperBound) else { return }
        cancelCodeRuns()
        if !input.hasMarkedInput { inlineLayout.updateCodeRuns([], in: input.layoutManager) }
        codeRequestedRange = mounted
        var windows: [UIKitCodeWindow] = []
        for lines in presentation.lines.rangeView {
            if lines.upperBound <= first { continue }
            if lines.lowerBound > last { break }
            guard let low = base.line(lines.lowerBound)?.lowerBound,
                  let high = base.line(min(lines.upperBound, base.lineCount) - 1)?.upperBound
            else { continue }
            let visible = mounted.clamped(to: low..<high)
            if !visible.isEmpty { windows.append(UIKitCodeWindow(scope: low..<high, visible: visible)) }
        }
        guard !windows.isEmpty else { return }
        let source = base, worker = codeWrapWorker, request = UUID()
        codeRequest = request
        codeTask = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(35))
            guard !Task.isCancelled else { return }
            let runs = await worker.runs(source: source, windows: windows, origin: mounted.lowerBound)
            guard !Task.isCancelled, let self, self.codeRequest == request else { return }
            self.codeTask = nil
            guard self.mountedSourceRange == mounted, source.matches(self.base), source.matches(self.document.snapshot())
            else {
                self.requestCodeRuns()
                return
            }
            self.pendingCodeRuns = runs
            self.applyPendingCodeRuns()
        }
    }

    private func applyPendingCodeRuns() {
        guard !installing, !input.hasMarkedInput, let runs = pendingCodeRuns else { return }
        pendingCodeRuns = nil
        let anchor = viewportSeek ?? viewportAnchor()
        installing = true
        defer { installing = false }
        inlineLayout.updateCodeRuns(runs, in: input.layoutManager)
        if let anchor { restoreViewport(anchor) }
        container.setNeedsLayout()
    }

    /// TextKit rows in and immediately beside the viewport, in source UTF-16 units.
    public func visibleInlineSourceRange() -> Range<Int>? {
        guard installed, !input.hasMarkedInput, mountedUnits > 0, !input.bounds.isEmpty else { return nil }
        let inset = input.textContainerInset
        let lineHeight = ceil(font.lineHeight)
        let viewport = input.bounds.offsetBy(dx: -inset.left, dy: -inset.top).insetBy(dx: 0, dy: -lineHeight)
        let manager = input.layoutManager
        let glyphs = manager.glyphRange(forBoundingRect: viewport, in: input.textContainer)
        guard glyphs.location != NSNotFound, glyphs.length > 0 else { return nil }
        let characters = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
        guard characters.location < mountedUnits,
              characters.length <= mountedUnits - characters.location else { return nil }
        let start = origin + characters.location
        return start..<(start + characters.length)
    }

    public func presentInlinePreviews(_ sizes: [NSRange: CGSize], in source: RustEditorSnapshot) {
        updatePreviewGeometry(inlineSizes: sizes, in: source)
    }

    public func presentRichPreviews(blockHeights: [NSRange: CGFloat], inlineSizes: [NSRange: CGSize],
                                    in source: RustEditorSnapshot) {
        updatePreviewGeometry(blockHeights: blockHeights, inlineSizes: inlineSizes, in: source)
    }

    private func updatePreviewGeometry(blockHeights: [NSRange: CGFloat]? = nil,
                                       inlineSizes: [NSRange: CGSize]? = nil, in source: RustEditorSnapshot) {
        guard source.matches(base) else { return }
        var changed = false
        if let blockHeights, !blockHeights.isEmpty || blockGaps != nil,
           blockGaps?.heights != blockHeights || blockGaps?.source.matches(base) != true {
            blockGaps = blockHeights.isEmpty ? nil : (source, blockHeights)
            changed = true
        }
        if let inlineSizes, !inlineSizes.isEmpty || inlinePreviews != nil,
           inlinePreviews?.sizes != inlineSizes || inlinePreviews?.source.matches(base) != true {
            inlinePreviews = inlineSizes.isEmpty ? nil : (source, inlineSizes)
            changed = true
        }
        if changed { refreshStyles() }
    }

    private func mountedInlineSlots() -> [NSRange: CGSize] {
        guard let inlinePreviews, inlinePreviews.source.matches(base) else { return [:] }
        var slots: [NSRange: CGSize] = [:]
        for (range, size) in inlinePreviews.sizes {
            guard range.location >= origin, range.location < mountedSourceRange.upperBound, range.length > 0,
                  range.length <= mountedSourceRange.upperBound - range.location,
                  size.width.isFinite, size.height.isFinite, size.width > 0, size.height > 0 else { continue }
            if sourceSelection.length == 0 {
                if NSLocationInRange(sourceSelection.location, range) { continue }
            } else if NSIntersectionRange(sourceSelection, range).length > 0 { continue }
            slots[NSRange(location: range.location - origin, length: range.length)] = size
        }
        return slots
    }

    public func inlinePreviewFrame(for range: NSRange) -> CGRect? {
        guard !input.hasMarkedInput, range.location >= origin else { return nil }
        let local = NSRange(location: range.location - origin, length: range.length)
        guard let size = inlineLayout.slots[local] else { return nil }
        let manager = input.layoutManager
        manager.ensureLayout(forCharacterRange: local)
        let glyph = manager.glyphIndexForCharacter(at: local.location)
        let line = manager.lineFragmentRect(forGlyphAt: glyph, effectiveRange: nil)
        let position = manager.location(forGlyphAt: glyph)
        return CGRect(x: input.textContainerInset.left + line.minX + position.x,
                      y: input.textContainerInset.top + line.minY + (line.height - size.height) / 2,
                      width: size.width, height: size.height)
    }

    private func refreshInlineSelection() {
        if inlinePreviews != nil, inlineLayout.slots != mountedInlineSlots() { refreshStyles() }
    }

    /// Commit a native widget edit without moving focus to the underlying text view.
    @discardableResult
    public func replaceFromWidget(_ range: Range<Int>, in source: RustEditorSnapshot,
                                  with replacement: String, selection: NSRange) -> Bool {
        guard range.lowerBound >= origin, range.upperBound <= mountedSourceRange.upperBound else { return false }
        return replaceSource(range, in: source, with: replacement, selection: selection, keepingViewport: true)
    }

    /// Commit source-relative ranges together, including matches outside the mounted text.
    @discardableResult
    public func replaceBatch(
        _ edits: [EditorReplacement], in source: RustEditorSnapshot, selection: NSRange? = nil,
        keepingViewport: Bool = false, onReplay: ((Bool) -> Void)? = nil
    ) -> Bool {
        guard !installing, !input.hasMarkedInput, editingAllowed, source.matches(base), !edits.isEmpty else { return false }
        var forward: [EditorReplacement] = [], inverse: [EditorReplacement] = []
        var through = 0, shift = 0
        for edit in edits {
            guard edit.range.lowerBound >= through, edit.range.upperBound <= base.length,
                  let removed = base.string(in: edit.range) else { return false }
            through = edit.range.upperBound
            if removed.utf8.elementsEqual(edit.text.utf8) { continue }
            let (start, startOverflow) = edit.range.lowerBound.addingReportingOverflow(shift)
            let (end, endOverflow) = start.addingReportingOverflow(edit.text.utf16.count)
            guard !startOverflow, !endOverflow, start >= 0 else { return false }
            forward.append(edit)
            inverse.append(EditorReplacement(range: start..<end, text: removed))
            shift = end - edit.range.upperBound
        }
        guard let first = inverse.first else { return selection.map(showSelection) ?? true }
        let before = sourceSelection
        return commitBatch(forward, selecting: selection ?? NSRange(location: first.range.upperBound, length: 0),
                           advancePastCRLF: selection == nil, keepingViewport: keepingViewport) { after in
            self.recordLocalHistory(.batch(SourceBatch(forward: forward, inverse: inverse, before: before, after: after,
                                                      keepsViewport: keepingViewport, onReplay: onReplay)))
        }
    }

    private func commitBatch(_ edits: [EditorReplacement], selecting preferred: NSRange,
                             advancePastCRLF: Bool = false, keepingViewport: Bool = false,
                             record: (NSRange) -> Void) -> Bool {
        // A temporary plain document shares this snapshot's rope. Determine the
        // new window and selection before publishing any edit to the live document.
        guard let plan = RustEditorDocument(snapshot: base), plan.replace(edits, in: plan.snapshot()) != nil else { return false }
        let preview = plan.snapshot()
        var selection = preferred
        if advancePastCRLF, selection.location < preview.length,
           !Self.isWindowBoundary(selection.location, in: preview) { selection.location += 1 }
        guard selection.location >= 0, selection.length >= 0, selection.location <= preview.length,
              selection.length <= preview.length - selection.location,
              Self.isWindowBoundary(selection.location, in: preview),
              Self.isWindowBoundary(NSMaxRange(selection), in: preview) else { return false }
        let target = selection.length > Self.maximumUnits ? NSRange(location: selection.location, length: 0) : selection
        guard let window = Self.window(around: target, in: preview) else { return false }
        let anchor = keepingViewport ? replacementViewport(edits, in: preview, from: viewportSeek) : nil
        let visibleAnchor: ViewportAnchor? = anchor.flatMap {
            (window.start...(window.start + window.text.utf16.count)).contains($0.offset) ? $0 : nil
        }

        #if HICKORY_EDITOR_COLLABORATION
        let update: Data
        if document.replica != nil {
            guard let packed = document.replace(edits, in: base) else { return false }
            update = packed
        } else {
            guard document.synchronize(preview, in: base) else { return false }
            update = Data()
        }
        #else
        guard document.synchronize(preview, in: base) else { return false }
        #endif
        record(selection)
        clearViewportSeek()
        base = snapshot
        origin = window.start
        text = window.text
        installText(selection: selection, anchor: visibleAnchor, explicitSeek: visibleAnchor != nil)
        if visibleAnchor == nil, selection.length <= Self.maximumUnits { revealInputSelection(selection) }
        didEdit?(base, selection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty {
            roomDidProduceUpdate?(update)
            didProduceUpdate?(update)
        }
        publishLocalCaret()
        #endif
        return true
    }

    private func replaceSource(_ range: Range<Int>, in source: RustEditorSnapshot, with replacement: String,
                               selection: NSRange, keepingViewport: Bool) -> Bool {
        guard !installing, !input.hasMarkedInput, editingAllowed, source.matches(base),
              let removed = base.string(in: range),
              let next = replacementWindow(range, with: replacement, selection: selection, keepingViewport: keepingViewport),
              let update = document.replace(range, in: base, with: replacement) else { return false }
        recordLocalHistory(.single(SourceEdit(start: range.lowerBound, removed: removed, inserted: replacement,
                                              before: sourceSelection, after: selection, keepsViewport: keepingViewport)))
        base = snapshot
        origin = next.start
        text = next.text
        installText(selection: selection, anchor: next.anchor)
        if !keepingViewport { revealInputSelection(selection) }
        didEdit?(base, selection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty {
            roomDidProduceUpdate?(update)
            didProduceUpdate?(update)
        }
        publishLocalCaret()
        #endif
        return true
    }

    private func replacementViewport(_ edits: [EditorReplacement], in preview: RustEditorSnapshot,
                                     from retained: ViewportAnchor? = nil) -> ViewportAnchor? {
        guard let old = retained ?? viewportAnchor() else { return nil }
        var offset = old.offset
        for edit in edits {
            if old.offset >= edit.range.upperBound {
                offset += edit.text.utf16.count - edit.range.count
            } else {
                if old.offset > edit.range.lowerBound { offset -= old.offset - edit.range.lowerBound }
                break
            }
        }
        if !Self.isWindowBoundary(offset, in: preview) { offset -= 1 }
        return ViewportAnchor(offset: offset, displacement: old.displacement)
    }

    private func replacementWindow(_ range: Range<Int>, with replacement: String,
                                   selection: NSRange, keepingViewport: Bool,
                                   retainingMountedWindow: Bool = false) -> (start: Int, text: String, anchor: ViewportAnchor?)? {
        guard let preview = base.replacing(range, with: replacement),
              selection.location >= 0, selection.length >= 0, selection.location <= preview.length,
              selection.length <= preview.length - selection.location,
              Self.isWindowBoundary(selection.location, in: preview),
              Self.isWindowBoundary(NSMaxRange(selection), in: preview) else { return nil }
        let anchor = keepingViewport ? replacementViewport([EditorReplacement(range: range, text: replacement)], in: preview) : nil
        let boundedSelection = selection.length > Self.maximumUnits ? NSRange(location: selection.location, length: 0) : selection
        let target = anchor.map { NSRange(location: $0.offset, length: 0) } ?? boundedSelection
        if retainingMountedWindow, mountedSourceRange.lowerBound <= range.lowerBound,
           range.upperBound <= mountedSourceRange.upperBound {
            let nextUnits = mountedUnits - range.count + replacement.utf16.count
            if nextUnits <= Self.maximumUnits, target.location >= origin,
               NSMaxRange(target) <= origin + nextUnits,
               Self.isWindowBoundary(origin, in: preview),
               Self.isWindowBoundary(origin + nextUnits, in: preview),
               let retained = preview.string(in: origin..<(origin + nextUnits)) {
                return (origin, retained, anchor)
            }
        }
        guard let window = Self.window(around: target, in: preview) else { return nil }
        return (window.start, window.text, anchor)
    }

    /// Reserve space after authored paragraphs without inserting characters.
    public func presentBlockGaps(_ heights: [NSRange: CGFloat], in source: RustEditorSnapshot) {
        updatePreviewGeometry(blockHeights: heights, in: source)
    }

    public func blockPreviewFrame(after sourceRange: NSRange, height: CGFloat) -> CGRect? {
        guard !input.hasMarkedInput, let paragraph = blockParagraph(after: sourceRange) else { return nil }
        let units = text as NSString
        var end = NSMaxRange(paragraph)
        while end > paragraph.location, [10, 13].contains(units.character(at: end - 1)) { end -= 1 }
        guard let position = input.position(from: input.beginningOfDocument, offset: end) else { return nil }
        let caret = input.caretRect(for: position)
        let inset = input.textContainerInset
        return CGRect(x: inset.left, y: caret.maxY + 4,
                      width: max(0, input.bounds.width - inset.left - inset.right), height: height)
    }

    private func blockParagraph(after range: NSRange) -> NSRange? {
        guard range.location >= origin, range.location < mountedSourceRange.upperBound, range.length > 0,
              range.length <= mountedSourceRange.upperBound - range.location else { return nil }
        let last = NSMaxRange(range) - origin - 1
        let units = text as NSString
        let paragraph = units.paragraphRange(for: NSRange(location: last, length: 1))
        let end = NSMaxRange(paragraph)
        guard end < mountedUnits || mountedSourceRange.upperBound == base.length ||
              [10, 13].contains(units.character(at: end - 1)),
              units.substring(with: NSRange(location: last + 1, length: end - last - 1))
                .trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else { return nil }
        return paragraph
    }

    private func refreshStyles() {
        stylePaintPending = input.hasMarkedInput
        guard !stylePaintPending, !installing,
              paintedStyles || sourceFont != nil || sourceForegroundColor != nil || sourceParagraphStyle != nil || styles != nil || occurrences != nil || diagnosticMarks != nil || blockGaps != nil || inlinePreviews != nil else { return }
        previousScrollWindows.removeAll()
        let anchor = viewportSeek ?? viewportAnchor()
        // Late block measurements can increase the height after a seek has
        // already clamped to the bottom of the document.
        let top = -input.adjustedContentInset.top
        if mountedSourceRange.upperBound == base.length,
           input.contentOffset.y > top, input.contentOffset.y >= maximumViewportY - 1 {
            keepsDocumentEndVisible = true
        }
        let selected = input.selectedTextRange == nil ? nil : input.selectedRange
        installing = true
        defer { installing = false }
        paintMountedStyles()
        if let selected, input.selectedRange != selected { input.selectedRange = selected }
        if let anchor { restoreViewport(anchor) }
        container.setNeedsLayout()
    }

    private func paintMountedStyles() {
        requestCodeRuns()
        if let styles, !styles.index.source.matches(base) { self.styles = nil }
        if let blockGaps, !blockGaps.source.matches(base) { self.blockGaps = nil }
        if let inlinePreviews, !inlinePreviews.source.matches(base) { self.inlinePreviews = nil }
        let slots = mountedInlineSlots()
        if !slots.isEmpty || !inlineLayout.slots.isEmpty {
            inlineLayout.update(slots, in: input.layoutManager)
        }
        guard paintedStyles || sourceFont != nil || sourceForegroundColor != nil || sourceParagraphStyle != nil || styles != nil || occurrences != nil || diagnosticMarks != nil || blockGaps != nil || inlinePreviews != nil else { return }
        let storage = input.textStorage
        var plain: [NSAttributedString.Key: Any] = [.font: font, .foregroundColor: sourceForegroundColor ?? UIColor.label]
        if let sourceParagraphStyle { plain[.paragraphStyle] = sourceParagraphStyle }
        storage.beginEditing()
        storage.setAttributes(plain, range: NSRange(location: 0, length: storage.length))
        if let styles {
            styles.index.visitStyles(start: origin, length: storage.length, destination: 0) { paletteIndex, range in
                storage.addAttributes(styles.palette[paletteIndex], range: range)
            }
        }
        for (range, height) in blockGaps?.heights ?? [:] where height.isFinite && height > 0 {
            guard let paragraph = blockParagraph(after: range) else { continue }
            let style = sourceParagraphStyle?.mutableCopy() as? NSMutableParagraphStyle ?? NSMutableParagraphStyle()
            style.paragraphSpacing = height + 8
            storage.addAttribute(.paragraphStyle, value: style, range: paragraph)
        }
        if let authoredRanges, authoredRanges.source.matches(base), input.markedTextRange == nil {
            for range in authoredRanges.ranges where range.lowerBound < origin + storage.length && origin < range.upperBound {
                let from = max(origin, range.lowerBound), to = min(origin + storage.length, range.upperBound)
                let target = NSRange(location: from - origin, length: to - from)
                var colors: [(NSRange, UIColor)] = []
                storage.enumerateAttribute(.foregroundColor, in: target) { value, part, _ in
                    if let color = value as? UIColor { colors.append((part, color)) }
                }
                for (part, color) in colors {
                    storage.addAttribute(.foregroundColor, value: color.withAlphaComponent(color.cgColor.alpha * 0.76), range: part)
                }
            }
        }
        if let occurrences, occurrences.source.matches(base) {
            for (range, write) in occurrences.marks {
                let from = max(origin, range.location), to = min(origin + storage.length, NSMaxRange(range))
                guard from < to else { continue }
                storage.addAttribute(.backgroundColor, value: UIColor.systemBlue.withAlphaComponent(write ? 0.28 : 0.15),
                                     range: NSRange(location: from - origin, length: to - from))
            }
        }
        if let diagnosticMarks, diagnosticMarks.source.matches(base), input.markedTextRange == nil {
            let style = NSUnderlineStyle.single.rawValue | NSUnderlineStyle.patternDot.rawValue
            for (range, severity) in diagnosticMarks.marks {
                let from = max(origin, range.location), to = min(origin + storage.length, NSMaxRange(range))
                guard from < to else { continue }
                let color: UIColor = severity == 1 ? .systemRed : severity == 2 ? .systemOrange : .secondaryLabel
                storage.addAttributes([.underlineStyle: style, .underlineColor: color],
                                      range: NSRange(location: from - origin, length: to - from))
            }
        }
        for range in slots.keys { storage.addAttribute(.foregroundColor, value: UIColor.clear, range: range) }
        storage.endEditing()
        input.typingAttributes = plain
        paintedStyles = sourceForegroundColor != nil || sourceParagraphStyle != nil || styles != nil || occurrences != nil || diagnosticMarks != nil || blockGaps != nil || inlinePreviews != nil
        stylePaintPending = false
    }

    @discardableResult
    public func showLine(_ line: Int) -> Bool {
        guard let range = snapshot.line(line) else { return false }
        return showSelection(NSRange(location: range.lowerBound, length: 0))
    }

    fileprivate var usesSourceSelectAll: Bool { base.length > mountedUnits }
    fileprivate var hasLargeSelection: Bool { sourceSelection.length > Self.maximumUnits }

    private var projectedLargeSelection: NSRange? {
        guard hasLargeSelection else { return nil }
        let lower = max(origin, sourceSelection.location), upper = min(origin + mountedUnits, NSMaxRange(sourceSelection))
        return lower < upper ? NSRange(location: lower - origin, length: upper - lower) : nil
    }

    fileprivate func selectDocument() {
        guard !installing, !input.hasMarkedInput, base.matches(snapshot) else { return }
        let selection = NSRange(location: 0, length: base.length)
        if selection.length <= Self.maximumUnits { _ = showSelection(selection); return }
        clearViewportSeek()
        installing = true
        sourceSelection = selection
        selectionIsMounted = false
        input.selectedRange = NSRange(location: 0, length: mountedUnits)
        installing = false
        refreshInlineSelection()
        didSelect?(selection)
        #if HICKORY_EDITOR_COLLABORATION
        publishLocalCaret()
        #endif
    }

    fileprivate func copyLargeSelection(cutting: Bool = false) {
        let source = snapshot
        guard hasLargeSelection, !input.hasMarkedInput, source.matches(base),
              !cutting || editingAllowed,
              let selected = source.string(in: sourceSelection.location..<NSMaxRange(sourceSelection)) else { return }
        if cutting, !replaceLargeSelection(with: "") { return }
        pasteboard.string = selected
    }

    @discardableResult
    fileprivate func replaceLargeSelection(with replacement: String) -> Bool {
        guard hasLargeSelection else { return false }
        let start = sourceSelection.location
        return replaceSource(start..<NSMaxRange(sourceSelection), in: base, with: replacement,
                             selection: NSRange(location: start + replacement.utf16.count, length: 0), keepingViewport: false)
    }

    @discardableResult
    public func showSelection(_ selection: NSRange) -> Bool {
        let current = snapshot
        guard !input.hasMarkedInput, selection.location >= 0, selection.location <= current.length,
              selection.length >= 0, selection.length <= current.length - selection.location,
              selection.length <= Self.maximumUnits else { return false }
        let start = selection.location, end = start + selection.length
        guard Self.isWindowBoundary(start, in: current), Self.isWindowBoundary(end, in: current) else { return false }
        if !installed || !base.matches(current) || start < origin || end > origin + mountedUnits {
            guard let window = Self.window(around: selection, in: current) else { return false }
            base = current
            text = window.text
            origin = window.start
            installText(selection: selection)
        }
        revealInputSelection(selection)
        didSelect?(selection)
        #if HICKORY_EDITOR_COLLABORATION
        publishLocalCaret()
        #endif
        return true
    }

    private func revealInputSelection(_ selection: NSRange) {
        clearViewportSeek()
        sourceSelection = selection
        refreshInlineSelection()
        installing = true
        defer { installing = false }
        selectionIsMounted = true
        let local = NSRange(location: selection.location - origin, length: selection.length)
        if input.selectedRange != local { input.selectedRange = local }
        input.scrollRangeToVisible(local)
        container.setNeedsLayout()
    }

    /// Adopt a workspace revision in the mounted text view.
    @discardableResult
    public func synchronize(source: String, selection: NSRange) -> Bool {
        guard let incoming = RustEditorDocument(source) else { return false }
        return synchronize(source: incoming.snapshot(), selection: selection)
    }

    @discardableResult
    public func synchronize(source: RustEditorSnapshot, selection: NSRange) -> Bool {
        func boundary(_ offset: Int) -> Int {
            let bounded = min(max(0, offset), source.length)
            return Self.isWindowBoundary(bounded, in: source) ? bounded : bounded - 1
        }
        let first = boundary(selection.location)
        let last = boundary(first + min(max(0, selection.length), Self.maximumUnits))
        let next = NSRange(location: first, length: max(0, last - first))
        guard let window = Self.window(around: next, in: source),
              document.synchronize(source, in: base) else { return false }
        undoEdits.removeAll()
        redoEdits.removeAll()
        base = snapshot
        origin = window.start
        text = window.text
        installText(selection: next)
        revealInputSelection(next)
        return true
    }

    private static func window(around selection: NSRange, in source: RustEditorSnapshot) -> (start: Int, text: String)? {
        guard let range = windowRange(around: selection, in: source), let slice = source.string(in: range) else { return nil }
        return (range.lowerBound, slice)
    }

    private static func windowRange(around selection: NSRange, in source: RustEditorSnapshot) -> Range<Int>? {
        let start = selection.location, end = NSMaxRange(selection)
        let limit = max(targetUnits, selection.length)
        var lower = max(0, max(end - limit, start - limit / 3))
        var upper = lower + min(limit, source.length - lower)
        if !isWindowBoundary(lower, in: source) { lower += 1 }
        if let line = source.line(at: lower), let next = source.line(line + 1)?.lowerBound,
           source.line(line)?.lowerBound != lower, next <= start {
            lower = next
        }
        if !isWindowBoundary(upper, in: source) { upper -= 1 }
        guard lower <= start, upper >= end else { return nil }
        return lower..<upper
    }

    private static func isWindowBoundary(_ offset: Int, in source: RustEditorSnapshot) -> Bool {
        guard source.line(at: offset) != nil else { return false }
        return offset == 0 || offset == source.length || source.string(in: (offset - 1)..<(offset + 1)) != "\r\n"
    }

    private func installText(selection: NSRange, anchor: ViewportAnchor? = nil, explicitSeek: Bool = false,
                             scrolling: Bool = false, replacingMounted edit: (range: NSRange, text: String)? = nil) {
        installed = true
        installing = true
        proposedInputEdit = nil
        if !scrolling { previousScrollWindows.removeAll() }
        clearViewportSeek()
        defer { installing = false }
        if input.hasMarkedInput { input.unmarkText() }
        if !inlineLayout.codeRuns.isEmpty &&
            (codeRequestedRange != origin..<(origin + text.utf16.count) || codePresentation?.source.matches(base) != true) {
            inlineLayout.updateCodeRuns([], in: input.layoutManager)
        }
        if !inlineLayout.slots.isEmpty { inlineLayout.update([:], in: input.layoutManager) }
        if let edit {
            input.textStorage.replaceCharacters(in: edit.range, with: edit.text)
        } else {
            input.text = text
            paintedStyles = false
        }
        mountedUnits = text.utf16.count
        sourceSelection = selection
        paintMountedStyles()
        selectionIsMounted = selection.location >= origin && NSMaxRange(selection) <= origin + mountedUnits
        if selectionIsMounted {
            input.selectedRange = NSRange(location: selection.location - origin, length: selection.length)
        } else if let clipped = projectedLargeSelection {
            input.selectedRange = clipped
        } else {
            input.selectedTextRange = nil
        }
        if let anchor { restoreViewport(anchor, explicitSeek: explicitSeek) }
        container.setNeedsLayout()
    }
    private struct ViewportAnchor {
        let offset: Int
        let displacement: CGFloat
    }

    public func visibleSourceRows() -> [(line: Int, y: CGFloat, height: CGFloat)] {
        guard !input.hasMarkedInput, let top = viewportAnchor()?.offset,
              let bottom = viewportAnchor(at: max(0, input.bounds.height - 2))?.offset,
              let first = base.line(at: top), let last = base.line(at: bottom), first <= last else { return [] }
        return (first...last).compactMap { line in
            guard let start = base.line(line)?.lowerBound, (origin...origin + mountedUnits).contains(start),
                  let position = input.position(from: input.beginningOfDocument, offset: start - origin) else { return nil }
            let rect = input.caretRect(for: position)
            let y = rect.minY - input.contentOffset.y
            guard rect.height > 0, y + rect.height > 0, y < input.bounds.height else { return nil }
            return (line, y, rect.height)
        }
    }

    private func viewportAnchor(at insetY: CGFloat = 0) -> ViewportAnchor? {
        guard installed, input.bounds.width > 0, input.bounds.height > 0 else { return nil }
        let point = CGPoint(x: input.textContainerInset.left + input.textContainer.lineFragmentPadding,
                            y: max(input.textContainerInset.top, input.contentOffset.y + insetY + 1))
        guard let position = input.closestPosition(to: point) else { return nil }
        let local = input.offset(from: input.beginningOfDocument, to: position)
        guard local >= 0, local <= mountedUnits else { return nil }
        return ViewportAnchor(offset: origin + local, displacement: input.caretRect(for: position).minY - input.contentOffset.y)
    }

    private func resizeMountedEditor(to frame: CGRect) {
        if input.bounds.width != frame.width { previousScrollWindows.removeAll() }
        guard !installing, !input.hasMarkedInput, input.bounds.width != frame.width,
              viewportSeek == nil, !keepsDocumentEndVisible, let anchor = viewportAnchor() else {
            input.frame = frame
            return
        }
        // UIKit may notify its scroll delegate during reflow. The old window
        // must remain mounted until the saved source position is restored.
        installing = true
        defer { installing = false }
        input.frame = frame
        restoreViewport(anchor)
    }

    public func scrollViewDidScroll(_ scrollView: UIScrollView) {
        guard scrollView === input, !installing, !input.hasMarkedInput, input.window != nil else { return }
        defer { container.setNeedsLayout() }
        guard viewportSeek == nil else { return }
        let height = input.bounds.height
        let inset = input.adjustedContentInset
        let threshold = height / 2
        let oldEnd = origin + mountedUnits
        let lead = origin > 0 && input.contentOffset.y + inset.top < threshold
        let trail = oldEnd < base.length && input.contentSize.height + inset.bottom - input.bounds.maxY < threshold
        guard height > 0, lead || trail, input.text?.utf8.elementsEqual(text.utf8) == true,
              let anchor = viewportAnchor(),
              let proposed = Self.windowRange(around: NSRange(location: anchor.offset, length: 0), in: base) else { return }
        let previous = lead ? leadingWindow(with: anchor) : nil
        let window = previous ?? (trail ? trailingWindow(proposed, with: anchor) : proposed)
        guard lead && window.lowerBound < origin || trail && window.upperBound > oldEnd,
              let literal = base.string(in: window) else { return }
        if previous != nil {
            previousScrollWindows.removeLast()
        } else if window.lowerBound > origin, window.lowerBound < oldEnd,
                  let row = base.line(at: window.lowerBound), let authored = base.line(row),
                  authored.lowerBound < window.lowerBound {
            if previousScrollWindows.count == Self.scrollWindowHistoryLimit { previousScrollWindows.removeFirst() }
            previousScrollWindows.append(mountedSourceRange)
        } else {
            previousScrollWindows.removeAll()
        }
        origin = window.lowerBound
        text = literal
        installText(selection: sourceSelection, anchor: anchor, scrolling: true)
    }

    private func leadingWindow(with anchor: ViewportAnchor) -> Range<Int>? {
        guard let previous = previousScrollWindows.last, previous.lowerBound < origin, previous.contains(anchor.offset),
              let bottom = viewportAnchor(at: max(0, input.bounds.height - 2)),
              bottom.offset <= previous.upperBound else { return nil }
        return previous
    }

    private func trailingWindow(_ proposed: Range<Int>, with anchor: ViewportAnchor) -> Range<Int> {
        let lower = proposed.lowerBound
        guard lower > origin, mountedSourceRange.contains(lower),
              let line = base.line(at: lower), let authored = base.line(line), authored.lowerBound < lower,
              let position = input.position(from: input.beginningOfDocument, offset: lower - origin),
              let row = input.tokenizer.rangeEnclosingPosition(position, with: .line, inDirection: .storage(.forward)) else {
            return proposed
        }
        let start = origin + input.offset(from: input.beginningOfDocument, to: row.start)
        guard start > origin, start >= authored.lowerBound, start <= lower,
              Self.isWindowBoundary(start, in: base) else { return proposed }
        var end = start + min(Self.targetUnits, base.length - start)
        if !Self.isWindowBoundary(end, in: base) { end -= 1 }
        guard end > mountedSourceRange.upperBound, end >= anchor.offset else { return proposed }
        return start..<end
    }

    private var maximumViewportY: CGFloat {
        let inset = input.adjustedContentInset
        return max(-inset.top, input.contentSize.height + inset.bottom - input.bounds.height)
    }

    public func scrollViewWillBeginDragging(_ scrollView: UIScrollView) {
        if scrollView === input { clearViewportSeek() }
    }

    private func clearViewportSeek() {
        viewportSeek = nil
        keepsDocumentEndVisible = false
    }

    private func restoreViewport(_ anchor: ViewportAnchor, explicitSeek: Bool = false) {
        input.layoutIfNeeded()
        guard let position = input.position(from: input.beginningOfDocument, offset: anchor.offset - origin) else { return }
        let caret = input.caretRect(for: position)
        let y = caret.minY - anchor.displacement
        let top = -input.adjustedContentInset.top
        let bottom = maximumViewportY
        if explicitSeek {
            viewportSeek = anchor
            keepsDocumentEndVisible = mountedSourceRange.upperBound == base.length && y >= bottom && bottom > top
        }
        if keepsDocumentEndVisible, viewportSeek != nil, anchor.offset < base.length, caret.maxY <= bottom {
            keepsDocumentEndVisible = false
        }
        let offset = keepsDocumentEndVisible ? bottom : min(bottom, max(top, y))
        if abs(input.contentOffset.y - offset) > 0.5 {
            input.setContentOffset(CGPoint(x: input.contentOffset.x, y: offset), animated: false)
        }
    }

    private func restoreSeekIfNeeded() {
        guard !installing, !input.hasMarkedInput,
              viewportSeek != nil || keepsDocumentEndVisible else { return }
        installing = true
        defer { installing = false }
        if let viewportSeek {
            restoreViewport(viewportSeek)
            return
        }
        guard mountedSourceRange.upperBound == base.length else { return }
        input.layoutIfNeeded()
        let bottom = maximumViewportY
        guard abs(input.contentOffset.y - bottom) > 0.5 else { return }
        input.setContentOffset(CGPoint(x: input.contentOffset.x, y: bottom), animated: false)
    }
    @discardableResult
    public func scroll(toDocumentFraction fraction: Double) -> Bool {
        guard fraction.isFinite else { return false }
        let bounded = min(1, max(0, fraction))
        var offset = bounded == 1 ? base.length : Int(Double(base.length) * bounded)
        if !Self.isWindowBoundary(offset, in: base) { offset -= 1 }
        return scroll(toSourceOffset: offset)
    }

    @discardableResult
    public func scroll(toLine line: Int) -> Bool {
        guard let range = base.line(line) else { return false }
        return scroll(toSourceOffset: range.lowerBound)
    }

    private func scroll(toSourceOffset offset: Int) -> Bool {
        guard !installing, !input.hasMarkedInput, input.bounds.height > 0,
              base.matches(snapshot), input.text?.utf8.elementsEqual(text.utf8) == true else { return false }
        let destination = NSRange(location: offset, length: 0)
        guard let window = Self.windowRange(around: destination, in: base) else { return false }
        let anchor = ViewportAnchor(offset: offset, displacement: 0)
        if origin <= window.lowerBound, mountedSourceRange.upperBound >= window.upperBound {
            installing = true
            defer { installing = false }
            restoreViewport(anchor, explicitSeek: true)
            container.setNeedsLayout()
            return true
        }
        guard let slice = base.string(in: window) else { return false }
        origin = window.lowerBound
        text = slice
        installText(selection: sourceSelection, anchor: anchor, explicitSeek: true)
        return true
    }

    private func refreshDocumentIndicator() {
        guard !installing, !input.hasMarkedInput else { return }
        let inset = input.adjustedContentInset
        let viewport = input.bounds.height - inset.top - inset.bottom
        let entireSourceIsMounted = origin == 0 && mountedUnits == base.length
        guard viewport > 0, base.length > 0,
              !entireSourceIsMounted || input.contentSize.height > viewport,
              let first = viewportAnchor(at: inset.top)?.offset,
              let last = viewportAnchor(at: input.bounds.height - inset.bottom - 1)?.offset else {
            indicator.isHidden = true
            return
        }
        let atEnd = origin + mountedUnits == base.length
            && input.bounds.maxY >= input.contentSize.height + inset.bottom - 1
        let visible = max(1, (atEnd ? base.length : last) - first)
        let length = Double(base.length)
        let position = atEnd ? 1 : min(1, Double(first) / max(1, length - Double(visible)))
        indicator.setProgress(position: position, visible: Double(visible) / length)
    }
    fileprivate var editingAllowed: Bool {
        #if HICKORY_EDITOR_COLLABORATION
        guard roomAllowsEditing, !document.hasSavedPreview else { return false }
        #endif
        return permitsEdit?() ?? true
    }

    public func textView(_ textView: UITextView, shouldChangeTextIn range: NSRange, replacementText: String) -> Bool {
        proposedInputEdit = nil
        guard textView === input, !installing, selectionIsMounted, editingAllowed else { return false }
        if input.hasMarkedInput {
            return permitsMarkedInput(in: range, with: replacementText)
        }
        if range.location >= 0, range.location <= mountedUnits,
           range.length >= 0, range.length <= mountedUnits - range.location {
            let sourceRange = NSRange(location: origin + range.location, length: range.length)
            if !input.preparedTypedSourceInput, let replacement = prepareSourceInput?(sourceRange, replacementText) {
                if !replacement.isEmpty { _ = replaceMountedInput(range, with: replacement) }
                return false
            }
        }
        if handleOversizedInput(in: range, text: replacementText) { return false }
        proposedInputEdit = .init(range: range, replacement: replacementText)
        return true
    }

    fileprivate func consumeTypedSourceInput(_ text: String?) -> Bool {
        guard let handleTypedSourceInput, !installing, selectionIsMounted, editingAllowed, !input.hasMarkedInput,
              input.text?.utf8.elementsEqual(self.text.utf8) == true else { return false }
        let local = input.selectedRange
        guard local.location >= 0, local.location <= mountedUnits, local.length >= 0,
              local.length <= mountedUnits - local.location,
              NSRange(location: origin + local.location, length: local.length) == sourceSelection else { return false }
        if let text, let prepareSourceInput {
            // Completion can own a punctuation key. Consult it before pairing
            // and remember that this UIKeyInput call already offered the key.
            input.preparedTypedSourceInput = true
            if let replacement = prepareSourceInput(sourceSelection, text) {
                if !replacement.isEmpty { _ = replaceMountedInput(local, with: replacement) }
                return true
            }
        }
        return handleTypedSourceInput(text)
    }

    fileprivate func permitsMarkedInput(in range: NSRange, with replacement: String) -> Bool {
        let units = input.textStorage.length
        guard !installing, selectionIsMounted, editingAllowed, range.location >= 0, range.location <= units,
              range.length >= 0, range.length <= units - range.location else { return false }
        return replacement.utf16.count <= Self.maximumUnits - (units - range.length)
    }

    fileprivate func handleOversizedInput(in range: NSRange, text replacement: String) -> Bool {
        guard range.location >= 0, range.location <= mountedUnits,
              range.length >= 0, range.length <= mountedUnits - range.location else { return true }
        let units = replacement.utf16.count
        guard units > Self.maximumUnits - (mountedUnits - range.length) else { return false }
        _ = replaceMountedInput(range, with: replacement)
        return true
    }

    public func textPasteConfigurationSupporting(_ supporting: any UITextPasteConfigurationSupporting,
                                                 performPasteOf value: NSAttributedString, to range: UITextRange) -> UITextRange {
        guard supporting === input, input.window != nil, input.isEditable, !value.string.isEmpty else { return range }
        let start = input.offset(from: input.beginningOfDocument, to: range.start)
        let end = input.offset(from: input.beginningOfDocument, to: range.end)
        guard start >= 0, end >= start, end <= mountedUnits else { return range }
        let target = NSRange(location: start, length: end - start)
        if hasLargeSelection {
            guard target == projectedLargeSelection, replaceLargeSelection(with: value.string) else { return range }
        } else if !replaceMountedInput(target, with: value.string) { return range }
        return input.selectedTextRange ?? range
    }

    private func replaceMountedInput(_ range: NSRange, with replacement: String) -> Bool {
        guard !installing, selectionIsMounted, !input.hasMarkedInput, editingAllowed,
              input.text?.utf8.elementsEqual(text.utf8) == true else { return false }
        let start = origin + range.location
        let selection = NSRange(location: start + replacement.utf16.count, length: 0)
        if handleCommittedSourceInput?(NSRange(location: start, length: range.length), replacement, selection) == true {
            return true
        }
        return replaceSource(start..<(start + range.length), in: base, with: replacement,
                             selection: selection, keepingViewport: false)
    }

    public func textViewDidChange(_ textView: UITextView) {
        defer { proposedInputEdit = nil }
        commitInput()
    }

    public func textViewDidChangeSelection(_ textView: UITextView) {
        guard !installing, input.selectedTextRange != nil else { return }
        if let clipped = projectedLargeSelection, input.selectedRange == clipped { return }
        if !selectionIsMounted {
            guard input.text?.utf8.elementsEqual(text.utf8) == true else { return }
            selectionIsMounted = true
        }
        commitInput()
    }

    private func commitInput() {
        guard !installing, !input.hasMarkedInput else { return }
        let next = input.text ?? ""
        let units = next.utf16.count
        let local = input.selectedRange
        guard local.location >= 0, local.location <= units, local.length >= 0, local.length <= units - local.location else {
            installText(selection: sourceSelection)
            return
        }
        let selection = NSRange(location: origin + local.location, length: local.length)
        if text.utf8.elementsEqual(next.utf8) {
            if sourceSelection == selection { return }
            clearViewportSeek()
            sourceSelection = selection
            refreshInlineSelection()
            didSelect?(selection)
            #if HICKORY_EDITOR_COLLABORATION
            publishLocalCaret()
            #endif
            return
        }
        guard selectionIsMounted, units <= Self.maximumUnits, editingAllowed else {
            installText(selection: sourceSelection)
            return
        }

        let edit = inputEdit(to: next, selection: selection)
        let end = edit.start + edit.removed.utf16.count
        if handleCommittedSourceInput?(NSRange(location: edit.start, length: end - edit.start), edit.inserted, selection) == true {
            // A refused linked edit also consumes the event. In that case
            // the native text still shows the unadmitted single-field edit.
            if input.text?.utf8.elementsEqual(text.utf8) != true {
                installText(selection: sourceSelection)
            }
            return
        }
        guard let update = document.replace(edit.start..<end, in: base, with: edit.inserted) else {
            installText(selection: sourceSelection)
            return
        }
        recordLocalHistory(.single(edit))
        clearViewportSeek()
        previousScrollWindows.removeAll()
        base = snapshot
        text = next
        mountedUnits = units
        sourceSelection = selection
        requestCodeRuns()
        refreshStyles()
        container.setNeedsLayout()
        didEdit?(base, selection)
        #if HICKORY_EDITOR_COLLABORATION
        if !update.isEmpty {
            roomDidProduceUpdate?(update)
            didProduceUpdate?(update)
        }
        publishLocalCaret()
        #endif
    }

    private func inputEdit(to next: String, selection: NSRange) -> SourceEdit {
        let proposed = proposedInputEdit ?? input.activeInsertion
        proposedInputEdit = nil
        let originalMark = input.originalMarkedRange
        if let range = originalMark ?? proposed?.range, let removed = Range(range, in: text) {
            let count = next.utf16.count - (text.utf16.count - range.length)
            if count >= 0, let inserted = Range(NSRange(location: range.location, length: count), in: next),
               originalMark != nil || proposed.map({ next[inserted].utf8.elementsEqual($0.replacement.utf8) }) == true,
               text[..<removed.lowerBound].utf8.elementsEqual(next[..<inserted.lowerBound].utf8),
               text[removed.upperBound...].utf8.elementsEqual(next[inserted.upperBound...].utf8) {
                return SourceEdit(start: origin + range.location, removed: String(text[removed]),
                                  inserted: String(next[inserted]), before: sourceSelection, after: selection)
            }
        }

        let old = Array(text)
        let new = Array(next)
        func equal(_ a: Character, _ b: Character) -> Bool { a.utf8.elementsEqual(b.utf8) }
        var head = 0
        var tail = 0
        let common = min(old.count, new.count)
        while head < common, equal(old[head], new[head]) { head += 1 }
        while tail < common - head, equal(old[old.count - 1 - tail], new[new.count - 1 - tail]) { tail += 1 }
        let start = origin + String(old[..<head]).utf16.count
        let removed = String(old[head..<(old.count - tail)])
        let replacement = String(new[head..<(new.count - tail)])
        return SourceEdit(start: start, removed: removed, inserted: replacement,
                          before: sourceSelection, after: selection)
    }

    private struct SourceEdit {
        let start: Int
        let removed: String
        let inserted: String
        let before: NSRange
        let after: NSRange
        var keepsViewport = false
    }

    private struct SourceBatch {
        let forward: [EditorReplacement]
        let inverse: [EditorReplacement]
        let before: NSRange
        let after: NSRange
        let keepsViewport: Bool
        let onReplay: ((Bool) -> Void)?
    }

    private enum HistoryEdit {
        case single(SourceEdit)
        case batch(SourceBatch)
    }

    private func recordLocalHistory(_ edit: HistoryEdit) {
        #if HICKORY_EDITOR_COLLABORATION
        guard document.replica == nil else { return }
        #endif
        undoEdits.append(edit)
        if undoEdits.count > 128 { undoEdits.removeFirst() }
        redoEdits.removeAll()
    }

    private func canReplay(redo: Bool) -> Bool {
        guard !installing, !input.hasMarkedInput, editingAllowed else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica { return replica.canReplayHistory(undo: !redo) }
        #endif
        return redo ? !redoEdits.isEmpty : !undoEdits.isEmpty
    }

    private func replay(redo: Bool) {
        guard canReplay(redo: redo) else { return }
        #if HICKORY_EDITOR_COLLABORATION
        if let replica = document.replica {
            var update: Data?
            let result = applyReplicaChange(replica) {
                guard let packet = replica.replayHistory(undo: !redo) else { return -1 }
                guard !packet.isEmpty else { return 0 }
                update = packet
                return 1
            }
            if result > 0, let update {
                didEdit?(base, sourceSelection)
                roomDidProduceUpdate?(update)
                didProduceUpdate?(update)
                publishLocalCaret()
            }
            return
        }
        #endif
        guard let entry = redo ? redoEdits.last : undoEdits.last else { return }
        let current = snapshot
        guard base.matches(current) else { return }
        if case .batch(let batch) = entry {
            let edits = redo ? batch.forward : batch.inverse
            let expected = redo ? batch.inverse : batch.forward
            guard zip(edits, expected).allSatisfy({ edit, prior in
                current.string(in: edit.range)?.utf8.elementsEqual(prior.text.utf8) == true
            }) else { return }
            if commitBatch(edits, selecting: redo ? batch.after : batch.before,
                           keepingViewport: batch.keepsViewport, record: { _ in
                self.moveHistory(entry, redo: redo)
            }) {
                batch.onReplay?(redo)
            }
            return
        }
        guard case .single(let edit) = entry else { return }
        let expected = redo ? edit.removed : edit.inserted
        let replacement = redo ? edit.inserted : edit.removed
        let selection = redo ? edit.after : edit.before
        let range = edit.start..<(edit.start + expected.utf16.count)
        guard current.string(in: range)?.utf8.elementsEqual(expected.utf8) == true,
              let window = replacementWindow(range, with: replacement, selection: selection,
                                             keepingViewport: edit.keepsViewport, retainingMountedWindow: true),
              document.replace(range, in: current, with: replacement) != nil else { return }
        let mountedEdit: (range: NSRange, text: String)?
        if window.start == origin, range.lowerBound >= origin, range.upperBound <= origin + mountedUnits,
           window.text.utf16.count == mountedUnits - range.count + replacement.utf16.count,
           input.text?.utf8.elementsEqual(text.utf8) == true {
            mountedEdit = (NSRange(location: range.lowerBound - origin, length: range.count), replacement)
        } else {
            mountedEdit = nil
        }
        moveHistory(entry, redo: redo)
        base = snapshot
        origin = window.start
        text = window.text
        installText(selection: selection, anchor: window.anchor, replacingMounted: mountedEdit)
        if window.anchor == nil, selection.length <= Self.maximumUnits { revealInputSelection(selection) }
        didEdit?(base, selection)
    }

    private func moveHistory(_ entry: HistoryEdit, redo: Bool) {
        if redo {
            redoEdits.removeLast()
            undoEdits.append(entry)
        } else {
            undoEdits.removeLast()
            redoEdits.append(entry)
        }
    }
    #if HICKORY_EDITOR_COLLABORATION
    @discardableResult
    public func applyRemote(_ update: Data) -> Bool {
        guard let replica = document.replica, !installing else { return false }
        if document.hasSavedPreview { return replica.merge(update) >= 0 }
        let result = applyReplicaChange(replica) { replica.merge(update) }
        if result >= 0 { container.setNeedsLayout() }
        if result > 0 {
            didApplyRemote?(base, sourceSelection)
            publishLocalCaret()
        }
        return result >= 0
    }

    private func applyReplicaChange(_ replica: RustEditorReplica, mutate: () -> Int32) -> Int32 {
        let previousSelection = sourceSelection
        let start = replica.relativePosition(in: base, offset: previousSelection.location)
        let end = previousSelection.length == 0 ? start
            : replica.relativePosition(in: base, offset: NSMaxRange(previousSelection), rightAffinity: false)
        let viewport = input.hasMarkedInput ? nil : viewportAnchor()
        let viewportPosition = viewport.flatMap { replica.relativePosition(in: base, offset: $0.offset) }
        let result = mutate()
        guard result > 0 else { return result }

        let current = snapshot
        func boundary(_ offset: Int) -> Int {
            let bounded = min(current.length, max(0, offset))
            return Self.isWindowBoundary(bounded, in: current) ? bounded : bounded - 1
        }
        let first = boundary(start.flatMap(replica.resolve) ?? previousSelection.location)
        let last = max(first, boundary(end.flatMap(replica.resolve) ?? NSMaxRange(previousSelection)))
        let selection = NSRange(location: first, length: last - first)
        let offset = boundary(viewportPosition.flatMap(replica.resolve) ?? viewport?.offset ?? first)
        base = current
        if let window = Self.window(around: NSRange(location: offset, length: 0), in: current) {
            origin = window.start
            text = window.text
            installText(selection: selection, anchor: ViewportAnchor(offset: offset, displacement: viewport?.displacement ?? 0))
        } else {
            origin = 0
            text = current.prefix(of: 0..<current.length, limit: Self.targetUnits)
            installText(selection: selection)
        }
        return result
    }
    #endif
    #if HICKORY_EDITOR_COLLABORATION
    public var localCaretPosition: Data? {
        guard !input.hasMarkedInput, let replica = document.replica else { return nil }
        return replica.relativePosition(in: base, offset: NSMaxRange(sourceSelection))
    }

    public func setPeerCaret(clientID: UInt32, relativePosition: Data?) {
        guard let replica = document.replica, replica.clientID != clientID else { return }
        if let relativePosition, !(1...64).contains(relativePosition.count) { return }
        guard peerCarets[clientID] != relativePosition else { return }
        peerCarets[clientID] = relativePosition
        container.setNeedsLayout()
    }

    public func peerCaretOffset(clientID: UInt32) -> Int? {
        guard let replica = document.replica, let position = peerCarets[clientID] else { return nil }
        return replica.resolve(position)
    }

    func peerCaretFrame(clientID: UInt32) -> CGRect? { container.peerOverlay.frames[clientID] }

    private func publishLocalCaret() {
        guard didChangeCaret != nil || roomSelectionChanged != nil,
              let position = localCaretPosition, publishedCaret != position else { return }
        publishedCaret = position
        roomSelectionChanged?()
        didChangeCaret?(position)
    }

    private func refreshPeerCarets() {
        let overlay = container.peerOverlay
        var frames: [UInt32: CGRect] = [:]
        if !installing, !input.hasMarkedInput {
            let viewport = overlay.bounds.inset(by: input.adjustedContentInset)
            for (client, anchor) in peerCarets {
                guard let offset = document.replica?.resolve(anchor), offset >= origin, offset <= origin + mountedUnits,
                      let position = input.position(from: input.beginningOfDocument, offset: offset - origin) else { continue }
                let caret = input.caretRect(for: position)
                guard !caret.isNull, !caret.isInfinite, caret.height > 0 else { continue }
                let rect = input.convert(CGRect(x: caret.minX, y: caret.minY, width: 2, height: caret.height), to: overlay)
                let visible = rect.intersection(viewport)
                if !visible.isEmpty { frames[client] = visible }
            }
        }
        overlay.frames = frames
    }
    #endif
}
private final class RustEditorUndoManager: UndoManager {
    var canReplay: ((Bool) -> Bool)?
    var replay: ((Bool) -> Void)?

    override var canUndo: Bool { canReplay?(false) == true }
    override var canRedo: Bool { canReplay?(true) == true }
    override func undo() { replay?(false) }
    override func redo() { replay?(true) }
}

@MainActor private final class RustInlineLayout: NSObject, @preconcurrency NSLayoutManagerDelegate {
    private(set) var slots: [NSRange: CGSize] = [:]
    private(set) var codeRuns: [Range<Int>] = []
    var admitsCodeRuns: (() -> Bool)?

    func updateCodeRuns(_ next: [Range<Int>], in manager: NSLayoutManager) {
        guard next != codeRuns else { return }
        codeRuns = next
        manager.delegate = self
        let units = manager.textStorage?.length ?? 0
        if units > 0 {
            manager.invalidateLayout(forCharacterRange: NSRange(location: 0, length: units), actualCharacterRange: nil)
        }
    }

    private func allowsCodeBreak(at index: Int) -> Bool {
        guard !codeRuns.isEmpty, admitsCodeRuns?() == true else { return true }
        var low = 0, high = codeRuns.count
        while low < high {
            let middle = (low + high) / 2
            if codeRuns[middle].upperBound <= index { low = middle + 1 }
            else { high = middle }
        }
        return low == codeRuns.count || index <= codeRuns[low].lowerBound
    }

    func update(_ next: [NSRange: CGSize], in manager: NSLayoutManager) {
        guard next != slots else { return }
        let changed = Set(slots.keys).union(next.keys).filter { slots[$0] != next[$0] }
        slots = next
        manager.delegate = self
        for range in changed {
            manager.invalidateGlyphs(forCharacterRange: range, changeInLength: 0, actualCharacterRange: nil)
        }
    }

    func layoutManager(_ manager: NSLayoutManager, shouldGenerateGlyphs glyphs: UnsafePointer<CGGlyph>,
                       properties: UnsafePointer<NSLayoutManager.GlyphProperty>, characterIndexes: UnsafePointer<Int>,
                       font: UIFont, forGlyphRange range: NSRange) -> Int {
        guard !slots.isEmpty else { return 0 }
        var projected = Array(UnsafeBufferPointer(start: properties, count: range.length))
        for index in projected.indices {
            let offset = characterIndexes[index]
            guard let slot = slots.keys.first(where: { NSLocationInRange(offset, $0) }) else { continue }
            projected[index] = offset == slot.location ? .controlCharacter : .null
        }
        projected.withUnsafeBufferPointer {
            manager.setGlyphs(glyphs, properties: $0.baseAddress!, characterIndexes: characterIndexes,
                              font: font, forGlyphRange: range)
        }
        return range.length
    }

    func layoutManager(_ manager: NSLayoutManager, shouldUse action: NSLayoutManager.ControlCharacterAction,
                       forControlCharacterAt index: Int) -> NSLayoutManager.ControlCharacterAction {
        slots.keys.contains { $0.location == index } ? .whitespace : action
    }

    func layoutManager(_ manager: NSLayoutManager, boundingBoxForControlGlyphAt glyphIndex: Int,
                       for textContainer: NSTextContainer, proposedLineFragment rect: CGRect,
                       glyphPosition: CGPoint, characterIndex: Int) -> CGRect {
        let size = slots.first { $0.key.location == characterIndex }?.value ?? .zero
        return CGRect(origin: .zero, size: size)
    }

    func layoutManager(_ manager: NSLayoutManager, shouldBreakLineByWordBeforeCharacterAt index: Int) -> Bool {
        allowsCodeBreak(at: index) && !slots.keys.contains { index > $0.location && NSLocationInRange(index, $0) }
    }

    func layoutManager(_ manager: NSLayoutManager, shouldBreakLineByHyphenatingBeforeCharacterAt index: Int) -> Bool {
        allowsCodeBreak(at: index)
    }

    func layoutManager(_ manager: NSLayoutManager, shouldSetLineFragmentRect rect: UnsafeMutablePointer<CGRect>,
                       lineFragmentUsedRect used: UnsafeMutablePointer<CGRect>, baselineOffset: UnsafeMutablePointer<CGFloat>,
                       in textContainer: NSTextContainer, forGlyphRange glyphs: NSRange) -> Bool {
        let characters = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
        let height = slots.filter { NSLocationInRange($0.key.location, characters) }.map(\.value.height).max() ?? 0
        let extra = height - rect.pointee.height
        guard extra > 0 else { return false }
        rect.pointee.size.height += extra
        used.pointee.size.height += extra
        baselineOffset.pointee += extra / 2
        return true
    }
}

private final class RustEditorTextView: UITextView {
    struct InputEdit {
        let range: NSRange
        let replacement: String
    }

    private var settingMark = false
    weak var surface: RustEditorSurface?
    private(set) var activeInsertion: InputEdit?
    var preparedTypedSourceInput = false
    private(set) var originalMarkedRange: NSRange?
    fileprivate let history: RustEditorUndoManager = {
        let manager = RustEditorUndoManager()
        manager.disableUndoRegistration()
        return manager
    }()
    override var undoManager: UndoManager? { history }
    var hasMarkedInput: Bool { settingMark || markedTextRange != nil }
    var didUnmark: (() -> Void)?
    var revealInputSelection: (() -> Bool)?
    #if HICKORY_EDITOR_COLLABORATION
    var didChangeMarkedInput: (() -> Void)?
    #endif

    override func canPerformAction(_ action: Selector, withSender sender: Any?) -> Bool {
        if let surface, !hasMarkedInput {
            if action == #selector(selectAll(_:)), surface.usesSourceSelectAll { return !surface.hasLargeSelection }
            if surface.hasLargeSelection {
                if action == #selector(copy(_:)) { return true }
                if action == #selector(cut(_:)) { return surface.editingAllowed }
                if action == #selector(paste(_:)) { return surface.editingAllowed && surface.pasteboard.hasStrings }
            }
        }
        return super.canPerformAction(action, withSender: sender)
    }

    override func selectAll(_ sender: Any?) {
        guard let surface, surface.usesSourceSelectAll else { super.selectAll(sender); return }
        surface.selectDocument()
    }

    override func copy(_ sender: Any?) {
        guard let surface, surface.hasLargeSelection else { super.copy(sender); return }
        surface.copyLargeSelection()
    }

    override func cut(_ sender: Any?) {
        guard let surface, surface.hasLargeSelection else { super.cut(sender); return }
        surface.copyLargeSelection(cutting: true)
    }

    override func paste(_ sender: Any?) {
        guard let surface, surface.hasLargeSelection else { super.paste(sender); return }
        guard surface.editingAllowed, let replacement = surface.pasteboard.string, !replacement.isEmpty else { return }
        surface.replaceLargeSelection(with: replacement)
    }

    override var keyCommands: [UIKeyCommand]? {
        guard !hasMarkedInput else { return super.keyCommands }
        if surface?.completionKeyAvailable?() == true {
            var commands = ["\t", "\r"].map { input in
                let command = UIKeyCommand(input: input, modifierFlags: [], action: #selector(insertCompletionKey(_:)))
                command.discoverabilityTitle = "Accept completion"
                command.wantsPriorityOverSystemBehavior = true
                return command
            }
            if surface?.handleCompletionControl != nil {
                for (input, title) in [(UIKeyCommand.inputUpArrow, "Previous completion"),
                                       (UIKeyCommand.inputDownArrow, "Next completion"),
                                       (UIKeyCommand.inputEscape, "Dismiss completions")] {
                    let command = UIKeyCommand(input: input, modifierFlags: [], action: #selector(controlCompletion(_:)))
                    command.discoverabilityTitle = title
                    command.wantsPriorityOverSystemBehavior = true
                    commands.append(command)
                }
            }
            return commands + (super.keyCommands ?? [])
        }
        guard surface?.fieldCommandsAvailable?() == true else { return super.keyCommands }
        let commands = [
            UIKeyCommand(input: "\t", modifierFlags: [], action: #selector(nextField)),
            UIKeyCommand(input: "\t", modifierFlags: .shift, action: #selector(previousField)),
            UIKeyCommand(input: UIKeyCommand.inputEscape, modifierFlags: [], action: #selector(finishFields)),
        ]
        for command in commands { command.wantsPriorityOverSystemBehavior = true }
        return commands + (super.keyCommands ?? [])
    }

    @objc private func insertCompletionKey(_ command: UIKeyCommand) {
        guard !hasMarkedInput else { return }
        let text = command.input == "\r" ? "\n" : "\t"
        if surface?.handleCompletionKey?(text) != true { insertText(text) }
    }

    @objc private func controlCompletion(_ command: UIKeyCommand) {
        guard !hasMarkedInput, let input = command.input else { return }
        surface?.handleCompletionControl?(input)
    }

    @objc private func nextField() { if surface?.handleFieldCommand?(.next) != true { insertText("\t") } }
    @objc private func previousField() { _ = surface?.handleFieldCommand?(.previous) }
    @objc private func finishFields() { _ = surface?.handleFieldCommand?(.finish) }

    override func insertText(_ text: String) {
        if let surface, surface.hasLargeSelection { surface.replaceLargeSelection(with: text); return }
        guard revealInputSelection?() ?? false else { return }
        if hasMarkedInput {
            guard permitsMarkedUpdate(text) else { return }
            updateMarkedInput { super.insertText(text) }
            return
        }
        if text == "\t", surface?.handleFieldCommand?(.next) == true { return }
        if surface?.handleOversizedInput(in: selectedRange, text: text) == true { return }
        defer { preparedTypedSourceInput = false }
        if surface?.consumeTypedSourceInput(text) == true { return }
        // UIKeyInput can edit without calling the delegate's should-change method.
        activeInsertion = InputEdit(range: selectedRange, replacement: text)
        defer { activeInsertion = nil }
        super.insertText(text)
    }

    override func deleteBackward() {
        if let surface, surface.hasLargeSelection { surface.replaceLargeSelection(with: ""); return }
        guard revealInputSelection?() ?? false else { return }
        if hasMarkedInput { updateMarkedInput { super.deleteBackward() }; return }
        if surface?.consumeTypedSourceInput(nil) == true { return }
        // When UIKit bypasses should-change, retain the actual deletion
        // target. A diff alone can choose the wrong end of a repeated word.
        let selected = selectedRange
        let units = (text ?? "") as NSString
        if selected.length > 0, NSMaxRange(selected) <= units.length {
            activeInsertion = InputEdit(range: selected, replacement: "")
        } else if selected.location > 0, selected.location <= units.length {
            activeInsertion = InputEdit(range: units.rangeOfComposedCharacterSequence(at: selected.location - 1), replacement: "")
        }
        defer { activeInsertion = nil }
        super.deleteBackward()
    }

    override func setMarkedText(_ markedText: String?, selectedRange: NSRange) {
        guard revealInputSelection?() ?? false, permitsMarkedUpdate(markedText ?? "") else { return }
        if !hasMarkedInput { originalMarkedRange = self.selectedRange }
        updateMarkedInput { super.setMarkedText(markedText, selectedRange: selectedRange) }
    }

    override func unmarkText() {
        updateMarkedInput { super.unmarkText() }
    }

    private func permitsMarkedUpdate(_ replacement: String) -> Bool {
        let range = markedTextRange.map { range in
            let start = offset(from: beginningOfDocument, to: range.start)
            return NSRange(location: start, length: offset(from: range.start, to: range.end))
        } ?? selectedRange
        return surface?.permitsMarkedInput(in: range, with: replacement) == true
    }

    private func updateMarkedInput(_ update: () -> Void) {
        let alreadyUpdating = settingMark
        settingMark = true
        update()
        settingMark = alreadyUpdating
        if alreadyUpdating { return }
        if markedTextRange == nil {
            didUnmark?()
            originalMarkedRange = nil
        }
        #if HICKORY_EDITOR_COLLABORATION
        didChangeMarkedInput?()
        #endif
    }
}
private final class RustEditorContainer: UIView {
    private let editor: UITextView
    private let indicator: RustEditorScrollIndicator
    #if HICKORY_EDITOR_COLLABORATION
    let peerOverlay = RustEditorPeerOverlay()
    #endif
    var resizeEditor: ((CGRect) -> Void)?
    var didLayout: (() -> Void)?

    init(editor: UITextView, indicator: RustEditorScrollIndicator) {
        self.editor = editor
        self.indicator = indicator
        super.init(frame: .zero)
        addSubview(editor)
        #if HICKORY_EDITOR_COLLABORATION
        addSubview(peerOverlay)
        #endif
        addSubview(indicator)
    }

    required init?(coder: NSCoder) { nil }

    override func layoutSubviews() {
        super.layoutSubviews()
        if editor.frame != bounds {
            if let resizeEditor { resizeEditor(bounds) }
            else { editor.frame = bounds }
        }
        #if HICKORY_EDITOR_COLLABORATION
        if peerOverlay.frame != bounds { peerOverlay.frame = bounds }
        #endif
        let track = CGRect(x: bounds.maxX - 22, y: bounds.minY, width: 22, height: bounds.height)
        if indicator.frame != track { indicator.frame = track }
        didLayout?()
    }
}

private final class RustEditorScrollIndicator: UIView {
    private let thumb = UIView()
    private var position = 0.0
    private var visible = 1.0
    private var grab: CGFloat = 0
    var seek: ((Double) -> Void)?

    init() {
        super.init(frame: .zero)
        thumb.backgroundColor = UIColor.secondaryLabel
        thumb.layer.cornerRadius = 1.5
        thumb.isUserInteractionEnabled = false
        addSubview(thumb)
        addGestureRecognizer(UIPanGestureRecognizer(target: self, action: #selector(drag(_:))))
        isAccessibilityElement = true
        accessibilityLabel = "Document position"
        accessibilityIdentifier = "hickory.documentPosition"
        accessibilityTraits = .adjustable
        isHidden = true
    }

    required init?(coder: NSCoder) { nil }

    func setProgress(position: Double, visible: Double) {
        self.position = position
        self.visible = visible
        isHidden = false
        accessibilityValue = position.formatted(.percent.precision(.fractionLength(0)))
        setNeedsLayout()
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let track = max(0, bounds.height - 8)
        let height = min(track, max(20, track * visible))
        thumb.frame = CGRect(x: bounds.maxX - 6, y: 4 + (track - height) * position, width: 3, height: height)
    }

    override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
        super.point(inside: point, with: event)
            && abs(point.y - thumb.frame.midY) <= max(22, thumb.frame.height / 2)
    }

    @objc private func drag(_ recognizer: UIPanGestureRecognizer) {
        let y = recognizer.location(in: self).y
        if recognizer.state == .began { grab = y - thumb.frame.minY }
        guard recognizer.state == .changed || recognizer.state == .ended else { return }
        let travel = bounds.height - 8 - thumb.frame.height
        if travel > 0 { move(to: Double((y - 4 - grab) / travel)) }
    }

    private func move(to position: Double) {
        let bounded = min(1, max(0, position))
        seek?(bounded == 1 ? 1 : bounded * max(0, 1 - visible))
    }

    override func accessibilityIncrement() { move(to: position + 0.1) }
    override func accessibilityDecrement() { move(to: position - 0.1) }
}
#if HICKORY_EDITOR_COLLABORATION
private final class RustEditorPeerOverlay: UIView {
    var frames: [UInt32: CGRect] = [:] {
        didSet { if frames != oldValue { setNeedsDisplay() } }
    }

    init() {
        super.init(frame: .zero)
        isOpaque = false
        isUserInteractionEnabled = false
        accessibilityElementsHidden = true
    }

    required init?(coder: NSCoder) { nil }

    override func draw(_ rect: CGRect) {
        for (client, frame) in frames {
            UIColor(hue: CGFloat(client % 360) / 360, saturation: 0.85, brightness: 0.8, alpha: 1).setFill()
            UIRectFill(frame)
        }
    }
}
#endif
#endif
#if HICKORY_EDITOR_COLLABORATION
@MainActor
private protocol RustEditorRoomHost: AnyObject {
    var roomReplica: RustEditorReplica? { get }
    var roomCaretPosition: Data? { get }
    var roomAllowsEditing: Bool { get set }
    func stageRoomPreview(_ expected: RustEditorSnapshot) -> Bool
    func admitRoomPreview() -> Bool
    func bindRoom(update: @escaping (Data) -> Void, caretChanged: @escaping () -> Void)
    func applyRemote(_ update: Data) -> Bool
    func setPeerCaret(clientID: UInt32, relativePosition: Data?)
}

#if os(macOS)
extension RustEditorView: RustEditorRoomHost {
    fileprivate var roomReplica: RustEditorReplica? { document.replica }
    fileprivate var roomCaretPosition: Data? {
        roomReplica?.relativePosition(in: document.snapshot(), offset: activeSourceCaret)
    }

    fileprivate func stageRoomPreview(_ expected: RustEditorSnapshot) -> Bool {
        guard !isComposingText, document.stageSavedPreview(matching: expected) else { return false }
        documentUndoManager?.removeAllActions()
        return true
    }

    fileprivate func admitRoomPreview() -> Bool { document.admitSavedPreview() }

    fileprivate func bindRoom(update: @escaping (Data) -> Void, caretChanged: @escaping () -> Void) {
        didProduceUpdate = update
        roomSelectionChanged = caretChanged
    }
}
#elseif os(iOS)
extension RustEditorSurface: RustEditorRoomHost {
    fileprivate var roomReplica: RustEditorReplica? { document.replica }
    fileprivate var roomCaretPosition: Data? { localCaretPosition }

    fileprivate func stageRoomPreview(_ expected: RustEditorSnapshot) -> Bool {
        guard !input.hasMarkedInput, document.stageSavedPreview(matching: expected) else { return false }
        undoEdits.removeAll()
        redoEdits.removeAll()
        return true
    }

    fileprivate func admitRoomPreview() -> Bool {
        guard document.admitSavedPreview() else { return false }
        base = snapshot
        container.setNeedsLayout()
        return true
    }

    fileprivate func bindRoom(update: @escaping (Data) -> Void, caretChanged: @escaping () -> Void) {
        roomDidProduceUpdate = update
        roomSelectionChanged = caretChanged
    }
}
#endif

private struct RoomFrame {
    private var bytes: [UInt8]
    private var index = 0

    init(_ bytes: Data = Data()) { self.bytes = Array(bytes) }
    var data: Data { Data(bytes) }
    var more: Bool { index < bytes.count }

    mutating func put(_ value: UInt64) {
        var remaining = value
        while remaining >= 128 {
            bytes.append(UInt8(remaining & 127) | 128)
            remaining >>= 7
        }
        bytes.append(UInt8(remaining))
    }

    mutating func put(_ data: Data) {
        put(UInt64(data.count))
        bytes.append(contentsOf: data)
    }

    mutating func number() throws -> UInt64 {
        var value: UInt64 = 0
        for shift in stride(from: 0, through: 63, by: 7) {
            guard more else { throw RoomProtocolError.invalidFrame }
            let byte = bytes[index]
            index += 1
            let payload = UInt64(byte & 127)
            guard payload <= UInt64.max >> shift else { throw RoomProtocolError.invalidFrame }
            value |= payload << shift
            if byte < 128 { return value }
        }
        throw RoomProtocolError.invalidFrame
    }

    mutating func payload() throws -> Data {
        guard let count = Int(exactly: try number()), count <= bytes.count - index else {
            throw RoomProtocolError.invalidFrame
        }
        let range = index..<(index + count)
        index += count
        return Data(bytes[range])
    }
}

private enum RoomProtocolError: Error { case invalidFrame, rejectedUpdate, previewConflict }

@MainActor
public final class RustEditorRoom {
    public enum State: Equatable { case connecting, synced, offline, failed, closed }
    public private(set) var state: State = .connecting {
        didSet { if state != oldValue { didChangeState?(state) } }
    }
    public var didChangeState: ((State) -> Void)?

    private let replica: RustEditorReplica
    private weak var editor: (any RustEditorRoomHost)?
    private let endpoint: URL
    private let session: URLSession
    private var socket: URLSessionWebSocketTask?
    private var reader: Task<Void, Never>?
    private var writer: Task<Void, Never>?
    private var heartbeat: Task<Void, Never>?
    private var reconnect: Task<Void, Never>?
    private var responseDeadline: Task<Void, Never>?
    private var lastProbe: ContinuousClock.Instant?
    private var retryCount = 0
    private var outgoing: [Data] = []
    private var admitted = false
    private var suspended = false
    private var hasLocalEdits = false
    private var caretPosition: Data?
    private var clock: UInt64 = 0
    private var lastPresence: ContinuousClock.Instant?

    private struct Peer {
        let clock: UInt64
        var lastSeen: ContinuousClock.Instant
        var position: Data?
    }
    private var peers: [UInt32: Peer] = [:]

    public convenience init?(surface: RustEditorSurface, endpoint: URL, session: URLSession = .shared,
                             adoptingSavedSource expected: RustEditorSnapshot? = nil) {
        #if os(macOS)
        self.init(editor: surface.editor, endpoint: endpoint, session: session, adoptingSavedSource: expected)
        #else
        self.init(editor: surface, endpoint: endpoint, session: session, adoptingSavedSource: expected)
        #endif
    }

    private init?(editor: any RustEditorRoomHost, endpoint: URL, session: URLSession,
                  adoptingSavedSource expected: RustEditorSnapshot?) {
        guard ["ws", "wss"].contains(endpoint.scheme?.lowercased() ?? "") else { return nil }
        if let expected, !editor.stageRoomPreview(expected) { return nil }
        guard let replica = editor.roomReplica else { return nil }
        self.replica = replica
        self.editor = editor
        self.endpoint = endpoint
        self.session = session
        editor.roomAllowsEditing = false
        editor.bindRoom(update: { [weak self] update in
            guard let self else { return }
            self.hasLocalEdits = true
            self.sendSync(2, update)
        }, caretChanged: { [weak self] in self?.publishCaret() })
        connect()
        heartbeat = Task { @MainActor [weak self] in
            while !Task.isCancelled {
                do { try await Task.sleep(for: .seconds(3)) } catch { return }
                guard let self else { return }
                self.expireCarets()
                if self.state == .synced {
                    self.probeConnection()
                    if self.lastPresence.map({ $0.duration(to: .now) >= .seconds(15) }) ?? true {
                        self.sendPresence()
                    }
                }
            }
        }
    }

    deinit {
        reader?.cancel()
        writer?.cancel()
        heartbeat?.cancel()
        reconnect?.cancel()
        responseDeadline?.cancel()
        socket?.cancel(with: .goingAway, reason: nil)
    }

    /// Pause the socket for a host lifecycle transition. An admitted editor can still edit locally.
    public func suspend() {
        guard !suspended, state != .closed, state != .failed else { return }
        suspended = true
        reconnect?.cancel(); reconnect = nil
        resetConnection()
        state = .offline
    }

    public func resume() {
        guard suspended, state != .closed, state != .failed else { return }
        suspended = false
        connect()
    }

    /// Bring down presence before closing. The mounted replica remains readable.
    public func close() async {
        guard state != .closed else { return }
        let connection = socket
        let removal = presenceFrame(removing: true)
        let pending = writer
        editor?.roomAllowsEditing = false
        state = .closed
        heartbeat?.cancel()
        reconnect?.cancel(); reconnect = nil
        cancelResponseDeadline()
        reader?.cancel()
        clearCarets()
        await pending?.value
        socket = nil
        outgoing.removeAll()
        if let connection {
            if let removal { try? await connection.send(.data(removal)) }
            connection.cancel(with: .normalClosure, reason: nil)
        }
    }

    private func connect() {
        guard socket == nil, !suspended, state != .closed, state != .failed else { return }
        reconnect?.cancel(); reconnect = nil
        state = .connecting
        guard !suspended, state == .connecting else { return }
        let connection = session.webSocketTask(with: endpoint)
        socket = connection
        connection.resume()
        requireResponse(from: connection, within: .seconds(8))
        if let vector = replica.stateVector() { sendSync(0, vector) }
        reader = Task { @MainActor [weak self, weak connection] in
            guard let connection else { return }
            while !Task.isCancelled {
                do {
                    let message = try await connection.receive()
                    guard let self, self.socket === connection, self.state != .closed else { return }
                    if case .data(let data) = message { try self.receive(data) }
                } catch is RoomProtocolError {
                    self?.fail(connection)
                    return
                } catch {
                    self?.disconnected(connection)
                    return
                }
            }
        }
    }

    private func sendSync(_ kind: UInt64, _ update: Data) {
        var frame = RoomFrame()
        frame.put(0)
        frame.put(0)
        frame.put(kind)
        frame.put(update)
        send(frame.data)
    }

    private func send(_ frame: Data) {
        guard let connection = socket, state != .closed && state != .failed else { return }
        outgoing.append(frame)
        guard writer == nil else { return }
        writer = Task { @MainActor [weak self, weak connection] in
            guard let connection else { return }
            while let self, self.socket === connection, !self.outgoing.isEmpty, !Task.isCancelled {
                let next = self.outgoing.removeFirst()
                do { try await connection.send(.data(next)) }
                catch { self.disconnected(connection); return }
            }
            if let self, self.socket === connection { self.writer = nil }
        }
    }

    private func disconnected(_ connection: URLSessionWebSocketTask) {
        guard socket === connection, state != .closed && state != .failed else { return }
        resetConnection()
        state = .offline
        guard !suspended, state == .offline else { return }
        let delay = Duration.milliseconds(500 << retryCount)
        retryCount = min(retryCount + 1, 4)
        reconnect = Task { @MainActor [weak self] in
            do { try await Task.sleep(for: delay) } catch { return }
            self?.connect()
        }
    }

    private func fail(_ connection: URLSessionWebSocketTask) {
        guard socket === connection else { return }
        resetConnection()
        editor?.roomAllowsEditing = false
        state = .failed
        heartbeat?.cancel()
    }

    private func resetConnection() {
        let connection = socket
        socket = nil
        cancelResponseDeadline()
        lastProbe = nil
        reader?.cancel(); reader = nil
        writer?.cancel(); writer = nil
        outgoing.removeAll()
        clearCarets()
        connection?.cancel(with: .goingAway, reason: nil)
    }

    private func cancelResponseDeadline() {
        responseDeadline?.cancel()
        responseDeadline = nil
    }

    // An open TCP connection can stop delivering frames without closing.
    // Time out both initial room admission and a missing WebSocket pong.
    private func requireResponse(from connection: URLSessionWebSocketTask, within timeout: Duration) {
        cancelResponseDeadline()
        responseDeadline = Task { @MainActor [weak self, weak connection] in
            do { try await Task.sleep(for: timeout) } catch { return }
            if let connection { self?.disconnected(connection) }
        }
    }

    private func probeConnection() {
        guard let connection = socket, responseDeadline == nil,
              lastProbe.map({ $0.duration(to: .now) >= .seconds(12) }) ?? true else { return }
        lastProbe = .now
        requireResponse(from: connection, within: .seconds(5))
        connection.sendPing { [weak self, weak connection] error in
            Task { @MainActor in
                guard let self, let connection, self.socket === connection, self.state == .synced else { return }
                if error != nil { self.disconnected(connection) }
                else { self.cancelResponseDeadline() }
            }
        }
    }

    private func receive(_ data: Data) throws {
        var frame = RoomFrame(data)
        guard frame.more, try frame.number() == 0 else { return }
        while frame.more {
            switch try frame.number() {
            case 0:
                let kind = try frame.number()
                let payload = try frame.payload()
                switch kind {
                case 0:
                    if hasLocalEdits, let update = replica.update(since: payload) { sendSync(1, update) }
                case 1, 2:
                    guard editor?.applyRemote(payload) == true else { throw RoomProtocolError.rejectedUpdate }
                    if kind == 1 {
                        guard let editor, editor.admitRoomPreview() else { throw RoomProtocolError.previewConflict }
                        if state == .connecting {
                            cancelResponseDeadline()
                            retryCount = 0
                            lastProbe = .now
                        }
                        admitted = true
                        editor.roomAllowsEditing = true
                        state = .synced
                        publishCaret()
                        sendPresence()
                    }
                default: throw RoomProtocolError.invalidFrame
                }
            case 1: receivePresence(try frame.payload())
            default: return
            }
        }
    }

    private func publishCaret() {
        guard let editor, admitted else { return }
        let position = editor.roomCaretPosition
        guard position != caretPosition else { return }
        caretPosition = position
        if state == .synced { sendPresence() }
    }

    private func presenceFrame(removing: Bool = false) -> Data? {
        guard admitted else { return nil }
        let value: Any
        if removing { value = NSNull() }
        else { value = caretPosition.map { ["hickoryRustCaret": Array($0)] } ?? [:] }
        guard let json = try? JSONSerialization.data(withJSONObject: value, options: .fragmentsAllowed) else { return nil }
        clock += 1
        var payload = RoomFrame()
        payload.put(1)
        payload.put(UInt64(replica.clientID))
        payload.put(clock)
        payload.put(json)
        var frame = RoomFrame()
        frame.put(0)
        frame.put(1)
        frame.put(payload.data)
        return frame.data
    }

    private func sendPresence() {
        if let frame = presenceFrame() {
            lastPresence = .now
            send(frame)
        }
    }

    private func receivePresence(_ data: Data) {
        var frame = RoomFrame(data)
        guard let count = try? frame.number(), count <= UInt64(data.count) else { return }
        for _ in 0..<count {
            guard let id = try? frame.number(), let client = UInt32(exactly: id),
                  let counter = try? frame.number(), let bytes = try? frame.payload() else { return }
            guard client != replica.clientID, let value = try? JSONSerialization.jsonObject(with: bytes, options: .fragmentsAllowed) else { continue }
            if let last = peers[client], counter < last.clock || (counter == last.clock && !(value is NSNull)) { continue }
            let raw = (value as? [String: Any])?["hickoryRustCaret"] as? [UInt8]
            let position = raw.flatMap { (1...64).contains($0.count) ? Data($0) : nil }
            peers[client] = Peer(clock: counter, lastSeen: .now, position: position)
            editor?.setPeerCaret(clientID: client, relativePosition: position)
        }
    }

    private func expireCarets() {
        let now = ContinuousClock.now
        for (client, var peer) in peers where peer.position != nil && peer.lastSeen.duration(to: now) >= .seconds(30) {
            peer.position = nil
            peers[client] = peer
            editor?.setPeerCaret(clientID: client, relativePosition: nil)
        }
    }

    private func clearCarets() {
        for client in peers.keys { editor?.setPeerCaret(clientID: client, relativePosition: nil) }
        peers.removeAll()
    }
}
#endif
