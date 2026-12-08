package com.hickorydocs.simple

import androidx.compose.ui.text.TextRange
import org.json.JSONObject

data class SimpleEnterPlan(val from: Int, val to: Int, val text: String, val caret: Int)
internal class EnterProfile(val json: JSONObject) {
    val id = json.getString("id")
    fun strings(key: String) = json.getJSONArray(key).let { values -> (0 until values.length()).map { values.getString(it) } }
    val names = strings("names"); val comments = strings("comments"); val multiline = strings("multiline")
    val blocks = json.getJSONArray("blocks").let { values -> (0 until values.length()).map { values.getJSONArray(it).let { pair -> require(pair.length() == 2 && pair.getString(0).isNotEmpty() && pair.getString(1).isNotEmpty()); pair.getString(0) to pair.getString(1) } } }
    val quotes = json.getString("quotes"); val tags = json.getBoolean("tags"); val voidTags = strings("voidTags")
    val regexLiterals = json.getBoolean("regexLiterals")
    val foldCase = json.getBoolean("foldCase"); val offside = json.getBoolean("offside")
    private val patterns = mutableMapOf<String, Regex>()
    fun matches(key: String, text: String): Boolean {
        val pattern = json.getString(key)
        if (pattern.isEmpty()) return false
        return patterns.getOrPut(key) { Regex(pattern, if (foldCase) setOf(RegexOption.IGNORE_CASE) else emptySet()) }.containsMatchIn(text)
    }
}
class SimpleEnterRules(data: String) {
    companion object {
        fun load(assets: android.content.res.AssetManager): SimpleEnterRules? = runCatching {
            assets.open("enter-rules.json").bufferedReader().use { SimpleEnterRules(it.readText()) }
        }.getOrNull()
    }

    private val registry = JSONObject(data)
    val maxContext = registry.getInt("maxContext"); val maxLine = registry.getInt("maxLine")
    private val profiles = registry.getJSONArray("profiles").let { values -> (0 until values.length()).map { EnterProfile(values.getJSONObject(it)) } }
    internal fun profile(path: String): EnterProfile? {
        val name = path.replace('\\', '/').substringAfterLast('/').lowercase()
        val ext = name.substringAfterLast('.')
        return profiles.firstOrNull { ext in it.names }
    }
}
private fun enterOutdent(prefix: String, unit: String): String {
    if (prefix.endsWith('\t')) return prefix.dropLast(1)
    var result = prefix; var count = 0
    while (count < unit.length && result.endsWith(' ')) { result = result.dropLast(1); count++ }
    return result
}
private val enterExpressionCache = java.util.concurrent.ConcurrentHashMap<String, Regex>()
private fun enterExpression(pattern: String): Regex = enterExpressionCache.computeIfAbsent(pattern) { Regex(it) }
private data class EnterOpening(val token: String, val indent: String, val line: Int)
private data class EnterResult(val indent: String, val split: String = "", val literal: Boolean = false)
private class EnterScanner {
    var block = ""; var quoted = false; var commented = false
    val brackets = mutableListOf<EnterOpening>(); private val keywords = mutableListOf<String>()
    private var logical = ""; private var logicalIndent = ""; private var literal: String? = null; private var singleIndent: String? = null
    fun clean(row: String, profile: EnterProfile): String {
        val code = StringBuilder(); var index = 0; quoted = false; commented = false
        while (index < row.length) {
            if (block.isNotEmpty()) {
                if (row.startsWith(block, index) && (index == 0 || row[index - 1] != '\\')) { index += block.length; block = "" } else index++
                code.append(' '); continue
            }
            val pair = profile.blocks.firstOrNull { row.startsWith(it.first, index) }
            val multi = profile.multiline.firstOrNull { row.startsWith(it, index) }
            if (pair != null || multi != null) { block = pair?.second ?: multi!!; index += pair?.first?.length ?: multi!!.length; code.append(' '); continue }
            if (profile.comments.any { row.startsWith(it, index) }) { commented = true; break }
            if (profile.regexLiterals && row[index] == '/' && enterExpression("(?:^|\\b(?:return|throw|yield|case)|[=(:,!&|?;{}\\[>])\\s*$").containsMatchIn(code)) {
                index++; var characterClass = false; var closed = false
                while (index < row.length) {
                    val next = row[index++]
                    if (next == '\\') { index = minOf(row.length, index + 1); continue }
                    if (next == '[') characterClass = true
                    if (next == ']') characterClass = false
                    if (next == '/' && !characterClass) { closed = true; break }
                }
                if (!closed) { quoted = true; block = "/" }
                code.append('~'); continue
            }
            val char = row[index++]
            if (char in profile.quotes) {
                if (char == '\'' && profile.id == "rust" && !row.substring(index).contains('\'')) { code.append(char); continue }
                var closed = false
                while (index < row.length) {
                    val next = row[index++]
                    if (next == '\\') { index = minOf(row.length, index + 1); continue }
                    if (next == char) { closed = true; break }
                }
                if (!closed) { quoted = true; block = char.toString() }
                code.append('~'); continue
            }
            code.append(char)
        }
        return code.toString().trim()
    }
    fun line(row: String, profile: EnterProfile, number: Int, unit: String): EnterResult {
        val prefix = row.takeWhile { it == ' ' || it == '\t' }
        literal?.let { if (row.isBlank() || prefix.length > it.length) return EnterResult(prefix, literal = true) }
        literal = null
        val wasBlock = block.isNotEmpty(); val code = clean(row, profile); val startDepth = brackets.size
        if (wasBlock || block.isNotEmpty() || quoted || code.isEmpty()) return EnterResult(prefix, literal = true)
        if (startDepth == 0) { logical = code; logicalIndent = prefix }
        var base = prefix
        if (profile.matches("close", code)) base = keywords.removeLastOrNull() ?: enterOutdent(prefix, unit)
        val middle = profile.matches("middle", code)
        if (middle && !profile.offside && keywords.isNotEmpty()) base = keywords.last()
        if (profile.tags) {
            for (match in enterExpression("<(\\/?)([A-Za-z][\\w:.-]*)\\b[^>]*>").findAll(code)) {
                val tag = if (profile.foldCase) match.groupValues[2].lowercase() else match.groupValues[2]
                if (match.groupValues[1].isNotEmpty()) { if (brackets.lastOrNull()?.token == "</$tag>") base = brackets.removeLast().indent }
                else if (!match.value.endsWith("/>") && tag !in profile.voidTags) brackets.add(EnterOpening("</$tag>", base, number))
            }
        } else for (char in code) {
            if (char in "{[(") brackets.add(EnterOpening(char.toString(), base, number))
            val opening = "}])".indexOf(char)
            if (opening >= 0 && brackets.lastOrNull()?.token == "{[("[opening].toString()) base = brackets.removeLast().indent
        }
        brackets.lastOrNull()?.let { top ->
            val split = if (top.token.startsWith("</")) top.token else "}])"["{[(".indexOf(top.token)].toString()
            return EnterResult(if (top.line == number || base.length <= top.indent.length) top.indent + unit else base, split)
        }
        if (profile.matches("next", code)) {
            if (singleIndent == null) singleIndent = base
            return EnterResult(base + unit)
        }
        if (profile.matches("open", code) || middle) {
            if (!middle) keywords.add(base)
            return EnterResult(base + unit)
        }
        if (profile.matches("literal", code)) { literal = base; return EnterResult(base + unit) }
        if (profile.matches("after", logical)) base = enterOutdent(logicalIndent, unit)
        singleIndent?.let { base = it; singleIndent = null }
        return EnterResult(base)
    }
}
private class EditingRegion(path: String, private val readProfile: (String) -> EnterProfile?) {
    var profile = readProfile(path)
        private set
    var scanner = EnterScanner()
        private set
    private var fence = ""
    val inFence: Boolean get() = fence.isNotEmpty()
    private data class Payload(val name: String, val profile: EnterProfile?, val scanner: EnterScanner)
    private val payloads = mutableListOf<Payload>()
    val markdown = path.substringAfterLast('.', "").lowercase() in listOf("md", "markdown")

    fun enter(row: String): Boolean {
        if (!markdown) return false
        val trimmed = row.trim()
        if (fence.isNotEmpty()) {
            if (!trimmed.startsWith(fence) || !enterExpression("^(`+|~+)\\s*$").matches(trimmed)) return false
            fence = ""
            reset(null)
            return true
        }
        if (payloads.isEmpty()) {
            val marker = enterExpression("^(`{3,}|~{3,})([^ ]*)").find(trimmed)
            if (marker != null) {
                fence = marker.groupValues[1]
                reset(marker.groupValues[2])
                return true
            }
        }
        val outer = payloads.lastOrNull()
        if (outer != null && trimmed.startsWith("</") && trimmed.contains(":" + outer.name + ">")) {
            payloads.removeAt(payloads.lastIndex)
            profile = outer.profile
            scanner = outer.scanner
            return true
        }
        val open = enterExpression("^<[\\w.-]+:(file|copy|cut|exec)\\b[^>]*>").find(trimmed) ?: return false
        payloads.add(Payload(open.groupValues[1], profile, scanner))
        reset(enterExpression("\\b(?:path|language|lang)\\s*=\\s*[\"']([^\"']+)[\"']").find(open.value)?.groupValues?.get(1))
        return true
    }

    private fun reset(hint: String?) {
        profile = hint?.let(readProfile)
        scanner = EnterScanner()
    }
}

private fun pairingProfile(source: String, start: Int, end: Int, path: String, rules: SimpleEnterRules): EnterProfile? {
    if (start > rules.maxContext) return null
    val lineStart = source.lastIndexOf('\n', start - 1) + 1
    val lineEnd = source.indexOf('\n', start).takeIf { it >= 0 } ?: source.length
    if (end > lineEnd || lineEnd - lineStart > rules.maxLine ||
        source.substring(start, end).any { it == '\r' || it == '\n' }) return null
    val region = EditingRegion(path, rules::profile)
    for (row in source.substring(0, lineStart).split('\n')) {
        if (row.length > rules.maxLine) return null
        if (!region.enter(row)) region.profile?.let { region.scanner.clean(row, it) }
    }
    if (region.enter(source.substring(lineStart, lineEnd))) return null
    val profile = region.profile ?: return null
    region.scanner.clean(source.substring(lineStart, start), profile)
    return profile.takeIf { region.scanner.block.isEmpty() && !region.scanner.quoted && !region.scanner.commented }
}

internal sealed interface AndroidPairKey {
    data class Insert(val text: String) : AndroidPairKey
    data object Backspace : AndroidPairKey

    fun matches(selection: TextRange, edit: NativeSourceEdit): Boolean = when (this) {
        is Insert -> edit.text == text && edit.from == selection.min && edit.to == selection.max
        Backspace -> edit.text.isEmpty() && edit.to == selection.max &&
            if (selection.collapsed) edit.from < edit.to else edit.from == selection.min
    }
}

internal class AndroidPairInput {
    internal data class Offer(val selection: TextRange, val revision: Long, val key: AndroidPairKey)
    private var pending: Offer? = null

    fun offer(selection: TextRange, revision: Long, key: AndroidPairKey): Offer =
        Offer(selection, revision, key).also { pending = it }

    fun take(selection: TextRange, revision: Long): AndroidPairKey? {
        val offered = pending
        pending = null
        return offered?.takeIf { it.selection == selection && it.revision == revision }?.key
    }

    fun retire(offered: Offer?) {
        if (pending === offered) pending = null
    }
}

internal class AndroidSourcePairs {
    internal data class Proposal(val edit: NativeSourceEdit?, val selection: TextRange)
    private data class Pair(val open: Int, val close: Int, val opening: Char, val closing: Char)

    private var pairs = emptyList<Pair>()
    private var expectedPrefix = ""
    private var path = ""
    val trackedPrefixUnits get() = expectedPrefix.length

    fun clear() {
        pairs = emptyList()
        expectedPrefix = ""
        path = ""
    }

    fun mayHandle(text: String?) = pairs.isNotEmpty() || text?.singleOrNull()?.let { it in openings || isQuote(it) } == true

    fun prepare(
        source: String, path: String, selection: TextRange,
        edit: NativeSourceEdit, rules: SimpleEnterRules,
    ): Proposal? {
        if (this.path != path || !source.startsWith(expectedPrefix)) clear()
        val start = selection.min
        val end = selection.max
        if (edit.from > edit.to || !listOf(start, end, edit.from, edit.to).all { offset ->
                offset in 0..source.length && (offset == 0 || offset == source.length ||
                    !(source[offset - 1] == '\r' && source[offset] == '\n') &&
                    !(source[offset - 1].isHighSurrogate() && source[offset].isLowSurrogate()))
            }) { clear(); return null }
        val typed = edit.text.singleOrNull()
        if (typed != null && edit.from == start && edit.to == end) {
            val quote = isQuote(typed)
            var escapeStart = start
            while (quote && escapeStart > 0 && source[escapeStart - 1] == '\\') escapeStart--
            if (start == end && (start - escapeStart) % 2 == 0) {
                val closer = pairs.firstOrNull { it.close == start && it.closing == typed }
                if (closer != null) {
                    retain(source, path, pairs - closer, rules)
                    return Proposal(null, TextRange(start + 1))
                }
            }
            val closer = openings[typed] ?: typed.takeIf(::isQuote)
            val profile = closer?.let { pairingProfile(source, start, end, path, rules) }
            if (closer != null && profile != null) {
                val suffix = source.getOrNull(end)
                val removed = source.substring(start, end)
                val previous = if (start == 0) null else source.codePointBefore(start)
                val quoteAllowed = !quote || typed in profile.quotes && !(typed == '\'' && profile.id == "rust") &&
                    (if (removed.isNotEmpty()) typed !in removed else
                        previous == null || previous != '\\'.code && !Character.isUnicodeIdentifierPart(previous))
                if (quoteAllowed && (start != end || suffix == null || suffix.isWhitespace() || suffix in ")]}:,;")) {
                    val paired = NativeSourceEdit(start, end, "$typed$removed$closer")
                    record(source, path, paired, rules, Pair(start, end + 1, typed, closer))
                    return Proposal(paired, TextRange(selection.start + 1, selection.end + 1))
                }
            }
        } else if (edit.text.isEmpty() && start == end && edit.from == start - 1 && edit.to == start) {
            val pair = pairs.firstOrNull { it.open == start - 1 && it.close == start }
            if (pair != null && source.getOrNull(pair.open) == pair.opening && source.getOrNull(pair.close) == pair.closing) {
                val deletion = NativeSourceEdit(pair.open, pair.close + 1, "")
                record(source, path, deletion, rules)
                return Proposal(deletion, TextRange(pair.open))
            }
        }
        if (pairs.isNotEmpty()) record(source, path, edit, rules)
        return null
    }

    private fun record(source: String, path: String, edit: NativeSourceEdit, rules: SimpleEnterRules, added: Pair? = null) {
        val delta = edit.text.length - (edit.to - edit.from)
        val moved = pairs.mapNotNull { pair ->
            if (pair.open in edit.from until edit.to || pair.close in edit.from until edit.to) null
            else pair.copy(
                open = if (pair.open >= edit.to) pair.open + delta else pair.open,
                close = if (pair.close >= edit.to) pair.close + delta else pair.close,
            )
        }
        val next = if (added == null) moved else (moved + added).takeLast(256)
        val through = (next.maxOfOrNull { it.close } ?: -1) + 1
        if (through == 0 || through > rules.maxContext + rules.maxLine) { clear(); return }
        val prefix = if (edit.from >= through) source.substring(0, through) else
            source.substring(0, maxOf(edit.to, through - delta)).replaceRange(edit.from, edit.to, edit.text)
        retain(prefix, path, next, rules)
    }

    private fun retain(source: String, path: String, next: List<Pair>, rules: SimpleEnterRules) {
        val through = (next.maxOfOrNull { it.close } ?: -1) + 1
        if (through == 0 || through > rules.maxContext + rules.maxLine) { clear(); return }
        expectedPrefix = source.substring(0, through)
        pairs = next
        this.path = path
    }

    private companion object {
        val openings = mapOf('(' to ')', '[' to ']', '{' to '}')
        fun isQuote(character: Char) = character == '"' || character == '\''
    }
}

internal fun lineCommentMarker(source: String, first: Int, through: Int, path: String, rules: SimpleEnterRules): String? {
    val region = EditingRegion(path) { hint ->
        if (hint.replace('\\', '/').substringAfterLast('/').substringAfterLast('.').equals("json", ignoreCase = true)) null
        else rules.profile(hint)
    }
    if (!region.markdown) return region.profile?.comments?.firstOrNull()
    if (through > rules.maxContext) return null
    var offset = 0
    var marker: String? = null
    for (row in source.substring(0, through).split('\n')) {
        if (row.length > rules.maxLine) return null
        val start = offset
        offset += row.length + 1
        val boundary = region.enter(row)
        if (start < first) continue
        if (boundary) return null
        val candidate = region.profile?.comments?.firstOrNull() ?: return null
        if (marker != null && marker != candidate) return null
        marker = candidate
    }
    return marker
}

// Keep Return in the editor when a long draft exceeds the classifier's
// context. The Send button remains available.
internal fun composerReturnEditsDraft(source: String, caret: Int, rules: SimpleEnterRules?): Boolean {
    if (caret !in 0..source.length || rules == null || caret > rules.maxContext) return true
    val lineStart = source.lastIndexOf('\n', caret - 1) + 1
    val lineEnd = source.indexOf('\n', caret).takeIf { it >= 0 } ?: source.length
    if (lineEnd > rules.maxContext) return true
    val region = EditingRegion("draft.md") { null }
    source.substring(0, lineStart).lineSequence().forEach { region.enter(it) }
    return !region.enter(source.substring(lineStart, lineEnd)) && region.inFence
}

fun smartEnter(source: String, from: Int, to: Int, path: String, unit: String, mode: String, rules: SimpleEnterRules?): SimpleEnterPlan {
    val start = if (from == 0) 0 else source.lastIndexOf('\n', from - 1) + 1
    val prefix = source.substring(start, from).takeWhile { it == ' ' || it == '\t' }
    val eol = if (simpleNewlineText(source, from).startsWith("\r\n")) "\r\n" else "\n"
    fun fallback(indent: String) = SimpleEnterPlan(from, to, eol + indent, from + eol.length + indent.length)
    if (mode == "none") return fallback("")
    if (mode == "copy" || rules == null || from > rules.maxContext || from - start > rules.maxLine) return fallback(prefix)
    val rows = source.substring(0, from).split('\n')
    val region = EditingRegion(path, rules::profile)
    var result = EnterResult(prefix, literal = true)
    for ((line, raw) in rows.withIndex()) {
        val row = raw.removeSuffix("\r")
        if (row.length > rules.maxLine) return fallback(prefix)
        if (region.enter(row)) result = EnterResult(prefix, literal = true)
        else region.profile?.let { result = region.scanner.line(row, it, line, unit) }
    }
    val profile = region.profile ?: return fallback(prefix)
    val scanner = region.scanner
    if (result.literal) return fallback(prefix)
    val end = source.indexOf('\n', to).let { if (it < 0) source.length else it }
    val suffix = source.substring(to, end).removeSuffix("\r"); val whitespace = suffix.takeWhile { it == ' ' || it == '\t' }.length
    val top = scanner.brackets.lastOrNull()
    if (result.split.isNotEmpty() && (if (profile.foldCase) suffix.trimStart().lowercase() else suffix.trimStart()).startsWith(result.split) && top != null) {
        val openingHere = top.line == rows.size - 1
        val inserted = if (openingHere) eol + result.indent + eol + top.indent else eol + top.indent
        return SimpleEnterPlan(from, to + whitespace, inserted, from + eol.length + if (openingHere) result.indent.length else top.indent.length)
    }
    return fallback(result.indent)
}
