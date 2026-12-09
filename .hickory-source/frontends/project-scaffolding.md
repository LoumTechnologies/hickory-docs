<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Create a project from an installed template

For maintainers adding a scaffolding tool to the macOS File menu. A provider
supplies a catalog, the fields for a template variant, and the creation
operation. The form can render those fields and ask for a destination without
knowing how the tool exposes its templates or accepts parameters.

## Give each provider the same form model

Use the template identifier, variant and category together so a short name
shared across languages or template types keeps its own form. Retain SDK
defaults as hints. Sending only deliberate selections keeps conditional
defaults and omitted parameters under the provider's control.

Creation and Git setup have separate outcomes. Check the selected parent
against the open root and Git metadata, including linked worktrees. After the
provider creates a fresh folder, recheck before initializing it. If Git fails,
return the created project with a warning so retrying the scaffold cannot
collide with the project that already exists.

<ui:copy id="scaffold-form-model">
#if os(macOS)
import Foundation

protocol ScaffoldProvider: Sendable {
    var id: String { get }
    var title: String { get }
    func templates(in parent: URL) throws -> [ScaffoldTemplate]
    func options(for template: ScaffoldTemplate, in parent: URL) throws -> [ScaffoldOption]
    func create(_ request: ScaffoldRequest) throws -> URL
}

struct ScaffoldTemplate: Hashable, Identifiable, Sendable {
    let name: String
    let identifier: String
    let variant: String?
    let category: String?

    var id: Self { self }
}

struct ScaffoldOption: Identifiable, Sendable {
    enum Kind: Sendable {
        case text, toggle, choice([String], multiple: Bool)
    }

    let id: String
    let label: String
    let help: String
    let kind: Kind
    let defaultValue: String?
    let required: Bool
}

struct ScaffoldRequest: Sendable {
    let template: ScaffoldTemplate
    let parent: URL
    let name: String
    let options: [ScaffoldOption]
    let values: [String: [String]]

    var folderName: String { name.trimmingCharacters(in: .whitespacesAndNewlines) }

    var validationError: String? {
        if folderName.isEmpty { return "Enter a name for the project folder." }
        if [".", ".."].contains(folderName) || folderName.hasPrefix("-")
            || folderName.rangeOfCharacter(from: CharacterSet(charactersIn: "/:").union(.controlCharacters)) != nil {
            return "Enter a single folder name without slashes, colons, control characters, or a leading dash."
        }
        for option in options where option.required {
            if values[option.id, default: []].allSatisfy({ $0.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }) {
                return "Enter a value for \(option.label)."
            }
        }
        return nil
    }
}

struct LocalScaffoldResult: Sendable {
    let folder: URL
    var warning: String? = nil
}

func localScaffoldContains(_ folder: URL, in root: URL?) -> Bool {
    guard let root else { return false }
    let path = folder.resolvingSymlinksInPath().standardizedFileURL.pathComponents
    return path.starts(with: root.resolvingSymlinksInPath().standardizedFileURL.pathComponents)
}

enum LocalScaffoldGit {
    static func available(at parent: URL, workspaceRoot: URL?) -> Bool {
        let parent = parent.resolvingSymlinksInPath().standardizedFileURL
        guard !localScaffoldContains(parent, in: workspaceRoot) else { return false }
        return !hasRepository(at: parent)
    }

    private static func hasRepository(at folder: URL) -> Bool {
        var location = folder
        let files = FileManager.default
        while true {
            // A linked worktree has a .git file. Treat any marker as occupied.
            if (try? files.attributesOfItem(atPath: location.appendingPathComponent(".git").path)) != nil {
                return true
            }
            // Foundation can append ".." when deleting a bridged root URL.
            guard location.path != "/" else { return false }
            location.deleteLastPathComponent()
        }
    }

    static func initialize(_ folder: URL, workspaceRoot: URL?) throws {
        // Resolve again after the provider has written the folder.
        guard available(at: folder, workspaceRoot: workspaceRoot) else { return }
        let process = Process()
        let output = Pipe()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/git")
        process.currentDirectoryURL = folder
        process.arguments = ["init"]
        process.environment = ProcessInfo.processInfo.environment.filter { !$0.key.hasPrefix("GIT_") }
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = output
        process.standardError = output
        try process.run()
        let detail = String(decoding: output.fileHandleForReading.readDataToEndOfFile(), as: UTF8.self)
        process.waitUntilExit()
        guard process.terminationStatus == 0 else {
            throw ScaffoldFailure(message: detail.trimmingCharacters(in: .whitespacesAndNewlines))
        }
    }
}

struct ScaffoldFailure: LocalizedError {
    let message: String
    var errorDescription: String? { message }
}
</ui:copy>

## Run the installed .NET CLI where the project will live

The destination's parent determines SDK selection through `global.json`. Use
that location for discovery and help, and start creation inside the new folder.
Graphical launches often inherit a short PATH, so also look in common Microsoft
installer, Homebrew and user installation locations. Use the SDK's English
output for parsing while retaining its diagnostic text for the user.

<ui:copy id="scaffold-dotnet-process">

struct DotnetScaffoldProvider: ScaffoldProvider {
    let id = "dotnet"
    let title = ".NET Project…"
    var environment = ProcessInfo.processInfo.environment

    func templates(in parent: URL) throws -> [ScaffoldTemplate] {
        let output = try run(["new", "list", "--columns", "language", "type"], in: parent)
        return try catalog(from: output)
    }

    func options(for template: ScaffoldTemplate, in parent: URL) throws -> [ScaffoldOption] {
        let output = try run(command(for: template) + ["--help"], in: parent)
        return try fields(from: output)
    }

    private func command(for template: ScaffoldTemplate) -> [String] {
        var arguments = ["new", template.identifier]
        if let variant = template.variant { arguments += ["--language", variant] }
        if let category = template.category { arguments += ["--type", category] }
        return arguments
    }

    @discardableResult
    func run(_ arguments: [String], in directory: URL) throws -> String {
        let home = FileManager.default.homeDirectoryForCurrentUser.path
        let path = (environment["PATH"] ?? "").split(separator: ":").map(String.init)
            + ["/usr/local/share/dotnet", "/opt/homebrew/bin", "/usr/local/bin", "\(home)/.dotnet", "/usr/bin", "/bin"]
        guard let executable = path.lazy.filter({ $0.hasPrefix("/") })
            .map({ URL(fileURLWithPath: $0, isDirectory: true).appendingPathComponent("dotnet") })
            .first(where: { FileManager.default.isExecutableFile(atPath: $0.path) }) else {
            throw ScaffoldFailure(message: "Install a .NET SDK to use .NET templates. Hickory could not find the dotnet executable.")
        }

        let process = Process()
        let output = Pipe()
        var childEnvironment = environment
        childEnvironment["PATH"] = path.joined(separator: ":")
        childEnvironment["DOTNET_CLI_UI_LANGUAGE"] = "en-US"
        childEnvironment["DOTNET_CLI_TELEMETRY_OPTOUT"] = "1"
        childEnvironment["DOTNET_GENERATE_ASPNET_CERTIFICATE"] = "false"
        childEnvironment["DOTNET_NOLOGO"] = "1"
        process.environment = childEnvironment
        process.executableURL = executable
        process.currentDirectoryURL = directory
        process.arguments = arguments
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = output
        process.standardError = output
        try process.run()
        // Drain before waiting so a full pipe can't block the child process.
        let bytes = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        let result = String(decoding: bytes, as: UTF8.self)
        guard process.terminationStatus == 0 else {
            let detail = result.trimmingCharacters(in: .whitespacesAndNewlines).suffix(6000)
            throw ScaffoldFailure(message: ".NET exited with code \(process.terminationStatus).\n\(detail)")
        }
        return result
    }
</ui:copy>

## Derive the form from the catalog and help

The CLI aligns catalog columns with a dashed separator. Slice at the column
starts so empty language or type cells retain their meaning. Read each selected
variant's template options separately. Their help distinguishes booleans,
choices, repeated choices and free-form fields. Keep other help alongside the
field, including conditional requirements, which the SDK evaluates.

<ui:copy id="scaffold-dotnet-metadata">

    private func catalog(from output: String) throws -> [ScaffoldTemplate] {
        var columns: [Int] = []
        var templates: [ScaffoldTemplate] = []
        // The CLI also has subcommands in this position. Use a template alias
        // that cannot be interpreted as one of those commands.
        let subcommands: Set<String> = ["create", "details", "install", "list", "search", "uninstall", "update"]
        for line in output.components(separatedBy: .newlines) {
            let row = line as NSString
            if line.range(of: #"^-+(  -+){3}\s*$"#, options: .regularExpression) != nil {
                let runs = try NSRegularExpression(pattern: "-+").matches(in: line, range: NSRange(location: 0, length: row.length))
                columns = runs.map(\.range.location) + [Int.max]
                continue
            }
            guard columns.count == 5, !line.trimmingCharacters(in: .whitespaces).isEmpty else { continue }
            let cells = zip(columns, columns.dropFirst()).map { start, end in
                let low = min(start, row.length)
                return row.substring(with: NSRange(location: low, length: min(end, row.length) - low))
                    .trimmingCharacters(in: .whitespaces)
            }
            guard let alias = cells[1].split(separator: ",").map({ $0.trimmingCharacters(in: .whitespaces) })
                .first(where: {
                    !$0.hasSuffix("...") && !subcommands.contains($0.lowercased())
                        && $0.range(of: #"^[\p{L}\p{N}_.][\p{L}\p{N}_.-]*$"#, options: .regularExpression) != nil
                }) else { continue }
            let variants = cells[2].split(separator: ",").map { $0.trimmingCharacters(in: CharacterSet(charactersIn: " []")) }
            for language in variants.isEmpty ? [nil] : variants.map(Optional.some) {
                templates.append(ScaffoldTemplate(
                    name: cells[0], identifier: alias, variant: language,
                    category: cells[3].isEmpty ? nil : cells[3]
                ))
            }
        }
        guard !columns.isEmpty else {
            throw ScaffoldFailure(message: "Hickory could not read the installed .NET template list. Check the SDK selected for this folder with dotnet --version.")
        }
        var seen: Set<ScaffoldTemplate> = []
        return templates.filter { seen.insert($0).inserted }
    }

    private func fields(from output: String) throws -> [ScaffoldOption] {
        let lines = output.components(separatedBy: .newlines)
        guard let heading = lines.firstIndex(where: { $0.trimmingCharacters(in: .whitespaces) == "Template options:" }) else {
            throw ScaffoldFailure(message: "The SDK did not return options for this template and language.\n\(output.suffix(1600))")
        }
        var fields: [ScaffoldOption] = []
        let flag = try NSRegularExpression(pattern: #"^  (?:-[^ ,]+, )?(--[\p{L}\p{N}][\p{L}\p{N}_-]*)"#)
        var block: [String] = []
        var option: String?
        for line in lines.dropFirst(heading + 1) + [""] {
            let row = line as NSString
            let match = flag.firstMatch(in: line, range: NSRange(location: 0, length: row.length))
            if match != nil || line.trimmingCharacters(in: .whitespaces).isEmpty {
                if let option { fields.append(field(option, from: block)) }
                block = []
                option = match.map { row.substring(with: $0.range(at: 1)) }
                if match == nil { break }
            }
            if option != nil { block.append(line) }
        }
        return fields
    }

    private func field(_ flag: String, from lines: [String]) -> ScaffoldOption {
        var kind = ""
        var choices: [String] = []
        var help: [String] = []
        var defaultValue: String?
        var required = false
        var multiple = false
        var readingChoices = false
        var readingDefault = false
        var choiceIndent: Int?
        for (index, raw) in lines.enumerated() {
            var line = raw.trimmingCharacters(in: .whitespaces)
            var indent = raw.prefix(while: { $0 == " " }).count
            if index == 0 || line.hasPrefix("<") {
                // Help can start on the flag line or after a wrapped value placeholder.
                guard let gap = line.range(of: "  ") else { continue }
                indent += line.distance(from: line.startIndex, to: gap.lowerBound)
                let rest = line[gap.lowerBound...]
                indent += rest.prefix(while: { $0 == " " }).count
                line = rest.trimmingCharacters(in: .whitespaces)
            }
            if line.hasPrefix("Type:") {
                kind = line.dropFirst("Type:".count).trimmingCharacters(in: .whitespaces)
                readingChoices = kind == "choice"
                readingDefault = false
                choiceIndent = indent + 2
            } else if line.hasPrefix("Default:") {
                defaultValue = line.dropFirst("Default:".count).trimmingCharacters(in: .whitespaces)
                readingChoices = false
                readingDefault = true
            } else if line.hasPrefix("Required:") {
                required = line.dropFirst("Required:".count)
                    .trimmingCharacters(in: CharacterSet(charactersIn: " *")).lowercased() == "true"
                readingChoices = false
                readingDefault = false
            } else if line.hasPrefix("Multiple values are allowed:") {
                multiple = line.lowercased().hasSuffix("true")
                readingChoices = false
                readingDefault = false
            } else if readingChoices {
                if indent == choiceIndent {
                    let value = line.components(separatedBy: "  ")[0]
                    if !value.isEmpty { choices.append(value) }
                }
            } else if readingDefault {
                defaultValue = [defaultValue ?? "", line].filter { !$0.isEmpty }.joined(separator: " ")
            } else {
                help.append(line)
            }
        }
        let label = String(flag.dropFirst(2))
        let control: ScaffoldOption.Kind = switch kind {
        case "bool": .toggle
        case "choice" where !choices.isEmpty: .choice(choices, multiple: multiple)
        default: .text
        }
        return ScaffoldOption(
            id: flag, label: label, help: help.joined(separator: " "), kind: control,
            defaultValue: defaultValue, required: required
        )
    }
</ui:copy>

## Reserve the destination before running the template

The form's validation catches empty required fields and names that could escape
the chosen parent. Creation reserves a fresh directory in one operation. Run
the template inside that directory and pass the destination explicitly. Pass
each value as part of its option argument so a text value like `--force` stays
literal. The template engine checks constraints and runs its usual post-actions.
If execution fails after the directory is reserved, keep its contents and
report the path so the user can inspect the result.

<ui:copy id="scaffold-dotnet-create">

    func create(_ request: ScaffoldRequest) throws -> URL {
        if let problem = request.validationError { throw ScaffoldFailure(message: problem) }
        let folder = request.parent.appendingPathComponent(request.folderName, isDirectory: true)
        let arguments = command(for: request.template)
            + ["--name", request.folderName, "--output", folder.path, "--no-update-check"]
            + request.options.flatMap { option in
                request.values[option.id, default: []].filter { !$0.isEmpty }.map { "\(option.id)=\($0)" }
            }
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        } catch {
            throw ScaffoldFailure(message: "Could not create \(folder.path). Choose an unused name in a writable folder.\n\(error.localizedDescription)")
        }
        do {
            try run(arguments, in: folder)
        } catch {
            throw ScaffoldFailure(message: "\(error.localizedDescription)\nProject folder: \(folder.path)")
        }
        return folder
    }
}
#endif
</ui:copy>

## Exercise discovery and creation together

Install an isolated fixture through the real CLI. The field and output assertions
verify that required text, a default-true toggle and a repeated choice come from
that install. Run a built-in console template as well to check language and
framework fields distributed by the SDK. Then try the same destination again
and verify the original contents are intact.

<ui:copy id="scaffold-dotnet-witness">
#if os(macOS)
import Foundation
import XCTest
@testable import HickorySimple

final class DotnetScaffoldTests: XCTestCase {
    // An open root and a linked worktree each suppress a new repository.
    // A free destination initializes the project only, even with a writable parent.
    func testGitInitializationUsesOnlyAnEligibleProjectFolder() throws {
        let files = FileManager.default
        let parent = files.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        let project = parent.appendingPathComponent("Project", isDirectory: true)
        try files.createDirectory(at: project, withIntermediateDirectories: true)
        defer { try? files.removeItem(at: parent) }

        XCTAssertFalse(LocalScaffoldGit.available(at: parent, workspaceRoot: parent))
        XCTAssertTrue(LocalScaffoldGit.available(at: parent, workspaceRoot: nil))
        try LocalScaffoldGit.initialize(project, workspaceRoot: nil)
        XCTAssertTrue(files.fileExists(atPath: project.appendingPathComponent(".git").path))
        XCTAssertFalse(files.fileExists(atPath: parent.appendingPathComponent(".git").path))

        let nested = project.appendingPathComponent("Nested", isDirectory: true)
        try files.createDirectory(at: nested, withIntermediateDirectories: false)
        try LocalScaffoldGit.initialize(nested, workspaceRoot: nil)
        XCTAssertFalse(files.fileExists(atPath: nested.appendingPathComponent(".git").path))

        let linked = parent.appendingPathComponent("Linked", isDirectory: true)
        try files.createDirectory(at: linked, withIntermediateDirectories: false)
        try "gitdir: somewhere".write(to: linked.appendingPathComponent(".git"), atomically: true, encoding: .utf8)
        XCTAssertFalse(LocalScaffoldGit.available(at: linked, workspaceRoot: nil))
    }

    func testInstalledTemplatesGenerateProjectsWithoutReplacingExistingFiles() throws {
        let files = FileManager.default
        let parent = files.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        let config = parent.appendingPathComponent("fixture/.template.config", isDirectory: true)
        try files.createDirectory(at: config, withIntermediateDirectories: true)
        defer { try? files.removeItem(at: parent) }

        var provider = DotnetScaffoldProvider()
        provider.environment["DOTNET_CLI_HOME"] = parent.appendingPathComponent("cli").path
        do {
            try provider.run(["--version"], in: parent)
        } catch let error as ScaffoldFailure where error.message.contains("could not find the dotnet executable") {
            throw XCTSkip(error.message)
        }

        try """
        {
          "identity": "Hickory.Scaffold.Tests",
          "name": "Hickory Template Fixture",
          "shortName": "hickory-fixture",
          "sourceName": "Seed",
          "tags": { "type": "project", "language": "C#" },
          "symbols": {
            "title": { "type": "parameter", "datatype": "text", "isRequired": true, "replaces": "TITLE" },
            "debugMode": { "type": "parameter", "datatype": "bool", "defaultValue": "true", "replaces": "MODE" },
            "flavor": {
              "type": "parameter", "datatype": "choice", "defaultValue": "one",
              "allowMultipleValues": true, "replaces": "FLAVOR",
              "choices": [{ "choice": "one" }, { "choice": "two" }]
            }
          }
        }
        """.write(to: config.appendingPathComponent("template.json"), atomically: true, encoding: .utf8)
        try "TITLE MODE FLAVOR".write(
            to: config.deletingLastPathComponent().appendingPathComponent("Seed.txt"), atomically: true, encoding: .utf8
        )
        try provider.run(["new", "install", config.deletingLastPathComponent().path], in: parent)

        let templates = try provider.templates(in: parent)
        let fixture = try XCTUnwrap(templates.first { $0.identifier == "hickory-fixture" && $0.variant == "C#" })
        let options = try provider.options(for: fixture, in: parent)
        XCTAssertEqual(options.first { $0.id == "--title" }?.required, true)
        XCTAssertEqual(options.first { $0.id == "--debugMode" }?.defaultValue, "true")
        let flavor = try XCTUnwrap(options.first { $0.id == "--flavor" })
        guard case .choice(let choices, let multiple) = flavor.kind else { return XCTFail("Expected a choice field.") }
        XCTAssertEqual(choices, ["one", "two"])
        XCTAssertTrue(multiple)
        XCTAssertThrowsError(try provider.create(ScaffoldRequest(
            template: fixture, parent: parent, name: "Missing", options: options, values: [:]
        )))
        XCTAssertFalse(files.fileExists(atPath: parent.appendingPathComponent("Missing").path))

        let request = ScaffoldRequest(template: fixture, parent: parent, name: "Custom Project", options: options, values: [
            "--title": ["--force"], "--debugMode": ["false"], "--flavor": ["one", "two"]
        ])
        let destination = try provider.create(request)
        let generated = destination.appendingPathComponent("Custom Project.txt")
        XCTAssertEqual(try String(contentsOf: generated, encoding: .utf8), "--force False one|two")
        try "Existing work".write(to: generated, atomically: true, encoding: .utf8)
        XCTAssertThrowsError(try provider.create(request))
        XCTAssertEqual(try String(contentsOf: generated, encoding: .utf8), "Existing work")

        let console = try XCTUnwrap(templates.first { $0.identifier == "console" && $0.variant == "C#" })
        let consoleOptions = try provider.options(for: console, in: parent)
        let framework = try XCTUnwrap(consoleOptions.first { $0.id == "--framework" })
        guard case .choice(let frameworks, _) = framework.kind else { return XCTFail("Expected SDK frameworks.") }
        let selectedFramework = try XCTUnwrap(frameworks.last)
        let demo = try provider.create(ScaffoldRequest(
            template: console, parent: parent, name: "Demo", options: consoleOptions,
            values: ["--framework": [selectedFramework], "--use-program-main": ["true"], "--no-restore": ["true"]]
        ))
        XCTAssertTrue(try String(contentsOf: demo.appendingPathComponent("Demo.csproj"), encoding: .utf8)
            .contains("<TargetFramework>\(selectedFramework)</TargetFramework>"))
        XCTAssertTrue(try String(contentsOf: demo.appendingPathComponent("Program.cs"), encoding: .utf8).contains("static void Main"))
    }
}
#endif
</ui:copy>

<ui:file path="apps/apple-simple/Sources/ProjectScaffolding.swift"><ui:paste select="#scaffold-form-model" /><ui:paste select="#scaffold-dotnet-process" /><ui:paste select="#scaffold-dotnet-metadata" /><ui:paste select="#scaffold-dotnet-create" /></ui:file>
<ui:file path="apps/apple-simple/Tests/DotnetScaffoldTests.swift"><ui:paste select="#scaffold-dotnet-witness" /></ui:file>

## Render the provider form in the originating window

The local provider starts in the folder captured from the focused workspace,
or Home when no local folder is open. The form owns later destination changes
so the selected folder also governs template discovery and SDK selection.
Bind an option list
to the template and catalog revision that produced it so a form from an earlier
folder cannot be submitted.

<ui:copy id="scaffold-view-state">
#if os(macOS)
import SwiftUI
import UniformTypeIdentifiers

struct ScaffoldProjectView: View {
    let provider: any ScaffoldProvider
    let workspaceRoot: URL?
    var finish: (LocalScaffoldResult?) -> Void

    @State private var parent: URL
    @State private var choosingFolder = false
    @State private var gitEligible = false
    @State private var initializeGit = false
    @State private var revision = UUID()
    @State private var templates: [ScaffoldTemplate]?
    @State private var catalogError: String?
    @State private var query = ""
    @State private var selection: ScaffoldTemplate?
    @State private var form: (context: TemplateContext, options: [ScaffoldOption])?
    @State private var optionsError: String?
    @State private var values: [String: [String]] = [:]
    @State private var name = ""
    @State private var creating = false
    @State private var creationError: String?

    init(provider: any ScaffoldProvider, initialParent: URL?, workspaceRoot: URL?,
         finish: @escaping (LocalScaffoldResult?) -> Void) {
        self.provider = provider
        self.workspaceRoot = workspaceRoot
        self.finish = finish
        _parent = State(initialValue: initialParent ?? FileManager.default.homeDirectoryForCurrentUser)
    }

    private struct TemplateContext: Equatable, Sendable {
        let template: ScaffoldTemplate
        let parent: URL
        let revision: UUID
    }

    private var context: TemplateContext? {
        selection.map { TemplateContext(template: $0, parent: parent, revision: revision) }
    }

    private var request: ScaffoldRequest? {
        guard let form, form.context == context else { return nil }
        return ScaffoldRequest(template: form.context.template, parent: parent, name: name, options: form.options, values: values)
    }

</ui:copy>

Use a searchable catalog and a standard form inside the project window. Choose
controls from the provider's field kinds, surface defaults beside the input,
and keep ordinary editor commands and drafts in their original workspace.

<ui:copy id="scaffold-view-controls">
    var body: some View {
        VStack(spacing: 0) {
            HSplitView {
                catalog
                    .frame(minWidth: 210, idealWidth: 260)
                settings
                    .frame(minWidth: 350)
            }
            .disabled(creating)
            Divider()
            HStack {
                if creating { ProgressView("Creating project…").controlSize(.small) }
                Spacer()
                Button("Cancel", role: .cancel) { finish(nil) }
                    .keyboardShortcut(.cancelAction)
                    .disabled(creating)
                Button("Create", action: create)
                    .keyboardShortcut(.defaultAction)
                    .disabled(creating || request == nil || request?.validationError != nil)
            }
            .padding()
        }
        .frame(minWidth: 620, minHeight: 450)
        .fileImporter(isPresented: $choosingFolder, allowedContentTypes: [.folder]) { result in
            switch result {
            case .success(let folder):
                guard folder != parent else { return }
                gitEligible = false
                initializeGit = false
                parent = folder
                reloadCatalog()
            case .failure(let error):
                creationError = error.localizedDescription
            }
        }
        .interactiveDismissDisabled(creating)
        .task(id: parent) {
            let folder = parent, root = workspaceRoot
            let allowed = await Task.detached { LocalScaffoldGit.available(at: folder, workspaceRoot: root) }.value
            if !Task.isCancelled, parent == folder { gitEligible = allowed }
        }
        .task(id: revision) { await loadCatalog(in: parent, revision: revision) }
        .task(id: context) { await loadOptions(context) }
    }

    private var catalog: some View {
        VStack(alignment: .leading, spacing: 8) {
            TextField("Search templates", text: $query)
                .textFieldStyle(.roundedBorder)
                .padding([.horizontal, .top])
            if let templates {
                let visible = templates.filter { template in
                    query.isEmpty || [template.name, template.identifier, template.variant ?? "", template.category ?? ""]
                        .contains { $0.localizedCaseInsensitiveContains(query) }
                }
                if visible.isEmpty {
                    VStack(alignment: .leading, spacing: 8) {
                        Text(templates.isEmpty ? "No installed templates are available for this location." : "No templates match your search.")
                        if templates.isEmpty { Button("Reload Templates", action: reloadCatalog) }
                    }
                    .padding()
                } else {
                    List(visible, selection: Binding(get: { selection }, set: select)) { template in
                        HStack {
                            Text(template.name)
                            Spacer()
                            if let variant = template.variant {
                                Text(variant).foregroundStyle(.secondary)
                            }
                        }
                        .tag(template)
                        .help(template.identifier)
                    }
                }
            } else if let catalogError {
                ScrollView {
                    VStack(alignment: .leading, spacing: 8) {
                        Text(catalogError).textSelection(.enabled)
                        Button("Retry", action: reloadCatalog)
                    }
                    .padding()
                }
            } else {
                ProgressView("Loading templates…").padding()
            }
            Spacer(minLength: 0)
        }
    }

    private var settings: some View {
        Form {
            Section("Destination") {
                TextField("Name", text: $name)
                LabeledContent("Location") {
                    HStack {
                        Text(parent.path).lineLimit(1).truncationMode(.middle)
                            .help(parent.path)
                        Button("Choose…") { choosingFolder = true }
                    }
                }
            }
            if gitEligible {
                Toggle("Initialize a Git repository", isOn: $initializeGit).toggleStyle(.checkbox)
            }
            Section("Template Options") {
                if let request {
                    if request.options.isEmpty { Text("This template has no additional options.").foregroundStyle(.secondary) }
                    ForEach(request.options) { option in optionControl(option) }
                } else if let optionsError {
                    Text(optionsError).textSelection(.enabled)
                    Button("Reload Templates", action: reloadCatalog)
                } else if selection != nil {
                    ProgressView("Loading options…")
                } else {
                    Text("Select a template.").foregroundStyle(.secondary)
                }
            }
            if let creationError {
                Section {
                    Text(creationError).foregroundStyle(.red).textSelection(.enabled)
                }
            } else if let problem = request?.validationError, !name.isEmpty {
                Text(problem).foregroundStyle(.secondary)
            }
        }
        .formStyle(.grouped)
    }

    @ViewBuilder
    private func optionControl(_ option: ScaffoldOption) -> some View {
        let label = option.required ? "\(option.label) (required)" : option.label
        let value = Binding(get: { values[option.id]?.first ?? "" }, set: { values[option.id] = [$0] })
        let defaultLabel = option.defaultValue.flatMap { $0.isEmpty ? nil : "Template default (\($0))" } ?? "Template default"
        VStack(alignment: .leading, spacing: 4) {
            switch option.kind {
            case .text:
                LabeledContent(label) {
                    TextField(label, text: value, prompt: option.defaultValue.map { Text($0) })
                        .labelsHidden()
                }
            case .toggle:
                if let fallback = option.defaultValue.flatMap({ Bool($0.lowercased()) }), !option.required {
                    Toggle(label, isOn: Binding(
                        get: { Bool(value.wrappedValue) ?? fallback },
                        set: { value.wrappedValue = $0 == fallback ? "" : String($0) }
                    ))
                } else {
                    Picker(label, selection: value) {
                        Text(defaultLabel).tag("")
                        Text("Yes").tag("true")
                        Text("No").tag("false")
                    }
                }
            case .choice(let choices, multiple: false):
                Picker(label, selection: value) {
                    Text(defaultLabel).tag("")
                    ForEach(choices, id: \.self) { Text($0).tag($0) }
                }
            case .choice(let choices, multiple: true):
                Text(label)
                ForEach(choices, id: \.self) { choice in
                    Toggle(choice, isOn: Binding(
                        get: { values[option.id, default: []].contains(choice) },
                        set: { enabled in
                            var selected = Set(values[option.id, default: []])
                            if enabled { selected.insert(choice) } else { selected.remove(choice) }
                            values[option.id] = choices.filter { selected.contains($0) }
                        }
                    ))
                }
                if values[option.id, default: []].isEmpty, option.defaultValue != nil {
                    Text(defaultLabel).foregroundStyle(.secondary)
                }
            }
            if !option.help.isEmpty {
                Text(option.help).font(.caption).foregroundStyle(.secondary)
            }
        }
    }

</ui:copy>

Changing the location starts a fresh catalog read because it can select a
different SDK. Changing template clears its parameter values. Run discovery and
creation off the main thread and check the selection again before installing a
reply. One explicit Create submits the current form.

<ui:copy id="scaffold-view-actions">
    private func select(_ template: ScaffoldTemplate?) {
        guard selection != template else { return }
        selection = template
        form = nil
        optionsError = nil
        creationError = nil
        values = [:]
    }

    private func reloadCatalog() {
        select(nil)
        templates = nil
        catalogError = nil
        creationError = nil
        revision = UUID()
    }

    private func loadCatalog(in folder: URL, revision requested: UUID) async {
        let provider = provider
        let load = Task.detached(priority: .userInitiated) { try provider.templates(in: folder) }
        let result = await load.result
        guard !Task.isCancelled, revision == requested, parent == folder else { return }
        switch result {
        case .success(let found): templates = found
        case .failure(let error): catalogError = error.localizedDescription
        }
    }

    private func loadOptions(_ requested: TemplateContext?) async {
        guard let requested else { return }
        let provider = provider
        let load = Task.detached(priority: .userInitiated) {
            try provider.options(for: requested.template, in: requested.parent)
        }
        let result = await load.result
        guard !Task.isCancelled, context == requested else { return }
        switch result {
        case .success(let options): form = (requested, options)
        case .failure(let error): optionsError = error.localizedDescription
        }
    }

    private func create() {
        guard let request, request.validationError == nil, !creating else { return }
        creating = true
        creationError = nil
        let provider = provider, root = workspaceRoot, initialize = gitEligible && initializeGit
        Task {
            defer { creating = false }
            let operation = Task.detached(priority: .userInitiated) {
                let folder = try provider.create(request)
                var result = LocalScaffoldResult(folder: folder)
                if initialize {
                    do { try LocalScaffoldGit.initialize(folder, workspaceRoot: root) }
                    catch { result.warning = "Git could not be initialized in \(folder.path). \(error.localizedDescription)" }
                }
                return result
            }
            switch await operation.result {
            case .success(let result): finish(result)
            case .failure(let error): creationError = error.localizedDescription
            }
        }
    }
}
#endif
</ui:copy>

## Preview a scaffold from the connected workspace

The File menu uses the server's provider catalogue on macOS and iOS. The
catalogue resolves the open Files folder on the connected host and provides
the initial parent. A form edit retires its preview. The checkbox approves
Git initialization at the parent shown in that preview. Editing the parent
clears its approval. Create sends the reviewed parameters and opens the
resulting Terminal session.
A committed result refreshes Files only while its originating workspace
remains current.

<ui:copy id="apple-workspace-provider-project-view">
import SwiftUI

private struct NativeScaffoldCatalog: Decodable {
    struct Toolchain: Decodable, Identifiable {
        let id: String
        let label: String
    }

    struct Template: Decodable, Identifiable {
        let short_names: [String]
        let name: String
        let languages: [String]
        let default_language: String?
        var id: String { short_names.first ?? "" }
        var initialLanguage: String { default_language ?? languages.first ?? "" }
    }

    let kind: String
    let toolchains: [Toolchain]
    let image: String
    let location: String
    let name_label: String?
    let separate_output: Bool?
    let templates: [Template]
}

private struct NativeScaffoldDetail: Decodable {
    struct Option: Decodable, Identifiable {
        struct Choice: Decodable {
            let value: String
        }

        let flag: String
        let kind: String
        let choices: [Choice]
        let `default`: String?
        let description: String
        let enabled_if: String?
        var id: String { flag }
    }

    let options: [Option]
}

private struct NativeScaffoldPreview: Decodable {
    let output: String
    let folder: String?
    let repository: String?
    let needs_repository: String?
    let problem: String?
    let command: String
    let message: String
}

private struct NativeScaffoldStarted: Decodable {
    let session: TerminalOpened
}

private struct NativeScaffoldResult: Decodable {
    let state: String
}

@MainActor struct ProviderProjectView: View {
    private struct Selection: Equatable {
        let toolchain: String
        let template: String
        let language: String
    }

    private struct Approval {
        let report: NativeScaffoldPreview
        let body: [String: Any]
    }

    let workspace: Workspace
    let engine: Engine
    let identity: String
    let epoch: UUID
    let openFolder: String
    @State private var tool = ""
    @State private var catalog: NativeScaffoldCatalog?
    @State private var template = ""
    @State private var language = ""
    @State private var detail: NativeScaffoldDetail?
    @State private var name = ""
    @State private var folder = ""
    @State private var location = ""
    @State private var values: [String: String] = [:]
    @State private var initialize = false
    @State private var approval: Approval?
    @State private var busy = false
    @State private var failure: String?

    private var current: Bool {
        !Task.isCancelled && workspace.showProviderProject && workspace.engine?.session === engine.session
            && workspace.sourceWorkspaceID == identity && workspace.sourceNavigationEpoch == epoch
            && !workspace.windowConnectionLost
    }

    private var selection: Selection? {
        guard let catalog, !template.isEmpty else { return nil }
        return Selection(toolchain: catalog.kind, template: template, language: language)
    }

    private var selected: NativeScaffoldCatalog.Template? { catalog?.templates.first { $0.id == template } }

    private var output: String {
        (catalog?.separate_output == true ? folder : name).trimmingCharacters(in: .whitespacesAndNewlines)
    }

    private var canCreate: Bool {
        approval.map { $0.report.repository != nil || ($0.report.needs_repository != nil && initialize) } ?? false
    }

    private var canSubmit: Bool {
        !busy && detail != nil && !output.isEmpty && !name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
            && !location.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
            && (approval == nil || canCreate)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("New Project").font(.headline)
            if let failure { Text(failure).font(.caption) }
            if let catalog {
                form(catalog).disabled(busy)
            } else if failure == nil {
                ProgressView("Reading project templates…")
            }
            HStack {
                Button("Cancel", role: .cancel) {
                    workspace.showProviderProject = false
                    workspace.currentBuffer?.focusSource?()
                }.disabled(busy)
                Spacer()
                Button(canCreate ? "Create and commit" : "Preview project") {
                    Task { await submit() }
                }.disabled(!canSubmit)
            }
        }
        .padding()
        .frame(idealWidth: 490, minHeight: 260, idealHeight: 520)
        .interactiveDismissDisabled(busy)
        .task(id: tool) { await loadCatalog() }
        .task(id: selection) { if let selection { await loadOptions(selection) } }
    }

    private func editValue<T>(_ binding: Binding<T>) -> Binding<T> {
        Binding(get: { binding.wrappedValue }, set: {
            approval = nil
            failure = nil
            binding.wrappedValue = $0
        })
    }

    private func form(_ catalog: NativeScaffoldCatalog) -> some View {
        Form {
            if catalog.toolchains.count > 1 {
                Picker("Toolchain", selection: Binding(get: { catalog.kind }, set: { next in
                    guard next != catalog.kind else { return }
                    approval = nil
                    detail = nil
                    self.catalog = nil
                    tool = next
                })) {
                    ForEach(catalog.toolchains) { Text($0.label).tag($0.id) }
                }
            }
            Picker("Template", selection: Binding(get: { template }, set: { next in
                guard next != template else { return }
                approval = nil
                detail = nil
                template = next
                language = catalog.templates.first { $0.id == next }?.initialLanguage ?? ""
            })) {
                ForEach(catalog.templates.filter { !$0.id.isEmpty }) { Text($0.name).tag($0.id) }
            }
            if let selected, !selected.languages.isEmpty {
                Picker("Language", selection: Binding(get: { language }, set: { next in
                    guard language != next else { return }
                    approval = nil
                    detail = nil
                    language = next
                })) {
                    ForEach(selected.languages, id: \.self) { Text($0).tag($0) }
                }
            }
            TextField(catalog.name_label ?? "Project name", text: editValue($name)).autocorrectionDisabled()
            if catalog.separate_output == true {
                TextField("Project folder", text: editValue($folder)).autocorrectionDisabled()
            }
            TextField("Parent folder", text: Binding(get: { location }, set: {
                initialize = false
                editValue($location).wrappedValue = $0
            })).autocorrectionDisabled()
            if let detail, !detail.options.isEmpty {
                DisclosureGroup("Template options") {
                    ForEach(detail.options) { optionField($0, toolchain: catalog.kind) }
                }
            } else if detail == nil && failure == nil {
                ProgressView("Reading template options…")
            }
            if approval?.report.needs_repository != nil {
                Toggle("Initialize a Git repository in the parent folder", isOn: $initialize)
            }
            if let report = approval?.report {
                Section("Project creation preview") {
                    if let problem = report.problem { Text(problem).font(.caption) }
                    Text(report.folder ?? report.output)
                    Text(report.command).font(.system(.caption, design: .monospaced)).textSelection(.enabled)
                    DisclosureGroup("Commit message") { Text(report.message).textSelection(.enabled) }
                }
            }
        }.formStyle(.grouped)
    }

    @ViewBuilder private func optionField(_ option: NativeScaffoldDetail.Option, toolchain: String) -> some View {
        let value = editValue(Binding(
            get: { values[option.flag] ?? "" },
            set: { values[option.flag] = $0 }
        ))
        let defaultLabel = option.default.map { "Default (\($0))" } ?? "Default"
        if option.kind == "bool" || option.kind == "choice" {
            let choices = option.kind == "choice" ? option.choices.map(\.value)
                : toolchain == "dotnet" ? ["true", "false"] : ["true"]
            Picker(option.flag, selection: value) {
                Text(defaultLabel).tag("")
                ForEach(choices, id: \.self) { Text($0).tag($0) }
            }.help(option.description)
        } else {
            TextField(option.flag, text: value, prompt: Text(defaultLabel)).help(option.description)
        }
        if let condition = option.enabled_if {
            Text(condition).font(.caption).foregroundStyle(.secondary)
        }
    }

    private func loadCatalog() async {
        catalog = nil
        detail = nil
        failure = nil
        let query = tool.isEmpty ? URLQueryItem(name: "auto", value: "true")
            : URLQueryItem(name: "toolchain", value: tool)
        do {
            let folder = URLQueryItem(name: "folder", value: openFolder)
            let result: NativeScaffoldCatalog = try await engine.request("GET", "/api/scaffold/templates", query: [query, folder])
            guard current else { return }
            let first = result.templates.first { !$0.id.isEmpty }
            template = first?.id ?? ""
            language = first?.initialLanguage ?? ""
            if location.isEmpty { location = result.location }
            catalog = result
        } catch {
            if current { failure = error.localizedDescription }
        }
    }

    private func loadOptions(_ choice: Selection) async {
        detail = nil
        values = [:]
        failure = nil
        do {
            let result: NativeScaffoldDetail = try await engine.request("GET", "/api/scaffold/options", query: [
                URLQueryItem(name: "template", value: choice.template),
                URLQueryItem(name: "language", value: choice.language),
                URLQueryItem(name: "toolchain", value: choice.toolchain)
            ])
            if current && selection == choice { detail = result }
        } catch {
            if current && selection == choice { failure = error.localizedDescription }
        }
    }

    private func submit() async {
        guard canSubmit, current, let catalog, let selected, let detail else { return }
        busy = true
        failure = nil
        defer { busy = false }
        do {
            if let approval, canCreate {
                var body = approval.body
                body["init_repository"] = approval.report.needs_repository != nil && initialize
                let started: NativeScaffoldStarted = try await engine.request("POST", "/api/scaffold", body: body)
                guard current else { return }
                let id = started.session.id
                guard id.utf8.count == 37, id.range(of: "^term-[0-9a-f]{32}$", options: .regularExpression) != nil else {
                    throw EngineError(message: "The server did not return a project terminal.")
                }
                workspace.showProviderProject = false
                workspace.terminal.id = id
                workspace.terminal.error = ""
                workspace.showUtility(.terminal)
                Task { await waitForCommit(id) }
            } else {
                let options = detail.options.compactMap { option -> [String: String]? in
                    guard let value = values[option.flag], !value.isEmpty else { return nil }
                    if option.kind == "bool" && value == "true" { return ["flag": option.flag] }
                    return ["flag": option.flag, "value": value]
                }
                let project = name.trimmingCharacters(in: .whitespacesAndNewlines)
                let body: [String: Any] = [
                    "toolchain": catalog.kind, "template": template, "title": selected.name,
                    "language": language.isEmpty ? NSNull() as Any : language,
                    "name": project, "output": output,
                    "location": location.trimmingCharacters(in: .whitespacesAndNewlines),
                    "image": catalog.image, "init_repository": false, "open": "none", "options": options
                ]
                let result: NativeScaffoldPreview = try await engine.request("POST", "/api/scaffold/preview", body: body)
                if current { approval = Approval(report: result, body: body) }
            }
        } catch {
            if current { approval = nil; failure = error.localizedDescription }
        }
    }

    private func waitForCommit(_ id: String) async {
        func sameWorkspace() -> Bool {
            !Task.isCancelled && workspace.engine?.session === engine.session && workspace.sourceWorkspaceID == identity
                && workspace.sourceNavigationEpoch == epoch && !workspace.windowConnectionLost
        }
        while sameWorkspace() {
            do {
                try await Task.sleep(for: .milliseconds(750))
                guard sameWorkspace() else { return }
                let result: NativeScaffoldResult = try await engine.request("GET", "/api/scaffold/result",
                    query: [URLQueryItem(name: "session", value: id)])
                guard sameWorkspace() else { return }
                if result.state == "running" { continue }
                if result.state == "committed" { await workspace.refresh() }
            } catch {
                if sameWorkspace() { workspace.status = "Could not read the project creation result. See Terminal." }
            }
            return
        }
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/ScaffoldProjectView.swift"><ui:paste select="#scaffold-view-state" /><ui:paste select="#scaffold-view-controls" /><ui:paste select="#scaffold-view-actions" /></ui:file>
<ui:file path="apps/apple-simple/Sources/ProviderProjectView.swift"><ui:paste select="#apple-workspace-provider-project-view"/></ui:file>
</ui:doc>
