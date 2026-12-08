<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Render native commands independently of search

For maintainers changing workspace services independently of the editor renderer.

Menus and search consume the same command values, but the menu button does not belong to the search feature. This adapter applies current availability, an explanatory tooltip and established native keyboard shortcuts. Keeping it separate lets us remove or replace Search Everywhere without rewriting menu rendering or moving platform keyboard handling into workspace policy.

Use the same reason to disable a control and attach its native help. This lets
a pointer discover the explanation without giving a disabled button or its
keyboard shortcut permission to run. macOS uses native help tags. On iOS a
pointer can rest in a hover region over the disabled control. The explanation
appears over the existing layout, and leaving the region cancels its delay.
The iOS scene registers Command-S for its focused workspace. The File popover
renders the same Save command as a touch action.

<ui:copy id="simple-workspace-command-button-apple">
import SwiftUI
#if os(macOS)
import AppKit
#endif

extension View {
    func disabled(reason: String?, fallbackHelp: String = "") -> some View {
        let control = disabled(reason != nil).help(reason ?? fallbackHelp)
        #if os(iOS)
        return control.modifier(DisabledControlHelp(reason: reason))
        #else
        return control
        #endif
    }
}

#if os(iOS)
private struct DisabledControlHelp: ViewModifier {
    var reason: String?
    @State private var isHovered = false
    @State private var shownReason: String?

    func body(content: Content) -> some View {
        let hoveredReason = isHovered ? reason : nil
        let show = hoveredReason != nil && hoveredReason == shownReason
        content.overlay {
            if reason != nil {
                Color.clear.contentShape(Rectangle())
                    .onHover { isHovered = $0 }
                    .accessibilityHidden(true)
                    .task(id: hoveredReason) {
                        shownReason = nil
                        guard let hoveredReason else { return }
                        do {
                            try await Task.sleep(for: .milliseconds(450))
                            if !Task.isCancelled { shownReason = hoveredReason }
                        } catch {
                            // Leaving the control or changing its reason cancels the delay.
                        }
                    }
            }
        }
        .overlay(alignment: .bottom) {
            if show, let hoveredReason {
                Text(hoveredReason)
                    .font(.caption)
                    .padding(6)
                    .frame(maxWidth: 260)
                    .fixedSize(horizontal: true, vertical: true)
                    .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 6))
                    .alignmentGuide(.bottom) { $0[.top] - 4 }
                    .allowsHitTesting(false)
                    .accessibilityHidden(true)
            }
        }
        .zIndex(show ? 1 : 0)
        .onChange(of: reason) { _, newReason in
            if newReason == nil {
                isHovered = false
                shownReason = nil
            }
        }
    }
}
#endif

struct WorkspaceCommandButton:View {
    var command:WorkspaceCommand
    #if os(macOS)
    @AppStorage(MacKeymap.preference) private var preset: MacKeymap = .hickory
    @AppStorage(MacKeymap.overridesPreference) private var overrideData = Data()
    #endif
    var body:some View {
        #if os(macOS)
        let binding = preset.bindings(MacKeymap.overrides(from: overrideData))[command.id] ?? .unbound
        let hasSequence = binding.doubleShift || binding.strokes.count > 1
        let title = hasSequence ? command.label + "    " + binding.display : command.label
        let button = Button(title, action: command.run).disabled(reason: command.reason)
        if let stroke = binding.single, let equivalent = stroke.equivalent {
            button.keyboardShortcut(equivalent, modifiers: stroke.menuModifiers)
        } else {
            button
        }
        #else
        let button=Button(command.label,action:command.run).disabled(reason: command.reason)
        switch command.id {
        case "editor.toggleLineComment":button.keyboardShortcut("/")
        case "file.open":button.keyboardShortcut("o")
        case "file.directory":button.keyboardShortcut("o",modifiers:[.command,.shift])
        case "file.new":button.keyboardShortcut("n")
        case "file.window":button.keyboardShortcut("n",modifiers:[.command,.shift])
        case "file.saveAs":button.keyboardShortcut("s",modifiers:[.command,.shift])
        case "file.close":button.keyboardShortcut("w")
        case "edit.find":button.keyboardShortcut("f")
        case "shell.search":button.keyboardShortcut("p")
        case "editor.tools":button.keyboardShortcut(.space,modifiers:.control)
        case "editor.cursorBelow":button.keyboardShortcut(.downArrow,modifiers:[.command,.option])
        case "editor.cursorAbove":button.keyboardShortcut(.upArrow,modifiers:[.command,.option])
        default:button
        }
        #endif
    }
}
</ui:copy>

## Describe the preset as bindings for existing commands

Keep command IDs independent of their shortcuts so each preset reaches the
same workspace operation. A single stroke is an AppKit menu equivalent. A
two-stroke binding allows Visual Studio's rename and format chords. Presets
reuse common Mac bindings where the equivalent IDE command is outside
Hickory's command set.

<ui:copy id="mac-keymap-bindings">
#if os(macOS)
struct MacKeyStroke: Codable, Hashable {
    var character: String
    var flags: UInt

    private static let mask: NSEvent.ModifierFlags = [.control, .option, .shift, .command]
    var modifiers: NSEvent.ModifierFlags { NSEvent.ModifierFlags(rawValue: flags).intersection(Self.mask) }
    var menuModifiers: EventModifiers {
        var result: EventModifiers = []
        let pairs: [(NSEvent.ModifierFlags, EventModifiers)] = [
            (.control, .control), (.option, .option), (.shift, .shift), (.command, .command),
        ]
        for (native, menu) in pairs where modifiers.contains(native) { result.insert(menu) }
        return result
    }
    var equivalent: KeyEquivalent? { character.first.map { KeyEquivalent($0) } }

    init(_ character: String, _ modifiers: NSEvent.ModifierFlags = []) {
        self.character = character.lowercased()
        flags = modifiers.intersection(Self.mask).rawValue
    }

    init?(event: NSEvent) {
        guard let character = event.charactersIgnoringModifiers?.first else { return nil }
        let flags = event.modifierFlags.intersection(Self.mask)
        let scalar = character.unicodeScalars.first?.value ?? 0
        let functionKey = (UInt32(NSF1FunctionKey)...UInt32(NSF20FunctionKey)).contains(scalar)
        guard functionKey || !flags.intersection([.control, .option, .command]).isEmpty else { return nil }
        self.init(String(character), flags)
    }

    var display: String {
        let names: [String: String] = [" ": "Space", "\r": "Return", "\u{F700}": "↑", "\u{F701}": "↓",
                                      "\u{F702}": "←", "\u{F703}": "→", "\t": "Tab", "\u{7f}": "Delete"]
        let scalar = Int(character.unicodeScalars.first?.value ?? 0)
        let key = (Int(NSF1FunctionKey)...Int(NSF20FunctionKey)).contains(scalar)
            ? "F\(scalar - Int(NSF1FunctionKey) + 1)" : names[character] ?? character.uppercased()
        return (modifiers.contains(.control) ? "⌃" : "") + (modifiers.contains(.option) ? "⌥" : "")
            + (modifiers.contains(.shift) ? "⇧" : "") + (modifiers.contains(.command) ? "⌘" : "") + key
    }
}

struct MacKeyBinding: Codable, Equatable {
    var strokes: [MacKeyStroke]
    var doubleShift: Bool = false

    static let unbound = Self(strokes: [])
    static let shiftTwice = Self(strokes: [], doubleShift: true)
    var single: MacKeyStroke? { strokes.count == 1 ? strokes[0] : nil }
    var display: String {
        if doubleShift { return "Shift twice" }
        if strokes.isEmpty { return "Unassigned" }
        return strokes.map(\.display).joined(separator: ", ")
    }

    func conflicts(with other: Self) -> Bool {
        if doubleShift || other.doubleShift { return doubleShift && other.doubleShift }
        guard !strokes.isEmpty, !other.strokes.isEmpty else { return false }
        let length = min(strokes.count, other.strokes.count)
        return strokes.prefix(length) == other.strokes.prefix(length)
    }

    static func key(_ character: String, _ modifiers: NSEvent.ModifierFlags = []) -> Self {
        Self(strokes: [MacKeyStroke(character, modifiers)])
    }

    static func function(_ number: Int, _ modifiers: NSEvent.ModifierFlags = []) -> Self {
        key(String(UnicodeScalar(Int(NSF1FunctionKey) + number - 1)!), modifiers)
    }

    static func sequence(_ first: Self, _ second: Self) -> Self { Self(strokes: first.strokes + second.strokes) }
}

enum MacKeymap: String, CaseIterable, Identifiable {
    case hickory, vscode, jetbrains, xcode, visualStudio
    static let preference = "keyboard.preset"
    static let overridesPreference = "keyboard.overrides"
    typealias Overrides = [String: [String: MacKeyBinding]]
    var id: Self { self }
    var title: String {
        switch self {
        case .hickory: "Hickory Default"
        case .vscode: "VS Code"
        case .jetbrains: "JetBrains"
        case .xcode: "Xcode"
        case .visualStudio: "Visual Studio (Windows)"
        }
    }

    static func overrides(from data: Data) -> Overrides {
        (try? JSONDecoder().decode(Overrides.self, from: data)) ?? [:]
    }

    var defaults: [String: MacKeyBinding] {
        typealias Binding = MacKeyBinding
        let key = Binding.key
        let function = Binding.function
        let sequence = Binding.sequence
        let base: [String: Binding] = [
            "file.open": key("o", .command), "file.directory": key("o", [.command, .shift]),
            "file.new": key("n", .command), "file.window": key("n", [.command, .shift]),
            "file.save": key("s", .command), "file.saveAs": key("s", [.command, .shift]),
            "file.close": key("w", .command), "edit.find": key("f", .command),
            "workspace.find": key("f", [.command, .shift]), "editor.insertElement": key("i", .command),
            "shell.search": key("p", .command),
            "editor.complete": key(" ", .control),
            "editor.toggleLineComment": key("/", .command),
            "editor.signature": key(" ", [.command, .shift]),
            "editor.documentation": key("i", [.command, .option]),
            "editor.cursorBelow": key("\u{F701}", [.command, .option]),
            "editor.cursorAbove": key("\u{F700}", [.command, .option]),
            "symbol.actions": key(".", .command), "symbol.rename": function(2, []),
            "semantic.definition": function(12, []), "semantic.references": function(12, .shift),
            "navigation.back": key("-", .control), "navigation.forward": key("-", [.control, .shift]),
            "problem.next": function(8, []), "problem.previous": function(8, .shift),
            "document.format": key("f", [.shift, .option]),
            "debug.breakpoint": function(9, []), "debug.continue": function(5, []),
            "debug.over": function(10, []), "debug.in": function(11, []), "debug.out": function(11, .shift),
        ]
        let preset: [String: Binding]
        switch self {
        case .hickory:
            preset = [:]
        case .vscode:
            preset = [
                "shell.search": .unbound, "shell.fileSearch": key("p", .command), "shell.actionSearch": key("p", [.command, .shift]),
                "file.directory": .unbound, "semantic.outline": key("o", [.command, .shift]),
                "semantic.symbols": key("t", .command), "workspace.problems": key("m", [.command, .shift]),
                "view.splitRight": key("\\", .command),
            ]
        case .jetbrains:
            preset = [
                "shell.search": .shiftTwice, "shell.fileSearch": key("o", [.command, .shift]),
                "file.directory": .unbound, "shell.actionSearch": key("a", [.command, .shift]),
                "editor.signature": key("p", .command), "symbol.actions": key("\r", .option),
                "symbol.rename": function(6, .shift), "semantic.definition": .unbound,
                "semantic.declaration": key("b", .command), "semantic.references": function(7, .option),
                "semantic.outline": function(12, .command), "semantic.symbols": key("o", [.command, .option]),
                "document.format": key("l", [.command, .option]), "workspace.problems": key("6", .command),
                "navigation.back": key("\u{F702}", [.command, .option]), "navigation.forward": key("\u{F703}", [.command, .option]),
                "problem.next": function(2, []), "problem.previous": function(2, .shift),
                "debug.breakpoint": function(8, .command), "debug.continue": key("r", [.command, .option]),
                "debug.over": function(8, []), "debug.in": function(7, []), "debug.out": function(8, .shift),
            ]
        case .xcode:
            preset = [
                "shell.search": key("o", [.command, .shift]), "file.directory": .unbound,
                "shell.actionSearch": key("a", [.command, .shift]), "editor.complete": key("\\", .control),
                "semantic.definition": key("j", [.command, .control]),
                "semantic.outline": key("6", .control),
                "debug.breakpoint": key("\\", .command), "debug.continue": key("y", [.command, .control]),
                "debug.over": function(6, []), "debug.in": function(7, []), "debug.out": function(8, []),
                "problem.next": .unbound,
            ]
        case .visualStudio:
            preset = [
                "shell.search": key("t", .control), "editor.complete": key("j", .control),
                "editor.signature": key(" ", [.control, .shift]), "symbol.actions": key(".", .control),
                "symbol.rename": sequence(key("r", .control), key("r", .control)),
                "document.format": sequence(key("k", .control), key("d", .control)),
                "navigation.back": key("8", [.control, .shift]), "navigation.forward": key("7", [.control, .shift]),
                "source.templates": sequence(key("k", .control), key("x", .control)),
            ]
        }
        return base.merging(preset) { _, preferred in preferred }
    }

    func bindings(_ overrides: Overrides) -> [String: MacKeyBinding] {
        defaults.merging(overrides[rawValue] ?? [:]) { _, customized in customized }
    }

    func conflict(for binding: MacKeyBinding, command: String, overrides: Overrides) -> String? {
        let reserved = ["a", "c", "v", "x", "z", "q", "h", "m", ","].map { MacKeyBinding.key($0, .command) }
            + [.key("z", [.command, .shift])]
        if reserved.contains(where: { binding.conflicts(with: $0) }) { return "a standard macOS command" }
        let assigned = bindings(overrides)
        return assigned.keys.sorted().first { $0 != command && binding.conflicts(with: assigned[$0] ?? .unbound) }
    }
}

#endif
</ui:copy>

## Choose a keymap or override one command

The welcome screen and Settings share the picker and the local preference.
A recorded override belongs to that preset. A prefix collision would prevent
one of two bindings from ever running, so reject it in Settings before saving.
Leave native text editing shortcuts available and let a user reassign the
macOS input-source conflict from the same screen.

<ui:copy id="mac-keymap-settings">
#if os(macOS)
struct MacKeyboardPresetPicker: View {
    @AppStorage(MacKeymap.preference) private var preset: MacKeymap = .hickory

    var body: some View {
        Picker("Keyboard shortcuts", selection: $preset) {
            ForEach(MacKeymap.allCases) { Text($0.title).tag($0) }
        }
        .pickerStyle(.menu)
    }
}

struct MacKeyboardSettings: View {
    @AppStorage(MacKeymap.preference) private var preset: MacKeymap = .hickory
    @AppStorage(MacKeymap.overridesPreference) private var overrideData = Data()
    @State private var filter = ""
    @State private var editing: CommandDescriptor?
    private var choices: [CommandDescriptor] { (SimpleCommandCatalog.descriptors + macEditorCommandDescriptors).sorted { $0.label.localizedStandardCompare($1.label) == .orderedAscending } }
    private var shown: [CommandDescriptor] {
        if filter.isEmpty { return choices }
        return choices.filter { $0.label.localizedCaseInsensitiveContains(filter) }
    }
    private var overrides: MacKeymap.Overrides { MacKeymap.overrides(from: overrideData) }

    var body: some View {
        VStack(alignment: .leading, spacing: 13) {
            MacKeyboardPresetPicker()
            TextField("Find a command", text: $filter)
            List(shown, id: \.id) { command in
                let binding = preset.bindings(overrides)[command.id] ?? .unbound
                HStack {
                    Text(command.label)
                    Spacer()
                    Button {
                        editing = command
                    } label: {
                        Text(binding.display).monospacedDigit()
                    }
                    .buttonStyle(.borderless)
                    .help("Change shortcut")
                    .accessibilityLabel("Change shortcut for \(command.label), \(binding.display)")
                    if overrides[preset.rawValue]?[command.id] != nil {
                        let conflict = preset.conflict(for: preset.defaults[command.id] ?? .unbound,
                                                       command: command.id, overrides: overrides)
                        Button("Use Preset") { store(nil, for: command.id) }
                            .buttonStyle(.borderless)
                            .disabled(reason: conflict.map { id in
                                let name = choices.first(where: { $0.id == id })?.label ?? id
                                return "The preset shortcut is now assigned to \(name)."
                            })
                    }
                }
            }
            if preset.bindings(overrides)["editor.complete"] == .key(" ", .control) {
                Text("If Control–Space switches input sources, assign a different shortcut to Show Completions.")
                    .font(.caption).foregroundStyle(.secondary)
            }
        }
        .padding(18).frame(width: 580, height: 475)
        .sheet(isPresented: Binding(get: { editing != nil }, set: { if !$0 { editing = nil } })) {
            if let editing {
                MacShortcutEditor(command: editing.label, conflict: { binding in
                    preset.conflict(for: binding, command: editing.id, overrides: overrides).map { id in
                        choices.first(where: { $0.id == id })?.label ?? id
                    }
                }, save: { binding in
                    store(binding, for: editing.id)
                    self.editing = nil
                }, cancel: { self.editing = nil })
            }
        }
    }

    private func store(_ binding: MacKeyBinding?, for command: String) {
        var updated = overrides
        updated[preset.rawValue, default: [:]][command] = binding
        if let encoded = try? JSONEncoder().encode(updated) { overrideData = encoded }
    }
}

private struct MacShortcutEditor: View {
    let command: String
    var conflict: (MacKeyBinding) -> String?
    var save: (MacKeyBinding) -> Void
    var cancel: () -> Void
    @State private var strokes: [MacKeyStroke] = []
    @State private var recording = true

    var body: some View {
        let newBinding = MacKeyBinding(strokes: strokes)
        VStack(alignment: .leading, spacing: 14) {
            Text(command).font(.headline)
            Text(strokes.isEmpty ? "Press a shortcut" : newBinding.display)
                .font(.title3.monospaced())
            if recording { Text("Use a modifier or a function key.").foregroundStyle(.secondary) }
            if let conflict = conflict(newBinding) {
                Text("Already assigned to \(conflict).").foregroundStyle(Color(nsColor: .systemRed))
            }
            HStack {
                Button("Remove Shortcut") { save(.unbound) }
                Spacer()
                if !strokes.isEmpty && !recording {
                    Button("Record Again") { strokes.removeAll(); recording = true }
                    if strokes.count == 1 { Button("Add Second Key") { recording = true } }
                }
            }
            HStack {
                Spacer()
                Button("Cancel", action: cancel).keyboardShortcut(.cancelAction)
                Button("Save") { save(newBinding) }.keyboardShortcut(.defaultAction)
                    .disabled(strokes.isEmpty || recording || conflict(newBinding) != nil)
            }
        }
        .padding(20).frame(width: 490)
        .background(MacKeyEventMonitor { event in
            guard recording, event.type == .keyDown, let key = MacKeyStroke(event: event) else { return false }
            strokes.append(key)
            recording = false
            return true
        })
    }
}

#endif
</ui:copy>

## Dispatch chords from the correct source editor

Only the editor with keyboard focus may start a two-stroke sequence. The
second stroke checks the active command again and a mismatched key passes
through. Double Shift opens Search Everywhere in the same window. The scoped
event monitor also lets the Settings sheet capture a key before AppKit's
main menu consumes it.

<ui:copy id="mac-keymap-sequences">
#if os(macOS)
/// Single keystrokes use the native menu. AppKit has no menu equivalent for sequences.
struct MacWorkspaceKeySequences: View {
    var workspace: Workspace
    var commands: () -> [WorkspaceCommand]
    @AppStorage(MacKeymap.preference) private var preset: MacKeymap = .hickory
    @AppStorage(MacKeymap.overridesPreference) private var overrideData = Data()
    @State private var sequence = MacKeySequence()

    var body: some View {
        let bindings = preset.bindings(MacKeymap.overrides(from: overrideData))
        MacKeyEventMonitor { event in
            if event.type == .flagsChanged {
                let modifiers = event.modifierFlags.intersection([.shift, .command, .control, .option])
                if modifiers.isEmpty { sequence.releaseShift(); return false }
                guard [56, 60].contains(event.keyCode), modifiers == .shift else {
                    sequence.resetShift()
                    return false
                }
                guard let command = bindings.first(where: { $0.value.doubleShift })?.key,
                      sequence.shift(at: event.timestamp) else { return false }
                return run(command)
            }
            sequence.resetShift()
            if event.isARepeat { return sequence.isPending }
            if event.keyCode == 53, sequence.cancel() { return true }
            guard let stroke = MacKeyStroke(event: event),
                  workspace.currentBuffer?.hasSourceKeyboardFocus?() == true else {
                _ = sequence.cancel()
                return false
            }
            guard sequence.isPending || bindings.values.contains(where: {
                $0.strokes.count == 2 && $0.strokes.first == stroke
            }) else { return false }
            let available = Set(commands().filter { $0.reason == nil }.map(\.id))
            switch sequence.key(stroke, at: event.timestamp, bindings: bindings.filter { available.contains($0.key) }) {
            case .propagate: return false
            case .awaitingSecond: return true
            case .command(let id): return run(id)
            }
        }
        .onChange(of: preset) { _, _ in sequence = MacKeySequence() }
        .onChange(of: overrideData) { _, _ in sequence = MacKeySequence() }
        .onChange(of: workspace.currentBuffer?.id) { _, _ in sequence = MacKeySequence() }
    }

    private func run(_ id: String) -> Bool {
        guard let command = commands().first(where: { $0.id == id }), command.reason == nil else { return false }
        command.run()
        return true
    }
}

struct MacKeySequence {
    enum Result: Equatable { case propagate, awaitingSecond, command(String) }
    private var first: (key: MacKeyStroke, time: TimeInterval)?
    private var lastShift: TimeInterval?
    private var shiftDown = false
    var isPending: Bool { first != nil }

    mutating func key(_ stroke: MacKeyStroke, at time: TimeInterval, bindings: [String: MacKeyBinding]) -> Result {
        let previous = first
        first = nil
        if let previous, time >= previous.time, time - previous.time <= 1.2 {
            if let match = bindings.first(where: { $0.value.strokes == [previous.key, stroke] }) {
                return .command(match.key)
            }
            return .propagate
        }
        if bindings.values.contains(where: { $0.strokes.count == 2 && $0.strokes.first == stroke }) {
            first = (stroke, time)
            return .awaitingSecond
        }
        return .propagate
    }

    mutating func cancel() -> Bool {
        let cancelled = first != nil
        first = nil
        return cancelled
    }

    mutating func shift(at time: TimeInterval) -> Bool {
        guard !shiftDown else { return false }
        shiftDown = true
        let last = lastShift
        lastShift = time
        guard let last, time >= last, time - last <= 0.42 else { return false }
        lastShift = nil
        return true
    }

    mutating func releaseShift() { shiftDown = false }
    mutating func resetShift() { lastShift = nil }
}

private struct MacKeyEventMonitor: NSViewRepresentable {
    var handle: (NSEvent) -> Bool
    func makeNSView(context: Context) -> Monitor { Monitor(handle: handle) }
    func updateNSView(_ view: Monitor, context: Context) { view.handle = handle }

    final class Monitor: NSView {
        var handle: (NSEvent) -> Bool
        private var monitor: Any?
        init(handle: @escaping (NSEvent) -> Bool) {
            self.handle = handle
            super.init(frame: .zero)
        }
        required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            if let monitor { NSEvent.removeMonitor(monitor); self.monitor = nil }
            if window != nil {
                monitor = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .flagsChanged]) { [weak self] event in
                    guard let self, let window = self.window, event.window === window else { return event }
                    return self.handle(event) ? nil : event
                }
            }
        }
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
        deinit { if let monitor { NSEvent.removeMonitor(monitor) } }
    }
}
#endif
</ui:copy>

<ui:file path="apps/apple-simple/Sources/WorkspaceCommandButton.swift"><ui:paste select="#simple-workspace-command-button-apple"/><ui:paste select="#mac-keymap-bindings"/><ui:paste select="#mac-keymap-settings"/><ui:paste select="#mac-keymap-sequences"/></ui:file>
</ui:doc>
