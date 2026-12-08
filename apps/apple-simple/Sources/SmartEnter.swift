import Foundation

struct SimpleEnterPlan { var range: NSRange; var text: String; var caret: Int }
private struct EnterDefinition: Decodable {
    var id: String; var names: [String]; var comments: [String]; var blocks: [[String]]
    var multiline: [String]; var quotes: String; var open: String; var close: String
    var middle: String; var next: String; var regexLiterals: Bool; var after: String; var literal: String; var tags: Bool
    var voidTags: [String]; var foldCase: Bool; var offside: Bool
}
private final class EnterProfile {
    let rule: EnterDefinition
    private var patterns: [String: NSRegularExpression] = [:]
    init(_ rule: EnterDefinition) { self.rule = rule }
    func matches(_ pattern: String, _ text: String) -> Bool {
        guard !pattern.isEmpty else { return false }
        if patterns[pattern] == nil { patterns[pattern] = try? NSRegularExpression(pattern: pattern, options: rule.foldCase ? .caseInsensitive : []) }
        return patterns[pattern]?.firstMatch(in: text, range: NSRange(location: 0, length: text.utf16.count)) != nil
    }
}
private final class EnterResourceMarker: NSObject {}
final class SimpleEnterRules {
    let maxContext: Int; let maxLine: Int
    private let profiles: [EnterProfile]
    init(data: Data) throws {
        struct Registry: Decodable { var maxContext: Int; var maxLine: Int; var profiles: [EnterDefinition] }
        let registry = try JSONDecoder().decode(Registry.self, from: data)
        guard registry.profiles.allSatisfy({ rule in rule.blocks.allSatisfy { $0.count == 2 && $0.allSatisfy { !$0.isEmpty } } && rule.comments.allSatisfy { !$0.isEmpty } && rule.multiline.allSatisfy { !$0.isEmpty } }) else {
            throw NSError(domain: "SmartEnterRules", code: 1, userInfo: [NSLocalizedDescriptionKey: "Invalid indentation delimiters; rebuild the bundled Enter rules."])
        }
        maxContext = registry.maxContext; maxLine = registry.maxLine; profiles = registry.profiles.map(EnterProfile.init)
    }
    fileprivate func profile(_ path: String) -> EnterProfile? {
        let name = (path.replacingOccurrences(of: "\\", with: "/") as NSString).lastPathComponent.lowercased()
        let ext = (name as NSString).pathExtension
        return profiles.first { $0.rule.names.contains(ext.isEmpty ? name : ext) }
    }
    static let shared: SimpleEnterRules? = {
        // Both SwiftPM and Xcode bundle layouts, with a readable-text fallback if absent.
        let roots = [Bundle.main.resourceURL, Bundle.main.bundleURL, Bundle(for: EnterResourceMarker.self).bundleURL.deletingLastPathComponent(), URL(fileURLWithPath: CommandLine.arguments[0]).deletingLastPathComponent()].compactMap { $0 }
        let bundles = [Bundle.main] + roots.compactMap { Bundle(url: $0.appendingPathComponent("HickorySimple_HickorySimple.bundle")) }
        for bundle in bundles {
            if let url = bundle.url(forResource: "enter-rules", withExtension: "json", subdirectory: "HickoryAssets/Resources") ?? bundle.url(forResource: "enter-rules", withExtension: "json", subdirectory: "Resources") ?? bundle.url(forResource: "enter-rules", withExtension: "json"),
               let data = try? Data(contentsOf: url), let rules = try? SimpleEnterRules(data: data) { return rules }
        }
        return nil
    }()
}
private func enterOutdent(_ prefix: String, _ unit: String) -> String {
    var result = prefix
    if result.hasSuffix("\t") { result.removeLast(); return result }
    var count = 0
    while count < unit.count && result.hasSuffix(" ") { result.removeLast(); count += 1 }
    return result
}
private let enterExpressionCache: NSCache<NSString, NSRegularExpression> = { let cache = NSCache<NSString, NSRegularExpression>(); cache.countLimit = 32; return cache }()
private func enterExpression(_ pattern: String) -> NSRegularExpression? {
    if let value = enterExpressionCache.object(forKey: pattern as NSString) { return value }
    guard let value = try? NSRegularExpression(pattern: pattern) else { return nil }
    enterExpressionCache.setObject(value, forKey: pattern as NSString); return value
}
private func enterCapture(_ pattern: String, _ text: String) -> [String]? {
    guard let regex = enterExpression(pattern), let match = regex.firstMatch(in: text, range: NSRange(location: 0, length: text.utf16.count)) else { return nil }
    let source = text as NSString
    return (0..<match.numberOfRanges).map { match.range(at: $0).location == NSNotFound ? "" : source.substring(with: match.range(at: $0)) }
}
private struct EnterOpening { var token: String; var indent: String; var line: Int }
private struct EnterResult { var indent: String; var split = ""; var literal = false }
private final class EnterScanner {
    var block = "", quoted = false, commented = false, brackets: [EnterOpening] = [], keywords: [String] = []
    var logical = "", logicalIndent = "", literal: String?, singleIndent: String?
    func clean(_ row: String, _ profile: EnterProfile) -> String {
        let text = row as NSString, rule = profile.rule
        var code = "", index = 0; quoted = false; commented = false
        func has(_ mark: String) -> Bool { let size = mark.utf16.count; return index + size <= text.length && text.substring(with: NSRange(location: index, length: size)) == mark }
        while index < text.length {
            if !block.isEmpty {
                if has(block) && (index == 0 || text.character(at: index - 1) != 92) { index += block.utf16.count; block = "" } else { index += 1 }
                code += " "; continue
            }
            let pair = rule.blocks.first { has($0[0]) }, multi = rule.multiline.first { has($0) }
            if let pair { block = pair[1]; index += pair[0].utf16.count; code += " "; continue }
            if let multi { block = multi; index += multi.utf16.count; code += " "; continue }
            if rule.comments.contains(where: has) { commented = true; break }
            if rule.regexLiterals, text.character(at: index) == 47, enterCapture(#"(?:^|\b(?:return|throw|yield|case)|[=(:,!&|?;{}\[>])\s*$"#, code) != nil {
                index += 1; var characterClass = false, closed = false
                while index < text.length {
                    let next = text.character(at: index); index += 1
                    if next == 92 { index = min(text.length, index + 1); continue }
                    if next == 91 { characterClass = true }; if next == 93 { characterClass = false }
                    if next == 47 && !characterClass { closed = true; break }
                }
                if !closed { quoted = true; block = "/" }; code += "~"; continue
            }
            let char = text.substring(with: NSRange(location: index, length: 1)); index += 1
            if rule.quotes.contains(char) {
                if char == "'", rule.id == "rust", !text.substring(from: index).contains("'") { code += char; continue }
                var closed = false
                while index < text.length {
                    let next = text.substring(with: NSRange(location: index, length: 1)); index += 1
                    if next == "\\" { index = min(text.length, index + 1); continue }
                    if next == char { closed = true; break }
                }
                if !closed { quoted = true; block = char }; code += "~"; continue
            }
            code += char
        }
        return code.trimmingCharacters(in: .whitespaces)
    }
    func line(_ row: String, _ profile: EnterProfile, _ number: Int, _ unit: String) -> EnterResult {
        let prefix = String(row.prefix { $0 == " " || $0 == "\t" }), rule = profile.rule
        if let literal, row.trimmingCharacters(in: .whitespaces).isEmpty || prefix.count > literal.count { return EnterResult(indent: prefix, literal: true) }
        literal = nil
        let wasBlock = !block.isEmpty, code = clean(row, profile), startDepth = brackets.count
        if wasBlock || !block.isEmpty || quoted || code.isEmpty { return EnterResult(indent: prefix, literal: true) }
        if startDepth == 0 { logical = code; logicalIndent = prefix }
        var base = prefix
        if profile.matches(rule.close, code) { base = keywords.popLast() ?? enterOutdent(prefix, unit) }
        let middle = profile.matches(rule.middle, code)
        if middle, !rule.offside, let parent = keywords.last { base = parent }
        if rule.tags {
            let regex = enterExpression(#"<(/?)([A-Za-z][\w:.-]*)\b[^>]*>"#)!, text = code as NSString
            for match in regex.matches(in: code, range: NSRange(location: 0, length: text.length)) {
                let raw = text.substring(with: match.range), name = text.substring(with: match.range(at: 2))
                let tag = rule.foldCase ? name.lowercased() : name
                if match.range(at: 1).length > 0 { if brackets.last?.token == "</" + tag + ">" { base = brackets.removeLast().indent } }
                else if !raw.hasSuffix("/>") && !rule.voidTags.contains(tag) { brackets.append(EnterOpening(token: "</" + tag + ">", indent: base, line: number)) }
            }
        } else {
            for char in code {
                if "{[(".contains(char) { brackets.append(EnterOpening(token: String(char), indent: base, line: number)) }
                if let index = Array("}])").firstIndex(of: char), brackets.last?.token == String(Array("{[(")[index]) { base = brackets.removeLast().indent }
            }
        }
        if let top = brackets.last {
            let split = top.token.hasPrefix("</") ? top.token : String(Array("}])")[Array("{[(").firstIndex(of: Character(top.token))!])
            return EnterResult(indent: top.line == number || base.count <= top.indent.count ? top.indent + unit : base, split: split)
        }
        if profile.matches(rule.next, code) {
            if singleIndent == nil { singleIndent = base }; return EnterResult(indent: base + unit)
        }
        if profile.matches(rule.open, code) || middle {
            if !middle { keywords.append(base) }; return EnterResult(indent: base + unit)
        }
        if profile.matches(rule.literal, code) { literal = base; return EnterResult(indent: base + unit) }
        if profile.matches(rule.after, logical) { base = enterOutdent(logicalIndent, unit) }
        if let singleIndent { base = singleIndent; self.singleIndent = nil }
        return EnterResult(indent: base)
    }
}
private final class EditingRegion {
    var profile: EnterProfile?
    var scanner = EnterScanner()
    private var fence = ""
    var inFence: Bool { !fence.isEmpty }
    private var payloads: [(name: String, profile: EnterProfile?, scanner: EnterScanner)] = []
    private let markdown: Bool
    private let readProfile: (String) -> EnterProfile?

    init(_ path: String, readProfile: @escaping (String) -> EnterProfile?) {
        self.readProfile = readProfile
        profile = readProfile(path)
        markdown = ["md", "markdown"].contains((path as NSString).pathExtension.lowercased())
    }

    func enter(_ row: String) -> Bool {
        guard markdown else { return false }
        let trimmed = row.trimmingCharacters(in: .whitespacesAndNewlines)
        if !fence.isEmpty {
            guard trimmed.hasPrefix(fence), enterCapture(#"^(`+|~+)\s*$"#, trimmed) != nil else { return false }
            fence = ""
            reset(nil)
            return true
        }
        if payloads.isEmpty, let marker = enterCapture(#"^(`{3,}|~{3,})([^ ]*)"#, trimmed) {
            fence = marker[1]
            reset(marker[2])
            return true
        }
        if let outer = payloads.last, trimmed.hasPrefix("</"), trimmed.contains(":" + outer.name + ">") {
            payloads.removeLast()
            profile = outer.profile
            scanner = outer.scanner
            return true
        }
        guard let open = enterCapture(#"^<[\w.-]+:(file|copy|cut|exec)\b[^>]*>"#, trimmed) else { return false }
        payloads.append((open[1], profile, scanner))
        reset(enterCapture(#"\b(?:path|language|lang)\s*=\s*["']([^"']+)["']"#, open[0])?[1])
        return true
    }

    private func reset(_ hint: String?) {
        profile = hint.flatMap(readProfile)
        scanner = EnterScanner()
    }
}

private func applePairingProfile(_ source: NSString, selection: NSRange, path: String) -> EnterProfile? {
    guard let rules = SimpleEnterRules.shared, selection.location <= rules.maxContext else { return nil }
    let line = source.lineRange(for: NSRange(location: selection.location, length: 0))
    guard line.length <= rules.maxLine else { return nil }
    let end = NSMaxRange(selection)
    let selectedText = source.substring(with: selection)
    guard end <= NSMaxRange(line), selectedText.rangeOfCharacter(from: .newlines) == nil else { return nil }

    let region = EditingRegion(path, readProfile: rules.profile)
    for raw in source.substring(to: line.location).components(separatedBy: "\n") {
        guard raw.utf16.count <= rules.maxLine else { return nil }
        if !region.enter(raw), let profile = region.profile { _ = region.scanner.clean(raw, profile) }
    }
    guard !region.enter(source.substring(with: line)), let profile = region.profile else { return nil }
    let prefix = source.substring(with: NSRange(location: line.location, length: selection.location - line.location))
    _ = region.scanner.clean(prefix, profile)
    guard region.scanner.block.isEmpty, !region.scanner.quoted, !region.scanner.commented else { return nil }
    return profile
}

final class AppleSourcePairs {
    struct Proposal {
        var edit: NativeSourceEdit?
        var selection: NSRange
    }

    private struct Pair {
        var open: Int
        var close: Int
        var opening: String
        var closing: String
    }

    private static let closing = ["(": ")", "[": "]", "{": "}"]
    private var pairs: [Pair] = []
    private var expected: String?
    private var path: String?

    func clear() {
        pairs.removeAll()
        expected = nil
        path = nil
    }

    var trackedPrefixUnits: Int { expected?.utf16.count ?? 0 }

    func observe(_ source: String) {
        observe(matchingPrefix: { source.utf8.starts(with: $0.utf8) })
    }

    func observe(matchingPrefix matches: (String) -> Bool) {
        if let expected, !matches(expected) { clear() }
    }

    func mayHandle(_ input: String?) -> Bool {
        if !pairs.isEmpty { return true }
        guard let input else { return false }
        return Self.closing[input] != nil || input == "\"" || input == "'"
    }

    func prepare(_ input: String?, source: String, path: String, selection: NSRange) -> Proposal? {
        observe(source)
        if let previous = self.path, !exactUTF8(previous, path) { clear() }
        let bytes = source as NSString
        guard selection.location >= 0, selection.location <= bytes.length, selection.length >= 0,
              selection.length <= bytes.length - selection.location,
              String.Index(utf16Offset: selection.location, in: source).samePosition(in: source.unicodeScalars) != nil,
              String.Index(utf16Offset: NSMaxRange(selection), in: source).samePosition(in: source.unicodeScalars) != nil,
              ![selection.location, NSMaxRange(selection)].contains(where: {
                  $0 > 0 && $0 < bytes.length && bytes.character(at: $0 - 1) == 13 && bytes.character(at: $0) == 10
              }) else {
            clear(); return nil
        }
        let at = selection.location
        if let input {
            let quote = input == "\"" || input == "'"
            var escapeStart = at
            while quote, escapeStart > 0, bytes.character(at: escapeStart - 1) == 92 { escapeStart -= 1 }
            let escapedQuote = (at - escapeStart) % 2 != 0
            if !escapedQuote, selection.length == 0, let index = pairs.firstIndex(where: { $0.close == at && $0.closing == input }) {
                pairs.remove(at: index)
                if pairs.isEmpty { clear() }
                return Proposal(edit: nil, selection: NSRange(location: at + 1, length: 0))
            }
            if let close = Self.closing[input] ?? (quote ? input : nil),
               let profile = applePairingProfile(bytes, selection: selection, path: path) {
                let removed = bytes.substring(with: selection)
                let previous = at == 0 ? "" : bytes.substring(with: bytes.rangeOfComposedCharacterSequence(at: at - 1))
                let end = NSMaxRange(selection)
                let suffix = end == bytes.length ? "" : bytes.substring(with: bytes.rangeOfComposedCharacterSequence(at: end))
                let quotes = profile.rule.id == "rust" ? profile.rule.quotes.replacingOccurrences(of: "'", with: "") : profile.rule.quotes
                let quoteAllowed = !quote || quotes.contains(input) &&
                    (removed.isEmpty ? enterCapture(#"[\p{ID_Continue}\\]$"#, previous) == nil : !removed.contains(input))
                if quoteAllowed && (!removed.isEmpty || suffix.isEmpty || enterCapture(#"^[\s)\]}:,;]"#, suffix) != nil) {
                    let edit = NativeSourceEdit(range: selection, text: input + removed + close)
                    record(edit, source: bytes, path: path,
                           adding: Pair(open: at, close: end + 1, opening: input, closing: close))
                    return Proposal(edit: edit, selection: NSRange(location: at + 1, length: selection.length))
                }
            }
            if !pairs.isEmpty { record(NativeSourceEdit(range: selection, text: input), source: bytes, path: path) }
        } else if selection.length == 0, let pair = pairs.first(where: { $0.open == at - 1 && $0.close == at }),
                  exactUTF8(bytes.substring(with: NSRange(location: pair.open, length: 2)), pair.opening + pair.closing) {
            let edit = NativeSourceEdit(range: NSRange(location: pair.open, length: 2), text: "")
            record(edit, source: bytes, path: path)
            return Proposal(edit: edit, selection: NSRange(location: pair.open, length: 0))
        } else if !pairs.isEmpty, at > 0 || selection.length > 0 {
            // Preserve the closer through an ordinary correction. The native
            // edit is still authoritative and any different result retires it.
            let range = selection.length > 0 ? selection : bytes.rangeOfComposedCharacterSequence(at: at - 1)
            record(NativeSourceEdit(range: range, text: ""), source: bytes, path: path)
        }
        return nil
    }

    private func record(_ edit: NativeSourceEdit, source: NSString, path: String, adding pair: Pair? = nil) {
        let start = edit.range.location, end = NSMaxRange(edit.range)
        let delta = edit.text.utf16.count - edit.range.length
        pairs = pairs.compactMap { old in
            if (start..<end).contains(old.open) || (start..<end).contains(old.close) { return nil }
            var next = old
            if next.open >= end { next.open += delta }
            if next.close >= end { next.close += delta }
            return next
        }
        if let pair {
            if pairs.count == 256 { pairs.removeFirst() }
            pairs.append(pair)
        }
        guard let last = pairs.map(\.close).max(), let rules = SimpleEnterRules.shared,
              last < rules.maxContext + rules.maxLine else { clear(); return }
        let through = last + 1
        if start >= through {
            expected = source.substring(to: through)
        } else {
            let before = source.substring(to: max(end, through - delta)) as NSString
            let after = before.replacingCharacters(in: edit.range, with: edit.text) as NSString
            expected = after.substring(to: through)
        }
        self.path = path
    }
}

func lineCommentMarker(_ source: NSString, first: Int, last: Int, through: Int, path: String, rules: SimpleEnterRules) -> String? {
    let region = EditingRegion(path) { hint in
        let name = (hint as NSString).lastPathComponent.lowercased()
        return name == "json" || (name as NSString).pathExtension == "json" ? nil : rules.profile(hint)
    }
    guard ["md", "markdown"].contains((path as NSString).pathExtension.lowercased()) else {
        return region.profile?.rule.comments.first
    }
    guard through <= rules.maxContext else { return nil }
    let rows = source.substring(to: through).components(separatedBy: "\n")
    var offset = 0
    var marker: String?
    for row in rows {
        guard row.utf16.count <= rules.maxLine else { return nil }
        let start = offset
        offset += row.utf16.count + 1
        let boundary = region.enter(row)
        if start < first { continue }
        guard start <= last, !boundary, let candidate = region.profile?.rule.comments.first,
              marker == nil || marker == candidate else { return nil }
        marker = candidate
    }
    return marker
}

// A long or unclassifiable draft keeps Return in the editor. Send is
// still available as an explicit action.
func composerReturnEditsDraft(_ source: String, caret: Int) -> Bool {
    let text = source as NSString
    guard (0...text.length).contains(caret), let rules = SimpleEnterRules.shared else { return true }
    let line = text.lineRange(for: NSRange(location: caret, length: 0))
    guard NSMaxRange(line) <= rules.maxContext else { return true }
    let region = EditingRegion("draft.md", readProfile: { _ in nil })
    for row in text.substring(to: line.location).components(separatedBy: "\n") {
        _ = region.enter(row)
    }
    return !region.enter(text.substring(with: line)) && region.inFence
}

func smartEnter(_ source: String, range: NSRange, path: String, unit: String, mode: String, rules: SimpleEnterRules? = .shared) -> SimpleEnterPlan {
    let text = source as NSString, currentLine = (source as NSString).lineRange(for: NSRange(location: range.location, length: 0))
    let row = text.substring(with: NSRange(location: currentLine.location, length: range.location - currentLine.location)), prefix = String(row.prefix { $0 == " " || $0 == "\t" })
    let eol = simpleNewlineText(source, at: range.location).hasPrefix("\r\n") ? "\r\n" : "\n"
    func fallback(_ indent: String) -> SimpleEnterPlan { SimpleEnterPlan(range: range, text: eol + indent, caret: range.location + eol.utf16.count + indent.utf16.count) }
    if mode == "none" { return fallback("") }
    guard mode != "copy", let rules, range.location <= rules.maxContext, row.utf16.count <= rules.maxLine else { return fallback(prefix) }
    let rows = text.substring(to: range.location).components(separatedBy: "\n")
    let region = EditingRegion(path, readProfile: rules.profile)
    var result = EnterResult(indent: prefix, literal: true)
    for (line, raw) in rows.enumerated() {
        let row = raw.hasSuffix("\r") ? String(raw.dropLast()) : raw
        if row.utf16.count > rules.maxLine { return fallback(prefix) }
        if region.enter(row) { result = EnterResult(indent: prefix, literal: true) }
        else if let profile = region.profile { result = region.scanner.line(row, profile, line, unit) }
    }
    let profile = region.profile, scanner = region.scanner
    guard profile != nil, !result.literal else { return fallback(prefix) }
    let suffixRange = text.lineRange(for: NSRange(location: NSMaxRange(range), length: 0))
    let suffix = text.substring(with: NSRange(location: NSMaxRange(range), length: NSMaxRange(suffixRange) - NSMaxRange(range))).trimmingCharacters(in: .newlines)
    let whitespace = suffix.prefix { $0 == " " || $0 == "\t" }.utf16.count
    if !result.split.isEmpty, (profile?.rule.foldCase == true ? String(suffix.dropFirst(whitespace)).lowercased() : String(suffix.dropFirst(whitespace))).hasPrefix(result.split), let top = scanner.brackets.last {
        let openingHere = top.line == rows.count - 1
        let inserted = openingHere ? eol + result.indent + eol + top.indent : eol + top.indent
        return SimpleEnterPlan(range: NSRange(location: range.location, length: range.length + whitespace), text: inserted, caret: range.location + eol.utf16.count + (openingHere ? result.indent.utf16.count : top.indent.utf16.count))
    }
    return fallback(result.indent)
}
