<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Resolve commands against current workspace state

For maintainers changing workspace services independently of the editor renderer.

Menus and action search need one vocabulary and one availability decision. The same bundled descriptors name existing operations on every simple platform; platform adapters provide callbacks and current context. A missing adapter stays explicitly unavailable. Searching never grants authority: executing an enabled command still enters the existing source, save or change-preview guard. Keep the menu group and stable ID independent of a translated label or renderer. The ordinary eligibility function can be tested without mounting UI.

<ui:copy id="simple-workspace-commands-apple">
import Foundation
struct CommandDescriptor: Decodable {var id:String;var label:String;var group:String;var requires:String}
struct CommandContext {var editor:Bool;var writable:Bool;var dirty:Bool;var saving:Bool;var back:Bool;var forward:Bool;var tab:Bool;var groups:Int;var snippet:Bool=false;var snippetChoices:Bool=false;var sourceUndo:Bool=false;var sourceRedo:Bool=false;var separateFiles:Bool=false;var selectionEditor:Bool=false;var commentEditor:Bool=false}
struct WorkspaceCommand: Identifiable {var id:String;var label:String;var group:String;var reason:String?;var run:()->Void}
func commandReason(_ requires:String,_ context:CommandContext,id:String? = nil)->String? {
    if id == "editor.toggleLineComment" {
        return context.commentEditor ? nil : "Focus a writable source editor."
    }
    if requires == "editor", context.selectionEditor, id == "editor.expandSelection" || id == "editor.shrinkSelection" { return nil }
    guard ["always","editor","writable","save","back","forward","tab","multi","template","templateChoice","sourceUndo","sourceRedo","separateFiles"].contains(requires) else {return "Command unavailable. Reinstall the app."}
    if ["editor","writable","save","template","templateChoice","sourceUndo","sourceRedo"].contains(requires) && !context.editor {return "Open a source file first."}
    if ["writable","save","templateChoice","sourceUndo","sourceRedo"].contains(requires) && !context.writable {return "Choose an authored, editable source file."}
    if ["writable","save","templateChoice"].contains(requires) && context.saving {return "Wait for this file to finish saving."}
    if ["template","templateChoice"].contains(requires) && !context.snippet {return "Start a template or snippet first."}
    if requires=="templateChoice" && !context.snippetChoices {return "This field has no offered values."}
    if requires=="sourceUndo" && !context.sourceUndo || requires=="sourceRedo" && !context.sourceRedo {return "No text history in this direction."}
    if requires=="save" && !context.dirty {return "No unsaved changes."}
    if requires=="back" && !context.back || requires=="forward" && !context.forward {return "No navigation history in this direction."}
    if requires=="tab" && !context.tab {return "Open a tab first."}
    if requires=="separateFiles" && !context.separateFiles {return "Open a document beside a separate Files pane."}
    if requires=="multi" && (!context.tab || context.groups<2) {return "Open a tab and split the workspace first."}
    return nil
}
private class CommandResourceMarker {}
enum SimpleCommandCatalog {
    static let descriptors: [CommandDescriptor] = {
        let roots=[Bundle.main.resourceURL,Bundle.main.bundleURL,Bundle(for:CommandResourceMarker.self).bundleURL.deletingLastPathComponent(),URL(fileURLWithPath:CommandLine.arguments[0]).deletingLastPathComponent()].compactMap {$0}
        let bundles=[Bundle.main]+roots.compactMap {Bundle(url:$0.appendingPathComponent("HickorySimple_HickorySimple.bundle"))}
        for bundle in bundles {
            let url=bundle.url(forResource:"commands",withExtension:"json",subdirectory:"HickoryAssets/Resources") ?? bundle.url(forResource:"commands",withExtension:"json",subdirectory:"Resources") ?? bundle.url(forResource:"commands",withExtension:"json")
            if let url,let data=try? Data(contentsOf:url),let descriptors=try? JSONDecoder().decode([CommandDescriptor].self,from:data),Set(descriptors.map(\.id)).count==descriptors.count {return descriptors}
        }
        return []
    }()
}
@MainActor func workspaceCommands(_ context:@escaping ()->CommandContext,handlers:[String:()->Void],descriptors:[CommandDescriptor]=SimpleCommandCatalog.descriptors)->[WorkspaceCommand] {
    descriptors.map {item in WorkspaceCommand(id:item.id,label:item.label,group:item.group,reason:handlers[item.id] == nil ? "Unavailable on this platform.":commandReason(item.requires,context(),id:item.id),run:{if commandReason(item.requires,context(),id:item.id)==nil {handlers[item.id]?()}})}
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/WorkspaceCommands.swift"><ui:paste select="#simple-workspace-commands-apple"/></ui:file>
</ui:doc>
