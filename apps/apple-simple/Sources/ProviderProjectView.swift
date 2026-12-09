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
