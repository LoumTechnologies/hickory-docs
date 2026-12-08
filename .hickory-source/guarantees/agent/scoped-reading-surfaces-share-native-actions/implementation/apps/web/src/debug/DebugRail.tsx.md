<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/debug/DebugRail.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-3f2d1a1c0986"></a>
## `apps/web/src/debug/DebugRail.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Captured reading surfaces share owned native actions](../../../../../contract.md), [Choose a launch without replacing the editor being read](../../../../../../../debugging/debug-controls-preserve-editor-space/contract.md).

<a id="f-3f2d1a1c0986-debugRailTop"></a>
### `debugRailTop`

<storycode:copy id="f-3f2d1a1c0986-debugRailTop">
import { useDebugLaunchActions } from "./useDebugLaunchActions";
import { bindingOf, formatBinding, isAction } from "../lib/keymap";
import { useEffect, useRef, type ReactNode } from "react";
import { createPortal } from "react-dom";
import type { EditorView } from "@codemirror/view";
import { fileBlocksOf, languageForBlock } from "../editor/hickDoc";
import { structureOf } from "../editor/wysiwyg";
import { RAIL_SYNC_EVENT } from "../editor/lineHighlight";
import { isDebuggable, isRunOnlyScript } from "./languages";
import { fenceDebugTargets, patchDebugTargets } from "./cmDebug";

/** Pure placement: active controls stay reachable when their line scrolls away. */
export function debugRailTop(wanted: number, height: number, available: number, sticky: boolean): number | null {
  if (sticky) return Math.max(0, Math.min(wanted, Math.max(0, available - height)));
  return wanted + height < 0 || wanted > available ? null : wanted;
}

</storycode:copy>
<a id="f-3f2d1a1c0986-DebugRailGroup"></a>
### `DebugRailGroup`

The shared gutter layout can position every child absolutely, leaving the group with zero measured height. Reserve at least one icon slot when clamping a live debugger group, so its overflow trigger remains inside the viewport. The group retains every control’s original React and DOM owner.

<storycode:copy id="f-3f2d1a1c0986-DebugRailGroup">
export function DebugRailGroup({ view, at, sticky = false, children }: {
  view: EditorView; at: number; sticky?: boolean; children: ReactNode;
}) {
  const ref = useRef<HTMLDivElement>(null);
  useEffect(() => {
    const element = ref.current, rail = element?.parentElement;
    if (!element || !rail) return;
    let frame: number | null = null, disposed = false;
    const schedule = () => {
      if (disposed || frame !== null) return;
      frame = requestAnimationFrame(() => {
        frame = null;
        if (disposed || !view.dom.isConnected) return;
        view.requestMeasure({
          read: () => {
            const pos = Math.max(0, Math.min(at, view.state.doc.length));
            const wanted = view.lineBlockAt(pos).top + view.documentTop - rail.getBoundingClientRect().top;
            const top = debugRailTop(wanted, Math.max(20, element.offsetHeight), rail.clientHeight, sticky);
            const menu = element.querySelector<HTMLElement>("details[open] .more-actions__items, .debug-strip > .debug-strip__error, .debug-strip__missing");
            const menuTop = Math.max(-(top ?? 0), Math.min(0, rail.clientHeight - (menu?.offsetHeight ?? 0) - (top ?? 0)));
            return { top, menuTop, available: rail.clientHeight };
          },
          write: ({ top, menuTop, available }) => {
            if (disposed) return;
            element.style.visibility = top === null ? "hidden" : "visible";
            element.style.top = `${top ?? 0}px`;
            element.style.setProperty("--debug-menu-top", `${menuTop}px`);
            element.style.setProperty("--debug-available", `${available}px`);
          },
        });
      });
    };
    schedule();
    element.addEventListener("toggle", schedule, true);
    view.scrollDOM.addEventListener("scroll", schedule, { passive: true });
    window.addEventListener("resize", schedule);
    window.addEventListener(RAIL_SYNC_EVENT, schedule);
    const observer = typeof ResizeObserver === "undefined" ? null : new ResizeObserver(schedule);
    observer?.observe(view.scrollDOM); observer?.observe(view.contentDOM); observer?.observe(element);
    const timer = window.setInterval(schedule, 500);
    return () => {
      disposed = true;
      if (frame !== null) cancelAnimationFrame(frame);
      clearInterval(timer); observer?.disconnect();
      element.removeEventListener("toggle", schedule, true);
      view.scrollDOM.removeEventListener("scroll", schedule);
      window.removeEventListener("resize", schedule);
      window.removeEventListener(RAIL_SYNC_EVENT, schedule);
    };
  }, [view, at, sticky]);
  return <div ref={ref} className={`cm-debug-rail__group${sticky ? " is-active" : ""}`} data-source-offset={at}>{children}</div>;
}

</storycode:copy>
<a id="f-3f2d1a1c0986-DebugLaunchRail"></a>
### `DebugLaunchRail`

A single right-hand action column shared by launch icons and live controls.

Source tests, coverage, Run, and Debug contribute individual glyph buttons to one measured row. The gutter layout reserves the last available slot for overflow and moves only the excess buttons into its floating grid. Each button keeps its existing current-source or launch guard. Comparison
actions preserve editor focus on pointer down and receive the keyboard
activation signal so the comparison can focus its reading.

<storycode:copy id="f-3f2d1a1c0986-DebugLaunchRail">
/** A single right-hand action column shared by launch icons and live controls.

Source tests, coverage, and Debug contribute individual glyph buttons to one measured row. The gutter layout reserves the last available slot for overflow and moves only the excess buttons into its floating grid. Each button keeps its existing current-source or launch guard. */
// Optional line actions share the launch slot instead of creating a second column.
// A single anchored overflow button opens the floating grid, so opening the grid
// cannot push the next line's icon down or change the editor's width.
export function DebugLaunchRail({ view, onStart, onRun, onProfiles, plainPath, enabled = true, actions = [] }: {
  view: EditorView | null; onStart?: (path: string, at?: number) => void; onRun?: (path: string, at?: number) => void; onProfiles?: (path: string, at?: number) => void; plainPath?: string; enabled?: boolean; actions?: { at: number; label: string; run: (anchor?: HTMLElement, keyboard?: boolean) => void; glyph: string; tone?: string; retainEditorFocus?: boolean }[];
}) {
  const targets: { path: string; at: number; end: number; label?: string }[] = [];
  if (view && (onStart || onRun) && enabled) {
    if (plainPath) targets.push({ path: plainPath, at: 0, end: view.state.doc.length });
    else {
      const structure = structureOf(view.state);
      targets.push(...patchDebugTargets(view.state), ...fenceDebugTargets(view.state));
      for (const block of fileBlocksOf(structure)) {
        if (block.attrs.path && (isDebuggable(block.attrs.language ?? languageForBlock(structure, block), block.attrs.path)
            || onRun && isRunOnlyScript(block.attrs.path))) {
          targets.push({ path: block.attrs.path, at: block.from, end: block.to });
        }
      }
    }
  }
  const controls = useDebugLaunchActions(view, targets.flatMap(target => [
    ...(onStart && !isRunOnlyScript(target.path) ? [{ key: `start:${target.path}:${target.at}`, label: `Debug ${target.label ?? target.path}`, run: () => onStart(target.path, plainPath ? undefined : target.at) }] : []),
    ...(onRun ? [{ key: `run:${target.path}:${target.at}`, label: `Run ${target.label ?? target.path}`, run: () => onRun(target.path, plainPath ? undefined : target.at) }] : []),
    ...(onProfiles ? [{ key: `profiles:${target.path}:${target.at}`, label: `Launch profiles for ${target.label ?? target.path}`, run: () => onProfiles(target.path, plainPath ? undefined : target.at) }] : []),
  ]));
  const start = (target: typeof targets[number], action = "start") => {
    void controls.launch(`${action}:${target.path}:${target.at}`);
  };
  const keyboardTargets = onStart ? targets.filter(target => !isRunOnlyScript(target.path)) : [];
  const current = useRef({ targets: keyboardTargets, start }); current.current = { targets: keyboardTargets, start };
  useEffect(() => {
    if (!view) return;
    const key = (event: KeyboardEvent) => {
      if (event.defaultPrevented || !debugViewFocused(view) || !(isAction(event, "debug.continue") || isAction(event, "debug.start"))) return;
      if (debugRailElement(view)?.querySelector(".is-active")) return;
      const {targets,start} = current.current, pos = view.state.selection.main.head;
      const target = targets.find(t => t.at <= pos && pos <= t.end) ?? (targets.length === 1 ? targets[0] : null);
      if (target) { event.preventDefault(); start(target); }
    };
    window.addEventListener("keydown", key);
    return () => window.removeEventListener("keydown", key);
  }, [view, plainPath]);
  const launchButtons = (target: typeof targets[number]) => {
    const label = target.label ?? target.path;
    return <>
      {onStart && !isRunOnlyScript(target.path) && <button type="button" className="cm-debug-start debug-icon" aria-label={`Debug ${label}`}
        data-tip={`Debug ${label} · installs the debugger if needed`} onClick={() => start(target)}>▷</button>}
      {onRun && <button type="button" className="debug-icon" aria-label={`Run ${label}`}
        data-tip={`Run ${label}`} onClick={() => start(target, "run")}>▶</button>}
      {onProfiles && <button type="button" className="debug-icon" aria-label={`Launch profiles for ${label}`}
        data-tip="Choose a Run or Debug profile" onClick={() => start(target, "profiles")}>⋯</button>}
    </>;
  };
  const lineActions=new Map<number,typeof actions>();for(const action of actions){const rows=lineActions.get(action.at)??[];rows.push(action);lineActions.set(action.at,rows);}
  return <div className="cm-debug-rail" aria-label="Script debugging">
    {controls.error && <p role="alert" style={{position:"absolute",right:"100%",top:0,margin:0,minWidth:"16rem",maxWidth:"24rem",maxHeight:"40vh",overflow:"auto",padding:4,background:"Canvas",border:"1px solid GrayText"}}>{controls.error}</p>}
    {view && [...lineActions].map(([at,items]) => {
      const launch = targets.find(target => target.at === at);
      return <DebugRailGroup key={`actions:${at}`} view={view} at={at}>
        {items.map(action => <button key={action.label} type="button" className="debug-icon"
          title={action.label} aria-label={action.label} style={{ color: action.tone }}
          onPointerDown={event => { if (action.retainEditorFocus) event.preventDefault(); }}
          onClick={event => action.run(event.currentTarget, event.detail === 0)}>{action.glyph}</button>)}
        {launch && launchButtons(launch)}
      </DebugRailGroup>;
    })}
    {view && targets.filter(target => !actions.some(action => action.at === target.at)).map(target => <DebugRailGroup key={`${target.path}:${target.at}`} view={view} at={target.at}>
      {launchButtons(target)}
    </DebugRailGroup>)}
  </div>;
}

</storycode:copy>
<a id="f-3f2d1a1c0986-DebugGutterControls"></a>
### `DebugGutterControls`

<storycode:copy id="f-3f2d1a1c0986-DebugGutterControls">
export function DebugGutterControls({ view, line, program, active = true, children }: {
  view: EditorView | null; line?: number | null; program?: string | null; active?: boolean; children: ReactNode;
}) {
  const rail = view ? debugRailElement(view) : null;
  if (!view || !rail) return null;
  let at = line === null || line === undefined ? 0 : view.state.doc.line(Math.max(1, Math.min(line + 1, view.state.doc.lines))).from;
  if (line === null || line === undefined) {
    const structure = structureOf(view.state);
    at = fileBlocksOf(structure).find(block => block.attrs.path === program)?.from ?? 0;
  }
  return createPortal(<DebugRailGroup view={view} at={at} sticky={active}>{children}</DebugRailGroup>, rail);
}


</storycode:copy>
<a id="f-3f2d1a1c0986-debugRailElement"></a>
### `debugRailElement`

<storycode:copy id="f-3f2d1a1c0986-debugRailElement">
export function debugRailElement(view: EditorView): HTMLElement | null {
  const host = view.dom.closest(".editor-cm-host");
  return [...(host?.parentElement?.querySelectorAll<HTMLElement>(".cm-debug-rail") ?? [])].find(rail => !host?.contains(rail)) ?? null;
}
</storycode:copy>
<a id="f-3f2d1a1c0986-debugViewFocused"></a>
### `debugViewFocused`

<storycode:copy id="f-3f2d1a1c0986-debugViewFocused">
export function debugViewFocused(view: EditorView): boolean {
  const active = document.activeElement;
  return active?.closest(".cm-editor") === view.dom || !!(active && debugRailElement(view)?.contains(active));
}

</storycode:copy>
<a id="f-3f2d1a1c0986-DebugLaunchAction"></a>
### `DebugLaunchAction`

Projection editors use the same launch action as ordinary scripts.

<storycode:copy id="f-3f2d1a1c0986-DebugLaunchAction">
/** Projection editors use the same launch action as ordinary scripts. */
export function DebugLaunchAction({ view, label, onStart, onRun, disabled = false, disabledReason, hint, onProfiles }: {
  view: EditorView | null; label: string; onStart: () => void; onRun?: () => void; disabled?: boolean; disabledReason?: string; hint?: string; onProfiles?: () => void;
}) {
  const rail = view ? debugRailElement(view) : null;
  const runLabel = label.replace(/^Debug /, "Run ");
  const controls = useDebugLaunchActions(view, view && rail ? [
    { key: "start", label, disabled, run: onStart },
    ...(onRun ? [{ key: "run", label: runLabel, disabled, run: onRun }] : []),
    ...(onProfiles ? [{ key: "profiles", label: `Launch profiles for ${label}`, disabled, run: onProfiles }] : []),
  ] : []);
  const start = () => { void controls.launch("start"); };
  const unavailable = disabledReason ?? "This launch is unavailable for the current source.";
  const callback = useRef({onStart: start,disabled}); callback.current = {onStart: start,disabled};
  useEffect(() => {
    if (!view) return;
    const key = (event: KeyboardEvent) => {
      if (event.defaultPrevented || !debugViewFocused(view) || callback.current.disabled || !(isAction(event, "debug.continue") || isAction(event, "debug.start"))) return;
      if (debugRailElement(view)?.querySelector(".is-active")) return;
      event.preventDefault(); callback.current.onStart();
    };
    window.addEventListener("keydown", key);
    return () => window.removeEventListener("keydown", key);
  }, [view]);
  return view && rail ? createPortal(<DebugRailGroup view={view} at={0}>
    {controls.error && <p role="alert" style={{position:"absolute",right:"100%",top:0,margin:0,minWidth:"16rem",maxWidth:"24rem",maxHeight:"40vh",overflow:"auto",padding:4,background:"Canvas",border:"1px solid GrayText"}}>{controls.error}</p>}
    <button type="button" className="cm-debug-start debug-icon" aria-label={label} data-tip={disabled ? unavailable : hint ?? `${label} · ${formatBinding(bindingOf("debug.start") || bindingOf("debug.continue"))}`} disabled={disabled} onClick={start}>▷</button>
    {onRun && <button type="button" className="debug-icon" aria-label={runLabel} data-tip={disabled ? unavailable : runLabel}
      disabled={disabled} onClick={() => void controls.launch("run")}>▶</button>}
    {onProfiles && <button type="button" className="debug-icon" aria-label={`Launch profiles for ${label}`} data-tip={disabled ? unavailable : "Choose a Run or Debug profile"} disabled={disabled} onClick={() => void controls.launch("profiles")}>⋯</button>}
  </DebugRailGroup>, rail) : null;
}
</storycode:copy>

### Assemble `apps/web/src/debug/DebugRail.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/DebugRail.tsx"><storycode:paste select="#f-3f2d1a1c0986-debugRailTop"/><storycode:paste select="#f-3f2d1a1c0986-DebugRailGroup"/><storycode:paste select="#f-3f2d1a1c0986-DebugLaunchRail"/><storycode:paste select="#f-3f2d1a1c0986-DebugGutterControls"/><storycode:paste select="#f-3f2d1a1c0986-debugRailElement"/><storycode:paste select="#f-3f2d1a1c0986-debugViewFocused"/><storycode:paste select="#f-3f2d1a1c0986-DebugLaunchAction"/></storycode:file>

</storycode:doc>
