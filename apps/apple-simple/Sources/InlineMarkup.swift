import Foundation
#if os(macOS) && canImport(HickoryRustEditor)
import HickoryRustEditor
#endif
// Diagram links are paths relative to the document, bounded by the workspace root.
func diagramFilePath(_ href: String, relativeTo source: String) -> String? {
    guard !href.isEmpty, !href.contains(":"), !href.hasPrefix("/"), !href.contains("\\"), !href.contains("\n") else { return nil }
    guard let path = href.removingPercentEncoding,
          !path.contains(where: { $0.isNewline || $0 == "\0" }) else { return nil }
    guard !path.contains(":"), !path.hasPrefix("/"), !path.contains("\\") else { return nil }
    var parts = source.split(separator: "/").dropLast().map(String.init)
    for part in path.split(separator: "/") {
        if part == ".." { guard !parts.isEmpty else { return nil }; parts.removeLast() }
        else if part != "." { parts.append(String(part)) }
    }
    return parts.isEmpty ? nil : parts.joined(separator: "/")
}
func workspaceLinkTarget(_ href: String, relativeTo source: String) -> (path: String, line: Int?)? {
    let parts = href.split(separator: "#", maxSplits: 1, omittingEmptySubsequences: false)
    guard let first = parts.first, let path = diagramFilePath(String(first), relativeTo: source) else { return nil }
    let line = parts.count == 2 && parts[1].hasPrefix("L") ? Int(parts[1].dropFirst()) : nil
    return (path, line.flatMap { $0 > 0 ? $0 - 1 : nil })
}
struct InlineLink: Equatable, Sendable {
    var range: NSRange
    var sourceRange: NSRange
    var href: String

    static func == (lhs: Self, rhs: Self) -> Bool {
        lhs.range == rhs.range && lhs.sourceRange == rhs.sourceRange && exactUTF8(lhs.href, rhs.href)
    }
}
struct InlineMark: Sendable { var kind: String; var range: NSRange; var level: Int = 0 }
struct InlineCell: Identifiable, Sendable { var line: Int; var column: Int; var range: NSRange; var value: String; var format = "markdown"; var delimiter = ","; var id: Int { range.location } }
struct InlineEquation: Identifiable, Sendable {
    var line: Int; var range: NSRange; var body: String
    // Edits target the body; presentation replaces the complete authored syntax.
    var presentationRange: NSRange? = nil
    var displayBlock = false
    var renderedRange: NSRange { presentationRange ?? range }
    var id: Int { range.location }
}
// Typeset glyphs have no one-to-one TeX position. Map across the visible body
// and snap to a whole grapheme so the next native edit can start safely.
func equationSourceCaret(_ equation: InlineEquation, fraction: CGFloat) -> Int {
    let leading = equation.body.prefix(while: \.isWhitespace).utf16.count
    let body = equation.body.trimmingCharacters(in: .whitespacesAndNewlines)
    let boundaries = body.indices.map { $0.utf16Offset(in: body) } + [body.utf16.count]
    let target = Int((CGFloat(body.utf16.count) * min(1, max(0, fraction))).rounded())
    let nearest = boundaries.min { abs($0 - target) < abs($1 - target) } ?? 0
    return equation.range.location + min(equation.range.length, leading + nearest)
}
struct InlineDiagram: Identifiable, Sendable { var line: Int; var range: NSRange; var body: String; var renderer: String; var id: Int { range.location } }
struct MarkdownMarker: Sendable {
    var range: NSRange
    var label: String
}

struct MarkdownBlockLine: Sendable {
    var range: NSRange
    var quoteStart: Int?
    var quotePrefix: NSRange?
    var markers: [MarkdownMarker]
}

extension InlineSnapshot {
    func markdownGlyphs(carets: [Int]) -> [Int: UInt16] {
        let active = blockLines.filter { line in
            carets.contains { $0 >= line.range.location && $0 <= NSMaxRange(line.range) }
        }
        let activeRows = Set(active.map { $0.range.location })
        let activeQuotes = Set(active.compactMap(\.quoteStart))
        var glyphs: [Int: UInt16] = [:]
        for line in blockLines where !activeRows.contains(line.range.location) {
            if let quote = line.quoteStart, activeQuotes.contains(quote) { continue }
            for marker in line.markers {
                let label = Array(marker.label.utf16)
                for index in 0..<marker.range.length {
                    // A zero entry suppresses a glyph without moving any source offset.
                    glyphs[marker.range.location + index] = index < label.count ? label[index] : 0
                }
            }
        }
        // A joined continuation contributes one display space. Its quote
        // marker and indentation are still in the source for selection and copy.
        for paragraph in proseParagraphs {
            for line in paragraph.dropFirst() where line < lineStarts.count {
                let start = lineStarts[line]
                glyphs[start - 1] = 32
                for offset in start..<(start + (prosePrefixes[line] ?? 0)) { glyphs[offset] = 0 }
            }
        }
        return glyphs
    }

    func quoteContents(_ selection: NSRange) -> String? {
        let text = source as NSString, end = NSMaxRange(selection)
        guard selection.length > 0, end <= text.length,
              let first = blockLines.first(where: { selection.location >= $0.range.location && selection.location <= NSMaxRange($0.range) }),
              let quote = first.quoteStart,
              let last = blockLines.last(where: { $0.quoteStart == quote }),
              end <= NSMaxRange(last.range) + 1 else { return nil }
        var parts: [String] = [], offset = selection.location
        for line in blockLines where line.quoteStart == quote {
            guard let prefix = line.quotePrefix, NSMaxRange(prefix) > offset, prefix.location < end else { continue }
            let stop = max(offset, prefix.location)
            parts.append(text.substring(with: NSRange(location: offset, length: stop - offset)))
            offset = min(end, NSMaxRange(prefix))
        }
        guard offset > selection.location else { return nil }
        parts.append(text.substring(with: NSRange(location: offset, length: end - offset)))
        return parts.joined()
    }
}

struct InlineSnapshot: Sendable { var blockLines: [MarkdownBlockLine] = []; var diagrams: [InlineDiagram] = []; var source: String; var lineStarts: [Int] = [0]; var marks: [InlineMark] = []; var codeLines = IndexSet(); var cells: [InlineCell] = []; var equations: [InlineEquation] = []; var debug = InlineDebugContext(); var gridOverrides: [InlineTable] = []; var links: [InlineLink] = []; var media: [InlineLink] = []; var proseParagraphs: [Range<Int>] = []; var prosePrefixes: [Int: Int] = [:]; var syntaxCache = InlineSyntaxCache() }

let rustParagraphWrappingEnabled = ProcessInfo.processInfo.environment["HICKORY_RUST_WRAP"] != "0"
// Tables are presentation ranges over the original source, never replacement text.
struct InlineTable: Identifiable, Sendable {
    var range: NSRange; var rows: [[InlineCell]]
    var id: Int { range.location }
    var preferredHeight: CGFloat? = nil
    var height: CGFloat { preferredHeight ?? min(420, CGFloat(rows.count + 1) * 30 + 2) }
}
struct InlinePresentationChange {
    let prefix: Int
    let end: Int
    let delta: Int

    init(from old: NSString, to new: NSString) {
        var prefix = 0, suffix = 0
        while prefix < min(old.length, new.length), old.character(at: prefix) == new.character(at: prefix) { prefix += 1 }
        while suffix < min(old.length, new.length) - prefix,
              old.character(at: old.length - suffix - 1) == new.character(at: new.length - suffix - 1) { suffix += 1 }
        self.prefix = prefix
        end = old.length - suffix
        delta = new.length - old.length
    }

    func map(_ range: NSRange) -> NSRange? {
        if NSMaxRange(range) <= prefix { return range }
        if range.location >= end { return NSRange(location: range.location + delta, length: range.length) }
        return nil
    }
}

func tablePresentation(_ snapshot: InlineSnapshot, source: String) -> InlineSnapshot {
    if exactUTF8(snapshot.source,source) { return snapshot }
    guard !snapshot.cells.isEmpty || !snapshot.gridOverrides.isEmpty || !snapshot.diagrams.isEmpty ||
          !snapshot.equations.isEmpty || !snapshot.marks.isEmpty || !snapshot.blockLines.isEmpty || !snapshot.proseParagraphs.isEmpty else {
        return InlineSnapshot(source: source)
    }
    let text = source as NSString
    let change = InlinePresentationChange(from: snapshot.source as NSString, to: text)
    let prefix = change.prefix, end = change.end, delta = change.delta
    let new = source.utf16
    var result = InlineSnapshot(source: source)
    let old = snapshot.source as NSString
    let removed = old.substring(with: NSRange(location: prefix, length: end - prefix))
    let inserted = text.substring(with: NSRange(location: prefix, length: end + delta - prefix))
    let changesGridStructure = (removed + inserted).contains { "\n,|".contains($0) }
    let insertsBlankLine = prefix == end && inserted.utf16.last == 10 &&
        inserted.utf16.allSatisfy { [9, 10, 13, 32].contains($0) }
    // Preserve a changed grid's anchor until the background scanner supplies new cells.
    // These old rows grant no write authority; the host edits the exact new range.
    result.gridOverrides = inlineTables(snapshot).compactMap { table in
        if insertsBlankLine, prefix == table.range.location, table.rows.first?.first?.format == "markdown" { return nil }
        let tail = NSMaxRange(table.range)
        let insertionAfterNewline = prefix == end && prefix >= tail && prefix - tail <= 2 && old.substring(with: NSRange(location: tail, length: prefix - tail)).allSatisfy { $0 == "\r" || $0 == "\n" }
        guard prefix >= table.range.location, (end <= tail || insertionAfterNewline), end >= table.range.location,
              changesGridStructure else { return nil }
        var table = table; table.range.length += delta
        return table.range.length > 0 ? table : nil
    }
    for (index, char) in new.enumerated() where char == 10 { result.lineStarts.append(index + 1) }
    // Keep previously classified prose flowing while the new scan is pending.
    // Recheck only affected rows; these provisional ranges are display-only.
    let oldCount = old.length
    for paragraph in snapshot.proseParagraphs {
        guard paragraph.lowerBound < snapshot.lineStarts.count else { continue }
        let start = snapshot.lineStarts[paragraph.lowerBound]
        let stop = paragraph.upperBound < snapshot.lineStarts.count ? snapshot.lineStarts[paragraph.upperBound] : oldCount
        let mappedStart = start <= prefix ? start : start >= end ? start + delta : prefix
        let mappedStop = stop <= prefix ? stop : stop >= end ? stop + delta : prefix
        guard mappedStart < mappedStop, mappedStart >= 0, mappedStop <= text.length else { continue }
        let first = inlineLineAt(mappedStart, starts: result.lineStarts)
        let last = inlineLineAt(mappedStop - 1, starts: result.lineStarts)
        var run: Int?
        for line in first...last {
            let from = result.lineStarts[line]
            let to = line + 1 < result.lineStarts.count ? result.lineStarts[line + 1] : text.length
            let row = text.substring(with: NSRange(location: from, length: to - from)).trimmingCharacters(in: .newlines)
            let ordinary = !row.trimmingCharacters(in: .whitespaces).isEmpty &&
                row.range(of: #"^\s*(?:#|>|[+*-]\s|[0-9]+[.)]\s|[`~]{3}|<|[-=_*]{3})"#, options: .regularExpression) == nil &&
                !row.contains("|") && !row.contains("<") && !row.hasSuffix("  ") && !row.hasSuffix("\\")
            if ordinary { if run == nil { run = line } }
            else { if let run, line - run > 1 { result.proseParagraphs.append(run..<line) }; run = nil }
        }
        if let run, last + 1 - run > 1 { result.proseParagraphs.append(run..<(last + 1)) }
    }

    result.cells = snapshot.cells.compactMap { cell in
        var cell = cell
        if NSMaxRange(cell.range) <= prefix { }
        else if cell.range.location >= end { cell.range.location += delta }
        else if cell.range.location <= prefix, NSMaxRange(cell.range) >= end,
                !inserted.utf16.contains(10) { cell.range.length += delta }
        else { return nil }
        guard cell.range.location >= 0, cell.range.length >= 0, NSMaxRange(cell.range) <= text.length else { return nil }
        cell.line = inlineLineAt(cell.range.location, starts: result.lineStarts)
        let raw = text.substring(with: cell.range)
        cell.value = cell.format == "csv" && raw.hasPrefix("\"") && raw.hasSuffix("\"") && raw.count >= 2
            ? String(raw.dropFirst().dropLast()).replacingOccurrences(of: "\"\"", with: "\"")
            : raw.replacingOccurrences(of: "\\|", with: "|").replacingOccurrences(of: "\\\\", with: "\\")
        return cell
    }
    result.diagrams = snapshot.diagrams.compactMap { diagram in
        guard let range = change.map(diagram.range) else { return nil }
        var diagram = diagram
        diagram.range = range
        diagram.line = inlineLineAt(range.location, starts: result.lineStarts)
        return diagram
    }
    result.equations = snapshot.equations.compactMap { equation in
        guard let rendered = change.map(equation.renderedRange) else { return nil }
        var equation = equation
        let delta = rendered.location - equation.renderedRange.location
        equation.range.location += delta
        equation.presentationRange = rendered
        equation.line = inlineLineAt(rendered.location, starts: result.lineStarts)
        return equation
    }
    result.marks = snapshot.marks.compactMap { mark in
        change.map(mark.range).map { InlineMark(kind: mark.kind, range: $0, level: mark.level) }
    }
    let quotes = Dictionary(grouping: snapshot.blockLines.compactMap { line in
        line.quoteStart.map { ($0, line.range) }
    }, by: { $0.0 })
    let retainedQuotes = quotes.compactMapValues { lines -> Int? in
        guard let first = lines.first?.1, let last = lines.last?.1,
              let mapped = change.map(NSUnionRange(first, last)) else { return nil }
        return mapped.location + lines[0].0 - first.location
    }
    result.blockLines = snapshot.blockLines.compactMap { line in
        guard let range = change.map(line.range) else { return nil }
        let quote = line.quoteStart.flatMap { retainedQuotes[$0] }
        guard line.quoteStart == nil || quote != nil else { return nil }
        var line = line
        line.range = range
        line.quoteStart = quote
        line.quotePrefix = line.quotePrefix.flatMap(change.map)
        line.markers = line.markers.compactMap { marker in
            change.map(marker.range).map { MarkdownMarker(range: $0, label: marker.label) }
        }
        return line
    }
    return result
}
func inlineTables(_ snapshot: InlineSnapshot) -> [InlineTable] {
    let source = snapshot.source as NSString
    let lines = Dictionary(grouping: snapshot.cells.filter { $0.format == "markdown" }, by: \.line)
    var result: [InlineTable] = [], consumed = Set<Int>()
    for line in lines.keys.sorted() where !consumed.contains(line) {
        guard let header = lines[line], line + 1 < snapshot.lineStarts.count,
              lines[line + 1] == nil else { continue }
        let separator = source.substring(with: source.lineRange(for: NSRange(location: snapshot.lineStarts[line + 1], length: 0))).trimmingCharacters(in: .whitespacesAndNewlines)
        guard !separator.isEmpty, separator.contains("-"), separator.allSatisfy({ "|:- \t".contains($0) }) else { continue }
        var rows = [header], last = line + 1, next = line + 2
        consumed.insert(line)
        while let cells = lines[next] { rows.append(cells); consumed.insert(next); last = next; next += 1 }
        var start = snapshot.lineStarts[line]
        if line > 0 {
            let previous = source.substring(with: NSRange(location: snapshot.lineStarts[line - 1], length: start - snapshot.lineStarts[line - 1])).trimmingCharacters(in: .whitespacesAndNewlines)
            if previous.hasPrefix("<" + "!-- hickory-table-formats: ") && previous.hasSuffix(" --" + ">") { start = snapshot.lineStarts[line - 1] }
        }
        let end = NSMaxRange(source.lineRange(for: NSRange(location: snapshot.lineStarts[last], length: 0)))
        // Retain the final newline outside the replacement so following prose keeps its own paragraph.
        var to = end
        while to > start && [10, 13].contains(Int(source.character(at: to - 1))) { to -= 1 }
        result.append(InlineTable(range: NSRange(location: start, length: to - start), rows: rows))
    }
    let csv = snapshot.cells.filter { $0.format == "csv" }.sorted { $0.range.location < $1.range.location }
    var groups: [[InlineCell]] = []
    for cell in csv {
        if let last = groups.last?.last {
            let gap = source.substring(with: NSRange(location: NSMaxRange(last.range), length: cell.range.location - NSMaxRange(last.range)))
            if gap.allSatisfy({ $0.isNewline || cell.delimiter.contains($0) }) { groups[groups.count - 1].append(cell); continue }
        }
        groups.append([cell])
    }
    for cells in groups {
        guard let first = cells.first, let last = cells.last else { continue }
        var rows: [[InlineCell]] = []
        for cell in cells { if cell.column == 0 { rows.append([]) }; rows[rows.count - 1].append(cell) }
        result.append(InlineTable(range: NSRange(location: first.range.location, length: NSMaxRange(last.range) - first.range.location), rows: rows))
    }
    return (result.filter { table in !snapshot.gridOverrides.contains { NSIntersectionRange($0.range, table.range).length > 0 } } + snapshot.gridOverrides).sorted { $0.range.location < $1.range.location }
}
func inlineCellText(_ value: String, format: String = "markdown", delimiter: String = ",") -> String {
    if format == "csv" { return value.contains(delimiter) || value.contains("\n") || value.contains("\r") || value.contains("\"") ? "\"" + value.replacingOccurrences(of: "\"", with: "\"\"") + "\"" : value }
    return value.replacingOccurrences(of: "\\", with: "\\\\").replacingOccurrences(of: "|", with: "\\|").replacingOccurrences(of: "\n", with: "<br>") }
func inlineCells(_ row: String, line: Int, offset: Int) -> [InlineCell] {
    let text = row as NSString; var boundaries = [-1], codeRun = 0, index = 0
    while index < text.length {
        let char = text.character(at: index)
        if char == 92 && codeRun == 0 { index += min(2, text.length - index); continue }
        if char == 96 {
            var end = index + 1
            while end < text.length && text.character(at: end) == 96 { end += 1 }
            let run = end - index
            if codeRun == 0 {
                // An unmatched delimiter is literal; only paired runs hide pipes.
                let tail = text.substring(from: end)
                if tail.contains(String(repeating: "`", count: run)) { codeRun = run }
            } else if codeRun == run { codeRun = 0 }
            index = end; continue
        }
        if char == 124 && codeRun == 0 { boundaries.append(index) }
        index += 1
    }
    boundaries.append(text.length)
    var result: [InlineCell] = []
    for index in 0..<(boundaries.count - 1) {
        let from = boundaries[index] + 1, to = boundaries[index + 1]
        let raw = text.substring(with: NSRange(location: from, length: to - from))
        if (index == 0 || index == boundaries.count - 2) && raw.trimmingCharacters(in: .whitespaces).isEmpty { continue }
        let leading = raw.prefix { $0 == " " || $0 == "\t" }.utf16.count
        let value = raw.trimmingCharacters(in: .whitespaces)
        result.append(InlineCell(line: line, column: result.count, range: NSRange(location: offset + from + leading, length: value.utf16.count), value: value.replacingOccurrences(of: "\\|", with: "|").replacingOccurrences(of: "\\\\", with: "\\")))
    }
    return result
}
func inlineCSVCells(_ body: String, line: Int, offset: Int, delimiter: String) -> [InlineCell] {
    let text = body as NSString
    guard let separator = delimiter.utf16.first, delimiter.utf16.count == 1 else { return [] }
    var index = body.hasPrefix("\r\n") ? 2 : body.hasPrefix("\n") ? 1 : 0
    var row = line + (index > 0 ? 1 : 0), start = index, startLine = row, column = 0, quoted = false, result: [InlineCell] = []
    while index <= text.length {
        let char: unichar = index < text.length ? text.character(at: index) : 0
        if char == 34 {
            if quoted && index + 1 < text.length && text.character(at: index + 1) == 34 { index += 2; continue }
            quoted.toggle()
        }
        let newline = !quoted && (char == 10 || char == 13)
        if !quoted && (char == separator || newline || index == text.length) {
            if start < text.length || char == separator || index == text.length && index > 0 && text.character(at: index - 1) == separator {
                let raw = text.substring(with: NSRange(location: start, length: index - start))
                let value = raw.hasPrefix("\"") && raw.hasSuffix("\"") && raw.utf16.count >= 2 ? String(raw.dropFirst().dropLast()).replacingOccurrences(of: "\"\"", with: "\"") : raw
                result.append(InlineCell(line: startLine, column: column, range: NSRange(location: offset + start, length: index - start), value: value, format: "csv", delimiter: delimiter))
            }
            if newline { if char == 13 && index + 1 < text.length && text.character(at: index + 1) == 10 { index += 1 }; row += 1; column = 0 } else { column += 1 }
            start = index + 1; startLine = row
        } else if char == 10 { row += 1 }
        index += 1
    }
    return quoted ? [] : result
}
// Candidate discovery runs with the background snapshot, once per source revision.
// The adapter remains authoritative about binding or refusing a pending stop.
struct RecordedDebugFence: Sendable, Equatable {
    var opening: Int
    var closing: Int
    var language: String
    func contains(_ line: Int) -> Bool { opening < line && line < closing }
}
struct InlineDebugContext: Sendable {
    var code: [Int: String] = [:]
    var launch: [Int: String] = [:]
    var runOnly: [Int: String] = [:]
    var recorded: [Int: RecordedDebugFence] = [:]
    var recordedPatches: Set<Int> = []
    var recordedPatchLines: [Int: Int] = [:]
    var recordedConstructions: Set<Int> = []
}
func inlineDebugContext(_ source: String, path: String) -> InlineDebugContext {
    var result = InlineDebugContext()
    guard source.utf16.count <= 200_000 else { return result }
    func debugCapability(_ path: String) -> Bool? { nativeDebugExtensions[(path as NSString).pathExtension.lowercased()] }
    func runOnlyScript(_ path: String) -> Bool { nativeRunOnlyExtensions.contains((path as NSString).pathExtension.lowercased()) }
    let rows = source.components(separatedBy: "\n")
    if runOnlyScript(path) {
        result.runOnly[0] = path
        return result
    }
    if let standalone = debugCapability(path) {
        if standalone { result.launch[0] = path }
        for (index, row) in rows.enumerated() where !row.trimmingCharacters(in: .whitespaces).isEmpty { result.code[index] = path }
        return result
    }
    guard ["md", "markdown"].contains((path as NSString).pathExtension.lowercased()) else { return result }
    var fence = "", mode = "", target: String?, oldLines = 0, newLines = 0
    var recorded: (opening: Int, language: String)?
    var declaredPatch: Int?, declaredClose: String?
    var patchLines: [Int] = []
    let standalone = Set(["py", "python", "python3", "js", "javascript", "node", "ts", "typescript", "rs", "rust", "c", "cpp", "c++", "cxx", "go", "golang", "cs", "csharp", "c#", "rb", "ruby"])
    let patchLanguages = Set(["diff", "patch"])
    let opening = try! NSRegularExpression(pattern: #"^ {0,3}<[\w.-]+:(file|patch|copy|cut|exec|entry|diagram|math|table)\b[^>]*>"#)
    let pathHint = try! NSRegularExpression(pattern: #"\bpath\s*=\s*["']([^"']+)["']"#)
    let hunk = try! NSRegularExpression(pattern: #"^@@ -\d+(?:,(\d+))? \+\d+(?:,(\d+))? @@"#)
    for (index, row) in rows.enumerated() {
        let trimmed = row.trimmingCharacters(in: .whitespacesAndNewlines), text = row as NSString
        if !fence.isEmpty {
            if trimmed.count >= fence.count, trimmed.allSatisfy({ $0 == fence.first! }) {
                if let recorded, index > recorded.opening + 1,
                   row.prefix(while: { $0 == " " }).count <= 3,
                   rows[(recorded.opening + 1)..<index].contains(where: { !$0.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }) {
                    if patchLanguages.contains(recorded.language) {
                        result.recordedPatches.insert(recorded.opening)
                        for line in patchLines { result.recordedPatchLines[line] = recorded.opening }
                    }
                    else {
                        result.recorded[recorded.opening] = RecordedDebugFence(opening: recorded.opening, closing: index, language: recorded.language)
                        let address = "fence:\(recorded.opening)"
                        result.launch[recorded.opening] = address
                        for line in (recorded.opening + 1)..<index where !rows[line].trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
                            result.code[line] = address
                        }
                    }
                }
                if let declaredPatch, index > declaredPatch + 1,
                   row.prefix(while: { $0 == " " }).count <= 3,
                   rows[(declaredPatch + 1)..<index].contains(where: { !$0.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }) {
                    result.recordedConstructions.insert(declaredPatch)
                    for line in patchLines { result.recordedPatchLines[line] = declaredPatch }
                }
                fence = ""; mode = ""; target = nil; recorded = nil; declaredPatch = nil; continue
            }
        } else if !mode.isEmpty {
            if trimmed.contains("</"), trimmed.contains(":" + mode + ">") {
                if let declaredPatch, let declaredClose, trimmed.contains(declaredClose),
                   index > declaredPatch + 1,
                   rows[(declaredPatch + 1)..<index].contains(where: { !$0.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }) {
                    result.recordedConstructions.insert(declaredPatch)
                    for line in patchLines { result.recordedPatchLines[line] = declaredPatch }
                }
                mode = ""; target = nil; declaredPatch = nil; declaredClose = nil; continue
            }
        } else {
            var declaration = ""
            if let marker = row.range(of: #"^ {0,3}(`{3,}|~{3,})"#, options: .regularExpression) {
                fence = String(row[marker]).trimmingCharacters(in: .whitespaces)
                declaration = String(row[marker.upperBound...]); mode = declaration.trimmingCharacters(in: .whitespaces).components(separatedBy: " ")[0] == "patch" ? "patch" : "file"
                let language = declaration.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
                if standalone.contains(language) || patchLanguages.contains(language) { recorded = (index, language) }
                if language == "diff" { mode = "diff" }
                let info = declaration.trimmingCharacters(in: .whitespacesAndNewlines)
                if info != "patch", info.split(whereSeparator: { $0.isWhitespace }).first == "patch" { declaredPatch = index }
            } else if let match = opening.firstMatch(in: row, range: NSRange(location: 0, length: text.length)) {
                mode = text.substring(with: match.range(at: 1)); declaration = text.substring(with: match.range)
                if mode == "patch", !declaration.hasSuffix("/>"),
                   let tag = declaration.trimmingCharacters(in: .whitespaces).dropFirst().split(separator: ":", maxSplits: 1).first {
                    declaredPatch = index
                    declaredClose = "</\(tag):patch>"
                }
            } else { continue }
            oldLines = 0; newLines = 0; target = nil; patchLines = []
            if mode == "file", let match = pathHint.firstMatch(in: declaration, range: NSRange(location: 0, length: declaration.utf16.count)) {
                let path = (declaration as NSString).substring(with: match.range(at: 1))
                target = debugCapability(path) == nil ? nil : path
                if debugCapability(path) == true { result.launch[index] = path }
                if runOnlyScript(path) { result.runOnly[index] = path }
            }
            continue
        }
        if mode == "file", !trimmed.isEmpty { result.code[index] = target }
        if mode == "patch" || mode == "diff" {
            if oldLines > 0 || newLines > 0 {
                if row.hasPrefix("+"), newLines > 0 {
                    newLines -= 1; patchLines.append(index)
                    if mode == "patch", !row.dropFirst().trimmingCharacters(in: .whitespaces).isEmpty { result.code[index] = target }
                } else if row.hasPrefix("-"), oldLines > 0 { oldLines -= 1; patchLines.append(index) }
                else if row.hasPrefix(" "), oldLines > 0, newLines > 0 {
                    oldLines -= 1; newLines -= 1
                    if mode == "patch", !row.dropFirst().trimmingCharacters(in: .whitespacesAndNewlines).isEmpty { result.code[index] = target }
                }
            } else if row.hasPrefix("+++ ") {
                let raw = String(row.dropFirst(4)).components(separatedBy: "\t")[0]
                let path = raw.hasPrefix("b/") ? String(raw.dropFirst(2)) : raw
                target = debugCapability(path) == nil ? nil : path
                if mode == "patch", debugCapability(path) == true { result.launch[index] = path }
            } else if let match = hunk.firstMatch(in: row, range: NSRange(location: 0, length: text.length)) {
                oldLines = match.range(at: 1).location == NSNotFound ? 1 : Int(text.substring(with: match.range(at: 1))) ?? 0
                newLines = match.range(at: 2).location == NSNotFound ? 1 : Int(text.substring(with: match.range(at: 2))) ?? 0
            }
        }
    }
    return result
}
func inlineLaunchEnd(_ source: String, header: Int) -> Int {
    let rows = source.components(separatedBy: "\n")
    guard rows.indices.contains(header) else { return 0 }
    let tag = rows[header].trimmingCharacters(in: .whitespaces)
    let patch = tag.hasPrefix("+++ ")
    let file = tag.first == "<" && !patch
    let marker = tag.first
    for line in (header + 1)..<rows.count {
        let text = rows[line].trimmingCharacters(in: .whitespacesAndNewlines)
        if (file || patch) && text.hasPrefix("</") && text.contains(patch ? ":patch>" : ":file>") { return line }
        if !file && text.count >= 3 && (patch ? (text.first == "`" || text.first == "~") : text.first == marker) &&
            (text.first == "`" || text.first == "~") && text.allSatisfy({ $0 == text.first }) { return line }
    }
    return max(header, rows.count - (source.hasSuffix("\n") ? 2 : 1))
}

func inlineDebugPath(_ source: String, path: String, line: Int, launch: Bool = false, run: Bool = false) -> String? {
    let context = inlineDebugContext(source, path: path)
    if run, let target = context.runOnly[line] { return target }
    return launch ? context.launch[line] : context.code[line]
}
func inlineLineAt(_ offset: Int, starts: [Int]) -> Int {
    var low = 0, high = starts.count
    while low < high { let middle = (low + high) / 2; if starts[middle] <= offset { low = middle + 1 } else { high = middle } }
    return max(0, low - 1)
}
// Local lexical colors need only the language hint, never an invented file URI.
struct InlineSyntaxCache: Sendable {
    struct Key: Hashable, Sendable {
        let row: String
        let hashComments: Bool
    }
    private var entries: [Key: [InlineMark]] = [:]

    func marks(for key: Key) -> [InlineMark]? {
        guard let index = entries.index(forKey: key) else { return nil }
        let entry = entries[index]
        // Swift key equality also matches Unicode normalization equivalents.
        return exactUTF8(entry.key.row, key.row) ? entry.value : nil
    }

    mutating func store(_ marks: ArraySlice<InlineMark>, for key: Key, offset: Int) {
        guard entries.count < 4_096, marks.count <= 16, entries[key] == nil else { return }
        // Keep these short bytes independently of the source String's storage.
        let row = String(decoding: Array(key.row.utf8), as: UTF8.self)
        entries[Key(row: row, hashComments: key.hashComments)] = marks.map {
            var mark = $0
            mark.range.location -= offset
            return mark
        }
    }
}

func inlineSyntaxMarks(_ source: String, path: String, rows: [String]? = nil, onCodeLine: ((Int) -> Void)? = nil) -> [InlineMark] {
    var cache = InlineSyntaxCache()
    return inlineSyntaxMarks(source, path: path, rows: rows, cache: &cache, onCodeLine: onCodeLine)
}

// Container bodies are shell programs, just like exec bodies; their names do not imply file ownership.
private func inlineSyntaxMarks(_ source: String, path: String, rows: [String]? = nil, cache: inout InlineSyntaxCache,
                               onCodeLine: ((Int) -> Void)? = nil) -> [InlineMark] {
    guard !Task.isCancelled else { return [] }
    let fileLanguage = (path as NSString).pathExtension.lowercased()
    let markdown = ["md", "markdown"].contains(fileLanguage)
    if markdown,
       source.range(of: "```", options: .literal) == nil,
       source.range(of: "~~~", options: .literal) == nil,
       !source.utf8.contains(UInt8(ascii: "<")) { return [] }
    let known = Set(["python", "py", "javascript", "js", "typescript", "ts", "jsx", "tsx", "rust", "rs", "go", "c", "cpp", "java", "cs", "kotlin", "kt", "swift", "ruby", "rb", "sh", "bash", "json", "yaml", "yml", "toml", "sql", "css", "html", "xml", "php"])
    guard markdown || known.contains(fileLanguage) else { return [] }
    let keywords = Set("and as assert async await break case catch class const continue def default del do elif else enum except export extends false False finally fn for from fun func function global if impl import in interface is lambda let match module mut new nil None not null or package pass private public raise return self static struct super switch this throw trait true True try type typeof use val var void when while with yield".split(separator: " ").map(String.init))
    var keywordLengths: [UInt16: Set<Int>] = [:]
    for word in keywords {
        if let first = word.utf16.first { keywordLengths[first, default: []].insert(word.utf16.count) }
    }
    let open = try! NSRegularExpression(pattern: #"^\s*<[\w.-]+:(file|copy|cut|exec|container|entry|patch|diagram|math|table)\b[^>]*>"#)
    let hint = try! NSRegularExpression(pattern: #"\b(language|path)\s*=\s*["']([^"']+)["']"#)
    let tokenPattern = #""(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|`(?:\\.|[^`\\])*`|\b[0-9]+(?:\.[0-9]+)?\b|\b[A-Za-z_][A-Za-z_0-9]*\b"#
    let hashLexer = try! NSRegularExpression(pattern: #"#[^\n]*|"# + tokenPattern)
    let slashLexer = try! NSRegularExpression(pattern: #"//[^\n]*|"# + tokenPattern)
    var result: [InlineMark] = [], fence = "", payload = "", language = markdown ? "" : fileLanguage, offset = 0
    for (line, row) in (rows ?? source.components(separatedBy: "\n")).enumerated() {
        if Task.isCancelled { return [] }
        let rowRange = NSRange(location: 0, length: row.utf16.count)
        defer { offset += rowRange.length + 1 }
        if markdown {
            if !fence.isEmpty {
                if let delimiter = fence.utf8.first, row.utf8.contains(delimiter) {
                    let trimmed = row.trimmingCharacters(in: .whitespacesAndNewlines)
                    if trimmed.count >= fence.count, trimmed.allSatisfy({ $0 == fence.first! }) {
                        fence = ""; language = ""; continue
                    }
                }
            } else if !payload.isEmpty {
                if row.contains("</"), row.contains(":" + payload + ">") { payload = ""; language = ""; continue }
            } else {
                let first = row.utf8.prefix(4).first { $0 != UInt8(ascii: " ") }
                if first == UInt8(ascii: "`") || first == UInt8(ascii: "~"),
                   let marker = row.range(of: #"^ {0,3}(`{3,}|~{3,})"#, options: .regularExpression) {
                    fence = String(row[marker]).trimmingCharacters(in: .whitespaces)
                    language = String(row[marker.upperBound...]).split(whereSeparator: { $0.isWhitespace }).first.map(String.init)?.lowercased() ?? ""; continue
                }
                if row.utf8.contains(UInt8(ascii: "<")),
                   let match = open.firstMatch(in: row, range: rowRange) {
                    let text = row as NSString
                    payload = text.substring(with: match.range(at: 1)); language = ["exec", "container"].contains(payload) ? "sh" : ""
                    let hints = hint.matches(in: row, range: match.range)
                    for item in hints {
                        let value = text.substring(with: item.range(at: 2)).lowercased()
                        if text.substring(with: item.range(at: 1)) == "language" { language = value; break }
                        language = (value as NSString).pathExtension
                    }
                    if row.trimmingCharacters(in: .whitespacesAndNewlines).hasSuffix("/>") || row.contains("</") { payload = ""; language = "" }
                    continue
                }
                continue
            }
        }
        guard known.contains(language) else { continue }
        onCodeLine?(line)
        let hashComments = ["python", "py", "sh", "bash", "ruby", "rb", "yaml", "yml", "toml"].contains(language)
        let key = rowRange.length <= 192 ? InlineSyntaxCache.Key(row: row, hashComments: hashComments) : nil
        if let key, let cached = cache.marks(for: key) {
            for var mark in cached {
                mark.range.location += offset
                result.append(mark)
            }
            continue
        }
        let firstMark = result.count
        let text = row as NSString
        let lexer = hashComments ? hashLexer : slashLexer
        lexer.enumerateMatches(in: row, range: rowRange) { match, _, stop in
            if Task.isCancelled { stop.pointee = true; return }
            guard let range = match?.range else { return }
            let first = text.character(at: range.location)
            let kind: String
            switch first {
            case 35, 47: kind = "syntax-comment" // # or //
            case 34, 39, 96: kind = "syntax-string" // Double quote, apostrophe or backtick
            case 48...57: kind = "syntax-number"
            default:
                guard keywordLengths[first]?.contains(range.length) == true,
                      keywords.contains(text.substring(with: range)) else { return }
                kind = "syntax-keyword"
            }
            result.append(InlineMark(kind: kind, range: NSRange(location: offset + range.location, length: range.length)))
        }
        if let key, !Task.isCancelled {
            cache.store(result[firstMark...], for: key, offset: offset)
        }
    }
    return Task.isCancelled ? [] : result
}
private func inlineDiagrams(_ source: String, document: NSString, rows: [String]) -> [InlineDiagram] {
    guard !Task.isCancelled,
          source.range(of: ":diagram", options: .literal) != nil
            || source.range(of: ":expect", options: .literal) != nil else { return [] }
    let open = try! NSRegularExpression(pattern: #"^ {0,3}<[\w.-]+:(file|copy|cut|exec|container|entry|patch|diagram|math|table|expect)\b[^>]*>"#)
    let renderer = try! NSRegularExpression(pattern: #"\brenderer\s*=\s*["']([^"']+)["']"#)
    var result: [InlineDiagram] = [], offset = 0, fence = "", payload = "", bodyStart = 0, blockStart = 0, blockLine = 0, engine = "mermaid", inExec = false, renderable = false
    for (line, row) in rows.enumerated() {
        if Task.isCancelled { return [] }
        let text = row as NSString, trimmed = row.trimmingCharacters(in: .whitespacesAndNewlines)
        defer { offset += text.length + 1 }
        if !fence.isEmpty { if trimmed.count >= fence.count, trimmed.allSatisfy({ $0 == fence.first! }) { fence = "" }; continue }
        if payload.isEmpty {
            if inExec && trimmed.hasPrefix("</") && trimmed.contains(":exec>") { inExec = false; continue }
            let first = trimmed.utf8.first
            if !inExec, first == UInt8(ascii: "`") || first == UInt8(ascii: "~"),
               let marker = row.range(of: #"^ {0,3}(`{3,}|~{3,})"#, options: .regularExpression) { fence = String(row[marker]).trimmingCharacters(in: .whitespaces); continue }
            guard first == UInt8(ascii: "<"),
                  let match = open.firstMatch(in: row, range: NSRange(location: 0, length: text.length)) else { continue }
            payload = text.substring(with: match.range(at: 1))
            if payload == "exec" { inExec = !trimmed.hasSuffix("/>"); payload = ""; continue }
            renderable = payload == "expect" || payload == "diagram" && !inExec
            blockStart = offset; blockLine = line; bodyStart = offset + NSMaxRange(match.range)
            engine = renderer.firstMatch(in: row, range: match.range).map { text.substring(with: $0.range(at: 1)) } ?? "mermaid"
            if payload == "expect" { engine = "terminal" }
            if trimmed.hasSuffix("/>") {
                if payload == "expect" { result.append(InlineDiagram(line: line, range: NSRange(location: offset, length: text.length), body: "", renderer: "terminal")) }
                payload = ""; continue
            }
        }
        if let close = row.range(of: "</"), row[close.lowerBound...].contains(":" + payload + ">") {
            let bodyEnd = offset + row[..<close.lowerBound].utf16.count
            if renderable, bodyEnd >= bodyStart {
                var body = document.substring(with: NSRange(location: bodyStart, length: bodyEnd - bodyStart))
                if payload == "expect" { body = body.replacingOccurrences(of: "^\\r?\\n", with: "", options: .regularExpression) }
                result.append(InlineDiagram(line: blockLine, range: NSRange(location: blockStart, length: offset + text.length - blockStart), body: body, renderer: engine))
            }
            payload = ""
        }
    }
    return result
}
let inlineFormattingLimitKey = "editor.inlineFormattingLimit"

// A row is commonly plain prose. Reject absent syntax delimiters in the
// contiguous UTF-8 buffer before asking Foundation to match in UTF-16.
// The byte filter only skips impossible matches. The parser still owns ranges.
private extension String.UTF8View {
    func containsMarkupByte(_ byte: UInt8) -> Bool {
        withContiguousStorageIfAvailable { bytes in
            guard let base = bytes.baseAddress else { return false }
            return memchr(base, CInt(byte), bytes.count) != nil
        } ?? contains(byte)
    }
}

func inlineSourceCoordinates(_ source: String) -> (length: Int, starts: [Int])? {
    var source = source
    return source.withUTF8 { bytes in
        var starts = [0], length = 0
        guard let base = bytes.baseAddress else { return (length, starts) }
        let batch = 16_384
        for start in stride(from: 0, to: bytes.count, by: batch) {
            guard !Task.isCancelled else { return nil }
            let end = start + min(batch, bytes.count - start)
            // Walk the borrowed buffer without a per-byte slice iterator.
            var cursor = base.advanced(by: start)
            let limit = base.advanced(by: end)
            while cursor < limit {
                let byte = cursor.pointee
                cursor = cursor.advanced(by: 1)
                if byte < 0x80 {
                    length += 1
                    if byte == 10 { starts.append(length) }
                } else if byte >= 0xc0 {
                    length += byte < 0xf0 ? 1 : 2
                }
            }
        }
        return (length, starts)
    }
}

func computeInlineMarkup(_ source: String, path: String, formattingLimit: Int = 0,
                         syntaxCache: InlineSyntaxCache = InlineSyntaxCache()) -> InlineSnapshot {
    guard !Task.isCancelled, let (length, starts) = inlineSourceCoordinates(source), !Task.isCancelled else {
        return InlineSnapshot(source: source)
    }
    var result = InlineSnapshot(source: source, lineStarts: starts, debug: inlineDebugContext(source, path: path))
    result.syntaxCache = syntaxCache
    guard formattingLimit <= 0 || length <= formattingLimit else { return result }
    if (path as NSString).pathExtension.lowercased() == "csv" {
        result.cells = source.isEmpty ? [InlineCell(line: 0, column: 0, range: NSRange(location: 0, length: 0), value: "", format: "csv")] : inlineCSVCells(source, line: 0, offset: 0, delimiter: ","); return result
    }
    guard ["md", "markdown"].contains((path as NSString).pathExtension.lowercased()) else {
        var cache = syntaxCache
        let marks = inlineSyntaxMarks(source, path: path, cache: &cache) { result.codeLines.insert($0) }
        result.syntaxCache = cache
        result.marks = marks
        return result
    }
    #if os(macOS) && canImport(HickoryRustEditor)
    if rustParagraphWrappingEnabled {
        let prose = EditorMarkdownProse(source)
        result.proseParagraphs = prose.paragraphs
        result.prosePrefixes = prose.prefixes
    }
    let scanOrdinaryProse = false
    #else
    let scanOrdinaryProse = rustParagraphWrappingEnabled
    #endif
    let document = source as NSString
    let rows = source.components(separatedBy: "\n")
    let separator = try! NSRegularExpression(pattern: #"^\s*\|?\s*:?-{3,}:?\s*(\|\s*:?-{3,}:?\s*)+\|?\s*$"#)
    let heading = try! NSRegularExpression(pattern: #"^(#{1,6})\s+"#)
    let include = try! NSRegularExpression(pattern: #"^ {0,3}(@(?:(include)[ \t]+)?(?:"([^"\r\n]+)"|'([^'\r\n]+)'|([^\s<>()\[\]`"',;!?]+)))[ \t]*$"#)
    let links = try! NSRegularExpression(pattern: #"(?<![!\\])(!?)\[([^\]\n]*)\]\(([^\s()]+)\)"#)
    let styles = [
        ("code", UInt8(ascii: "`"), #"`[^`\n]+`"#),
        ("strong-em", UInt8(ascii: "*"), #"(?<!\*)\*{3}[^*\n]+\*{3}(?!\*)"#),
        ("strong", UInt8(ascii: "*"), #"(?<!\*)\*{2}[^*\n]+\*{2}(?!\*)"#),
        ("em", UInt8(ascii: "*"), #"(?<!\*)\*[^*\n]+\*(?!\*)"#),
        ("math", UInt8(ascii: "$"), #"(?<!\\)\$([^$\n]+)\$"#),
    ].map { ($0.0, $0.1, try! NSRegularExpression(pattern: $0.2)) }
    let opening = try! NSRegularExpression(pattern: #"^\s*<[A-Za-z_][\w.-]*:(file|copy|cut|exec|container|diagram|math|table|entry|patch|expect|output)\b[^>]*>"#)
    var offset = 0, fence = "", payload = "", table = false, diffFence = false
    var equationStart: Int?, equationLine = 0, equationOpen = 0
    var tableStart: Int?, tableLine = 0, delimiter = ","
    let quoteMarker = try! NSRegularExpression(pattern: #"^ {0,3}(?:>[ \t]?)+"#)
    let listMarker = try! NSRegularExpression(pattern: #"^( *)([-*+]|[0-9]{1,9}[.)])(?=[ \t]|$)[ \t]*"#)
    let taskMarker = try! NSRegularExpression(pattern: #"^\[([ xX])\](?=[ \t]|$)"#)
    let ruleMarker = try! NSRegularExpression(pattern: #"^ {0,3}(?:(?:-[ \t]*){3,}|(?:\*[ \t]*){3,}|(?:_[ \t]*){3,})$"#)
    let frontMatterEnd = rows.first?.trimmingCharacters(in: CharacterSet(charactersIn: "\u{feff}\r")) == "---"
        ? (rows.dropFirst().firstIndex { ["---", "..."].contains($0.trimmingCharacters(in: .whitespacesAndNewlines)) } ?? rows.count) : nil
    let quoteFenceMarker = try! NSRegularExpression(pattern: #"^ {0,3}(`{3,}|~{3,})(.*)$"#)
    var quoteFence = ""
    var quoteRow = -2, quoteStart: Int?, listIndent: Int?, listRow = -2
    var proseStart = 0, ordinaryProse = true
    func finishProse(_ line: Int) {
        if ordinaryProse, (2...64).contains(line - proseStart) {
            result.proseParagraphs.append(proseStart..<line)
        }
        proseStart = line + 1
        ordinaryProse = true
    }
    for (line, rawRow) in rows.enumerated() {
        defer { offset += rawRow.utf16.count + 1 }
        let row = rawRow.hasSuffix("\r") ? String(rawRow.dropLast()) : rawRow
        if Task.isCancelled { return InlineSnapshot(source: source) }
        let trimmed = row.trimmingCharacters(in: .whitespaces)
        let bytes = row.utf8
        var proseLine = false, includeLine = false
        defer {
            if scanOrdinaryProse {
                if trimmed.isEmpty || includeLine { finishProse(line) }
                else { ordinaryProse = ordinaryProse && proseLine }
            }
        }
        let rowRange = NSRange(location: offset, length: rawRow.utf16.count)
        func markCode(from: Int = 0) {
            if from < rowRange.length { result.marks.append(InlineMark(kind: "code-font", range: NSRange(location: offset + from, length: rowRange.length - from))) }
        }
        if !fence.isEmpty {
            if rowRange.length > 0 { result.marks.append(InlineMark(kind: "code-font", range: rowRange)) }
            if trimmed.hasPrefix(fence), trimmed.allSatisfy({ $0 == fence.first }) {
                fence = ""; diffFence = false
            } else if diffFence, row.hasPrefix("+") || row.hasPrefix("-") {
                result.marks.append(InlineMark(kind: row.hasPrefix("+") ? "diff-add" : "diff-remove", range: rowRange))
            }
            continue
        }
        if trimmed.hasPrefix("```") || trimmed.hasPrefix("~~~") {
            fence = String(trimmed.prefix(while: { $0 == trimmed.first }))
            let language = trimmed.dropFirst(fence.count).split(whereSeparator: \.isWhitespace).first
            diffFence = language == "diff" || language == "patch"
            if rowRange.length > 0 { result.marks.append(InlineMark(kind: "code-font", range: rowRange)) }
            table = false
            continue
        }
        let ns = row as NSString, all = NSRange(location: 0, length: row.utf16.count)
        if frontMatterEnd.map({ line <= $0 }) == true { markCode(); continue }
        if !payload.isEmpty {
            if rowRange.length > 0, ["file", "copy", "cut", "exec", "container", "entry", "patch", "expect", "output"].contains(payload) {
                result.marks.append(InlineMark(kind: "code-font", range: rowRange))
            }
            if trimmed.contains(":" + payload + ">"), let close = row.range(of: "</") {
                if payload == "math", let start = equationStart {
                    let end = offset + row[..<close.lowerBound].utf16.count
                    let closeEnd = row[close.lowerBound...].firstIndex(of: ">").map { row[..<row.index(after: $0)].utf16.count } ?? ns.length
                    if end >= start { let range = NSRange(location: start, length: end - start); result.equations.append(InlineEquation(line: equationLine, range: range, body: document.substring(with: range), presentationRange: NSRange(location: equationOpen, length: offset + closeEnd - equationOpen), displayBlock: true)) }
                }
                if payload == "table", let start = tableStart {
                    let end = offset + row[..<close.lowerBound].utf16.count
                    if end >= start { result.cells += inlineCSVCells(document.substring(with: NSRange(location: start, length: end - start)), line: tableLine, offset: start, delimiter: delimiter) }
                }
                payload = ""; equationStart = nil; tableStart = nil
            }
            continue
        }
        if bytes.containsMarkupByte(UInt8(ascii: "<")), let match = opening.firstMatch(in: row, range: all) {
            payload = ns.substring(with: match.range(at: 1))
            if ["file", "copy", "cut", "exec", "container", "entry", "patch", "expect", "output"].contains(payload) { markCode(from: NSMaxRange(match.range)) }
            if payload == "math" { equationStart = offset + NSMaxRange(match.range); equationLine = line; equationOpen = offset + match.range.location }
            if payload == "table" {
                tableStart = offset + NSMaxRange(match.range); tableLine = line; delimiter = ","
                let declaration = ns.substring(with: match.range)
                let pattern = try! NSRegularExpression(pattern: #"delimiter\s*=\s*["']([^"']*)["']"#)
                if let attr = pattern.firstMatch(in: declaration, range: NSRange(location: 0, length: declaration.utf16.count)) { delimiter = (declaration as NSString).substring(with: attr.range(at: 1)).replacingOccurrences(of: "\\t", with: "\t") }
                if let close = row.range(of: "</"), offset + row[..<close.lowerBound].utf16.count >= tableStart! {
                    let end = offset + row[..<close.lowerBound].utf16.count
                    result.cells += inlineCSVCells(document.substring(with: NSRange(location: tableStart!, length: end - tableStart!)), line: tableLine, offset: tableStart!, delimiter: delimiter)
                }
            }
            if let close = row.range(of: "</"), payload == "math", let start = equationStart {
                let end = offset + row[..<close.lowerBound].utf16.count
                let closeEnd = row[close.lowerBound...].firstIndex(of: ">").map { row[..<row.index(after: $0)].utf16.count } ?? ns.length
                if end >= start { let range = NSRange(location: start, length: end - start); result.equations.append(InlineEquation(line: line, range: range, body: document.substring(with: range), presentationRange: NSRange(location: equationOpen, length: offset + closeEnd - equationOpen), displayBlock: true)) }
            }
            if trimmed.contains("</") || trimmed.hasSuffix("/>") { payload = ""; equationStart = nil }
            table = false; continue
        }
        var quotedCode = false
        if frontMatterEnd.map({ line > $0 }) ?? true {
            var content = row, base = offset, prefix: NSRange?, markers: [MarkdownMarker] = []
            if bytes.containsMarkupByte(UInt8(ascii: ">")), let match = quoteMarker.firstMatch(in: row, range: all) {
                let raw = ns.substring(with: match.range)
                let depth = raw.filter { $0 == ">" }.count
                prefix = NSRange(location: offset, length: match.range.length)
                markers.append(MarkdownMarker(range: prefix!, label: String(repeating: "│", count: depth) + (depth < match.range.length ? " " : "")))
                if quoteRow != line - 1 { quoteStart = offset; quoteFence = "" }
                quoteRow = line
                content = ns.substring(from: match.range.length)
                base += match.range.length
            }
            let contentRange = prefix == nil ? all : NSRange(location: 0, length: content.utf16.count)
            let inQuoteFence = prefix != nil && !quoteFence.isEmpty
            let quotedFence = prefix == nil ? nil : quoteFenceMarker.firstMatch(in: content, range: contentRange)
            if let quotedFence {
                let contentNS = content as NSString
                let delimiter = contentNS.substring(with: quotedFence.range(at: 1))
                let tail = contentNS.substring(with: quotedFence.range(at: 2))
                if !inQuoteFence { quoteFence = delimiter }
                else if delimiter.hasPrefix(quoteFence), tail.trimmingCharacters(in: .whitespaces).isEmpty { quoteFence = "" }
            }
            quotedCode = inQuoteFence || quotedFence != nil
            let listLead = content.utf8.first { $0 != UInt8(ascii: " ") }
            if !inQuoteFence, quotedFence == nil, let listLead,
               listLead == UInt8(ascii: "-") || listLead == UInt8(ascii: "*") || listLead == UInt8(ascii: "+") || (48...57).contains(listLead),
               let match = listMarker.firstMatch(in: content, range: contentRange),
               match.range(at: 1).length <= (listRow == line - 1 ? (listIndent ?? -1) + 4 : 3),
               ruleMarker.firstMatch(in: content, range: contentRange) == nil {
                let contentNS = content as NSString
                listIndent = match.range(at: 1).length; listRow = line
                let marker = match.range(at: 2), ordered = marker.length > 1
                let boxOffset = match.range.length
                let tail = contentNS.substring(from: boxOffset)
                let task = taskMarker.firstMatch(in: tail, range: NSRange(location: 0, length: tail.utf16.count))
                let label = ordered ? String(contentNS.substring(with: marker).dropLast()) + "." : task == nil ? "•" : ""
                let markerEnd = task != nil && !ordered ? boxOffset : NSMaxRange(marker)
                markers.append(MarkdownMarker(range: NSRange(location: base + marker.location, length: markerEnd - marker.location), label: label))
                if let task {
                    let checked = (tail as NSString).substring(with: task.range(at: 1)) != " "
                    markers.append(MarkdownMarker(range: NSRange(location: base + boxOffset, length: 3), label: checked ? "☑" : "☐"))
                }
            }
            if !markers.isEmpty {
                result.blockLines.append(MarkdownBlockLine(range: NSRange(location: offset, length: rawRow.utf16.count),
                    quoteStart: prefix == nil ? nil : quoteStart, quotePrefix: prefix, markers: markers))
            }
        }
        if quotedCode {
            if rowRange.length > 0 { result.marks.append(InlineMark(kind: "code-font", range: rowRange)) }
            continue
        }
        if bytes.first == UInt8(ascii: "#"), let match = heading.firstMatch(in: row, range: all) { result.marks.append(InlineMark(kind: "heading", range: NSRange(location: offset, length: row.utf16.count), level: match.range(at: 1).length)) }
        var codeRanges: [NSRange] = []
        for (kind, delimiter, expression) in styles where bytes.containsMarkupByte(delimiter) {
            for match in expression.matches(in: row, range: all) {
                if kind != "code" && codeRanges.contains(where: { NSIntersectionRange($0, match.range).length > 0 }) { continue }
                if kind == "code" { codeRanges.append(match.range) }
                if kind == "math" {
                    let body = ns.substring(with: match.range(at: 1)), end = NSMaxRange(match.range)
                    if body.first?.isWhitespace == true || body.last?.isWhitespace == true || end < ns.length && (48...57).contains(Int(ns.character(at: end))) { continue }
                }
                result.marks.append(InlineMark(kind: kind, range: NSRange(location: offset + match.range.location, length: match.range.length)))
                if kind == "math" { let body = match.range(at: 1); result.equations.append(InlineEquation(line: line, range: NSRange(location: offset + body.location, length: body.length), body: ns.substring(with: body), presentationRange: NSRange(location: offset + match.range.location, length: match.range.length))) }
            }
        }
        if frontMatterEnd.map({ line > $0 }) ?? true,
           trimmed.hasPrefix("@"), let match = include.firstMatch(in: row, range: all),
           let targetRange = (3...5).map({ match.range(at: $0) }).first(where: { $0.location != NSNotFound }) {
            let href = ns.substring(with: targetRange)
            includeLine = (match.range(at: 2).location != NSNotFound || href.contains(".") || href.contains("/"))
                && !href.hasPrefix("#") && !href.contains(":")
            if includeLine, workspaceLinkTarget(href, relativeTo: path) != nil {
                let label = match.range(at: 1)
                let range = NSRange(location: offset + label.location, length: label.length)
                result.links.append(InlineLink(range: range, sourceRange: range, href: href))
                result.marks.append(InlineMark(kind: "link", range: range))
            }
        }
        let linkMatches = bytes.containsMarkupByte(UInt8(ascii: "[")) ? links.matches(in: row, range: all) : []
        for match in linkMatches where !codeRanges.contains(where: { NSIntersectionRange($0, match.range).length > 0 }) {
            let label = match.range(at: 2), href = ns.substring(with: match.range(at: 3))
            let range = NSRange(location: offset + label.location, length: label.length)
            let syntax = NSRange(location: offset + match.range.location, length: match.range.length)
            let link = InlineLink(range: range, sourceRange: syntax, href: href)
            if match.range(at: 1).length > 0 {
                result.media.append(link)
            } else if label.length > 0, workspaceLinkTarget(href, relativeTo: path) != nil {
                result.links.append(link)
                result.marks.append(InlineMark(kind: "link", range: range))
            }
        }
        let isSeparator = bytes.containsMarkupByte(UInt8(ascii: "|")) && separator.firstMatch(in: row, range: all) != nil
        let nextSeparator = line + 1 < rows.count && rows[line + 1].utf8.containsMarkupByte(UInt8(ascii: "|"))
            && separator.firstMatch(in: rows[line + 1], range: NSRange(location: 0, length: rows[line + 1].utf16.count)) != nil
        if nextSeparator || (table && row.contains("|")) {
            table = true
            if !isSeparator { result.cells += inlineCells(row, line: line, offset: offset) }
        } else if !isSeparator { table = false }
        // Admit whole blank-delimited, top-level prose runs. A heading,
        // container, list, hard break or other structural row leaves its
        // entire run on authored-line layout. Fences and payloads exit above.
        if scanOrdinaryProse {
            proseLine = (frontMatterEnd.map { line > $0 } ?? true) && row.first?.isWhitespace == false
                && heading.firstMatch(in: row, range: all) == nil && quoteMarker.firstMatch(in: row, range: all) == nil
                && listMarker.firstMatch(in: row, range: all) == nil && ruleMarker.firstMatch(in: row, range: all) == nil
                && !row.allSatisfy { $0 == "=" || $0 == "-" || $0.isWhitespace }
                && !row.hasSuffix("  ") && !row.hasSuffix("\\")
                && !row.contains("|") && !row.contains("<") && !isSeparator && !nextSeparator && !table
        }
    }
    if scanOrdinaryProse { finishProse(rows.count) }
    guard !Task.isCancelled else { return InlineSnapshot(source: source) }
    var cache = syntaxCache
    let syntax = inlineSyntaxMarks(source, path: path, rows: rows, cache: &cache) { result.codeLines.insert($0) }
    result.syntaxCache = cache
    guard !Task.isCancelled else { return InlineSnapshot(source: source) }
    result.marks += syntax
    for (line, target) in result.debug.code where rows.indices.contains(line) && rows[line].hasPrefix("+") {
        let start = result.lineStarts[line] + 1
        result.marks += inlineSyntaxMarks(String(rows[line].dropFirst()), path: target).map { var mark = $0; mark.range.location += start; return mark }
    }
    result.diagrams = inlineDiagrams(source, document: document, rows: rows)
    return Task.isCancelled ? InlineSnapshot(source: source) : result
}

// Only a declaration directly before this body supplies table attributes.
func inlineTableAttribute(_ name: String, table: InlineTable, source: String) -> String? {
    guard table.rows.first?.first?.format == "csv", table.range.location <= (source as NSString).length else { return nil }
    let prefix = (source as NSString).substring(to: table.range.location) as NSString
    let tag = try! NSRegularExpression(pattern: #"<[\w.-]+:table\b[^>]*>"#)
    guard let match = tag.matches(in: prefix as String, range: NSRange(location: 0, length: prefix.length)).last,
          prefix.substring(from: NSMaxRange(match.range)).trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else { return nil }
    let declaration = prefix.substring(with: match.range) as NSString
    let attr = try! NSRegularExpression(pattern: "\\b" + NSRegularExpression.escapedPattern(for: name) + #"\s*=\s*["']([^"']*)["']"#)
    return attr.firstMatch(in: declaration as String, range: NSRange(location: 0, length: declaration.length)).map { declaration.substring(with: $0.range(at: 1)) }
}
