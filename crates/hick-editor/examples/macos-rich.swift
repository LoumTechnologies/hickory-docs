import AppKit
import HickoryRustEditor
import SwiftUI

private enum PreviewError: Error {
    case source, render
}

@main
struct RichPreview {
    @MainActor
    static func main() {
        guard CommandLine.arguments.count == 2 else {
            FileHandle.standardError.write(Data("Usage: rich-preview NEW_OUTPUT_FOLDER\n".utf8))
            exit(2)
        }
        let folder = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        do {
            try capture(in: folder)
        } catch {
            let message = "Rich preview failed for \(folder.path). Try a fresh folder from a signed-in macOS desktop. \(error)\n"
            FileHandle.standardError.write(Data(message.utf8))
            exit(1)
        }
    }

    @MainActor
    private static func capture(in folder: URL) throws {
        let source = """
        Model results

        The fitted coefficient is `one-third`.

        $$
        \\int_0^1 x^2 \\, dx = \\frac{1}{3}
        $$

        | Sample | Result |
        | --- | --- |
        | A | 0.33 |
        | B | 0.34 |

        The source stays editable.
        """
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        guard let surface = RustEditorSurface(text: source, font: font) else { throw PreviewError.source }
        let window = NSWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 275),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.title = "Rich editor projection"
        window.appearance = NSAppearance(named: .aqua)
        let host = NSHostingView(rootView: RustEditor(surface: surface))
        host.sizingOptions = []
        window.contentView = host
        window.makeKeyAndOrderFront(nil)
        defer { window.orderOut(nil) }
        host.layoutSubtreeIfNeeded()

        let snapshot = surface.editor.document.snapshot()
        let styles = [
            span("Model results", source: source, color: .labelColor, font: .monospacedSystemFont(ofSize: 14, weight: .bold)),
            span("`one-third`", source: source, color: .systemIndigo, font: font)
        ]
        let blocks = [
            EditorBlock(lines: 4..<7, height: 48) { rect in
                let equation = NSAttributedString(
                    string: "∫₀¹ x² dx = ⅓",
                    attributes: [.font: NSFont.systemFont(ofSize: 23), .foregroundColor: NSColor.labelColor]
                )
                equation.draw(at: NSPoint(x: rect.minX + (rect.width - equation.size().width) / 2,
                                           y: rect.minY + 10))
            },
            EditorBlock(lines: 8..<12, height: 84, draw: drawTable),
        ]
        guard surface.editor.present(source: snapshot, blocks: blocks, styles: styles),
              snapshot.string(in: 0..<snapshot.length) == source else { throw PreviewError.source }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        try render(surface.scroll, to: folder.appendingPathComponent("projected.png"))

        guard let equationSource = snapshot.line(5) else { throw PreviewError.source }
        surface.editor.setCaret(equationSource.lowerBound)
        try render(surface.scroll, to: folder.appendingPathComponent("source.png"))
        surface.editor.insertText(" ")
        let current = surface.editor.document.snapshot()
        guard !surface.editor.present(source: snapshot, blocks: blocks, styles: styles),
              let edited = current.string(in: 0..<current.length),
              edited == (source as NSString).replacingCharacters(in: NSRange(location: equationSource.lowerBound, length: 0), with: " ")
        else { throw PreviewError.source }
        // Make the viewport sit below both blocks and leave enough text beyond
        // the caret for the scroll view to absorb any change in block height.
        surface.editor.setCaret(current.length)
        surface.editor.insertText(String(repeating: "\nordinary text", count: 110))
        let longSource = surface.editor.document.snapshot()
        guard let middle = longSource.line(80) else { throw PreviewError.source }
        surface.editor.setCaret(middle.lowerBound)
        let selected = surface.editor.sourceSelection
        let beforeY = surface.scroll.contentView.bounds.origin.y
        let ordinaryHeight = NSLayoutManager().defaultLineHeight(for: font)
        let expectedShift = 48 + 84 - 7 * ordinaryHeight
        guard beforeY > 12 * ordinaryHeight,
              surface.editor.present(source: longSource, blocks: blocks, styles: styles),
              surface.editor.sourceSelection == selected,
              abs(surface.scroll.contentView.bounds.origin.y - beforeY - expectedShift) < 1
        else { throw PreviewError.source }

        print("Rendered a rich viewport, revealed source, refused stale geometry and retained the scrolled source position.")
    }

    private static func span(_ needle: String, source: String, color: NSColor, font: NSFont) -> EditorSpan {
        let range = (source as NSString).range(of: needle)
        return EditorSpan(range: range.location..<NSMaxRange(range), attributes: [.font: font, .foregroundColor: color])
    }

    @MainActor
    private static func drawTable(_ rect: NSRect) {
        let width = min(rect.width, 340)
        let rowHeight = rect.height / 3
        let entries = [["Sample", "Result"], ["A", "0.33"], ["B", "0.34"]]
        for (row, columns) in entries.enumerated() {
            let y = rect.minY + CGFloat(row) * rowHeight
            for (column, title) in columns.enumerated() {
                let x = rect.minX + CGFloat(column) * width / 2
                let cell = NSRect(x: x, y: y, width: width / 2, height: rowHeight)
                (row == 0 ? NSColor.controlBackgroundColor : NSColor.textBackgroundColor).setFill()
                cell.fill()
                NSColor.separatorColor.setStroke()
                NSBezierPath(rect: cell.insetBy(dx: 0.25, dy: 0.25)).stroke()
                NSAttributedString(string: title, attributes: [
                    .font: NSFont.systemFont(ofSize: 13, weight: row == 0 ? .semibold : .regular),
                    .foregroundColor: NSColor.labelColor
                ]).draw(at: NSPoint(x: x + 8, y: y + 5))
            }
        }
    }

    @MainActor
    private static func render(_ view: NSView, to url: URL) throws {
        view.layoutSubtreeIfNeeded()
        guard let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds) else { throw PreviewError.render }
        view.cacheDisplay(in: view.bounds, to: bitmap)
        guard let png = bitmap.representation(using: .png, properties: [:]) else { throw PreviewError.render }
        try png.write(to: url, options: .atomic)
    }
}
