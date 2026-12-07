<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Resolve commands against current workspace state

For maintainers changing workspace services independently of the editor renderer.

Menus and action search need one vocabulary and one availability decision. The same bundled descriptors name existing operations on every simple platform; platform adapters provide callbacks and current context. A missing adapter stays explicitly unavailable. Searching never grants authority: executing an enabled command still enters the existing source, save or change-preview guard. Keep the menu group and stable ID independent of a translated label or renderer. The ordinary eligibility function can be tested without mounting UI.

An active Agent composer supplies a selection target to Expand selection and
Shrink selection. File commands still require a workspace source buffer with
the appropriate ownership and permissions.

<ui:copy id="simple-workspace-commands-browser">
import descriptors from "../../../simple-contract/commands.json";
export interface CommandContext {editor:boolean;writable:boolean;dirty:boolean;saving:boolean;back:boolean;forward:boolean;tab:boolean;groups:number;snippet?:boolean;snippetChoices?:boolean;sourceUndo?:boolean;sourceRedo?:boolean;separateFiles?:boolean;selectionEditor?:boolean;commentEditor?:boolean}
export interface WorkspaceCommand {id:string;label:string;group:string;reason:string|null;run:()=>void}
export function commandReason(requires:string,context:CommandContext,id?:string):string|null {
  if (id === "editor.toggleLineComment") return context.commentEditor ? null : "Focus a writable source editor.";
  if (requires === "editor" && context.selectionEditor &&
      (id === "editor.expandSelection" || id === "editor.shrinkSelection")) return null;
  if(!["always","editor","writable","save","back","forward","tab","multi","template","templateChoice","sourceUndo","sourceRedo","separateFiles"].includes(requires))return "Command unavailable. Reinstall the app.";
  if(["editor","writable","save","template","templateChoice","sourceUndo","sourceRedo"].includes(requires) && !context.editor)return "Open a source file first.";
  if(["writable","save","templateChoice","sourceUndo","sourceRedo"].includes(requires) && !context.writable)return "Choose an authored, editable source file.";
  if(["writable","save","templateChoice"].includes(requires) && context.saving)return "Wait for this file to finish saving.";
  if(["template","templateChoice"].includes(requires)&&!context.snippet)return "Start a template or snippet first.";
  if(requires==="templateChoice"&&!context.snippetChoices)return "This field has no offered values.";
  if(requires==='sourceUndo'&&!context.sourceUndo||requires==='sourceRedo'&&!context.sourceRedo)return "No text history in this direction.";
  if(requires==="save"&&!context.dirty)return "No unsaved changes.";
  if(requires==="back"&&!context.back||requires==="forward"&&!context.forward)return "No navigation history in this direction.";
  if(requires==="tab"&&!context.tab)return "Open a tab first.";
  if(requires==="separateFiles"&&!context.separateFiles)return "Open a document beside a separate Files pane.";
  if(requires==="multi"&&(!context.tab||context.groups<2))return "Open a tab and split the workspace first.";
  return null;
}
export function workspaceCommands(context:()=>CommandContext,handlers:Record<string,(()=>void)|undefined>):WorkspaceCommand[] {
  return descriptors.map(item=>({id:item.id,label:item.label,group:item.group,reason:handlers[item.id]?commandReason(item.requires,context(),item.id):"Unavailable on this platform.",run:()=>{if(handlers[item.id] && commandReason(item.requires,context(),item.id)===null)handlers[item.id]!();}}));
}
</ui:copy>

<ui:file path="apps/web/src/simple/WorkspaceCommands.ts"><ui:paste select="#simple-workspace-commands-browser"/></ui:file>
</ui:doc>
